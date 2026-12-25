/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : 禽类智能控制系统主程序
 * @details        : 本系统实现对禽舍环境的全面监控和自动控制，包括：
 *                   - 温度、湿度、光照强度监测
 *                   - 有害气体(CO2、NH3、H2S)浓度监测
 *                   - 水位监测和火焰检测
 *                   - 自动控制风扇、加湿器、窗户开合
 *                   - OLED显示界面和按键操作
 *                   - 远程通信和参数设置
 *                   - 多级报警系统
 ******************************************************************************
 */
/* USER CODE END Header */
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "gpio.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"

/* USER CODE BEGIN Includes */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "BHT1750.h"           // 光照传感器驱动
#include "DHT11.h"             // 温湿度传感器驱动
#include "Key.h"               // 按键处理驱动
#include "MQ136.h"             // H2S气体传感器驱动
#include "MQ137.h"             // NH3气体传感器驱动
#include "OLED.h"              // OLED显示屏驱动
#include "SGP30.h"             // CO2和TVOC传感器驱动
#include "Serial.h"            // 串口通信驱动
#include "Servo.h"             // 舵机控制驱动
#include "YW01.h"              // 水位传感器相关
#include "threshold_setting.h" // 阈值设置模块
/* USER CODE END Includes */

/* USER CODE BEGIN PTD */
/**
 * @brief 系统工作模式枚举
 */
typedef enum
{
  SYSTEM_MODE_AUTO = 0, // 自动模式：系统根据环境参数自动控制设备
  SYSTEM_MODE_MANUAL    // 手动模式：用户通过按键手动控制设备
} SystemMode_t;

/**
 * @brief OLED显示页面枚举
 */
typedef enum
{
  DISPLAY_PAGE_OVERVIEW = 0, // 概览页面：显示主要环境参数
  DISPLAY_PAGE_GAS,          // 气体页面：显示有害气体和辅助信息
  DISPLAY_PAGE_DEVICE,       // 设备页面：显示设备状态和控制选项
  DISPLAY_PAGE_THRESHOLD,    // 阈值页面：显示各参数的报警阈值
  DISPLAY_PAGE_COUNT         // 页面总数（用于循环切换）
} DisplayPage_t;

/**
 * @brief 手动控制目标枚举
 */
typedef enum
{
  MANUAL_TARGET_FAN = 0,    // 风扇控制
  MANUAL_TARGET_HUMIDIFIER, // 加湿器控制
  MANUAL_TARGET_WINDOW,     // 窗户控制
  MANUAL_TARGET_COUNT       // 控制目标总数
} ManualTarget_t;

/**
 * @brief 阈值配置索引枚举
 * @note 每个索引对应一个可配置的报警阈值参数
 */
typedef enum
{
  IDX_TEMP_HIGH = 0, // 高温报警阈值
  IDX_TEMP_LOW,      // 低温报警阈值
  IDX_HUMI_HIGH,     // 高湿报警阈值
  IDX_HUMI_LOW,      // 低湿报警阈值
  IDX_CO2_HIGH,      // CO2浓度高报警阈值
  IDX_NH3_HIGH,      // NH3浓度高报警阈值
  IDX_H2S_HIGH,      // H2S浓度高报警阈值
  IDX_LIGHT_LOW,     // 光照不足报警阈值
  IDX_WATER_LOW,     // 水位低报警阈值
  IDX_COUNT          // 阈值参数总数
} ThresholdIndex_t;
/* USER CODE END PTD */

/* USER CODE BEGIN PD */
// ADC通道配置
#define ADC_CHANNEL_COUNT 3U // ADC采样通道数量
#define ADC_INDEX_WATER 0U   // 水位传感器ADC通道索引
#define ADC_INDEX_MQ136 1U   // MQ136(H2S)传感器ADC通道索引
#define ADC_INDEX_MQ137 2U   // MQ137(NH3)传感器ADC通道索引

// GPIO引脚定义
#define FAN_PORT GPIOB                    // 风扇控制GPIO端口
#define FAN_PIN GPIO_PIN_0                // 风扇控制GPIO引脚
#define HUMIDIFIER_PORT GPIOB             // 加湿器控制GPIO端口
#define HUMIDIFIER_PIN GPIO_PIN_1         // 加湿器控制GPIO引脚
#define BUZZER_PORT GPIOB                 // 蜂鸣器控制GPIO端口
#define BUZZER_PIN GPIO_PIN_7             // 蜂鸣器控制GPIO引脚
#define FLAME_PORT GPIOA                  // 火焰传感器GPIO端口
#define FLAME_PIN GPIO_PIN_0              // 火焰传感器GPIO引脚
#define FLAME_ACTIVE_LEVEL GPIO_PIN_RESET // 火焰检测有效电平（低电平有效）

// 舵机角度定义
#define WINDOW_OPEN_ANGLE 110.0f // 窗户完全打开角度（度）
#define WINDOW_CLOSE_ANGLE 20.0f // 窗户完全关闭角度（度）

// 默认阈值参数
#define TEMP_HIGH_DEFAULT 30  // 高温默认阈值：30°C
#define TEMP_LOW_DEFAULT 18   // 低温默认阈值：18°C
#define HUMI_HIGH_DEFAULT 80  // 高湿默认阈值：80%
#define HUMI_LOW_DEFAULT 55   // 低湿默认阈值：55%
#define CO2_HIGH_DEFAULT 1500 // CO2高浓度默认阈值：1500ppm
#define NH3_HIGH_DEFAULT 20   // NH3高浓度默认阈值：20ppm
#define H2S_HIGH_DEFAULT 10   // H2S高浓度默认阈值：10ppm
#define LIGHT_LOW_DEFAULT 300 // 光照低默认阈值：300lux
#define WATER_LOW_DEFAULT 20  // 水位低默认阈值：20%

