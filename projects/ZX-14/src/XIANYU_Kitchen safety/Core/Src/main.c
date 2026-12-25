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
#include "DHT11.h"
#include "OLED.h"
#include "Key.h"
#include "Servo.h" // 添加舵机头文件
#include "cJSON.h" // 添加 cJSON 头文件
#include "threshold_setting.h"
// 阈值设置相关定义
#define THRESHOLD_SETTING_MODE 2
#define THRESHOLD_ITEM_COUNT 6

#define MQ7_READ_TIMES 50 // MQ-7传感器ADC循环读取次数
#define MQ2_READ_TIMES 50

// 系统阈值定义
#define TEMP_THRESHOLD 30.0f   // 温度阈值
#define SMOKE_THRESHOLD 100.0f // 烟雾浓度阈值
#define CO_THRESHOLD 50.0f     // 一氧化碳浓度阈值

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
uint8_t key1_flag, key2_flag, wifi_flag;
uint8_t mode;
char json_buffer[200];

uint32_t ADC_Vlue[2];
float temperature, humidity;

float MQ2_PPM, MQ7_PPM;
extern Servo_HandleTypeDef g_servo;
// 系统状态标志
uint8_t buzzer_state = 0; // 0:关闭 1:开启
uint8_t fan_state = 0;    // 0:关闭 1:开启
uint8_t led_state = 0;    // 0:关闭 1:开启
// static uint8_t relay_state = 0;      // 0:关闭 1:开启
uint8_t servo_angle = 0;
// 传感器状态
uint8_t flame_detected = 0; // 火焰检测标志

// 阈值项索引枚举
typedef enum
{
  IDX_TEMP_LOW = 0, // 温度下限
  IDX_TEMP_HIGH,    // 温度上限
  IDX_HUMI_LOW,     // 湿度下限
  IDX_HUMI_HIGH,    // 湿度上限
  IDX_SMOKE,        // 烟雾浓度阈值
  IDX_CO,           // 一氧化碳阈值
  IDX_COUNT         // 阈值项数量
} ThresholdIndex;

// 本地保存的阈值数组（用于后续保存到EEPROM）
int saved_thresholds[IDX_COUNT] = {18, 28, 40, 70, 100, 50};

typedef enum
{
  SYSTEM_MODE_AUTO = 0,
  SYSTEM_MODE_MANUAL = 1,
} SystemMode;

static volatile SystemMode g_system_mode = SYSTEM_MODE_AUTO;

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

/**
 * @brief  读取火焰传感器状态
 * @retval 1表示检测到火焰，0表示未检测到
 */
uint8_t ReadFlameSensor(void)
{
  // PB5连接火焰传感器，低电平表示检测到火焰
  if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5) == GPIO_PIN_RESET)
  {
    return 1; // 检测到火焰
  }
  return 0; // 未检测到火焰
}

/**
 * @brief  控制蜂鸣器
 * @param  state 1开启，0关闭
 */
void ControlBuzzer(uint8_t state)
{
  if (state)
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET); // 低电平触发
    buzzer_state = 1;
  }
  else
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET); // 高电平关闭
    buzzer_state = 0;
  }
}

/**
 * @brief  控制风扇（通过继电器）
 * @param  state 1开启，0关闭
 */
void ControlFan(uint8_t state)
{
  if (state)
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_SET); // 开启风扇
    fan_state = 1;
  }
  else
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_RESET); // 关闭风扇
    fan_state = 0;
  }
}

/**
 * @brief  控制LED指示灯
 * @param  state 1开启，0关闭
 */
void ControlLED(uint8_t state)
{
  if (state)
  {
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET); // 开启LED
    led_state = 1;
  }
  else
  {
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET); // 关闭LED
    led_state = 0;
  }
}

/**
 * @brief  控制阀门（通过舵机）
 * @param  angle 舵机角度 0度为关闭，120度为开启
 */
void ControlValve(uint8_t angle)
{
  Servo_SetAngle(&g_servo, angle);
}

float MQ7_GetData_PPM(void)
{
  float tempData = 0;

  for (uint8_t i = 0; i < MQ7_READ_TIMES; i++)
  {
    tempData += ADC_Vlue[1];
    HAL_Delay(5);
  }
  tempData /= MQ7_READ_TIMES;

  float Vol = (tempData * 5 / 4096);
  float RS = (5 - Vol) / (Vol * 0.5);
  float R0 = 6.64;

  float ppm = pow(11.5428 * R0 / RS, 0.6549f);

  return ppm;
}
float MQ2_GetData_PPM(void)
{
  float tempData = 0;

  for (uint8_t i = 0; i < MQ2_READ_TIMES; i++)
  {
    tempData += ADC_Vlue[0];
    HAL_Delay(5);
  }
  tempData /= MQ2_READ_TIMES;

  float Vol = (tempData * 5 / 4096);
  float RS = (5 - Vol) / (Vol * 0.5);
  float R0 = 6.64;

  float ppm = pow(11.5428 * R0 / RS, 0.6549f);

  return ppm;
}
static void UpdateSensorData(void)
{
  flame_detected = ReadFlameSensor();
  MQ7_PPM = MQ7_GetData_PPM();
  MQ2_PPM = MQ2_GetData_PPM();
  DHT11_Read(&temperature, &humidity);
}

