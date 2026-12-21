#include "comm.h"
#include "encoder.h"
#include "mpu6050_plus.h"
#include "control.h"
#include "motor.h"
#include "brush.h"

static uint8_t rx_byte;
static uint8_t frame[4];
static uint8_t used;
static volatile uint8_t pending_state;
static volatile uint8_t pending_command;
static volatile uint32_t state_tick;
static volatile uint8_t unlocked;
static volatile uint32_t last_sync;
static volatile COMM_RxStatus rx_status;

COMM_RxStatus COMM_GetRxStatus(void)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    COMM_RxStatus status = rx_status;
    __set_PRIMASK(mask);
    return status;
}

void COMM_Init(void)
{
    HAL_UART_Receive_IT(&COMM_USART, &rx_byte, 1);
}

void COMM_Transmit(void)
{
    uint8_t telemetry[] = {(uint8_t)ENCODER_GetSpeed(), (uint8_t)ENCODER_GetDistance(),
                           (uint8_t)MPU6050_GetEulerYaw(), 0x0D, 0x0A};
    HAL_UART_Transmit(&COMM_USART, telemetry, sizeof(telemetry), 10);
}

uint8_t COMM_IsUnlocked(void)
{
    return unlocked && pending_state != COMM_LOCK && HAL_GetTick() - last_sync < COMM_TIMEOUT_MS;
}

void COMM_Receive(void)
{
    static uint32_t last_byte;
    uint32_t now = HAL_GetTick();
    if (now - last_byte > 20U) used = 0;
    last_byte = now;
    frame[used++] = rx_byte;
    if (used >= 2 && rx_byte == 0x0A && frame[used - 2] == 0x0D)
    {
        uint8_t cmd = frame[0];
        if (used == 4 && COMM_StateValid(cmd, frame[1]))
        {
            rx_status.state = cmd;
            rx_status.state_tick = now;
            rx_status.state_count++;
            if (pending_state != COMM_LOCK)
            {
                pending_state = cmd;
                state_tick = now;
                if (cmd == COMM_LOCK)
                    pending_command = STOP;
            }
        }
        else if (used == 3 && cmd >= FORWARD && cmd <= RIGHT)
        {
            rx_status.command = cmd;
            if (cmd == STOP || (COMM_IsUnlocked() && pending_command != STOP))
                pending_command = cmd;
        }
        used = 0;
    }
    if (used == sizeof(frame))
        used = 0;
    HAL_UART_Receive_IT(&COMM_USART, &rx_byte, 1);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
    if (uart != &COMM_USART) return;
    used = 0;
    pending_state = COMM_LOCK;
    pending_command = STOP;
    HAL_UART_Receive_IT(uart, &rx_byte, 1);
}

static void stop_drive(void)
{
    CONTROL_Clean();
    MOTOR_SetSpeed(0, 0);
    BRUSH_SetSpeed(0, 0);
}

void COMM_Process(void)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    uint8_t state = pending_state;
    uint8_t command = pending_command;
    uint32_t received = state_tick;
    pending_state = 0;
    pending_command = 0;
    __set_PRIMASK(mask);

    if (unlocked && HAL_GetTick() - last_sync >= COMM_TIMEOUT_MS)
    {
        unlocked = 0;
        command = STOP;
    }
    if (state)
    {
        last_sync = received;
        unlocked = state == COMM_UNLOCK && HAL_GetTick() - received < COMM_TIMEOUT_MS;
        if (!unlocked) command = STOP;
    }
    if (command == STOP)
        stop_drive();
    if (state)
        COMM_SendState(COMM_ACK | (unlocked ? COMM_UNLOCK : COMM_LOCK));

    if (!COMM_IsUnlocked()) return;
    switch (command)
    {
        case FORWARD:  CONTROL_GoStraight(200); break;
        case BACKWARD: CONTROL_GoStraight(-200); break;
        case LEFT:     CONTROL_TurnSpeed(120); break;
        case RIGHT:    CONTROL_TurnSpeed(-120); break;
    }
}
