#include "hcsr04.h"

/*
 * 引脚映射（共用 TIM4 作为 1us 自由运行微秒时钟）:
 *   超声波 1 (HCSR04_ID_1): TRIG = PB4 (HCSR04_TRIG),   ECHO = PB5  (HCSR04_ECHO,   EXTI9_5)
 *   超声波 2 (HCSR04_ID_2): TRIG = PB12(HCSR04_2_TRIG), ECHO = PB13 (HCSR04_2_ECHO, EXTI15_10)
 */

#define HCSR04_TRIG_INTERVAL_MS  30U     // 两路交替触发间隔（ms），避免声波余波串扰
#define HCSR04_ECHO_TIMEOUT_MS   45U     // 单次测距超时（ms），给足回波时间并防卡死
#define HCSR04_TRIG_PULSE_US     20U     // 硬件 TIM4 精准 20us 触发脉宽（规格要求 >=10us）
#define HCSR04_MIN_PULSE_US      100U    // 最小有效脉宽 (~1.7cm)
#define HCSR04_MAX_PULSE_US      25000U  // 最大有效脉宽 (~425cm)
#define HCSR04_MAX_DISTANCE_CM   400.0f  // 超量程/无障碍默认返回距离 (cm)
#define HCSR04_MISS_LIMIT        5U      // 连续丢波/超时达到此次数才判定为 400cm

typedef struct {
    GPIO_TypeDef *trig_port;
    uint16_t      trig_pin;
    GPIO_TypeDef *echo_port;
    uint16_t      echo_pin;

    volatile uint16_t start_tick;
    volatile uint16_t pulse_us;
    volatile uint8_t  measuring;
    volatile uint8_t  rising_captured;
    volatile uint8_t  data_ready;

    uint32_t trig_ms;
    float    distance_cm;
    float    hist[3];
    uint8_t  hist_idx;
    uint8_t  hist_cnt;
    uint8_t  miss_cnt;
} HCSR04_Channel_t;

static HCSR04_Channel_t hcsr04_ch[HCSR04_NUM] = {
    {
        .trig_port = HCSR04_TRIG_GPIO_Port,
        .trig_pin  = HCSR04_TRIG_Pin,
        .echo_port = HCSR04_ECHO_GPIO_Port,
        .echo_pin  = HCSR04_ECHO_Pin,
    },
    {
        .trig_port = HCSR04_2_TRIG_GPIO_Port,
        .trig_pin  = HCSR04_2_TRIG_Pin,
        .echo_port = HCSR04_2_ECHO_GPIO_Port,
        .echo_pin  = HCSR04_2_ECHO_Pin,
    }
};

static uint32_t last_trig_tick_ms = 0;
static uint8_t  next_trig_id = 0;

/* 3 点中值滤波（零滞后剔除单帧跳变毛刺） */
static float HCSR04_Median3(float a, float b, float c)
{
    if (a > b) { float t = a; a = b; b = t; }
    if (b > c) { float t = b; b = c; c = t; }
    if (a > b) { float t = a; a = b; b = t; }
    return b;
}

static void HCSR04_PushValidSample(HCSR04_Channel_t *ch, float val)
{
    ch->miss_cnt = 0;
    ch->hist[ch->hist_idx] = val;
    ch->hist_idx = (uint8_t)((ch->hist_idx + 1U) % 3U);
    if (ch->hist_cnt < 3U) {
        ch->hist_cnt++;
        ch->distance_cm = val;
    } else {
        ch->distance_cm = HCSR04_Median3(ch->hist[0], ch->hist[1], ch->hist[2]);
    }
}

static void HCSR04_RecordMiss(HCSR04_Channel_t *ch)
{
    if (ch->miss_cnt < HCSR04_MISS_LIMIT) {
        ch->miss_cnt++;
    }
    if (ch->miss_cnt >= HCSR04_MISS_LIMIT) {
        ch->distance_cm = HCSR04_MAX_DISTANCE_CM;
        ch->hist_cnt = 0;
        ch->hist_idx = 0;
    }
}

static void HCSR04_DelayUs(uint16_t us)
{
    uint16_t start = (uint16_t)__HAL_TIM_GET_COUNTER(&HCSR04_TIM);
    while ((uint16_t)((uint16_t)__HAL_TIM_GET_COUNTER(&HCSR04_TIM) - start) < us) {
    }
}