// 采样周期定义（毫秒）
#define SENSOR_SAMPLE_PERIOD_MS 200U  // 基础传感器采样周期
#define DHT11_SAMPLE_PERIOD_MS 2200U  // DHT11温湿度传感器采样周期（需间隔2秒以上）
#define BH1750_SAMPLE_PERIOD_MS 1000U // BH1750光照传感器采样周期
#define SGP30_SAMPLE_PERIOD_MS 1500U  // SGP30气体传感器采样周期

// 系统控制周期
#define HEARTBEAT_PERIOD_MS 500U // 心跳LED闪烁周期
#define ALARM_SILENCE_MS 15000U  // 报警静音持续时间（15秒）

// 控制滞后区间（防止频繁开关）
#define FAN_TEMP_HYSTERESIS 1.0f // 风扇温度滞后区间：1°C
#define FAN_HUMI_HYSTERESIS 4.0f // 风扇湿度滞后区间：4%
#define GAS_HYSTERESIS 2.0f      // 气体浓度滞后区间：2ppm
#define WATER_HYSTERESIS 5.0f    // 水位滞后区间：5%

// 报警标志位定义（使用位掩码）
#define ALARM_TEMP_HIGH (1U << 0) // 高温报警
#define ALARM_TEMP_LOW (1U << 1)  // 低温报警
#define ALARM_HUMI_HIGH (1U << 2) // 高湿报警
#define ALARM_HUMI_LOW (1U << 3)  // 低湿报警
#define ALARM_CO2_HIGH (1U << 4)  // CO2浓度过高报警
#define ALARM_NH3_HIGH (1U << 5)  // NH3浓度过高报警
#define ALARM_H2S_HIGH (1U << 6)  // H2S浓度过高报警
#define ALARM_LIGHT_LOW (1U << 7) // 光照不足报警
#define ALARM_WATER_LOW (1U << 8) // 水位过低报警
#define ALARM_FLAME (1U << 9)     // 火焰检测报警
#define ALARM_SENSOR (1U << 10)   // 传感器故障报警
/* USER CODE END PD */

/**
 * @brief 全局变量声明
 * @{
 */
static uint32_t ADC_Value[ADC_CHANNEL_COUNT]; // ADC采样值缓存数组
static char json_buffer[512];                 // JSON数据缓冲区（用于串口通信）

// 传感器数据变量
static float temperature = 0.0f;               // 当前温度值（°C）
static float humidity = 0.0f;                  // 当前湿度值（%）
static float light_lux = 0.0f;                 // 当前光照强度（lux）
static float water_level = 0.0f;               // 当前水位百分比（%）
static float nh3_ppm = 0.0f;                   // NH3浓度（ppm）
static float h2s_ppm = 0.0f;                   // H2S浓度（ppm）
static float servo_angle = WINDOW_CLOSE_ANGLE; // 舵机当前角度（度）
static uint16_t eco2_ppm = 400U;               // CO2浓度（ppm），默认大气浓度
static uint16_t tvoc_ppb = 0U;                 // TVOC浓度（ppb）

// 原始ADC采样值
static uint16_t water_raw = 0U; // 水位传感器原始ADC值
static uint16_t mq136_raw = 0U; // MQ136传感器原始ADC值
static uint16_t mq137_raw = 0U; // MQ137传感器原始ADC值

// 设备状态变量
static uint8_t fan_state = 0U;            // 风扇状态（0:关闭, 1:开启）
static uint8_t humidifier_state = 0U;     // 加湿器状态（0:关闭, 1:开启）
static uint8_t buzzer_state = 0U;         // 蜂鸣器状态（0:关闭, 1:开启）
static uint8_t window_open_state = 0U;    // 窗户开合状态（0:关闭, 1:开启）
static uint8_t flame_detected = 0U;       // 火焰检测状态（0:无火焰, 1:有火焰）
static uint8_t wifi_flag = 0U;            // WiFi连接状态标志（0:未连接, 1:已连接）
static uint8_t alarm_buzzer_enabled = 1U; // 报警蜂鸣器使能标志（0:禁用, 1:启用）
static uint8_t dht11_valid = 0U;          // DHT11传感器数据有效性标志
static uint8_t sgp30_valid = 0U;          // SGP30传感器数据有效性标志
static uint8_t dht11_fail_count = 0U;     // DHT11读取失败计数器
static uint8_t sgp30_fail_count = 0U;     // SGP30读取失败计数器

// 手动控制请求变量
static uint8_t manual_fan_request = 0U;        // 手动风扇控制请求
static uint8_t manual_humidifier_request = 0U; // 手动加湿器控制请求
static uint8_t manual_window_request = 0U;     // 手动窗户控制请求

// 系统状态变量
static volatile uint8_t upload_pending = 0U;               // 数据上传待处理标志
static uint16_t alarm_flags = 0U;                          // 当前激活的报警标志位组合
static SystemMode_t system_mode = SYSTEM_MODE_AUTO;        // 系统工作模式（默认自动模式）
static DisplayPage_t display_page = DISPLAY_PAGE_OVERVIEW; // 当前OLED显示页面
static ManualTarget_t manual_target = MANUAL_TARGET_FAN;   // 当前手动控制目标

// 时间戳变量（用于周期性任务调度）
static uint32_t last_sensor_tick = 0U;       // 上次基础传感器采样时间戳
static uint32_t last_dht11_tick = 0U;        // 上次DHT11采样时间戳
static uint32_t last_bh1750_tick = 0U;       // 上次BH1750采样时间戳
static uint32_t last_sgp30_tick = 0U;        // 上次SGP30采样时间戳
static uint32_t heartbeat_tick = 0U;         // 心跳LED上次切换时间戳
static uint32_t buzzer_toggle_tick = 0U;     // 蜂鸣器上次切换时间戳
static uint32_t alarm_silence_deadline = 0U; // 报警静音截止时间戳

