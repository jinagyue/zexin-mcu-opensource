#ifndef __HCSR04_H
#define __HCSR04_H

#include "main.h" // 确保包含 HAL 库定义

// 状态机定义
#define HCSR04_STATE_IDLE          0
#define HCSR04_STATE_WAIT_RISING   1
#define HCSR04_STATE_WAIT_FALLING  2
#define HCSR04_STATE_COMPLETE      3

// 简单的微秒延时宏 (根据主频调整，或者使用 DWT)
// 假设主频 72MHz，循环大概消耗的时间，用于Trig脉冲
#define HCSR04_DELAY_US(x)  do{ volatile int i = x * 10; while(i--) __NOP(); } while(0)

typedef struct {
    // 硬件句柄
    TIM_HandleTypeDef* Htim;
    uint32_t Channel;            // TIM_CHANNEL_x
    HAL_TIM_ActiveChannel ActiveChannel; // HAL_TIM_ACTIVE_CHANNEL_x
    GPIO_TypeDef* TrigPort;
    uint16_t TrigPin;

    // 运行时变量
    volatile uint8_t  State;       // 当前状态
    volatile float    Distance;    // 测距结果 (cm)
    volatile uint32_t RisingTime;  // 上升沿计数值
    volatile uint32_t FallingTime; // 下降沿计数值
    
    // 【关键新增】超时判断基准
    uint32_t StartTick;            
    
} HCSR04_Handle_t;

// 函数声明
void HCSR04_Init(HCSR04_Handle_t *hcsr, TIM_HandleTypeDef *htim, uint32_t Channel, GPIO_TypeDef *TrigPort, uint16_t TrigPin);
void HCSR04_Trigger(HCSR04_Handle_t *hcsr);
uint8_t HCSR04_Process_IT(HCSR04_Handle_t *hcsr, TIM_HandleTypeDef *htim);
void HCSR04_Check_Timeout(HCSR04_Handle_t *hcsr, uint32_t timeout_ms);
float HCSR04_ReadDistance(HCSR04_Handle_t *hcsr);

#endif
