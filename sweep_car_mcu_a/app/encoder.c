#include "encoder.h"

/*
#define ENCODER_E1_TIM htim1
#define ENCODER_E1A_CHANNEL TIM_CHANNEL_1
#define ENCODER_E1B_CHANNEL TIM_CHANNEL_2
#define ENCODER_E2_TIM htim3
#define ENCODER_E2B_CHANNEL TIM_CHANNEL_2
#define ENCODER_E2A_CHANNEL TIM_CHANNEL_1
*/

float Left_Speed = 0.0;
float Right_Speed = 0.0;

float Left_Distance = 0.0;
float Right_Distance = 0.0;

#define WHEEL_DIAMETER 0.065f
#define ENCODER_LINE 11
#define GEAR_RATIO 21.3f
#define SAMPLE_PERIOD 0.01f
#define PI 3.1415926f

// 滤波系数：0.0~1.0之间，值越小越平滑抗抖，值越大响应越灵敏
// #define FILTER_ALPHA   0.99f

void ENCODER_Init(){
	HAL_TIM_Encoder_Start(&ENCODER_E1_TIM,TIM_CHANNEL_ALL);
	__HAL_TIM_SetCounter(&ENCODER_E1_TIM,0);
	HAL_TIM_Encoder_Start(&ENCODER_E2_TIM,TIM_CHANNEL_ALL);
	__HAL_TIM_SetCounter(&ENCODER_E2_TIM,0);
}

void ENCODER_Update(){
	int16_t E1_cnt = __HAL_TIM_GetCounter(&ENCODER_E1_TIM);
	int16_t E2_cnt = __HAL_TIM_GetCounter(&ENCODER_E2_TIM);
	static int32_t E1_sum_cnt;
	static int32_t E2_sum_cnt;
	E1_sum_cnt += E1_cnt;
	E2_sum_cnt += E2_cnt;
	__HAL_TIM_SetCounter(&ENCODER_E1_TIM,0);
	__HAL_TIM_SetCounter(&ENCODER_E2_TIM,0);
	
	float left_rps = (float)E1_cnt / (ENCODER_LINE * 4 * GEAR_RATIO) * (60 / SAMPLE_PERIOD);
	float right_rps = (float)E2_cnt / (ENCODER_LINE * 4 * GEAR_RATIO) * (60 / SAMPLE_PERIOD);
	
	Left_Speed = (left_rps / 60) * PI * WHEEL_DIAMETER * 1000; // 换算成mm/s
	Right_Speed = (right_rps / 60) * PI * WHEEL_DIAMETER * 1000; // 换算成mm/s
	
	Left_Distance = (float)E1_sum_cnt / (ENCODER_LINE * 4 * GEAR_RATIO) * PI * WHEEL_DIAMETER * 1000; // 换算成mm
	Right_Distance = (float)E2_sum_cnt / (ENCODER_LINE * 4 * GEAR_RATIO) * PI * WHEEL_DIAMETER * 1000; // 换算成mm
}

float ENCODER_GetLeftSpeed(){
	return Left_Speed;
}

float ENCODER_GetRightSpeed(){
	return Right_Speed;
}

float ENCODER_GetSpeed(){
	return (Left_Speed + Right_Speed) / 2;
}

float ENCODER_GetLeftDistance(){
	return Left_Distance;
}

float ENCODER_GetRightDistance(){
	return Right_Distance;
}

float ENCODER_GetDistance(){
	return (Left_Distance + Right_Distance) / 2;
}