static Servo_HandleTypeDef window_servo; // 窗户舵机句柄
/** @} */

/**
 * @brief 阈值配置数组
 * @details 每个元素包含：名称、默认值、最小值、最大值、步长、关联索引、是否为上限
 */
static ThresholdItemConfig threshold_config[IDX_COUNT] = {
    {"TempHi", TEMP_HIGH_DEFAULT, 20, 45, 1, IDX_TEMP_LOW, 1}, // 高温阈值
    {"TempLo", TEMP_LOW_DEFAULT, 5, 35, 1, IDX_TEMP_HIGH, 0},  // 低温阈值
    {"HumiHi", HUMI_HIGH_DEFAULT, 45, 95, 1, IDX_HUMI_LOW, 1}, // 高湿阈值
    {"HumiLo", HUMI_LOW_DEFAULT, 20, 90, 1, IDX_HUMI_HIGH, 0}, // 低湿阈值
    {"CO2Hi", CO2_HIGH_DEFAULT, 600, 5000, 100, -1, 0},        // CO2高阈值
    {"NH3Hi", NH3_HIGH_DEFAULT, 1, 200, 1, -1, 0},             // NH3高阈值
    {"H2SHi", H2S_HIGH_DEFAULT, 1, 100, 1, -1, 0},             // H2S高阈值
    {"LightL", LIGHT_LOW_DEFAULT, 50, 5000, 50, -1, 0},        // 光照低阈值
    {"WaterL", WATER_LOW_DEFAULT, 5, 90, 1, -1, 0},            // 水位低阈值
};

// 函数声明
void SystemClock_Config(void);                                                 // 系统时钟配置函数
static uint8_t ClampU8(int value, uint8_t min_value, uint8_t max_value);       // 8位无符号整数限幅函数
static float ClampFloat(float value, float min_value, float max_value);        // 浮点数限幅函数
static uint8_t ExtractIntField(const char *json, const char *key, int *value); // 从JSON字符串提取整数值
static void HeartbeatLed_Process(void);                                        // 心跳LED处理函数
static void UpdateSensorData(void);                                            // 传感器数据更新函数
static void EvaluateAlarmFlags(void);                                          // 报警标志评估函数
static void AutoControl_Process(void);                                         // 自动控制处理函数
static void ManualControl_Process(void);                                       // 手动控制处理函数
static void Buzzer_Process(void);                                              // 蜂鸣器处理函数
static void SetFan(uint8_t state);                                             // 设置风扇状态
static void SetHumidifier(uint8_t state);                                      // 设置加湿器状态
static void SetBuzzer(uint8_t state);                                          // 设置蜂鸣器状态
static void SetWindowAngle(float angle);                                       // 设置窗户舵机角度
static void SetWindowOpen(uint8_t state);                                      // 设置窗户开合状态
static void DisplayCurrentPage(void);                                          // 显示当前页面
static void DisplayPage_Overview(void);                                        // 显示概览页面
static void DisplayPage_Gas(void);                                             // 显示气体页面
static void DisplayPage_Device(void);                                          // 显示设备页面
static void DisplayPage_Threshold(void);                                       // 显示阈值页面
static void HandleThresholdSetting(void);                                      // 阈值设置处理函数
static void HandleNormalKeys(void);                                            // 正常按键处理函数
static void RemoteCommand_Parse(const uint8_t *data, uint16_t len);            // 远程命令解析函数
static void BuildAndSendStatusFrame(void);                                     // 构建并发送状态帧函数
static const char *Mode_Text(SystemMode_t mode);                               // 获取模式文本描述
static const char *ManualTarget_Text(ManualTarget_t target);                   // 获取手动目标文本描述
static const char *Alarm_Text(uint16_t flags);                                 // 获取报警文本描述
static const char *AlarmShort_Text(uint16_t flags);                            // 获取简短报警文本描述

/**
 * @brief 8位无符号整数限幅函数
 * @param value 输入值
 * @param min_value 最小允许值
 * @param max_value 最大允许值
 * @return 限幅后的值
 */
static uint8_t ClampU8(int value, uint8_t min_value, uint8_t max_value)
{
  if (value < (int)min_value)
    return min_value;
  if (value > (int)max_value)
    return max_value;
  return (uint8_t)value;
}

/**
 * @brief 浮点数限幅函数
 * @param value 输入值
 * @param min_value 最小允许值
 * @param max_value 最大允许值
 * @return 限幅后的值
 */
static float ClampFloat(float value, float min_value, float max_value)
{
  if (value < min_value)
    return min_value;
  if (value > max_value)
    return max_value;
  return value;
}

/**
 * @brief 从JSON字符串中提取指定键的整数值
 * @param json JSON字符串指针
 * @param key 要查找的键名
 * @param value 提取到的整数值指针
 * @return 1:成功提取, 0:提取失败
 */
static uint8_t ExtractIntField(const char *json, const char *key, int *value)
{
  const char *found = strstr(json, key);
  const char *colon;
  if (found == NULL)
    return 0U;
  colon = strchr(found, ':');
  if (colon == NULL)
    return 0U;
  return (sscanf(colon + 1, "%d", value) == 1) ? 1U : 0U;
}

/**
 * @brief 心跳LED处理函数
 * @details 控制PC13引脚上的LED以固定频率闪烁，表示系统正常运行
 */
static void HeartbeatLed_Process(void)
{
  uint32_t now = HAL_GetTick();
  if ((heartbeat_tick == 0U) || ((now - heartbeat_tick) >= HEARTBEAT_PERIOD_MS))
  {
    heartbeat_tick = now;
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
  }
}

