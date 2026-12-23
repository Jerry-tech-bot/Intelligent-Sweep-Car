#include "comm.h"
#include "encoder.h"
#include "mpu6050_plus.h"
#include "control.h"
#include "avoid.h"
#include "motor.h"
#include "brush.h"

#define SWEEP_BRUSH_SPEED   50.0f   // 开始清扫时边刷舵机速度（左正右负）
#define SWEEP_CRUISE_SPEED  100.0f  // 自动避障清扫巡航速度 (100 mm/s = 0.1 m/s)

static uint8_t rx_byte;
static uint8_t frame[8];
static uint8_t used;
static volatile uint8_t pending_state;
static volatile uint8_t pending_command;
static volatile uint32_t state_tick;
static volatile uint8_t pending_vision;
static volatile uint8_t v_found;
static volatile int8_t  v_err_x;
static volatile uint8_t v_prox_y;
static volatile uint8_t unlocked;
static volatile uint32_t last_sync;
static volatile COMM_RxStatus rx_status;
static uint8_t sweeping;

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

uint8_t COMM_IsSweeping(void)
{
    return sweeping && COMM_IsUnlocked();
}

uint8_t COMM_HasStopRequest(void)
{
    return pending_command == STOP || pending_command == STOP_SWEEP || pending_state == COMM_LOCK;
}

static uint8_t is_motion_command(uint8_t cmd)
{
    return (cmd >= FORWARD && cmd <= RIGHT) || cmd == START_SWEEP || cmd == STOP_SWEEP;
}

static uint8_t is_stop_command(uint8_t cmd)
{
    return cmd == STOP || cmd == STOP_SWEEP;
}

void COMM_Receive(void)
{
    static uint32_t last_byte;
    uint32_t now = HAL_GetTick();
    if (now - last_byte > 20U) used = 0;
    last_byte = now;
    frame[used++] = rx_byte;

    // 6 字节定长视觉帧: AA 55 found err_x prox_y chk（无 0D 0A 帧尾，避免载荷字节误切帧）
    if (frame[0] == COMM_VISION_HDR1)
    {
        if (used == 2U && frame[1] != COMM_VISION_HDR2)
        {
            if (rx_byte == COMM_VISION_HDR1)
            {
                frame[0] = COMM_VISION_HDR1;
                used = 1U;
            }
            else
            {
                used = 0U;
            }
        }
        else if (used == COMM_VISION_FRAME_LEN)
        {
            uint8_t found = frame[2];
            int8_t  err_x = (int8_t)frame[3];
            uint8_t prox_y = frame[4];
            if (found <= 1U && err_x >= -100 && err_x <= 100 && prox_y <= 100U &&
                frame[5] == COMM_VisionChecksum(found, err_x, prox_y))
            {
                v_found = found;
                v_err_x = err_x;
                v_prox_y = prox_y;
                pending_vision = 1U;
            }
            used = 0U;
        }
    }
    else
    {
        if (used >= 2U && rx_byte == 0x0AU && frame[used - 2U] == 0x0DU)
        {
            uint8_t cmd = frame[0];
            if (used == 4U && COMM_StateValid(cmd, frame[1]))
            {
                rx_status.state = cmd;
                rx_status.state_tick = now;
                rx_status.state_count++;
                if (pending_state != COMM_LOCK)
                {
                    pending_state = cmd;
                    state_tick = now;
                    if (cmd == COMM_LOCK && unlocked)
                        pending_command = STOP;
                }
            }
            else if (used == 3U && is_motion_command(cmd))
            {
                rx_status.command = cmd;
                if (is_stop_command(cmd) || (COMM_IsUnlocked() && !is_stop_command(pending_command)))
                    pending_command = cmd;
            }
            used = 0U;
        }
        else if (used >= 4U)
        {
            used = 0U;
        }
    }

    if (used >= sizeof(frame))
        used = 0U;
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
    sweeping = 0;
    AVOID_Reset();
    CONTROL_Clean();
    CONTROL_ResetWiggleBase();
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
    uint8_t has_vision = pending_vision;
    uint8_t vf = v_found;
    int8_t  vex = v_err_x;
    uint8_t vpy = v_prox_y;
    pending_state = 0;
    pending_command = 0;
    pending_vision = 0;
    __set_PRIMASK(mask);

    uint8_t was_unlocked = unlocked;
    if (unlocked && HAL_GetTick() - last_sync >= COMM_TIMEOUT_MS)
    {
        unlocked = 0;
        command = STOP;
    }
    if (state)
    {
        last_sync = received;
        unlocked = state == COMM_UNLOCK && HAL_GetTick() - received < COMM_TIMEOUT_MS;
        if (!unlocked && was_unlocked) command = STOP;
    }
    if (is_stop_command(command))
        stop_drive();
    if (state)
        COMM_SendState(COMM_ACK | (unlocked ? COMM_UNLOCK : COMM_LOCK));

    if (!COMM_IsUnlocked()) return;
    switch (command)
    {
        case START_SWEEP:
            sweeping = 1;
            AVOID_Reset();
            BRUSH_SetSpeed(SWEEP_BRUSH_SPEED, -SWEEP_BRUSH_SPEED); // 左正右负
            break;
        case FORWARD:
            sweeping = 0;
            AVOID_Reset();
            BRUSH_SetSpeed(0, 0);
            CONTROL_GoStraight(200);
            break;
        case BACKWARD:
            sweeping = 0;
            AVOID_Reset();
            BRUSH_SetSpeed(0, 0);
            CONTROL_GoStraight(-200);
            break;
        case LEFT:
            sweeping = 0;
            AVOID_Reset();
            BRUSH_SetSpeed(0, 0);
            CONTROL_TurnSpeed(120);
            break;
        case RIGHT:
            sweeping = 0;
            AVOID_Reset();
            BRUSH_SetSpeed(0, 0);
            CONTROL_TurnSpeed(-120);
            break;
        default:
            break;
    }

    // 清扫模式下持续执行三传感器非阻塞自动避障 + K230 视觉主动追击清扫 (0.1 m/s)
    if (sweeping && COMM_IsUnlocked())
    {
        if (has_vision)
        {
            AVOID_UpdateVision(vf, vex, vpy);
        }
        AVOID_Update(SWEEP_CRUISE_SPEED);
    }
}
