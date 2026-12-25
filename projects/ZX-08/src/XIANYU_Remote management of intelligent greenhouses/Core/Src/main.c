/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Smart greenhouse remote management system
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
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "BHT1750.h"
#include "DHT11.h"
#include "JW01.h"
#include "Key.h"
#include "OLED.h"
#include "Serial.h"
#include "threshold_setting.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum
{
  SYSTEM_MODE_AUTO = 0,
  SYSTEM_MODE_MANUAL
} SystemMode_t;

typedef enum
{
  IDX_TEMP_HIGH = 0,
  IDX_TEMP_LOW,
  IDX_HUMI_HIGH,
  IDX_HUMI_LOW,
  IDX_SOIL_LOW,
  IDX_LIGHT_LOW,
  IDX_COUNT
} ThresholdIndex_t;

typedef enum
{
  DISPLAY_PAGE_OVERVIEW = 0,
  DISPLAY_PAGE_DEVICE,
  DISPLAY_PAGE_THRESHOLD,
  DISPLAY_PAGE_COUNT
} DisplayPage_t;

typedef enum
{
  MANUAL_TARGET_FAN = 0,
  MANUAL_TARGET_PUMP,
  MANUAL_TARGET_LIGHT,
  MANUAL_TARGET_COUNT
} ManualTarget_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define TEMP_HIGH_DEFAULT 32
#define TEMP_LOW_DEFAULT 18
#define HUMI_HIGH_DEFAULT 85
#define HUMI_LOW_DEFAULT 45
#define SOIL_LOW_DEFAULT 35
#define LIGHT_LOW_DEFAULT 1200

#define FAN_PORT GPIOA
#define FAN_PIN GPIO_PIN_6
#define PUMP_PORT GPIOA
#define PUMP_PIN GPIO_PIN_7
#define FILL_LIGHT_PORT GPIOA
#define FILL_LIGHT_PIN GPIO_PIN_8
#define BUZZER_PORT GPIOB
#define BUZZER_PIN GPIO_PIN_7

#define FAN_HYSTERESIS_TEMP 1.0f
#define FAN_HYSTERESIS_HUMI 3.0f
#define PUMP_HYSTERESIS_SOIL 5.0f
#define LIGHT_HYSTERESIS_LUX 150.0f

#define SENSOR_SAMPLE_PERIOD_MS 200
#define DHT11_SAMPLE_PERIOD_MS 2000
#define BH1750_SAMPLE_PERIOD_MS 800
#define ALARM_SILENCE_MS 10000U
#define HEARTBEAT_LED_PERIOD_MS 500U

#define ALARM_TEMP_HIGH (1U << 0)
#define ALARM_TEMP_LOW (1U << 1)
#define ALARM_HUMI_HIGH (1U << 2)
#define ALARM_HUMI_LOW (1U << 3)
#define ALARM_SOIL_LOW (1U << 4)
#define ALARM_LIGHT_LOW (1U << 5)
#define ALARM_SENSOR (1U << 6)

#define TS_READ_TIMES 50 // 土壤湿度ADC循环读取次数
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
char json_buffer[512];
uint32_t ADC_Value[1];

static float temperature = 0.0f;
static float humidity = 0.0f;
static float light_lux = 0.0f;
static float soil_moisture = 0.0f;
static uint16_t soil_raw = 0U;
static GasConcentration air_quality = {0};

static uint8_t wifi_flag = 0U;
static uint8_t fan_state = 0U;
static uint8_t pump_state = 0U;
static uint8_t buzzer_state = 0U;
static uint8_t fill_light_state = 0U;
static uint8_t fill_light_percent = 0U;
static uint8_t alarm_buzzer_enabled = 1U;
static uint8_t dht11_fail_count = 0U;
static uint8_t dht11_valid = 0U;
static volatile uint8_t upload_pending = 0U;

static uint8_t manual_fan_request = 0U;
static uint8_t manual_pump_request = 0U;

static SystemMode_t system_mode = SYSTEM_MODE_AUTO;
static DisplayPage_t display_page = DISPLAY_PAGE_OVERVIEW;
static ManualTarget_t manual_target = MANUAL_TARGET_FAN;
static uint16_t alarm_flags = 0U;

static uint32_t last_sensor_tick = 0U;
static uint32_t last_dht_tick = 0U;
static uint32_t last_light_tick = 0U;
static uint32_t buzzer_toggle_tick = 0U;
static uint32_t alarm_silence_deadline = 0U;
static uint32_t heartbeat_led_tick = 0U;

static ThresholdItemConfig threshold_config[] = {
    {"TempHi", TEMP_HIGH_DEFAULT, 10, 60, 1},
    {"TempLo", TEMP_LOW_DEFAULT, 0, 40, 1},
    {"HumiHi", HUMI_HIGH_DEFAULT, 20, 100, 1},
    {"HumiLo", HUMI_LOW_DEFAULT, 0, 90, 1},
    {"SoilLo", SOIL_LOW_DEFAULT, 5, 95, 1},
    {"LightLo", LIGHT_LOW_DEFAULT, 100, 5000, 100},
};