static void HCSR04_Trigger(uint8_t id)
{
    if (id >= HCSR04_NUM) {
        return;
    }

    HCSR04_Channel_t *ch = &hcsr04_ch[id];
    ch->rising_captured = 0;
    ch->data_ready = 0;
    ch->measuring = 1;
    ch->trig_ms = HAL_GetTick();

    HAL_GPIO_WritePin(ch->trig_port, ch->trig_pin, GPIO_PIN_SET);
    HCSR04_DelayUs(HCSR04_TRIG_PULSE_US);
    HAL_GPIO_WritePin(ch->trig_port, ch->trig_pin, GPIO_PIN_RESET);
}

void HCSR04_Init(void)
{
    for (uint8_t i = 0; i < HCSR04_NUM; i++) {
        HAL_GPIO_WritePin(hcsr04_ch[i].trig_port, hcsr04_ch[i].trig_pin, GPIO_PIN_RESET);
        hcsr04_ch[i].start_tick = 0;
        hcsr04_ch[i].pulse_us = 0;
        hcsr04_ch[i].measuring = 0;
        hcsr04_ch[i].rising_captured = 0;
        hcsr04_ch[i].data_ready = 0;
        hcsr04_ch[i].trig_ms = 0;
        hcsr04_ch[i].distance_cm = HCSR04_MAX_DISTANCE_CM;
        hcsr04_ch[i].hist_idx = 0;
        hcsr04_ch[i].hist_cnt = 0;
        hcsr04_ch[i].miss_cnt = HCSR04_MISS_LIMIT;
    }

    last_trig_tick_ms = HAL_GetTick();
    next_trig_id = 0;

    /* 启动 TIM4 作为 1us 自由运行微秒时钟（若已被 BRUSH_Init 启动则不要清零 CNT，避免打乱舵机比较时序） */
    if ((HCSR04_TIM.Instance->CR1 & TIM_CR1_CEN) == 0U) {
        __HAL_TIM_SET_COUNTER(&HCSR04_TIM, 0);
        HAL_TIM_Base_Start(&HCSR04_TIM);
    }
}

/* 在 HAL_GPIO_EXTI_Callback 中调用：仅做纯整数时间戳捕获，耗时 < 1us */
void HCSR04_EXTI_Callback(uint16_t GPIO_Pin)
{
    uint16_t now_us = (uint16_t)__HAL_TIM_GET_COUNTER(&HCSR04_TIM);

    for (uint8_t i = 0; i < HCSR04_NUM; i++) {
        if (GPIO_Pin == hcsr04_ch[i].echo_pin) {
            HCSR04_Channel_t *ch = &hcsr04_ch[i];
            if (!ch->measuring) {
                return;
            }
            if (HAL_GPIO_ReadPin(ch->echo_port, ch->echo_pin) == GPIO_PIN_SET) {
                ch->start_tick = now_us;
                ch->rising_captured = 1;
            } else if (ch->rising_captured) {
                ch->pulse_us = (uint16_t)(now_us - ch->start_tick);
                ch->rising_captured = 0;
                ch->measuring = 0;
                ch->data_ready = 1;
            }
            return;
        }
    }
}

/* 在 main() 的 while(1) 中周期调用：完全非阻塞地分时触发与滤波更新 */
void HCSR04_Update(void)
{
    uint32_t now_ms = HAL_GetTick();

    for (uint8_t i = 0; i < HCSR04_NUM; i++) {
        HCSR04_Channel_t *ch = &hcsr04_ch[i];

        if (ch->data_ready) {
            uint16_t us = ch->pulse_us;
            ch->data_ready = 0;

            if (us >= HCSR04_MIN_PULSE_US && us <= HCSR04_MAX_PULSE_US) {
                HCSR04_PushValidSample(ch, (float)us * 0.017f);
            } else {
                HCSR04_RecordMiss(ch);
            }
        } else if (ch->measuring && (now_ms - ch->trig_ms >= HCSR04_ECHO_TIMEOUT_MS)) {
            ch->measuring = 0;
            ch->rising_captured = 0;
            HCSR04_RecordMiss(ch);
        }
    }

    if (now_ms - last_trig_tick_ms >= HCSR04_TRIG_INTERVAL_MS) {
        last_trig_tick_ms = now_ms;
        HCSR04_Trigger(next_trig_id);
        next_trig_id = (uint8_t)((next_trig_id + 1U) % HCSR04_NUM);
    }
}

float HCSR04_GetDistanceById(uint8_t id)
{
    if (id >= HCSR04_NUM) {
        return HCSR04_MAX_DISTANCE_CM;
    }
    return hcsr04_ch[id].distance_cm;
}

/* 兼容旧接口：返回超声波 1 的最新距离 (cm) */
float HCSR04_GetDistance(void)
{
    return HCSR04_GetDistanceById(HCSR04_ID_1);
}
