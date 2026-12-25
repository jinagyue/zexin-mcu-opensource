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
#include "OLED.h"              // OLED显示屏驱动头文件
#include "Key.h"               // 按键检测驱动头文件
#include "threshold_setting.h" // 阈值设置相关函数头文件
#include "INA226.h"            // INA226传感器驱动头文件
#include "DS18B20.h"           // DS18B20温度传感器驱动头文件
#include "Delay.h"             // 延时函数头文件
#include "gizwits_product.h"   // 机智云产品相关函数头文件
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
// 定义阈值配置索引枚举，用于区分不同的参数类型
typedef enum
{
  IDX_TEMP_LIMIT = 0, // 温度限制索引
  IDX_VOLTAGE_LIMIT,  // 电压限制索引
  IDX_CURRENT_LIMIT,  // 电流限制索引
  IDX_THRESHOLD_COUNT // 阈值总数
} ThresholdIndex_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define DISPLAY_PAGE_COUNT 3U           // 显示页面数量
#define SENSOR_REFRESH_MS 200U          // 传感器刷新周期（毫秒）
#define DISPLAY_REFRESH_MS 200U         // 显示刷新周期（毫秒）
#define INA226_DEBUG_PRINT_MS 1000U     // INA226原始寄存器打印周期（毫秒）
#define PV_VOLTAGE_COMPENSATION 0.9511f // 10.5138V 校正到约 10.000V
#define BUZZER_BLINK_MS 250U            // 蜂鸣器闪烁周期（毫秒）
#define PROVISION_FEEDBACK_MS 3000U     // 配网提示显示时长（毫秒）
#define INA226_EXPECTED_ID 0x2260U      // INA226预期设备ID
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
// 光伏系统测量值变量
static float pv_voltage_v = 0.0f;       // 光伏板电压（伏特）
static float pv_current_a = 0.0f;       // 光伏板电流（安培）
static float pv_power_w = 0.0f;         // 光伏板功率（瓦特）
static float site_temperature_c = 0.0f; // 现场温度（摄氏度）

// 控制输出状态变量
static uint8_t relay_state = 0;       // 继电器当前状态
static uint8_t buzzer_state = 0;      // 蜂鸣器当前状态
static uint8_t manual_relay_cmd = 1;  // 手动控制继电器命令
static uint8_t manual_buzzer_cmd = 0; // 手动控制蜂鸣器命令
static uint8_t display_page = 0;      // 当前显示页面

// 系统模式和报警状态变量
static PhotovoltaicMode_t system_mode = PV_MODE_AUTO;    // 系统运行模式（自动/手动）
static PhotovoltaicAlarm_t active_alarm = PV_ALARM_NONE; // 当前激活的报警类型

// 时间记录变量
static uint32_t last_sensor_tick = 0;                  // 上次传感器读取时间
static uint32_t last_display_tick = 0;                 // 上次显示更新时间
static uint32_t last_ina226_debug_tick = 0;            // 上次INA226原始寄存器打印时间
static uint32_t buzzer_toggle_tick = 0;                // 蜂鸣器切换时间
static uint8_t buzzer_blink_phase = 0;                 // 蜂鸣器闪烁阶段
static uint32_t provision_feedback_tick = 0;           // 最近一次配网触发时间
static uint8_t next_provision_mode = WIFI_SOFTAP_MODE; // 下次触发的配网模式
static uint8_t last_provision_mode = WIFI_SOFTAP_MODE; // 最近一次触发的配网模式
static int32_t last_provision_result = 0;              // 最近一次配网请求结果

// WiFi连接状态变量
uint8_t wifi_sta = 0;         // WiFi连接状态标志
uint16_t MyRTC_Time[6] = {0}; // RTC时间数组（年月日时分秒）

