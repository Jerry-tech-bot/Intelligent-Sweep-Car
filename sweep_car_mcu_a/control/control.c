#include "control.h"
#include "comm.h"

float V_Base;
float Differential;
float Target_Position;
float Target_Angle;
float Target_Speed;

uint8_t usePosition;
uint8_t useAngle;
uint8_t useControl;

void CONTROL_Init()
{
	useControl = 1;
	SPEED_Init();
	POSITION_Init();
	ANGLE_Init();
}

void CONTROL_Handle()
{
	if (!useControl)
		return;

	if (usePosition)
	{
		V_Base = POSITION_Loop(Target_Position);
		if (V_Base > 0 && V_Base > Target_Speed)
			V_Base = Target_Speed;
		if (V_Base < 0 && V_Base < -Target_Speed)
			V_Base = -Target_Speed;
	}

	if (useAngle)
		Differential = ANGLE_Loop(Target_Angle);

	float target_left_speed = V_Base - Differential;
	float target_right_speed = V_Base + Differential;
	SPEED_Loop(target_left_speed, target_right_speed);
}

void CONTROL_LockHold(void)
{
	if (!useControl)
		return;
	// 上锁状态下保持速度环目标为 0，外力推动时主动施加反向阻尼力矩锁轮
	SPEED_Loop(0.0f, 0.0f);
}

void CONTROL_Clean()
{
	usePosition = 0;
	useAngle = 0;
	V_Base = 0;
	Differential = 0.0;
	SPEED_Reset();
	Target_Position = ENCODER_GetDistance();
	Target_Angle = MPU6050_GetEulerYaw();
}

void CONTROL_Speed(float target_speed)
{
	usePosition = 0;
	useAngle = 0;
	V_Base = target_speed;
	Differential = 0.0f;
}

void CONTROL_TurnSpeed(float turn_speed)
{
	usePosition = 0;
	useAngle = 0;
	V_Base = 0;
	Differential = turn_speed;
}

void CONTROL_Drive(float v_base, float differential)
{
	usePosition = 0;
	useAngle = 0;
	V_Base = v_base;
	Differential = differential;
}

void CONTROL_Position(float target_position)
{
	usePosition = 1;
	useAngle = 0;
	Differential = 0.0f;
	Target_Position = target_position;
}

void CONTROL_Angle(float target_angle)
{
	usePosition = 0;
	useAngle = 1;
	Target_Angle = target_angle;
}

void CONTROL_GoStraight(float target_speed)
{
	usePosition = 0;
	useAngle = 1;

	EulerAngles_t euler;
	MPU6050_GetEuler(&euler);
	Target_Angle = euler.yaw;

	V_Base = target_speed;
}

void CONTROL_GoRelativePosition(float target_speed, float go_distance)
{
	usePosition = 1;
	useAngle = 1;

	Target_Angle = MPU6050_GetEulerYaw();
	Target_Position = ENCODER_GetDistance() + go_distance;
	Target_Speed = target_speed;

	while (fabs(ENCODER_GetDistance() - Target_Position) > 5);
	CONTROL_Clean();
}

void CONTROL_GoAbsolutePosition(float target_speed, float target_position)
{
	usePosition = 1;
	useAngle = 1;

	Target_Angle = MPU6050_GetEulerYaw();
	Target_Position = target_position;
	Target_Speed = target_speed;

	while (fabs(ENCODER_GetDistance() - Target_Position) > 5);
	CONTROL_Clean();
}

void CONTROL_TurnRelativeAngle(float turn_angle)
{
	usePosition = 0;
	useAngle = 1;
	V_Base = 0;

	if (turn_angle <= -360)
		turn_angle = turn_angle + ((int16_t)turn_angle / -360) * 360;
	if (turn_angle >= 360)
		turn_angle = turn_angle - ((int16_t)turn_angle / 360) * 360;

	EulerAngles_t euler;
	MPU6050_GetEuler(&euler);
	if (euler.yaw + turn_angle > -180 && euler.yaw + turn_angle < 180)
	{
		Target_Angle = euler.yaw + turn_angle;
	}
	else if (euler.yaw + turn_angle > 180)
	{
		Target_Angle = -180 + (euler.yaw + turn_angle - 180);
	}
	else if (euler.yaw + turn_angle < -180)
	{
		Target_Angle = 180 - (-180 - (euler.yaw + turn_angle));
	}

	while (fabs(euler.yaw - Target_Angle) > 3)
	{
		if (!COMM_IsUnlocked() || COMM_HasStopRequest())
			break;
		MPU6050_GetEuler(&euler);
	}
	CONTROL_Clean();
}

