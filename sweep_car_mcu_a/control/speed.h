#ifndef __SPEED_H
#define __SPEED_H

#include "motor.h"
#include "encoder.h"
#include "pid.h"

void SPEED_Init();
void SPEED_Reset(void);
void SPEED_SetTarget(float target_l, float target_r);
void SPEED_Control();
void SPEED_Loop(float target_l, float target_r);

#endif
