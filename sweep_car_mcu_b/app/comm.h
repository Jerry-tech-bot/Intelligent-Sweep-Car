#ifndef __COMM_H
#define __COMM_H

#include "main.h"
#include "usart.h"

#include "../../car_protocol.h"

extern char RxFlag;
void COMM_Sync(uint8_t unlocked);
uint8_t COMM_ConfirmedState(void);
void COMM_GetStats(uint32_t *sent, uint32_t *acks, uint8_t *target);

void COMM_Init();
void COMM_Transmit(uint8_t cmd);
void COMM_Receive();
void COMM_VisionInit(void);
void COMM_VisionReceive(void);
void COMM_VisionForward(uint8_t unlocked);

#endif
