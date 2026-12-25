#ifndef __HX711_H
#define __HX711_H

#include "main.h" // 替换为HAL库头文件

// SCL和SDA引脚定义
#define SGP30_SCL_PIN GPIO_PIN_5
#define SGP30_SDA_PIN GPIO_PIN_4
#define SGP30_GPIO_PORT GPIOB

// SDA读取宏定义
#define SGP30_SDA_READ() HAL_GPIO_ReadPin(SGP30_GPIO_PORT, SGP30_SDA_PIN)

// SGP30的读写地址
#define SGP30_read 0xB1
#define SGP30_write 0xB0

void SGP30_IIC_Start(void);
void SGP30_IIC_Stop(void);
void SGP30_IIC_Send_Byte(uint8_t txd);
uint16_t SGP30_IIC_Read_Byte(unsigned char ack);
uint8_t SGP30_IIC_Wait_Ack(void);
void SGP30_IIC_Ack(void);
void SGP30_IIC_NAck(void);
void SGP30_IIC_Write_One_Byte(uint8_t daddr, uint8_t addr, uint8_t data);
uint8_t SGP30_IIC_Read_One_Byte(uint8_t daddr, uint8_t addr);
void SGP30_Init(void);
void SGP30_Write(uint8_t a, uint8_t b);
uint32_t SGP30_Read(void);
void TVOC_DISPLAY(void);
void TVOC_Init(void);

#endif