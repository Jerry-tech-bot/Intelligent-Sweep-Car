/**
  ******************************************************************************
  * @file    dht11.h
  * @brief   DHT11 温湿度传感器驱动头文件 (开漏输出模式)
  ******************************************************************************
  */

#ifndef __DHT11_H
#define __DHT11_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "system.h"
#include <stddef.h>

/* DHT11 引脚宏定义（默认匹配 main.h 中的引脚配置） */
#ifndef DHT11_GPIO_PORT
#define DHT11_GPIO_PORT         DHT11_S_GPIO_Port
#endif

#ifndef DHT11_GPIO_PIN
#define DHT11_GPIO_PIN          DHT11_S_Pin
#endif

/* DHT11 状态返回值定义 */
#define DHT11_OK                0   // 读取成功 
#define DHT11_ERROR_TIMEOUT     1   // 通信超时（未接传感器或总线无应答）
#define DHT11_ERROR_CHECKSUM    2   // 校验和错误（数据传输有误）


/* DHT11 温湿度数据结构体 */
typedef struct {
    uint8_t humi_int;        // 湿度整数部分 (20% ~ 90% RH)
    uint8_t humi_dec;        // 湿度小数部分 (DHT11 通常为 0)
    uint8_t temp_int;        // 温度整数部分 (0℃ ~ 50℃)
    uint8_t temp_dec;        // 温度小数部分
    uint8_t checksum;        // 校验和
    float   humidity;        // 综合湿度浮点值 (% RH)
    float   temperature;     // 综合温度浮点值 (℃)
} DHT11_Data_t;

/* 函数声明 */
uint8_t DHT11_Init(void);
uint8_t DHT11_Check(void);
uint8_t DHT11_Read_Data(DHT11_Data_t *data);
uint8_t DHT11_Read_TempAndHumi(float *temperature, float *humidity);
uint8_t DHT11_Read_Raw(uint8_t *temperature, uint8_t *humidity);

#ifdef __cplusplus
}
#endif

#endif /* __DHT11_H */