// 阈值配置数组及数量定义
ThresholdItemConfig threshold_config[] = {
    {"温度上限(C)", 60, -40, 125}, // 温度阈值：当前值60，范围-40到125
    {"电压上限(V)", 24, 0, 60},    // 电压阈值：本地配置单位为V
    {"电流上限(mA)", 50, 0, 200},  // 电流阈值：本地配置单位为mA
};
uint8_t threshold_count = sizeof(threshold_config) / sizeof(threshold_config[0]); // 阈值项数量
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
// 函数声明：控制继电器
static void Control_Relay(uint8_t state);
// 函数声明：控制蜂鸣器
static void Control_Buzzer(uint8_t state);
// 函数声明：获取电压限制值
static float GetVoltageLimit(void);
// 函数声明：获取电流限制值
static float GetCurrentLimit(void);
// 函数声明：获取温度限制值
static float GetTemperatureLimit(void);
// 函数声明：更新传感器数据
static void UpdateSensorData(void);
// 函数声明：评估报警状态
static void EvaluateAlarmState(void);
// 函数声明：应用输出状态
static void ApplyOutputState(void);
// 函数声明：刷新显示
static void RefreshDisplay(void);
// 函数声明：处理正常模式下的按键
static void HandleNormalModeKeys(void);
// 函数声明：触发机智云配网
static void TriggerProvisioning(void);
// 函数声明：处理阈值设置
static bool ProcessThresholdSetting(void);
// 函数声明：更新机智云数据点
static void UpdateGizwitsDataPoints(void);
// 函数声明：应用云端下发的数据点
static void ApplyCloudWritableData(void);
// 函数声明：按周期打印INA226原始寄存器信息
static void PrintINA226RawDebugIfDue(uint32_t now);
// 函数声明：获取报警名称
static const char *GetAlarmName(void);
// 函数声明：请求云端遥测
static void RequestCloudTelemetry(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
// 控制继电器函数，通过GPIO控制继电器开关
static void Control_Relay(uint8_t state)
{
  // 根据输入状态设置PA6引脚电平，控制继电器
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  // 更新继电器状态变量
  relay_state = state ? 1U : 0U;
}

// 控制蜂鸣器函数，通过GPIO控制蜂鸣器开关
static void Control_Buzzer(uint8_t state)
{
  // 根据输入状态设置PB7引脚电平，控制蜂鸣器（低电平有效）
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, state ? GPIO_PIN_RESET : GPIO_PIN_SET);
  // 更新蜂鸣器状态变量
  buzzer_state = state ? 1U : 0U;
}

// 获取电压限制值，从阈值设置中读取并转换单位
static float GetVoltageLimit(void)
{
  // 电压阈值本地已直接使用V存储
  return (float)ThresholdSetting_GetCurrentValue(IDX_VOLTAGE_LIMIT);
}

// 获取电流限制值，从阈值设置中读取并转换单位
static float GetCurrentLimit(void)
{
  // 电流阈值本地使用mA存储
  return (float)ThresholdSetting_GetCurrentValue(IDX_CURRENT_LIMIT);
}

// 获取温度限制值，从阈值设置中直接读取
static float GetTemperatureLimit(void)
{
  // 从阈值设置中获取温度限制值
  return (float)ThresholdSetting_GetCurrentValue(IDX_TEMP_LIMIT);
}

/**
 * @brief  读取INA226传感器数据（电流/电压/功率）
 */
void ReadINA226Data(void)
{
  Get_Vol(); // 获取电压
  Get_Cur(); // 获取电流
  Get_Pow(); // 获取功率
  // 获取电流值(A)
  pv_current_a = (float)CC.current_A + ((float)CC.current_mA / 1000);

  // 获取电压值(V)
  pv_voltage_v = (((float)CC.voltage_V + ((float)CC.voltage_mV / 100)) * PV_VOLTAGE_COMPENSATION);

  // 获取功率值(W)
  pv_power_w = ((float)CC.power_W + ((float)CC.power_mW / 100));
}

// 更新传感器数据，读取所有传感器数值并保存
static void UpdateSensorData(void)
{
  ReadINA226Data(); // 读取INA226传感器数据
  // 读取DS18B20温度传感器的温度值，失败时保留上一帧有效值
  (void)Ds18b20_ReadTemp(&site_temperature_c);
}

