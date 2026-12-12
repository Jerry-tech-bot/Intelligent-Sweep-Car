#include "hcsr04.h"

/*
#define HCSR04_TRIG_Pin GPIO_PIN_4
#define HCSR04_TRIG_GPIO_Port GPIOB
#define HCSR04_ECHO_Pin GPIO_PIN_5
#define HCSR04_ECHO_GPIO_Port GPIOB
*/

/*卡尔曼滤波数值配置*/
float P=1;
float P_;  //对应公式中的p'
float X=0;
float X_;  //X'
float K=0;
float Q=0.01;//噪声
//float R=0.2;  //R如果很大，更相信预测值，那么传感器反应就会迟钝，反之相反
float R=0.2;
/*卡尔曼函数*/
float KLM(float Z)
{
  X_=X+0;
  P_=P+Q;
  K=P_/(P_+R);
  X=X_+K*(Z-X_);
  P=P_-K*P_;
  return X;
}

void HCSR04_Init(){
	HAL_GPIO_WritePin(HCSR04_TRIG_GPIO_Port,HCSR04_TRIG_Pin,0);
	HAL_GPIO_WritePin(HCSR04_ECHO_GPIO_Port,HCSR04_ECHO_Pin,0);
}

float HCSR04_GetDistance(){
	uint16_t cnt = 0;
	uint16_t timeout = 0;
	float distance = 0;
	
	
	HAL_GPIO_WritePin(HCSR04_TRIG_GPIO_Port,HCSR04_TRIG_Pin,1);
	Delay_us(15);
	HAL_GPIO_WritePin(HCSR04_TRIG_GPIO_Port,HCSR04_TRIG_Pin,0);
	
	
	while(HAL_GPIO_ReadPin(HCSR04_ECHO_GPIO_Port,HCSR04_ECHO_Pin)!=1);
	HAL_TIM_Base_Start(&HCSR04_TIM);
	
	while(HAL_GPIO_ReadPin(HCSR04_ECHO_GPIO_Port,HCSR04_ECHO_Pin)!=0);
	HAL_TIM_Base_Stop(&HCSR04_TIM);
	
	cnt = __HAL_TIM_GetCounter(&HCSR04_TIM);
	__HAL_TIM_SetCounter(&HCSR04_TIM,0);
	distance = (float)cnt * 0.017f;
	distance = KLM(distance);
	return distance;
}

