#include "angle.h"

#define ANGLE_KP 3
#define ANGLE_KI 0
#define ANGLE_KD 0
#define ANGLE_MAX_OUTPUT 300
#define ANGLE_MAX_INTEGRAL 2000

PID PID_Angle;

static float Target_Angle = 0.0;
static EulerAngles_t euler;

void ANGLE_Init(){
	PID_Init(&PID_Angle, ANGLE_KP, ANGLE_KI, ANGLE_KD, ANGLE_MAX_OUTPUT, ANGLE_MAX_INTEGRAL);
}

void ANGLE_Control(){
	MPU6050_GetEuler(&euler);
	float current_yaw = euler.yaw;
	
	float error = Target_Angle - current_yaw;
//	if(error > 180.0f) Target_Angle -= 360;
//	if(error < -180.0f) Target_Angle += 360;
	if (error > 180.0f)  error -= 360.0f;
	if (error < -180.0f) error += 360.0f;
    
	// 重新构造 current_yaw，让 PID 算法只看到最小偏差
	current_yaw = Target_Angle - error;
	
	float differential = PID_Positional_Update(&PID_Angle, Target_Angle, current_yaw);
	
	if(fabs(error) < 3) differential = 0;
	
	float target_left_speed = - differential;
	float target_right_speed = differential;
	
	SPEED_SetTarget(target_left_speed, target_right_speed);
	
	SPEED_Control();
}

void ANGLE_SetTarget(float target_angle){
	Target_Angle = target_angle;
}

float ANGLE_Loop(float target_angle){
	MPU6050_GetEuler(&euler);
	float current_angle = euler.yaw;
	
	float error = target_angle - current_angle;
	if (error > 180.0f)  error -= 360.0f;
	if (error < -180.0f) error += 360.0f;
	
	float adjusted_angle = target_angle - error;   // 让 PID 只看到最小偏差
	float target_differential = PID_Positional_Update(&PID_Angle, target_angle, adjusted_angle);
	
	if(fabsf(error) < 3) target_differential = 0;
	
	return target_differential;
}