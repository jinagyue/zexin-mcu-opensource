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
#include "math.h"
#include "OLED.h"
#include "Key.h"
#include "threshold_setting.h"

// ===== 基于无线传感网络的仓储环境智能监测系统 =====
#include "Serial.h"
#include "DHT11.h"
#include <stdbool.h>
#include <string.h>
#include "Delay.h"

// ===== 仓储监测阈值默认值 =====
#define TEMP_HIGH_DEFAULT 40        // 温度上限阈值(℃)，高于此值开启风扇散热
#define TEMP_LOW_DEFAULT 10         // 温度下限阈值(℃)，低于此值开启加热
#define HUMI_HIGH_DEFAULT 80        // 湿度上限阈值(%)，高于此值开启风扇除湿
#define HUMI_LOW_DEFAULT 30         // 湿度下限阈值(%)，低于此值开启加湿器
#define SMOKE_THRESHOLD_DEFAULT 300 // MQ2烟雾浓度阈值(PPM)，高于此值报警+通风

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
// ===== 串口JSON数据缓冲 =====
char json_buffer[512];

// ===== ADC采集缓冲 =====
uint32_t ADC_Vlue[1]; // ADC DMA缓冲区：[0]=PB1 MQ2烟雾传感器(CH9)
// ===== WIFI连接标识 =====
uint8_t wifi_flag;
// ===== 传感器数据 =====
float temperature = 0.0f;   // DHT11温度(℃)
float humidity = 0.0f;      // DHT11湿度(%)
float mq2_smoke = 0.0f;     // MQ2烟雾浓度(PPM)
uint8_t flame_detected = 0; // 火焰传感器检测: 0=无火 1=有火 (PB6, 低电平有效)

// ===== 执行器状态 =====
uint8_t heater_state = 0;     // 加热片: 0关 1开 (PA6)
uint8_t fan_state = 0;        // 风扇:   0关 1开 (PA7)
uint8_t humidifier_state = 0; // 加湿器: 0关 1开 (PB0)
uint8_t buzzer_state = 0;     // 蜂鸣器: 0关 1开 (PB7)

// ===== 系统模式 =====
WarehouseMode_t system_mode = WH_MODE_AUTO; // 自动/手动模式
AlarmType_t active_alarm = ALARM_NONE;      // 当前报警类型

// ===== 蜂鸣器间歇报警 =====
static uint32_t buzzer_toggle_tick = 0;

// ===== OLED显示页面 =====
uint8_t display_page = 0;
#define DISPLAY_PAGE_COUNT 3 // 0:温湿度&烟雾 1:报警状态 2:执行器状态

// ===== 阈值项索引枚举 =====
typedef enum
{
  IDX_TEMP_HIGH = 0, // 温度上限阈值(℃)
  IDX_TEMP_LOW,      // 温度下限阈值(℃)
  IDX_HUMI_HIGH,     // 湿度上限阈值(%)
  IDX_HUMI_LOW,      // 湿度下限阈值(%)
  IDX_SMOKE,         // 烟雾浓度阈值(PPM)
  IDX_COUNT          // 阈值项数量
} ThresholdIndex;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

// ================== 执行器控制函数 ==================

/**
 * @brief  控制加热片 (PA6, 高电平开启)
 */
void Control_Heater(uint8_t state)
{
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  heater_state = state;
}

/**
 * @brief  控制风扇 (PA7, 高电平开启)
 */
void Control_Fan(uint8_t state)
{
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  fan_state = state;
}

/**
 * @brief  控制加湿器 (PB0, 高电平开启)
 */
void Control_Humidifier(uint8_t state)
{
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  humidifier_state = state;
}

/**
 * @brief  控制蜂鸣器 (PB7, 低电平触发有源蜂鸣器)
 */
void Control_Buzzer(uint8_t state)
{
  if (state)
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET);
    buzzer_state = 1;
  }
  else
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET);
    buzzer_state = 0;
  }
}

// ================== 传感器读取函数 ==================

/**
 * @brief  检测火焰传感器 (PB6)
 * @return 1=检测到火焰, 0=无火焰
 * @note   火焰传感器检测到火焰时输出低电平
 */
uint8_t FlameSensor_Detect(void)
{
  return (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5) == GPIO_PIN_RESET) ? 1 : 0;
}

/**
 * @brief  读取MQ2烟雾传感器PPM (PB1, ADC_CH9)
 * @return 烟雾浓度PPM估算值
 */
float MQ2_GetPPM(void)
{
  float adc_value = (float)ADC_Vlue[0];
  float voltage = adc_value * 3.3f / 4096.0f;
  float RS = (3.3f - voltage) / (voltage + 0.001f) * 10.0f; // 10K负载电阻
  float R0 = 9.8f;                                          // MQ2洁净空气中的基准电阻值
  float ratio = RS / R0;
  float ppm = 613.9f * pow(ratio, -2.074f); // MQ2烟雾PPM估算公式
  if (ppm < 0)
    ppm = 0;
  if (ppm > 9999)
    ppm = 9999;
  return ppm;
}

