#ifndef __SERVO_H
#define __SERVO_H

#include "main.h" // 包含 STM32 HAL 库头文件

// 舵机角度范围
#define SERVO_MIN_ANGLE 0.0f
#define SERVO_MAX_ANGLE 180.0f

// 舵机脉冲宽度范围 (单位：微秒)
// SG90标准: 0°=500us, 90°=1500us, 180°=2500us
#define SERVO_MIN_PULSE_US 500
#define SERVO_MAX_PULSE_US 2500
#define SERVO_PERIOD_US 20000 // 舵机周期 20ms (50Hz)

// 软件PWM定时器周期 (单位：微秒)
#define SERVO_SW_TIMER_INTERVAL_US 50

// 舵机工作模式枚举
typedef enum
{
    SERVO_MODE_HW_PWM = 0, // 硬件定时器PWM通道控制
    SERVO_MODE_SW_PWM      // 软件IO翻转控制(依赖定时器中断)
} ServoMode_t;

// 舵机句柄结构体定义
typedef struct
{
    ServoMode_t mode; // 当前舵机工作模式

    // --- 硬件PWM专属成员 ---
    TIM_HandleTypeDef *htim; // 绑定的定时器句柄 (例如 &htim4)
    uint32_t channel;        // 绑定的定时器通道 (例如 TIM_CHANNEL_1)

    // --- 软件PWM专属成员 ---
    GPIO_TypeDef *port;         // GPIO端口
    uint16_t pin;               // GPIO引脚
    uint8_t is_high;            // 当前IO状态
    uint32_t total_counter;     // 周期总计数（用于50us中断累加）
    uint32_t target_high_count; // 目标高电平计数值

    // --- 通用状态成员 ---
    uint16_t current_pulse_us; // 当前脉冲宽度 (us)
    float current_angle;       // 当前角度 (0-180)

} Servo_HandleTypeDef;

// 全局函数声明
void Servo_Init_HW(Servo_HandleTypeDef *hservo, TIM_HandleTypeDef *htim, uint32_t channel);
void Servo_Init_SW(Servo_HandleTypeDef *hservo, GPIO_TypeDef *port, uint16_t pin);
void Servo_SetAngle(Servo_HandleTypeDef *hservo, float angle);
float Servo_GetAngle(Servo_HandleTypeDef *hservo);
void Servo_SW_TimerCallback(Servo_HandleTypeDef *hservo);

#endif /* __SERVO_H */
