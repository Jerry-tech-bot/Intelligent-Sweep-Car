/**
  ******************************************************************************
  * @file    dht11.c
  * @brief   DHT11 温湿度传感器驱动源码 (GPIO 开漏输出模式)
  * @note    引脚配置为开漏输出模式 (GPIO_MODE_OUTPUT_OD) 时：
  *          1. 输出高电平 (SET) 内部 NMOS 截止，总线依靠上拉电阻拉高，释放总线进入读取状态。
  *          2. 输出低电平 (RESET) 内部 NMOS 导通，强拉低总线。
  *          3. 任何时刻均可直接读取 GPIOx->IDR 获取总线电平，无需频繁切换输入/输出模式。
  ******************************************************************************
  */

#include "dht11.h"


/* 开漏输出模式下的引脚电平控制宏 */
#define DHT11_PIN_LOW()     HAL_GPIO_WritePin(DHT11_GPIO_PORT, DHT11_GPIO_PIN, GPIO_PIN_RESET)
#define DHT11_PIN_HIGH()    HAL_GPIO_WritePin(DHT11_GPIO_PORT, DHT11_GPIO_PIN, GPIO_PIN_SET)
#define DHT11_PIN_READ()    HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_GPIO_PIN)

/**
  * @brief  主机向 DHT11 发送起始信号并检测应答
  * @retval 状态码: DHT11_OK 或 DHT11_ERROR_TIMEOUT
  */
static uint8_t DHT11_Start_And_Check_Response(void)
{
    // 1. 主机拉低总线至少 18ms (标准推荐 18~30ms，此处取 20ms)
    DHT11_PIN_LOW();
    HAL_Delay(20);

    // 2. 主机拉高（释放总线）20~40us，等待从机 DHT11 响应
    DHT11_PIN_HIGH();
    Delay_us(30);

    // 3. 等待从机 DHT11 拉低总线作为应答（DHT11 收到起始信号后会拉低 80us）
    uint16_t timeout = 100;
    while (DHT11_PIN_READ() == GPIO_PIN_SET)
    {
        Delay_us(1);
        if (--timeout == 0)
        {
            return DHT11_ERROR_TIMEOUT;
        }
    }

    // 4. 等待从机 DHT11 拉高总线（80us 低电平应答结束）
    timeout = 100;
    while (DHT11_PIN_READ() == GPIO_PIN_RESET)
    {
        Delay_us(1);
        if (--timeout == 0)
        {
            return DHT11_ERROR_TIMEOUT;
        }
    }

    // 5. 等待从机 DHT11 再次拉低总线（80us 高电平通知结束，开始传输 40 位数据）
    timeout = 100;
    while (DHT11_PIN_READ() == GPIO_PIN_SET)
    {
        Delay_us(1);
        if (--timeout == 0)
        {
            return DHT11_ERROR_TIMEOUT;
        }
    }

    return DHT11_OK;
}

/**
  * @brief  读取 DHT11 发送的 1 位数据 (延时采样法)
  * @note   每个 bit 以 50us 低电平开始：
  *         - '0' 的高电平持续 26~28us
  *         - '1' 的高电平持续约 70us
  *         等待 50us 低电平结束变高后，延时 40us 处于 28us 与 70us 之间采样：
  *         若仍为高电平则为 '1'，若已变低则为 '0'。
  * @retval 0 或 1，若超时返回 0xFF
  */
static uint8_t DHT11_Read_Bit(void)
{
    uint16_t timeout = 100;

    // 1. 等待 50us 低电平结束（等待总线变高）
    while (DHT11_PIN_READ() == GPIO_PIN_RESET)
    {
        Delay_us(1);
        if (--timeout == 0)
        {
            return 0xFF;
        }
    }

    // 2. 总线刚由低变高！延时 40us 处于 28us 与 70us 之间采样
    Delay_us(40);

    // 3. 判断 40us 时的电平
    if (DHT11_PIN_READ() == GPIO_PIN_SET)
    {
        // 仍为高电平，确定该 bit 为 1
        // 等待该高电平持续结束（总线变低），以便进入下一 bit
        timeout = 100;
        while (DHT11_PIN_READ() == GPIO_PIN_SET)
        {
            Delay_us(1);
            if (--timeout == 0)
            {
                return 0xFF;
            }
        }
        return 1;
    }
    else
    {
        // 40us 时已变为低电平，确定该 bit 为 0
        return 0;
    }
}

/**
  * @brief  读取 DHT11 的 1 个字节 (8位，高位先出 MSB First)
  * @param  byte: 读取到的字节数据存储地址
  * @retval 状态码: DHT11_OK 或 DHT11_ERROR_TIMEOUT
  */
