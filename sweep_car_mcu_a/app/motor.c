#include "motor.h"

/*
#define MOTOR_TIM htim2
#define MOTOR_PWMA_CHANNEL TIM_CHANNEL_1
#define MOTOR_PWMB_CHANNEL TIM_CHANNEL_4
#define MOTOR_AIN1_Pin GPIO_PIN_4
#define MOTOR_AIN1_GPIO_Port GPIOA
#define MOTOR_AIN2_Pin GPIO_PIN_5
#define MOTOR_AIN2_GPIO_Port GPIOA
#define MOTOR_BIN1_Pin GPIO_PIN_0
#define MOTOR_BIN1_GPIO_Port GPIOB
#define MOTOR_BIN2_Pin GPIO_PIN_1
#define MOTOR_BIN2_GPIO_Port GPIOB
*/

void MOTOR_Init(){
	HAL_TIM_PWM_Start(&MOTOR_TIM,MOTOR_PWMA_CHANNEL);
	HAL_TIM_PWM_Start(&MOTOR_TIM,MOTOR_PWMB_CHANNEL);
	MOTOR_SetSpeed(0,0);
}

void MOTOR_SetSpeed(float left_speed, float right_speed){
	if(left_speed>0){
		HAL_GPIO_WritePin(MOTOR_AIN1_GPIO_Port,MOTOR_AIN1_Pin,0);
		HAL_GPIO_WritePin(MOTOR_AIN2_GPIO_Port,MOTOR_AIN2_Pin,1);
	}
	else if(left_speed<0){
		HAL_GPIO_WritePin(MOTOR_AIN1_GPIO_Port,MOTOR_AIN1_Pin,1);
		HAL_GPIO_WritePin(MOTOR_AIN2_GPIO_Port,MOTOR_AIN2_Pin,0);
		left_speed = -left_speed;
	}
	else{
		HAL_GPIO_WritePin(MOTOR_AIN1_GPIO_Port,MOTOR_AIN1_Pin,1);
		HAL_GPIO_WritePin(MOTOR_AIN2_GPIO_Port,MOTOR_AIN2_Pin,1);
	}
	
	if(right_speed>0){
		HAL_GPIO_WritePin(MOTOR_BIN1_GPIO_Port,MOTOR_BIN1_Pin,1);
		HAL_GPIO_WritePin(MOTOR_BIN2_GPIO_Port,MOTOR_BIN2_Pin,0);
	}
	else if(right_speed<0){
		HAL_GPIO_WritePin(MOTOR_BIN1_GPIO_Port,MOTOR_BIN1_Pin,0);
		HAL_GPIO_WritePin(MOTOR_BIN2_GPIO_Port,MOTOR_BIN2_Pin,1);
		right_speed = -right_speed;
	}
	else{
		HAL_GPIO_WritePin(MOTOR_BIN1_GPIO_Port,MOTOR_BIN1_Pin,1);
		HAL_GPIO_WritePin(MOTOR_BIN2_GPIO_Port,MOTOR_BIN2_Pin,1);
	}
	
	if(left_speed > 100) left_speed = 100;
	if(right_speed >100) right_speed = 100;
	__HAL_TIM_SetCompare(&MOTOR_TIM,MOTOR_PWMA_CHANNEL,left_speed);
	__HAL_TIM_SetCompare(&MOTOR_TIM,MOTOR_PWMB_CHANNEL,right_speed);
}