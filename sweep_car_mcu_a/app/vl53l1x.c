#include "vl53l1x.h"
#include "system.h"

/* ===================================================================
 * 寄存器地址定义 (基于 ST 官方 ULD API)
 * =================================================================== */
#define SOFT_RESET                                          0x0000
#define VL53L1_I2C_SLAVE__DEVICE_ADDRESS                    0x0001
#define VL53L1_VHV_CONFIG__TIMEOUT_MACROP_LOOP_BOUND        0x0008
#define GPIO_HV_MUX__CTRL                                   0x0030
#define GPIO__TIO_HV_STATUS                                 0x0031
#define SYSTEM__INTERRUPT_CONFIG_GPIO                       0x0046
#define PHASECAL_CONFIG__TIMEOUT_MACROP                     0x004B
#define RANGE_CONFIG__TIMEOUT_MACROP_A_HI                   0x005E
#define RANGE_CONFIG__VCSEL_PERIOD_A                        0x0060
#define RANGE_CONFIG__TIMEOUT_MACROP_B_HI                   0x0061
#define RANGE_CONFIG__VCSEL_PERIOD_B                        0x0063
#define RANGE_CONFIG__VALID_PHASE_HIGH                      0x0069
#define VL53L1_SYSTEM__INTERMEASUREMENT_PERIOD              0x006C
#define SD_CONFIG__WOI_SD0                                  0x0078
#define SD_CONFIG__INITIAL_PHASE_SD0                        0x007A
#define SYSTEM__INTERRUPT_CLEAR                             0x0086
#define SYSTEM__MODE_START                                  0x0087
#define VL53L1_RESULT__RANGE_STATUS                         0x0089
#define VL53L1_RESULT__FINAL_CROSSTALK_CORRECTED_RANGE_MM_SD0 0x0096
#define VL53L1_RESULT__OSC_CALIBRATE_VAL                    0x00DE
#define VL53L1_FIRMWARE__SYSTEM_STATUS                      0x00E5
#define VL53L1_IDENTIFICATION__MODEL_ID                     0x010F

/* ===================================================================
 * ST 官方 ULD 默认初始化配置表 (寄存器 0x2D ~ 0x87 共 91 字节)
 * =================================================================== */
static const uint8_t VL51L1X_DEFAULT_CONFIGURATION[] = {
    0x00, /* 0x2D : Fast Plus Mode */
    0x00, /* 0x2E : I2C 1.8V pullup */
    0x00, /* 0x2F : GPIO 1.8V pullup */
    0x01, /* 0x30 : Interrupt Polarity (bit4=0 -> active high) */
    0x02, /* 0x31 : Interrupt status */
    0x00, /* 0x32 */
    0x02, /* 0x33 */
    0x08, /* 0x34 */
    0x00, /* 0x35 */
    0x08, /* 0x36 */
    0x10, /* 0x37 */
    0x01, /* 0x38 */
    0x01, /* 0x39 */
    0x00, /* 0x3A */
    0x00, /* 0x3B */
    0x00, /* 0x3C */
    0x00, /* 0x3D */
    0xFF, /* 0x3E */
    0x00, /* 0x3F */
    0x0F, /* 0x40 */
    0x00, /* 0x41 */
    0x00, /* 0x42 */
    0x00, /* 0x43 */
    0x00, /* 0x44 */
    0x00, /* 0x45 */
    0x20, /* 0x46 : Interrupt config: new sample ready */
    0x0B, /* 0x47 */
    0x00, /* 0x48 */
    0x00, /* 0x49 */
    0x02, /* 0x4A */
    0x0A, /* 0x4B */
    0x21, /* 0x4C */
    0x00, /* 0x4D */
    0x00, /* 0x4E */
    0x05, /* 0x4F */
    0x00, /* 0x50 */
    0x00, /* 0x51 */
    0x00, /* 0x52 */
    0x00, /* 0x53 */
    0xC8, /* 0x54 */
    0x00, /* 0x55 */
    0x00, /* 0x56 */
    0x38, /* 0x57 */
    0xFF, /* 0x58 */
    0x01, /* 0x59 */
    0x00, /* 0x5A */
    0x08, /* 0x5B */
    0x00, /* 0x5C */
    0x00, /* 0x5D */
    0x01, /* 0x5E */
    0xCC, /* 0x5F */
    0x0F, /* 0x60 */
    0x01, /* 0x61 */
    0xF1, /* 0x62 */
    0x0D, /* 0x63 */
    0x01, /* 0x64 : Sigma threshold MSB */
    0x68, /* 0x65 : Sigma threshold LSB (default 90mm) */
    0x00, /* 0x66 : Min count rate MSB */
    0x80, /* 0x67 : Min count rate LSB */
    0x08, /* 0x68 */
    0xB8, /* 0x69 */
    0x00, /* 0x6A */
    0x00, /* 0x6B */
    0x00, /* 0x6C : Intermeasurement period MSB */
    0x00, /* 0x6D */
    0x0F, /* 0x6E */
    0x89, /* 0x6F : Intermeasurement period LSB */
    0x00, /* 0x70 */
    0x00, /* 0x71 */
    0x00, /* 0x72 */
    0x00, /* 0x73 */
    0x00, /* 0x74 */
    0x00, /* 0x75 */
    0x00, /* 0x76 */
    0x01, /* 0x77 */
    0x0F, /* 0x78 */
    0x0D, /* 0x79 */
    0x0E, /* 0x7A */
    0x0E, /* 0x7B */
    0x00, /* 0x7C */
    0x00, /* 0x7D */
    0x02, /* 0x7E */
    0xC7, /* 0x7F : ROI center */
    0xFF, /* 0x80 : XY ROI */
    0x9B, /* 0x81 */
    0x00, /* 0x82 */
    0x00, /* 0x83 */
    0x00, /* 0x84 */
    0x01, /* 0x85 */
    0x00, /* 0x86 : Clear interrupt */
    0x00  /* 0x87 : Start ranging */
};

