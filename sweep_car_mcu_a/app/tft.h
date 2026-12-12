#ifndef _TFT_H
#define _TFT_H

#include "main.h"
#include <string.h>
#include <stdint.h>

/* 引脚电平控制宏定义 (寄存器原子操作加速软件模拟 SPI) */
#define TFT_CS_H()       (GPIOB->BSRR = TFT_CS_Pin)       // 片选拉高
#define TFT_CS_L()       (GPIOB->BRR  = TFT_CS_Pin)       // 片选拉低
#define TFT_SCL_H()      (GPIOB->BSRR = TFT_SCL_Pin)      // 时钟拉高
#define TFT_SCL_L()      (GPIOB->BRR  = TFT_SCL_Pin)      // 时钟拉低
#define TFT_SDA_H()      (GPIOB->BSRR = TFT_SDA_Pin)      // 数据拉高
#define TFT_SDA_L()      (GPIOB->BRR  = TFT_SDA_Pin)      // 数据拉低
#define TFT_RST_H()      (GPIOB->BSRR = TFT_RST_Pin)      // 复位拉高
#define TFT_RST_L()      (GPIOB->BRR  = TFT_RST_Pin)      // 复位拉低
#define TFT_DC_H()       (GPIOB->BSRR = TFT_DC_Pin)       // 数据命令选择拉高 (数据)
#define TFT_DC_L()       (GPIOB->BRR  = TFT_DC_Pin)       // 数据命令选择拉低 (命令)
#define TFT_BLK_H()      (GPIOB->BSRR = TFT_BLK_Pin)      // 背光开启
#define TFT_BLK_L()      (GPIOB->BRR  = TFT_BLK_Pin)      // 背光关闭

/* 兼容原版宏定义 */
#define CS_H             TFT_CS_H()                       // 兼容原宏：CS高
#define CS_L             TFT_CS_L()                       // 兼容原宏：CS低
#define SCL_H            TFT_SCL_H()                      // 兼容原宏：SCL高
#define SCL_L            TFT_SCL_L()                      // 兼容原宏：SCL低
#define SDA_H            TFT_SDA_H()                      // 兼容原宏：SDA高
#define SDA_L            TFT_SDA_L()                      // 兼容原宏：SDA低
#define RST_H            TFT_RST_H()                      // 兼容原宏：RST高
#define RST_L            TFT_RST_L()                      // 兼容原宏：RST低
#define DC_H             TFT_DC_H()                       // 兼容原宏：DC高
#define DC_L             TFT_DC_L()                       // 兼容原宏：DC低
#define BLK_H            TFT_BLK_H()                      // 兼容原宏：BLK高
#define BLK_L            TFT_BLK_L()                      // 兼容原宏：BLK低

/* 常用颜色定义 (RGB565格式) */
#define RED              0xF800                           // 红色
#define GREEN            0x07E0                           // 绿色
#define BLUE             0x001F                           // 蓝色
#define BLUE2            0x1C9F                           // 浅蓝色
#define PINK             0xD8A7                           // 粉色
#define ORANGE           0xFA20                           // 橙色
#define WHITE            0xFFFF                           // 白色
#define BLACK            0x0000                           // 黑色
#define YELLOW           0xFFE0                           // 黄色
#define CYAN             0x07FF                           // 青色
#define PURPLE           0xF81F                           // 紫色
#define PURPLE2          0xDB92                           // 浅紫色
#define PURPLE3          0x8811                           // 深紫色
#define GRAY0            0xEF7D                           // 浅灰色
#define GRAY1            0x8410                           // 灰色
#define GRAY2            0x4208                           // 深灰色

/* 底层 SPI 与基础传输接口 */
void Spi_Init(void);                                      // 驱动引脚状态初始化
void Spi_SendData(uint8_t data);                          // 软件模拟 SPI 发送单字节
void TFT_SendIndex(uint8_t reg);                          // 发送 8 位指令
void TFT_SendData(uint8_t data);                          // 发送 8 位数据
void TFT_Send16Bit(uint16_t data);                        // 发送 16 位像素/颜色数据
void TFT_SendReg(uint8_t address, uint8_t data);          // 发送指令及单字节参数

/* 屏幕控制与配置接口 */
void TFT_Init(void);                                      // 屏幕初始化与配置
void TFT_Reset(void);                                     // 硬件复位
void TFT_TurnOff(uint8_t io);                             // 背光控制 (0: 关, 1: 开)
void TFT_SetBacklight(uint8_t state);                     // 背光控制规范别名
void TFt_SpinScreen(uint8_t locate);                      // 屏幕旋转 (0: 0°, 1: 90°, 2: 180°, 3: 270°)
void TFT_SpinScreen(uint8_t locate);                      // 屏幕旋转规范别名
void TFT_SetRegion(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end); // 设置显示窗口区域
void TFT_SetCursor(uint16_t x, uint16_t y);               // 设置像素坐标

/* 图形绘制与显示接口 */
void TFT_Clear(uint16_t color);                           // 全屏纯色填充清屏
void TFT_FullScreen(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color); // 指定区域填充纯色
void TFT_DrawPoint(uint16_t x, uint16_t y, uint16_t color); // 画单个像素点
void TFT_DrawLine(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);    // 画直线
void TFT_DrawCircle(uint16_t x, uint16_t y, uint16_t r, uint16_t color);                  // 画圆
void TFT_box(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t bc);               // 画矩形边框
void TFT_box2(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t mode);             // 画多色立体矩形框
void TFT_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);        // 矩形边框规范别名
void TFT_DrawRect2(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t mode);        // 多色立体矩形框规范别名
void TFT_ButtonDown(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2);                 // 凹下按钮效果 (规范命名)
void TFT_ButtonUp(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2);                   // 凸起按钮效果 (规范命名)
void ButtonDown(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2);                     // 凹下按钮效果 (兼容别名)
void ButtonUp(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2);                       // 凸起按钮效果 (兼容别名)

/* 文本与字符显示接口 */
void TFT_ShowChar(uint8_t x, uint8_t y, uint16_t fc, uint16_t bc, char c);                // 显示单个 8x16 字符
void TFT_ShowString(uint8_t x, uint8_t y, uint16_t fc, uint16_t bc, char *str);           // 显示字符串
void TFT_ShowNumber(uint8_t x, uint8_t y, uint16_t fc, uint16_t bc, long long num);       // 显示整数数值 (支持负数)
void TFT_ShowImage(uint16_t x, uint16_t y, uint16_t length, uint16_t width, const unsigned char *p); // 显示图片

#endif /* _TFT_H */
