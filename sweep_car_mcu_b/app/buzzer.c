#include "buzzer.h"

void BUZZER_Init(){
	
}

void BUZZER_ON(){
	HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, 0);
}

void BUZZER_OFF(){
	HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, 1);
}