/* 测距状态转换表 */
static const uint8_t status_rtn[24] = {
    255, 255, 255, 5,   2,   4,   1,   7,   3,   0,
    255, 255, 9,   13,  255, 255, 255, 255, 10,  6,
    255, 255, 11,  12
};

/* ===================================================================
 * 软件 I2C 底层实现 (PA10: SCL, PA11: SDA, PA12: XSHUT)
 * =================================================================== */
#define SCL_HIGH()   HAL_GPIO_WritePin(VL53L1X_SCL_GPIO_Port, VL53L1X_SCL_Pin, GPIO_PIN_SET)
#define SCL_LOW()    HAL_GPIO_WritePin(VL53L1X_SCL_GPIO_Port, VL53L1X_SCL_Pin, GPIO_PIN_RESET)
#define SDA_HIGH()   HAL_GPIO_WritePin(VL53L1X_SDA_GPIO_Port, VL53L1X_SDA_Pin, GPIO_PIN_SET)
#define SDA_LOW()    HAL_GPIO_WritePin(VL53L1X_SDA_GPIO_Port, VL53L1X_SDA_Pin, GPIO_PIN_RESET)
#define SDA_READ()   HAL_GPIO_ReadPin(VL53L1X_SDA_GPIO_Port, VL53L1X_SDA_Pin)
#define SCL_READ()   HAL_GPIO_ReadPin(VL53L1X_SCL_GPIO_Port, VL53L1X_SCL_Pin)

#define XSHUT_HIGH() HAL_GPIO_WritePin(VL53L1X_XSHUT_GPIO_Port, VL53L1X_XSHUT_Pin, GPIO_PIN_SET)
#define XSHUT_LOW()  HAL_GPIO_WritePin(VL53L1X_XSHUT_GPIO_Port, VL53L1X_XSHUT_Pin, GPIO_PIN_RESET)

static void VL53L1X_I2C_Delay(void)
{
    Delay_us(2);
}

static void VL53L1X_I2C_Start(void)
{
    SDA_HIGH();
    SCL_HIGH();
    VL53L1X_I2C_Delay();
    SDA_LOW();
    VL53L1X_I2C_Delay();
    SCL_LOW();
    VL53L1X_I2C_Delay();
}

static void VL53L1X_I2C_Stop(void)
{
    SDA_LOW();
    SCL_LOW();
    VL53L1X_I2C_Delay();
    SCL_HIGH();
    VL53L1X_I2C_Delay();
    SDA_HIGH();
    VL53L1X_I2C_Delay();
}

