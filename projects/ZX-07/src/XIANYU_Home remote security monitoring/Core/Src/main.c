/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2025 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <math.h>              // 数学函数库
#include <stdbool.h>           // 布尔类型定义
#include <stdio.h>             // 标准输入输出库
#include <string.h>            // 字符串操作函数
#include "DHT11.h"             // DHT11温湿度传感器驱动
#include "Delay.h"             // 延时函数
#include "Key.h"               // 按键检测驱动
#include "OLED.h"              // OLED显示屏驱动
#include "Serial.h"            // 串口通信驱动
#include "threshold_setting.h" // 阈值设置模块

// 默认阈值设定
#define TEMP_HIGH_DEFAULT 40      // 温度上限默认值
#define TEMP_LOW_DEFAULT 5        // 温度下限默认值
#define HUMI_HIGH_DEFAULT 80      // 湿度上限默认值
#define HUMI_LOW_DEFAULT 20       // 湿度下限默认值
#define GAS_THRESHOLD_DEFAULT 35  // 气体浓度阈值默认值(ppm)
#define RISK_THRESHOLD_DEFAULT 60 // 风险评分阈值默认值
#define MQ135_READ_TIMES 20

// 门传感器引脚定义
#define DOOR_SENSOR_PORT GPIOA
#define DOOR_SENSOR_PIN GPIO_PIN_1
#define DOOR_SENSOR_ACTIVE_LEVEL GPIO_PIN_RESET

// 人体红外传感器引脚定义
#define PIR_SENSOR_PORT GPIOA
#define PIR_SENSOR_PIN GPIO_PIN_4
#define PIR_SENSOR_ACTIVE_LEVEL GPIO_PIN_RESET

// 火焰传感器引脚定义
#define FLAME_SENSOR_PORT GPIOA
#define FLAME_SENSOR_PIN GPIO_PIN_0
#define FLAME_SENSOR_ACTIVE_LEVEL GPIO_PIN_RESET

// 报警LED灯引脚定义
#define ALARM_LED_PORT GPIOA
#define ALARM_LED_PIN GPIO_PIN_8

// 蜂鸣器引脚定义
#define BUZZER_PORT GPIOB
#define BUZZER_PIN GPIO_PIN_7

// 显示页面总数
#define DISPLAY_PAGE_COUNT 3
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
// 阈值索引枚举，对应不同的环境参数阈值
typedef enum
{
  IDX_TEMP_HIGH = 0,  // 温度上限
  IDX_TEMP_LOW,       // 温度下限
  IDX_HUMI_HIGH,      // 湿度上限
  IDX_HUMI_LOW,       // 湿度下限
  IDX_GAS_THRESHOLD,  // 气体浓度阈值
  IDX_RISK_THRESHOLD, // 风险评分阈值
  IDX_COUNT           // 阈值总数
} ThresholdIndex_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
char json_buffer[512]; // JSON数据缓冲区，用于发送传感器数据
uint32_t ADC_Value[1]; // ADC采样值数组，用于气体传感器

// 系统状态变量
uint8_t wifi_flag = 0;             // WiFi连接标志
uint8_t security_armed = 1;        // 安防布防状态（1为布防，0为撤防）
uint8_t door_open = 0;             // 门状态（1为开启，0为关闭）
uint8_t pir_detected = 0;          // 人体红外检测状态（1为检测到，0为未检测到）
uint8_t flame_detected = 0;        // 火焰检测状态（1为检测到，0为未检测到）
uint8_t buzzer_state = 0;          // 蜂鸣器状态（1为开启，0为关闭）
uint8_t alarm_led_state = 0;       // 报警LED状态（1为开启，0为关闭）
uint8_t manual_buzzer_request = 0; // 手动蜂鸣器请求
uint8_t manual_led_request = 0;    // 手动LED请求
uint8_t display_page = 0;          // 当前显示页面索引

// 传感器数据
uint16_t gas_raw = 0;    // 原始气体传感器数据
uint16_t risk_score = 0; // 风险评分
// 环境数据
float temperature = 0.0f; // 当前温度值
float humidity = 0.0f;    // 当前湿度值
float gas_ppm = 0.0f;     // 当前MQ135气体浓度(ppm)

