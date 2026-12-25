/**
  ******************************************************************************
  * @file    ds18b20.h
  * @brief   DS18B20 数字温度传感器驱动头文件
  * @note    单总线 (One-Wire) 协议, 数据引脚 PA0
  *          精度: 12-bit (0.0625°C), 转换时间 ~750ms
  ******************************************************************************
  */

#ifndef __DS18B20_H
#define __DS18B20_H

#include "sys.h"
#include "delay.h"

/* ======================== 引脚定义 ======================== */
#define DS18B20_DQ_PORT     GPIOA
#define DS18B20_DQ_PIN      GPIO_Pin_0
#define DS18B20_DQ_RCC      RCC_APB2Periph_GPIOA

/* DQ 引脚方向控制 */
#define DS18B20_DQ_OUT()    do { DS18B20_DQ_PORT->CRL &= 0xFFFFFFF0; \
                                  DS18B20_DQ_PORT->CRL |= 0x00000003; } while(0)
#define DS18B20_DQ_IN()     do { DS18B20_DQ_PORT->CRL &= 0xFFFFFFF0; \
                                  DS18B20_DQ_PORT->CRL |= 0x00000008; } while(0)

/* DQ 引脚读写 */
#define DS18B20_DQ_H        (DS18B20_DQ_PORT->BSRR = (uint32_t)DS18B20_DQ_PIN)
#define DS18B20_DQ_L        (DS18B20_DQ_PORT->BRR  = (uint32_t)DS18B20_DQ_PIN)
#define DS18B20_DQ_R        (DS18B20_DQ_PORT->IDR  & (uint32_t)DS18B20_DQ_PIN)

/* ======================== ROM 命令 ======================== */
#define DS18B20_CMD_SEARCH_ROM      0xF0
#define DS18B20_CMD_READ_ROM        0x33
#define DS18B20_CMD_MATCH_ROM       0x55
#define DS18B20_CMD_SKIP_ROM        0xCC
#define DS18B20_CMD_ALARM_SEARCH    0xEC

/* ======================== 功能命令 ======================== */
#define DS18B20_CMD_CONVERT_T       0x44
#define DS18B20_CMD_WRITE_SCRATCH   0x4E
#define DS18B20_CMD_READ_SCRATCH    0xBE
#define DS18B20_CMD_COPY_SCRATCH    0x48
#define DS18B20_CMD_RECALL_E2       0xB8
#define DS18B20_CMD_READ_POWER      0xB4

/* ======================== API ======================== */

uint8_t DS18B20_Init(void);
float DS18B20_ReadTemp(void);

#endif /* __DS18B20_H */
