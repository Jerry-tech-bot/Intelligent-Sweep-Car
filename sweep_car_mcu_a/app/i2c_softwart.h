#ifndef __I2C_H
#define __I2C_H
 
#include "stm32f1xx_hal.h"
#include "system.h"
#include "main.h"

void i2c_start(void);
void i2c_stop(void);
void i2c_sendbyte(uint8_t byte);
uint8_t i2c_receivebyte(void);
void i2c_sendack(uint8_t ack);
uint8_t i2c_receiveack(void);
void Delay_us(uint32_t us);
 
#endif 