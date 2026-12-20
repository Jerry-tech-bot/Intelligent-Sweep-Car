#ifndef __HCSR04_H
#define __HCSR04_H

#include "main.h"
#include "system.h"
#include "tim.h"

#define HCSR04_ID_1     0
#define HCSR04_ID_2     1
#define HCSR04_NUM      2

void HCSR04_Init(void);
void HCSR04_Update(void);
void HCSR04_EXTI_Callback(uint16_t GPIO_Pin);
float HCSR04_GetDistanceById(uint8_t id);
float HCSR04_GetDistance(void);

#endif
