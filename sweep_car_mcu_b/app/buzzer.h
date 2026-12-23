#ifndef __BUZZER_H
#define __BUZZER_H

#include "main.h"

/* 烟雾与温度报警阈值 */
#define BUZZER_SMOKE_ALARM_PPM   10.0f  // 烟雾浓度超过 10 ppm 报警
#define BUZZER_TEMP_ALARM_C      50.0f  // 温度超过 50 ℃ 报警

void BUZZER_Init(void);
void BUZZER_ON(void);
void BUZZER_OFF(void);
uint8_t BUZZER_AlarmCheck(float smoke_ppm, float temp_c);

#endif
