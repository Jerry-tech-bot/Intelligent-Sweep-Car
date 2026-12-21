#include "comm.h"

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

void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
    if (uart != &COMM_USART) return;
    used = 0;
    confirmed = 0;
    HAL_UART_Receive_IT(uart, &rx_byte, 1);
}

