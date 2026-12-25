#ifndef __SGP30_H
#define __SGP30_H

#include "main.h" // 替换为HAL库头文件




// SGP30 I2C地址定义（7位地址0x58）
#define SGP30_ADDR_WRITE 0xB0  // 0x58 << 1 (写操作)
#define SGP30_ADDR_READ  0xB1  // 0x58 << 1 | 0x01 (读操作)

HAL_StatusTypeDef SGP30_IIC_Send_Byte(uint8_t txd);
uint8_t SGP30_IIC_Read_Byte(uint8_t ack);
HAL_StatusTypeDef SGP30_IIC_Read_MultiByte(uint8_t *data, uint16_t len);
void SGP30_Init(void);
HAL_StatusTypeDef SGP30_Write(uint8_t a, uint8_t b);
uint32_t SGP30_Read(void);
void TVOC_DISPLAY(void);
void TVOC_Init(void);

#endif
