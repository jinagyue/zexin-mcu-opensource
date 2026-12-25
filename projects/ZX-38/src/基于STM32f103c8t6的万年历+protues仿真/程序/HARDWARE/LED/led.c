/******************************************************************************

 ******************************************************************************
*  文 件 名   : LED.c
基本IO使用程序
******************************************************************************/
#include "led.h"

// IO初始化
void LED_Init(void)
{

	GPIO_InitTypeDef  GPIO_InitStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);	 //使能PB端口时钟
	
	GPIO_InitStructure.GPIO_Pin =GPIO_Pin_13;				 //蜂鸣器控制脚 低电平有效
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; 		 //推挽输出
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;		 //IO口速度为50MHz
	GPIO_Init(GPIOC, &GPIO_InitStructure);					 //根据设定参数初始化
	GPIO_SetBits(GPIOC,GPIO_Pin_13);						 //输出高

}


