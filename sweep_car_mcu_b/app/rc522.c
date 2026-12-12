#include "rc522.h"

/**
 * @brief  硬件 SPI1 单字节读写
 * @param  tx_data: 发送的字节
 * @retval 接收到的字节
 */
uint8_t RC522_SPI_ReadWriteByte(uint8_t tx_data)
{
    uint8_t rx_data = 0;
    HAL_SPI_TransmitReceive(&RC522_SPI, &tx_data, &rx_data, 1, 100);
    return rx_data;
}

/**
 * @brief  向 RC522 指定寄存器写入一个字节
 * @param  Address: 寄存器地址
 * 				 value:   写入值
 */
void RC522_WriteRawRC(uint8_t Address, uint8_t value)
{
    RC522_CS_L();
    // 地址字节格式：(Address << 1) & 0x7E，最高位为0表示写
    RC522_SPI_ReadWriteByte((Address << 1) & 0x7E);
    RC522_SPI_ReadWriteByte(value);
    RC522_CS_H();
}

/**
 * @brief  从 RC522 指定寄存器读取一个字节
 * @param  Address: 寄存器地址
 * @retval 读取到的寄存器值
 */
uint8_t RC522_ReadRawRC(uint8_t Address)
{
    uint8_t ucResult;
    RC522_CS_L();
    // 地址字节格式：((Address << 1) & 0x7E) | 0x80，最高位为1表示读
    RC522_SPI_ReadWriteByte(((Address << 1) & 0x7E) | 0x80);
    ucResult = RC522_SPI_ReadWriteByte(0x00);
    RC522_CS_H();
    return ucResult;
}

/**
 * @brief  置位 RC522 寄存器特定位
 * @param  reg:  寄存器地址
 * @param  mask: 置位掩码
 */
void RC522_SetBitMask(uint8_t reg, uint8_t mask)
{
    uint8_t tmp;
    tmp = RC522_ReadRawRC(reg);
    RC522_WriteRawRC(reg, tmp | mask);
}

/**
 * @brief  清除 RC522 寄存器特定位
 * @param  reg:  寄存器地址
 * @param  mask: 清除掩码
 */
void RC522_ClearBitMask(uint8_t reg, uint8_t mask)
{
    uint8_t tmp;
    tmp = RC522_ReadRawRC(reg);
    RC522_WriteRawRC(reg, tmp & (~mask));
}

/**
 * @brief  开启天线发射
 */
void RC522_AntennaOn(void)
{
    uint8_t i;
    RC522_WriteRawRC(TxAutoReg, 0x40); // 确保 100% ASK 强制使能
    i = RC522_ReadRawRC(TxControlReg);
    if (!(i & 0x03))
    {
        RC522_SetBitMask(TxControlReg, 0x03);
    }
}

/**
 * @brief  关闭天线发射
 */
void RC522_AntennaOff(void)
{
    RC522_ClearBitMask(TxControlReg, 0x03);
}

/**
 * @brief  利用 RC522 内部协处理器计算 CRC16
 * @param  pIndata:  待计算数据
 * @param  len:      数据长度
 * @param  pOutData: 存放计算出的2字节CRC结果 [0]=LSB, [1]=MSB
 */
void RC522_CalulateCRC(uint8_t *pIndata, uint8_t len, uint8_t *pOutData)
{
    uint8_t i, n;
    RC522_ClearBitMask(DivIrqReg, 0x04);
    RC522_WriteRawRC(CommandReg, PCD_IDLE);
    RC522_SetBitMask(FIFOLevelReg, 0x80);

    for (i = 0; i < len; i++)
    {
        RC522_WriteRawRC(FIFODataReg, *(pIndata + i));
    }
    RC522_WriteRawRC(CommandReg, PCD_CALCCRC);

    i = 0xFF;
    do
    {
        n = RC522_ReadRawRC(DivIrqReg);
        i--;
    } while ((i != 0) && !(n & 0x04));

    pOutData[0] = RC522_ReadRawRC(CRCResultRegL);
    pOutData[1] = RC522_ReadRawRC(CRCResultRegM);
}

/**
 * @brief  复位 RC522 芯片并配置默认通信参数
 * @retval MI_OK 成功
 */
