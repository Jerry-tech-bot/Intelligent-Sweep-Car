#ifndef __COMM_H
#define __COMM_H

#include "main.h"
#include "usart.h"

#include "../../car_protocol.h"

typedef struct {
    uint32_t state_count;
    uint32_t state_tick;
    uint8_t state;
    uint8_t command;
} COMM_RxStatus;

COMM_RxStatus COMM_GetRxStatus(void);
uint8_t COMM_IsUnlocked(void);
uint8_t COMM_IsSweeping(void);
uint8_t COMM_HasStopRequest(void);

void COMM_Init();
void COMM_Transmit();
void COMM_Receive();
void COMM_Process();

#endif
