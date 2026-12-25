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

// ===== 基于STM32的工厂车间环境安全监测系统 =====
#include "Serial.h"
#include "DHT11.h"
#include "BHT1750.h"
#include <stdbool.h>
#include <string.h>
#include "Delay.h"

// ===== 车间监测阈值默认值 =====
#define TEMP_HIGH_DEFAULT 40      // 温度上限阈值(℃)，超限开启风扇通风
#define HUMI_HIGH_DEFAULT 80      // 湿度上限阈值(%)，超限开启风扇通风
#define LIGHT_LOW_DEFAULT 100     // 光照下限阈值(lux)，低于此值自动补光
#define GAS_THRESHOLD_DEFAULT 300 // MQ135有害气体阈值(PPM)，超限声光报警

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
// ===== 串口JSON数据缓冲 =====
char json_buffer[512];

// ===== ADC采集缓冲 =====
uint32_t ADC_Vlue[1]; // ADC DMA缓冲区：[0]=PA6 MQ135有害气体传感器(CH6)
// ===== WIFI连接标识 =====
uint8_t wifi_flag;
// ===== 传感器数据 =====
float temperature = 0.0f;     // DHT11温度(℃)
float humidity = 0.0f;        // DHT11湿度(%)
float light_intensity = 0.0f; // BH1750光照强度(lux)
float gas_ppm = 0.0f;         // MQ135有害气体浓度(PPM)

// ===== 执行器状态 =====
uint8_t fan_state = 0;       // 风扇:   0关 1开 (PA7)
uint8_t buzzer_state = 0;    // 蜂鸣器: 0关 1开 (PB7)
uint8_t led_state = 0;       // 补光灯: 0关 1开 (PA8 PWM + PB6 使能)
uint16_t led_brightness = 0; // 补光灯PWM亮度 (0-999)

// ===== 系统模式 =====
WorkshopMode_t system_mode = WS_MODE_AUTO; // 自动/手动模式
AlarmType_t active_alarm = ALARM_NONE;     // 当前报警类型

// ===== 蜂鸣器间歇报警 =====
static uint32_t buzzer_toggle_tick = 0;

// ===== OLED显示页面 =====
uint8_t display_page = 0;
#define DISPLAY_PAGE_COUNT 3 // 0:环境数据 1:状态&报警 2:阈值显示

// ===== 阈值项索引枚举 =====
typedef enum
{
  IDX_TEMP_HIGH = 0, // 温度上限阈值(℃)
  IDX_HUMI_HIGH,     // 湿度上限阈值(%)
  IDX_LIGHT_LOW,     // 光照下限阈值(lux)
  IDX_GAS,           // 有害气体阈值(PPM)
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
 * @brief  控制风扇 (PA7, 高电平开启)
 */
void Control_Fan(uint8_t state)
{
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  fan_state = state;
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

/**
 * @brief  控制补光灯使能 (PB6, 高电平开启)
 */
void Control_LED(uint8_t state)
{
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  led_state = state;
}

/**
 * @brief  设置补光灯PWM亮度 (PA8, TIM1_CH1)
 * @param  duty: 0-999 (0%~100%)
 */
void Set_LED_Brightness(uint16_t duty)
{
  if (duty > 999)
    duty = 999;
  led_brightness = duty;
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, duty);
  led_state = (duty > 0) ? 1 : 0;
  Control_LED(led_state);
}

// ================== 传感器读取函数 ==================

/**
 * @brief  读取MQ135有害气体传感器PPM (PA6, ADC_CH6)
 * @return 有害气体浓度PPM估算值
 */
float MQ135_GetPPM(void)
{

  float tempData = 0;
  for (uint8_t i = 0; i < 20; i++)
  {
    tempData += ADC_Vlue[0];
    HAL_Delay(1);
  }
  tempData /= 20;
  float Vol = (tempData * 5 / 4096);
  float RS = (5 - Vol) / (Vol * 0.5);
  float R0 = 6.64;
  float ppm = pow(11.5428 * R0 / RS, 0.6549f);
  return ppm;
}

// ================== 自动控制逻辑 ==================

/**
 * @brief  工厂车间环境自动控制逻辑
 *
 * 1. 温度超过上限 → 开启风扇通风降温
 * 2. 湿度超过上限 → 开启风扇通风除湿
 * 3. 光照低于下限 → 自动调节补光灯亮度（PWM智能补光）
 * 4. MQ135有害气体浓度超阈值 → 声光报警（蜂鸣器）
 */
void AutoControl_Process(void)
{
  int temp_high = ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH);
  int humi_high = ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH);
  int light_low = ThresholdSetting_GetCurrentValue(IDX_LIGHT_LOW);
  int gas_th = ThresholdSetting_GetCurrentValue(IDX_GAS);

  bool need_fan = false;
  active_alarm = ALARM_NONE;

  // 温度超过上限 → 风扇通风
  if (temperature > (float)temp_high)
  {
    need_fan = true;
    active_alarm = ALARM_HIGH_TEMP;
  }

  // 湿度超过上限 → 风扇通风
  if (humidity > (float)humi_high)
  {
    need_fan = true;
    active_alarm = ALARM_HIGH_HUMI;
  }

  // MQ135有害气体浓度超阈值 → 声光报警
  if (gas_ppm > (float)gas_th)
  {
    active_alarm = ALARM_GAS;
  }

  Control_Fan(need_fan ? 1 : 0);

  // 光照智能补光：光照低于阈值时，亮度与光照成反比
  if (light_intensity < (float)light_low)
  {
    uint16_t brightness;
    if (light_intensity <= 0.0f)
    {
      brightness = 999; // 最大亮度
    }
    else
    {
      brightness = (uint16_t)((1.0f - light_intensity / (float)light_low) * 999.0f);
    }
    if (brightness > 999)
      brightness = 999;
    if (brightness < 50)
      brightness = 50; // 最低亮度保护
    Set_LED_Brightness(brightness);
  }
  else
  {
    Set_LED_Brightness(0); // 光照充足，关闭补光灯
  }
}

