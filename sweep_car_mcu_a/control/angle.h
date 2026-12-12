#ifndef __ANGLE_H
#define __ANGLE_H

#include "speed.h"
#include "mpu6050_plus.h"

void ANGLE_Init();
void ANGLE_Control();
void ANGLE_SetTarget(float target_angle);
float ANGLE_Loop(float target_angle);

#endif
