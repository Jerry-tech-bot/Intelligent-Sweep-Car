/**
  ******************************************************************************
  * @file    esp01s.h
  * @brief   ESP-01S (ESP8266) WiFi 模块驱动头文件
  *          工作模式：STA 客户端模式（透传模式）
  ******************************************************************************
  */

#ifndef __ESP01S_H
#define __ESP01S_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "usart.h"
#include <string.h>
#include <stdio.h>
#include <stdbool.h>

/* 用户配置宏定义 */

/* 默认使用的串口句柄（匹配 main.h 中的 ESP01S_USART 定义） */
#ifndef ESP01S_UART_HANDLE
#define ESP01S_UART_HANDLE          huart1
#endif

/* 默认连接的 WiFi 参数 */
#define ESP01S_DEFAULT_WIFI_SSID    "hid84149210的Mate 70"           // 目标 WiFi 名称
#define ESP01S_DEFAULT_WIFI_PWD     "11111111"      // 目标 WiFi 密码

/* 默认连接的 TCP 服务端参数 */
#define ESP01S_DEFAULT_SERVER_IP    "broker.emqx.io" // 公网 MQTT Broker 域名
#define ESP01S_DEFAULT_SERVER_PORT  1883            // MQTT 默认通信端口

/* 接收缓冲区大小 */
#define ESP01S_RX_BUF_SIZE          256

/* 状态枚举与结构体 */
typedef enum {
    ESP01S_OK = 0,              // 成功
    ESP01S_ERR_AT,              // AT 响应失败
    ESP01S_ERR_CWMODE,          // 设置 STA 模式失败
    ESP01S_ERR_CWJAP,           // 连接 WiFi 失败
    ESP01S_ERR_CIPMUX,          // 设置单连接失败
    ESP01S_ERR_CIPMODE,         // 设置透传模式失败
    ESP01S_ERR_CIPSTART,        // 连接 TCP 服务器失败
    ESP01S_ERR_CIPSEND,         // 进入透传失败
    ESP01S_ERR_TIMEOUT,         // 超时
    ESP01S_ERR_PARAM            // 参数错误
} ESP01S_Status_t;

/* ESP-01S 接收控制句柄结构体 */
typedef struct {
    uint8_t  rx_buffer[ESP01S_RX_BUF_SIZE]; // 接收数据缓冲区，存放接收到的数据或 AT 响应
    uint16_t rx_len;                        // 当前已接收数据的有效字节长度
    uint8_t  rx_byte;                       // 串口中断单字节接收暂存变量
    uint8_t  data_ready_flag;               // 数据就绪标志位（1: 已收到完整数据帧/行, 0: 未就绪）
    bool     is_transparent;                // 透传模式标志（true: 已处于透传模式, false: AT 指令交互模式）
    uint32_t last_rx_tick;                  // 最近一次接收到数据的时间戳 (ms)
} ESP01S_RxHandle_t;

extern ESP01S_RxHandle_t ESP01S_ReceiveHandle;

/* 函数声明 */
ESP01S_Status_t   ESP01S_Init(void);
ESP01S_Status_t   ESP01S_Init_Custom(const char *ssid, const char *pwd, const char *server_ip, uint16_t server_port);
HAL_StatusTypeDef ESP01S_SendData(const uint8_t *pData, uint16_t size, uint32_t timeout);
HAL_StatusTypeDef ESP01S_SendString(const char *str);
uint8_t           ESP01S_IsDataReady(void);
uint16_t          ESP01S_ReadData(uint8_t *pDest, uint16_t max_len);
void              ESP01S_ClearRxBuffer(void);
void              ESP01S_UART_RxCallback(UART_HandleTypeDef *huart);
void              ESP01S_DataReceived_Callback(uint8_t *data, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* __ESP01S_H */