int8_t RC522_Reset(void)
{
    // 硬件引脚复位脉冲 (预留充足晶振起振稳定时间)
    RC522_RST_H();
    HAL_Delay(5);
    RC522_RST_L();
    HAL_Delay(10);
    RC522_RST_H();
    HAL_Delay(25);

    // 软复位
    RC522_WriteRawRC(CommandReg, PCD_RESETPHASE);
    HAL_Delay(10);

    // 与 Mifare 卡通信配置，CRC 初始值 0x6363
    RC522_WriteRawRC(ModeReg, 0x3D);
    RC522_WriteRawRC(TReloadRegL, 60); // 约 30ms 足够接收手机与CPU卡响应
    RC522_WriteRawRC(TReloadRegH, 0);
    RC522_WriteRawRC(TModeReg, 0x8D);
    RC522_WriteRawRC(TPrescalerReg, 0x3E);
    RC522_WriteRawRC(TxAutoReg, 0x40); // 100% ASK 调制

    return MI_OK;
}

/**
 * @brief  配置 RC522 工作协议标准
 * @param  type: 'A' 代表 ISO14443A 标准
 * @retval MI_OK 成功, MI_ERR 失败
 */
int8_t RC522_ConfigISOType(uint8_t type)
{
    if (type == 'A')
    {
        RC522_ClearBitMask(Status2Reg, 0x08);
        RC522_WriteRawRC(ModeReg, 0x3D);
        RC522_WriteRawRC(RxSelReg, 0x86);
        // 配置接收灵敏度增益: 0x70 对应 48dB (最高增益)
        RC522_WriteRawRC(RFCfgReg, 0x70);
        RC522_WriteRawRC(TReloadRegL, 60);
        RC522_WriteRawRC(TReloadRegH, 0);
        RC522_WriteRawRC(TModeReg, 0x8D);
        RC522_WriteRawRC(TPrescalerReg, 0x3E);
        RC522_WriteRawRC(TxAutoReg, 0x40);

        HAL_Delay(5);
        RC522_AntennaOn();
        return MI_OK;
    }
    return MI_ERR;
}

/**
 * @brief  读取 RC522 固件版本号
 * @retval 版本寄存器数值 (0x91=v1.0, 0x92=v2.0, 0x88/0x12=兼容芯片, 0x00/0xFF=通信失败)
 */
uint8_t RC522_ReadVersion(void)
{
    return RC522_ReadRawRC(VersionReg);
}

/**
 * @brief  RC522 核心通信函数 (通过 FIFO 发送并接收数据)
 * @param  Command:    RC522 指令 (如 PCD_TRANSCEIVE, PCD_AUTHENT)
 * @param  pInData:    发送数据缓冲区
 * @param  InLenByte:  发送字节数
 * @param  pOutData:   接收数据缓冲区
 * @param  pOutLenBit: 接收到的有效数据位数
 * @retval MI_OK: 成功, MI_NOTAGERR: 无卡应答, MI_ERR: 通信错误
 */
int8_t RC522_ComMF522(uint8_t Command, uint8_t *pInData, uint8_t InLenByte, uint8_t *pOutData, uint16_t *pOutLenBit)
{
    int8_t status = MI_ERR;
    uint8_t irqEn = 0x00;
    uint8_t waitFor = 0x00;
    uint8_t lastBits;
    uint8_t n;
    uint32_t i;

    switch (Command)
    {
    case PCD_AUTHENT:
        irqEn = 0x12;
        waitFor = 0x10;
        break;
    case PCD_TRANSCEIVE:
        irqEn = 0x77;
        waitFor = 0x30;
        break;
    default:
        break;
    }

    RC522_WriteRawRC(ComIEnReg, irqEn | 0x80);
    RC522_ClearBitMask(ComIrqReg, 0x80);
    RC522_WriteRawRC(CommandReg, PCD_IDLE);
    RC522_SetBitMask(FIFOLevelReg, 0x80); // 清空 FIFO

    for (i = 0; i < InLenByte; i++)
    {
        RC522_WriteRawRC(FIFODataReg, pInData[i]);
    }
    RC522_WriteRawRC(CommandReg, Command);

    if (Command == PCD_TRANSCEIVE)
    {
        RC522_SetBitMask(BitFramingReg, 0x80); // StartSend = 1 开始发送
    }

    // 等待命令完成或超时 (约 30ms 等待窗口)
    i = 20000;
    do
    {
        n = RC522_ReadRawRC(ComIrqReg);
        i--;
    } while ((i != 0) && !(n & 0x01) && !(n & waitFor));

    RC522_ClearBitMask(BitFramingReg, 0x80);

    if (i != 0)
    {
        // 检查无校验错、协议错、溢出
        if (!(RC522_ReadRawRC(ErrorReg) & 0x1B))
        {
            if (n & waitFor)
            {
                status = MI_OK;
            }
            else if (n & 0x01)
            {
                status = MI_NOTAGERR;
            }

            if ((status == MI_OK) && (Command == PCD_TRANSCEIVE))
            {
                n = RC522_ReadRawRC(FIFOLevelReg);
                lastBits = RC522_ReadRawRC(ControlReg) & 0x07;
                if (lastBits)
                {
                    *pOutLenBit = (n - 1) * 8 + lastBits;
                }
                else
                {
                    *pOutLenBit = n * 8;
                }
                if (n == 0)
                {
                    n = 1;
                }
                if (n > RC522_MAX_RLEN)
                {
                    n = RC522_MAX_RLEN;
                }
                for (i = 0; i < n; i++)
                {
                    pOutData[i] = RC522_ReadRawRC(FIFODataReg);
                }
            }
        }
        else
        {
            status = MI_ERR;
        }
    }

    RC522_SetBitMask(ControlReg, 0x80); // 停止内部定时器
    RC522_WriteRawRC(CommandReg, PCD_IDLE);
    return status;
}