// 评估报警状态，根据传感器数据与阈值比较确定报警状态
static void EvaluateAlarmState(void)
{
  // 默认无报警
  active_alarm = PV_ALARM_NONE;

  // 如果现场温度超过温度阈值，设置过温报警
  if (site_temperature_c > GetTemperatureLimit())
  {
    active_alarm = PV_ALARM_OVER_TEMPERATURE;
    return;
  }

  // 如果光伏电压超过电压阈值，设置过压报警
  if (pv_voltage_v > GetVoltageLimit())
  {
    active_alarm = PV_ALARM_OVER_VOLTAGE;
    return;
  }

  // 如果光伏电流超过电流阈值，设置过流报警
  if ((pv_current_a * 1000.0f) > GetCurrentLimit())
  {
    active_alarm = PV_ALARM_OVER_CURRENT;
  }
}

// 应用输出状态，根据系统模式和报警状态决定继电器和蜂鸣器的状态
static void ApplyOutputState(void)
{
  // 获取当前系统时间
  uint32_t now = HAL_GetTick();
  // 目标继电器状态
  uint8_t target_relay = relay_state;
  // 目标蜂鸣器状态
  uint8_t target_buzzer = buzzer_state;

  // 如果系统处于自动模式
  if (system_mode == PV_MODE_AUTO)
  {
    // 在没有报警的情况下，继电器保持开启；有报警时关闭继电器
    target_relay = (active_alarm == PV_ALARM_NONE) ? 1U : 0U;

    // 如果没有报警
    if (active_alarm == PV_ALARM_NONE)
    {
      // 重置蜂鸣器闪烁相关变量
      buzzer_blink_phase = 0;
      buzzer_toggle_tick = 0;
      // 关闭蜂鸣器
      target_buzzer = 0U;
    }
    // 如果有报警
    else
    {
      // 检查是否需要切换蜂鸣器状态（达到闪烁周期）
      if ((buzzer_toggle_tick == 0U) || (now - buzzer_toggle_tick >= BUZZER_BLINK_MS))
      {
        // 更新蜂鸣器切换时间为当前时间
        buzzer_toggle_tick = now;
        // 切换蜂鸣器闪烁阶段
        buzzer_blink_phase ^= 1U;
      }
      // 设置蜂鸣器状态为当前闪烁阶段
      target_buzzer = buzzer_blink_phase;
    }
  }
  // 如果系统处于手动模式
  else
  {
    // 重置蜂鸣器闪烁相关变量
    buzzer_blink_phase = 0;
    buzzer_toggle_tick = 0;
    // 使用手动设置的继电器状态
    target_relay = manual_relay_cmd;
    // 使用手动设置的蜂鸣器状态
    target_buzzer = manual_buzzer_cmd;
  }

  // 如果目标继电器状态与当前状态不同，则更新继电器状态
  if (target_relay != relay_state)
  {
    Control_Relay(target_relay);
  }

  // 如果目标蜂鸣器状态与当前状态不同，则更新蜂鸣器状态
  if (target_buzzer != buzzer_state)
  {
    Control_Buzzer(target_buzzer);
  }
}

// 获取当前报警类型的名称字符串
static const char *GetAlarmName(void)
{
  // 根据当前报警类型返回相应的名称
  switch (active_alarm)
  {
  case PV_ALARM_OVER_VOLTAGE:
    return "OVER_V"; // 过压
  case PV_ALARM_OVER_CURRENT:
    return "OVER_I"; // 过流
  case PV_ALARM_OVER_TEMPERATURE:
    return "OVER_T"; // 过温
  case PV_ALARM_NONE:
  default:
    return "NORMAL"; // 正常
  }
}

// 触发机智云配网，并在 SoftAP / AirLink 间轮换
static void TriggerProvisioning(void)
{
  last_provision_mode = next_provision_mode;
  last_provision_result = gizwitsSetMode(last_provision_mode);
  provision_feedback_tick = HAL_GetTick();
  next_provision_mode = (last_provision_mode == WIFI_SOFTAP_MODE) ? WIFI_AIRLINK_MODE : WIFI_SOFTAP_MODE;
}