static uint8_t threshold_count = sizeof(threshold_config) / sizeof(ThresholdItemConfig);
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static uint8_t ClampU8(int value, uint8_t min_value, uint8_t max_value);
static uint16_t TS_GetData(uint16_t raw);
static uint8_t SoilMoisture_FromRaw(uint16_t raw);
static uint8_t ExtractIntField(const char *json, const char *key, int *value);
static void ApplyThresholdConstraints(void);
static void HeartbeatLed_Process(void);
static void UpdateAirQualityData(const uint8_t *data, uint16_t len);
static void UpdateSensorData(void);
static void EvaluateAlarmFlags(void);
static void AutoControl_Process(void);
static void ManualControl_Process(void);
static void Buzzer_Process(void);
static void SetFan(uint8_t state);
static void SetPump(uint8_t state);
static void SetBuzzer(uint8_t state);
static void SetFillLightPercent(uint8_t percent);
static void DisplayCurrentPage(void);
static void DisplayPage_Overview(void);
static void DisplayPage_Device(void);
static void DisplayPage_Threshold(void);
static void HandleNormalKeys(void);
static void HandleThresholdSetting(void);
static void RemoteCommand_Parse(const uint8_t *data, uint16_t len);
static void BuildAndSendStatusFrame(void);
static const char *Mode_Text(SystemMode_t mode);
static const char *ManualTarget_Text(ManualTarget_t target);
static const char *Alarm_Text(uint16_t flags);
static const char *AlarmShort_Text(uint16_t flags);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/**
 * @brief  将整数值限制在指定的uint8_t范围内
 * @param  value: 待限制的整数值
 * @param  min_value: 最小值
 * @param  max_value: 最大值
 * @retval uint8_t 限制后的值
 */
static uint8_t ClampU8(int value, uint8_t min_value, uint8_t max_value)
{
  // 如果值小于最小值，返回最小值
  if (value < (int)min_value)
  {
    return min_value;
  }

  // 如果值大于最大值，返回最大值
  if (value > (int)max_value)
  {
    return max_value;
  }

  // 否则返回原值转换为uint8_t类型
  return (uint8_t)value;
}

static uint16_t TS_GetData(uint16_t raw)
{
  uint32_t tempData = 0U;
  float percent;

  raw = (raw > 4095U) ? 4095U : raw;

  for (uint8_t i = 0; i < TS_READ_TIMES; i++)
  {
    tempData += raw;
    HAL_Delay(1);
  }

  tempData /= TS_READ_TIMES;
  percent = 100.0f - ((float)tempData / 40.96f);

  if (percent <= 0.0f)
  {
    return 0U;
  }

  if (percent >= 100.0f)
  {
    return 100U;
  }

  return (uint16_t)percent;
}

/**
 * @brief  根据ADC原始值计算土壤湿度百分比
 * @param  raw: ADC原始值
 * @retval uint8_t 土壤湿度百分比 (0-100%)
 */
static uint8_t SoilMoisture_FromRaw(uint16_t raw)
{
  return ClampU8((int)TS_GetData(raw), 0U, 100U);
}

/**
 * @brief  将浮点数按指定倍率转换为整数存储
 * @param  value: 原始浮点数
 * @param  scale: 放大倍率
 * @retval int 转换后的整数
 */
/**
 * @brief  从JSON字符串中提取整数字段值
 * @param  json: JSON字符串
 * @param  key: 键名
 * @param  value: 存储提取值的指针
 * @retval uint8_t 成功返回1，失败返回0
 */
static uint8_t ExtractIntField(const char *json, const char *key, int *value)
{
  const char *found = strstr(json, key); // 查找键名位置
  const char *colon;

  if (found == NULL)
  {
    return 0U; // 未找到键名
  }

  colon = strchr(found, ':'); // 查找冒号位置
  if (colon == NULL)
  {
    return 0U; // 未找到冒号
  }

  // 从冒号后解析整数值
  return (sscanf(colon + 1, "%d", value) == 1) ? 1U : 0U;
}

/**
 * @brief  控制风扇开关
 * @param  state: 1开启风扇，0关闭风扇
 * @retval none
 */
static void SetFan(uint8_t state)
{
  // 设置GPIO引脚状态控制风扇
  HAL_GPIO_WritePin(FAN_PORT, FAN_PIN, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  // 更新风扇状态全局变量
  fan_state = state ? 1U : 0U;
}

/**
 * @brief  控制水泵开关
 * @param  state: 1开启水泵，0关闭水泵
 * @retval none
 */
static void SetPump(uint8_t state)
{
  // 设置GPIO引脚状态控制水泵
  HAL_GPIO_WritePin(PUMP_PORT, PUMP_PIN, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  // 更新水泵状态全局变量
  pump_state = state ? 1U : 0U;
}

/**
 * @brief  控制蜂鸣器开关（低电平有效）
 * @param  state: 1开启蜂鸣器，0关闭蜂鸣器
 * @retval none
 */
static void SetBuzzer(uint8_t state)
{
  // 蜂鸣器是低电平有效，所以逻辑与实际相反
  HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, state ? GPIO_PIN_RESET : GPIO_PIN_SET);
  // 更新蜂鸣器状态全局变量
  buzzer_state = state ? 1U : 0U;
}

/**
 * @brief  控制补光灯开关（IO口方式）
 * @param  percent: 大于0时开启，小于等于0时关闭
 * @retval none
 */
static void SetFillLightPercent(uint8_t percent)
{
  fill_light_state = (percent > 0U) ? 1U : 0U;
  HAL_GPIO_WritePin(FILL_LIGHT_PORT, FILL_LIGHT_PIN, fill_light_state ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/**
 * @brief  约束阈值，确保高低阈值不会冲突
 * @retval none
 */
static void ApplyThresholdConstraints(void)
{
  // 获取当前设定的阈值
  int temp_high = ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH);
  int temp_low = ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW);
  int humi_high = ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH);
  int humi_low = ThresholdSetting_GetCurrentValue(IDX_HUMI_LOW);

  // 确保高温阈值高于低温阈值
  if (temp_high <= temp_low)
  {
    ThresholdSetting_SetCurrentValue(IDX_TEMP_HIGH, temp_low + 1);
  }

  // 确保湿度高阈值高于湿度低阈值
  if (humi_high <= humi_low)
  {
    ThresholdSetting_SetCurrentValue(IDX_HUMI_HIGH, humi_low + 1);
  }
}

