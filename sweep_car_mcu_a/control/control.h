#ifndef __CONTROL_H
#define __CONTROL_H

#include "speed.h"
#include "position.h"
#include "angle.h"
#include "vl53l1x.h"

void CONTROL_Init();
void CONTROL_Handle();
void CONTROL_LockHold(void);
void CONTROL_Clean();
void CONTROL_Speed(float target_speed);
void CONTROL_TurnSpeed(float turn_speed);
void CONTROL_Drive(float v_base, float differential);
void CONTROL_Position(float target_position);
void CONTROL_Angle(float target_angle);
void CONTROL_GoStraight(float target_speed);
void CONTROL_TurnRelativeAngle(float turn_angle);
void CONTROL_TurnAbsoluteAngle(float target_angle);
void CONTROL_GoRelativePosition(float target_speed, float go_distance);
void CONTROL_GoAbsolutePosition(float target_speed, float target_position);
void CONTROL_GoArc(float target_speed, float radius, float arc_angle);
void CONTROL_WiggleCruise(float target_speed);
void CONTROL_ResetWiggleBase(void);
void CONTROL_AvoidObstacle(int16_t target_speed);

#endif
