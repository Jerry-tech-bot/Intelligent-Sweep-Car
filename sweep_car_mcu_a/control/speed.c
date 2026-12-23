#include "speed.h"

#define SPEED_KP 0.1
#define SPEED_KI 0.05
#define SPEED_KD 0.05
#define SPEED_MAX_OUTPUT 95
#define SPEED_MAX_INTEGRAL 1000.0

PID PID_Left_Speed;
PID PID_Right_Speed;

static float Target_Left_Speed;
static float Target_Right_Speed;
static uint8_t Left_Zero_Idle_Cnt;
static uint8_t Right_Zero_Idle_Cnt;

void SPEED_Init(){
	PID_Init(&PID_Left_Speed, SPEED_KP, SPEED_KI, SPEED_KD, SPEED_MAX_OUTPUT, SPEED_MAX_INTEGRAL);
	PID_Init(&PID_Right_Speed, SPEED_KP, SPEED_KI, SPEED_KD, SPEED_MAX_OUTPUT, SPEED_MAX_INTEGRAL);
	Left_Zero_Idle_Cnt = 0;
	Right_Zero_Idle_Cnt = 0;
}

void SPEED_Reset(void){
	PID_ResetState(&PID_Left_Speed);
	PID_ResetState(&PID_Right_Speed);
	Target_Left_Speed = 0.0f;
	Target_Right_Speed = 0.0f;
	Left_Zero_Idle_Cnt = 0;
	Right_Zero_Idle_Cnt = 0;
}

void SPEED_SetTarget(float target_l, float target_r){
	Target_Left_Speed = target_l;
	Target_Right_Speed = target_r;
}

void SPEED_Control(){
	float out_left = PID_Incremental_Update(&PID_Left_Speed, Target_Left_Speed, ENCODER_GetLeftSpeed());
	float out_right = PID_Incremental_Update(&PID_Right_Speed, Target_Right_Speed, ENCODER_GetRightSpeed());
	MOTOR_SetSpeed(out_left, out_right);
}

void SPEED_Loop(float target_l, float target_r){
	float actual_l = ENCODER_GetLeftSpeed();
	float actual_r = ENCODER_GetRightSpeed();
	float out_left = PID_Incremental_Update(&PID_Left_Speed, target_l, actual_l);
	float out_right = PID_Incremental_Update(&PID_Right_Speed, target_r, actual_r);

	// 目标速度为 0 且车轮连续静止 >= 50ms 时清除增量式 PID 残留输出，防止电机静止啸叫/发热
	if (target_l == 0.0f && actual_l > -0.5f && actual_l < 0.5f) {
		if (Left_Zero_Idle_Cnt < 5U) Left_Zero_Idle_Cnt++;
		if (Left_Zero_Idle_Cnt >= 5U) {
			PID_ResetState(&PID_Left_Speed);
			out_left = 0.0f;
		}
	} else {
		Left_Zero_Idle_Cnt = 0;
	}

	if (target_r == 0.0f && actual_r > -0.5f && actual_r < 0.5f) {
		if (Right_Zero_Idle_Cnt < 5U) Right_Zero_Idle_Cnt++;
		if (Right_Zero_Idle_Cnt >= 5U) {
			PID_ResetState(&PID_Right_Speed);
			out_right = 0.0f;
		}
	} else {
		Right_Zero_Idle_Cnt = 0;
	}

	MOTOR_SetSpeed(out_left, out_right);
}