static uint8_t VL53L1X_I2C_WaitAck(void)
{
    uint16_t timeout = 0;
    SDA_HIGH(); /* 释放SDA供从机响应 */
    VL53L1X_I2C_Delay();
    SCL_HIGH();
    VL53L1X_I2C_Delay();

    /* 兼容时钟延展 (Clock Stretching) */
    while (SCL_READ() == GPIO_PIN_RESET)
    {
        timeout++;
        if (timeout > 2000)
        {
            SCL_LOW();
            return 1; /* 超时 */
        }
    }

    if (SDA_READ() != GPIO_PIN_RESET)
    {
        SCL_LOW();
        return 1; /* NACK */
    }

    SCL_LOW();
    VL53L1X_I2C_Delay();
    return 0; /* ACK */
}

static void VL53L1X_I2C_Ack(void)
{
    SDA_LOW();
    VL53L1X_I2C_Delay();
    SCL_HIGH();
    VL53L1X_I2C_Delay();
    SCL_LOW();
    VL53L1X_I2C_Delay();
    SDA_HIGH();
}

static void VL53L1X_I2C_Nack(void)
{
    SDA_HIGH();
    VL53L1X_I2C_Delay();
    SCL_HIGH();
    VL53L1X_I2C_Delay();
    SCL_LOW();
    VL53L1X_I2C_Delay();
}

static void VL53L1X_I2C_SendByte(uint8_t byte)
{
    for (uint8_t i = 0; i < 8; i++)
    {
        if (byte & 0x80)
            SDA_HIGH();
        else
            SDA_LOW();
        byte <<= 1;
        VL53L1X_I2C_Delay();
        SCL_HIGH();
        VL53L1X_I2C_Delay();
        SCL_LOW();
        VL53L1X_I2C_Delay();
    }
}

static uint8_t VL53L1X_I2C_ReceiveByte(uint8_t ack)
{
    uint8_t byte = 0;
    SDA_HIGH(); /* 释放SDA供从机输出数据 */
    for (uint8_t i = 0; i < 8; i++)
    {
        byte <<= 1;
        SCL_HIGH();
        VL53L1X_I2C_Delay();
        if (SDA_READ() == GPIO_PIN_SET)
        {
            byte |= 0x01;
        }
        SCL_LOW();
        VL53L1X_I2C_Delay();
    }
    if (ack)
        VL53L1X_I2C_Ack();
    else
        VL53L1X_I2C_Nack();

    return byte;
}

/* ===================================================================
 * 16位寄存器读写基础函数
 * =================================================================== */
static uint8_t VL53L1_WrByte(uint16_t reg, uint8_t data)
{
    VL53L1X_I2C_Start();
    VL53L1X_I2C_SendByte(VL53L1X_DEFAULT_ADDRESS);
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(reg >> 8));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(reg & 0xFF));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte(data);
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_Stop();
    return VL53L1X_OK;
}

static uint8_t VL53L1_WrWord(uint16_t reg, uint16_t data)
{
    VL53L1X_I2C_Start();
    VL53L1X_I2C_SendByte(VL53L1X_DEFAULT_ADDRESS);
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(reg >> 8));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(reg & 0xFF));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(data >> 8));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(data & 0xFF));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_Stop();
    return VL53L1X_OK;
}

static uint8_t VL53L1_WrDWord(uint16_t reg, uint32_t data)
{
    VL53L1X_I2C_Start();
    VL53L1X_I2C_SendByte(VL53L1X_DEFAULT_ADDRESS);
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(reg >> 8));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(reg & 0xFF));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(data >> 24));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(data >> 16));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(data >> 8));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(data & 0xFF));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_Stop();
    return VL53L1X_OK;
}

static uint8_t VL53L1_RdByte(uint16_t reg, uint8_t *pdata)
{
    VL53L1X_I2C_Start();
    VL53L1X_I2C_SendByte(VL53L1X_DEFAULT_ADDRESS);
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(reg >> 8));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(reg & 0xFF));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }

    VL53L1X_I2C_Start();
    VL53L1X_I2C_SendByte(VL53L1X_DEFAULT_ADDRESS | 0x01);
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    *pdata = VL53L1X_I2C_ReceiveByte(0); /* NACK */
    VL53L1X_I2C_Stop();
    return VL53L1X_OK;
}

static uint8_t VL53L1_RdWord(uint16_t reg, uint16_t *pdata)
{
    uint8_t msb, lsb;
    VL53L1X_I2C_Start();
    VL53L1X_I2C_SendByte(VL53L1X_DEFAULT_ADDRESS);
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(reg >> 8));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(reg & 0xFF));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }

    VL53L1X_I2C_Start();
    VL53L1X_I2C_SendByte(VL53L1X_DEFAULT_ADDRESS | 0x01);
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    msb = VL53L1X_I2C_ReceiveByte(1); /* ACK */
    lsb = VL53L1X_I2C_ReceiveByte(0); /* NACK */
    VL53L1X_I2C_Stop();
    *pdata = ((uint16_t)msb << 8) | lsb;
    return VL53L1X_OK;
}