// 刷新OLED显示内容
static void RefreshDisplay(void)
{
  uint32_t now = HAL_GetTick();

  // 清空屏幕
  OLED_Clear();

  // 根据当前显示页面选择显示内容
  switch (display_page)
  {
  case 0:
    // 第一页：显示光伏监测基本参数
    OLED_Printf(0, 0, OLED_8X16, "PV Monitor");                                       // 标题
    OLED_Printf(0, 16, OLED_8X16, "V:%.2fV I:%.3fA", pv_voltage_v, pv_current_a);     // 电压和电流
    OLED_Printf(0, 32, OLED_8X16, "P:%.3fW T:%.1fC", pv_power_w, site_temperature_c); // 功率和温度
    if ((provision_feedback_tick != 0U) && ((now - provision_feedback_tick) < PROVISION_FEEDBACK_MS))
    {
      OLED_Printf(0, 48, OLED_8X16, "%s:%s",
                  last_provision_result == 0 ? "CFG" : "CFGERR",
                  last_provision_mode == WIFI_SOFTAP_MODE ? "SOFTAP" : "AIRLINK");
    }
    else
    {
      OLED_Printf(0, 48, OLED_8X16, "%s - %s",
                  system_mode == PV_MODE_AUTO ? "AUTO" : "MANUAL", // 系统模式
                  wifi_sta ? "NET WIFI" : "OFF WIFI");             // WiFi连接状态
    }
    break;

  case 1:
    // 第二页：显示限制值和状态信息
    OLED_Printf(0, 0, OLED_8X16, "Limit/State");                           // 标题
    OLED_Printf(0, 16, OLED_8X16, "Alm:%s", GetAlarmName());               // 当前报警状态
    OLED_Printf(0, 32, OLED_8X16, "Relay:%s", relay_state ? "ON" : "OFF"); // 继电器状态
    OLED_Printf(0, 48, OLED_8X16, "Buzz:%s", buzzer_state ? "ON" : "OFF"); // 蜂鸣器状态和报警状态
    break;

  case 2:
  default:
    // 第三页：显示手动控制说明
    OLED_Printf(0, 0, OLED_8X16, "Manual Ctrl");                                                          // 标题
    OLED_Printf(0, 16, OLED_8X16, "K4 Mode K3 Page");                                                     // 按键说明：K4切换模式，K3切换页面
    OLED_Printf(0, 32, OLED_8X16, "K2 Relay K1 Buzz");                                                    // 按键说明：K2控制继电器，K1控制蜂鸣器
    OLED_Printf(0, 48, OLED_8X16, "%s", system_mode == PV_MODE_MANUAL ? "Manual Ready" : "Auto Protect"); // 系统模式状态
    break;
  }

  // 更新OLED显示
  OLED_Update();
}

// 处理正常模式下的按键操作
static void HandleNormalModeKeys(void)
{
  bool state_changed = false;

  // 按下K3键：切换显示页面
  if (Key_Check(KEY_3, KEY_SINGLE))
  {
    display_page = (uint8_t)((display_page + 1U) % DISPLAY_PAGE_COUNT);
  }

  // 长按K2键：触发机智云配网，并在 SoftAP / AirLink 模式间切换
  if (Key_Check(KEY_2, KEY_LONG))
  {
    TriggerProvisioning();
  }

  // 按下K4键：切换系统模式（自动/手动）
  if (Key_Check(KEY_4, KEY_SINGLE))
  {
    // 如果当前是自动模式，切换到手动模式
    if (system_mode == PV_MODE_AUTO)
    {
      system_mode = PV_MODE_MANUAL;
      manual_relay_cmd = relay_state; // 记录当前继电器状态作为手动控制初始状态
      manual_buzzer_cmd = 0U;         // 手动模式下默认关闭蜂鸣器
    }
    // 如果当前是手动模式，切换回自动模式
    else
    {
      system_mode = PV_MODE_AUTO;
      manual_buzzer_cmd = 0U; // 自动模式下不使用手动蜂鸣器命令
    }

    state_changed = true;
    RequestCloudTelemetry(); // 请求立即上报云端数据
  }

  // 在手动模式下，按下K2键：切换继电器状态
  if ((system_mode == PV_MODE_MANUAL) && Key_Check(KEY_2, KEY_SINGLE))
  {
    manual_relay_cmd ^= 1U; // 取反继电器命令状态
    state_changed = true;
    RequestCloudTelemetry(); // 请求立即上报云端数据
  }

  // 在手动模式下，按下K1键：切换蜂鸣器状态
  if ((system_mode == PV_MODE_MANUAL) && Key_Check(KEY_1, KEY_SINGLE))
  {
    manual_buzzer_cmd ^= 1U; // 取反蜂鸣器命令状态
    state_changed = true;
    RequestCloudTelemetry(); // 请求立即上报云端数据
  }

  // 如果状态发生改变，应用新的输出状态
  if (state_changed)
  {
    ApplyOutputState();
  }
}