/**
 * @brief  安全监控系统
 * @retval None
 */
void SafetyMonitoringSystem(void)
{
  // 读取传感器数据
  UpdateSensorData();

  // 清除所有状态
  ControlBuzzer(0);
  ControlFan(0);
  OLED_Clear();
  // 自动模式逻辑
  // 1. 发生火灾时（火焰传感器检测到或温度过高）：关闭阀门，开启蜂鸣器和风扇
  if (flame_detected || temperature > TEMP_THRESHOLD + 5.0f) // 火灾条件更严格
  {
    ControlValve(0);  // 关闭阀门
    ControlBuzzer(1); // 开启蜂鸣器报警
    ControlFan(1);    // 开启风扇排烟

    // 显示火灾警告
    OLED_Printf(0, 0, OLED_8X16, "FIRE ALARM!");
    OLED_Printf(0, 16, OLED_8X16, "T:%.1fC H:%.1f%%", temperature, humidity);
    OLED_Printf(0, 32, OLED_8X16, "SMOKE:%.1fppm", MQ2_PPM);
    OLED_Printf(0, 48, OLED_8X16, "CO:%.1fppm FL:%d", MQ7_PPM, flame_detected);
  }
  // 2. 烟雾或一氧化碳超过阈值：开启风扇并关闭阀门
  else if (MQ2_PPM > SMOKE_THRESHOLD || MQ7_PPM > CO_THRESHOLD)
  {
    ControlValve(0);  // 关闭阀门
    ControlFan(1);    // 开启风扇排风
    ControlBuzzer(1); // 开启蜂鸣器

    // 显示危险气体警告
    OLED_Printf(0, 0, OLED_8X16, "GAS ALARM!");
    OLED_Printf(0, 16, OLED_8X16, "T:%.1fC H:%.1f%%", temperature, humidity);
    OLED_Printf(0, 32, OLED_8X16, "SMOKE:%.1fppm", MQ2_PPM);
    OLED_Printf(0, 48, OLED_8X16, "CO:%.1fppm FL:%d", MQ7_PPM, flame_detected);
  }
  // 3. 温度超过阈值：开启风扇
  else if (temperature > TEMP_THRESHOLD)
  {
    ControlFan(1); // 开启风扇降温

    // 显示高温警告
    OLED_Printf(0, 0, OLED_8X16, "HIGH TEMP!");
    OLED_Printf(0, 16, OLED_8X16, "T:%.1fC H:%.1f%%", temperature, humidity);
    OLED_Printf(0, 32, OLED_8X16, "SMOKE:%.1fppm", MQ2_PPM);
    OLED_Printf(0, 48, OLED_8X16, "CO:%.1fppm FL:%d", MQ7_PPM, flame_detected);
  }
  // 4. 正常情况
  else
  {
    ControlValve(120); // 开启阀门（正常状态）

    // 显示正常状态
    OLED_Printf(0, 0, OLED_8X16, "T:%.1fC H:%.1f%%", temperature, humidity);
    OLED_Printf(0, 16, OLED_8X16, "SMOKE:%.1fppm", MQ2_PPM);
    OLED_Printf(0, 32, OLED_8X16, "CO:%.1fppm FL:%d", MQ7_PPM, flame_detected);
    if (wifi_flag)
      OLED_Printf(90, 48, OLED_8X16, "WIFI");

    // 在自动模式下显示按键功能提示
    if (g_system_mode == SYSTEM_MODE_AUTO)
    {
      OLED_Printf(0, 48, OLED_8X16, "K1:Set K2:A/M sw");
    }
  }
}

static void ManualControlDisplay(void)
{
  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "MANUAL");
  OLED_Printf(0, 16, OLED_8X16, "T:%.1f H:%.1f", temperature, humidity);
  OLED_Printf(0, 32, OLED_8X16, "SM:%.0f CO:%.0f", MQ2_PPM, MQ7_PPM);
  OLED_Printf(0, 48, OLED_8X16, "B:%d F:%d S:%d", buzzer_state, fan_state, servo_angle);
  if (wifi_flag)
    OLED_Printf(90, 0, OLED_8X16, "WIFI");
  OLED_Update();
}
// ================== 阈值配置 ==================
/**
 * @brief 定义系统中可配置的阈值项
 * 顺序与 ThresholdIndex 枚举一致
 */
