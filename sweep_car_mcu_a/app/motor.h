#ifndef __MOTOR_H
#define __MOTOR_H

#include "main.h"
#include "tim.h"

void MOTOR_Init();
void MOTOR_SetSpeed(float left_speed, float right_speed);

#endif
