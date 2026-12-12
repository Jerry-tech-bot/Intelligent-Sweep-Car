/**
  ******************************************************************************
  * @file    mqtt.h
  * @brief   轻量级 MQTT 3.1.1 客户端协议驱动头文件
  ******************************************************************************
  */

#ifndef __MQTT_H
#define __MQTT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>
#include <string.h>
#include <stdbool.h>

/* MQTT 默认配置宏定义 */
#define MQTT_DEFAULT_CLIENT_ID      "STM32_MCU_B_Car_01"    // 默认设备客户端 ID
#define MQTT_DEFAULT_KEEPALIVE      60                      // 心跳保活时间 (秒)
#define MQTT_MAX_PACKET_SIZE        256                     // 报文最大字节长度

/* MQTT 状态返回值枚举 */
typedef enum {
    MQTT_OK = 0,                // 成功
    MQTT_ERR_CONNECT,           // MQTT 连接握手失败
    MQTT_ERR_PUBLISH,           // MQTT 发布消息失败
    MQTT_ERR_SUBSCRIBE,         // MQTT 订阅主题失败
    MQTT_ERR_PARAM              // 参数错误
} MQTT_Status_t;

/* 函数声明 */
MQTT_Status_t MQTT_Init(const char *client_id);
MQTT_Status_t MQTT_Publish(const char *topic, const char *payload);
MQTT_Status_t MQTT_Subscribe(const char *topic);
MQTT_Status_t MQTT_Ping(void);
uint16_t      MQTT_ParsePublish(const uint8_t *raw_buf, uint16_t raw_len, char *out_payload, uint16_t max_len);
uint16_t      MQTT_ReadData(char *out_payload, uint16_t max_len);
uint16_t      MQTT_ReadCommand(char *out_cmd, uint16_t max_len);

#ifdef __cplusplus
}
#endif

#endif /* __MQTT_H */
