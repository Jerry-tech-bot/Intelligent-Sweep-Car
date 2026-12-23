#ifndef __AVOID_H
#define __AVOID_H

#include <stdint.h>
#include "main.h"
#include "vl53l1x.h"
#include "hcsr04.h"
#include "control.h"

typedef enum {
    AVOID_STATE_IDLE = 0,   // 未启动
    AVOID_STATE_CRUISE,     // 直线巡航清扫
    AVOID_STATE_STEER,      // 单侧预警平滑绕障
    AVOID_STATE_BACKUP,     // 过近/死角短距后退
    AVOID_STATE_TURN,       // 非阻塞闭环原地转向
    AVOID_STATE_TRACK,      // K230 视觉锁定纸屑，比例差速追击
    AVOID_STATE_SWEEP_IN    // 目标进入车头盲区，直行定距吞扫
} AvoidState_t;

void AVOID_Reset(void);
void AVOID_UpdateVision(uint8_t found, int8_t err_x, uint8_t prox_y);
void AVOID_Update(float cruise_speed_mms);
AvoidState_t AVOID_GetState(void);

#endif
