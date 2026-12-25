#ifndef __key_H
#define __key_H	 
#include "sys.h"



#define KEY0  GPIO_ReadInputDataBit(GPIOB,GPIO_Pin_12)	//设置键
#define KEY1  GPIO_ReadInputDataBit(GPIOB,GPIO_Pin_13)	//设置加
#define KEY2  GPIO_ReadInputDataBit(GPIOB,GPIO_Pin_14)	//设置减
#define KEY3  GPIO_ReadInputDataBit(GPIOB,GPIO_Pin_15)	//设置闹钟
#define KEY4  GPIO_ReadInputDataBit(GPIOB,GPIO_Pin_11)	//切换


#define KEY5  GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_4)	//
#define KEY6  GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_5)	//
#define KEY7  GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_6)	//

extern unsigned char Ahour;		//默认闹钟8:30
extern unsigned char Amin;


unsigned char KEY_Scan(unsigned char mode);

void KEY_Init(void);					//初始化端口
void KEY_Set(void);						//设定

void KEY_Set_DSS(void);					//设置倒计时
	

void KEY_Set_Alarm(void);				//设置闹钟

#endif