// ================== 传感器数据更新 ==================

/**
 * @brief  更新所有传感器数据
 */
static void UpdateSensorData(void)
{
  DHT11_Read(&temperature, &humidity);
  light_intensity = LIght_Intensity();
  gas_ppm = MQ135_GetPPM();
}

// ================== OLED显示页面 ==================

/**
 * @brief  OLED显示 - 环境数据页面（温湿度/光照/气体）
 */
static void DisplayPage_EnvData(void)
{
  OLED_Printf(0, 0, OLED_8X16, "=Workshop Mon=");
  OLED_Printf(0, 16, OLED_8X16, "T:%.1fC H:%.1f%%", temperature, humidity);
  OLED_Printf(0, 32, OLED_8X16, "Lux:%.0f", light_intensity);
  OLED_Printf(0, 48, OLED_8X16, "Gas:%.0fPPM", gas_ppm);
}

/**
 * @brief  OLED显示 - 设备状态&报警页面
 */
static void DisplayPage_Status(void)
{
  OLED_Printf(0, 0, OLED_8X16, "Mode:%s", system_mode == WS_MODE_AUTO ? "AUTO" : "MANUAL");
  OLED_Printf(0, 16, OLED_8X16, "Fan:%s LED:%s",
              fan_state ? "ON" : "OFF",
              led_state ? "ON" : "OFF");
  OLED_Printf(0, 32, OLED_8X16, "LED Bri:%d%%", (int)(led_brightness * 100 / 999));
  switch (active_alarm)
  {
  case ALARM_NONE:
    OLED_Printf(0, 48, OLED_8X16, "Status:Normal");
    break;
  case ALARM_HIGH_TEMP:
    OLED_Printf(0, 48, OLED_8X16, "ALM:HighTemp!");
    break;
  case ALARM_HIGH_HUMI:
    OLED_Printf(0, 48, OLED_8X16, "ALM:HighHumi!");
    break;
  case ALARM_GAS:
    OLED_Printf(0, 48, OLED_8X16, "ALM:GAS!!!");
    break;
  }
}

/**
 * @brief  OLED显示 - 阈值显示页面
 */
static void DisplayPage_Threshold(void)
{
  OLED_Printf(0, 0, OLED_8X16, "=Thresholds=");
  OLED_Printf(0, 16, OLED_8X16, "TempH:%dC",
              ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH));
  OLED_Printf(0, 32, OLED_8X16, "HumiH:%d%% L:%d",
              ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH),
              ThresholdSetting_GetCurrentValue(IDX_LIGHT_LOW));
  OLED_Printf(0, 48, OLED_8X16, "Gas:%dPPM",
              ThresholdSetting_GetCurrentValue(IDX_GAS));
}

// ================== 远程控制接口 ==================

/**
 * @brief  解析WiFi模块(串口2)下发的JSON指令
 *
 * 设备控制:
 *   {"fan":1,"led":500,"mode":"auto"}
 *
 * 阈值设置:
 *   {"temp_high":40,"humi_high":80,"light_low":100,"gas_th":300}
 */