ThresholdItemConfig threshold_config[] = {
    {"温度下限", 10, 0, 50},        // 默认18，范围0-50
    {"温度上限", 28, 0, 50},        // 默认28，范围0-50
    {"湿度下限", 40, 0, 100},       // 默认40，范围0-100
    {"湿度上限", 70, 0, 100},       // 默认70，范围0-100
    {"烟雾浓度阈值", 100, 0, 1000}, // 默认100，范围0-1000
    {"一氧化碳阈值", 50, 0, 1000}   // 默认50，范围0-1000
};
uint8_t threshold_count = sizeof(threshold_config) / sizeof(ThresholdItemConfig);

/**
 * @brief 根据阈值进行环境控制
 * 根据当前传感器数据与阈值对比，自动控制设备
 */
void EnvironmentControl(void)
{
  // 获取当前阈值
  int temp_low = saved_thresholds[IDX_TEMP_LOW];
  int temp_high = saved_thresholds[IDX_TEMP_HIGH];
  int humi_low = saved_thresholds[IDX_HUMI_LOW];
  int humi_high = saved_thresholds[IDX_HUMI_HIGH];
  int smoke_threshold = saved_thresholds[IDX_SMOKE];
  int co_threshold = saved_thresholds[IDX_CO];

  // 火灾检测（优先级最高）
  if (flame_detected || temperature > (float)(temp_high + 10))
  {
    ControlValve(0);  // 关闭阀门
    ControlBuzzer(1); // 开启蜂鸣器报警
    ControlFan(1);    // 开启风扇排烟
    return;
  }

  // 烟雾或一氧化碳超标
  if (MQ2_PPM > (float)smoke_threshold || MQ7_PPM > (float)co_threshold)
  {
    ControlValve(0);  // 关闭阀门
    ControlFan(1);    // 开启风扇排风
    ControlBuzzer(1); // 开启蜂鸣器
    return;
  }

  // 温度过高或湿度过高，开启风扇
  if (temperature > (float)temp_high || humidity > (float)humi_high)
  {
    ControlFan(1); // 开启风扇降温/除湿
  }
  // 温度过低且湿度正常，关闭风扇
  else if (temperature < (float)temp_low && humidity >= (float)humi_low)
  {
    ControlFan(0); // 关闭风扇
  }

  // 正常状态
  ControlValve(120); // 开启阀门
  ControlBuzzer(0);  // 关闭蜂鸣器
}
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
  MX_TIM3_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM2_Init();
  MX_TIM1_Init();
  /* USER CODE BEGIN 2 */

  OLED_Init();

  HAL_ADC_Start_DMA(&hadc1, ADC_Vlue, 2);
  HAL_TIM_Base_Start_IT(&htim3);
  __HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);           // 打开串口空闲中断
  HAL_UART_Receive_DMA(&huart2, Uart2.RxBuf, RX_MAXLEN); // 串口DMA接收数据
  OLED_Clear();
  OLED_Update();

  // 初始化舵机
  Servo_GPIO_Init(); // 初始化舵机，使用PB6引脚

  // 启动定时器1，用于舵机控制 (50us中断)
  HAL_TIM_Base_Start_IT(&htim1);

  // 初始位置为120度（阀门开启）
  Servo_SetAngle(&g_servo, 120);

  // 初始化系统状态
  ControlBuzzer(0);
  ControlFan(0);
  ControlLED(0);

  // 初始化阈值设置模块
  ThresholdSetting_Init(threshold_config, threshold_count);

  // 将saved_thresholds数组值同步到设置模块内部
  for (uint8_t i = 0; i < IDX_COUNT; i++)
  {
    ThresholdSetting_SetCurrentValue(i, saved_thresholds[i]);
  }

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // 在非阈值设置模式下允许切换手动/自动
    if (ThresholdSetting_GetMode() == THRESHOLD_SETTING_NORMAL)
    {
      if (Key_Check(KEY_2, KEY_LONG))
      {
        g_system_mode = (g_system_mode == SYSTEM_MODE_AUTO) ? SYSTEM_MODE_MANUAL : SYSTEM_MODE_AUTO;
        // 给一个短促提示音
        ControlBuzzer(1);
        HAL_Delay(80);
        ControlBuzzer(0);
      }
    }

    // 处理阈值设置按键
    ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);

    // 阈值设置界面处理
    if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL)
    {
      // 检查是否有阈值需要调整
      int adjust_value = ThresholdSetting_NeedAdjust();
      if (adjust_value != 0)
      {
        // 获取当前选中的阈值项
        uint8_t current_index = ThresholdSetting_GetCurrentIndex();

        // 获取当前值并应用调整
        int current_value = ThresholdSetting_GetCurrentValue(current_index);
        current_value += adjust_value;
        ThresholdSetting_SetCurrentValue(current_index, current_value);

        // 保存到本地数组（用于后续保存到EEPROM）
        saved_thresholds[current_index] = ThresholdSetting_GetCurrentValue(current_index);
      }

      // 在设置模式下也执行环境控制
      EnvironmentControl();

      // 显示阈值设置界面
      ThresholdSetting_Display();
    }
    else
    {
      if (g_system_mode == SYSTEM_MODE_AUTO)
      {
        // 自动模式：执行安全监控系统
        SafetyMonitoringSystem();
        if (Uart2.RxFlag == 1) // 接收完数据 串口不定长接受数据
        {
          Uart2.RxFlag = 0;
          if (strncmp((char *)Uart2.RxBuf, "WIFI=", 5) == 0)
          {
            // 2. 检查等号后面是否为'1'（索引5的位置）
            // 同时确保字符串有效（避免越界）
            if (Uart2.RxBuf[5] == '1')
            {
              wifi_flag = 1; // 解析到WIFI=1
            }
            else if (Uart2.RxBuf[5] == '0')
            {
              wifi_flag = 0;
            }
          }
          Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxLen);
        }
      }
      else
      {
        // 手动模式：只更新传感器数据，不执行自动控制
        UpdateSensorData();

        // 手动模式按键控制
        // KEY3: 切换蜂鸣器和风扇（继电器）
        if (Key_Check(KEY_3, KEY_SINGLE))
        {
          // 同时切换蜂鸣器和风扇状态
          if (buzzer_state == 0 && fan_state == 0)
          {
            ControlBuzzer(1);
            ControlFan(1);
          }
          else
          {
            ControlBuzzer(0);
            ControlFan(0);
          }
        }

        // KEY4: 切换舵机角度 (0° <-> 120°)
        if (Key_Check(KEY_4, KEY_SINGLE))
        {
          if (servo_angle == 0)
          {
            servo_angle = 120;
          }
          else
          {
            servo_angle = 0;
          }
          ControlValve(servo_angle);
        }

        ManualControlDisplay();
      }

      // 使用 cJSON 解析 JSON 指令（手动模式下可控制执行器/切换模式）
      if (Uart2.RxFlag == 1) // 接收完数据 串口不定长接受数据
      {
        Uart2.RxFlag = 0;

        cJSON *root = cJSON_Parse((char *)Uart2.RxBuf);
        if (root != NULL)
        {
          cJSON *buzzer_state_item = cJSON_GetObjectItem(root, "buzzer_state");
          cJSON *fan_state_item = cJSON_GetObjectItem(root, "fan_state");
          cJSON *servo_angle_item = cJSON_GetObjectItem(root, "servo_angle");
          cJSON *flame_detected_item = cJSON_GetObjectItem(root, "flame_detected");

          // 仅在手动模式下执行执行器控制，避免自动模式被远程指令覆盖
          if (g_system_mode == SYSTEM_MODE_MANUAL)
          {
            // 处理蜂鸣器状态
            if (buzzer_state_item && buzzer_state_item->type == cJSON_Number)
            {
              uint8_t state = (buzzer_state_item->valueint != 0);
              ControlBuzzer(state);
            }

            // 处理风扇状态
            if (fan_state_item && fan_state_item->type == cJSON_Number)
            {
              uint8_t state = (fan_state_item->valueint != 0);
              ControlFan(state);
            }

            // 处理阀门角度（舵机）
            if (servo_angle_item && servo_angle_item->type == cJSON_Number)
            {
              int angle = servo_angle_item->valueint;
              if (angle < 0)
                angle = 0;
              if (angle > 180)
                angle = 180;
              ControlValve((uint8_t)angle);
              servo_angle = (uint8_t)angle; // 更新全局变量
            }
          }

          // 处理火焰检测状态
          if (flame_detected_item && flame_detected_item->type == cJSON_Number)
          {
            flame_detected = flame_detected_item->valueint;
          }

          cJSON_Delete(root); // 释放内存
        }
        else
        {
          // 解析失败时记录错误日志（可选）
          Serial_Printf_huart2("JSON Parse Error\n");
        }

        Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxLen);
      }

      OLED_Update();
    } // end of else (normal mode)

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
    int len = snprintf(json_buffer, sizeof(json_buffer),
                       "{"
                       "\"temperature\":%.1f,"
                       "\"humidity\":%.1f,"
                       "\"MQ7_PPM\":%.1f,"
                       "\"MQ2_PPM\":%.1f,"
                       "\"flame_detected\":%d,"
                       "\"buzzer_state\":%d,"
                       "\"fan_state\":%d,"
                       "\"servo_angle\":%d"
                       "}",
                       temperature, humidity, MQ7_PPM, MQ2_PPM, flame_detected, buzzer_state, fan_state, servo_angle);

    Serial_Printf_huart2("%s", json_buffer);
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