/**
 * @brief  非阻塞心跳灯处理，每500ms翻转一次PC13
 * @retval none
 */
static void HeartbeatLed_Process(void)
{
  uint32_t now = HAL_GetTick();

  if (heartbeat_led_tick == 0U || (now - heartbeat_led_tick) >= HEARTBEAT_LED_PERIOD_MS)
  {
    heartbeat_led_tick = now;
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
  }
}

/**
 * @brief  更新JW01空气质量模块数据
 * @param  data: 串口接收到的数据
 * @param  len: 数据长度
 * @retval none
 */
static void UpdateAirQualityData(const uint8_t *data, uint16_t len)
{
  GasConcentration parsed = {0};

  ParseGasSensorData(data, len, &parsed);
  if (parsed.check != 0U)
  {
    air_quality = parsed;
    gasData = parsed;
  }
}

/**
 * @brief  获取系统模式的文本表示
 * @param  mode: 系统模式枚举值
 * @retval const char* 模式文本字符串
 */
static const char *Mode_Text(SystemMode_t mode)
{
  return (mode == SYSTEM_MODE_AUTO) ? "AUTO" : "MAN"; // 自动模式返回"AUTO"，手动模式返回"MAN"
}

/**
 * @brief  获取手动控制目标的文本表示
 * @param  target: 手动控制目标枚举值
 * @retval const char* 目标文本字符串
 */
static const char *ManualTarget_Text(ManualTarget_t target)
{
  switch (target)
  {
  case MANUAL_TARGET_PUMP:
    return "PUMP"; // 水泵
  case MANUAL_TARGET_LIGHT:
    return "LAMP"; // 补光灯
  case MANUAL_TARGET_FAN:
  default:
    return "FAN"; // 风扇（默认）
  }
}

/**
 * @brief  获取报警标志的完整文本描述
 * @param  flags: 报警标志组合
 * @retval const char* 报警文本字符串
 */
static const char *Alarm_Text(uint16_t flags)
{
  // 如果没有报警标志，返回"normal"
  if (flags == 0U)
  {
    return "normal";
  }

  // 如果多个报警同时发生，返回"multi"
  if ((flags & (flags - 1U)) != 0U)
  {
    return "multi";
  }

  // 根据具体的报警标志返回对应的文本
  if ((flags & ALARM_SENSOR) != 0U)
  {
    return "sensor"; // 传感器故障
  }
  if ((flags & ALARM_TEMP_HIGH) != 0U)
  {
    return "temp_high"; // 温度过高
  }
  if ((flags & ALARM_TEMP_LOW) != 0U)
  {
    return "temp_low"; // 温度过低
  }
  if ((flags & ALARM_HUMI_HIGH) != 0U)
  {
    return "humi_high"; // 湿度过高
  }
  if ((flags & ALARM_HUMI_LOW) != 0U)
  {
    return "humi_low"; // 湿度过低
  }
  if ((flags & ALARM_SOIL_LOW) != 0U)
  {
    return "soil_low"; // 土壤湿度低
  }

  return "light_low"; // 光照强度低
}

/**
 * @brief  获取报警标志的简短文本描述
 * @param  flags: 报警标志组合
 * @retval const char* 报警简短文本字符串
 */
static const char *AlarmShort_Text(uint16_t flags)
{
  // 如果没有报警标志，返回"OK"
  if (flags == 0U)
  {
    return "OK";
  }

  // 如果多个报警同时发生，返回"MULTI"
  if ((flags & (flags - 1U)) != 0U)
  {
    return "MULTI";
  }

  // 根据具体的报警标志返回对应的简短文本
  if ((flags & ALARM_SENSOR) != 0U)
  {
    return "SENSOR"; // 传感器故障
  }
  if ((flags & ALARM_TEMP_HIGH) != 0U)
  {
    return "TMPHI"; // 温度过高
  }
  if ((flags & ALARM_TEMP_LOW) != 0U)
  {
    return "TMPLO"; // 温度过低
  }
  if ((flags & ALARM_HUMI_HIGH) != 0U)
  {
    return "HUMHI"; // 湿度过高
  }
  if ((flags & ALARM_HUMI_LOW) != 0U)
  {
    return "HUMLO"; // 湿度过低
  }
  if ((flags & ALARM_SOIL_LOW) != 0U)
  {
    return "SOIL"; // 土壤湿度低
  }

  return "LIGHT"; // 光照强度低
}