// 系统模式和风险等级
HomeMode_t system_mode = HOME_MODE_AUTO;    // 系统工作模式（自动/手动）
RiskLevel_t risk_level = RISK_LEVEL_NORMAL; // 风险等级
AlarmType_t active_alarm = ALARM_NONE;      // 当前激活报警类型

// 状态管理变量
static uint32_t alarm_toggle_tick = 0; // 报警切换时间戳
static uint32_t last_dht_tick = 0;     // 上次DHT11读取时间戳

// 阈值配置数组，包含各项环境参数的默认值和范围
ThresholdItemConfig threshold_config[] = {
    {"TempHi", TEMP_HIGH_DEFAULT, -10, 80},      // 温度上限：默认40，范围-10到80
    {"TempLo", TEMP_LOW_DEFAULT, -20, 60},       // 温度下限：默认5，范围-20到60
    {"HumiHi", HUMI_HIGH_DEFAULT, 10, 100},      // 湿度上限：默认80，范围10到100
    {"HumiLo", HUMI_LOW_DEFAULT, 0, 90},         // 湿度下限：默认20，范围0到90
    {"GasPPM", GAS_THRESHOLD_DEFAULT, 5, 1000},  // 气体浓度阈值：默认35ppm，范围5到1000ppm
    {"RiskTH", RISK_THRESHOLD_DEFAULT, 20, 100}, // 风险阈值：默认60，范围20到100
};
uint8_t threshold_count = sizeof(threshold_config) / sizeof(ThresholdItemConfig); // 阈值配置项数量
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void UpdateSensorData(void);                                 // 更新传感器数据
static void EvaluateSecurityModel(void);                            // 评估安防模型
static void AlarmOutput_Process(void);                              // 处理报警输出
static void DisplayPage_Overview(void);                             // 显示概览页面
static void DisplayPage_Security(void);                             // 显示安防页面
static void DisplayPage_Status(void);                               // 显示状态页面
static void DisplayCurrentPage(void);                               // 显示当前页面
static void RemoteCommand_Parse(const uint8_t *data, uint16_t len); // 解析远程命令
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/**
 * @brief 读取传感器引脚状态
 * @param port 传感器连接的GPIO端口
 * @param pin 传感器连接的GPIO引脚
 * @param active_level 传感器激活电平
 * @return 返回传感器激活状态（1为激活，0为未激活）
 */
static uint8_t ReadSensorActive(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState active_level)
{
  return (HAL_GPIO_ReadPin(port, pin) == active_level) ? 1U : 0U;
}

/**
 * @brief 控制报警LED灯
 * @param state LED灯状态（1为开启，0为关闭）
 */
static void Control_AlarmLed(uint8_t state)
{
  // 根据电路设计，高电平点亮LED
  HAL_GPIO_WritePin(ALARM_LED_PORT, ALARM_LED_PIN, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  alarm_led_state = state ? 1U : 0U;
}

/**
 * @brief 控制蜂鸣器
 * @param state 蜂鸣器状态（1为开启，0为关闭）
 */
static void Control_Buzzer(uint8_t state)
{
  // 根据电路设计，低电平触发蜂鸣器
  HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, state ? GPIO_PIN_RESET : GPIO_PIN_SET);
  buzzer_state = state ? 1U : 0U;
}

/**
 * @brief 读取门传感器状态
 * @return 门状态（1为开启，0为关闭）
 */
static uint8_t DoorSensor_Read(void)
{
  return ReadSensorActive(DOOR_SENSOR_PORT, DOOR_SENSOR_PIN, DOOR_SENSOR_ACTIVE_LEVEL);
}

/**
 * @brief 读取人体红外传感器状态
 * @note 传感器原始输出为低电平有效，检测到人体时引脚为0
 * @return 人体检测状态（1为检测到，0为未检测到）
 */
