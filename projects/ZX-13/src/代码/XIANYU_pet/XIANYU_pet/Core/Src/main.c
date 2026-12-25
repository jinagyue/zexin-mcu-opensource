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
#include "step_motor.h"
#include "BHT1750.h"
#include "Key.h"

// 阈值设置相关定义
#define THRESHOLD_SETTING_MODE 2
#define THRESHOLD_ITEM_COUNT 6

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
uint8_t key1_flag, key2_flag, wifi_flag, LED_flag, fet_flag, mode_flag;
uint8_t mode;
char json_buffer[200];
float LIght;
uint32_t ADC_Vlue[1];
float temperature, humidity;
int saved_thresholds[5] = {500, 18, 28, 40, 70};
// 蜂鸣器状态
static uint8_t buzzer_state = 0; // 0:关闭 1:开启

uint8_t uart3RxBuf[10];
float light;
// 投喂计数
static uint32_t feed_count = 0;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
// 自动喂食相关变量
uint32_t sysTickCounter = 0;      // SysTick计数器
static uint32_t autoFeedInterval = 300000; // 5分钟 = 300,000毫秒
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */



/**
 * @brief  环境控制逻辑
 * @param  light 光照强度
 * @retval None
 */
void EnvironmentControl(void)
{
  // 使用saved_thresholds数组中的值替换硬编码的阈值
  // saved_thresholds[0]: 光照强度阈值
  // saved_thresholds[1]: 温度下限
  // saved_thresholds[2]: 温度上限
  // saved_thresholds[3]: 湿度下限
  // saved_thresholds[4]: 湿度上限

  // 检查光照强度，低于阈值时开启LED灯
  if (light < (float)saved_thresholds[0])
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET); // 开启LED灯
  }
  else
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET); // 关闭LED灯
  }

  // 检查是否需要报警（温度或湿度超出设定范围）
  if (temperature < (float)saved_thresholds[1] || temperature > (float)saved_thresholds[2] ||
      humidity < (float)saved_thresholds[3] || humidity > (float)saved_thresholds[4])
  {
    buzzer_state = 1; // 启动蜂鸣器
  }
  else
  {
    buzzer_state = 0; // 关闭蜂鸣器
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

/**
 * @brief  执行一次投喂操作
 * @param  None
 * @retval None
 */
void FeedPet(void) // 8相延时时间1000-1500
{
  // 旋转步进电机进行投喂
  StepMotor_RotateCircle(STEP_DIR_FORWARD, 1.0f, 2500);

  // 增加投喂计数
  feed_count++;
}
// ================== 阈值配置 ==================
/**
 * @brief 定义系统中可配置的阈值项
 */
ThresholdItemConfig threshold_config[] = {
    {"光照强度", 500, 100, 1000}, // 默认500，范围100-1000
    {"温度下限", 18, 0, 50},      // 默认18，范围0-50
    {"温度上限", 28, 0, 50},      // 默认28，范围0-50
    {"湿度下限", 40, 0, 100},     // 默认40，范围0-100
    {"湿度上限", 70, 0, 100}      // 默认70，范围0-100
};
uint8_t threshold_count = sizeof(threshold_config) / sizeof(ThresholdItemConfig);
// 用于保存阈值到EEPROM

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
  /* USER CODE BEGIN 2 */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET);
  OLED_Init();
  BH1750_Init();
  StepMotor_Init(); // 初始化电机
  HAL_ADC_Start_DMA(&hadc1, ADC_Vlue, 1);
  HAL_TIM_Base_Start_IT(&htim3);
  __HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);           // 打开串口空闲中断
  HAL_UART_Receive_DMA(&huart2, Uart2.RxBuf, RX_MAXLEN); // 串口DMA接收数据
  ThresholdSetting_Init(threshold_config, threshold_count);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // 读取环境数据
    light = LIght_Intensity();
    DHT11_Read(&temperature, &humidity);

    ThresholdSetting_HandleKey(KEY_1, KEY_2);

    // 4. 显示阈值设置界面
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
        saved_thresholds[current_index] = current_value;
      }
      EnvironmentControl();
      ThresholdSetting_Display();
    }
    else
    {
      OLED_Clear();
      OLED_Printf(0, 0, OLED_8X16, "温度:%.1fC ", temperature);
      OLED_Printf(0, 16, OLED_8X16, "湿度:%.1f%% ", humidity);
      OLED_Printf(0, 32, OLED_8X16, "光照:%.0fLux ", light);
      OLED_Printf(0, 48, OLED_8X16, "投喂:%lu次 ", feed_count);
      if (wifi_flag)
        OLED_Printf(90, 0, OLED_8X16, "WIFI");

      // 按键独立控制：单次按下切换模式
      if (Key_Check(KEY_1, KEY_SINGLE))
      {
        mode = !mode; // 按键触发切换
      }

      // 标志位独立控制：标志位为1时切换模式，并清除标志位（确保单次触发）
      if (mode_flag == 1)
      {
        mode = 0;      // 标志位触发切换
        mode_flag = 0; // 清除标志位，防止重复触发
      }
      else if (mode_flag == 2)
      {
        mode = 1;
        mode_flag = 0;
      }

      if (mode)
      {
				sysTickCounter=0;
        OLED_Printf(90, 16, OLED_8X16, "手动");
        OLED_Update();
        if (Key_Check(KEY_2, KEY_SINGLE))
          FeedPet();
        if (fet_flag == 1)
        {
          fet_flag = 0;
          FeedPet();
        }
        if (LED_flag == 1)
        {
          HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET);
        }
        else
          HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET);
      }
      else
      {
        // 自动模式下的自动喂食逻辑
        if (sysTickCounter >= autoFeedInterval)
        {
          FeedPet();          // 执行喂食
          sysTickCounter = 0; // 重置计数器
        }

        EnvironmentControl();
        OLED_Printf(90, 16, OLED_8X16, "自动");
        OLED_Update();
      }

      // 更新OLED显示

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
        else if (strncmp((char *)Uart2.RxBuf, "LED=", 4) == 0)
        {
          // 2. 检查等号后面是否为'1'（索引5的位置）
          // 同时确保字符串有效（避免越界）
          if (Uart2.RxBuf[4] == '1')
          {
            LED_flag = 1; // 解析到WIFI=1
          }
          else if (Uart2.RxBuf[4] == '0')
          {
            LED_flag = 0;
          }
        }
        else if (strncmp((char *)Uart2.RxBuf, "fet=", 4) == 0)
        {
          // 2. 检查等号后面是否为'1'（索引5的位置）
          // 同时确保字符串有效（避免越界）
          if (Uart2.RxBuf[4] == '1')
          {
            fet_flag = 1; // 解析到WIFI=1
          }
          else if (Uart2.RxBuf[4] == '0')
          {
            fet_flag = 0;
          }
        }
        else if (strncmp((char *)Uart2.RxBuf, "mode=", 5) == 0)
        {
          // 2. 检查等号后面是否为'1'（索引5的位置）
          // 同时确保字符串有效（避免越界）
          if (Uart2.RxBuf[5] == '1')
          {
            mode_flag = 1; // 解析到WIFI=1
          }
          else if (Uart2.RxBuf[5] == '2')
          {
            mode_flag = 2;
          }
        }
        Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxLen);
      }
    }
    OLED_Update();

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
                       "\"light\":%.0f,"
                       "\"feed_count\":%d"
                       "}",
                       (uint32_t)temperature, (uint32_t)humidity, light, feed_count);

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
