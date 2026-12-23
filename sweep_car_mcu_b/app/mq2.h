/**
  ******************************************************************************
  * @file    mq2.h
  * @brief   MQ-2 烟雾与可燃气体传感器驱动头文件 (ADC 模式)
  ******************************************************************************
  */

#ifndef __MQ2_H
#define __MQ2_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "adc.h"
#include <stdint.h>

/* 模块供电回路电压 Vc (单位: V，根据 ZYMQ-2 手册标准工作条件为 5.0V) */
#define MQ2_VC_VOLT             5.0f

/* 单片机 ADC 参考基准电压 (单位: V，STM32 典型值为 3.3V) */
#define MQ2_ADC_VREF            3.3f

/* 模块负载电阻 RL (单位: kΩ，手册标称测试阻值 RL = 5.0kΩ) */
#define MQ2_RL_VALUE            5.0f

/* 洁净空气中 Rs / R0 的典型理论比值 (查自手册图 3 灵敏度特性曲线) */
#define MQ2_CLEAN_AIR_RATIO     9.83f

/* 烟雾 (Smoke) 浓度对数拟合曲线参数: PPM = a * (Rs/R0)^b */
#define MQ2_SMOKE_A             613.9f
#define MQ2_SMOKE_B             (-2.074f)

/* 默认采样滤波平均次数 */
#define MQ2_DEFAULT_SAMPLE_NUM  10

/* 烟雾报警参考阈值 (单位: PPM) */
#define MQ2_ALARM_THRESHOLD_PPM 10.0f

/* MQ-2 传感器综合数据结构体 */
typedef struct {
    uint16_t adc_raw;   // 原始 ADC 采样值 (0 ~ 4095)
    uint16_t adc_avg;   // 10次采集平均 ADC 值
    float    voltage;   // 换算出的模拟输入电压 (V)
    float    rs_value;  // 当前计算出的气敏阻值 Rs (kΩ)
    float    ppm;       // 换算出的烟雾浓度 (PPM)
    uint8_t  is_alarm;  // 报警状态标志: 1-超标报警, 0-正常
} MQ2_Data_t;

/* 函数声明 */
void MQ2_Init(void);
uint16_t MQ2_Get_Raw_ADC(void);
uint16_t MQ2_Get_Average_ADC(uint8_t times);
float MQ2_Calculate_PPM_From_ADC(uint16_t adc_avg);
float MQ2_Get_PPM(void);
float MQ2_Calibrate_R0(uint8_t sample_times);
float MQ2_Get_R0(void);
void MQ2_Set_R0(float r0);
uint8_t MQ2_Is_Alarm(float threshold_ppm);

#ifdef __cplusplus
}
#endif

#endif /* __MQ2_H */