static uint8_t VL53L1_RdDWord(uint16_t reg, uint32_t *pdata)
{
    uint8_t b3, b2, b1, b0;
    VL53L1X_I2C_Start();
    VL53L1X_I2C_SendByte(VL53L1X_DEFAULT_ADDRESS);
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(reg >> 8));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    VL53L1X_I2C_SendByte((uint8_t)(reg & 0xFF));
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }

    VL53L1X_I2C_Start();
    VL53L1X_I2C_SendByte(VL53L1X_DEFAULT_ADDRESS | 0x01);
    if (VL53L1X_I2C_WaitAck()) { VL53L1X_I2C_Stop(); return VL53L1X_ERR_COMM; }
    b3 = VL53L1X_I2C_ReceiveByte(1);
    b2 = VL53L1X_I2C_ReceiveByte(1);
    b1 = VL53L1X_I2C_ReceiveByte(1);
    b0 = VL53L1X_I2C_ReceiveByte(0);
    VL53L1X_I2C_Stop();
    *pdata = ((uint32_t)b3 << 24) | ((uint32_t)b2 << 16) | ((uint32_t)b1 << 8) | b0;
    return VL53L1X_OK;
}

/* ===================================================================
 * VL53L1X 核心驱动函数实现
 * =================================================================== */

uint8_t VL53L1X_ClearInterrupt(void)
{
    return VL53L1_WrByte(SYSTEM__INTERRUPT_CLEAR, 0x01);
}

uint8_t VL53L1X_StartRanging(void)
{
    return VL53L1_WrByte(SYSTEM__MODE_START, 0x40);
}

uint8_t VL53L1X_StopRanging(void)
{
    return VL53L1_WrByte(SYSTEM__MODE_START, 0x00);
}

uint8_t VL53L1X_CheckDataReady(uint8_t *isDataReady)
{
    uint8_t temp = 0;
    uint8_t int_pol = 0;
    uint8_t ctrl = 0;

    if (VL53L1_RdByte(GPIO_HV_MUX__CTRL, &ctrl) != VL53L1X_OK)
    {
        return VL53L1X_ERR_COMM;
    }
    int_pol = !((ctrl & 0x10) >> 4);

    if (VL53L1_RdByte(GPIO__TIO_HV_STATUS, &temp) != VL53L1X_OK)
    {
        return VL53L1X_ERR_COMM;
    }

    if ((temp & 0x01) == int_pol)
    {
        *isDataReady = 1;
    }
    else
    {
        *isDataReady = 0;
    }

    return VL53L1X_OK;
}

uint8_t VL53L1X_GetDistanceMode(uint16_t *pMode)
{
    uint8_t temp = 0;
    if (VL53L1_RdByte(PHASECAL_CONFIG__TIMEOUT_MACROP, &temp) != VL53L1X_OK)
    {
        return VL53L1X_ERR_COMM;
    }
    if (temp == 0x14)
    {
        *pMode = VL53L1X_DISTANCE_MODE_SHORT;
    }
    else if (temp == 0x0A)
    {
        *pMode = VL53L1X_DISTANCE_MODE_LONG;
    }
    else
    {
        *pMode = 0;
    }
    return VL53L1X_OK;
}

uint8_t VL53L1X_SetTimingBudget(uint16_t TimingBudgetInMs)
{
    uint16_t dm = 0;
    if (VL53L1X_GetDistanceMode(&dm) != VL53L1X_OK || dm == 0)
    {
        return VL53L1X_ERR_COMM;
    }

    if (dm == VL53L1X_DISTANCE_MODE_SHORT)
    {
        switch (TimingBudgetInMs)
        {
            case 15:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x001D);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x0027);
                break;
            case 20:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x0051);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x006E);
                break;
            case 33:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x00D6);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x006E);
                break;
            case 50:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x01AE);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x01E8);
                break;
            case 100:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x02E1);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x0388);
                break;
            case 200:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x03E1);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x0496);
                break;
            case 500:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x0591);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x05C1);
                break;
            default:
                return VL53L1X_ERR_PARAM;
        }
    }
    else /* Long Mode */
    {
        switch (TimingBudgetInMs)
        {
            case 20:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x001E);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x0022);
                break;
            case 33:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x0060);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x006E);
                break;
            case 50:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x00AD);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x00C6);
                break;
            case 100:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x01CC);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x01EA);
                break;
            case 200:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x02D9);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x02F8);
                break;
            case 500:
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, 0x048F);
                VL53L1_WrWord(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, 0x04A4);
                break;
            default:
                return VL53L1X_ERR_PARAM;
        }
    }
    return VL53L1X_OK;
}

