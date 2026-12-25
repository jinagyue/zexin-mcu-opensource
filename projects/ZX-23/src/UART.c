#include <REGX51.H>
#include <Delay.h>
#include <stdio.h>
 
/**
  * @brief  串口发送一个字节数据
  * @param  Byte 要发送的一个字节数据
  * @retval 无
  */
void UART_SendByte(unsigned char Byte)
{
	SBUF=Byte;
	while(TI==0);
	TI=0;
}

char putchar(char c)//重定向
{
    UART_SendByte(c);
    return c;
}
void Uart1_Init(void)	//9600bps@11.0592MHz
{
	PCON |= 0x80;		//使能波特率倍速位SMOD
	SCON = 0x50;		//8位数据,可变波特率
	TMOD &= 0x0F;		//设置定时器模式
	TMOD |= 0x20;		//设置定时器模式
	TL1 = 0xFA;			//设置定时初始值
	TH1 = 0xFA;			//设置定时重载值
	ET1 = 0;			//禁止定时器中断
	TR1 = 1;			//定时器1开始计时
	EA = 1;
  ES =1 ;  //串口中断
}

//void main()
//{
//    UART_init();
//    while(1)
//    {
//        printf("hello world");
//        Delay(2000);
//    }
//}