/**
 * @brief  更新所有传感器的数据
 * @retval none
 *
 * 此函数负责定期读取各种传感器的数据，包括：
 * - 土壤湿度传感器（通过ADC采集）
 * - 温湿度传感器DHT11
 * - 光照强度传感器BH1750
 * 函数使用不同的采样周期来平衡数据准确性和系统负载。
 */
static void UpdateSensorData(void)
{
  float new_temperature = 0.0f;
  float new_humidity = 0.0f;
  uint32_t now = HAL_GetTick(); // 获取当前系统运行时间（毫秒）

  // 检查是否到达传感器采样周期，防止过于频繁的读取
  if ((now - last_sensor_tick) < SENSOR_SAMPLE_PERIOD_MS)
  {
    return;
  }
  last_sensor_tick = now; // 更新上次采样时间

  // 将ADC原始值转换为土壤湿度百分比
  // 限制ADC值在0-4095范围内（12位ADC）
  soil_raw = (ADC_Value[0] > 4095U) ? 4095U : (uint16_t)ADC_Value[0];
  // 根据TS_GetData公式将ADC原始值转换为土壤湿度百分比
  soil_moisture = (float)SoilMoisture_FromRaw(soil_raw);

  // 检查是否到达DHT11温湿度传感器的读取周期
  if (last_dht_tick == 0U || (now - last_dht_tick) >= DHT11_SAMPLE_PERIOD_MS)
  {
    // 尝试读取DHT11传感器数据
    if (DHT11_Read(&new_temperature, &new_humidity) != 0U)
    {
      // 读取成功则更新温度和湿度值，并重置失败计数
      temperature = new_temperature;
      humidity = new_humidity;
      dht11_fail_count = 0U;
      dht11_valid = 1U;
    }
    else if (dht11_fail_count < 255U)
    {
      // 读取失败则增加失败计数，如果连续失败达到3次，则标记传感器无效
      dht11_fail_count++;
      if (dht11_fail_count >= 3U)
      {
        dht11_valid = 0U;
      }
    }

    last_dht_tick = now; // 更新DHT11上次读取时间
  }

  // 检查是否到达BH1750光照传感器的读取周期
  if (last_light_tick == 0U || (now - last_light_tick) >= BH1750_SAMPLE_PERIOD_MS)
  {
    // 读取光照强度并更新全局变量
    light_lux = LIght_Intensity();
    last_light_tick = now; // 更新BH1750上次读取时间
  }
}

/**
 * @brief  评估当前系统状态，确定需要触发的报警类型
 * @retval none
 *
 * 此函数根据当前传感器读数与设定阈值的比较结果，
 * 设置相应的报警标志位。支持多种报警类型：
 * - 温度过高/过低
 * - 湿度过高/过低
 * - 土壤湿度低
 * - 光照强度低
 * - 传感器故障
 * 报警标志用于控制蜂鸣器和远程状态上报。
 */
static void EvaluateAlarmFlags(void)
{
  uint16_t flags = 0U; // 初始化报警标志位
  // 获取各传感器阈值
  int temp_high = ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH);
  int temp_low = ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW);
  int humi_high = ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH);
  int humi_low = ThresholdSetting_GetCurrentValue(IDX_HUMI_LOW);
  int soil_low = ThresholdSetting_GetCurrentValue(IDX_SOIL_LOW);
  int light_low = ThresholdSetting_GetCurrentValue(IDX_LIGHT_LOW);

  // 如果DHT11传感器有效，则检查温度和湿度是否超出阈值
  if (dht11_valid != 0U)
  {
    // 检查温度是否超过高温阈值
    if (temperature > (float)temp_high)
    {
      flags |= ALARM_TEMP_HIGH; // 设置高温报警标志
    }
    // 检查温度是否低于低温阈值
    if (temperature < (float)temp_low)
    {
      flags |= ALARM_TEMP_LOW; // 设置低温报警标志
    }
    // 检查湿度是否超过高湿阈值
    if (humidity > (float)humi_high)
    {
      flags |= ALARM_HUMI_HIGH; // 设置高湿报警标志
    }
    // 检查湿度是否低于低湿阈值
    if (humidity < (float)humi_low)
    {
      flags |= ALARM_HUMI_LOW; // 设置低湿报警标志
    }
  }

  // 检查土壤湿度是否低于设定阈值
  if (soil_moisture < (float)soil_low)
  {
    flags |= ALARM_SOIL_LOW; // 设置土壤湿度低报警标志
  }

  // 检查光照强度是否低于设定阈值
  if (light_lux < (float)light_low)
  {
    flags |= ALARM_LIGHT_LOW; // 设置光照强度低报警标志
  }

  // 如果DHT11传感器连续读取失败达到3次以上，设置传感器故障标志
  if (dht11_fail_count >= 3U)
  {
    flags |= ALARM_SENSOR; // 设置传感器故障报警标志
  }

  // 更新全局报警标志
  alarm_flags = flags;
}