/**
 * @brief  寻卡
 * @param  req_code: 寻卡方式 (PICC_REQIDL: 寻未休眠卡; PICC_REQALL: 寻所有卡)
 * @param  pTagType: 返回卡片类型代码 (2 字节)
 * @retval MI_OK: 成功
 */
int8_t RC522_Request(uint8_t req_code, uint8_t *pTagType)
{
    int8_t status;
    uint16_t unLen = 0;
    uint8_t ucComMF522Buf[RC522_MAX_RLEN];

    RC522_ClearBitMask(Status2Reg, 0x08);
    RC522_WriteRawRC(BitFramingReg, 0x07);
    RC522_SetBitMask(TxControlReg, 0x03);

    ucComMF522Buf[0] = req_code;

    status = RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 1, ucComMF522Buf, &unLen);

    if ((status == MI_OK) && (unLen == 0x10 || unLen == 16))
    {
        *pTagType = ucComMF522Buf[0];
        *(pTagType + 1) = ucComMF522Buf[1];
    }
    else
    {
        status = MI_ERR;
    }

    return status;
}

/**
 * @brief  防冲撞操作，读取卡片唯一序列号 UID (4字节)
 * @param  pSnr: 输出 4 字节卡号缓冲
 * @retval MI_OK: 成功
 */
int8_t RC522_Anticoll(uint8_t *pSnr)
{
    int8_t status;
    uint8_t i, snr_check = 0;
    uint16_t unLen = 0;
    uint8_t ucComMF522Buf[RC522_MAX_RLEN];

    RC522_ClearBitMask(Status2Reg, 0x08);
    RC522_WriteRawRC(BitFramingReg, 0x00);
    RC522_ClearBitMask(CollReg, 0x80);

    ucComMF522Buf[0] = PICC_ANTICOLL1;
    ucComMF522Buf[1] = 0x20;

    status = RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 2, ucComMF522Buf, &unLen);

    if (status == MI_OK)
    {
        for (i = 0; i < 4; i++)
        {
            *(pSnr + i) = ucComMF522Buf[i];
            snr_check ^= ucComMF522Buf[i];
        }
        if (snr_check != ucComMF522Buf[4])
        {
            status = MI_ERR;
        }
    }

    RC522_SetBitMask(CollReg, 0x80);
    return status;
}

/**
 * @brief  选定卡片
 * @param  pSnr: 卡片序列号 (4 字节)
 * @retval MI_OK: 成功
 */
int8_t RC522_SelectTag(uint8_t *pSnr)
{
    int8_t status;
    uint8_t i;
    uint16_t unLen = 0;
    uint8_t ucComMF522Buf[RC522_MAX_RLEN];

    ucComMF522Buf[0] = PICC_ANTICOLL1;
    ucComMF522Buf[1] = 0x70;
    ucComMF522Buf[6] = 0;
    for (i = 0; i < 4; i++)
    {
        ucComMF522Buf[i + 2] = *(pSnr + i);
        ucComMF522Buf[6] ^= *(pSnr + i);
    }
    RC522_CalulateCRC(ucComMF522Buf, 7, &ucComMF522Buf[7]);

    RC522_ClearBitMask(Status2Reg, 0x08);

    status = RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 9, ucComMF522Buf, &unLen);

    if ((status == MI_OK) && (unLen == 0x18 || unLen == 24))
    {
        status = MI_OK;
    }
    else
    {
        status = MI_ERR;
    }

    return status;
}

