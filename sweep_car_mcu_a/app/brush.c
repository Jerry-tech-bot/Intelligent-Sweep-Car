#include "brush.h"

/*
 * 边刷 360° 舵机驱动（基于 TIM4 输出比较中断，1us 分辨率，50Hz 周期）
 *   左舵机: PA1 (BRUSH_PWMA) -> TIM4_CH1 (Output Compare No Output)
 *   右舵机: PA2 (BRUSH_PWMB) -> TIM4_CH2 (Output Compare No Output)
 * 说明:
 *   与双路超声波共用 TIM4 (PSC=72-1, ARR=65535, 自由运行 1us 计数)，互不冲突。
 *   两路起始相位错开 4000us，避免双路翻转边沿重叠。
 */

#define BRUSH_SERVO_TIM         htim4
#define BRUSH_LEFT_OC_CHANNEL   TIM_CHANNEL_1
#define BRUSH_RIGHT_OC_CHANNEL  TIM_CHANNEL_2

typedef struct {
    GPIO_TypeDef     *port;
    uint16_t          pin;
    uint32_t          oc_channel;
    volatile uint16_t target_pulse_us;
    uint16_t          active_pulse_us;
    uint8_t           is_high;
} BrushServo_t;

static BrushServo_t brush_servos[2] = {
    {
        .port            = BRUSH_PWMA_GPIO_Port,
        .pin             = BRUSH_PWMA_Pin,
        .oc_channel      = BRUSH_LEFT_OC_CHANNEL,
        .target_pulse_us = BRUSH_LEFT_STOP_US,
        .active_pulse_us = BRUSH_LEFT_STOP_US,
        .is_high         = 0U,
    },
    {
        .port            = BRUSH_PWMB_GPIO_Port,
        .pin             = BRUSH_PWMB_Pin,
        .oc_channel      = BRUSH_RIGHT_OC_CHANNEL,
        .target_pulse_us = BRUSH_RIGHT_STOP_US,
        .active_pulse_us = BRUSH_RIGHT_STOP_US,
        .is_high         = 0U,
    }
};

static uint16_t BRUSH_ClampPulse(uint16_t pulse_us)
{
    if (pulse_us < BRUSH_SERVO_MIN_US) {
        return BRUSH_SERVO_MIN_US;
    }
    if (pulse_us > BRUSH_SERVO_MAX_US) {
        return BRUSH_SERVO_MAX_US;
    }
    return pulse_us;
}

static uint16_t BRUSH_SpeedToPulse(float speed, uint16_t stop_us)
{
    if (speed > 100.0f) {
        speed = 100.0f;
    } else if (speed < -100.0f) {
        speed = -100.0f;
    }

    /* -100 ~ +100 线性映射到 (stop_us - 1000) ~ (stop_us + 1000)，并限幅在 [500, 2500]us */
    float pulse = (float)stop_us + speed * 10.0f;
    if (pulse < (float)BRUSH_SERVO_MIN_US) {
        pulse = (float)BRUSH_SERVO_MIN_US;
    } else if (pulse > (float)BRUSH_SERVO_MAX_US) {
        pulse = (float)BRUSH_SERVO_MAX_US;
    }
    return (uint16_t)(pulse + 0.5f);
}

static void BRUSH_HandleChannel(TIM_HandleTypeDef *htim, BrushServo_t *servo)
{
    uint16_t ccr = (uint16_t)__HAL_TIM_GET_COMPARE(htim, servo->oc_channel);
    uint16_t delay_us;

    if (servo->is_high == 0U) {
        /* 周期起点：锁存本次脉宽，拉高信号脚 */
        uint16_t pulse = servo->target_pulse_us;
        servo->active_pulse_us = pulse;
        servo->port->BSRR = servo->pin;
        servo->is_high = 1U;
        delay_us = pulse;
    } else {
        /* 高电平结束：拉低信号脚，等待剩余低电平时间 */
        servo->port->BSRR = ((uint32_t)servo->pin << 16U);
        servo->is_high = 0U;
        delay_us = (uint16_t)(BRUSH_SERVO_PERIOD_US - servo->active_pulse_us);
    }

    /* 默认基于上一次 CCR 累加，保证 20000us 周期零累积误差；若因断点/关中断超时则自动追齐 */
    uint16_t now = (uint16_t)__HAL_TIM_GET_COUNTER(htim);
    uint16_t next_ccr;
    if ((uint16_t)(now - ccr) > (uint16_t)(delay_us - 20U)) {
        next_ccr = (uint16_t)(now + delay_us);
    } else {
        next_ccr = (uint16_t)(ccr + delay_us);
    }

    __HAL_TIM_SET_COMPARE(htim, servo->oc_channel, next_ccr);
}

