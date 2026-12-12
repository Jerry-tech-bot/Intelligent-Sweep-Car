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

void SPEED_Init(){
	PID_Init(&PID_Left_Speed, SPEED_KP, SPEED_KI, SPEED_KD, SPEED_MAX_OUTPUT, SPEED_MAX_INTEGRAL);
	PID_Init(&PID_Right_Speed, SPEED_KP, SPEED_KI, SPEED_KD, SPEED_MAX_OUTPUT, SPEED_MAX_INTEGRAL);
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
	float out_left = PID_Incremental_Update(&PID_Left_Speed, target_l, ENCODER_GetLeftSpeed());
	float out_right = PID_Incremental_Update(&PID_Right_Speed, target_r, ENCODER_GetRightSpeed());
	MOTOR_SetSpeed(out_left, out_right);
}