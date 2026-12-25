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

// 定义安全阈值
#define CO2_THRESHOLD_MAX 1000 // CO2浓度上限(ppm)
#define NH3_THRESHOLD_MAX 50   // 氨气浓度上限(ppm)
#define TEMPERATURE_MIN 15     // 温度下限(℃)
#define TEMPERATURE_MAX 35     // 温度上限(℃)
#define HUMIDITY_MIN 15        // 湿度下限(%)
#define HUMIDITY_MAX 80        // 湿度上限(%)

// 阈值设置相关定义
#define THRESHOLD_SETTING_MODE 2
#define THRESHOLD_ITEM_COUNT 6

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
uint8_t key1_flag, key2_flag, wifi_flag;
uint8_t mode;
char json_buffer[200];
float LIght;
uint32_t ADC_Vlue[1];
float temperature,humidity;
// 加热片控制逻辑
static uint8_t heater_state = 0; // 0:关闭 1:开启

// 蜂鸣器状态
static uint8_t buzzer_state = 0; // 0:关闭 1:开启
float NH3;
uint8_t uart3RxBuf[10];

// 阈值设置相关变量
static uint8_t threshold_setting_mode = 0; // 0:正常模式 1:等待确认进入阈值设置 2:阈值设置模式
static uint8_t threshold_item_index = 0;   // 当前设置的阈值项索引

// 可调节的阈值变量
static int co2_threshold_max = CO2_THRESHOLD_MAX;
static int nh3_threshold_max = NH3_THRESHOLD_MAX;
static int temperature_min = TEMPERATURE_MIN;
static int temperature_max = TEMPERATURE_MAX;
static int humidity_min = HUMIDITY_MIN;
static int humidity_max = HUMIDITY_MAX;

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
 * @brief  控制外设设备开关
 * @param  None
 * @retval None
 */
void ControlDevices(void)
{

  // 控制加热片
  if (heater_state)
  {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET);
  }
  else
  {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
  }

  // 控制蜂鸣器 (PB7)
  if (buzzer_state)
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET);
  }
  else
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET);
  }
}

// 获取阈值项名称
/**
 * @brief  获取阈值项名称
 * @param  index 阈值项索引
 * @retval 对应索引的阈值项名称字符串
 */
char *GetThresholdItemName(uint8_t index)
{
  switch (index)
  {
  case 0:
    return "CO2上限";
  case 1:
    return "NH3上限";
  case 2:
    return "温度下限";
  case 3:
    return "温度上限";
  case 4:
    return "湿度下限";
  case 5:
    return "湿度上限";
  default:
    return "未知";
  }
}

// 获取阈值项当前值
/**
 * @brief  获取阈值项当前值
 * @param  index 阈值项索引
 * @retval 对应索引的阈值项当前数值
 */
int GetThresholdItemValue(uint8_t index)
{
  switch (index)
  {
  case 0:
    return co2_threshold_max;
  case 1:
    return nh3_threshold_max;
  case 2:
    return temperature_min;
  case 3:
    return temperature_max;
  case 4:
    return humidity_min;
  case 5:
    return humidity_max;
  default:
    return 0;
  }
}

// 设置阈值项值
/**
 * @brief  设置阈값项值
 * @param  index 阈值项索引
 * @param  value 要设置的数值
 * @retval 无
 */
void SetThresholdItemValue(uint8_t index, int value)
{
  switch (index)
  {
  case 0:
    co2_threshold_max = value;
    break;
  case 1:
    nh3_threshold_max = value;
    break;
  case 2:
    temperature_min = value;
    break;
  case 3:
    temperature_max = value;
    break;
  case 4:
    humidity_min = value;
    break;
  case 5:
    humidity_max = value;
    break;
  }
}

// 显示阈值设置界面
/**
 * @brief  显示阈值设置界面
 * @param  无
 * @retval 无
 */
void DisplayThresholdSetting(void)
{
  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "阈值设置:");

  if (threshold_setting_mode == 1)
  {
    OLED_Printf(0, 16, OLED_8X16, "%s:%d<-", GetThresholdItemName(threshold_item_index), GetThresholdItemValue(threshold_item_index));
    OLED_Printf(0, 32, OLED_8X16, "KEY2:进入调整");
  }
  else
  {
    OLED_Printf(0, 16, OLED_8X16, "%s:%d", GetThresholdItemName(threshold_item_index), GetThresholdItemValue(threshold_item_index));
    OLED_Printf(0, 32, OLED_8X16, "KEY1:减 KEY2:加");
  }
  if (threshold_setting_mode == 1)
  {
    OLED_Printf(0, 48, OLED_8X16, "长按KEY2:退出");
  }
  else
  {
    OLED_Printf(0, 48, OLED_8X16, "长按KEY1:返回");
  }

  OLED_Update();
}

/**
 * @brief  环境控制逻辑
 * @param  None
 * @retval None
 */
void EnvironmentControl(void)
{
  // 检查是否需要报警
  if (CO2Data > co2_threshold_max || NH3 > nh3_threshold_max ||
      (uint32_t)temperature > temperature_max || (uint32_t)temperature< temperature_min ||
     (uint32_t)humidity > humidity_max || (uint32_t)humidity< humidity_min)
  {
    buzzer_state = 1; // 启动蜂鸣器
  }
  else
  {
    buzzer_state = 0; // 关闭蜂鸣器
  }

  // 执行设备控制
  ControlDevices();
}

