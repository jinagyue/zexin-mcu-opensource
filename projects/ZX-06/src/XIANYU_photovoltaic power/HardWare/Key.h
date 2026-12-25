#ifndef __KEY_H
#define __KEY_H

#include "main.h"

#define KEY_COUNT 4

#define KEY_1 0
#define KEY_2 1
#define KEY_3 2
#define KEY_4 3

#define KEY_HOLD 0x01
#define KEY_DOWN 0x02
#define KEY_UP 0x04
#define KEY_SINGLE 0x08
#define KEY_DOUBLE 0x10
#define KEY_LONG 0x20
#define KEY_REPEAT 0x40

#define key_1_GPIOx GPIOB
#define key_1_GPIO_Pin GPIO_PIN_10

#define key_2_GPIOx GPIOB
#define key_2_GPIO_Pin GPIO_PIN_11

#define key_3_GPIOx GPIOB
#define key_3_GPIO_Pin GPIO_PIN_12

#define key_4_GPIOx GPIOB
#define key_4_GPIO_Pin GPIO_PIN_13

#define key_1() HAL_GPIO_ReadPin(key_1_GPIOx, key_1_GPIO_Pin)
#define key_2() HAL_GPIO_ReadPin(key_2_GPIOx, key_2_GPIO_Pin)
#define key_3() HAL_GPIO_ReadPin(key_3_GPIOx, key_3_GPIO_Pin)
#define key_4() HAL_GPIO_ReadPin(key_4_GPIOx, key_4_GPIO_Pin)

void Key_Init(void);
uint8_t Key_Check(uint8_t n, uint8_t Flag);
void Key_Tick(void);
void key_Call(void);

#endif