static uint8_t PirSensor_Read(void)
{
  return ReadSensorActive(PIR_SENSOR_PORT, PIR_SENSOR_PIN, PIR_SENSOR_ACTIVE_LEVEL);
}

/**
 * @brief 读取火焰传感器状态
 * @return 火焰检测状态（1为检测到，0为未检测到）
 */
static uint8_t FlameSensor_Read(void)
{
  return ReadSensorActive(FLAME_SENSOR_PORT, FLAME_SENSOR_PIN, FLAME_SENSOR_ACTIVE_LEVEL);
}

/**
 * @brief 读取MQ135 ADC原始值
 * @return ADC采样值
 */
static float MQ135_ADC_Read(void)
{
  gas_raw = (ADC_Value[0] > 4095U) ? 4095U : (uint16_t)ADC_Value[0];
  return (float)gas_raw;
}

/**
 * @brief 使用指定公式计算MQ135气体浓度
 * @return 气体浓度(ppm)
 */
static float MQ135_GetData_PPM(void)
{
  float tempData = 0.0f;

  for (uint8_t i = 0; i < MQ135_READ_TIMES; i++)
  {
    tempData += MQ135_ADC_Read();
    HAL_Delay(5);
  }
  tempData /= MQ135_READ_TIMES;

  {
    float Vol = (tempData * 5.0f / 4096.0f);
    float RS = (5.0f - Vol) / (Vol * 0.5f + 0.0001f);
    float R0 = 6.64f;
    float ppm = powf(11.5428f * R0 / RS, 0.6549f);

    if (ppm < 0.0f)
    {
      ppm = 0.0f;
    }
    if (ppm > 9999.0f)
    {
      ppm = 9999.0f;
    }

    return ppm;
  }
}

/**
 * @brief 获取风险等级文本表示
 * @param level 风险等级枚举值
 * @return 风险等级文本字符串
 */
static const char *RiskLevel_Text(RiskLevel_t level)
{
  switch (level)
  {
  case RISK_LEVEL_ATTENTION:
    return "ATTN"; // 注意
  case RISK_LEVEL_WARNING:
    return "WARN"; // 警告
  case RISK_LEVEL_DANGER:
    return "DANGER"; // 危险
  case RISK_LEVEL_NORMAL:
  default:
    return "NORMAL"; // 正常
  }
}

/**
 * @brief 获取报警类型完整文本
 * @param alarm 报警类型枚举值
 * @return 报警类型文本字符串
 */
static const char *AlarmType_Text(AlarmType_t alarm)
{
  switch (alarm)
  {
  case ALARM_INTRUSION:
    return "intrusion"; // 入侵
  case ALARM_FIRE:
    return "fire"; // 火灾
  case ALARM_GAS:
    return "gas"; // 气体泄漏
  case ALARM_ENVIRONMENT:
    return "env"; // 环境异常
  case ALARM_MULTI:
    return "multi"; // 多种报警
  case ALARM_NONE:
  default:
    return "normal"; // 无报警
  }
}

/**
 * @brief 获取报警类型简短文本
 * @param alarm 报警类型枚举值
 * @return 报警类型简短文本字符串
 */
static const char *AlarmType_ShortText(AlarmType_t alarm)
{
  switch (alarm)
  {
  case ALARM_INTRUSION:
    return "INTRU"; // 入侵
  case ALARM_FIRE:
    return "FIRE"; // 火灾
  case ALARM_GAS:
    return "GAS"; // 气体
  case ALARM_ENVIRONMENT:
    return "ENV"; // 环境
  case ALARM_MULTI:
    return "MULTI"; // 多重
  case ALARM_NONE:
  default:
    return "NONE"; // 无
  }
}

/**
 * @brief 判断报警类型是否为严重级别
 * @param alarm 报警类型
 * @return 1为严重级别，0为非严重级别
 */
static uint8_t Alarm_IsCritical(AlarmType_t alarm)
{
  return (alarm == ALARM_INTRUSION || alarm == ALARM_FIRE || alarm == ALARM_GAS || alarm == ALARM_MULTI) ? 1U : 0U;
}