/**
 * @brief 设置风扇状态
 * @param state 风扇状态（0:关闭, 1:开启）
 */
static void SetFan(uint8_t state)
{
  fan_state = state ? 1U : 0U;
  HAL_GPIO_WritePin(FAN_PORT, FAN_PIN, fan_state ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/**
 * @brief 设置加湿器状态
 * @param state 加湿器状态（0:关闭, 1:开启）
 */
static void SetHumidifier(uint8_t state)
{
  humidifier_state = state ? 1U : 0U;
  HAL_GPIO_WritePin(HUMIDIFIER_PORT, HUMIDIFIER_PIN, humidifier_state ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/**
 * @brief 设置蜂鸣器状态
 * @param state 蜂鸣器状态（0:关闭, 1:开启）
 * @note 蜂鸣器使用低电平有效，所以状态取反
 */
static void SetBuzzer(uint8_t state)
{
  buzzer_state = state ? 1U : 0U;
  HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, buzzer_state ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

/**
 * @brief 设置窗户舵机角度
 * @param angle 目标角度（度）
 */
static void SetWindowAngle(float angle)
{
  servo_angle = ClampFloat(angle, SERVO_MIN_ANGLE, SERVO_MAX_ANGLE);
  Servo_SetAngle(&window_servo, servo_angle);
  window_open_state = (servo_angle > ((WINDOW_OPEN_ANGLE + WINDOW_CLOSE_ANGLE) * 0.5f)) ? 1U : 0U;
}

/**
 * @brief 设置窗户开合状态
 * @param state 窗户状态（0:关闭, 1:开启）
 */
static void SetWindowOpen(uint8_t state)
{
  SetWindowAngle(state ? WINDOW_OPEN_ANGLE : WINDOW_CLOSE_ANGLE);
}

/**
 * @brief 获取系统模式的文本描述
 * @param mode 系统模式枚举值
 * @return 对应的文本字符串
 */
static const char *Mode_Text(SystemMode_t mode)
{
  return (mode == SYSTEM_MODE_AUTO) ? "AUTO" : "MAN";
}

/**
 * @brief 获取手动控制目标的文本描述
 * @param target 手动控制目标枚举值
 * @return 对应的文本字符串
 */
static const char *ManualTarget_Text(ManualTarget_t target)
{
  switch (target)
  {
  case MANUAL_TARGET_HUMIDIFIER:
    return "HUMI";
  case MANUAL_TARGET_WINDOW:
    return "WIND";
  case MANUAL_TARGET_FAN:
  default:
    return "FAN";
  }
}

/**
 * @brief 获取报警状态的文本描述
 * @param flags 报警标志位组合
 * @return 对应的文本字符串
 */
static const char *Alarm_Text(uint16_t flags)
{
  if (flags == 0U)
    return "normal";
  if ((flags & ALARM_FLAME) != 0U)
    return "flame";
  if ((flags & ALARM_SENSOR) != 0U)
    return "sensor";
  if ((flags & (flags - 1U)) != 0U)
    return "multi";
  if ((flags & ALARM_TEMP_HIGH) != 0U)
    return "temp_high";
  if ((flags & ALARM_TEMP_LOW) != 0U)
    return "temp_low";
  if ((flags & ALARM_HUMI_HIGH) != 0U)
    return "humi_high";
  if ((flags & ALARM_HUMI_LOW) != 0U)
    return "humi_low";
  if ((flags & ALARM_CO2_HIGH) != 0U)
    return "co2_high";
  if ((flags & ALARM_NH3_HIGH) != 0U)
    return "nh3_high";
  if ((flags & ALARM_H2S_HIGH) != 0U)
    return "h2s_high";
  if ((flags & ALARM_LIGHT_LOW) != 0U)
    return "light_low";
  return "water_low";
}

/**
 * @brief 获取简短报警状态的文本描述
 * @param flags 报警标志位组合
 * @return 对应的文本字符串
 */
static const char *AlarmShort_Text(uint16_t flags)
{
  if (flags == 0U)
    return "OK";
  if ((flags & ALARM_FLAME) != 0U)
    return "FIRE";
  if ((flags & ALARM_SENSOR) != 0U)
    return "SNS";
  if ((flags & (flags - 1U)) != 0U)
    return "MULTI";
  if ((flags & ALARM_TEMP_HIGH) != 0U)
    return "TH";
  if ((flags & ALARM_TEMP_LOW) != 0U)
    return "TL";
  if ((flags & ALARM_HUMI_HIGH) != 0U)
    return "HH";
  if ((flags & ALARM_HUMI_LOW) != 0U)
    return "HL";
  if ((flags & ALARM_CO2_HIGH) != 0U)
    return "CO2";
  if ((flags & ALARM_NH3_HIGH) != 0U)
    return "NH3";
  if ((flags & ALARM_H2S_HIGH) != 0U)
    return "H2S";
  if ((flags & ALARM_LIGHT_LOW) != 0U)
    return "LUX";
  return "H2O";
}

/**
 * @brief 传感器数据更新函数
 * @details 读取所有传感器数据并更新全局变量
 */
static void UpdateSensorData(void)
{
  float new_temperature = 0.0f, new_humidity = 0.0f;
  MQ136_Result_t h2s_result = {0};
  MQ137_Result_t nh3_result = {0};
  uint32_t now = HAL_GetTick();

  if ((now - last_sensor_tick) < SENSOR_SAMPLE_PERIOD_MS)
    return;
  last_sensor_tick = now;

  water_raw = (ADC_Value[ADC_INDEX_WATER] > 4095U) ? 4095U : (uint16_t)ADC_Value[ADC_INDEX_WATER];
  mq136_raw = (ADC_Value[ADC_INDEX_MQ136] > 4095U) ? 4095U : (uint16_t)ADC_Value[ADC_INDEX_MQ136];
  mq137_raw = (ADC_Value[ADC_INDEX_MQ137] > 4095U) ? 4095U : (uint16_t)ADC_Value[ADC_INDEX_MQ137];
  water_level = (float)calculateLevel((int)water_raw);
  flame_detected = (HAL_GPIO_ReadPin(FLAME_PORT, FLAME_PIN) == FLAME_ACTIVE_LEVEL) ? 1U : 0U;

  if ((last_dht11_tick == 0U) || ((now - last_dht11_tick) >= DHT11_SAMPLE_PERIOD_MS))
  {
    if (DHT11_Read(&new_temperature, &new_humidity) != 0U)
    {
      temperature = new_temperature;
      humidity = new_humidity;
      dht11_valid = 1U;
      dht11_fail_count = 0U;
    }
    else if (dht11_fail_count < 255U)
    {
      dht11_fail_count++;
      if (dht11_fail_count >= 3U)
        dht11_valid = 0U;
    }
    last_dht11_tick = now;
  }

  if ((last_bh1750_tick == 0U) || ((now - last_bh1750_tick) >= BH1750_SAMPLE_PERIOD_MS))
  {
    light_lux = LIght_Intensity();
    last_bh1750_tick = now;
  }

  MQ136_Get_PPM(mq136_raw, MQ136_RO_DEFAULT, &h2s_result);
  MQ137_Get_PPM(mq137_raw, dht11_valid ? temperature : 25.0f, dht11_valid ? humidity : 60.0f, &nh3_result);
  h2s_ppm = h2s_result.ppm;
  nh3_ppm = nh3_result.mos_ppm;

  if ((last_sgp30_tick == 0U) || ((now - last_sgp30_tick) >= SGP30_SAMPLE_PERIOD_MS))
  {
    SGP30_DISPLAY();
    eco2_ppm = CO2Data;
    tvoc_ppb = TVOCData;
    sgp30_valid = 1U; // 假设数据按原始代码直接读取为有效
    last_sgp30_tick = now;
  }
}

/**
 * @brief 报警标志评估函数
 * @details 根据传感器数据和阈值设置，评估当前的报警状态
 */
static void EvaluateAlarmFlags(void)
{
  uint16_t flags = 0U;

  if (flame_detected)
    flags |= ALARM_FLAME;
  if (dht11_valid)
  {
    if (temperature > (float)ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH))
      flags |= ALARM_TEMP_HIGH;
    if (temperature < (float)ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW))
      flags |= ALARM_TEMP_LOW;
    if (humidity > (float)ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH))
      flags |= ALARM_HUMI_HIGH;
    if (humidity < (float)ThresholdSetting_GetCurrentValue(IDX_HUMI_LOW))
      flags |= ALARM_HUMI_LOW;
  }
  if (sgp30_valid && (eco2_ppm > (uint16_t)ThresholdSetting_GetCurrentValue(IDX_CO2_HIGH)))
    flags |= ALARM_CO2_HIGH;
  if (nh3_ppm > (float)ThresholdSetting_GetCurrentValue(IDX_NH3_HIGH))
    flags |= ALARM_NH3_HIGH;
  if (h2s_ppm > (float)ThresholdSetting_GetCurrentValue(IDX_H2S_HIGH))
    flags |= ALARM_H2S_HIGH;
  if (light_lux < (float)ThresholdSetting_GetCurrentValue(IDX_LIGHT_LOW))
    flags |= ALARM_LIGHT_LOW;
  if (water_level < (float)ThresholdSetting_GetCurrentValue(IDX_WATER_LOW))
    flags |= ALARM_WATER_LOW;
  if ((dht11_fail_count >= 3U) || (sgp30_fail_count >= 3U))
    flags |= ALARM_SENSOR;

  alarm_flags = flags;
}

/**
 * @brief 自动控制处理函数
 * @details 根据当前环境参数和阈值设置，自动控制设备
 */
static void AutoControl_Process(void)
{
  uint8_t need_ventilation = 0U;
  uint8_t need_humidifier = 0U;
  int temp_high = ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH);
  int humi_high = ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH);
  int humi_low = ThresholdSetting_GetCurrentValue(IDX_HUMI_LOW);
  int co2_high = ThresholdSetting_GetCurrentValue(IDX_CO2_HIGH);
  int nh3_high = ThresholdSetting_GetCurrentValue(IDX_NH3_HIGH);
  int h2s_high = ThresholdSetting_GetCurrentValue(IDX_H2S_HIGH);
  int water_low = ThresholdSetting_GetCurrentValue(IDX_WATER_LOW);

  if (flame_detected)
  {
    SetFan(1U);
    SetWindowOpen(1U);
    SetHumidifier(0U);
    return;
  }

  if (dht11_valid)
  {
    if ((temperature > (float)temp_high) || (humidity > (float)humi_high))
    {
      need_ventilation = 1U;
    }
    else if (fan_state &&
             ((temperature > ((float)temp_high - FAN_TEMP_HYSTERESIS)) ||
              (humidity > ((float)humi_high - FAN_HUMI_HYSTERESIS))))
    {
      need_ventilation = 1U;
    }
  }

  if (sgp30_valid && (eco2_ppm > (uint16_t)co2_high))
  {
    need_ventilation = 1U;
  }
  else if (fan_state && sgp30_valid &&
           (eco2_ppm > (uint16_t)((co2_high > 100) ? (co2_high - 100) : co2_high)))
  {
    need_ventilation = 1U;
  }

  if ((nh3_ppm > (float)nh3_high) || (h2s_ppm > (float)h2s_high))
  {
    need_ventilation = 1U;
  }
  else if (fan_state &&
           ((nh3_ppm > ((float)nh3_high - GAS_HYSTERESIS)) ||
            (h2s_ppm > ((float)h2s_high - GAS_HYSTERESIS))))
  {
    need_ventilation = 1U;
  }

  if (dht11_valid && (humidity < (float)humi_low) &&
      (water_level > (float)water_low) &&
      ((alarm_flags & (ALARM_FLAME | ALARM_HUMI_HIGH)) == 0U))
  {
    need_humidifier = 1U;
  }
  else if (humidifier_state && dht11_valid &&
           (humidity < ((float)humi_low + 3.0f)) &&
           (water_level > ((float)water_low - WATER_HYSTERESIS)))
  {
    need_humidifier = 1U;
  }

  SetFan(need_ventilation);
  SetWindowOpen(need_ventilation);
  SetHumidifier(need_humidifier);
}

