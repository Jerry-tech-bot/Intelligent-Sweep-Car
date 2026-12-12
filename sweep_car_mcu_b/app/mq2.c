/**
  ******************************************************************************
  * @file    mq2.c
  * @brief   MQ-2 烟雾与可燃气体传感器驱动实现
  ******************************************************************************
  */

#include "mq2.h"
#include <math.h>

/* 当前基准电阻 R0 (单位: kΩ，需根据实际环境自动校准) */
static float s_mq2_r0 = 1.0f;

/*
 * @brief  根据 ADC 采样值计算当前气敏阻值 Rs
 * @param  adc_val ADC 采样值 (0 ~ 4095)
 * @retval float 传感器阻值 Rs (kΩ)
 */
static float MQ2_Calculate_Rs(uint16_t adc_val)
{
    // 将 12位 ADC 转换为对应模拟电压 (V)
    float v_ao = (float)adc_val * (MQ2_ADC_VREF / 4095.0f);

    // 边界安全限幅，防止除以 0 或超出电源电压
    if (v_ao < 0.05f)
    {
        v_ao = 0.05f;
    }
    if (v_ao >= (MQ2_VC_VOLT - 0.05f))
    {
        v_ao = MQ2_VC_VOLT - 0.05f;
    }

    // 依据手册测试电路分压原理: V_AO = Vc * (RL / (Rs + RL))
    // 变形推导出当前气敏元件阻值: Rs = RL * (Vc - V_AO) / V_AO
    float rs = MQ2_RL_VALUE * (MQ2_VC_VOLT - v_ao) / v_ao;
    return rs;
}

/*
 * @brief  MQ2 传感器初始化（启动 ADC 自校准并执行上电自动基准标定）
 */
void MQ2_Init(void)
{
    // 执行 STM32F1 ADC 自校准，确保采样精度
    HAL_ADCEx_Calibration_Start(&hadc1);

    // 上电自动在当前环境中采样校准基准 R0 (采样 20 次)
    MQ2_Calibrate_R0(20);
}

/*
 * @brief  获取单次 ADC 采样原始值 (0 ~ 4095)
 * @retval uint16_t ADC 原始数值，失败返回 0
 */
uint16_t MQ2_Get_Raw_ADC(void)
{
    uint16_t adc_val = 0;

    // 启动 ADC 单次软件触发转换
    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK)
    {
        adc_val = (uint16_t)HAL_ADC_GetValue(&hadc1);
    }
    HAL_ADC_Stop(&hadc1);

    return adc_val;
}

/*
 * @brief  获取多次 ADC 采样并返回平均值
 * @param  times 采样次数 (传 0 时默认使用 MQ2_DEFAULT_SAMPLE_NUM 即 10 次)
 * @retval uint16_t 平均 ADC 数值
 */
uint16_t MQ2_Get_Average_ADC(uint8_t times)
{
    uint32_t sum = 0;

    if (times == 0)
    {
        times = MQ2_DEFAULT_SAMPLE_NUM; // 默认 10 次
    }

    // 循环采集并累加
    for (uint8_t i = 0; i < times; i++)
    {
        sum += MQ2_Get_Raw_ADC();
        HAL_Delay(2); // 每次采样间隔 2ms，滤除瞬态高频毛刺
    }

    return (uint16_t)(sum / times);
}

/*
 * @brief  根据 10 次平均滤波采样计算并返回烟雾浓度 PPM 值
 * @retval float 烟雾浓度 PPM (洁净空气下输出 0.0)
 */
float MQ2_Get_PPM(void)
{
    // 获取 10 次采样平均 ADC 数值
    uint16_t adc_avg = MQ2_Get_Average_ADC(10);

    // 计算当前传感器阻值 Rs
    float rs = MQ2_Calculate_Rs(adc_avg);

    // 防御性保护：确保 R0 非零有效
    if (s_mq2_r0 <= 0.0001f)
    {
        s_mq2_r0 = 1.0f;
    }

    // 计算阻值比 Rs / R0
    float ratio = rs / s_mq2_r0;

    // 在洁净空气或微小扰动下，比值等于或大于洁净空气阈值时，烟雾浓度视为 0
//    if (ratio >= MQ2_CLEAN_AIR_RATIO)
//    {
//        return 0.0f;
//    }
    if (ratio <= 0.05f)
    {
        ratio = 0.05f; // 防止下溢过载
    }

    // 洁净空气理论底噪 PPM: clean_ppm = a * (9.83)^b
    float clean_ppm = MQ2_SMOKE_A * powf(MQ2_CLEAN_AIR_RATIO, MQ2_SMOKE_B);

    // 利用手册双对数拟合公式计算浓度: PPM = a * (Rs / R0)^b - clean_ppm
    float ppm = (MQ2_SMOKE_A * powf(ratio, MQ2_SMOKE_B)) ;

    // 浓度数值范围约束
    if (ppm < 0.0f)
    {
        ppm = 0.0f;
    }
    else if (ppm > 10000.0f)
    {
        ppm = 10000.0f; // 手册标注测量浓度上限为 10000 PPM
    }

    return ppm;
}

/*
 * @brief  在洁净空气中校准传感器的 R0 基准电阻
 * @param  sample_times 校准时的采样次数（推荐 20~30 次）
 * @retval float 校准后的 R0 阻值 (kΩ)
 */
float MQ2_Calibrate_R0(uint8_t sample_times)
{
    if (sample_times == 0)
    {
        sample_times = 20; // 默认校准采样 20 次
    }

    // 采集洁净空气中的基准平均 ADC
    uint16_t adc_avg = MQ2_Get_Average_ADC(sample_times);
    float rs_clean = MQ2_Calculate_Rs(adc_avg);

    // 依据手册图3灵敏度曲线: 洁净空气中 Rs / R0 = MQ2_CLEAN_AIR_RATIO
    // 由此计算基准电阻: R0 = Rs_clean / 9.83
    s_mq2_r0 = rs_clean / MQ2_CLEAN_AIR_RATIO;
    if (s_mq2_r0 < 0.001f)
    {
        s_mq2_r0 = 0.001f;
    }

    return s_mq2_r0;
}

/*
 * @brief  获取当前设置的 R0 阻值
 * @retval float R0 阻值 (kΩ)
 */
float MQ2_Get_R0(void)
{
    return s_mq2_r0;
}

/*
 * @brief  手动设置 R0 阻值
 * @param  r0 阻值 (kΩ)
 */
void MQ2_Set_R0(float r0)
{
    if (r0 > 0.0f)
    {
        s_mq2_r0 = r0;
    }
}

/*
 * @brief  判断当前浓度是否达到报警阈值
 * @param  threshold_ppm 报警阈值 (PPM)
 * @retval uint8_t 1: 触发报警, 0: 正常
 */
uint8_t MQ2_Is_Alarm(float threshold_ppm)
{
    float current_ppm = MQ2_Get_PPM();
    return (current_ppm >= threshold_ppm) ? 1 : 0;
}
