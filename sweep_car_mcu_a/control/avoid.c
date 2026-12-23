#include "avoid.h"
#include "encoder.h"
#include <math.h>
#include <stdlib.h>

/*
 * 三传感器非阻塞避障算法（有限状态机 FSM）
 * 传感器布局（车头前弧面）:
 *   左前 (-25°): HCSR04_ID_1 (id = 0, cm)
 *   正前 (  0°): VL53L1X     (100ms 周期，非阻塞轮询，换算为 cm)
 *   右前 (+25°): HCSR04_ID_2 (id = 1, cm)
 * 航向约定（与 angle.c / control.c 一致）:
 *   +角度 / +Differential = 左转 (CCW)
 *   -角度 / -Differential = 右转 (CW)
 */

#define AVOID_SAFE_DIST_CM        20.0f  // 安全避障距离 (cm)
#define AVOID_EMERGENCY_DIST_CM   13.0f  // 紧急近距阈值 (cm)，先短退再转防刮边刷
#define AVOID_WARN_SIDE_CM        30.0f  // 左右斜向预警距离 (cm)，触发平滑绕行
#define AVOID_CLEAR_FRONT_CM      26.0f  // 正前安全解除迟滞距离 (cm)
#define AVOID_CLEAR_SIDE_CM       24.0f  // 左右安全解除迟滞距离 (cm)
#define AVOID_SIDE_DIFF_CM         8.0f  // 左右空旷差值判定门限 (cm)
#define AVOID_MAX_DIST_CM        400.0f  // 无效/超量程默认距离 (cm)

#define AVOID_CONFIRM_COUNT        2U    // 连续 2 帧低于安全距离才触发避障
#define AVOID_VL53_POLL_MS        20U    // VL53L1X 非阻塞就绪查询间隔 (ms)

#define AVOID_BACKUP_SPEED      -100.0f  // 后退速度 (-0.1 m/s)
#define AVOID_BACKUP_MIN_MS      350U    // 最短后退时间 (ms)
#define AVOID_BACKUP_MAX_MS      600U    // 最长后退时间 (ms，防止后退撞后墙)

#define AVOID_STEER_SPEED_RATIO    0.75f // 平滑绕行降速比例
#define AVOID_STEER_DIFF          55.0f  // 平滑绕行差速 (mm/s)
#define AVOID_STEER_MAX_MS      1200U    // 单次平滑绕行最长时间 (ms)

#define AVOID_TURN_BASE_DEG       50.0f  // 常规避障基础转角 (度)
#define AVOID_TURN_DEADEND_DEG   115.0f  // 三面死角基础掉头角 (度)
#define AVOID_TURN_RAND_MAX       30U    // 伪随机探索偏置上限 (0~29°)
#define AVOID_TURN_EXTRA_DEG      30.0f  // 转满仍受阻时的追加步进角 (度)
#define AVOID_TURN_MAX_EXTRA       4U    // 最大追加次数
#define AVOID_TURN_TOL_DEG         4.5f  // 到角判定容差 (度，需大于 angle.c 的 3° 死区)
#define AVOID_TURN_TIMEOUT_MS   2500U    // 单次转向超时保护 (ms)
#define AVOID_MEMORY_MS         3000U    // 墙角防乒乓方向记忆窗口 (ms)

// K230 视觉主动追垃圾与盲区吞扫参数（摄像头离地 30cm、偏离竖直 55°、距车头 3cm）
#define AVOID_VISION_TIMEOUT_MS  600U    // 视觉帧超时判定 (ms)
#define AVOID_TRACK_DEADBAND_X     8     // 水平偏差死区 (|err_x|<=8 直行防微抖)
#define AVOID_TRACK_KP             1.0f  // 水平纠偏比例系数 (mm/s per err_x)
#define AVOID_TRACK_MAX_DIFF     110.0f  // 视觉追击最大差速 (mm/s)
#define AVOID_TRACK_NEAR_PROX_Y   72U    // 进入车头近距预备区阈值（约距车头 13~25cm）
#define AVOID_TRACK_NEAR_MAX_X    35     // 触发盲区吞扫前要求目标已大致居中
#define AVOID_TRACK_LOST_MS      250U    // 远距目标丢失宽限时间 (ms)
#define AVOID_SWEEP_IN_DIST_MM   250.0f  // 盲区定距直行吞扫里程 (25cm，确保扫过边刷与吸口)
#define AVOID_SWEEP_IN_TIMEOUT_MS 3000U  // 盲区吞扫超时保护 (ms)