/**
 * @brief 手动控制处理函数
 * @details 根据用户按键操作，手动控制设备
 */
static void ManualControl_Process(void)
{
  if (flame_detected)
  {
    SetFan(1U);
    SetWindowOpen(1U);
    SetHumidifier(0U);
    return;
  }

  SetFan(manual_fan_request);
  SetHumidifier((water_level > (float)ThresholdSetting_GetCurrentValue(IDX_WATER_LOW)) ? manual_humidifier_request : 0U);
  SetWindowOpen(manual_window_request);
}

/**
 * @brief 蜂鸣器处理函数
 * @details 根据报警状态和静音截止时间，控制蜂鸣器的开关
 */
static void Buzzer_Process(void)
{
  uint32_t now = HAL_GetTick();
  uint32_t interval = ((alarm_flags & (ALARM_FLAME | ALARM_SENSOR | ALARM_WATER_LOW)) != 0U) ? 160U : 320U;

  if ((alarm_silence_deadline != 0U) && (now >= alarm_silence_deadline))
  {
    alarm_silence_deadline = 0U;
  }

  if ((alarm_flags == 0U) || (alarm_buzzer_enabled == 0U) || (alarm_silence_deadline != 0U))
  {
    SetBuzzer(0U);
    buzzer_toggle_tick = 0U;
    return;
  }

  if ((buzzer_toggle_tick == 0U) || ((now - buzzer_toggle_tick) >= interval))
  {
    buzzer_toggle_tick = now;
    SetBuzzer(buzzer_state ? 0U : 1U);
  }
}

