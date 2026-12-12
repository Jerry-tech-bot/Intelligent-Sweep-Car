#include "tft.h"
#include "tft_font.h"

/**
 * @brief  初始化 ST7735S 驱动引脚与硬件 SPI 外设
 */
void Spi_Init(void)
{
    // 使能硬件 SPI 外设
    __HAL_SPI_ENABLE(&TFT_SPI);

    // 此处确保片选、复位、数据命令与背光引脚处于正常空闲电平
    TFT_CS_H();
    TFT_RST_H();
    TFT_DC_H();
    TFT_BLK_H();
}

/**
 * @brief  硬件 SPI 发送单字节数据
 * @param  data: 待发送的字节数据
 */
void Spi_SendData(uint8_t data)
{
    // 调用 HAL 传输确保 8 位时钟脉冲完整发出并在总线空闲后返回
    HAL_SPI_Transmit(&TFT_SPI, &data, 1, 100);
}

/**
 * @brief  向 ST7735S 写入 8 位指令
 * @param  reg: 指令字节 (寄存器地址)
 */
void TFT_SendIndex(uint8_t reg)
{
    TFT_CS_L();
    TFT_DC_L(); // 低电平代表发送指令
    Spi_SendData(reg);
    TFT_CS_H();
}

/**
 * @brief  向 ST7735S 写入 8 位数据
 * @param  data: 待写入的数据字节
 */
void TFT_SendData(uint8_t data)
{
    TFT_CS_L();
    TFT_DC_H(); // 高电平代表发送数据
    Spi_SendData(data);
    TFT_CS_H();
}

/**
 * @brief  向 ST7735S 写入 16 位像素颜色数据
 * @param  data: 16 位 RGB565 颜色数据
 */
void TFT_Send16Bit(uint16_t data)
{
    TFT_CS_L();
    TFT_DC_H();
    Spi_SendData((uint8_t)(data >> 8)); // 先发送高 8 位
    Spi_SendData((uint8_t)data);        // 后发送低 8 位
    TFT_CS_H();
}

/**
 * @brief  向指定寄存器写入单字节参数
 * @param  address: 寄存器地址
 *         data: 写入的数据字节
 */
void TFT_SendReg(uint8_t address, uint8_t data)
{
    TFT_SendIndex(address);
    TFT_SendData(data);
}

/**
 * @brief  硬件复位 ST7735S 屏幕控制器
 */
void TFT_Reset(void)
{
    TFT_RST_L();
    HAL_Delay(100);
    TFT_RST_H();
    HAL_Delay(50);
}

/**
 * @brief  初始化 ST7735S 屏幕控制器与显存参数
 */
