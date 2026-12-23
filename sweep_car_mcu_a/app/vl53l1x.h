#ifndef __VL53L1X_H
#define __VL53L1X_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"
#include "main.h"
#include <stdint.h>

/* VL53L1X 默认I2C 7位地址为0x29，8位写地址为0x52，读地址为0x53 */
#define VL53L1X_DEFAULT_ADDRESS          0x52

/* 测距模式定义 */
#define VL53L1X_DISTANCE_MODE_SHORT      1   /* 短距离模式（上限约1.3米，抗环境光好） */
#define VL53L1X_DISTANCE_MODE_LONG       2   /* 长距离模式（上限约4.0米，常规测距首选） */

/* 状态与错误码定义 */
#define VL53L1X_OK                       0   /* 成功 */
#define VL53L1X_ERR_TIMEOUT              1   /* 超时错误 */
#define VL53L1X_ERR_COMM                 2   /* I2C通信错误/未收到ACK */
#define VL53L1X_ERR_ID_MISMATCH          3   /* 传感器型号ID不匹配 */
#define VL53L1X_ERR_BOOT                 4   /* 传感器未完成启动引导 */
#define VL53L1X_ERR_PARAM                5   /* 参数非法 */

/* 无效距离 / 超时返回值 */
#define VL53L1X_INVALID_DISTANCE         0xFFFF

/**
 * @brief  初始化 VL53L1X 传感器
 * @note   包含 XSHUT 硬件复位、芯片引导校验、器件ID检测（0xEACC）、
 *         加载ST官方ULD默认寄存器配置、设置为长距离模式（100ms时间预算）并开启连续测距。
 * @retval 0: 成功, 其他值: 错误码
 */
uint8_t VL53L1X_Init(void);

/**
 * @brief  获取当前测距值（单位：mm）
 * @note   阻塞等待新数据就绪并读取（带约150ms超时保护），读取后自动清除中断以触发下一次测距。
 * @retval 测量距离（mm），若超时或通信异常则返回 VL53L1X_INVALID_DISTANCE (0xFFFF)
 */
uint16_t VL53L1X_GetDistance(void);

/**
 * @brief  非阻塞尝试读取测距值（单位：mm）
 * @note   仅检查数据是否就绪，未就绪立即返回 0，绝不阻塞主循环；就绪时读出距离并清除中断返回 1。
 */
uint8_t VL53L1X_TryGetDistance(uint16_t *distance_mm);

/**
 * @brief  启动连续测距
 * @retval 0: 成功, 非0: 失败
 */
uint8_t VL53L1X_StartRanging(void);

/**
 * @brief  停止测距
 * @retval 0: 成功, 非0: 失败
 */
uint8_t VL53L1X_StopRanging(void);

/**
 * @brief  检查是否有新的测距数据就绪
 * @param  isDataReady: 传出参数，1: 就绪，0: 未就绪
 * @retval 0: 成功, 非0: 失败
 */
uint8_t VL53L1X_CheckDataReady(uint8_t *isDataReady);

/**
 * @brief  清除测距完成中断标志（启动下一次测量）
 * @retval 0: 成功, 非0: 失败
 */
uint8_t VL53L1X_ClearInterrupt(void);

/**
 * @brief  设置测距模式
 * @param  mode: 1=VL53L1X_DISTANCE_MODE_SHORT, 2=VL53L1X_DISTANCE_MODE_LONG
 * @retval 0: 成功, 非0: 失败
 */
uint8_t VL53L1X_SetDistanceMode(uint16_t mode);

/**
 * @brief  获取当前测距模式
 * @param  pMode: 传出参数，1: 短距离，2: 长距离
 * @retval 0: 成功, 非0: 失败
 */
uint8_t VL53L1X_GetDistanceMode(uint16_t *pMode);

/**
 * @brief  设置测量时间预算（单位：ms）
 * @param  TimingBudgetInMs: 可选 15 (仅短距), 20, 33, 50, 100, 200, 500
 * @retval 0: 成功, 非0: 失败
 */
uint8_t VL53L1X_SetTimingBudget(uint16_t TimingBudgetInMs);

/**
 * @brief  设置测量间隔（单位：ms，必须大于等于时间预算）
 * @param  InterMeasMs: 测量间隔毫秒数
 * @retval 0: 成功, 非0: 失败
 */
uint8_t VL53L1X_SetInterMeasurementInMs(uint32_t InterMeasMs);

/**
 * @brief  获取传感器型号ID
 * @param  pId: 传出ID（预期为 0xEACC）
 * @retval 0: 成功, 非0: 失败
 */
uint8_t VL53L1X_GetSensorId(uint16_t *pId);

/**
 * @brief  获取测距状态（0表示测量结果有效可靠）
 * @param  pStatus: 0: Valid, 1: Sigma fail, 2: Signal fail, 4: Out of bounds, 7: Wrap target fail 等
 * @retval 0: 成功, 非0: 失败
 */
uint8_t VL53L1X_GetRangeStatus(uint8_t *pStatus);

#ifdef __cplusplus
}
#endif

#endif /* __VL53L1X_H */