/**
 * @brief 更新传感器数据
 * @note 定期读取各个传感器的数据并更新全局变量
 */
static void UpdateSensorData(void)
{
  float new_temperature;        // 新读取的温度值
  float new_humidity;           // 新读取的湿度值
  uint32_t now = HAL_GetTick(); // 当前系统时间戳

  // 读取各传感器状态
  door_open = DoorSensor_Read();       // 门状态
  pir_detected = PirSensor_Read();     // 人体红外
  flame_detected = FlameSensor_Read(); // 火焰传感器
  gas_ppm = MQ135_GetData_PPM();       // 气体浓度

  // 每隔2秒读取一次DHT11温湿度数据（避免频繁读取导致错误）
  if (last_dht_tick == 0U || (now - last_dht_tick) >= 2000U)
  {
    if (DHT11_Read(&new_temperature, &new_humidity))
    {
      temperature = new_temperature;
      humidity = new_humidity;
    }
    last_dht_tick = now;
  }
}

/**
 * @brief 评估安防模型并确定风险等级和报警类型
 * @note 根据传感器数据和用户设定的阈值来评估当前安全状况
 */
static void EvaluateSecurityModel(void)
{
  uint16_t score = 0;                                                      // 风险评分
  int temp_high = ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH);         // 获取温度上限阈值
  int temp_low = ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW);           // 获取温度下限阈值
  int humi_high = ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH);         // 获取湿度上限阈值
  int humi_low = ThresholdSetting_GetCurrentValue(IDX_HUMI_LOW);           // 获取湿度下限阈值
  int gas_threshold = ThresholdSetting_GetCurrentValue(IDX_GAS_THRESHOLD); // 获取气体浓度阈值

  // 环境异常判断
  bool high_temp = temperature > (float)temp_high;                              // 高温
  bool low_temp = temperature < (float)temp_low;                                // 低温
  bool high_humi = humidity > (float)humi_high;                                 // 高湿
  bool low_humi = humidity < (float)humi_low;                                   // 低湿
  bool gas_alarm = gas_ppm >= (float)gas_threshold;                             // 气体超标
  bool intrusion_alarm = (security_armed != 0U) && (door_open || pir_detected); // 入侵检测
  bool env_alarm = high_temp || low_temp || high_humi || low_humi;              // 环境异常
  float gas_over = 0.0f;                                                        // 气体超限程度

  // 计算风险评分
  if (security_armed && door_open)
  {
    score += 35U; // 布防状态下开门
  }
  if (security_armed && pir_detected)
  {
    score += 30U; // 布防状态下检测到人体
  }
  if (security_armed && door_open && pir_detected)
  {
    score += 15U; // 布防状态下同时开门和检测到人体
  }
  if (flame_detected)
  {
    score += 70U; // 检测到火焰
  }
  if (gas_alarm)
  {
    gas_over = gas_ppm - (float)gas_threshold; // 计算超出阈值的气体浓度
    if (gas_over < 0.0f)
    {
      gas_over = 0.0f;
    }
    if (gas_over > 20.0f)
    {
      gas_over = 20.0f; // 限制气体超限最大值
    }
    score += (uint16_t)(40.0f + gas_over); // 添加基于气体超限程度的风险分
  }
  if (env_alarm)
  {
    if (high_temp || low_temp)
    {
      score += 15U; // 温度异常
    }
    if (high_humi || low_humi)
    {
      score += 10U; // 湿度异常
    }
  }
  if (flame_detected && gas_alarm)
  {
    score += 15U; // 同时检测到火焰和气体超标
  }

  // 风险评分限制在0-100之间
  if (score > 100U)
  {
    score = 100U;
  }

  risk_score = score; // 更新全局风险评分，供显示和报警逻辑使用

  // 根据风险评分确定风险等级
  if (risk_score >= 75U)
  {
    risk_level = RISK_LEVEL_DANGER; // 危险级（75-100分）
  }
  else if (risk_score >= 45U)
  {
    risk_level = RISK_LEVEL_WARNING; // 警告级（45-74分）
  }
  else if (risk_score >= 20U)
  {
    risk_level = RISK_LEVEL_ATTENTION; // 注意级（20-44分）
  }
  else
  {
    risk_level = RISK_LEVEL_NORMAL; // 正常级（0-19分）
  }

  // 根据各种传感器状态确定当前报警类型
  if ((intrusion_alarm && flame_detected) || (intrusion_alarm && gas_alarm) || (flame_detected && gas_alarm))
  {
    active_alarm = ALARM_MULTI; // 多种报警同时发生
  }
  else if (flame_detected)
  {
    active_alarm = ALARM_FIRE; // 火灾报警
  }
  else if (intrusion_alarm)
  {
    active_alarm = ALARM_INTRUSION; // 入侵报警
  }
  else if (gas_alarm)
  {
    active_alarm = ALARM_GAS; // 气体泄漏报警
  }
  else if (env_alarm)
  {
    active_alarm = ALARM_ENVIRONMENT; // 环境异常报警
  }
  else
  {
    active_alarm = ALARM_NONE; // 无报警
  }
}

