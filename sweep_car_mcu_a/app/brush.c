#include "brush.h"

#define BRUSH_TIM htim2
#define BRUSH_PWMA_CHANNEL TIM_CHANNEL_2
#define BRUSH_PWMB_CHANNEL TIM_CHANNEL_3
/*
#define BRUSH_AIN1_Pin GPIO_PIN_13
#define BRUSH_AIN1_GPIO_Port GPIOC
#define BRUSH_AIN2_Pin GPIO_PIN_14
#define BRUSH_AIN2_GPIO_Port GPIOC
*/

void BRUSH_Init(){
	HAL_TIM_PWM_Start(&BRUSH_TIM, BRUSH_PWMA_CHANNEL);
	HAL_TIM_PWM_Start(&BRUSH_TIM, BRUSH_PWMB_CHANNEL);
}

void BRUSH_SetSpeed(float left_speed, float right_speed){
	if(left_speed > 0 || right_speed > 0){
		HAL_GPIO_WritePin(BRUSH_AIN1_GPIO_Port,BRUSH_AIN1_Pin,0);
		HAL_GPIO_WritePin(BRUSH_AIN2_GPIO_Port,BRUSH_AIN2_Pin,1);
	}
	else if(left_speed < 0 || right_speed < 0){
		HAL_GPIO_WritePin(BRUSH_AIN1_GPIO_Port,BRUSH_AIN1_Pin,1);
		HAL_GPIO_WritePin(BRUSH_AIN2_GPIO_Port,BRUSH_AIN2_Pin,0);
		left_speed = - left_speed;
		right_speed = - right_speed;
	}
	else{
		HAL_GPIO_WritePin(BRUSH_AIN1_GPIO_Port,BRUSH_AIN1_Pin,1);
		HAL_GPIO_WritePin(BRUSH_AIN2_GPIO_Port,BRUSH_AIN2_Pin,1);
	}
	
	if(left_speed > 100) left_speed = 100;
	if(right_speed >100) right_speed = 100;
	__HAL_TIM_SetCompare(&BRUSH_TIM,BRUSH_PWMA_CHANNEL,left_speed);
	__HAL_TIM_SetCompare(&BRUSH_TIM,BRUSH_PWMB_CHANNEL,right_speed);
}