// ================== 自动控制逻辑 ==================

/**
 * @brief  仓储环境自动控制逻辑
 *
 * 1. 温度低于下限 → 开启加热
 * 2. 温度高于上限 → 开启风扇散热
 * 3. 湿度高于上限 → 开启风扇除湿
 * 4. 湿度低于下限 → 开启加湿器
 * 5. MQ2烟雾浓度超阈值 → 报警+开启风扇通风
 * 6. 火焰检测 → 最高优先级报警
 */
void AutoControl_Process(void)
{
  int temp_high = ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH);
  int temp_low = ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW);
  int humi_high = ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH);
  int humi_low = ThresholdSetting_GetCurrentValue(IDX_HUMI_LOW);
  int smoke_th = ThresholdSetting_GetCurrentValue(IDX_SMOKE);

  bool need_heat = false;
  bool need_fan = false;
  bool need_humidifier = false;
  active_alarm = ALARM_NONE;

  // 温度低于下限 → 加热
  if (temperature < (float)temp_low)
  {
    need_heat = true;
    active_alarm = ALARM_LOW_TEMP;
  }

  // 温度高于上限 → 风扇散热
  if (temperature > (float)temp_high)
  {
    need_fan = true;
    active_alarm = ALARM_HIGH_TEMP;
  }

  // 湿度高于上限 → 风扇除湿
  if (humidity > (float)humi_high)
  {
    need_fan = true;
    active_alarm = ALARM_HIGH_HUMI;
  }

  // 湿度低于下限 → 加湿
  if (humidity < (float)humi_low)
  {
    need_humidifier = true;
    active_alarm = ALARM_LOW_HUMI;
  }

  // MQ2烟雾浓度超阈值 → 通风 + 报警
  if (mq2_smoke > (float)smoke_th)
  {
    need_fan = true;
    active_alarm = ALARM_SMOKE;
  }

  // 火焰检测 → 最高优先级报警
  if (flame_detected)
  {
    active_alarm = ALARM_FIRE;
  }

  Control_Heater(need_heat ? 1 : 0);
  Control_Fan(need_fan ? 1 : 0);
  Control_Humidifier(need_humidifier ? 1 : 0);
}

// ================== 传感器数据更新 ==================

/**
 * @brief  更新所有传感器数据
 */
static void UpdateSensorData(void)
{
  DHT11_Read(&temperature, &humidity);
  mq2_smoke = MQ2_GetPPM();
  flame_detected = FlameSensor_Detect();
}

// ================== OLED显示页面 ==================

/**
 * @brief  OLED显示 - 温湿度&烟雾页面
 */
static void DisplayPage_TempHumi(void)
{
  OLED_Printf(0, 0, OLED_8X16, "=Warehouse Mon=");
  OLED_Printf(0, 16, OLED_8X16, "T:%.1fC H:%.1f%%", temperature, humidity);
  OLED_Printf(0, 32, OLED_8X16, "Smoke:%.0fPPM", mq2_smoke);
  OLED_Printf(0, 48, OLED_8X16, "Mode:%s", system_mode == WH_MODE_AUTO ? "AUTO" : "MANUAL");
}

/**
 * @brief  OLED显示 - 报警状态页面
 */
static void DisplayPage_AlarmStatus(void)
{
  OLED_Printf(0, 0, OLED_8X16, "Fire:%s", flame_detected ? "YES!" : "No");
  OLED_Printf(0, 16, OLED_8X16, "Smoke:%.0fPPM", mq2_smoke);
  OLED_Printf(0, 32, OLED_8X16, "T:%.1fC H:%.1f%%", temperature, humidity);
  switch (active_alarm)
  {
  case ALARM_NONE:
    OLED_Printf(0, 48, OLED_8X16, "Status:Normal");
    break;
  case ALARM_HIGH_TEMP:
    OLED_Printf(0, 48, OLED_8X16, "ALM:HighTemp!");
    break;
  case ALARM_LOW_TEMP:
    OLED_Printf(0, 48, OLED_8X16, "ALM:LowTemp!");
    break;
  case ALARM_HIGH_HUMI:
    OLED_Printf(0, 48, OLED_8X16, "ALM:HighHumi!");
    break;
  case ALARM_LOW_HUMI:
    OLED_Printf(0, 48, OLED_8X16, "ALM:LowHumi!");
    break;
  case ALARM_SMOKE:
    OLED_Printf(0, 48, OLED_8X16, "ALM:Smoke!");
    break;
  case ALARM_FIRE:
    OLED_Printf(0, 48, OLED_8X16, "ALM:FIRE!!!");
    break;
  }
}