/**
 * @brief 处理报警输出（LED和蜂鸣器）
 * @note 根据系统模式和风险等级决定是否启动报警设备
 */
static void AlarmOutput_Process(void)
{
  uint32_t now = HAL_GetTick();                                                                                  // 当前系统时间
  uint32_t interval;                                                                                             // 报警闪烁间隔
  uint8_t should_alarm;                                                                                          // 是否需要报警
  uint8_t critical_alarm = Alarm_IsCritical(active_alarm);                                                       // 是否为严重报警
  uint8_t risk_alarm = (risk_score >= (uint16_t)ThresholdSetting_GetCurrentValue(IDX_RISK_THRESHOLD)) ? 1U : 0U; // 是否超过风险阈值

  // 在手动模式下，蜂鸣器和LED仅响应手动请求，不受外部报警状态影响
  if (system_mode == HOME_MODE_MANUAL)
  {
    Control_AlarmLed(manual_led_request);  // 设置LED为手动请求状态
    Control_Buzzer(manual_buzzer_request); // 设置蜂鸣器为手动请求状态
    alarm_toggle_tick = 0U;                // 重置报警切换计时器
    return;
  }

  // 自动模式下根据报警状态和风险评分决定是否触发报警
  should_alarm = (active_alarm != ALARM_NONE) || critical_alarm || risk_alarm;

  // 如果不需要报警，则关闭所有报警设备
  if (!should_alarm)
  {
    Control_AlarmLed(0);    // 关闭报警LED
    Control_Buzzer(0);      // 关闭蜂鸣器
    alarm_toggle_tick = 0U; // 重置报警切换计时器
    return;
  }

  // 根据报警类型设置闪烁频率
  interval = (active_alarm == ALARM_FIRE || active_alarm == ALARM_GAS || active_alarm == ALARM_MULTI) ? 150U : 300U;

  // 控制报警设备闪烁
  if (alarm_toggle_tick == 0U || (now - alarm_toggle_tick) >= interval)
  {
    uint8_t next_state = alarm_led_state ? 0U : 1U; // 切换到相反状态
    alarm_toggle_tick = now;                        // 更新上次切换时间
    Control_AlarmLed(next_state);                   // 控制报警LED
    Control_Buzzer(next_state);                     // 控制蜂鸣器
  }
}

/**
 * @brief 显示概览页面
 * @note 显示主要的环境参数和系统状态信息
 */
static void DisplayPage_Overview(void)
{
  OLED_Printf(0, 0, OLED_8X16, "Home Security");                                      // 标题
  OLED_Printf(0, 16, OLED_8X16, "T:%.1fC H:%.0f%%", temperature, humidity);           // 温度和湿度
  OLED_Printf(0, 32, OLED_8X16, "Gas:%.0fppm Wi:%s", gas_ppm, wifi_flag ? "Y" : "N"); // 气体浓度和WiFi状态
  OLED_Printf(0, 48, OLED_8X16, "Mode:%s Arm:%s",
              system_mode == HOME_MODE_AUTO ? "AUTO" : "MAN",
              security_armed ? "Y" : "N"); // 系统模式和布防状态
}

