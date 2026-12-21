#ifndef __MENU_H
#define __MENU_H

#include "main.h"
#include <stdint.h>
#include <stdbool.h>
#include "tft.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 页面枚举：为未来多页面扩展预留
 */
typedef enum {
    PAGE_SENSOR_DASHBOARD = 0,  // 传感器综合仪表盘页面
    // PAGE_DEVICE_INFO,        // 预留：设备状态/网络信息页
    // PAGE_SETTINGS,           // 预留：阈值设置页
    PAGE_MAX
} MenuPage_t;

/**
 * @brief 按键事件枚举：为未来按键切屏预留
 */
typedef enum {
    MENU_KEY_NONE = 0,
    MENU_KEY_PREV,   // 上一页
    MENU_KEY_NEXT,   // 下一页
    MENU_KEY_OK,     // 确认 / 选定
    MENU_KEY_BACK    // 返回
} MenuKey_t;

/**
 * @brief 菜单系统数据载荷结构体 (与具体传感器驱动解耦)
 */
typedef struct {
    float temp;           // 温度值 (℃)
    float humi;           // 湿度值 (%RH)
    float smoke_ppm;      // 烟雾浓度 (ppm)
    uint16_t smoke_adc;   // MQ2 原始 ADC 采样值
    uint8_t rc522_ok;     // RC522 连接状态 (1: 正常, 0: 异常)
    uint8_t rc522_ver;    // RC522 固件版本 (0x91 / 0x92)
    uint8_t card_valid;   // 是否读到有效卡 (1: 读到卡, 0: 未读到)
    uint8_t car_unlocked; // 授权卡解锁状态
    uint8_t uid_read_failed;
    uint8_t drive_state;
    uint8_t tx_state;
    uint32_t sent_count;
    uint32_t ack_count;
    uint8_t card_id[4];   // 4字节卡号 UID
    uint8_t esp_status;   // ESP8266 WiFi 状态 (0: ESP01S_OK, 其它: 错误码)
    uint8_t wifi_rx_data; // ESP8266 接收到的数据
    char    cmd[32];      // MQTT 下发的控制指令字符串
} MenuData_t;

/* 菜单系统生命周期与控制接口 */
void Menu_Init(void);
void Menu_SwitchPage(MenuPage_t new_page);
void Menu_NextPage(void);
void Menu_PrevPage(void);
void Menu_ProcessKey(MenuKey_t key);
void Menu_Update(const MenuData_t *data);
MenuPage_t Menu_GetCurrentPage(void);

#ifdef __cplusplus
}
#endif

#endif /* __MENU_H */