/**
 * @brief 显示概览页面
 * @details 显示当前的环境参数和系统状态
 */
static void DisplayPage_Overview(void)
{
  OLED_Printf(0, 0, OLED_8X16, "Poultry %s", Mode_Text(system_mode));
  OLED_Printf(0, 16, OLED_8X16, "T:%.1f H:%.0f", temperature, humidity);
  OLED_Printf(0, 32, OLED_8X16, "CO2:%u NH3:%.0f", eco2_ppm, nh3_ppm);
  OLED_Printf(0, 48, OLED_8X16, "W:%d%% WiFi:%s", (int)water_level, wifi_flag ? "Y" : "N");
}

/**
 * @brief 显示气体页面
 * @details 显示有害气体浓度和辅助信息
 */
static void DisplayPage_Gas(void)
{
  OLED_Printf(0, 0, OLED_8X16, "H2S:%.1f TVOC:%u", h2s_ppm, tvoc_ppb);
  OLED_Printf(0, 16, OLED_8X16, "Lux:%.0f F:%s", light_lux, flame_detected ? "Y" : "N");
  OLED_Printf(0, 32, OLED_8X16, "Water:%d%%", (int)water_level);
  OLED_Printf(0, 48, OLED_8X16, "ALM:%s", AlarmShort_Text(alarm_flags));
}

/**
 * @brief 显示设备页面
 * @details 显示设备状态和控制选项
 */
static void DisplayPage_Device(void)
{
  OLED_Printf(0, 0, OLED_8X16, "F:%s H:%s", fan_state ? "ON" : "OFF", humidifier_state ? "ON" : "OFF");
  OLED_Printf(0, 16, OLED_8X16, "W:%s servo:%3d", window_open_state ? "OPEN" : "CLOS", (int)servo_angle);
  OLED_Printf(0, 32, OLED_8X16, "Buzz:%s Wi:%s", alarm_buzzer_enabled ? "ON" : "OFF", wifi_flag ? "Y" : "N");
  OLED_Printf(0, 48, OLED_8X16, "Sel:%s", ManualTarget_Text(manual_target));
}

/**
 * @brief 显示阈值页面
 * @details 显示各参数的报警阈值
 */
static void DisplayPage_Threshold(void)
{
  OLED_Printf(0, 0, OLED_8X16, "T:%d/%d H:%d/%d",
              ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH),
              ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW),
              ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH),
              ThresholdSetting_GetCurrentValue(IDX_HUMI_LOW));
  OLED_Printf(0, 16, OLED_8X16, "C:%d N:%d",
              ThresholdSetting_GetCurrentValue(IDX_CO2_HIGH),
              ThresholdSetting_GetCurrentValue(IDX_NH3_HIGH));
  OLED_Printf(0, 32, OLED_8X16, "S:%d L:%d",
              ThresholdSetting_GetCurrentValue(IDX_H2S_HIGH),
              ThresholdSetting_GetCurrentValue(IDX_LIGHT_LOW));
  OLED_Printf(0, 48, OLED_8X16, "WL:%d",
              ThresholdSetting_GetCurrentValue(IDX_WATER_LOW),
              dht11_valid ? "D" : "d");
}

/**
 * @brief 显示当前页面
 * @details 根据当前显示页面枚举值，调用相应的显示函数
 */