static void AutoControl_Process(void)
{
  // 获取各传感器阈值
  int temp_high = ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH);
  int humi_high = ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH);
  int soil_low = ThresholdSetting_GetCurrentValue(IDX_SOIL_LOW);
  int light_low = ThresholdSetting_GetCurrentValue(IDX_LIGHT_LOW);

  // 初始化设备状态变量，避免重复操作
  uint8_t next_fan = fan_state;                    // 风扇状态
  uint8_t next_pump = pump_state;                  // 水泵状态
  uint8_t next_light_percent = fill_light_percent; // 补光灯亮度百分比

  // 温度或湿度过高时启动风扇
  if (dht11_valid != 0U &&
      (temperature > (float)temp_high || humidity > (float)humi_high))
  {
    next_fan = 1U; // 开启风扇
  }
  // 如果传感器故障且已确认失效，则关闭风扇（安全考虑）
  else if (dht11_valid == 0U && dht11_fail_count >= 3U)
  {
    next_fan = 0U; // 关闭风扇
  }
  // 当温度和湿度都降到阈值以下并留有滞后余量时关闭风扇（防抖动）
  else if (dht11_valid != 0U &&
           temperature < ((float)temp_high - FAN_HYSTERESIS_TEMP) &&
           humidity < ((float)humi_high - FAN_HYSTERESIS_HUMI))
  {
    next_fan = 0U; // 关闭风扇
  }

  // 土壤湿度低于阈值时启动水泵
  if (soil_moisture < (float)soil_low)
  {
    next_pump = 1U; // 开启水泵
  }
  // 当土壤湿度回升到阈值加上滞后区间时关闭水泵（防抖动）
  else if (soil_moisture >= ((float)soil_low + PUMP_HYSTERESIS_SOIL))
  {
    next_pump = 0U; // 关闭水泵
  }

  // 光照不足时直接开启补光灯
  if (light_lux < (float)light_low)
  {
    next_light_percent = 1U; // IO控制下仅保留开/关
  }
  // 当光照充足并留有滞后余量时关闭补光灯（防抖动）
  else if (light_lux >= ((float)light_low + LIGHT_HYSTERESIS_LUX))
  {
    next_light_percent = 0U; // 关闭补光灯
  }

  // 应用计算出的新状态到硬件
  SetFan(next_fan);
  SetPump(next_pump);
  SetFillLightPercent(next_light_percent);
}

static void ManualControl_Process(void)
{
  // 根据手动请求直接控制风扇状态
  SetFan(manual_fan_request);
  // 根据手动请求直接控制水泵状态
  SetPump(manual_pump_request);
  // 根据手动请求控制补光灯，如果启用则使用预设的亮度百分比
  SetFillLightPercent(fill_light_state ? 1U : 0U);
}

static void Buzzer_Process(void)
{
  uint32_t now = HAL_GetTick(); // 获取当前系统时间
  // 根据不同类型的警报设置不同的蜂鸣器响声间隔
  // 对于传感器故障和土壤湿度低警报，使用较快的150ms间隔
  // 对于其他警报，使用较慢的300ms间隔
  uint32_t interval = ((alarm_flags & (ALARM_SENSOR | ALARM_SOIL_LOW)) != 0U) ? 150U : 300U;

  // 检查静音期限是否已过，如果过了则重置静音状态
  if (alarm_silence_deadline != 0U && now >= alarm_silence_deadline)
  {
    alarm_silence_deadline = 0U; // 清除静音期限
  }

  // 如果没有警报、蜂鸣器被禁用或处于静音期间，则关闭蜂鸣器
  if (alarm_flags == 0U || alarm_buzzer_enabled == 0U || alarm_silence_deadline != 0U)
  {
    SetBuzzer(0U);           // 关闭蜂鸣器
    buzzer_toggle_tick = 0U; // 重置蜂鸣器切换时间
    return;                  // 结束函数
  }

  // 检查是否到达蜂鸣器切换时间点
  if (buzzer_toggle_tick == 0U || (now - buzzer_toggle_tick) >= interval)
  {
    buzzer_toggle_tick = now; // 记录本次切换时间
    // 切换蜂鸣器状态（实现蜂鸣器的间歇性发声效果）
    SetBuzzer(buzzer_state ? 0U : 1U);
  }
}

/**
 * @brief  显示概览页面，包含主要环境参数
 * @retval none
 */
static void DisplayPage_Overview(void)
{
  // 在OLED上显示温室标题
  OLED_Printf(0, 0, OLED_8X16, "Greenhouse");
  // 显示温度和湿度信息
  OLED_Printf(0, 16, OLED_8X16, "T:%.1fC H:%.0f%%", temperature, humidity);
  // 显示土壤湿度和光照强度信息
  OLED_Printf(0, 32, OLED_8X16, "S:%.0f%% L:%.0f", soil_moisture, light_lux);
  // 显示CO2值、系统模式和WiFi连接状态
  OLED_Printf(0, 48, OLED_8X16, "%s wifi=%s",
              Mode_Text(system_mode),
              wifi_flag ? "Y" : "N");
}

/**
 * @brief  显示设备状态页面，包含各执行器状态
 * @retval none
 */