/**
 * @brief  OLED显示 - 执行器状态页面
 */
static void DisplayPage_Actuator(void)
{
  OLED_Printf(0, 0, OLED_8X16, "=Actuator=");
  OLED_Printf(0, 16, OLED_8X16, "Heat:%s Fan:%s",
              heater_state ? "ON" : "OFF",
              fan_state ? "ON" : "OFF");
  OLED_Printf(0, 32, OLED_8X16, "Humid:%s",
              humidifier_state ? "ON" : "OFF");
  OLED_Printf(0, 48, OLED_8X16, "Buzzer:%s",
              buzzer_state ? "ON" : "OFF");
}

// ================== 远程控制接口 ==================

/**
 * @brief  解析WiFi模块(串口2)下发的JSON指令
 *
 * 设备控制:
 *   {"heater":1,"fan":0,"humidifier":1,"buzzer":0,"mode":"auto"}
 *
 * 阈值设置:
 *   {"temp_high":40,"temp_low":10,"humi_high":80,"humi_low":30,"smoke_th":300}
 */
static void RemoteCommand_Parse(const char *data, uint16_t len)
{
  if (strncmp((char *)data, "WIFI=", 5) == 0)
  {
    // 2. 检查等号后面是否为'1'（索引5的位置）
    // 同时确保字符串有效（避免越界）
    if (data[5] == '1')
    {
      wifi_flag = 1; // 解析到WIFI=1
    }
    else if (data[5] == '0')
    {
      wifi_flag = 0;
    }
  }
  const char *json_start = strchr(data, '{');
  if (json_start == NULL)
    return;

  int ival;

  // ===== 模式切换 =====
  const char *p = strstr(json_start, "\"mode\"");
  if (p)
  {
    if (strstr(p, "\"auto\""))
    {
      system_mode = WH_MODE_AUTO;
    }
    else if (strstr(p, "\"manual\""))
    {
      system_mode = WH_MODE_MANUAL;
    }
  }

  // ===== 手动控制指令（仅手动模式有效） =====
  p = strstr(json_start, "\"heater\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
    {
      if (system_mode == WH_MODE_MANUAL)
        Control_Heater(ival ? 1 : 0);
    }
  }

  p = strstr(json_start, "\"fan\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
    {
      if (system_mode == WH_MODE_MANUAL)
        Control_Fan(ival ? 1 : 0);
    }
  }

  p = strstr(json_start, "\"humidifier\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
    {
      if (system_mode == WH_MODE_MANUAL)
        Control_Humidifier(ival ? 1 : 0);
    }
  }

  // ===== 远程阈值设置 =====
  p = strstr(json_start, "\"temp_high\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_TEMP_HIGH, ival);
  }

  p = strstr(json_start, "\"temp_low\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_TEMP_LOW, ival);
  }

  p = strstr(json_start, "\"humi_high\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_HUMI_HIGH, ival);
  }

  p = strstr(json_start, "\"humi_low\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_HUMI_LOW, ival);
  }

  p = strstr(json_start, "\"smoke_th\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_SMOKE, ival);
  }
}

// ================== 仓储监测主逻辑 ==================

/**
 * @brief  仓储环境监测主循环逻辑
 */
void Warehouse_Process(void)
{
  UpdateSensorData();

  if (system_mode == WH_MODE_AUTO)
  {
    AutoControl_Process();
  }

  // 报警蜂鸣器控制（火灾/烟雾加速报警200ms，其他500ms间隔）
  if (active_alarm != ALARM_NONE)
  {
    uint32_t now = HAL_GetTick();
    uint32_t interval = (active_alarm == ALARM_FIRE || active_alarm == ALARM_SMOKE) ? 200 : 500;
    if (now - buzzer_toggle_tick >= interval)
    {
      buzzer_toggle_tick = now;
      if (buzzer_state)
        Control_Buzzer(0);
      else
        Control_Buzzer(1);
    }
  }
  else
  {
    Control_Buzzer(0);
    buzzer_toggle_tick = 0;
  }

  // OLED显示
  OLED_Clear();
  switch (display_page)
  {
  case 0:
    DisplayPage_TempHumi();
	if (wifi_flag)
  {
    OLED_Printf(90, 48, OLED_8X16, "WIFI");
  }
    break;
  case 1:
    DisplayPage_AlarmStatus();
    break;
  case 2:
    DisplayPage_Actuator();
    break;
  default:
    DisplayPage_TempHumi();
    break;
  }
  
  OLED_Update();
}

// ================== 阈值配置 ==================
/**
 * @brief 定义系统中可配置的阈值项
 */