/**
 * @brief  验证卡片扇区密码
 */
int8_t RC522_AuthState(uint8_t auth_mode, uint8_t addr, uint8_t *pKey, uint8_t *pSnr)
{
    int8_t status;
    uint16_t unLen = 0;
    uint8_t i, ucComMF522Buf[RC522_MAX_RLEN];

    ucComMF522Buf[0] = auth_mode;
    ucComMF522Buf[1] = addr;
    for (i = 0; i < 6; i++)
    {
        ucComMF522Buf[i + 2] = *(pKey + i);
    }
    for (i = 0; i < 4; i++)
    {
        ucComMF522Buf[i + 8] = *(pSnr + i);
    }

    status = RC522_ComMF522(PCD_AUTHENT, ucComMF522Buf, 12, ucComMF522Buf, &unLen);
    if ((status != MI_OK) || (!(RC522_ReadRawRC(Status2Reg) & 0x08)))
    {
        status = MI_ERR;
    }

    return status;
}

/**
 * @brief  读取卡片一个块的数据 (16 字节)
 */
int8_t RC522_Read(uint8_t addr, uint8_t *pData)
{
    int8_t status;
    uint16_t unLen = 0;
    uint8_t i, ucComMF522Buf[RC522_MAX_RLEN];

    ucComMF522Buf[0] = PICC_READ;
    ucComMF522Buf[1] = addr;
    RC522_CalulateCRC(ucComMF522Buf, 2, &ucComMF522Buf[2]);

    status = RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 4, ucComMF522Buf, &unLen);
    if ((status == MI_OK) && (unLen == 0x90))
    {
        for (i = 0; i < 16; i++)
        {
            *(pData + i) = ucComMF522Buf[i];
        }
    }
    else
    {
        status = MI_ERR;
    }

    return status;
}

/**
 * @brief  写入卡片一个块的数据 (16 字节)
 */
int8_t RC522_Write(uint8_t addr, uint8_t *pData)
{
    int8_t status;
    uint16_t unLen = 0;
    uint8_t i, ucComMF522Buf[RC522_MAX_RLEN];

    ucComMF522Buf[0] = PICC_WRITE;
    ucComMF522Buf[1] = addr;
    RC522_CalulateCRC(ucComMF522Buf, 2, &ucComMF522Buf[2]);

    status = RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 4, ucComMF522Buf, &unLen);

    if ((status != MI_OK) || (unLen != 4) || ((ucComMF522Buf[0] & 0x0F) != 0x0A))
    {
        status = MI_ERR;
    }

    if (status == MI_OK)
    {
        for (i = 0; i < 16; i++)
        {
            ucComMF522Buf[i] = *(pData + i);
        }
        RC522_CalulateCRC(ucComMF522Buf, 16, &ucComMF522Buf[16]);

        status = RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 18, ucComMF522Buf, &unLen);
        if ((status != MI_OK) || (unLen != 4) || ((ucComMF522Buf[0] & 0x0F) != 0x0A))
        {
            status = MI_ERR;
        }
    }

    return status;
}

/**
 * @brief  钱包扣款和充值
 */
int8_t RC522_Value(uint8_t dd_mode, uint8_t addr, uint8_t *pValue)
{
    int8_t status;
    uint16_t unLen = 0;
    uint8_t ucComMF522Buf[RC522_MAX_RLEN];

    ucComMF522Buf[0] = dd_mode;
    ucComMF522Buf[1] = addr;
    RC522_CalulateCRC(ucComMF522Buf, 2, &ucComMF522Buf[2]);

    status = RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 4, ucComMF522Buf, &unLen);

    if ((status != MI_OK) || (unLen != 4) || ((ucComMF522Buf[0] & 0x0F) != 0x0A))
    {
        status = MI_ERR;
    }

    if (status == MI_OK)
    {
        memcpy(ucComMF522Buf, pValue, 4);
        RC522_CalulateCRC(ucComMF522Buf, 4, &ucComMF522Buf[4]);
        unLen = 0;
        status = RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 6, ucComMF522Buf, &unLen);
        if (status != MI_ERR)
        {
            status = MI_OK;
        }
    }

    if (status == MI_OK)
    {
        ucComMF522Buf[0] = PICC_TRANSFER;
        ucComMF522Buf[1] = addr;
        RC522_CalulateCRC(ucComMF522Buf, 2, &ucComMF522Buf[2]);

        status = RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 4, ucComMF522Buf, &unLen);

        if ((status != MI_OK) || (unLen != 4) || ((ucComMF522Buf[0] & 0x0F) != 0x0A))
        {
            status = MI_ERR;
        }
    }
    return status;
}