void TFT_Init(void)
{
    Spi_Init();
    TFT_Reset();

    // 唤醒屏幕
    TFT_SendIndex(0x11);
    HAL_Delay(120);

    // 显示控制与数据格式
    TFT_SendIndex(0x36);
    TFT_SendData(0xC0); // 默认竖屏显示 (0°)

    TFT_SendIndex(0x3A);
    TFT_SendData(0x05); // 16 位颜色深度 (RGB565)

    // 帧率控制
    TFT_SendIndex(0xB1);
    TFT_SendData(0x05);
    TFT_SendData(0x3C);
    TFT_SendData(0x3C);

    TFT_SendIndex(0xB2);
    TFT_SendData(0x05);
    TFT_SendData(0x3C);
    TFT_SendData(0x3C);

    TFT_SendIndex(0xB3);
    TFT_SendData(0x05);
    TFT_SendData(0x3C);
    TFT_SendData(0x3C);
    TFT_SendData(0x05);
    TFT_SendData(0x3C);
    TFT_SendData(0x3C);

    TFT_SendIndex(0xB4);
    TFT_SendData(0x03);

    // 电源控制参数
    TFT_SendIndex(0xC0);
    TFT_SendData(0x2E);
    TFT_SendData(0x06);
    TFT_SendData(0x04);

    TFT_SendIndex(0xC1);
    TFT_SendData(0xC0);
    TFT_SendData(0xC2);

    TFT_SendIndex(0xC2);
    TFT_SendData(0x0D);
    TFT_SendData(0x0D);

    TFT_SendIndex(0xC3);
    TFT_SendData(0x8D);
    TFT_SendData(0xEE);

    TFT_SendIndex(0xC4);
    TFT_SendData(0x8D);
    TFT_SendData(0xEE);

    TFT_SendIndex(0xC5);
    TFT_SendData(0x00);

    // 伽马极性校正
    TFT_SendIndex(0xE0);
    TFT_SendData(0x1B);
    TFT_SendData(0x21);
    TFT_SendData(0x10);
    TFT_SendData(0x15);
    TFT_SendData(0x2B);
    TFT_SendData(0x25);
    TFT_SendData(0x1F);
    TFT_SendData(0x23);
    TFT_SendData(0x22);
    TFT_SendData(0x22);
    TFT_SendData(0x2B);
    TFT_SendData(0x37);
    TFT_SendData(0x00);
    TFT_SendData(0x15);
    TFT_SendData(0x02);
    TFT_SendData(0x3F);

    TFT_SendIndex(0xE1);
    TFT_SendData(0x1A);
    TFT_SendData(0x20);
    TFT_SendData(0x0F);
    TFT_SendData(0x15);
    TFT_SendData(0x2A);
    TFT_SendData(0x25);
    TFT_SendData(0x1E);
    TFT_SendData(0x23);
    TFT_SendData(0x23);
    TFT_SendData(0x22);
    TFT_SendData(0x2B);
    TFT_SendData(0x37);
    TFT_SendData(0x00);
    TFT_SendData(0x15);
    TFT_SendData(0x02);
    TFT_SendData(0x3F);

    // 开启显存写入与屏幕显示
    TFT_SendIndex(0x2C);
    TFT_SendIndex(0x29);

    TFT_Clear(BLACK);
    TFT_TurnOff(1); // 开启背光
}

/**
 * @brief  设定屏幕旋转显示方向
 * @param  locate: 方向模式 (0: 0°, 1: 90°, 2: 180°, 3: 270°)
 */
void TFT_SpinScreen(uint8_t locate)
{
    TFT_SendIndex(0x36);
    if (locate == 0) {
        TFT_SendData(0xC0); // 竖屏 0°
    } else if (locate == 1) {
        TFT_SendData(0xA0); // 横屏 90°
    } else if (locate == 2) {
        TFT_SendData(0x00); // 竖屏 180°
    } else if (locate == 3) {
        TFT_SendData(0x60); // 横屏 270°
    }
}

/**
 * @brief  屏幕旋转兼容别名
 * @param  locate: 方向模式 (0: 0°, 1: 90°, 2: 180°, 3: 270°)
 */
void TFt_SpinScreen(uint8_t locate)
{
    TFT_SpinScreen(locate);
}

/**
 * @brief  控制屏幕背光开关
 * @param  io: 0 为关闭，非 0 为开启
 */
void TFT_TurnOff(uint8_t io)
{
    if (io) {
        TFT_BLK_H();
    } else {
        TFT_BLK_L();
    }
}

/**
 * @brief  背光控制规范别名
 * @param  state: 0 为关闭，非 0 为开启
 */
void TFT_SetBacklight(uint8_t state)
{
    TFT_TurnOff(state);
}

/**
 * @brief  设置显示窗口的坐标范围
 * @param  x_start: 起始列坐标
 *         y_start: 起始行坐标
 *         x_end: 结束列坐标
 *         y_end: 结束行坐标
 */
void TFT_SetRegion(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end)
{
    TFT_SendIndex(0x2A); // 列地址设置
    TFT_SendData(0x00);
    TFT_SendData((uint8_t)x_start);
    TFT_SendData(0x00);
    TFT_SendData((uint8_t)x_end);

    TFT_SendIndex(0x2B); // 行地址设置
    TFT_SendData(0x00);
    TFT_SendData((uint8_t)y_start);
    TFT_SendData(0x00);
    TFT_SendData((uint8_t)y_end);

    TFT_SendIndex(0x2C); // 准备写入显存
}

