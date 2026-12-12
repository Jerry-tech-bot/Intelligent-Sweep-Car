#ifndef __RC522_H
#define __RC522_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "main.h"
#include "spi.h"
#include <stdint.h>
#include <string.h>

/* SPI 硬件句柄定义 (匹配 main.h 中的 RC522_SPI) */
#ifndef RC522_SPI
#define RC522_SPI hspi1
#endif

/* 片选与复位引脚控制宏 */
#define RC522_CS_H() HAL_GPIO_WritePin(RC522_CS_GPIO_Port, RC522_CS_Pin, GPIO_PIN_SET)
#define RC522_CS_L() HAL_GPIO_WritePin(RC522_CS_GPIO_Port, RC522_CS_Pin, GPIO_PIN_RESET)
#define RC522_RST_H() HAL_GPIO_WritePin(RC522_RST_GPIO_Port, RC522_RST_Pin, GPIO_PIN_SET)
#define RC522_RST_L() HAL_GPIO_WritePin(RC522_RST_GPIO_Port, RC522_RST_Pin, GPIO_PIN_RESET)

/* RC522 缓冲区最大长度 */
#define RC522_MAX_RLEN 18

/* 通信状态返回值 */
#define MI_OK 0
#define MI_NOTAGERR (-1)
#define MI_ERR (-2)

/* MF522 命令字 */
#define PCD_IDLE 0x00       // 取消当前命令
#define PCD_AUTHENT 0x0E    // 验证密钥
#define PCD_RECEIVE 0x08    // 接收数据
#define PCD_TRANSMIT 0x04   // 发送数据
#define PCD_TRANSCEIVE 0x0C // 发送并接收数据
#define PCD_RESETPHASE 0x0F // 复位
#define PCD_CALCCRC 0x03    // CRC计算

/* Mifare_One 卡片命令字 */
#define PICC_REQIDL 0x26    // 寻天线区内未进入休眠状态
#define PICC_REQALL 0x52    // 寻天线区内全部卡
#define PICC_ANTICOLL1 0x93 // 防冲撞第1级 (4字节卡序列号)
#define PICC_ANTICOLL2 0x95 // 防冲撞第2级
#define PICC_AUTHENT1A 0x60 // 验证 A 密钥
#define PICC_AUTHENT1B 0x61 // 验证 B 密钥
#define PICC_READ 0x30      // 读块
#define PICC_WRITE 0xA0     // 写块
#define PICC_DECREMENT 0xC0 // 扣款
#define PICC_INCREMENT 0xC1 // 充值
#define PICC_RESTORE 0xC2   // 调块数据到缓冲区
#define PICC_TRANSFER 0xB0  // 保存缓冲区中数据
#define PICC_HALT 0x50      // 休眠

/* MF522 寄存器定义 */
// PAGE 0: 命令与状态
#define RFU00 0x00
#define CommandReg 0x01
#define ComIEnReg 0x02
#define DivlEnReg 0x03
#define ComIrqReg 0x04
#define DivIrqReg 0x05
#define ErrorReg 0x06
#define Status1Reg 0x07
#define Status2Reg 0x08
#define FIFODataReg 0x09
#define FIFOLevelReg 0x0A
#define WaterLevelReg 0x0B
#define ControlReg 0x0C
#define BitFramingReg 0x0D
#define CollReg 0x0E
#define RFU0F 0x0F

// PAGE 1: 调制与控制
#define RFU10 0x10
#define ModeReg 0x11
#define TxModeReg 0x12
#define RxModeReg 0x13
#define TxControlReg 0x14
#define TxAutoReg 0x15
#define TxSelReg 0x16
#define RxSelReg 0x17
#define RxThresholdReg 0x18
#define DemodReg 0x19
#define RFU1A 0x1A
#define RFU1B 0x1B
#define MifareReg 0x1C
#define RFU1D 0x1D
#define RFU1E 0x1E
#define SerialSpeedReg 0x1F

// PAGE 2: 配置与定时器
#define RFU20 0x20
#define CRCResultRegM 0x21
#define CRCResultRegL 0x22
#define RFU23 0x23
#define ModWidthReg 0x24
#define RFU25 0x25
#define RFCfgReg 0x26
#define GsNReg 0x27
#define CWGsCfgReg 0x28
#define ModGsCfgReg 0x29
#define TModeReg 0x2A
#define TPrescalerReg 0x2B
#define TReloadRegH 0x2C
#define TReloadRegL 0x2D
#define TCounterValueRegH 0x2E
#define TCounterValueRegL 0x2F

// PAGE 3: 测试寄存器
#define RFU30 0x30
#define TestSel1Reg 0x31
#define TestSel2Reg 0x32
#define TestPinEnReg 0x33
#define TestPinValueReg 0x34
#define TestBusReg 0x35
#define AutoTestReg 0x36
#define VersionReg 0x37
#define AnalogTestReg 0x38
#define TestDAC1Reg 0x39
#define TestDAC2Reg 0x3A
#define TestADCReg 0x3B
#define RFU3C 0x3C
#define RFU3D 0x3D
#define RFU3E 0x3E
#define RFU3F 0x3F

/* 底层 SPI 与寄存器操作函数 */
uint8_t RC522_SPI_ReadWriteByte(uint8_t tx_data);
void RC522_WriteRawRC(uint8_t Address, uint8_t value);
uint8_t RC522_ReadRawRC(uint8_t Address);
void RC522_SetBitMask(uint8_t reg, uint8_t mask);
void RC522_ClearBitMask(uint8_t reg, uint8_t mask);
void RC522_CalulateCRC(uint8_t *pIndata, uint8_t len, uint8_t *pOutData);

/* 模块初始化与控制函数 */
int8_t RC522_Reset(void);
void RC522_AntennaOn(void);
void RC522_AntennaOff(void);
int8_t RC522_ConfigISOType(uint8_t type);
void RC522_Init(void);
uint8_t RC522_ReadVersion(void);

/* ISO14443A / Mifare 卡交互操作函数 */
int8_t RC522_ComMF522(uint8_t Command, uint8_t *pInData, uint8_t InLenByte, uint8_t *pOutData, uint16_t *pOutLenBit);
int8_t RC522_Request(uint8_t req_code, uint8_t *pTagType);
int8_t RC522_Anticoll(uint8_t *pSnr);
int8_t RC522_SelectTag(uint8_t *pSnr);
int8_t RC522_AuthState(uint8_t auth_mode, uint8_t addr, uint8_t *pKey, uint8_t *pSnr);
int8_t RC522_Read(uint8_t addr, uint8_t *pData);
int8_t RC522_Write(uint8_t addr, uint8_t *pData);
int8_t RC522_Value(uint8_t dd_mode, uint8_t addr, uint8_t *pValue);
int8_t RC522_BakValue(uint8_t sourceaddr, uint8_t goaladdr);
int8_t RC522_Halt(void);

/* 便捷读卡函数 */
int8_t RC522_ReadCardID(uint8_t *card_id);
const char *RC522_GetCardTypeName(uint16_t card_type);

#ifdef __cplusplus
}
#endif

#endif /* __RC522_H */
