#include "comm.h"
#include "esp01s.h"

#define VISION_USART huart3

static uint8_t rx_byte;
static uint8_t frame[5];
static uint8_t used;
static volatile uint8_t requested;
static volatile uint8_t confirmed;
static volatile uint32_t last_ack;
static uint32_t last_send;
static uint32_t sent_count;
static volatile uint32_t ack_count;
static uint8_t tx_failed;

// K230 视觉串口 (USART3) 接收缓存与最新帧邮箱
static uint8_t v_rx_byte;
static uint8_t v_frame[COMM_VISION_FRAME_LEN];
static uint8_t v_used;
static volatile uint8_t v_pending;
static volatile uint8_t v_found;
static volatile int8_t  v_err_x;
static volatile uint8_t v_prox_y;

void COMM_GetStats(uint32_t *sent, uint32_t *acks, uint8_t *target)
{
    *sent = sent_count;
    *acks = ack_count;
    *target = tx_failed ? 0 : requested;
}

char RxFlag;
float Speed;
float Distance;
float Yaw;

void COMM_Init(void)
{
    HAL_UART_Receive_IT(&COMM_USART, &rx_byte, 1);
    COMM_Sync(0);
}

void COMM_Transmit(uint8_t cmd)
{
    uint8_t data[] = {cmd, 0x0D, 0x0A};
    HAL_UART_Transmit(&COMM_USART, data, sizeof(data), 10);
}

uint8_t COMM_ConfirmedState(void)
{
    if (confirmed != requested || HAL_GetTick() - last_ack >= COMM_TIMEOUT_MS)
        return 0;
    return confirmed;
}

void COMM_Sync(uint8_t unlocked)
{
    if (COMM_USART.RxState == HAL_UART_STATE_READY)
        HAL_UART_Receive_IT(&COMM_USART, &rx_byte, 1);
    uint32_t now = HAL_GetTick();
    uint8_t target = unlocked ? COMM_UNLOCK : COMM_LOCK;
    if (requested == COMM_UNLOCK && HAL_GetTick() - last_ack >= COMM_TIMEOUT_MS)
        target = COMM_LOCK;
    if (requested == COMM_LOCK && !COMM_ConfirmedState())
        target = COMM_LOCK;

    if (target != requested)
    {
        requested = target;
        confirmed = 0;
        if (target == COMM_LOCK)
            COMM_Transmit(STOP);
    }
    else if (now - last_send < COMM_SYNC_MS)
        return;

    last_send = now;
    tx_failed = COMM_SendState(target) != HAL_OK;
    if (!tx_failed) ++sent_count;
}

void COMM_Receive(void)
{
    static uint32_t last_byte;
    uint32_t now = HAL_GetTick();
    if (now - last_byte > 20U) used = 0;
    last_byte = now;
    frame[used++] = rx_byte;
    if (used == 4 && frame[2] == 0x0D && frame[3] == 0x0A &&
        (frame[0] & COMM_ACK) && COMM_StateValid(frame[0] ^ COMM_ACK, frame[1] ^ COMM_ACK))
    {
        confirmed = frame[0] ^ COMM_ACK;
        if (confirmed == requested)
        {
            last_ack = now;
            ++ack_count;
        }
        used = 0;
    }
    else if (used == sizeof(frame))
    {
        if (frame[3] == 0x0D && frame[4] == 0x0A)
        {
            Speed = frame[0];
            Distance = frame[1];
            Yaw = frame[2];
            RxFlag = 1;
        }
        used = 0;
    }
    HAL_UART_Receive_IT(&COMM_USART, &rx_byte, 1);
}

void COMM_VisionInit(void)
{
    v_used = 0;
    v_pending = 0;
    HAL_UART_Receive_IT(&VISION_USART, &v_rx_byte, 1);
}

void COMM_VisionReceive(void)
{
    static uint32_t v_last_byte;
    uint32_t now = HAL_GetTick();
    if (now - v_last_byte > 20U) v_used = 0;
    v_last_byte = now;

    if (v_used == 0U)
    {
        if (v_rx_byte == COMM_VISION_HDR1)
        {
            v_frame[v_used++] = v_rx_byte;
        }
    }
    else if (v_used == 1U)
    {
        if (v_rx_byte == COMM_VISION_HDR2)
        {
            v_frame[v_used++] = v_rx_byte;
        }
        else if (v_rx_byte == COMM_VISION_HDR1)
        {
            v_frame[0] = COMM_VISION_HDR1;
            v_used = 1U;
        }
        else
        {
            v_used = 0U;
        }
    }
    else
    {
        v_frame[v_used++] = v_rx_byte;
        if (v_used == COMM_VISION_FRAME_LEN)
        {
            uint8_t found = v_frame[2];
            int8_t  err_x = (int8_t)v_frame[3];
            uint8_t prox_y = v_frame[4];
            if (found <= 1U && err_x >= -100 && err_x <= 100 && prox_y <= 100U &&
                v_frame[5] == COMM_VisionChecksum(found, err_x, prox_y))
            {
                v_found = found;
                v_err_x = err_x;
                v_prox_y = prox_y;
                v_pending = 1U;
            }
            v_used = 0U;
        }
    }
    HAL_UART_Receive_IT(&VISION_USART, &v_rx_byte, 1);
}

void COMM_VisionForward(uint8_t unlocked)
{
    if (VISION_USART.RxState == HAL_UART_STATE_READY)
    {
        HAL_UART_Receive_IT(&VISION_USART, &v_rx_byte, 1);
    }

    if (!v_pending) return;

    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    uint8_t has_new = v_pending;
    uint8_t found = v_found;
    int8_t  err_x = v_err_x;
    uint8_t prox_y = v_prox_y;
    v_pending = 0U;
    __set_PRIMASK(mask);

    if (!has_new) return;
    if (unlocked && COMM_ConfirmedState() == COMM_UNLOCK)
    {
        COMM_SendVision(found, err_x, prox_y);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
    if (uart == &ESP01S_USART)
    {
        // 防止 USART1 偶发 ORE 溢出后彻底停止接收 MQTT 下发指令
        HAL_UART_Receive_IT(uart, &ESP01S_ReceiveHandle.rx_byte, 1);
        return;
    }
    if (uart == &VISION_USART)
    {
        // 防止 USART3 偶发溢出后停止接收 K230 视觉帧
        v_used = 0U;
        HAL_UART_Receive_IT(uart, &v_rx_byte, 1);
        return;
    }
    if (uart != &COMM_USART) return;
    used = 0;
    // 不因单字节偶发串口错误立即清零 confirmed（防止误拦截紧随其后的遥控指令），真正断线由 2000ms 超时兜底
    HAL_UART_Receive_IT(uart, &rx_byte, 1);
}