/**
 * @brief  设置光标单点像素坐标
 * @param  x: X 坐标 (0~127)
 *         y: Y 坐标 (0~159)
 */
void TFT_SetCursor(uint16_t x, uint16_t y)
{
    TFT_SetRegion(x, y, x, y);
}

/**
 * @brief  全屏纯色填充清屏
 * @param  color: 填充的 RGB565 颜色值
 */
void TFT_Clear(uint16_t color)
{
    TFT_SetRegion(0, 0, 127, 159);
    TFT_SendIndex(0x2C);
    for (uint32_t i = 0; i < 128 * 160; i++) {
        TFT_Send16Bit(color);
    }
}

/**
 * @brief  指定矩形区域填充纯色
 * @param  x1: 起始 X 坐标
 *         y1: 起始 Y 坐标
 *         x2: 结束 X 坐标
 *         y2: 结束 Y 坐标
 *         color: 填充的 RGB565 颜色值
 */
void TFT_FullScreen(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color)
{
    TFT_SetRegion(x1, y1, x2, y2);
    uint32_t total = (uint32_t)(x2 - x1 + 1) * (y2 - y1 + 1);
    while (total--) {
        TFT_Send16Bit(color);
    }
    TFT_SetRegion(0, 0, 127, 159);
}

/**
 * @brief  在指定坐标绘制单个像素点
 * @param  x: X 坐标
 *         y: Y 坐标
 *         color: 像素的 RGB565 颜色值
 */
void TFT_DrawPoint(uint16_t x, uint16_t y, uint16_t color)
{
    TFT_SetCursor(x, y);
    TFT_Send16Bit(color);
}

/**
 * @brief  在两点间绘制直线
 * @param  x0: 起始点 X 坐标
 *         y0: 起始点 Y 坐标
 *         x1: 结束点 X 坐标
 *         y1: 结束点 Y 坐标
 *         color: 直线 RGB565 颜色
 */
void TFT_DrawLine(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    int dx, dy, dx2, dy2, x_inc, y_inc, error, index;

    TFT_SetCursor(x0, y0);
    dx = x1 - x0;
    dy = y1 - y0;

    if (dx >= 0) {
        x_inc = 1;
    } else {
        x_inc = -1;
        dx = -dx;
    }

    if (dy >= 0) {
        y_inc = 1;
    } else {
        y_inc = -1;
        dy = -dy;
    }

    dx2 = dx << 1;
    dy2 = dy << 1;

    if (dx > dy) {
        error = dy2 - dx;
        for (index = 0; index <= dx; index++) {
            TFT_DrawPoint(x0, y0, color);
            if (error >= 0) {
                error -= dx2;
                y0 += y_inc;
            }
            error += dy2;
            x0 += x_inc;
        }
    } else {
        error = dx2 - dy;
        for (index = 0; index <= dy; index++) {
            TFT_DrawPoint(x0, y0, color);
            if (error >= 0) {
                error -= dy2;
                x0 += x_inc;
            }
            error += dx2;
            y0 += y_inc;
        }
    }
}

/**
 * @brief  绘制圆形边框
 * @param  x: 圆心 X 坐标
 *         y: 圆心 Y 坐标
 *         r: 圆半径
 *         color: 圆形 RGB565 颜色
 */
void TFT_DrawCircle(uint16_t x, uint16_t y, uint16_t r, uint16_t color)
{
    int a = 0;
    int b = r;
    int d = 3 - (r << 1);

    while (a <= b) {
        TFT_DrawPoint(x + a, y + b, color);
        TFT_DrawPoint(x - a, y + b, color);
        TFT_DrawPoint(x + a, y - b, color);
        TFT_DrawPoint(x - a, y - b, color);
        TFT_DrawPoint(x + b, y + a, color);
        TFT_DrawPoint(x - b, y + a, color);
        TFT_DrawPoint(x + b, y - a, color);
        TFT_DrawPoint(x - b, y - a, color);

        if (d < 0) {
            d += (a << 2) + 6;
        } else {
            d += ((a - b) << 2) + 10;
            b--;
        }
        a++;
    }
}

