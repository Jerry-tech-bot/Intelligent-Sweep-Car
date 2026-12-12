#include "page_sensor.h"
#include "tft.h"
#include <stdio.h>
#include <string.h>

/* 烟雾报警阈值（可与 mq2.h 保持一致） */
#ifndef MQ2_ALARM_THRESHOLD_PPM
#define MQ2_ALARM_THRESHOLD_PPM  200.0f
#endif

/**
 * @brief 进入传感器仪表盘页：绘制静态 UI 框架、标题栏、分割线与底部栏 (全屏清屏与线框只绘制1次)
 */
void PageSensor_Enter(void)
{
    // 1. 全屏纯黑清屏底色
    TFT_Clear(BLACK);

    // 2. 顶部标题栏 (蓝底白字, 占用 0~15 像素高度, 对应第0行, 居中显示 16 个字符)
    TFT_FullScreen(0, 0, 127, 16, BLUE2);
    TFT_ShowString(0, 0, WHITE, BLUE2, "  MCU-B STATUS  ");

    // 3. 装饰分割线条 (灰白色微细线)
    TFT_DrawLine(0, 19, 127, 19, GRAY1);
    TFT_DrawLine(0, 78, 127, 78, GRAY1);
    TFT_DrawLine(0, 138, 127, 138, GRAY1);

    // 4. 底部导航栏 (占用 144~159 像素高度, 对应第9行)
    TFT_FullScreen(0, 144, 127, 159, BLUE2);
    TFT_ShowString(0, 144, WHITE, BLUE2, "  < Page 1/1 >  ");
}

/**
 * @brief 严格定长绘制一行（恰好16字符铺满128像素，不足补空格，超长截断，彻底杜绝换行溢出）
 */
static void Draw_Line16(uint8_t y, uint16_t fc, uint16_t bc, char *str)
{
    uint8_t len = (uint8_t)strlen(str);
    if (len < 16) {
        memset(str + len, ' ', 16 - len);
    }
    str[16] = '\0';
    TFT_ShowString(0, y, fc, bc, str);
}

/**
 * @brief 周期性局部增量刷新传感器动态数据 (16 字符定长格式化覆盖，无闪烁)
 * @param data 传感器数据指针
 */
void PageSensor_Update(const MenuData_t *data)
{
    if (data == NULL) {
        return;
    }

    char line_buf[48];

    // --- Line 1: 温度显示 (Y=24) ---
    snprintf(line_buf, sizeof(line_buf), "Temp : %5.1f 'C", data->temp);
    Draw_Line16(24, YELLOW, BLACK, line_buf);

    // --- Line 2: 湿度显示 (Y=42) ---
    snprintf(line_buf, sizeof(line_buf), "Humi : %5.1f %%", data->humi);
    Draw_Line16(42, GREEN, BLACK, line_buf);

    // --- Line 3: 烟雾浓度显示 (Y=60) ---
    snprintf(line_buf, sizeof(line_buf), "Smoke: %5.1f ppm", data->smoke_ppm);
    if (data->smoke_ppm >= MQ2_ALARM_THRESHOLD_PPM) {
        Draw_Line16(60, RED, BLACK, line_buf);   // 烟雾超标：红色警示
    } else {
        Draw_Line16(60, CYAN, BLACK, line_buf);  // 正常浓度：青色显示
    }

    // --- Line 4: RC522 模块连接状态 (Y=84) ---
    if (data->rc522_ok) {
        snprintf(line_buf, sizeof(line_buf), "RFID : OK (0x%02X)", data->rc522_ver);
        Draw_Line16(84, GREEN, BLACK, line_buf);
    } else {
        snprintf(line_buf, sizeof(line_buf), "RFID : Err(0x%02X)", data->rc522_ver);
        Draw_Line16(84, RED, BLACK, line_buf);
    }

    // --- Line 5: 射频卡读取结果/UID (Y=102) ---
    if (data->card_valid) {
        snprintf(line_buf, sizeof(line_buf), "UID : %02X%02X%02X%02X",
                 data->card_id[0], data->card_id[1], data->card_id[2], data->card_id[3]);
        Draw_Line16(102, YELLOW, BLACK, line_buf);
    } else {
        Draw_Line16(102, GRAY0, BLACK, "UID : ---- ----");
    }

    // --- Line 6: ESP8266 WiFi 联网状态与接收指令 (Y=120) ---
    // 严格限制为 16 字符：若指令超长则由 Draw_Line16 自动截断当前行，防止折行顶格破坏 UI 框架
    const char *cmd_str = (data->cmd[0] != '\0') ? data->cmd : "--";
    if (data->esp_status == 0) {
        snprintf(line_buf, sizeof(line_buf), "WiFi:OK CMD:%s", cmd_str);
        Draw_Line16(120, GREEN, BLACK, line_buf);
    } else {
        snprintf(line_buf, sizeof(line_buf), "WiFi:Err%u CMD:%s", data->esp_status, cmd_str);
        Draw_Line16(120, RED, BLACK, line_buf);
    }
}

/**
 * @brief 退出传感器页面时的清理函数
 */
void PageSensor_Exit(void)
{
    // 目前无需特殊释放，预留给后续动态资源清理
}