/**
 * @brief  备份钱包块
 */
int8_t RC522_BakValue(uint8_t sourceaddr, uint8_t goaladdr)
{
    int8_t status;
    uint16_t unLen = 0;
    uint8_t ucComMF522Buf[RC522_MAX_RLEN];

    ucComMF522Buf[0] = PICC_RESTORE;
    ucComMF522Buf[1] = sourceaddr;
    RC522_CalulateCRC(ucComMF522Buf, 2, &ucComMF522Buf[2]);

    status = RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 4, ucComMF522Buf, &unLen);

    if ((status != MI_OK) || (unLen != 4) || ((ucComMF522Buf[0] & 0x0F) != 0x0A))
    {
        status = MI_ERR;
    }

    if (status == MI_OK)
    {
        ucComMF522Buf[0] = 0;
        ucComMF522Buf[1] = 0;
        ucComMF522Buf[2] = 0;
        ucComMF522Buf[3] = 0;
        RC522_CalulateCRC(ucComMF522Buf, 4, &ucComMF522Buf[4]);

        status = RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 6, ucComMF522Buf, &unLen);
        if (status != MI_ERR)
        {
            status = MI_OK;
        }
    }

    if (status != MI_OK)
    {
        return MI_ERR;
    }

    ucComMF522Buf[0] = PICC_TRANSFER;
    ucComMF522Buf[1] = goaladdr;
    RC522_CalulateCRC(ucComMF522Buf, 2, &ucComMF522Buf[2]);

    status = RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 4, ucComMF522Buf, &unLen);

    if ((status != MI_OK) || (unLen != 4) || ((ucComMF522Buf[0] & 0x0F) != 0x0A))
    {
        status = MI_ERR;
    }

    return status;
}

/**
 * @brief  命令卡片进入休眠状态
 * @retval MI_OK: 成功
 */
int8_t RC522_Halt(void)
{
    uint16_t unLen = 0;
    uint8_t ucComMF522Buf[RC522_MAX_RLEN];

    ucComMF522Buf[0] = PICC_HALT;
    ucComMF522Buf[1] = 0;
    RC522_CalulateCRC(ucComMF522Buf, 2, &ucComMF522Buf[2]);

    RC522_ComMF522(PCD_TRANSCEIVE, ucComMF522Buf, 4, ucComMF522Buf, &unLen);

    return MI_OK;
}

/**
 * @brief  初始化 RC522 模块
 */
void RC522_Init(void)
{
    RC522_CS_H();
    RC522_RST_H();

    RC522_Reset();
    RC522_ConfigISOType('A');
}

/**
 * @brief  便捷函数: 一键寻卡并读取卡片 4 字节 UID
 * @param  card_id: 存放 4 字节卡号的数组
 * @retval MI_OK: 成功读到卡片, 其他: 未寻到卡或错误
 */
int8_t RC522_ReadCardID(uint8_t *card_id)
{
    int8_t status;
    uint8_t tag_type[2];

    // 1. 寻卡 (先寻所有卡 PICC_REQALL，兼容手机NFC、校园CPU卡及休眠卡)
    status = RC522_Request(PICC_REQALL, tag_type);
    if (status != MI_OK)
    {
        status = RC522_Request(PICC_REQIDL, tag_type);
    }
    if (status != MI_OK)
    {
        return status;
    }

    // 2. 防冲撞获取 4 字节 UID
    status = RC522_Anticoll(card_id);
    if (status != MI_OK)
    {
        return status;
    }

    // 3. 选卡 (尝试选卡，不影响卡号获取结果)
    RC522_SelectTag(card_id);
    return MI_OK;
}

/**
 * @brief  根据 2 字节卡类型代码返回对应的卡片名称字符串
 * @param  card_type: 卡片类型代码
 * @retval 字符串指针
 */
const char *RC522_GetCardTypeName(uint16_t card_type)
{
    switch (card_type)
    {
    case 0x4400:
        return "Mifare UltraLight";
    case 0x0400:
        return "Mifare One (S50)";
    case 0x0200:
        return "Mifare One (S70)";
    case 0x0800:
        return "Mifare Pro (X)";
    case 0x4403:
        return "Mifare DESFire";
    default:
        return "Unknown Card";
    }
}
