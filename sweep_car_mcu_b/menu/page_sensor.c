#include "page_sensor.h"
#include "comm.h"
#include "tft.h"
#include "mq2.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    char     text[17];
    uint16_t fc;
    uint16_t bc;
    uint8_t  valid;
} LineCache_t;

#define PAGE_SENSOR_LINE_COUNT 8U
static LineCache_t line_cache[PAGE_SENSOR_LINE_COUNT];

/**
 * @brief 进入传感器仪表盘页：绘制静态 UI 框架、标题栏、分割线与底部栏 (全屏清屏与线框只绘制1次)
 */
void PageSensor_Enter(void)
{
    memset(line_cache, 0, sizeof(line_cache));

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
    TFT_ShowString(0, 144, WHITE, BLUE2, "  MCU-A: WAIT   ");
}

/**
 * @brief 严格定长脏行增量绘制（仅内容或颜色变化时才写 SPI 刷屏，消除无效阻塞）
 */
static void Draw_Line16(uint8_t slot, uint8_t y, uint16_t fc, uint16_t bc, const char *str)
{
    char row[17];
    size_t len = strlen(str);
    if (len > 16) len = 16;
    memcpy(row, str, len);
    memset(row + len, ' ', 16 - len);
    row[16] = '\0';

    if (slot < PAGE_SENSOR_LINE_COUNT &&
        line_cache[slot].valid &&
        line_cache[slot].fc == fc &&
        line_cache[slot].bc == bc &&
        memcmp(line_cache[slot].text, row, 16) == 0)
    {
        return;
    }

    TFT_ShowString(0, y, fc, bc, row);
    if (slot < PAGE_SENSOR_LINE_COUNT)
    {
        memcpy(line_cache[slot].text, row, 17);
        line_cache[slot].fc = fc;
        line_cache[slot].bc = bc;
        line_cache[slot].valid = 1U;
    }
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
    char target = data->tx_state == COMM_UNLOCK ? 'U' : data->tx_state == COMM_LOCK ? 'L' : '!';
    snprintf(line_buf, sizeof(line_buf), "%c TX:%04lu A:%04lu", target,
             (unsigned long)(data->sent_count % 10000U), (unsigned long)(data->ack_count % 10000U));
    Draw_Line16(0, 0, WHITE, BLUE2, line_buf);
    const char *drive = data->drive_state == COMM_UNLOCK ? "UNLOCKED" :
                        data->drive_state == COMM_LOCK ? "LOCKED" : "WAIT";
    snprintf(line_buf, sizeof(line_buf), "MCU-A: %s", drive);
    Draw_Line16(1, 144, WHITE, BLUE2, line_buf);

    // --- Line 1: 温度显示 (Y=24) ---
    snprintf(line_buf, sizeof(line_buf), "Temp : %5.1f 'C", data->temp);
    Draw_Line16(2, 24, YELLOW, BLACK, line_buf);

    // --- Line 2: 湿度显示 (Y=42) ---
    snprintf(line_buf, sizeof(line_buf), "Humi : %5.1f %%", data->humi);
    Draw_Line16(3, 42, GREEN, BLACK, line_buf);

    // --- Line 3: 烟雾浓度显示 (Y=60) ---
    snprintf(line_buf, sizeof(line_buf), "Smoke: %5.1f ppm", data->smoke_ppm);
    if (data->smoke_ppm >= MQ2_ALARM_THRESHOLD_PPM) {
        Draw_Line16(4, 60, RED, BLACK, line_buf);   // 烟雾超标：红色警示
    } else {
        Draw_Line16(4, 60, CYAN, BLACK, line_buf);  // 正常浓度：青色显示
    }

    // --- Line 4: RC522 模块连接状态 (Y=84) ---
    if (data->rc522_ok) {
        snprintf(line_buf, sizeof(line_buf), "RFID:%02X %s", data->rc522_ver,
                 data->car_unlocked ? "UNLOCKED" : "LOCKED");
        Draw_Line16(5, 84, data->car_unlocked ? GREEN : YELLOW, BLACK, line_buf);
    } else {
        snprintf(line_buf, sizeof(line_buf), "RFID : Err(0x%02X)", data->rc522_ver);
        Draw_Line16(5, 84, RED, BLACK, line_buf);
    }

    // --- Line 5: 射频卡读取结果/UID (Y=102) ---
    if (data->uid_read_failed) {
        Draw_Line16(6, 102, RED, BLACK, "UID : READ ERR");
    } else if (data->card_valid) {
        snprintf(line_buf, sizeof(line_buf), "UID : %02X%02X%02X%02X",
                 data->card_id[0], data->card_id[1], data->card_id[2], data->card_id[3]);
        Draw_Line16(6, 102, YELLOW, BLACK, line_buf);
    } else {
        Draw_Line16(6, 102, GRAY0, BLACK, (HAL_GetTick() / 500U) % 2U ? "UID : WAIT." : "UID : WAIT...");
    }

    // --- Line 6: ESP8266 WiFi 联网状态与接收指令 (Y=120) ---
    // 严格限制为 16 字符：若指令超长则由 Draw_Line16 自动截断当前行，防止折行顶格破坏 UI 框架
    const char *cmd_str = (data->cmd[0] != '\0') ? data->cmd : "--";
    if (data->esp_status == 0) {
        snprintf(line_buf, sizeof(line_buf), "WiFi:OK CMD:%s", cmd_str);
        Draw_Line16(7, 120, GREEN, BLACK, line_buf);
    } else {
        snprintf(line_buf, sizeof(line_buf), "WiFi:Err%u CMD:%s", data->esp_status, cmd_str);
        Draw_Line16(7, 120, RED, BLACK, line_buf);
    }
}

/**
 * @brief 退出传感器页面时的清理函数
 */
void PageSensor_Exit(void)
{
    // 目前无需特殊释放，预留给后续动态资源清理
}