void BRUSH_Init(void)
{
    /* 初始化时先确保两路信号线拉低，目标脉宽设为中位停转 */
    for (uint8_t i = 0U; i < 2U; i++) {
        HAL_GPIO_WritePin(brush_servos[i].port, brush_servos[i].pin, GPIO_PIN_RESET);
        brush_servos[i].is_high = 0U;
    }
    brush_servos[0].target_pulse_us = BRUSH_LEFT_STOP_US;
    brush_servos[0].active_pulse_us = BRUSH_LEFT_STOP_US;
    brush_servos[1].target_pulse_us = BRUSH_RIGHT_STOP_US;
    brush_servos[1].active_pulse_us = BRUSH_RIGHT_STOP_US;

    /* 错开 CH1/CH2 首次触发相位 4000us，避免两个舵机脉宽窗口重叠 */
    uint16_t now = (uint16_t)__HAL_TIM_GET_COUNTER(&BRUSH_SERVO_TIM);
    __HAL_TIM_SET_COMPARE(&BRUSH_SERVO_TIM, BRUSH_LEFT_OC_CHANNEL,  (uint16_t)(now + 1000U));
    __HAL_TIM_SET_COMPARE(&BRUSH_SERVO_TIM, BRUSH_RIGHT_OC_CHANNEL, (uint16_t)(now + 5000U));

    /* 清除启动前可能残留的比较标志，再开启输出比较中断（同时自动使能 TIM4 计数） */
    __HAL_TIM_CLEAR_FLAG(&BRUSH_SERVO_TIM, TIM_FLAG_CC1 | TIM_FLAG_CC2);
    HAL_TIM_OC_Start_IT(&BRUSH_SERVO_TIM, BRUSH_LEFT_OC_CHANNEL);
    HAL_TIM_OC_Start_IT(&BRUSH_SERVO_TIM, BRUSH_RIGHT_OC_CHANNEL);
}

/*
 * 设置左右 360° 舵机转速与方向:
 *   范围: -100 ~ +100
 *   0    = 停转 (1500us)
 *   > 0  = 正转 (1500 ~ 2500us)
 *   < 0  = 反转 (1500 ~ 500us)
 * 可在 while(1) 中高频重复调用，仅原子更新目标脉宽，不打断当前波形。
 */
void BRUSH_SetSpeed(float left_speed, float right_speed)
{
    brush_servos[0].target_pulse_us = BRUSH_SpeedToPulse(left_speed, BRUSH_LEFT_STOP_US);
    brush_servos[1].target_pulse_us = BRUSH_SpeedToPulse(right_speed, BRUSH_RIGHT_STOP_US);
}

/* 直接按微秒设置左右舵机脉宽 [500, 2500]us，方便调试中位停转点 */
void BRUSH_SetPulse(uint16_t left_us, uint16_t right_us)
{
    brush_servos[0].target_pulse_us = BRUSH_ClampPulse(left_us);
    brush_servos[1].target_pulse_us = BRUSH_ClampPulse(right_us);
}

void BRUSH_Stop(void)
{
    brush_servos[0].target_pulse_us = BRUSH_LEFT_STOP_US;
    brush_servos[1].target_pulse_us = BRUSH_RIGHT_STOP_US;
}

void BRUSH_TIM_OC_Callback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance != BRUSH_SERVO_TIM.Instance) {
        return;
    }

    if (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_1) {
        BRUSH_HandleChannel(htim, &brush_servos[0]);
    } else if (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_2) {
        BRUSH_HandleChannel(htim, &brush_servos[1]);
    }
}