/**
 * @brief  绘制空心矩形边框
 * @param  x: 左上角 X 坐标
 *         y: 左上角 Y 坐标
 *         w: 矩形宽度
 *         h: 矩形高度
 *         bc: 边框 RGB565 颜色
 */
void TFT_box(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t bc)
{
    TFT_DrawLine(x, y, x + w, y, bc);
    TFT_DrawLine(x + w, y, x + w, y + h, bc);
    TFT_DrawLine(x, y + h, x + w, y + h, bc);
    TFT_DrawLine(x, y, x, y + h, bc);
}

/**
 * @brief  矩形边框绘制规范别名
 * @param  x: 左上角 X 坐标
 *         y: 左上角 Y 坐标
 *         w: 矩形宽度
 *         h: 矩形高度
 *         color: 边框 RGB565 颜色
 */
void TFT_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    TFT_box(x, y, w, h, color);
}

/**
 * @brief  绘制预设立体风格矩形框
 * @param  x: 左上角 X 坐标
 *         y: 左上角 Y 坐标
 *         w: 矩形宽度
 *         h: 矩形高度
 *         mode: 预设配色模式 (0: 绿粉, 1: 白灰, 2: 红黄, 3: 白浅灰)
 */
void TFT_box2(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t mode)
{
    if (mode == 1) {
        TFT_DrawLine(x, y, x + w, y, 0xEF7D);
        TFT_DrawLine(x + w, y, x + w, y + h, 0x2965);
        TFT_DrawLine(x, y + h, x + w, y + h, 0x2965);
        TFT_DrawLine(x, y, x, y + h, 0xEF7D);
    } else if (mode == 2) {
        TFT_DrawLine(x, y, x + w, y, RED);
        TFT_DrawLine(x + w, y, x + w, y + h, YELLOW);
        TFT_DrawLine(x, y + h, x + w, y + h, YELLOW);
        TFT_DrawLine(x, y, x, y + h, RED);
    } else if (mode == 0) {
        TFT_DrawLine(x, y, x + w, y, GREEN);
        TFT_DrawLine(x + w, y, x + w, y + h, PINK);
        TFT_DrawLine(x, y + h, x + w, y + h, PINK);
        TFT_DrawLine(x, y, x, y + h, GREEN);
    } else if (mode == 3) {
        TFT_DrawLine(x, y, x + w, y, WHITE);
        TFT_DrawLine(x + w, y, x + w, y + h, GRAY0);
        TFT_DrawLine(x, y + h, x + w, y + h, GRAY0);
        TFT_DrawLine(x, y, x, y + h, WHITE);
    }
}

/**
 * @brief  立体矩形框绘制规范别名
 * @param  x: 左上角 X 坐标
 *         y: 左上角 Y 坐标
 *         w: 矩形宽度
 *         h: 矩形高度
 *         mode: 预设配色模式 (0: 绿粉, 1: 白灰, 2: 红黄, 3: 白浅灰)
 */
void TFT_DrawRect2(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t mode)
{
    TFT_box2(x, y, w, h, mode);
}

/**
 * @brief  绘制凹陷立体按钮
 * @param  x1: 左上角 X 坐标
 *         y1: 左上角 Y 坐标
 *         x2: 右下角 X 坐标
 *         y2: 右下角 Y 坐标
 */
void TFT_ButtonDown(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    TFT_DrawLine(x1, y1, x2, y1, GRAY2);
    TFT_DrawLine(x1, y1, x1, y2, GRAY2);
    TFT_DrawLine(x1, y2, x2, y2, WHITE);
    TFT_DrawLine(x2, y1, x2, y2, WHITE);
}

/**
 * @brief  绘制凸起立体按钮
 * @param  x1: 左上角 X 坐标
 *         y1: 左上角 Y 坐标
 *         x2: 右下角 X 坐标
 *         y2: 右下角 Y 坐标
 */
void TFT_ButtonUp(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    TFT_DrawLine(x1, y1, x2, y1, WHITE);
    TFT_DrawLine(x1, y1, x1, y2, WHITE);
    TFT_DrawLine(x1, y2, x2, y2, GRAY2);
    TFT_DrawLine(x2, y1, x2, y2, GRAY2);
}