static void DisplayCurrentPage(void)
{
  OLED_Clear();
  switch (display_page)
  {
  case DISPLAY_PAGE_GAS:
    DisplayPage_Gas();
    break;
  case DISPLAY_PAGE_DEVICE:
    DisplayPage_Device();
    break;
  case DISPLAY_PAGE_THRESHOLD:
    DisplayPage_Threshold();
    break;
  case DISPLAY_PAGE_OVERVIEW:
  default:
    DisplayPage_Overview();
    break;
  }
  OLED_Update();
}

/**
 * @brief 阈值设置处理函数
 * @details 处理阈值设置相关的按键操作
 */
static void HandleThresholdSetting(void)
{
  int adjust_value;
  ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);
  adjust_value = ThresholdSetting_NeedAdjust();
  if (adjust_value != 0)
  {
    uint8_t index = ThresholdSetting_GetCurrentIndex();
    ThresholdSetting_SetCurrentValue(index, ThresholdSetting_GetCurrentValue(index) + adjust_value);
  }
}

/**
 * @brief 正常按键处理函数
 * @details 处理正常模式下的按键操作
 */
static void HandleNormalKeys(void)
{
  if (Key_Check(KEY_1, KEY_SINGLE))
  {
    display_page = (DisplayPage_t)((display_page + 1U) % DISPLAY_PAGE_COUNT);
  }

  if (Key_Check(KEY_2, KEY_SINGLE))
  {
    if (system_mode == SYSTEM_MODE_AUTO)
    {
      system_mode = SYSTEM_MODE_MANUAL;
      manual_target = MANUAL_TARGET_FAN;
    }
    else
    {
      system_mode = SYSTEM_MODE_AUTO;
    }
  }

  if (system_mode == SYSTEM_MODE_MANUAL)
  {
    if (Key_Check(KEY_3, KEY_SINGLE))
    {
      manual_target = (ManualTarget_t)((manual_target + 1U) % MANUAL_TARGET_COUNT);
    }

    if (Key_Check(KEY_4, KEY_SINGLE))
    {
      if (manual_target == MANUAL_TARGET_FAN)
        manual_fan_request = manual_fan_request ? 0U : 1U;
      else if (manual_target == MANUAL_TARGET_HUMIDIFIER)
        manual_humidifier_request = manual_humidifier_request ? 0U : 1U;
      else
        manual_window_request = manual_window_request ? 0U : 1U;
    }
  }
  else if (Key_Check(KEY_4, KEY_SINGLE))
  {
    alarm_silence_deadline = HAL_GetTick() + ALARM_SILENCE_MS;
    SetBuzzer(0U);
  }
}

/**
 * @brief 远程命令解析函数
 * @details 解析从串口接收到的远程命令
 * @param data 命令数据指针
 * @param len 命令数据长度
 */