static AvoidState_t avoid_state = AVOID_STATE_IDLE;
static uint32_t state_start_ms = 0;

static float cached_center_cm = AVOID_MAX_DIST_CM;
static uint32_t last_vl53_poll_ms = 0;

static uint8_t blocked_confirm_cnt = 0;
static int8_t  steer_dir = 0;            // +1 左绕, -1 右绕
static int8_t  turn_dir = 1;             // +1 左转, -1 右转
static float   turn_target_yaw = 0.0f;
static float   pending_turn_deg = AVOID_TURN_BASE_DEG;
static uint8_t turn_extra_cnt = 0;

static int8_t  last_turn_dir = 1;        // 上一次避障转向方向（防墙角左右乒乓）
static uint32_t last_avoid_ms = 0;

// K230 视觉状态缓存
static uint8_t  vision_found = 0;
static int8_t   vision_err_x = 0;
static uint8_t  vision_prox_y = 0;
static uint32_t vision_last_rx_ms = 0;
static uint8_t  vision_has_rx = 0;
static uint8_t  track_near_ready = 0;
static uint32_t track_last_seen_ms = 0;
static float    sweep_in_start_mm = 0.0f;

static float avoid_wrap_angle(float deg)
{
    while (deg > 180.0f)  deg -= 360.0f;
    while (deg <= -180.0f) deg += 360.0f;
    return deg;
}

static float avoid_angle_err(float target, float current)
{
    return avoid_wrap_angle(target - current);
}

/* 非阻塞更新三路距离 (单位: cm) */
static void avoid_read_sensors(float *dL, float *dC, float *dR)
{
    uint32_t now = HAL_GetTick();

    if (now - last_vl53_poll_ms >= AVOID_VL53_POLL_MS)
    {
        last_vl53_poll_ms = now;
        uint16_t dist_mm = VL53L1X_INVALID_DISTANCE;
        if (VL53L1X_TryGetDistance(&dist_mm))
        {
            if (dist_mm == VL53L1X_INVALID_DISTANCE || dist_mm == 0U || dist_mm > 4000U)
            {
                cached_center_cm = AVOID_MAX_DIST_CM;
            }
            else
            {
                cached_center_cm = (float)dist_mm * 0.1f;
            }
        }
    }

    *dL = HCSR04_GetDistanceById(HCSR04_ID_1); // 左前 (-25°)
    *dC = cached_center_cm;                    // 正前 ( 0°)
    *dR = HCSR04_GetDistanceById(HCSR04_ID_2); // 右前 (+25°)
}

/* 根据三路距离 + 墙角记忆决定转向方向与目标角度（方向严格按安全策略，角度叠加小幅随机探索） */
static void avoid_plan_turn(float dL, float dC, float dR, uint8_t is_deadend)
{
    uint32_t now = HAL_GetTick();
    uint8_t left_blk  = (dL <= AVOID_SAFE_DIST_CM);
    uint8_t right_blk = (dR <= AVOID_SAFE_DIST_CM);
    int8_t chosen_dir;

    if (left_blk && !right_blk)
    {
        chosen_dir = -1; // 仅左障 -> 右转
    }
    else if (right_blk && !left_blk)
    {
        chosen_dir = 1;  // 仅右障 -> 左转
    }
    else if ((dL - dR) > AVOID_SIDE_DIFF_CM)
    {
        chosen_dir = 1;  // 左侧明显更空旷 -> 左转
    }
    else if ((dR - dL) > AVOID_SIDE_DIFF_CM)
    {
        chosen_dir = -1; // 右侧明显更空旷 -> 右转
    }
    else if ((now - last_avoid_ms) < AVOID_MEMORY_MS)
    {
        chosen_dir = last_turn_dir; // 短时间内连续避障：延续同向，彻底防墙角乒乓震荡
    }
    else
    {
        chosen_dir = (dL >= dR) ? 1 : -1;
    }

    // 伪随机探索偏角：利用时钟和传感器小数位打散轨迹，避免矩形场地兜固定死圈
    uint32_t seed = now ^ ((uint32_t)(dC * 10.0f) << 3U) ^ (uint32_t)(dL * 7.0f);
    float rand_offset = (float)(seed % AVOID_TURN_RAND_MAX);
    float base_deg = is_deadend ? AVOID_TURN_DEADEND_DEG : AVOID_TURN_BASE_DEG;

    turn_dir = chosen_dir;
    pending_turn_deg = base_deg + rand_offset;
    last_turn_dir = chosen_dir;
    last_avoid_ms = now;
}

