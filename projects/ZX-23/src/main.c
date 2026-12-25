#include <REGX52.H>
#include "LCD1602.h"
#include "Key.h"
#include "AT24C02.h"
#include "Delay.h"
#include "string.h"
#include "UART.h"
#include <stdio.h>

#define BUF_SIZE 64
unsigned char KeyNum;
unsigned int Num;
unsigned char len;
char UartBuf[BUF_SIZE];	   // 串口接收缓冲区
unsigned char UartCnt = 0; // 接收计数器
unsigned char flag;
void main()
{
	// 初始化LCD屏幕
	LCD_Init();
	// 在LCD上显示"Data:"
	LCD_ShowString(1, 1, "Data:");
	// 清空第二行，用于后续显示数据
	LCD_ShowString(1, 6, "                "); // 清空第二行
	LCD_ShowString(2, 1, "                "); // 清空第二行
	// 初始化UART1
	Uart1_Init();
	while (1)
	{
		// 获取按键值
		KeyNum = Key();
		// 当UART缓冲区中有新数据且标志位为1时
		if (UartBuf[0] != '\0' && flag == 1) // 有新数据到达
		{
			// 计算字符串长度
			len = strlen(UartBuf);
			flag = 0;
			// 清空两行显示，为显示新数据做准备
			LCD_ShowString(1, 6, "                "); // 清空第二行
			LCD_ShowString(2, 1, "                "); // 清空第二行
			//  优先在第一行显示
			if (len <= 11) // 第一行剩余空间足够时，直接显示在第一行"Data:"之后显示全部字符
			{
				// 从第6列开始显示数据
				LCD_ShowString(1, 6, UartBuf);
				LCD_ShowString(2, 1, "                "); // 清空第二行
			}
			// 第一行剩余空间不足时换到第二行
			else if (len <= 27) // 11(第一行剩余)+16(第二行)
			{
				// 显示前11个字符在第一行"Data:"之后
				char firstLinePart[12];
				strncpy(firstLinePart, UartBuf, 11);
				firstLinePart[11] = '\0';
				LCD_ShowString(1, 6, firstLinePart);

				// 显示剩余字符在第二行
				LCD_ShowString(2, 1, UartBuf + 11);
			}
			// 超过27字符截断显示
			else
			{
				char displayBuf[28];
				strncpy(displayBuf, UartBuf, 27);
				displayBuf[27] = '\0';

				// 显示前11个字符在第一行"Data:"之后
				LCD_ShowString(1, 6, displayBuf);
				// 显示剩余16个字符在第二行
				LCD_ShowString(2, 1, displayBuf + 11);
			}
			// 打印UART缓冲区中的数据
			printf("UartRoutine: %s\r\n", UartBuf);
			len = 0;
			// 清空UART缓冲区
			memset(UartBuf, '\0', BUF_SIZE); // 清空缓冲区
		}

		if (KeyNum == 1) // K1按键，Num自增
		{
			KeyNum = 0;
			P3_4=!P3_4;  //按键切换模块开启
			// printf("hello\r\n");
		}
	}
}

void UART_Routine() interrupt 4
{
	if (RI == 1) // 如果接收标志位为1，接收到了数据
	{
		if (UartCnt < BUF_SIZE - 1) // 缓冲区未满
		{
			if (SBUF == '\n' || SBUF == '\r' || SBUF == '\x0d') // 接收到换行符
			{
				UartBuf[UartCnt] = '\0'; // 字符串结束符
				flag = 1;
				// len=UartCnt;
				UartCnt = 0;
			}
			else
			{
				UartBuf[UartCnt++] = SBUF; // 存储接收到的字符
			}
		}
		else // 缓冲区已满
		{
			UartBuf[BUF_SIZE - 1] = '\0'; // 强制结束字符串

			UartCnt = 0;
		}

		// UART_SendByte(SBUF); // 将收到的数据发回串口
		RI = 0; // 接收标志位清0
	}
}