static void RemoteCommand_Parse(const uint8_t *data, uint16_t len)
{
  char frame[RX_MAXLEN_UART2 + 1];
  const char *json_start;
  uint16_t copy_len = (len > RX_MAXLEN_UART2) ? RX_MAXLEN_UART2 : len;
  int value = 0;

  memcpy(frame, data, copy_len);
  frame[copy_len] = '\0';

  if (strncmp(frame, "WIFI=1", 6) == 0)
    wifi_flag = 1U;
  else if (strncmp(frame, "WIFI=0", 6) == 0)
    wifi_flag = 0U;

  json_start = strchr(frame, '{');
  if (json_start == NULL)
    return;

  if (strstr(json_start, "\"mode\":\"manual\"") != NULL)
    system_mode = SYSTEM_MODE_MANUAL;
  else if (strstr(json_start, "\"mode\":\"auto\"") != NULL)
    system_mode = SYSTEM_MODE_AUTO;

  if (ExtractIntField(json_start, "\"wifi\"", &value))
    wifi_flag = value ? 1U : 0U;
  if (ExtractIntField(json_start, "\"fan\"", &value))
    manual_fan_request = value ? 1U : 0U;
  if (ExtractIntField(json_start, "\"humidifier\"", &value))
    manual_humidifier_request = value ? 1U : 0U;
  if (ExtractIntField(json_start, "\"window\"", &value))
    manual_window_request = value ? 1U : 0U;
  if (ExtractIntField(json_start, "\"buzzer\"", &value))
  {
    alarm_buzzer_enabled = value ? 1U : 0U;
    if (alarm_buzzer_enabled == 0U)
      SetBuzzer(0U);
  }

  uint8_t threshold_changed = 0U;

  if (ExtractIntField(json_start, "\"temp_high\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_TEMP_HIGH, value);
    threshold_changed = 1U;
  }
  if (ExtractIntField(json_start, "\"temp_low\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_TEMP_LOW, value);
    threshold_changed = 1U;
  }
  if (ExtractIntField(json_start, "\"humi_high\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_HUMI_HIGH, value);
    threshold_changed = 1U;
  }
  if (ExtractIntField(json_start, "\"humi_low\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_HUMI_LOW, value);
    threshold_changed = 1U;
  }
  if (ExtractIntField(json_start, "\"co2_high\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_CO2_HIGH, value);
    threshold_changed = 1U;
  }
  if (ExtractIntField(json_start, "\"nh3_high\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_NH3_HIGH, value);
    threshold_changed = 1U;
  }
  if (ExtractIntField(json_start, "\"h2s_high\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_H2S_HIGH, value);
    threshold_changed = 1U;
  }
  if (ExtractIntField(json_start, "\"light_low\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_LIGHT_LOW, value);
    threshold_changed = 1U;
  }
  if (ExtractIntField(json_start, "\"water_low\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_WATER_LOW, value);
    threshold_changed = 1U;
  }

  if (threshold_changed)
  {
    ThresholdSetting_SaveToFlash();
  }

  if (ExtractIntField(json_start, "\"clear_alarm\"", &value) && (value != 0))
  {
    alarm_silence_deadline = HAL_GetTick() + ALARM_SILENCE_MS;
    SetBuzzer(0U);
  }
}

/**
 * @brief 构建并发送状态帧函数
 * @details 将当前系统状态打包成JSON格式并通过串口发送
 */
static void BuildAndSendStatusFrame(void)
{
  (void)snprintf(json_buffer, sizeof(json_buffer),
                 "{"
                 "\"temperature\":%.1f,"
                 "\"humidity\":%.1f,"
                 "\"light_lux\":%.0f,"
                 "\"water_level\":%.0f,"
                 "\"nh3_ppm\":%.1f,"
                 "\"h2s_ppm\":%.1f,"
                 "\"co2_ppm\":%u,"
                 "\"tvoc_ppb\":%u,"
                 "\"flame\":%u,"
                 "\"fan\":%u,"
                 "\"humidifier\":%u,"
                 "\"window\":%u,"
                 "\"servo_angle\":%.0f,"
                 "\"buzzer\":%u,"
                 "\"mode\":\"%s\","
                 "\"alarm\":\"%s\","
                 "\"temp_high\":%d,"
                 "\"temp_low\":%d,"
                 "\"humi_high\":%d,"
                 "\"humi_low\":%d,"
                 "\"co2_high\":%d,"
                 "\"nh3_high\":%d,"
                 "\"h2s_high\":%d,"
                 "\"light_low\":%d,"
                 "\"water_low\":%d"
                 "}",
                 temperature, humidity, light_lux, water_level,
                 nh3_ppm, h2s_ppm, eco2_ppm, tvoc_ppb, flame_detected,
                 fan_state, humidifier_state, window_open_state, servo_angle, buzzer_state,
                 (system_mode == SYSTEM_MODE_AUTO) ? "auto" : "manual",
                 Alarm_Text(alarm_flags),
                 ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH),
                 ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW),
                 ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH),
                 ThresholdSetting_GetCurrentValue(IDX_HUMI_LOW),
                 ThresholdSetting_GetCurrentValue(IDX_CO2_HIGH),
                 ThresholdSetting_GetCurrentValue(IDX_NH3_HIGH),
                 ThresholdSetting_GetCurrentValue(IDX_H2S_HIGH),
                 ThresholdSetting_GetCurrentValue(IDX_LIGHT_LOW),
                 ThresholdSetting_GetCurrentValue(IDX_WATER_LOW));
  Serial_Printf_huart2("%s\r\n", json_buffer);
}

/**
 * @brief 主函数
 * @details 系统初始化和主循环
 */
int main(void)
{
  // HAL库初始化
  HAL_Init();
  SystemClock_Config();

  // 外设初始化
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM1_Init();

  // 硬件模块初始化
  Key_Init();
  HAL_Delay(100); // 如果是标准库可能是 delay_ms(100);
  OLED_Init();
  Serial_Init();
  ThresholdSetting_Init(threshold_config, IDX_COUNT);

  // 启动外设
  HAL_ADCEx_Calibration_Start(&hadc1);
  HAL_ADC_Start_DMA(&hadc1, ADC_Value, ADC_CHANNEL_COUNT);
  HAL_TIM_Base_Start_IT(&htim3);
  BH1750_Init();
  SGP30_Init();
  Servo_Init_HW(&window_servo, &htim1, TIM_CHANNEL_1);

  // 初始化设备状态
  SetFan(0U);
  SetHumidifier(0U);
  SetBuzzer(0U);
  SetWindowOpen(0U);

  // 显示启动画面
  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "Poultry Ctrl");
  OLED_Printf(0, 16, OLED_8X16, "System Init...");
  OLED_Update();
  HAL_Delay(500U);

  // 主循环
  while (1)
  {
    HeartbeatLed_Process(); // 心跳LED处理

    // 处理串口接收的远程命令
    if (Uart2.RxFlag == 1U)
    {
      Uart2.RxFlag = 0U;
      RemoteCommand_Parse(Uart2.RxBuf, Uart2.RxLen);
      Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxLen);
      Uart2.RxLen = 0U;
    }

    // 阈值设置处理
    HandleThresholdSetting();
    if (ThresholdSetting_GetMode() == THRESHOLD_SETTING_NORMAL)
    {
      HandleNormalKeys(); // 正常按键处理
    }

    // 传感器数据更新和报警评估
    UpdateSensorData();
    EvaluateAlarmFlags();

    // 控制逻辑处理
    if (system_mode == SYSTEM_MODE_AUTO)
      AutoControl_Process();
    else
      ManualControl_Process();

    // 蜂鸣器处理
    Buzzer_Process();

    // 定时上传状态数据
    if (upload_pending != 0U)
    {
      upload_pending = 0U;
      BuildAndSendStatusFrame();
    }

    // 显示处理
    if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL)
      ThresholdSetting_Display();
    else
      DisplayCurrentPage();

    HAL_Delay(20U); // 主循环延时
  }
}

/**
 * @brief 系统时钟配置函数
 * @details 配置STM32F103的系统时钟为72MHz（使用外部8MHz晶振+PLL 9倍频）
 */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    Error_Handler();

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
    Error_Handler();

  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
    Error_Handler();
}

/**
 * @brief 定时器周期结束回调函数
 * @details TIM3中断回调，用于触发数据上传
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3)
    upload_pending = 1U;
}

/**
 * @brief 错误处理函数
 * @details 系统发生严重错误时调用，禁用所有中断并进入死循环
 */
void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}

#ifdef USE_FULL_ASSERT
/**
 * @brief 断言失败处理函数
 * @details 当启用完整断言检查时，断言失败会调用此函数
 */
void assert_failed(uint8_t *file, uint32_t line)
{
  (void)file;
  (void)line;
}
#endif
