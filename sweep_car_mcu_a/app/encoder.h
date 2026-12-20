#ifndef __ENCODER_H
#define __ENCODER_H

#include "main.h"
#include "tim.h"

void ENCODER_Init();
void ENCODER_Update();
float ENCODER_GetLeftSpeed();
float ENCODER_GetRightSpeed();
float ENCODER_GetSpeed();
float ENCODER_GetLeftDistance();
float ENCODER_GetRightDistance();
float ENCODER_GetDistance();

#endif
