#ifndef __KEY__H__
#define __KEY__H__

#define PE(x)  	GPIO_WriteBit(GPIOE,GPIO_Pin_10,(BitAction)x);
#include "stm32f10x.h"                  // Device header
#include "delay.h"
void Key_Init(void);
uint8_t Get_KeyNum(void);

#endif 