static void RemoteCommand_Parse(const char *data, uint16_t len)
{
  if (strncmp((char *)data, "WIFI=", 5) == 0)
  {
    if (data[5] == '1')
    {
      wifi_flag = 1;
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
      system_mode = WS_MODE_AUTO;
    }
    else if (strstr(p, "\"manual\""))
    {
      system_mode = WS_MODE_MANUAL;
    }
  }

  // ===== 手动控制指令（仅手动模式有效） =====
  p = strstr(json_start, "\"fan\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
    {
      if (system_mode == WS_MODE_MANUAL)
        Control_Fan(ival ? 1 : 0);
    }
  }

  p = strstr(json_start, "\"led\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
    {
      if (system_mode == WS_MODE_MANUAL)
        Set_LED_Brightness((uint16_t)ival);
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

  p = strstr(json_start, "\"humi_high\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_HUMI_HIGH, ival);
  }

  p = strstr(json_start, "\"light_low\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_LIGHT_LOW, ival);
  }

  p = strstr(json_start, "\"gas_th\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_GAS, ival);
  }
}

// ================== 车间监测主逻辑 ==================

/**
 * @brief  工厂车间环境监测主循环逻辑
 */
void Workshop_Process(void)
{
  UpdateSensorData();

  if (system_mode == WS_MODE_AUTO)
  {
    AutoControl_Process();
  }

  // 报警蜂鸣器控制（有害气体超标快速报警200ms，温湿度超限500ms间隔）
  if (active_alarm == ALARM_GAS)
  {
    uint32_t now = HAL_GetTick();
    if (now - buzzer_toggle_tick >= 200)
    {
      buzzer_toggle_tick = now;
      if (buzzer_state)
        Control_Buzzer(0);
      else
        Control_Buzzer(1);
    }
  }
  else if (active_alarm != ALARM_NONE)
  {
    uint32_t now = HAL_GetTick();
    if (now - buzzer_toggle_tick >= 500)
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
    DisplayPage_EnvData();
    if (wifi_flag)
    {
      OLED_Printf(90, 48, OLED_8X16, "WIFI");
    }
    break;
  case 1:
    DisplayPage_Status();
    break;
  case 2:
    DisplayPage_Threshold();
    break;
  default:
    DisplayPage_EnvData();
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
    {"湿度上限(%)", HUMI_HIGH_DEFAULT, 0, 100},
    {"光照下限lux", LIGHT_LOW_DEFAULT, 0, 5000},
    {"气体阈值PPM", GAS_THRESHOLD_DEFAULT, 0, 2000},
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
  MX_TIM1_Init();
  /* USER CODE BEGIN 2 */

  OLED_Init();
  BH1750_Init();

  // 启动ADC DMA连续采集（1通道：MQ135有害气体 PA6 CH6）
  HAL_ADC_Start_DMA(&hadc1, ADC_Vlue, 1);

  // 启动定时器3中断（用于周期性数据上传到WiFi）
  HAL_TIM_Base_Start_IT(&htim3);

  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "Workshop Mon");
  OLED_Printf(0, 16, OLED_8X16, "System Init..");
  OLED_Update();

  // 初始化所有执行器关闭
  Control_Fan(0);
  Control_Buzzer(0);
  Control_LED(0);
  Set_LED_Brightness(0);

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
      // 顺序：风扇 → 补光灯
      if (Key_Check(KEY_2, KEY_SINGLE))
      {
        if (system_mode == WS_MODE_MANUAL)
        {
          static uint8_t manual_toggle_idx = 0;
          switch (manual_toggle_idx)
          {
          case 0: // 切换风扇
            Control_Fan(fan_state ? 0 : 1);
            break;
          case 1: // 切换补光灯（全亮/全灭）
            if (led_state)
              Set_LED_Brightness(0);
            else
              Set_LED_Brightness(999);
            break;
          }
          manual_toggle_idx = (manual_toggle_idx + 1) % 2;
        }
      }

      // KEY4短按：切换自动/手动模式
      if (Key_Check(KEY_4, KEY_SINGLE))
      {
        if (system_mode == WS_MODE_AUTO)
          system_mode = WS_MODE_MANUAL;
        else
          system_mode = WS_MODE_AUTO;
        Control_Buzzer(1);
        HAL_Delay(100);
        Control_Buzzer(0);
        HAL_Delay(100);
        Control_Buzzer(1);
        HAL_Delay(100);
        Control_Buzzer(0);
      }

      // 执行工厂车间环境监测主逻辑
      Workshop_Process();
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
                       "\"light\":%.1f,"
                       "\"gas_ppm\":%.1f,"
                       "\"mode\":\"%s\""
                       "}",
                       temperature, humidity,
                       light_intensity,
                       gas_ppm,
                       system_mode == WS_MODE_AUTO ? "auto" : "manual");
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