static uint8_t DHT11_Read_Byte(uint8_t *byte)
{
    uint8_t result = 0;
    for (uint8_t i = 0; i < 8; i++)
    {
        uint8_t bit = DHT11_Read_Bit();
        if (bit == 0xFF)
        {
            return DHT11_ERROR_TIMEOUT;
        }
        result = (result << 1) | bit;
    }
    *byte = result;
    return DHT11_OK;
}

/**
  * @brief  DHT11 初始化函数
  * @note   释放总线为高电平，并进行握手测试确认传感器已在线
  * @retval 0: 初始化成功，检测到模块正常
  *         其他: 未检测到模块或超时
  */
uint8_t DHT11_Init(void)
{
    // 释放开漏总线为高电平空闲态
    DHT11_PIN_HIGH();

    // 模块上电稳定延时
    HAL_Delay(100);

    // 进行一次握手测试，检测模块是否存在
    return DHT11_Check();
}

/**
  * @brief  检测 DHT11 是否存在并正常应答
  * @retval 0: 模块存在且应答正常
  *         其他: 异常（超时或未连接）
  */
uint8_t DHT11_Check(void)
{
    return DHT11_Read_Data(NULL);
}

/**
  * @brief  读取 DHT11 完整数据（温湿度数据与校验和）
  * @param  data: 指向 DHT11_Data_t 结构体的指针，若为 NULL 则仅做读取与校验测试
  * @retval 状态码:
  *         - DHT11_OK (0): 读取成功且校验通过
  *         - DHT11_ERROR_TIMEOUT (1): 通信超时
  *         - DHT11_ERROR_CHECKSUM (2): 校验和错误
  * @note   该函数内部不包含任何长延时，纯硬件交互耗时仅约 24ms
  */
uint8_t DHT11_Read_Data(DHT11_Data_t *data)
{
    uint8_t raw_data[5] = {0};

    // 1. 发起起始信号并检测应答
    if (DHT11_Start_And_Check_Response() != DHT11_OK)
    {
        DHT11_PIN_HIGH(); // 发生错误时确保释放总线
        return DHT11_ERROR_TIMEOUT;
    }

    // 2. 进入临界区，避免中断打乱微秒时序
    __disable_irq();

    // 3. 依次读取 5 个字节（40 位）
    for (uint8_t i = 0; i < 5; i++)
    {
        if (DHT11_Read_Byte(&raw_data[i]) != DHT11_OK)
        {
            __enable_irq();
            DHT11_PIN_HIGH(); // 发生错误时确保释放总线
            return DHT11_ERROR_TIMEOUT;
        }
    }

    // 4. 退出临界区并释放总线
    __enable_irq();
    DHT11_PIN_HIGH();

    // 5. 校验和计算 (前4个字节之和的低8位与第5个字节比对)
    uint8_t checksum = (uint8_t)(raw_data[0] + raw_data[1] + raw_data[2] + raw_data[3]);
    if (checksum != raw_data[4])
    {
        return DHT11_ERROR_CHECKSUM;
    }

    // 6. 解析并填充数据结构体
    if (data != NULL)
    {
        data->humi_int    = raw_data[0];
        data->humi_dec    = raw_data[1];
        data->temp_int    = raw_data[2];
        data->temp_dec    = raw_data[3];
        data->checksum    = raw_data[4];

        data->humidity    = (float)raw_data[0] + (float)raw_data[1] * 0.1f;
        data->temperature = (float)raw_data[2] + (float)raw_data[3] * 0.1f;
    }

    return DHT11_OK;
}

/**
  * @brief  读取温湿度浮点数值（方便显示与网络传输）
  * @param  temperature: 温度输出指针 (单位: ℃)
  * @param  humidity:    湿度输出指针 (单位: %RH)
  * @retval 状态码: DHT11_OK / DHT11_ERROR_TIMEOUT / DHT11_ERROR_CHECKSUM
  */
uint8_t DHT11_Read_TempAndHumi(float *temperature, float *humidity)
{
    DHT11_Data_t data;
    uint8_t status = DHT11_Read_Data(&data);
    if (status == DHT11_OK)
    {
        if (temperature != NULL)
        {
            *temperature = data.temperature;
        }
        if (humidity != NULL)
        {
            *humidity = data.humidity;
        }
    }
    return status;
}

/**
  * @brief  读取温湿度整数原始值
  * @param  temperature: 温度整数输出指针 (0~50℃)
  * @param  humidity:    湿度整数输出指针 (20~90%RH)
  * @retval 状态码: DHT11_OK / DHT11_ERROR_TIMEOUT / DHT11_ERROR_CHECKSUM
  */
uint8_t DHT11_Read_Raw(uint8_t *temperature, uint8_t *humidity)
{
    DHT11_Data_t data;
    uint8_t status = DHT11_Read_Data(&data);
    if (status == DHT11_OK)
    {
        if (temperature != NULL)
        {
            *temperature = data.temp_int;
        }
        if (humidity != NULL)
        {
            *humidity = data.humi_int;
        }
    }
    return status;
}