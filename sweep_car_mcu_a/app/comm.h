#ifndef __COMM_H
#define __COMM_H

#include "main.h"
#include "usart.h"

#define FORWARD 1
#define BACKWARD 2
#define STOP 3
#define LEFT 4
#define RIGHT 5

extern char RxFlag;

void COMM_Init();
void COMM_Transmit();
void COMM_Receive();
void COMM_Process();

#endif
