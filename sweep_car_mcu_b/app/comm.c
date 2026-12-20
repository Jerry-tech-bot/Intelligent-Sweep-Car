#include "comm.h"
#include <string.h>

// #define COMM_USART huart2

// 发送数组
unsigned char TxByte;
char TxBuffer[256];
uint8_t TxCounter = 0;

// 接收数组
unsigned char RxByte;
char RxFlag = 0;
char RxBuffer[256];
uint8_t RxCounter = 0;

// 小车数据
float Speed;
float Distance;
float Yaw;

// 接收中断开启
void COMM_Init(){
	HAL_UART_Receive_IT(&COMM_USART, &RxByte, 1);
}

// 串口发送
void COMM_Transmit(uint8_t cmd){
	TxBuffer[0] = cmd; 
	TxBuffer[1] = 0x0D; 
	TxBuffer[2] = 0x0A;
	HAL_UART_Transmit(&COMM_USART, (uint8_t*)TxBuffer, 3, 0xffff);
	memset(TxBuffer,0x00,sizeof(TxBuffer));
	uint8_t TxCounter = 0;
}

// 串口接收
void COMM_Receive(){
	if(RxCounter >= 255)  //溢出判断
	{
		RxCounter = 0;
		memset(RxBuffer,0x00,sizeof(RxBuffer)); 	  
	}
	else
	{
		RxBuffer[RxCounter++] = RxByte;   //接收数据转存
		if((RxBuffer[RxCounter-1] == 0x0A)&&(RxBuffer[RxCounter-2] == 0x0D)) //判断结束位
		{
			Speed = RxBuffer[0];
			Distance = RxBuffer[1];
			Yaw = RxBuffer[2];
			RxFlag = 1;
			RxCounter = 0;
			memset(RxBuffer,0x00,sizeof(RxBuffer)); //清空数组
			
		}
	}

	HAL_UART_Receive_IT(&COMM_USART, &RxByte, 1);
}

