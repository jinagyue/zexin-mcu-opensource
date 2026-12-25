#ifndef _DS18B20_H
#define _DS18B20_H

#include "main.h"
#include <stdbool.h>

//DQ_GPIO
#define DQ_GPIO_Port  GPIOB
#define DQ_Pin        GPIO_PIN_5
//DS18B20指令
#define DS18B20_SKIP_ROM			0xCC
#define DS18B20_CONVERT_T			0x44
#define DS18B20_READ_SCRATCHPAD 	0xBE

//总线的电平
typedef enum 
{
	DQ_LEVEL_LOW = 0,
	DQ_LEVEL_HIGHT
}DQ_LEVEL_Type;

/* 引脚写高低电平 */
#define DQ_Write(Level)     if(Level) \
										HAL_GPIO_WritePin(DQ_GPIO_Port,DQ_Pin,GPIO_PIN_SET); \
						    else  \
										HAL_GPIO_WritePin(DQ_GPIO_Port,DQ_Pin,GPIO_PIN_RESET); 
//读取总线电平
#define DQ_Read        HAL_GPIO_ReadPin(DQ_GPIO_Port,DQ_Pin)												

//ROM指令
#define SKIP_ROM         0xCC     //跳过 ROM
#define CONVERT_TEMP     0x44    //转换温度
#define READ_SCRATCHPAD  0xBE   //读取暂存器内容
												
/*************************相关函数************************************************/	

void DQ_GPIO_Init(void);								
uint8_t Ds18b20_Init(void);
float Ds18b20_Get_Temp(void);												
void DS18B20_ConvertT(void);
bool Ds18b20_ReadTemp(float *temperature);
#endif /* _DS18B20_H */
								

