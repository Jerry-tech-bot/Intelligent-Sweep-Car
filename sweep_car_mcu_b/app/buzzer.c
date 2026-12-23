#include "buzzer.h"

void BUZZER_Init(void)
{
    BUZZER_OFF();
}

/* 有源蜂鸣器低电平发声 */
void BUZZER_ON(void)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
}

void BUZZER_OFF(void)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);
}

/*
 * 烟雾 / 温度超限报警检测：
 *   smoke_ppm > 10 ppm 或 temp_c > 50 ℃ 时蜂鸣器响，返回 1；
 *   恢复正常后关闭蜂鸣器，返回 0。
 */
uint8_t BUZZER_AlarmCheck(float smoke_ppm, float temp_c)
{
    if (smoke_ppm > BUZZER_SMOKE_ALARM_PPM || temp_c > BUZZER_TEMP_ALARM_C)
    {
        BUZZER_ON();
        return 1U;
    }

    BUZZER_OFF();
    return 0U;
}