uint8_t VL53L1X_SetDistanceMode(uint16_t mode)
{
    uint8_t status = VL53L1X_OK;
    switch (mode)
    {
        case VL53L1X_DISTANCE_MODE_SHORT:
            status |= VL53L1_WrByte(PHASECAL_CONFIG__TIMEOUT_MACROP, 0x14);
            status |= VL53L1_WrByte(RANGE_CONFIG__VCSEL_PERIOD_A, 0x07);
            status |= VL53L1_WrByte(RANGE_CONFIG__VCSEL_PERIOD_B, 0x05);
            status |= VL53L1_WrByte(RANGE_CONFIG__VALID_PHASE_HIGH, 0x38);
            status |= VL53L1_WrWord(SD_CONFIG__WOI_SD0, 0x0705);
            status |= VL53L1_WrWord(SD_CONFIG__INITIAL_PHASE_SD0, 0x0606);
            break;
        case VL53L1X_DISTANCE_MODE_LONG:
            status |= VL53L1_WrByte(PHASECAL_CONFIG__TIMEOUT_MACROP, 0x0A);
            status |= VL53L1_WrByte(RANGE_CONFIG__VCSEL_PERIOD_A, 0x0F);
            status |= VL53L1_WrByte(RANGE_CONFIG__VCSEL_PERIOD_B, 0x0D);
            status |= VL53L1_WrByte(RANGE_CONFIG__VALID_PHASE_HIGH, 0xB8);
            status |= VL53L1_WrWord(SD_CONFIG__WOI_SD0, 0x0F0D);
            status |= VL53L1_WrWord(SD_CONFIG__INITIAL_PHASE_SD0, 0x0E0E);
            break;
        default:
            return VL53L1X_ERR_PARAM;
    }
    return (status == VL53L1X_OK) ? VL53L1X_OK : VL53L1X_ERR_COMM;
}

uint8_t VL53L1X_SetInterMeasurementInMs(uint32_t InterMeasMs)
{
    uint16_t clock_pll = 0;
    if (VL53L1_RdWord(VL53L1_RESULT__OSC_CALIBRATE_VAL, &clock_pll) != VL53L1X_OK)
    {
        return VL53L1X_ERR_COMM;
    }
    clock_pll &= 0x03FF;
    uint32_t period = (uint32_t)(clock_pll * InterMeasMs * 1.075f);
    return VL53L1_WrDWord(VL53L1_SYSTEM__INTERMEASUREMENT_PERIOD, period);
}

uint8_t VL53L1X_GetSensorId(uint16_t *pId)
{
    return VL53L1_RdWord(VL53L1_IDENTIFICATION__MODEL_ID, pId);
}

uint8_t VL53L1X_GetRangeStatus(uint8_t *pStatus)
{
    uint8_t rg_st = 0;
    if (VL53L1_RdByte(VL53L1_RESULT__RANGE_STATUS, &rg_st) != VL53L1X_OK)
    {
        return VL53L1X_ERR_COMM;
    }
    rg_st &= 0x1F;
    if (rg_st < 24)
    {
        *pStatus = status_rtn[rg_st];
    }
    else
    {
        *pStatus = 255;
    }
    return VL53L1X_OK;
}

/* ===================================================================
 * 对外主接口实现
 * =================================================================== */