static void avoid_enter_cruise(float cruise_speed_mms)
{
    avoid_state = AVOID_STATE_CRUISE;
    state_start_ms = HAL_GetTick();
    blocked_confirm_cnt = 0;
    CONTROL_GoStraight(cruise_speed_mms);
}

static void avoid_enter_backup(void)
{
    avoid_state = AVOID_STATE_BACKUP;
    state_start_ms = HAL_GetTick();
    blocked_confirm_cnt = 0;
    track_near_ready = 0;
    CONTROL_Clean();
    CONTROL_Drive(AVOID_BACKUP_SPEED, 0.0f);
}

static void avoid_enter_turn(void)
{
    avoid_state = AVOID_STATE_TURN;
    state_start_ms = HAL_GetTick();
    blocked_confirm_cnt = 0;
    track_near_ready = 0;
    turn_extra_cnt = 0;

    CONTROL_Clean();
    float cur_yaw = MPU6050_GetEulerYaw();
    turn_target_yaw = avoid_wrap_angle(cur_yaw + (float)turn_dir * pending_turn_deg);
    CONTROL_Angle(turn_target_yaw);
}

static void avoid_enter_track(uint32_t now)
{
    avoid_state = AVOID_STATE_TRACK;
    state_start_ms = now;
    blocked_confirm_cnt = 0;
    track_near_ready = 0;
    track_last_seen_ms = now;
}

static void avoid_enter_sweep_in(float cruise_speed_mms, uint32_t now)
{
    avoid_state = AVOID_STATE_SWEEP_IN;
    state_start_ms = now;
    blocked_confirm_cnt = 0;
    track_near_ready = 0;
    sweep_in_start_mm = ENCODER_GetDistance();
    CONTROL_GoStraight(cruise_speed_mms);
}

static void avoid_apply_track_drive(float cruise_speed_mms)
{
    int abs_x = abs((int)vision_err_x);
    float diff = 0.0f;

    if (abs_x > AVOID_TRACK_DEADBAND_X)
    {
        // err_x < 0 表示目标在左 -> 需要 +Differential（左转）
        diff = -(float)vision_err_x * AVOID_TRACK_KP;
        if (diff > AVOID_TRACK_MAX_DIFF)  diff = AVOID_TRACK_MAX_DIFF;
        if (diff < -AVOID_TRACK_MAX_DIFF) diff = -AVOID_TRACK_MAX_DIFF;
    }

    float fwd = cruise_speed_mms;
    if (abs_x > 55)
    {
        // 目标偏角较大时降速收紧转弯半径，防冲过头
        fwd = cruise_speed_mms * 0.45f;
    }
    else if (vision_prox_y >= 65U)
    {
        // 临近车头稍微放慢，便于对准吸口中心
        fwd = cruise_speed_mms * 0.85f;
    }

    CONTROL_Drive(fwd, diff);
}

void AVOID_UpdateVision(uint8_t found, int8_t err_x, uint8_t prox_y)
{
    vision_found = found ? 1U : 0U;
    vision_err_x = err_x;
    vision_prox_y = prox_y;
    vision_last_rx_ms = HAL_GetTick();
    vision_has_rx = 1U;
}

void AVOID_Reset(void)
{
    avoid_state = AVOID_STATE_IDLE;
    state_start_ms = HAL_GetTick();
    blocked_confirm_cnt = 0;
    steer_dir = 0;
    turn_extra_cnt = 0;
    vision_found = 0;
    vision_err_x = 0;
    vision_prox_y = 0;
    vision_has_rx = 0;
    track_near_ready = 0;
    track_last_seen_ms = 0;
}

AvoidState_t AVOID_GetState(void)
{
    return avoid_state;
}

