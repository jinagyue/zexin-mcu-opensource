#ifndef __LCD1602_H
#define __LCD1602_H		
#include "sys.h"	 


//管脚定义，移植修改区
//**************************************************************************************************************************
#define  LCD1602_GPIO     GPIOB

#define  GPIOCLK          RCC_APB2Periph_GPIOB

#define  RS		     GPIO_Pin_11
#define  RW		     GPIO_Pin_12
#define  EN		     GPIO_Pin_15
#define  Busy        GPIO_Pin_10
#define  LCD_GPIO_DAT     GPIO_Pin_3|GPIO_Pin_4|GPIO_Pin_5 |GPIO_Pin_6|GPIO_Pin_7|GPIO_Pin_8|GPIO_Pin_9|GPIO_Pin_10
#define  LCD_GPIO_CMD	  GPIO_Pin_11|GPIO_Pin_12|GPIO_Pin_15


#define    LCD_RS(x)   x ? GPIO_SetBits(GPIOA,RS):  GPIO_ResetBits(GPIOA,RS)
#define    LCD_RW(x)   x ? GPIO_SetBits(GPIOA,RW):  GPIO_ResetBits(GPIOA,RW)
#define    LCD_EN(x)   x ? GPIO_SetBits(GPIOA,EN):  GPIO_ResetBits(GPIOA,EN)

#define  Text_Busy	           GPIO_ReadInputDataBit(LCD1602_GPIO  ,Busy)  	//PBin(10)	用高八位 就是PB10第八位的话是PB10  
#define  LCD_WriteData(x)     {LCD1602_GPIO->BSRR = x<<3 & 0x07f8;LCD1602_GPIO->BRR = ((~x)<<3) & 0x07f8;}  //高8位的数据
//#define  LCD_WriteData(x)   {LCD1602_GPIO->BSRR = x    & 0x00ff;LCD1602_GPIO->BRR = ((~x)<<8) & 0x00ff;}  //低8位的数据


void Lcd1602_InitPort(void);				 //液晶1602接口初始化

void Lcd1602_Init(void);		 			 //LCD1602液晶初始化

void Lcd1602_Write_Com(unsigned char com);	 //液晶写命令

void Lcd1602_Write_Data(unsigned char dat);	 //液晶写数据

void Lcd1602_String(unsigned char x,unsigned char y,unsigned char *string);	//显示字符串


#endif  
	 
	 



