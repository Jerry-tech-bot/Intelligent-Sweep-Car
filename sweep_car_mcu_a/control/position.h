#ifndef __POSITION_H
#define __POSITION_H

#include "speed.h"
#include <math.h>

void POSITION_Init();
void POSITION_Control();
void POSITION_SetTarget(float target_left_position, float target_right_position);
float POSITION_Loop(float target_position);

#endif