void AVOID_Update(float cruise_speed_mms)
{
    float dL, dC, dR;
    avoid_read_sensors(&dL, &dC, &dR);

    uint32_t now = HAL_GetTick();
    uint8_t front_blk = (dC <= AVOID_SAFE_DIST_CM);
    uint8_t left_blk  = (dL <= AVOID_SAFE_DIST_CM);
    uint8_t right_blk = (dR <= AVOID_SAFE_DIST_CM);
    uint8_t any_blk   = (front_blk || left_blk || right_blk);
    uint8_t all_blk   = (front_blk && left_blk && right_blk);
    uint8_t any_emerg = (dC <= AVOID_EMERGENCY_DIST_CM ||
                         dL <= AVOID_EMERGENCY_DIST_CM ||
                         dR <= AVOID_EMERGENCY_DIST_CM);
    uint8_t vision_active = (vision_has_rx && vision_found &&
                             (now - vision_last_rx_ms < AVOID_VISION_TIMEOUT_MS));

    switch (avoid_state)
    {
        case AVOID_STATE_IDLE:
            avoid_enter_cruise(cruise_speed_mms);
            break;

        case AVOID_STATE_CRUISE:
            if (any_blk)
            {
                if (blocked_confirm_cnt < AVOID_CONFIRM_COUNT)
                {
                    blocked_confirm_cnt++;
                }
                if (blocked_confirm_cnt >= AVOID_CONFIRM_COUNT)
                {
                    avoid_plan_turn(dL, dC, dR, all_blk);
                    if (any_emerg || all_blk)
                    {
                        avoid_enter_backup();
                    }
                    else
                    {
                        avoid_enter_turn();
                    }
                }
                break;
            }

            blocked_confirm_cnt = 0;

            // 正前方畅通时，单侧 25° 超声波提前进入 30cm 预警区 -> 降速平滑绕行，不停车
            if (dC > AVOID_CLEAR_FRONT_CM)
            {
                if (dL < AVOID_WARN_SIDE_CM && (dL + 3.0f) < dR)
                {
                    steer_dir = -1; // 左侧偏近 -> 向右轻绕
                    avoid_state = AVOID_STATE_STEER;
                    state_start_ms = now;
                    CONTROL_Drive(cruise_speed_mms * AVOID_STEER_SPEED_RATIO,
                                  (float)steer_dir * AVOID_STEER_DIFF);
                    break;
                }
                else if (dR < AVOID_WARN_SIDE_CM && (dR + 3.0f) < dL)
                {
                    steer_dir = 1;  // 右侧偏近 -> 向左轻绕
                    avoid_state = AVOID_STATE_STEER;
                    state_start_ms = now;
                    CONTROL_Drive(cruise_speed_mms * AVOID_STEER_SPEED_RATIO,
                                  (float)steer_dir * AVOID_STEER_DIFF);
                    break;
                }
            }

            // 无障碍威胁且 K230 锁定有效纸屑 -> 进入视觉追击状态
            if (vision_active)
            {
                avoid_enter_track(now);
                if (vision_prox_y >= AVOID_TRACK_NEAR_PROX_Y &&
                    abs((int)vision_err_x) <= AVOID_TRACK_NEAR_MAX_X)
                {
                    track_near_ready = 1U;
                }
                avoid_apply_track_drive(cruise_speed_mms);
            }
            break;

        case AVOID_STATE_TRACK:
            // 安全第一：任何时候遇到障碍物立即抢占退出视觉追击
            if (any_blk)
            {
                if (blocked_confirm_cnt < AVOID_CONFIRM_COUNT)
                {
                    blocked_confirm_cnt++;
                }
                if (blocked_confirm_cnt >= AVOID_CONFIRM_COUNT)
                {
                    avoid_plan_turn(dL, dC, dR, all_blk);
                    if (any_emerg || all_blk)
                    {
                        avoid_enter_backup();
                    }
                    else
                    {
                        avoid_enter_turn();
                    }
                }
                break;
            }

            blocked_confirm_cnt = 0;

            if (vision_active)
            {
                track_last_seen_ms = now;
                if (vision_prox_y >= AVOID_TRACK_NEAR_PROX_Y &&
                    abs((int)vision_err_x) <= AVOID_TRACK_NEAR_MAX_X)
                {
                    track_near_ready = 1U;
                }
                avoid_apply_track_drive(cruise_speed_mms);
            }
            else if (track_near_ready)
            {
                // 目标从画面底部滑入车头 13cm 盲区 -> 锁航向直行 25cm 彻底扫入吸口
                avoid_enter_sweep_in(cruise_speed_mms, now);
            }
            else if (now - track_last_seen_ms >= AVOID_TRACK_LOST_MS)
            {
                // 远距目标消失，恢复正常直线巡航避障
                avoid_enter_cruise(cruise_speed_mms);
            }
            break;

        case AVOID_STATE_SWEEP_IN:
            // 盲区吞扫期间依然保持最高优先级避障，防撞墙
            if (any_blk)
            {
                if (blocked_confirm_cnt < AVOID_CONFIRM_COUNT)
                {
                    blocked_confirm_cnt++;
                }
                if (blocked_confirm_cnt >= AVOID_CONFIRM_COUNT)
                {
                    avoid_plan_turn(dL, dC, dR, all_blk);
                    if (any_emerg || all_blk)
                    {
                        avoid_enter_backup();
                    }
                    else
                    {
                        avoid_enter_turn();
                    }
                }
                break;
            }

            blocked_confirm_cnt = 0;
            if (fabsf(ENCODER_GetDistance() - sweep_in_start_mm) >= AVOID_SWEEP_IN_DIST_MM ||
                (now - state_start_ms >= AVOID_SWEEP_IN_TIMEOUT_MS))
            {
                avoid_enter_cruise(cruise_speed_mms);
            }
            break;

        case AVOID_STATE_STEER:
            if (any_blk)
            {
                if (blocked_confirm_cnt < AVOID_CONFIRM_COUNT)
                {
                    blocked_confirm_cnt++;
                }
                if (blocked_confirm_cnt >= AVOID_CONFIRM_COUNT)
                {
                    avoid_plan_turn(dL, dC, dR, all_blk);
                    if (any_emerg || all_blk)
                    {
                        avoid_enter_backup();
                    }
                    else
                    {
                        avoid_enter_turn();
                    }
                }
                break;
            }

            blocked_confirm_cnt = 0;
            if ((dL >= AVOID_WARN_SIDE_CM + 4.0f && dR >= AVOID_WARN_SIDE_CM + 4.0f) ||
                (now - state_start_ms >= AVOID_STEER_MAX_MS))
            {
                // 已顺滑绕过，重新锁定新航向直行
                avoid_enter_cruise(cruise_speed_mms);
            }
            break;

        case AVOID_STATE_BACKUP:
            if ((now - state_start_ms >= AVOID_BACKUP_MAX_MS) ||
                (now - state_start_ms >= AVOID_BACKUP_MIN_MS &&
                 dC > AVOID_EMERGENCY_DIST_CM + 4.0f &&
                 dL > AVOID_EMERGENCY_DIST_CM + 4.0f &&
                 dR > AVOID_EMERGENCY_DIST_CM + 4.0f))
            {
                // 退完后基于最新测距重新选向，进入原地闭环转向
                avoid_plan_turn(dL, dC, dR, all_blk);
                avoid_enter_turn();
            }
            break;

        case AVOID_STATE_TURN:
        {
            float cur_yaw = MPU6050_GetEulerYaw();
            float err = fabsf(avoid_angle_err(turn_target_yaw, cur_yaw));

            if (err <= AVOID_TURN_TOL_DEG)
            {
                if (dC >= AVOID_CLEAR_FRONT_CM &&
                    dL >= AVOID_CLEAR_SIDE_CM &&
                    dR >= AVOID_CLEAR_SIDE_CM)
                {
                    // 已转到安全方向且三路均畅通，切回直行清扫
                    avoid_enter_cruise(cruise_speed_mms);
                }
                else if (turn_extra_cnt < AVOID_TURN_MAX_EXTRA)
                {
                    // 转完前方仍受阻：沿同方向继续平滑追加 30°
                    turn_extra_cnt++;
                    turn_target_yaw = avoid_wrap_angle(turn_target_yaw + (float)turn_dir * AVOID_TURN_EXTRA_DEG);
                    state_start_ms = now;
                    CONTROL_Angle(turn_target_yaw);
                }
                else
                {
                    avoid_enter_cruise(cruise_speed_mms);
                }
            }
            else if (now - state_start_ms >= AVOID_TURN_TIMEOUT_MS)
            {
                // 超时防卡死（如车轮打滑）
                CONTROL_Clean();
                avoid_enter_cruise(cruise_speed_mms);
            }
            break;
        }

        default:
            avoid_enter_cruise(cruise_speed_mms);
            break;
    }
}