void CONTROL_TurnAbsoluteAngle(float target_angle)
{
	usePosition = 0;
	useAngle = 1;

	if (target_angle <= -360)
		target_angle = target_angle + ((int16_t)target_angle / -360) * 360;
	if (target_angle >= 360)
		target_angle = target_angle - ((int16_t)target_angle / 360) * 360;

	Target_Angle = target_angle;

	EulerAngles_t euler;
	MPU6050_GetEuler(&euler);
	while (fabs(euler.yaw - target_angle) > 3)
	{
		MPU6050_GetEuler(&euler);
	}
	CONTROL_Clean();
}

void CONTROL_GoArc(float target_speed, float radius, float arc_angle){
	usePosition = 1;
	useAngle = 1;
	
	float dir = arc_angle > 0 ? 1 : -1;
	float arc_angle_rad = (3.1415926 / 180) * arc_angle;
	float s = radius * arc_angle_rad;
	
	Target_Speed = target_speed;
	Target_Position = ENCODER_GetDistance() + s;
	Target_Angle = MPU6050_GetEulerYaw();
	
	float start_position = ENCODER_GetDistance();
	float start_yaw = MPU6050_GetEulerYaw();
	float now_angle = 0.0;
	float prev_yaw = start_yaw;
	
	while(fabs(now_angle - arc_angle) > 5){
		float adjusted_angle = start_yaw + dir * ((ENCODER_GetDistance() - start_position) / radius) * (180 / 3.1415926);
		if(adjusted_angle > 180) adjusted_angle -= 360;
		if(adjusted_angle < -180) adjusted_angle += 360;
		Target_Angle = adjusted_angle;
		
		float now_yaw = MPU6050_GetEulerYaw();
		float d = now_yaw - prev_yaw;
		if(d > 180) d += 360;
		if(d < -180) d -= 360;
		now_angle += d;
		prev_yaw = now_yaw;
	}
	
	CONTROL_Clean();
}

static float Base_Angle = 0.0f;        // 主前进基准航向角
static uint8_t is_wiggle_init = 0;     // 初始化标志

void CONTROL_WiggleCruise(float target_speed)
{
    usePosition = 0;
    useAngle = 1;
    V_Base = target_speed;
    // 第一次进入巡航时，锁定当前车头朝向为主基准方向
    if (!is_wiggle_init)
    {
			Base_Angle = MPU6050_GetEulerYaw();
			is_wiggle_init = 1;
    }
    // 1. 计算正弦相位：周期设为 1600ms
    uint32_t now = HAL_GetTick();
    float phase = (float)(now % 1600) / 1600.0f * (2.0f * 3.1415926f);
    // 2. 摆动幅度设为 15 度
    float wiggle_offset = 15.0f * sinf(phase);
    // 3. 计算合成目标角，并处理 -180 ~ +180 环形跨界
    float dynamic_target = Base_Angle + wiggle_offset;
    if (dynamic_target > 180.0f)  dynamic_target -= 360.0f;
    if (dynamic_target < -180.0f) dynamic_target += 360.0f;
    // 4. 将动态目标角赋予角度环
    Target_Angle = dynamic_target;
}

void CONTROL_ResetWiggleBase(void)
{
    is_wiggle_init = 0; // 下次直行时重新以新航向为基准
}

#define SAFE_DISTANCE 250 // 安全检测阈值建议提升到 250mm
void CONTROL_AvoidObstacle(int16_t target_speed)
{
    uint16_t distance = VL53L1X_GetDistance();
    if (distance < SAFE_DISTANCE)
    {
        // 发现障碍物！刹车
        CONTROL_Clean();
        // 1. 判断此时车头偏左还是偏右，决定向哪边转
        float current_yaw = MPU6050_GetEulerYaw();
        
        // 如果当前角度大于基准角（偏左扫到障碍），向右转避让；反之向左转
        float turn_direction = (Target_Angle >= Base_Angle) ? -35.0f : 35.0f;
        // 2. 执行自转避让（转动 35 度，带走车轮盲区）
        CONTROL_TurnRelativeAngle(turn_direction);
        // 3. 避让完成，重置基准角为当前新的航向
        CONTROL_ResetWiggleBase();
    }
    else
    {
        // 无障碍，继续蛇形微摆巡航
        CONTROL_WiggleCruise(target_speed);
    }
}
