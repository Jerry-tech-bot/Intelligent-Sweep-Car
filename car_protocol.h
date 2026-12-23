#ifndef CAR_PROTOCOL_H
#define CAR_PROTOCOL_H

#include <stdint.h>

#define FORWARD 1
#define BACKWARD 2
#define STOP 3
#define LEFT 4
#define RIGHT 5
#define COMM_UNLOCK 0x06U
#define COMM_LOCK 0x07U
#define START_SWEEP 8
#define STOP_SWEEP 9
#define COMM_ACK 0x80U
#define COMM_SYNC_MS 500U
#define COMM_TIMEOUT_MS 2000U
#define COMM_VISION_HDR1 0xAAU
#define COMM_VISION_HDR2 0x55U
#define COMM_VISION_FRAME_LEN 6U

static inline HAL_StatusTypeDef COMM_SendState(uint8_t state)
{
    uint8_t frame[] = {state, (uint8_t)~state, 0x0D, 0x0A};
    return HAL_UART_Transmit(&COMM_USART, frame, sizeof(frame), 10);
}

static inline uint8_t COMM_StateValid(uint8_t state, uint8_t check)
{
    return (state == COMM_UNLOCK || state == COMM_LOCK) &&
           (uint8_t)(state ^ check) == 0xFFU;
}

static inline uint8_t COMM_VisionChecksum(uint8_t found, int8_t err_x, uint8_t prox_y)
{
    return (uint8_t)(found ^ (uint8_t)err_x ^ prox_y);
}

static inline HAL_StatusTypeDef COMM_SendVision(uint8_t found, int8_t err_x, uint8_t prox_y)
{
    uint8_t f = found ? 1U : 0U;
    uint8_t frame[COMM_VISION_FRAME_LEN] = {
        COMM_VISION_HDR1,
        COMM_VISION_HDR2,
        f,
        (uint8_t)err_x,
        prox_y,
        COMM_VisionChecksum(f, err_x, prox_y)
    };
    return HAL_UART_Transmit(&COMM_USART, frame, sizeof(frame), 10);
}

#endif