static void DisplayPage_Device(void)
{
  // 显示风扇和水泵状态
  OLED_Printf(0, 0, OLED_8X16, "F:%s P:%s",
              fan_state ? "ON" : "OFF",
              pump_state ? "ON" : "OFF");
  // 显示补光灯亮度和蜂鸣器状态
  OLED_Printf(0, 16, OLED_8X16, "L:%s B:%s",
              fill_light_state ? "ON" : "OFF",
              alarm_buzzer_enabled ? "ON" : "OFF");
  // 显示CO2浓度
  OLED_Printf(0, 32, OLED_8X16, "CO2:%d tvoc:%d ", air_quality.co2, air_quality.tvoc);
  // 显示报警信息和当前选中的手动控制目标
  OLED_Printf(0, 48, OLED_8X16, "%s %s",
              AlarmShort_Text(alarm_flags),
              ManualTarget_Text(manual_target));
}

/**
 * @brief  显示阈值设置页面，包含各参数阈值
 * @retval none
 */
static void DisplayPage_Threshold(void)
{
  // 显示温度和湿度的高低阈值
  OLED_Printf(0, 0, OLED_8X16, "T:%d/%d H:%d/%d",
              ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH),
              ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW),
              ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH),
              ThresholdSetting_GetCurrentValue(IDX_HUMI_LOW));
  // 显示土壤湿度低阈值
  OLED_Printf(0, 16, OLED_8X16, "Soil:%d%%",
              ThresholdSetting_GetCurrentValue(IDX_SOIL_LOW));
  // 显示光照强度低阈值
  OLED_Printf(0, 32, OLED_8X16, "Light:%d Lx",
              ThresholdSetting_GetCurrentValue(IDX_LIGHT_LOW));
  // 显示DHT11传感器状态
  OLED_Printf(0, 48, OLED_8X16, "DHT:%s",
              (dht11_valid == 0U && dht11_fail_count < 3U) ? "WAIT" : (dht11_fail_count >= 3U) ? "ERR"
                                                                                               : "OK");
}

/**
 * @brief  根据当前页面索引显示对应页面内容
 * @retval none
 */
static void DisplayCurrentPage(void)
{
  OLED_Clear(); // 清空屏幕

  // 根据当前页面选择显示内容
  switch (display_page)
  {
  case DISPLAY_PAGE_DEVICE:
    DisplayPage_Device(); // 设备状态页
    break;
  case DISPLAY_PAGE_THRESHOLD:
    DisplayPage_Threshold(); // 阈值设置页
    break;
  case DISPLAY_PAGE_OVERVIEW:
  default:
    DisplayPage_Overview(); // 概览页
    break;
  }

  OLED_Update(); // 刷新OLED显示
}

static void HandleThresholdSetting(void)
{
  int adjust_value;

  // 检测并处理阈值设置相关的按键（KEY_1到KEY_4）
  ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);

  // 如果不在阈值设置模式，直接返回
  if (ThresholdSetting_GetMode() == THRESHOLD_SETTING_NORMAL)
  {
    return;
  }

  // 检查是否有需要调整的值
  adjust_value = ThresholdSetting_NeedAdjust();
  if (adjust_value != 0)
  {
    // 获取当前正在设置的阈值索引
    uint8_t current_index = ThresholdSetting_GetCurrentIndex();
    // 获取当前阈值
    int current_value = ThresholdSetting_GetCurrentValue(current_index);
    // 更新阈值（当前值+调整值）
    ThresholdSetting_SetCurrentValue(current_index, current_value + adjust_value);
    // 应用阈值约束（例如高低温不能颠倒）
    ApplyThresholdConstraints();
  }
}

static void HandleNormalKeys(void)
{
  // KEY_1单击：切换显示页面（概览→设备→阈值→循环）
  if (Key_Check(KEY_1, KEY_SINGLE))
  {
    display_page = (DisplayPage_t)((display_page + 1U) % DISPLAY_PAGE_COUNT);
  }

  // KEY_2单击：切换系统模式（自动↔手动）
  if (Key_Check(KEY_2, KEY_SINGLE))
  {
    if (system_mode == SYSTEM_MODE_AUTO)
    {
      system_mode = SYSTEM_MODE_MANUAL;  // 切换到手动模式
      manual_target = MANUAL_TARGET_FAN; // 默认选中风扇
    }
    else
    {
      system_mode = SYSTEM_MODE_AUTO; // 切换到自动模式
    }
  }

  // 如果在手动模式下
  if (system_mode == SYSTEM_MODE_MANUAL)
  {
    // KEY_3单击：在手动控制对象之间切换（风扇→水泵→补光灯→循环）
    if (Key_Check(KEY_3, KEY_SINGLE))
    {
      manual_target = (ManualTarget_t)((manual_target + 1U) % MANUAL_TARGET_COUNT);
    }

    // KEY_4单击：控制当前选中的手动设备开关
    if (Key_Check(KEY_4, KEY_SINGLE))
    {
      if (manual_target == MANUAL_TARGET_FAN)
      {
        // 切换风扇状态
        manual_fan_request = manual_fan_request ? 0U : 1U;
      }
      else if (manual_target == MANUAL_TARGET_PUMP)
      {
        // 切换水泵状态
        manual_pump_request = manual_pump_request ? 0U : 1U;
      }
      else
      {
        // 切换补光灯状态
        fill_light_state = fill_light_state ? 0U : 1U;
      }
    }
  }
  // 如果在自动模式下，KEY_4单击：静音蜂鸣器30秒
  else if (Key_Check(KEY_4, KEY_SINGLE))
  {
    alarm_silence_deadline = HAL_GetTick() + ALARM_SILENCE_MS; // 设置静音截止时间
    SetBuzzer(0U);                                             // 关闭蜂鸣器
  }
}