/**
 * @brief  计算氨气浓度（ppm）
 * @return 氨气浓度（ppm）
 */
float MQ135_GetNH3Concentration(void)
{
  uint32_t adc_value = ADC_Vlue[0];

  float vol;
  // 获取ad value m

  vol = (float)adc_value * 3.3 / 4096;

  float RS = (3.3 - vol) / (vol * 0.5);
  float R0 = 6.64;

  // 咱们看图取几个关键点，从而求PPM的值

  float ppm = pow(11.5428 * R0 / RS, 0.6549f);
  return ppm;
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
  MX_I2C1_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM3_Init();
  MX_TIM4_Init();
  MX_ADC1_Init();
  /* USER CODE BEGIN 2 */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET);
  OLED_Init();
  TVOC_Init();

  HAL_ADC_Start_DMA(&hadc1, ADC_Vlue, 1);
  HAL_TIM_Base_Start_IT(&htim3);
  __HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);           // 打开串口空闲中断
  HAL_UART_Receive_DMA(&huart2, Uart2.RxBuf, RX_MAXLEN); // 串口DMA接收数据

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {

    TVOC_DISPLAY();
    DHT11_Read(&temperature, &humidity);
    NH3 = MQ135_GetNH3Concentration();

    // 阈值设置模式处理
    if (threshold_setting_mode >= 1)
    {
      // 检查是否长按KEY2退出阈值设置模式
      if (Key_Check(KEY_2, KEY_LONG))
      {
        threshold_setting_mode = 0; // 退出阈值设置模式
        key1_flag = 0;              // 重置显示标志
      }
      // KEY1单击切换参数项（仅在选择模式下）
      else if (threshold_setting_mode == 1 && Key_Check(KEY_1, KEY_SINGLE))
      {
        threshold_item_index = (threshold_item_index + 1) % THRESHOLD_ITEM_COUNT;
        DisplayThresholdSetting();
      }
      // KEY2单击进入调整模式或调整数值
      else if (Key_Check(KEY_2, KEY_SINGLE))
      {
        if (threshold_setting_mode == 1)
        {
          // 进入调整模式
          threshold_setting_mode = 2;
          DisplayThresholdSetting();
        }
        else
        {
          // 调整模式下增加数值
          int current_value = GetThresholdItemValue(threshold_item_index);
          SetThresholdItemValue(threshold_item_index, current_value + 1);
          DisplayThresholdSetting();
        }
      }
      // KEY1长按返回选择模式
      else if (Key_Check(KEY_1, KEY_LONG))
      {
        if (threshold_setting_mode == 2)
        {
          threshold_setting_mode = 1;
          DisplayThresholdSetting();
        }
      }
      // 在调整模式下，KEY1短按减少数值
      else if (threshold_setting_mode == 2 && Key_Check(KEY_1, KEY_SINGLE))
      {
        int current_value = GetThresholdItemValue(threshold_item_index);
        if (current_value > 0)
        {
          SetThresholdItemValue(threshold_item_index, current_value - 1);
        }
        DisplayThresholdSetting();
      }
    }
    else
    {

      // 如果两个按键都长按，则进入阈值设置模式
      if (Key_Check(KEY_2, KEY_LONG) && Key_Check(KEY_1, KEY_LONG))
      {
        threshold_setting_mode = 1;
        threshold_item_index = 0;

        DisplayThresholdSetting();
      }
      else
      {
        // 原有按键处理逻辑
        if (Key_Check(KEY_2, KEY_SINGLE))
        {
          key2_flag = !key2_flag;
        }
        else if (Key_Check(KEY_2, KEY_DOUBLE))
        {
          mode = !mode;
        }
        if (mode)
        {
          if (key2_flag)
          {
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
          }
          else
          {
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET);
          }
        }
        else
        {
          // 执行环境控制逻辑
          EnvironmentControl();
        }
        if (Key_Check(KEY_1, KEY_SINGLE))
        {
          key1_flag = !key1_flag;
        }

        if (key1_flag)
        {
          OLED_Clear();
          OLED_Printf(0, 0, OLED_8X16, "NH3:%.1fPPM ", NH3);
          OLED_Update();
        }
        else
        {
          OLED_Clear();
          OLED_Printf(0, 0, OLED_8X16, "温度:%d度 ", (uint32_t)temperature);
          OLED_Printf(0, 16, OLED_8X16, "湿度:%d%% ", (uint32_t)humidity);
          OLED_Printf(0, 32, OLED_8X16, "CO2浓度:%dppm ", CO2Data);
          OLED_Printf(0, 48, OLED_8X16, "TVOC浓度:%dppb ", TVOCData);
          if (wifi_flag)
            OLED_Printf(78, 0, OLED_8X16, "WIFI");
          if (mode)
            OLED_Printf(78, 16, OLED_8X16, "hand");
          else
            OLED_Printf(78, 16, OLED_8X16, "auto");
          OLED_Update();
        }
      }
    }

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
                       "\"temperature\":%d,"
                       "\"humidity\":%d,"
                       "\"co2\":%d,"
                       "\"tvoc\":%d,"
                       "\"nh3\":%.1f"
                       "}",
                       (uint32_t)temperature, (uint32_t)humidity, CO2Data, TVOCData, NH3);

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