// 处理阈值设置流程
static bool ProcessThresholdSetting(void)
{
  // 处理阈值设置相关的按键操作
  ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);

  // 检查是否处于阈值设置模式
  if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL)
  {
    // 检查是否需要调整阈值
    int adjust_value = ThresholdSetting_NeedAdjust();
    if (adjust_value != 0)
    {
      // 获取当前正在设置的阈值索引
      uint8_t current_index = ThresholdSetting_GetCurrentIndex();
      // 获取当前阈值的值
      int current_value = ThresholdSetting_GetCurrentValue(current_index);
      // 根据调整值更新阈值
      ThresholdSetting_SetCurrentValue(current_index, current_value + adjust_value);
      RequestCloudTelemetry(); // 请求立即上报云端数据
    }

    // 显示阈值设置界面
    ThresholdSetting_Display();
    return true;
  }

  // 如果不在阈值设置模式，处理正常模式下的按键
  HandleNormalModeKeys();
  return false;
}

// 更新机智云数据点，同步本地数据到云端
static void UpdateGizwitsDataPoints(void)
{

  currentDataPoint.valuemode = (system_mode == PV_MODE_MANUAL) ? mode_VALUE1 : mode_VALUE0;
  currentDataPoint.valuevoltage = pv_voltage_v;
  currentDataPoint.valuecurrent = pv_current_a;
  currentDataPoint.valuepower = pv_power_w;
  currentDataPoint.valuetemperature = site_temperature_c;
  currentDataPoint.valuevoltage_limit = GetVoltageLimit();
  currentDataPoint.valuecurrent_limit = GetCurrentLimit();
  currentDataPoint.valuetemp_limit = GetTemperatureLimit();
}

// 请求云端遥测数据发送
static void RequestCloudTelemetry(void)
{
  UpdateGizwitsDataPoints();
}

// 按固定周期打印INA226原始寄存器和换算值，便于定位测量异常
static void PrintINA226RawDebugIfDue(uint32_t now)
{
  if ((last_ina226_debug_tick == 0U) || ((now - last_ina226_debug_tick) >= INA226_DEBUG_PRINT_MS))
  {
    last_ina226_debug_tick = now;
    INA226_PrintRawData(WRITE_ADDR);
  }
}