/**
 * @brief  解析通过串口接收的远程命令
 * @param  data: 接收的数据缓冲区
 * @param  len: 数据长度
 * @retval none
 */
static void RemoteCommand_Parse(const uint8_t *data, uint16_t len)
{
  char frame[RX_MAXLEN_UART2 + 1]; // 临时存储接收的数据
  const char *json_start;
  uint16_t copy_len = len;
  int value = 0;

  // 限制复制的数据长度，防止缓冲区溢出
  if (copy_len > RX_MAXLEN_UART2)
  {
    copy_len = RX_MAXLEN_UART2;
  }

  // 复制接收到的数据到临时缓冲区，并添加结束符
  memcpy(frame, data, copy_len);
  frame[copy_len] = '\0';

  // 检查是否为WiFi连接状态命令
  if (strncmp(frame, "WIFI=1", 6) == 0)
  {
    wifi_flag = 1U; // 设置WiFi连接标志
  }
  else if (strncmp(frame, "WIFI=0", 6) == 0)
  {
    wifi_flag = 0U; // 清除WiFi连接标志
  }

  // 寻找JSON格式数据的开始位置
  json_start = strchr(frame, '{');
  if (json_start == NULL)
  {
    return; // 如果没有找到JSON数据，直接返回
  }

  // 检查是否包含模式设置指令
  if (strstr(json_start, "\"mode\"") != NULL)
  {
    if (strstr(json_start, "\"manual\"") != NULL)
    {
      system_mode = SYSTEM_MODE_MANUAL; // 设置为手动模式
    }
    else if (strstr(json_start, "\"auto\"") != NULL)
    {
      system_mode = SYSTEM_MODE_AUTO; // 设置为自动模式
    }
  }

  // 解析并设置各种参数
  if (ExtractIntField(json_start, "\"wifi\"", &value))
  {
    wifi_flag = value ? 1U : 0U; // 设置WiFi连接状态
  }

  if (ExtractIntField(json_start, "\"fan\"", &value))
  {
    manual_fan_request = value ? 1U : 0U; // 设置风扇手动控制请求
  }

  if (ExtractIntField(json_start, "\"pump\"", &value))
  {
    manual_pump_request = value ? 1U : 0U; // 设置水泵手动控制请求
  }

  if (ExtractIntField(json_start, "\"light\"", &value))
  {
    fill_light_state = value ? 1U : 0U; // 设置补光灯手动控制请求
  }

  if (ExtractIntField(json_start, "\"lighting_status\"", &value))
  {
    fill_light_state = value ? 100U : 0U; // IO控制下仅按开关处理
  }

  if (ExtractIntField(json_start, "\"buzzer\"", &value))
  {
    alarm_buzzer_enabled = value ? 1U : 0U; // 设置蜂鸣器使能状态
    if (alarm_buzzer_enabled == 0U)
    {
      SetBuzzer(0U); // 如果禁用蜂鸣器，则关闭它
    }
  }

  if (ExtractIntField(json_start, "\"temp_high\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_TEMP_HIGH, value); // 设置温度高阈值
  }

  if (ExtractIntField(json_start, "\"temp_low\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_TEMP_LOW, value); // 设置温度低阈值
  }

  if (ExtractIntField(json_start, "\"humi_high\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_HUMI_HIGH, value); // 设置湿度高阈值
  }

  if (ExtractIntField(json_start, "\"humi_low\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_HUMI_LOW, value); // 设置湿度低阈值
  }

  if (ExtractIntField(json_start, "\"soil_th\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_SOIL_LOW, value); // 设置土壤湿度阈值
  }

  if (ExtractIntField(json_start, "\"light_th\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_LIGHT_LOW, value); // 设置光照强度阈值
  }

  if (ExtractIntField(json_start, "\"clear_alarm\"", &value) && value != 0)
  {
    alarm_silence_deadline = HAL_GetTick() + ALARM_SILENCE_MS; // 设置静音时间段
    SetBuzzer(0U);                                             // 关闭蜂鸣器
  }

  // 应用阈值约束，确保高低阈值不会冲突
  ApplyThresholdConstraints();
}

/**
 * @brief  构建并发送当前状态的JSON帧到串口
 * @retval none
 */
static void BuildAndSendStatusFrame(void)
{
  // 使用snprintf构建JSON格式的状态数据
  (void)snprintf(json_buffer, sizeof(json_buffer),
                 "{"
                 "\"temperature\":%.1f,"   // 温度
                 "\"humidity\":%.1f,"      // 湿度
                 "\"soil\":%.0f,"          // 土壤湿度百分比
                 "\"light_lux\":%.0f,"     // 光照强度(lux)
                 "\"co2\":%d,"             // CO2浓度
                 "\"tvoc\":%d,"            // TVOC浓度
                 "\"fan\":%u,"             // 风扇状态
                 "\"pump\":%u,"            // 水泵状态
                 "\"lighting_status\":%u," // 补光灯状态
                 "\"buzzer\":%u,"          // 蜂鸣器状态
                 "\"mode\":\"%s\","        // 系统模式（自动/手动）
                 "\"temp_high\":%d,"       // 温度高阈值
                 "\"temp_low\":%d,"        // 温度低阈值
                 "\"humi_high\":%d,"       // 湿度高阈值
                 "\"humi_low\":%d,"        // 湿度低阈值
                 "\"soil_th\":%d,"         // 土壤湿度阈值
                 "\"light_th\":%d"         // 光照强度阈值
                 "}",
                 temperature,                                           // 当前温度
                 humidity,                                              // 当前湿度
                 soil_moisture,                                         // 土壤湿度百分比
                 light_lux,                                             // 当前光照强度
                 air_quality.co2,                                       // CO2浓度
                 air_quality.tvoc,                                      // TVOC浓度
                 fan_state,                                             // 风扇状态
                 pump_state,                                            // 水泵状态
                 fill_light_state,                                      // 补光灯状态
                 buzzer_state,                                          // 蜂鸣器状态
                 (system_mode == SYSTEM_MODE_AUTO) ? "auto" : "manual", // 系统模式文本
                 ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH),       // 温度高阈值
                 ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW),        // 温度低阈值
                 ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH),       // 湿度高阈值
                 ThresholdSetting_GetCurrentValue(IDX_HUMI_LOW),        // 湿度低阈值
                 ThresholdSetting_GetCurrentValue(IDX_SOIL_LOW),        // 土壤湿度阈值
                 ThresholdSetting_GetCurrentValue(IDX_LIGHT_LOW));      // 光照强度阈值

  // 通过串口2发送状态数据
  Serial_Printf_huart2("%s\r\n", json_buffer);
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
  MX_USART3_UART_Init();
  /* USER CODE BEGIN 2 */
  // 初始化用户自定义外设
  Key_Init();    // 按键初始化
  OLED_Init();   // OLED显示屏初始化
  Serial_Init(); // 串口通信初始化
  // 初始化阈值设置，加载默认参数
  ThresholdSetting_Init(threshold_config, threshold_count);
  // 应用阈值约束，确保高低阈值不会冲突
  ApplyThresholdConstraints();

  // 启动ADC校准并开始DMA传输
  HAL_ADCEx_Calibration_Start(&hadc1);
  HAL_ADC_Start_DMA(&hadc1, ADC_Value, 1);
  // 启动定时器3的中断（用于定时上传数据）
  HAL_TIM_Base_Start_IT(&htim3);
  // 初始化BH1750光照传感器
  BH1750_Init();

  // 初始化所有执行器状态为关闭
  SetFan(0U);              // 关闭风扇
  SetPump(0U);             // 关闭水泵
  SetBuzzer(0U);           // 关闭蜂鸣器
  SetFillLightPercent(0U); // 关闭补光灯

  // 显示系统初始化信息
  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "Greenhouse");
  OLED_Printf(0, 16, OLED_8X16, "System Init...");
  OLED_Update();

  HAL_Delay(300); // 延时等待系统稳定
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // 心跳灯非阻塞闪烁
    HeartbeatLed_Process();

    // 检查UART2是否有接收到数据
    if (Uart2.RxFlag == 1U)
    {
      Uart2.RxFlag = 0U; // 清除接收标志
      // 解析接收到的远程命令
      RemoteCommand_Parse(Uart2.RxBuf, Uart2.RxLen);
      // 清空接收缓冲区
      Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxLen);
      Uart2.RxLen = 0U; // 重置接收长度
    }

    // 检查UART3是否有接收到JW01空气质量模块数据
    if (Uart3.RxFlag == 1U)
    {
      Uart3.RxFlag = 0U;
      UpdateAirQualityData(Uart3.RxBuf, Uart3.RxLen);
      Serial_BUF_Clear((char *)Uart3.RxBuf, Uart3.RxLen);
      Uart3.RxLen = 0U;
    }

    // 处理阈值设置相关按键操作
    HandleThresholdSetting();

    // 如果不在阈值设置模式，则处理普通按键操作
    if (ThresholdSetting_GetMode() == THRESHOLD_SETTING_NORMAL)
    {
      HandleNormalKeys();
    }

    // 更新传感器数据
    UpdateSensorData();
    // 评估当前是否需要触发报警
    EvaluateAlarmFlags();

    // 根据当前工作模式执行相应的控制逻辑
    if (system_mode == SYSTEM_MODE_AUTO)
    {
      AutoControl_Process(); // 执行自动控制
    }
    else
    {
      ManualControl_Process(); // 执行手动控制
    }

    // 处理蜂鸣器报警
    Buzzer_Process();

    // 如果有待上传的数据，则发送状态帧
    if (upload_pending != 0U)
    {
      upload_pending = 0U;
      BuildAndSendStatusFrame();
    }

    // 根据当前模式显示相应界面
    if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL)
    {
      ThresholdSetting_Display(); // 显示阈值设置界面
    }
    else
    {
      DisplayCurrentPage(); // 显示正常监控界面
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
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3)
  {
    upload_pending = 1U;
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
