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
#define COMM_ACK 0x80U
#define COMM_SYNC_MS 500U
#define COMM_TIMEOUT_MS 2000U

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

#endif
