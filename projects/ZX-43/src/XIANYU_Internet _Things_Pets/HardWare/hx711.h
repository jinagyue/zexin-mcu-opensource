#ifndef __HX711_H
#define __HX711_H

#include "main.h"
#include "Delay.h"

/***************根据自己需求更改****************/
// HX711 GPIO宏定义
#define HX711_SCK_GPIO_PORT GPIOB
#define HX711_SCK_GPIO_PIN GPIO_PIN_4

#define HX711_DT_GPIO_PORT GPIOB
#define HX711_DT_GPIO_PIN GPIO_PIN_5
/*********************END**********************/

// HAL库引脚操作宏定义
#define HX711_SCK_H HAL_GPIO_WritePin(HX711_SCK_GPIO_PORT, HX711_SCK_GPIO_PIN, GPIO_PIN_SET)
#define HX711_SCK_L HAL_GPIO_WritePin(HX711_SCK_GPIO_PORT, HX711_SCK_GPIO_PIN, GPIO_PIN_RESET)

// 读取DT引脚状态，返回 1 (高电平) 或 0 (低电平)
#define HX711_DT_READ (HAL_GPIO_ReadPin(HX711_DT_GPIO_PORT, HX711_DT_GPIO_PIN) == GPIO_PIN_SET)

uint32_t HX711_GetData(void);

#endif /* __HX711_H */