/**
 * @brief 显示安防页面
 * @note 显示安防相关传感器状态和风险评估结果
 */
static void DisplayPage_Security(void)
{
  OLED_Printf(0, 0, OLED_8X16, "Door:%s PIR:%s",
              door_open ? "OPEN" : "SAFE",
              pir_detected ? "Y" : "N"); // 门状态和人体检测
  OLED_Printf(0, 16, OLED_8X16, "Flame:%s Risk:%u",
              flame_detected ? "Y" : "N",
              risk_score);                                                      // 火焰检测和风险评分
  OLED_Printf(0, 32, OLED_8X16, "Level:%s", RiskLevel_Text(risk_level));        // 风险等级
  OLED_Printf(0, 48, OLED_8X16, "Alarm:%s", AlarmType_ShortText(active_alarm)); // 当前报警类型
}

/**
 * @brief 显示状态页面
 * @note 显示系统运行状态和各项阈值设定
 */
static void DisplayPage_Status(void)
{
  OLED_Printf(0, 0, OLED_8X16, "B:%s L:%s Wi:%s",
              buzzer_state ? "ON" : "OFF",
              alarm_led_state ? "ON" : "OFF",
              wifi_flag ? "Y" : "N"); // 蜂鸣器、LED和WiFi状态
  OLED_Printf(0, 16, OLED_8X16, "Mode:%s Arm:%s",
              system_mode == HOME_MODE_AUTO ? "AUTO" : "MAN",
              security_armed ? "Y" : "N"); // 系统模式和布防状态
  OLED_Printf(0, 32, OLED_8X16, "T:%d/%d H:%d/%d",
              ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH),
              ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW),
              ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH),
              ThresholdSetting_GetCurrentValue(IDX_HUMI_LOW)); // 温度和湿度上下限
  OLED_Printf(0, 48, OLED_8X16, "Gas:%d Rk:%d",
              ThresholdSetting_GetCurrentValue(IDX_GAS_THRESHOLD),
              ThresholdSetting_GetCurrentValue(IDX_RISK_THRESHOLD)); // 气体阈值和风险阈值
}

/**
 * @brief 显示当前页面
 * @note 根据当前页面索引显示相应的界面
 */
static void DisplayCurrentPage(void)
{
  OLED_Clear(); // 清空屏幕

  // 根据页面索引显示相应内容
  switch (display_page)
  {
  case 1:
    DisplayPage_Security(); // 安防页面
    break;
  case 2:
    DisplayPage_Status(); // 状态页面
    break;
  case 0:
  default:
    DisplayPage_Overview(); // 概览页面
    break;
  }

  OLED_Update(); // 刷新显示
}

/**
 * @brief 从JSON字符串中提取整数字段
 * @param json JSON字符串指针
 * @param key 要查找的键名
 * @param value 输出参数，存放提取的整数值
 * @return 提取成功返回1，失败返回0
 */
static uint8_t ExtractIntField(const char *json, const char *key, int *value)
{
  const char *p = strstr(json, key); // 查找键名位置

  if (p == NULL)
  {
    return 0U; // 未找到键名
  }

  p = strchr(p, ':'); // 查找冒号位置
  if (p == NULL)
  {
    return 0U; // 未找到冒号
  }

  return (sscanf(p + 1, "%d", value) == 1) ? 1U : 0U; // 提取整数值
}

/**
 * @brief 解析远程命令
 * @param data 接收的数据指针
 * @param len 数据长度
 * @note 解析来自串口的命令，包括WiFi状态和阈值设置等
 */
