#include "Servo.h"

/**
 * @brief 初始化舵机为硬件PWM模式
 * @param hservo: 舵机句柄
 * @param htim: 定时器句柄指针 (如 &htim4)
 * @param channel: 定时器通道 (如 TIM_CHANNEL_1)
 * @note  注意：传入的定时器需提前配置好。频率应为1MHz(即1us计数1次)，Period为20000(20ms周期)
 */
void Servo_Init_HW(Servo_HandleTypeDef *hservo, TIM_HandleTypeDef *htim, uint32_t channel)
{
  hservo->mode = SERVO_MODE_HW_PWM;
  hservo->htim = htim;
  hservo->channel = channel;

  hservo->current_angle = 90.0f; // 默认停在90度位置
  hservo->current_pulse_us = SERVO_MIN_PULSE_US +
                             (uint16_t)(((SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US) * hservo->current_angle) / SERVO_MAX_ANGLE);

  // 启动硬件PWM输出
  __HAL_TIM_SET_COMPARE(hservo->htim, hservo->channel, hservo->current_pulse_us);
  HAL_TIM_PWM_Start(hservo->htim, hservo->channel);
}

/**
 * @brief 初始化舵机为软件IO控制模式
 * @param hservo: 舵机句柄
 * @param port: GPIO端口
 * @param pin: GPIO引脚
 * @note  需要外部开启一个50us的定时器中断，并在回调中调用 Servo_SW_TimerCallback()
 */
void Servo_Init_SW(Servo_HandleTypeDef *hservo, GPIO_TypeDef *port, uint16_t pin)
{
  hservo->mode = SERVO_MODE_SW_PWM;
  hservo->port = port;
  hservo->pin = pin;

  hservo->is_high = 0;
  hservo->total_counter = 0;
  hservo->current_angle = 90.0f; // 默认停在90度位置
  hservo->current_pulse_us = SERVO_MIN_PULSE_US +
                             (uint16_t)(((SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US) * hservo->current_angle) / SERVO_MAX_ANGLE);

  // 计算对应的50us中断计数值
  hservo->target_high_count = hservo->current_pulse_us / SERVO_SW_TIMER_INTERVAL_US;

  // 初始化引脚拉低
  HAL_GPIO_WritePin(hservo->port, hservo->pin, GPIO_PIN_RESET);
}

/**
 * @brief 设置舵机角度 (兼容软/硬件模式)
 * @param hservo: 舵机句柄
 * @param angle: 目标角度(0~180)
 */
void Servo_SetAngle(Servo_HandleTypeDef *hservo, float angle)
{
  // 1. 软件限幅
  if (angle > SERVO_MAX_ANGLE)
    angle = SERVO_MAX_ANGLE;
  if (angle < SERVO_MIN_ANGLE)
    angle = SERVO_MIN_ANGLE;

  hservo->current_angle = angle;

  // 2. 线性插值计算当前脉冲宽度 (微秒)
  hservo->current_pulse_us = SERVO_MIN_PULSE_US +
                             (uint16_t)(((SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US) * angle) / SERVO_MAX_ANGLE);

  // 3. 根据不同模式执行底层驱动
  if (hservo->mode == SERVO_MODE_HW_PWM)
  {
    // 硬件模式：直接修改CCR寄存器改变占空比
    __HAL_TIM_SET_COMPARE(hservo->htim, hservo->channel, hservo->current_pulse_us);
  }
  else if (hservo->mode == SERVO_MODE_SW_PWM)
  {
    // 软件模式：更新高电平目标计数值
    hservo->target_high_count = hservo->current_pulse_us / SERVO_SW_TIMER_INTERVAL_US;
  }
}

/**
 * @brief 获取当前舵机角度
 * @param hservo: 舵机句柄
 * @retval 当前角度
 */
float Servo_GetAngle(Servo_HandleTypeDef *hservo)
{
  return hservo->current_angle;
}

/**
 * @brief 软件PWM定时器核心回调函数
 * @param hservo: 舵机句柄
 * @note  必须放在50us的定时器中断服务函数(或HAL_TIM_PeriodElapsedCallback)中调用。
 * 如果当前处于硬件PWM模式，该函数将直接返回，不占用CPU资源。
 */
void Servo_SW_TimerCallback(Servo_HandleTypeDef *hservo)
{
  // 仅在软件PWM模式下工作
  if (hservo->mode != SERVO_MODE_SW_PWM)
    return;

  hservo->total_counter++;

  // 周期起点 (例如 0ms)
  if (hservo->total_counter == 1)
  {
    HAL_GPIO_WritePin(hservo->port, hservo->pin, GPIO_PIN_SET);
    hservo->is_high = 1;
  }
  // 达到目标脉宽 (例如 1.5ms)
  else if ((hservo->total_counter == hservo->target_high_count + 1) && hservo->is_high)
  {
    HAL_GPIO_WritePin(hservo->port, hservo->pin, GPIO_PIN_RESET);
    hservo->is_high = 0;
  }
  // 周期终点 (例如 20ms = 400个50us)
  else if (hservo->total_counter >= (SERVO_PERIOD_US / SERVO_SW_TIMER_INTERVAL_US))
  {
    hservo->total_counter = 0; // 计数器清零，准备进入下一个PWM周期
  }
}