#include "i2c_softwart.h"

/*
#define MPU6050_SCL_Pin GPIO_PIN_6
#define MPU6050_SCL_GPIO_Port GPIOB
#define MPU6050_SDA_Pin GPIO_PIN_7
#define MPU6050_SDA_GPIO_Port GPIOB
*/

void i2c_scl_write(uint8_t bit)
{
    HAL_GPIO_WritePin(MPU6050_SCL_GPIO_Port,MPU6050_SCL_Pin,(GPIO_PinState)bit);
    Delay_us(1);
}
void i2c_sda_write(uint8_t bit)
{
    HAL_GPIO_WritePin(MPU6050_SDA_GPIO_Port,MPU6050_SDA_Pin,(GPIO_PinState)bit);
    Delay_us(1);
}
uint8_t i2c_sda_read(void)
{
    uint8_t bit;
    bit = HAL_GPIO_ReadPin(MPU6050_SDA_GPIO_Port,MPU6050_SDA_Pin);
    Delay_us(1);
    return bit;
}
 

 
void i2c_start(void)
{
    i2c_sda_write(1);
    i2c_scl_write(1);
    i2c_sda_write(0);
    i2c_scl_write(0);
}
 
void i2c_stop(void)
{
    i2c_sda_write(0);
    i2c_scl_write(1);
    i2c_sda_write(1);
}
 
void i2c_sendbyte(uint8_t byte)
{
    uint8_t i;
    for(i = 0;i < 8;i++)
    {
        i2c_sda_write(byte & (0x80 >> i));
        i2c_scl_write(1);
        i2c_scl_write(0);
    }
}
 
uint8_t i2c_receivebyte(void)
{
    uint8_t byte = 0x00;
    uint8_t i;
 
    i2c_sda_write(1);   //主机释放SDA，从机给应答，所以仍是低电平
    for(i = 0;i < 8;i++)
    {
        i2c_scl_write(1);
        if(i2c_sda_read() == 1)
        {
            byte |= (0x80 >> i);
        }
        i2c_scl_write(0);
    }
 
    return byte;
}
 
void i2c_sendack(uint8_t ack)
{
    
    i2c_sda_write(ack);
    i2c_scl_write(1);
    i2c_scl_write(0);
}
 
uint8_t i2c_receiveack(void)
{
    uint8_t ack;
 
    i2c_sda_write(1);   //主机释放SDA，从机给应答，所以仍是低电平
    i2c_scl_write(1);
    ack = i2c_sda_read();
    i2c_scl_write(0);
 
    return ack;
}
 