static void RemoteCommand_Parse(const uint8_t *data, uint16_t len)
{
  char frame[RX_MAXLEN_UART2 + 1]; // 命令帧缓冲区
  const char *json_start;          // JSON数据起始位置
  uint16_t copy_len = len;         // 要复制的数据长度
  int value = 0;                   // 临时变量，用于存储提取的整数值

  // 确保复制的数据长度不超过缓冲区大小
  if (copy_len > RX_MAXLEN_UART2)
  {
    copy_len = RX_MAXLEN_UART2;
  }

  memcpy(frame, data, copy_len); // 复制数据到本地缓冲区
  frame[copy_len] = '\0';        // 添加字符串结束符

  // 检查是否为WiFi连接状态命令
  if (strncmp(frame, "WIFI=1", 6) == 0)
  {
    wifi_flag = 1U; // 设置WiFi连接标志
  }
  else if (strncmp(frame, "WIFI=0", 6) == 0)
  {
    wifi_flag = 0U; // 清除WiFi连接标志
  }

  // 查找JSON数据起始位置
  json_start = strchr(frame, '{');
  if (json_start == NULL)
  {
    return; // 未找到JSON数据，直接返回
  }

  // 解析工作模式设置
  if (strstr(json_start, "\"mode\"") != NULL)
  {
    if (strstr(json_start, "\"manual\"") != NULL)
    {
      system_mode = HOME_MODE_MANUAL; // 设置为手动模式
    }
    else if (strstr(json_start, "\"auto\"") != NULL)
    {
      system_mode = HOME_MODE_AUTO; // 设置为自动模式
    }
  }

  // 解析各项设置值
  if (ExtractIntField(json_start, "\"armed\"", &value))
  {
    security_armed = value ? 1U : 0U; // 设置安防布防状态
  }

  if (ExtractIntField(json_start, "\"wifi\"", &value))
  {
    wifi_flag = value ? 1U : 0U; // 设置WiFi连接状态
  }

  if (ExtractIntField(json_start, "\"buzzer\"", &value))
  {
    manual_buzzer_request = value ? 1U : 0U; // 设置手动蜂鸣器请求
  }

  if (ExtractIntField(json_start, "\"led\"", &value))
  {
    manual_led_request = value ? 1U : 0U; // 设置手动LED请求
  }

  if (ExtractIntField(json_start, "\"temp_high\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_TEMP_HIGH, value); // 设置温度上限
  }

  if (ExtractIntField(json_start, "\"temp_low\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_TEMP_LOW, value); // 设置温度下限
  }

  if (ExtractIntField(json_start, "\"humi_high\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_HUMI_HIGH, value); // 设置湿度上限
  }

  if (ExtractIntField(json_start, "\"humi_low\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_HUMI_LOW, value); // 设置湿度下限
  }

  if (ExtractIntField(json_start, "\"gas_th\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_GAS_THRESHOLD, value); // 设置气体浓度阈值
  }

  if (ExtractIntField(json_start, "\"risk_th\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_RISK_THRESHOLD, value); // 设置风险评分阈值
  }
}
/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM1_Init();
  /* USER CODE BEGIN 2 */

  // 初始化OLED显示屏
  OLED_Init();
  // 初始化按键检测
  Key_Init();
  // 初始化串口通信
  Serial_Init();

  // 启动ADC的DMA传输，用于采集气体传感器数据
  HAL_ADC_Start_DMA(&hadc1, ADC_Value, 1);
  // 启动定时器3的中断，用于周期性发送数据
  HAL_TIM_Base_Start_IT(&htim3);

  // 初始化阈值设置模块
  ThresholdSetting_Init(threshold_config, threshold_count);

  // 初始化报警输出设备（初始关闭状态）
  Control_Buzzer(0);
  Control_AlarmLed(0);

  // 显示启动信息
  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "Home Security");
  OLED_Printf(0, 16, OLED_8X16, "System Init...");
  OLED_Update();

  // 短暂延时，等待系统稳定
  HAL_Delay(300);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // 处理串口接收到的远程命令
    if (Uart2.RxFlag == 1U)
    {
      Uart2.RxFlag = 0U;                                  // 清除接收标志
      RemoteCommand_Parse(Uart2.RxBuf, Uart2.RxLen);      // 解析接收到的数据
      Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxLen); // 清除接收缓冲区
      Uart2.RxLen = 0U;                                   // 重置接收数据长度
    }

    // 处理阈值设置相关的按键
    ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);

    // 如果处于阈值设置模式
    if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL)
    {
      int adjust_value = ThresholdSetting_NeedAdjust();
      if (adjust_value != 0)
      {
        uint8_t current_index = ThresholdSetting_GetCurrentIndex();
        int current_value = ThresholdSetting_GetCurrentValue(current_index);
        ThresholdSetting_SetCurrentValue(current_index, current_value + adjust_value);
      }
    }
    else
    {
      // 在正常模式下处理按键功能
      if (Key_Check(KEY_3, KEY_SINGLE))
      {
        display_page = (display_page + 1U) % DISPLAY_PAGE_COUNT; // 切换显示页面
      }

      if (Key_Check(KEY_2, KEY_SINGLE))
      {
        security_armed = security_armed ? 0U : 1U; // 切换安防布防状态
      }

      if (Key_Check(KEY_4, KEY_SINGLE))
      {
        if (system_mode == HOME_MODE_AUTO)
        {
          system_mode = HOME_MODE_MANUAL; // 切换到手动模式
        }
        else
        {
          system_mode = HOME_MODE_AUTO; // 切换到自动模式
          manual_buzzer_request = 0U;   // 清除手动报警请求
          manual_led_request = 0U;      // 清除手动LED请求
        }
      }
    }

    // 更新传感器数据、评估安全状况并处理报警输出
    UpdateSensorData();
    EvaluateSecurityModel();
    AlarmOutput_Process();

    // 根据当前模式显示相应内容
    if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL)
    {
      ThresholdSetting_Display(); // 显示阈值设置界面
    }
    else
    {
      DisplayCurrentPage(); // 显示常规监控界面
    }

    HAL_Delay(20); // 主循环延时，控制执行频率
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
   * in the RCC_OscInitTypeDef structure.
   */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
   */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/**
 * @brief 定时器周期溢出回调函数
 * @param htim 定时器句柄
 * @note 每次定时器溢出时调用，用于生成并发送JSON格式的传感器数据
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3) // 确认是TIM3触发的中断
  {
    // 生成包含所有传感器数据的JSON字符串
    (void)snprintf(json_buffer, sizeof(json_buffer),
                   "{"
                   "\"temperature\":%.1f,"  // 温度
                   "\"humidity\":%.1f,"     // 湿度
                   "\"gas_ppm\":%.1f,"      // 气体浓度
                   "\"door\":%u,"           // 门状态
                   "\"pir\":%u,"            // 人体红外状态
                   "\"flame\":%u,"          // 火焰状态
                   "\"armed\":%u,"          // 布防状态
                   "\"risk_score\":%u,"     // 风险评分
                   "\"risk_level\":\"%s\"," // 风险等级
                   "\"alarm_type\":\"%s\"," // 报警类型
                   "\"mode\":\"%s\","       // 工作模式
                   "\"buzzer\":%u,"         // 蜂鸣器状态
                   "\"led\":%u"             // LED状态
                   "}",
                   temperature,                                       // 当前温度
                   humidity,                                          // 当前湿度
                   gas_ppm,                                           // 当前气体浓度
                   door_open,                                         // 门开关状态
                   pir_detected,                                      // 人体检测状态
                   flame_detected,                                    // 火焰检测状态
                   security_armed,                                    // 安防布防状态
                   risk_score,                                        // 风险评分
                   RiskLevel_Text(risk_level),                        // 风险等级文本
                   AlarmType_Text(active_alarm),                      // 报警类型文本
                   system_mode == HOME_MODE_AUTO ? "auto" : "manual", // 工作模式
                   buzzer_state,                                      // 蜂鸣器状态
                   alarm_led_state                                    // LED状态
    );                                                                // WiFi连接状态
    // 通过UART2发送JSON数据
    Serial_Printf_huart2("%s\r\n", json_buffer);
  }
}
/* USER CODE END 4 */

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
 * @brief  Reports the name of the source file and the source line number
 *         where the assert_param error has occurred.
 * @param  file: pointer to the source file name
 * @param  line: assert_param error line source number
 * @retval None
 */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
