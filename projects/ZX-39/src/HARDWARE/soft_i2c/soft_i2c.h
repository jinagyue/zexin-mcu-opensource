/**
  ******************************************************************************
  * @file    soft_i2c.h
  * @brief   软件模拟 I2C (Bit-banging) 驱动头文件
  * @note    使用 PB6(SCL), PB7(SDA), 开漏输出 + 内部上拉
  *          PB10/PB11 保留给 USART3 (ESP8266)
  ******************************************************************************
  */

#ifndef __SOFT_I2C_H
#define __SOFT_I2C_H

#include "sys.h"
#include "delay.h"

/* ======================== I2C 引脚宏定义 ======================== */
#define SOFT_I2C_SCL_PIN   GPIO_Pin_6
#define SOFT_I2C_SDA_PIN   GPIO_Pin_7
#define SOFT_I2C_PORT      GPIOB
#define SOFT_I2C_RCC       RCC_APB2Periph_GPIOB

/* ======================== I2C 时序延时 (72MHz) ======================== */
#define I2C_HALF_PERIOD_DELAY  delay_us(2)

/* ======================== GPIO 原子操作宏 ======================== */
#define SCL_H   (SOFT_I2C_PORT->BSRR = (uint32_t)SOFT_I2C_SCL_PIN)
#define SCL_L   (SOFT_I2C_PORT->BRR  = (uint32_t)SOFT_I2C_SCL_PIN)

#define SDA_H   (SOFT_I2C_PORT->BSRR = (uint32_t)SOFT_I2C_SDA_PIN)
#define SDA_L   (SOFT_I2C_PORT->BRR  = (uint32_t)SOFT_I2C_SDA_PIN)

#define SDA_R   (SOFT_I2C_PORT->IDR  & (uint32_t)SOFT_I2C_SDA_PIN)

/* ======================== API ======================== */

void Soft_I2C_Init(void);

void I2C_Start(void);
void I2C_Stop(void);
uint8_t I2C_WaitAck(void);
void I2C_Ack(void);
void I2C_Nack(void);
void I2C_SendByte(uint8_t data);
uint8_t I2C_ReadByte(uint8_t ack);

#endif /* __SOFT_I2C_H */