uint8_t VL53L1X_Init(void)
{
    uint8_t state = 0;
    uint16_t model_id = 0;
    uint32_t tickstart;
    uint8_t ready = 0;

    /* 1. 硬件复位：拉低 XSHUT 10ms，再拉高 10ms */
    XSHUT_LOW();
    HAL_Delay(10);
    XSHUT_HIGH();
    HAL_Delay(10);

    /* 2. 等待传感器固件启动就绪（超时约 200ms） */
    tickstart = HAL_GetTick();
    while (state == 0)
    {
        if (VL53L1_RdByte(VL53L1_FIRMWARE__SYSTEM_STATUS, &state) != VL53L1X_OK)
        {
            state = 0;
        }
        if ((HAL_GetTick() - tickstart) > 200)
        {
            return VL53L1X_ERR_BOOT;
        }
        HAL_Delay(2);
    }

    /* 3. 校验器件型号ID (0x010F 应为 0xEACC) */
    if (VL53L1_RdWord(VL53L1_IDENTIFICATION__MODEL_ID, &model_id) != VL53L1X_OK)
    {
        return VL53L1X_ERR_COMM;
    }
    if (model_id != 0xEACC)
    {
        return VL53L1X_ERR_ID_MISMATCH;
    }

    /* 4. 加载 ST 官方 ULD 默认配置表 (0x2D ~ 0x87) */
    for (uint8_t addr = 0x2D; addr <= 0x87; addr++)
    {
        if (VL53L1_WrByte(addr, VL51L1X_DEFAULT_CONFIGURATION[addr - 0x2D]) != VL53L1X_OK)
        {
            return VL53L1X_ERR_COMM;
        }
    }

    /* 5. 启动测距预热，等待一次就绪以初始化 VHV 校准 */
    if (VL53L1X_StartRanging() != VL53L1X_OK) return VL53L1X_ERR_COMM;
    tickstart = HAL_GetTick();
    while (ready == 0)
    {
        VL53L1X_CheckDataReady(&ready);
        if ((HAL_GetTick() - tickstart) > 200)
        {
            break;
        }
        HAL_Delay(2);
    }
    VL53L1X_ClearInterrupt();
    VL53L1X_StopRanging();

    /* 配置 VHV */
    VL53L1_WrByte(VL53L1_VHV_CONFIG__TIMEOUT_MACROP_LOOP_BOUND, 0x09);
    VL53L1_WrByte(0x000B, 0x00);

    /* 6. 设置默认模式：长距离模式（Long Mode），100ms 预算，100ms 间隔 */
    if (VL53L1X_SetDistanceMode(VL53L1X_DISTANCE_MODE_LONG) != VL53L1X_OK) return VL53L1X_ERR_COMM;
    if (VL53L1X_SetTimingBudget(100) != VL53L1X_OK) return VL53L1X_ERR_COMM;
    if (VL53L1X_SetInterMeasurementInMs(100) != VL53L1X_OK) return VL53L1X_ERR_COMM;

    /* 7. 正式启动连续测距 */
    if (VL53L1X_StartRanging() != VL53L1X_OK) return VL53L1X_ERR_COMM;

    return VL53L1X_OK;
}

uint16_t VL53L1X_GetDistance(void)
{
    uint8_t ready = 0;
    uint16_t distance = VL53L1X_INVALID_DISTANCE;
    uint32_t tickstart = HAL_GetTick();

    /* 轮询等待测距数据就绪，超时时间设为 150ms（默认时间预算为100ms） */
    while (ready == 0)
    {
        if (VL53L1X_CheckDataReady(&ready) != VL53L1X_OK)
        {
            return VL53L1X_INVALID_DISTANCE;
        }
        if (ready == 1)
        {
            break;
        }
        if ((HAL_GetTick() - tickstart) > 150)
        {
            return VL53L1X_INVALID_DISTANCE; /* 等待超时 */
        }
        Delay_us(500);
    }

    /* 读取修正后的最终测距毫米值 (0x0096) */
    if (VL53L1_RdWord(VL53L1_RESULT__FINAL_CROSSTALK_CORRECTED_RANGE_MM_SD0, &distance) != VL53L1X_OK)
    {
        return VL53L1X_INVALID_DISTANCE;
    }

    /* 清除中断标志，以允许传感器开始下一次测量 */
    VL53L1X_ClearInterrupt();

    return distance;
}

uint8_t VL53L1X_TryGetDistance(uint16_t *distance_mm)
{
    uint8_t ready = 0;
    uint16_t distance = VL53L1X_INVALID_DISTANCE;

    if (distance_mm == NULL)
    {
        return 0U;
    }

    if (VL53L1X_CheckDataReady(&ready) != VL53L1X_OK || ready == 0U)
    {
        return 0U;
    }

    if (VL53L1_RdWord(VL53L1_RESULT__FINAL_CROSSTALK_CORRECTED_RANGE_MM_SD0, &distance) != VL53L1X_OK)
    {
        VL53L1X_ClearInterrupt();
        *distance_mm = VL53L1X_INVALID_DISTANCE;
        return 1U;
    }

    VL53L1X_ClearInterrupt();
    *distance_mm = distance;
    return 1U;
}
