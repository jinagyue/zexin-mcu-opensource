#include "Servo.h"

// 舵机实例
Servo_HandleTypeDef g_servo;

/**
 * @brief 初始化舵机
 * @param hservo: 舵机句柄
 * @param port: GPIO端口
 * @param pin: GPIO引脚
 */
void Servo_Init(Servo_HandleTypeDef *hservo, GPIO_TypeDef *port, uint16_t pin)
{
    hservo->port = port;
    hservo->pin = pin;
    hservo->current_pulse_width_us = SERVO_MIN_PULSE_WIDTH_US; // 默认为0度位置
    hservo->is_high = 0;
    hservo->high_counter = 0;
    hservo->total_counter = 0;
    hservo->target_high_count = (uint32_t)(SERVO_MIN_PULSE_WIDTH_US / TIMER_INTERVAL_US);

    // 初始化GPIO为低电平
    HAL_GPIO_WritePin(hservo->port, hservo->pin, GPIO_PIN_RESET);
}

/**
 * @brief 设置舵机角度
 * @param hservo: 舵机句柄
 * @param angle: 角度值(0-180)
 */
void Servo_SetAngle(Servo_HandleTypeDef *hservo, uint8_t angle)
{
    // 限制角度范围
    if (angle > SERVO_MAX_ANGLE)
        angle = SERVO_MAX_ANGLE;
    else if (angle < SERVO_MIN_ANGLE)
        angle = SERVO_MIN_ANGLE;

    // 根据角度计算脉冲宽度（微秒）
    // 线性插值公式: pulse_width = min + (max-min) * (angle/180)
    hservo->current_pulse_width_us = SERVO_MIN_PULSE_WIDTH_US +
                                     ((SERVO_MAX_PULSE_WIDTH_US - SERVO_MIN_PULSE_WIDTH_US) *
                                      (float)angle / 180.0f);

    // 计算对应的计数次数（每个tick是50us）
    hservo->target_high_count = (uint32_t)(hservo->current_pulse_width_us / TIMER_INTERVAL_US);
}

/**
 * @brief 获取当前舵机角度
 * @param hservo: 舵机句柄
 * @retval 当前角度值
 */
uint8_t Servo_GetAngle(Servo_HandleTypeDef *hservo)
{
    // 根据当前脉冲宽度反推角度
    float angle = (hservo->current_pulse_width_us - SERVO_MIN_PULSE_WIDTH_US) /
                  (SERVO_MAX_PULSE_WIDTH_US - SERVO_MIN_PULSE_WIDTH_US) * 180.0f;

    if (angle > 180.0f)
        return 180;
    if (angle < 0.0f)
        return 0;

    return (uint8_t)(angle + 0.5f); // 四舍五入
}

/**
 * @brief 定时器回调函数，用于模拟PWM输出
 *        需要在50us定时器中断中调用
 */
void Servo_TimerCallback(void)
{
    g_servo.total_counter++;

    // 每个周期开始时拉高电平
    if (g_servo.total_counter == 1)
    {
        HAL_GPIO_WritePin(g_servo.port, g_servo.pin, GPIO_PIN_SET);
        g_servo.is_high = 1;
        g_servo.high_counter = 1;
    }
    // 达到目标脉冲宽度后拉低电平
    else if (g_servo.total_counter == g_servo.target_high_count + 1 && g_servo.is_high)
    {
        HAL_GPIO_WritePin(g_servo.port, g_servo.pin, GPIO_PIN_RESET);
        g_servo.is_high = 0;
    }
    // 一个完整周期结束 (20ms = 20000us, 除以50us等于400次)
    else if (g_servo.total_counter >= (uint32_t)(SERVO_PERIOD_US / TIMER_INTERVAL_US))
    {
        g_servo.total_counter = 0; // 重置计数器，开始新周期
    }
}

/**
 * @brief 初始化全局舵机对象
 */
void Servo_GPIO_Init(void)
{
    Servo_Init(&g_servo, GPIOB, GPIO_PIN_6);
    // 设置初始角度为0度
    Servo_SetAngle(&g_servo, 0);
}