#ifndef __BRUSH_H
#define __BRUSH_H

#include "main.h"
#include "tim.h"

/* 360 度连续旋转舵机参数（单位: us，周期 20000us = 50Hz） */
#define BRUSH_SERVO_PERIOD_US   20000U
#define BRUSH_SERVO_MIN_US      500U
#define BRUSH_SERVO_MAX_US      2500U

/* 左右舵机停转中位脉宽（如 1500us 仍有轻微慢转，可在此微调 ±10~30us） */
#define BRUSH_LEFT_STOP_US      1500U
#define BRUSH_RIGHT_STOP_US     1500U

void BRUSH_Init(void);
void BRUSH_SetSpeed(float left_speed, float right_speed);
void BRUSH_SetPulse(uint16_t left_us, uint16_t right_us);
void BRUSH_Stop(void);
void BRUSH_TIM_OC_Callback(TIM_HandleTypeDef *htim);

#endif
