#ifndef __SERVO_H
#define __SERVO_H

#include "main.h"
#include "gpio.h"

// 舵机角度范围
#define SERVO_MIN_ANGLE 0
#define SERVO_MAX_ANGLE 180

// 舵机脉冲宽度范围 (单位：微秒)
#define SERVO_MIN_PULSE_WIDTH_US 500.0f  // 对应0度 (0.5ms)
#define SERVO_MAX_PULSE_WIDTH_US 2500.0f // 对应180度 (2.5ms)
#define SERVO_PERIOD_US 20000.0f          // 舵机周期20ms (50Hz)

// 定时器周期 (50微秒)
#define TIMER_INTERVAL_US 50

// 舵机结构体定义
typedef struct {
    GPIO_TypeDef* port;
    uint16_t pin;
    float current_pulse_width_us;  // 当前脉冲宽度（微秒）
    uint8_t is_high;               // 当前IO状态
    uint32_t high_counter;         // 高电平持续计数（乘以50us就是实际时间）
    uint32_t total_counter;        // 总计数（乘以50us就是一个完整周期）
    uint32_t target_high_count;    // 目标高电平计数
} Servo_HandleTypeDef;

// 函数声明
void Servo_Init(Servo_HandleTypeDef* hservo, GPIO_TypeDef* port, uint16_t pin);
void Servo_SetAngle(Servo_HandleTypeDef* hservo, uint8_t angle);
uint8_t Servo_GetAngle(Servo_HandleTypeDef* hservo);
void Servo_TimerCallback(void);
void Servo_GPIO_Init(void);
#endif
