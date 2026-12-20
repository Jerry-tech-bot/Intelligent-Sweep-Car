#include "comm.h"
#include "encoder.h"
#include "mpu6050_plus.h"
#include "control.h"
#include <string.h>

// #define COMM_USART huart3

// 指令
uint8_t Command;

// 发送数组
unsigned char TxByte;
char TxBuffer[256];
uint8_t TxCounter = 0;

// 接收数组
unsigned char RxByte;
char RxFlag = 0;
char RxBuffer[256];
uint8_t RxCounter = 0;

void COMM_Init(){
	HAL_UART_Receive_IT(&COMM_USART, &RxByte, 1);
}

// 串口发送
void COMM_Transmit(){
	TxBuffer[0] = ENCODER_GetSpeed(); 
	TxBuffer[1] = ENCODER_GetDistance(); 
	TxBuffer[2] = MPU6050_GetEulerYaw();
	TxBuffer[3] = 0x0D;
	TxBuffer[4] = 0x0A;
	HAL_UART_Transmit(&COMM_USART, (uint8_t*)TxBuffer, 5, 0xffff);
	memset(TxBuffer, 0x00, sizeof(TxBuffer));
	uint8_t TxCounter = 0;
}

// 串口接收（中断中仅收包并置标志，不执行耗时/阻塞控制）
void COMM_Receive(){
	if(RxCounter >= 255)  //溢出判断
	{
		RxCounter = 0;
		memset(RxBuffer,0x00,sizeof(RxBuffer)); 	  
	}
	else
	{
		RxBuffer[RxCounter++] = RxByte;   //接收数据转存
		if(RxCounter >= 2 && (RxBuffer[RxCounter-1] == 0x0A) && (RxBuffer[RxCounter-2] == 0x0D)) //判断结束位
		{
			Command = RxBuffer[0];
			RxFlag = 1;
			RxCounter = 0;
			memset(RxBuffer,0x00,sizeof(RxBuffer)); //清空数组
		}
	}
	HAL_UART_Receive_IT(&COMM_USART, &RxByte, 1);
}

// 在主循环中处理已接收到的控制指令
void COMM_Process(){
	if(!RxFlag)
		return;
	RxFlag = 0;
	switch(Command){
		case FORWARD:  CONTROL_GoStraight(200); break;
		case BACKWARD: CONTROL_GoStraight(-200); break;
		case STOP:     CONTROL_Clean(); break;
		case LEFT:     CONTROL_TurnSpeed(120); break;
		case RIGHT:    CONTROL_TurnSpeed(-120); break;
	}
}