// 将机智云写入的可写数据点同步到本地控制逻辑
static void ApplyCloudWritableData(void)
{
  PhotovoltaicMode_t target_mode;
  int target_voltage_limit;
  int target_current_limit_ma;
  int target_temp_limit;
  bool threshold_changed = false;
  bool state_changed = false;

  target_mode = (currentDataPoint.valuemode == mode_VALUE1) ? PV_MODE_MANUAL : PV_MODE_AUTO;
  if (target_mode != system_mode)
  {
    system_mode = target_mode;
    if (system_mode == PV_MODE_MANUAL)
    {
      manual_relay_cmd = relay_state;
      manual_buzzer_cmd = buzzer_state;
    }
    else
    {
      manual_buzzer_cmd = 0U;
    }
    state_changed = true;
  }

  target_voltage_limit = (int)(currentDataPoint.valuevoltage_limit + 0.5f);
  if (target_voltage_limit != ThresholdSetting_GetCurrentValue(IDX_VOLTAGE_LIMIT))
  {
    ThresholdSetting_SetCurrentValue(IDX_VOLTAGE_LIMIT, target_voltage_limit);
    threshold_changed = true;
  }

  target_current_limit_ma = (int)(currentDataPoint.valuecurrent_limit + 0.5f);
  if (target_current_limit_ma != ThresholdSetting_GetCurrentValue(IDX_CURRENT_LIMIT))
  {
    ThresholdSetting_SetCurrentValue(IDX_CURRENT_LIMIT, target_current_limit_ma);
    threshold_changed = true;
  }

  target_temp_limit = (int)(currentDataPoint.valuetemp_limit + 0.5f);
  if (target_temp_limit != ThresholdSetting_GetCurrentValue(IDX_TEMP_LIMIT))
  {
    ThresholdSetting_SetCurrentValue(IDX_TEMP_LIMIT, target_temp_limit);
    threshold_changed = true;
  }

  if (threshold_changed)
  {
    ThresholdSetting_SaveToFlash();
    state_changed = true;
  }

  if (state_changed)
  {
    EvaluateAlarmState();
    ApplyOutputState();
    RequestCloudTelemetry();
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
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM1_Init();
  /* USER CODE BEGIN 2 */
  // 初始化OLED显示屏
  OLED_Init();
  // 初始化DS18B20的GPIO
  DQ_GPIO_Init();
  // 初始化INA226传感器
  INA226_Init();
  // 初始化机智云
  gizwitsInit();
  // 使用TIM2为机智云提供1ms节拍
  timerInit();
  // 初始化机智云数据点和串口接收
  userInit();
  uartInit();

  // 初始化阈值设置模块
  ThresholdSetting_Init(threshold_config, threshold_count);

  // 初始化控制状态：关闭蜂鸣器，打开继电器
  Control_Buzzer(0);
  Control_Relay(1);

  // 显示初始化信息
  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "PV Monitor");
  OLED_Printf(0, 16, OLED_8X16, "System Init...");

  // 检查INA226设备ID是否正确
  if (INA226_Get_ID(WRITE_ADDR) != INA226_EXPECTED_ID)
  {
    OLED_Printf(0, 32, OLED_8X16, "INA226 Check!"); // 如果ID不匹配，显示错误信息
    Control_Relay(0);                               // 并关闭继电器
  }
  else
  {
    OLED_Printf(0, 32, OLED_8X16, "INA226 Ready"); // 如果ID匹配，显示就绪信息
  }
  OLED_Update();

  // 延时300ms后请求云端遥测
  HAL_Delay(300);
  RequestCloudTelemetry();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    uint32_t now = HAL_GetTick(); // 获取当前系统时间
    bool in_threshold_setting;    // 是否在阈值设置模式

    // 如果达到传感器刷新周期
    if ((now - last_sensor_tick) >= SENSOR_REFRESH_MS)
    {
      last_sensor_tick = now; // 更新上次传感器读取时间
      UpdateSensorData();     // 更新传感器数据
      PrintINA226RawDebugIfDue(now);
      EvaluateAlarmState();      // 评估报警状态
      ApplyOutputState();        // 应用输出状态
      UpdateGizwitsDataPoints(); // 更新机智云数据点
      RequestCloudTelemetry();   // 请求云端遥测
    }

    // 处理机智云主循环
    gizwitsHandle(&currentDataPoint);
    // 应用机智云下发的可写数据点
    ApplyCloudWritableData();

    // 处理阈值设置或按键操作
    in_threshold_setting = ProcessThresholdSetting();

    // 如果不在阈值设置模式，且达到显示刷新周期
    if (!in_threshold_setting && ((now - last_display_tick) >= DISPLAY_REFRESH_MS))
    {
      last_display_tick = now; // 更新上次显示时间
      RefreshDisplay();        // 刷新显示
    }

    // 如果有待上报的云端数据，且达到上报周期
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
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq(); // 禁用中断
  while (1)        // 无限循环等待调试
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
