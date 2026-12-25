#ifndef __PWM_H
#define __PWM_H
#include "sys.h"

#define ENABLE_BUCK_SD  GPIO_ResetBits(GPIOB,GPIO_Pin_12)
#define DISABLE_BUCK_SD  GPIO_SetBits(GPIOB,GPIO_Pin_12)

void BUCK_SDIO_Init(void);
void TIM1_PWM_Init(u16 arr,u16 psc);

#endif