/**
 * @brief  凹陷按钮效果兼容别名
 * @param  x1: 左上角 X 坐标
 *         y1: 左上角 Y 坐标
 *         x2: 右下角 X 坐标
 *         y2: 右下角 Y 坐标
 */
void ButtonDown(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    TFT_ButtonDown(x1, y1, x2, y2);
}

/**
 * @brief  凸起按钮效果兼容别名
 * @param  x1: 左上角 X 坐标
 *         y1: 左上角 Y 坐标
 *         x2: 右下角 X 坐标
 *         y2: 右下角 Y 坐标
 */
void ButtonUp(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    TFT_ButtonUp(x1, y1, x2, y2);
}

/**
 * @brief  显示图片数据 (16 位真彩色点阵)
 * @param  x: 起始 X 坐标
 *         y: 起始 Y 坐标
 *         length: 图像宽度
 *         width: 图像高度
 *         p: 图像点阵数据数组指针
 */
void TFT_ShowImage(uint16_t x, uint16_t y, uint16_t length, uint16_t width, const unsigned char *p)
{
    TFT_SetRegion(x, y, x + length - 1, y + width - 1);
    for (uint32_t i = 0; i < (uint32_t)length * width; i++) {
        uint8_t picL = p[2 * i];
        uint8_t picH = p[2 * i + 1];
        TFT_Send16Bit(((uint16_t)picH << 8) | picL);
    }
    TFT_SetRegion(0, 0, 127, 159);
}

/**
 * @brief  显示单个 8x16 ASCII 字符
 * @param  x: 起始 X 坐标
 *         y: 起始 Y 坐标
 *         fc: 字符前景色
 *         bc: 字符背景色
 *         c: 待显示的字符
 */
void TFT_ShowChar(uint8_t x, uint8_t y, uint16_t fc, uint16_t bc, char c)
{
    if (c < ' ' || c > '~') {
        return; // 超出 ASCII 字符范围
    }

    uint16_t k = (uint16_t)(c - ' ') * 16;
    for (uint8_t i = 0; i < 16; i++) {
        uint8_t line = tft_asc16[k + i];
        for (uint8_t j = 0; j < 8; j++) {
            if (line & (0x80 >> j)) {
                TFT_DrawPoint(x + j, y + i, fc);
            } else {
                TFT_DrawPoint(x + j, y + i, bc);
            }
        }
    }
}

/**
 * @brief  显示 ASCII 字符串 (支持超出屏幕宽度自动换行)
 * @param  x: 起始 X 坐标
 *         y: 起始 Y 坐标
 *         fc: 字符前景色
 *         bc: 字符背景色
 *         str: 待显示的字符串指针
 */
void TFT_ShowString(uint8_t x, uint8_t y, uint16_t fc, uint16_t bc, char *str)
{
    uint16_t len = strlen(str);
    for (uint16_t i = 0; i < len; i++) {
        if (x + 8 > 128) {
            x = 0;
            y += 16;
        }
        TFT_ShowChar(x, y, fc, bc, str[i]);
        x += 8;
    }
}

/**
 * @brief  显示整型数值 (支持负数及 0)
 * @param  x: 起始 X 坐标
 *         y: 起始 Y 坐标
 *         fc: 数字前景色
 *         bc: 数字背景色
 *         num: 待显示的整数
 */
void TFT_ShowNumber(uint8_t x, uint8_t y, uint16_t fc, uint16_t bc, long long num)
{
    char buf[25];
    int idx = 0;

    if (num == 0) {
        buf[0] = '0';
        buf[1] = '\0';
    } else {
        int is_negative = 0;
        if (num < 0) {
            is_negative = 1;
            num = -num;
        }

        char temp[25];
        int temp_idx = 0;
        while (num > 0) {
            temp[temp_idx++] = (char)('0' + (num % 10));
            num /= 10;
        }

        if (is_negative) {
            buf[idx++] = '-';
        }

        while (temp_idx > 0) {
            buf[idx++] = temp[--temp_idx];
        }
        buf[idx] = '\0';
    }

    TFT_ShowString(x, y, fc, bc, buf);
}
