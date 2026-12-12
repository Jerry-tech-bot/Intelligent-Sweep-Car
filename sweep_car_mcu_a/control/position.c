#include "position.h"

#define POSITION_KP 1.0
#define POSITION_KI 0.00
#define POSITION_KD 0.00
#define POSITION_MAX_OUTPUT 600
#define POSITION_MAX_INTEGRAL 2000

PID PID_Left_Position;
PID PID_Right_Position;
PID PID_Position;

static float Target_Left_Position = 0.0;
static float Target_Right_Position = 0.0;

void POSITION_Init(){
	PID_Init(&PID_Left_Position, POSITION_KP, POSITION_KI, POSITION_KD, POSITION_MAX_OUTPUT, POSITION_MAX_INTEGRAL);
	PID_Init(&PID_Right_Position, POSITION_KP, POSITION_KI, POSITION_KD, POSITION_MAX_OUTPUT, POSITION_MAX_INTEGRAL);
	PID_Init(&PID_Position, POSITION_KP, POSITION_KI, POSITION_KD, POSITION_MAX_OUTPUT, POSITION_MAX_INTEGRAL);
}

void POSITION_Control(){
	float target_left_speed = PID_Positional_Update(&PID_Left_Position, Target_Left_Position, ENCODER_GetLeftDistance());
	float target_right_speed = PID_Positional_Update(&PID_Right_Position, Target_Right_Position, ENCODER_GetRightDistance());
	
	if(fabs(Target_Left_Position - ENCODER_GetLeftDistance()) < 5) target_left_speed = 0;
	if(fabs(Target_Right_Position - ENCODER_GetRightDistance()) < 5) target_right_speed = 0;
	
	SPEED_SetTarget(target_left_speed,target_right_speed);
	SPEED_Control();
}

void POSITION_SetTarget(float target_left_position, float target_right_position){
	Target_Left_Position = target_left_position;
	Target_Right_Position = target_right_position;
}

float POSITION_Loop(float target_position){
	float actual_distance = (ENCODER_GetLeftDistance() + ENCODER_GetRightDistance()) / 2;
	float target_speed = PID_Positional_Update(&PID_Position, target_position, actual_distance);
	if(fabs(target_position - actual_distance) < 5) target_speed = 0.0;
	return target_speed;
}