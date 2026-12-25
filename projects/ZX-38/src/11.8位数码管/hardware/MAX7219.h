#ifndef __MAX7219__H__
#define __MAX7219__H__
#include "stm32f10x.h"                  // Device header
#include "delay.h"
#include "math.h"
#define clk GPIO_Pin_0
#define load  GPIO_Pin_1
#define din GPIO_Pin_2

#define LOAD(x) 	GPIO_WriteBit (GPIOB,load,(BitAction)x);
#define CLK(x) 	    GPIO_WriteBit (GPIOB,clk ,(BitAction)x);
#define DIN(x) 		GPIO_WriteBit (GPIOB,din ,(BitAction)x);

#define LINE  0x0A
#define E     0x0B
#define H     0x0C
#define L     0x0D
#define P     0x0E
#define blank 0x0F

void MAX7219_Init(uint8_t BCD,uint8_t Intensity,uint8_t DisplayNum);
void MAX7219_ShowNum(uint8_t location,uint8_t num,uint8_t dot);
void MAX7219_Clear(void);
void MAX7219_Stopwatch(uint16_t time);
#endif
