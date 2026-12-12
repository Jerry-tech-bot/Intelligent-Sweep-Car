#include "avoid.h"



//void CONTROL_AvoidObstacle(int16_t target_speed){
//	uint16_t distance = VL53L1X_GetDistance();
//	while(distance <200){
//		CONTROL_TurnRelativeAngle(10);
//		distance = VL53L1X_GetDistance();
//		if(distance > 200){
//			CONTROL_TurnRelativeAngle(20);
//			break;
//		}
//	}
//	CONTROL_GoStraight(target_speed);
//}