ThresholdItemConfig threshold_config[] = {
    {"温度上限(C)", TEMP_HIGH_DEFAULT, 0, 60},
    {"温度下限(C)", TEMP_LOW_DEFAULT, 0, 60},
    {"湿度上限(%)", HUMI_HIGH_DEFAULT, 0, 100},
    {"湿度下限(%)", HUMI_LOW_DEFAULT, 0, 100},
    {"烟雾阈值PPM", SMOKE_THRESHOLD_DEFAULT, 0, 2000},
};
uint8_t threshold_count = sizeof(threshold_config) / sizeof(ThresholdItemConfig);

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void)
{

  /* USER CODE BEGIN 1 */
  // 用户自定义初始化代码
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */
  // 用户自定义初始化代码
  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  // 用户自定义系统初始化代码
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
  MX_TIM1_Init();
  /* USER CODE BEGIN 2 */

  OLED_Init();

  // 启动ADC DMA连续采集（1通道：MQ2烟雾 PB1 CH9）
  HAL_ADC_Start_DMA(&hadc1, ADC_Vlue, 1);

  // 启动定时器3中断（用于周期性数据上传到WiFi）
  HAL_TIM_Base_Start_IT(&htim3);

  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "Warehouse Mon");
  OLED_Printf(0, 16, OLED_8X16, "System Init..");
  OLED_Update();

  // 初始化所有执行器关闭
  Control_Heater(0);
  Control_Fan(0);
  Control_Humidifier(0);
  Control_Buzzer(0);

  Serial_Init();

  // 初始化阈值设置模块（自动从Flash加载保存的阈值，若无有效数据则用默认值）
  ThresholdSetting_Init(threshold_config, threshold_count);

  HAL_Delay(500);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // ===== 处理WiFi远程控制指令（UART2） =====
    if (Uart2.RxFlag == 1)
    {
      Uart2.RxFlag = 0;
      RemoteCommand_Parse((const char *)Uart2.RxBuf, Uart2.RxLen);
      Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxLen);
    }

    // ===== 处理阈值设置按键 =====
    ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);

    if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL)
    {
      // --- 阈值设置模式 ---
      int adjust_value = ThresholdSetting_NeedAdjust();
      if (adjust_value != 0)
      {
        uint8_t current_index = ThresholdSetting_GetCurrentIndex();
        int current_value = ThresholdSetting_GetCurrentValue(current_index);
        current_value += adjust_value;
        ThresholdSetting_SetCurrentValue(current_index, current_value);
      }
      ThresholdSetting_Display();
    }
    else
    {
      // --- 正常监控模式 ---

      // KEY3短按：切换OLED显示页面
      if (Key_Check(KEY_3, KEY_SINGLE))
      {
        display_page = (display_page + 1) % DISPLAY_PAGE_COUNT;
      }

      // KEY2短按：手动模式下依次切换执行器开关
      // 顺序：加热片 → 风扇 → 加湿器
      if (Key_Check(KEY_2, KEY_SINGLE))
      {
        if (system_mode == WH_MODE_MANUAL)
        {
          static uint8_t manual_toggle_idx = 0;
          switch (manual_toggle_idx)
          {
          case 0: // 切换加热片
            Control_Heater(heater_state ? 0 : 1);
            break;
          case 1: // 切换风扇
            Control_Fan(fan_state ? 0 : 1);
            break;
          case 2: // 切换加湿器
            Control_Humidifier(humidifier_state ? 0 : 1);
            break;
          }
          manual_toggle_idx = (manual_toggle_idx + 1) % 3;
        }
      }

      // KEY4短按：切换自动/手动模式
      if (Key_Check(KEY_4, KEY_SINGLE))
      {
        if (system_mode == WH_MODE_AUTO)
          system_mode = WH_MODE_MANUAL;
        else
          system_mode = WH_MODE_AUTO;
        Control_Buzzer(1);
        HAL_Delay(100);
        Control_Buzzer(0);
        HAL_Delay(100);
        Control_Buzzer(1);
        HAL_Delay(100);
        Control_Buzzer(0);
      }

      // 执行仓储环境监测主逻辑
      Warehouse_Process();
    }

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
 * @brief  定时器中断回调 - 周期性上传传感器数据（JSON格式通过WiFi串口2）
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3)
  {
    int len = snprintf(json_buffer, sizeof(json_buffer),
                       "{"
                       "\"temperature\":%.1f,"
                       "\"humidity\":%.1f,"
                       "\"mq2_smoke\":%.1f,"
                       "\"flame\":%d,"
                       "\"heater\":%d,"
                       "\"fan\":%d,"
                       "\"humidifier\":%d,"
                       "\"mode\":\"%s\""
                       "}",
                       temperature, humidity,
                       mq2_smoke,
                       flame_detected,
                       heater_state, fan_state,
                       humidifier_state,
                       system_mode == WH_MODE_AUTO ? "auto" : "manual");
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
  /* User can add his own implementation to report the HAL error return state */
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
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
