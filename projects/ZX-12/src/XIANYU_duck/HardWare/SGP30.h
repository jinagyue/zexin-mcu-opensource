#ifndef __SGP30_H
#define __SGP30_H

#include "main.h" // 替换为HAL库头文件

#define  SGP30_Hardware    0   


void TVOC_Init(void);
void TVOC_DISPLAY(void);
#if  SGP30_Hardware
// SGP30 I2C地址定义（7位地址0x58）
#define SGP30_ADDR_WRITE 0xB0  // 0x58 << 1 (写操作)
#define SGP30_ADDR_READ  0xB1  // 0x58 << 1 | 0x01 (读操作)


HAL_StatusTypeDef SGP30_IIC_Send_Byte(uint8_t txd);
uint8_t SGP30_IIC_Read_Byte(uint8_t ack);
HAL_StatusTypeDef SGP30_IIC_Read_MultiByte(uint8_t *data, uint16_t len);
void SGP30_Init(void);
HAL_StatusTypeDef SGP30_Write(uint8_t a, uint8_t b);
uint32_t SGP30_Read(void);


#else
//端口移植

#define PORT_SGP30      GPIOB

#define GPIO_SCL                 GPIO_PIN_11
#define GPIO_SDA                 GPIO_PIN_10

// 设置SDA为输出模式（开漏输出，上拉，高速）
#define SDA_OUT()   {                                                \
                        GPIO_InitTypeDef GPIO_InitStructure = {0};    \
                        GPIO_InitStructure.Pin       = GPIO_SDA;      \
                        GPIO_InitStructure.Mode      = GPIO_MODE_OUTPUT_OD;  \
                        GPIO_InitStructure.Pull      = GPIO_PULLUP;   \
                        GPIO_InitStructure.Speed     = GPIO_SPEED_FREQ_HIGH; \
                        HAL_GPIO_Init(PORT_SGP30, &GPIO_InitStructure);     \
                    }

// 设置SDA为输入模式（上拉输入）
#define SDA_IN()    {                                                 \
                        GPIO_InitTypeDef GPIO_InitStructure = {0};     \
                        GPIO_InitStructure.Pin       = GPIO_SDA;       \
                        GPIO_InitStructure.Mode      = GPIO_MODE_INPUT; \
                        GPIO_InitStructure.Pull      = GPIO_PULLUP;   \
                        GPIO_InitStructure.Speed     = GPIO_SPEED_FREQ_HIGH;\
                        HAL_GPIO_Init(PORT_SGP30, &GPIO_InitStructure);      \
                    }

// 获取SDA引脚电平（返回GPIO_PIN_SET/GPIO_PIN_RESET）
#define SDA_GET()       HAL_GPIO_ReadPin(PORT_SGP30, GPIO_SDA)

// SDA输出电平控制（x为真时输出高电平，否则低电平）
#define SDA(x)          HAL_GPIO_WritePin(PORT_SGP30, GPIO_SDA, (x ? GPIO_PIN_SET : GPIO_PIN_RESET))

// SCL输出电平控制（x为真时输出高电平，否则低电平）
#define SCL(x)          HAL_GPIO_WritePin(PORT_SGP30, GPIO_SCL, (x ? GPIO_PIN_SET : GPIO_PIN_RESET))

void SGP30_Init(void);
uint32_t SGP30_Read(void);
void SGP30_Write_cmd(uint8_t a, uint8_t b);
#endif

										
#endif
