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
#include "OLED.h"
#include "Key.h"
#include "EyeChart.h"
#include "stdlib.h"
#include "string.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
// 视力检测相关变量
uint8_t wifi_flag = 0; // 标记是否连接wifi

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
volatile uint8_t send_sensor_data_flag = 0;
HCSR04_Handle_t sensor;
uint8_t backlight_state = 0;       // 补光灯状态
uint32_t distance_report_tick = 0; // 超声波播报计时
extern Uart_Tpye_t Uart1;
extern Uart_Tpye_t Uart2;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void)
{

  /* USER CODE BEGIN 1 */
  // 用户自定义代码开始
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */
  // 用户自定义初始化代码开始
  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  // 用户自定义系统初始化代码开始
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM2_Init();
  MX_I2C1_Init();
  MX_TIM1_Init();
  MX_TIM3_Init();
  /* USER CODE BEGIN 2 */
  // 用户自定义代码块2开始
  OLED_Init();
  Key_Init();
  EyeTest_Init(); // 初始化视力检测模块
  // 显示欢迎界面
  HCSR04_Init(&sensor, &htim2, TIM_CHANNEL_3, GPIOB, GPIO_PIN_11);
  srand(HAL_GetTick());                                  // 初始化随机数种子
  __HAL_UART_ENABLE_IT(&huart1, UART_IT_IDLE);           // 打开串口空闲中断
  HAL_UART_Receive_DMA(&huart1, Uart1.RxBuf, RX_MAXLEN); // 串口DMA接收数据
  __HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);           // 打开串口空闲中断
  HAL_UART_Receive_DMA(&huart2, Uart2.RxBuf, RX_MAXLEN); // 串口DMA接收数据
  HAL_TIM_Base_Start_IT(&htim3);                         // 启动定时器3中断

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    HCSR04_Trigger(&sensor);
    HAL_Delay(50); // 稍微间隔，避免声波干扰
    HCSR04_Check_Timeout(&sensor, 100);
    if (!eye_test.test_started)
    {
      // 初始界面显示内容
      OLED_Clear();
      OLED_Printf(0, 0, OLED_8X16, "视力检测系统");
      OLED_Printf(0, 16, OLED_8X16, "按Key1键开始");
      OLED_Printf(0, 32, OLED_8X16, "按Key2键补光");
      OLED_Printf(0, 48, OLED_8X16, "S1: %.1fcm  ", sensor.Distance); // 显示距离传感器读数
      if (wifi_flag)
        OLED_Printf(98, 0, OLED_8X16, "WIFI");
      OLED_Update();
      // 新增：每隔1秒播报一次超声波距离（避免频繁播报）
      if (HAL_GetTick() - distance_report_tick >= 10000)
      {
        Voice_SendDistance(sensor.Distance);
        distance_report_tick = HAL_GetTick(); // 重置计时
      }
      // 检测按键1是否按下，用于开始视力测试
      if (Key_Check(KEY_1, KEY_DOWN))
      {
        EyeTest_Start(); // 开始视力测试
      }

      // 检测按键2是否按下，用于控制补光灯
      if (Key_Check(KEY_2, KEY_DOWN))
      {
        // 切换补光灯状态
        backlight_state = !backlight_state;
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, backlight_state ? GPIO_PIN_SET : GPIO_PIN_RESET);
      }
      Key_ClearFlag(KEY_3, 0);
      Key_ClearFlag(KEY_4, 0);
    }
    else
    {
      // 视力测试进行中
      if (eye_test.test_complete == 1)
      {
        // 测试完成，显示结果
        // 检测按键4是否按下，用于退出视力测试回到初始界面

        EyeTest_ShowResult();
        Key_ClearFlag(KEY_1, 0);
        Key_ClearFlag(KEY_2, 0);
        Key_ClearFlag(KEY_3, 0);
        if (Key_Check(KEY_4, KEY_DOWN))
        {
          // 退出视力测试，回到初始界面
          eye_test.test_started = 0;
          eye_test.test_complete = 0;

          // 重新显示初始界面
          OLED_Clear();
          OLED_Printf(0, 0, OLED_8X16, "视力检测系统");
          OLED_Printf(0, 16, OLED_8X16, "按Key1键开始");
          OLED_Printf(0, 32, OLED_8X16, "按Key2键补光");
          OLED_Update();
        }
      }
      else
      {

        // 测试进行中，轮询所有按键，检查是否有方向键按下
        for (uint8_t i = 0; i < KEY_COUNT; i++)
        {
          if (Key_Check(i, KEY_DOWN))
            EyeTest_HandleKeyInput(i);
        }

        // 显示距离传感器读数
        OLED_Printf(0, 48, OLED_6X8, "%.1f", sensor.Distance);
        OLED_Update();
      }
    }
    if (send_sensor_data_flag)
    {
      send_sensor_data_flag = 0;
      char json_buffer[256]; // 256太大了，容易爆栈，64够用了
      snprintf(json_buffer, sizeof(json_buffer), "{\"ultrasonic_distance\":%.1f}", sensor.Distance);
      Serial_Printf_huart2("%s", json_buffer);
    }
    if (Uart2.RxFlag == 1)
    {
      // 1. 清除标志位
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
      // 2. 获取缓冲区指针 (修正为 Uart2)
      char *rx_str = (char *)Uart2.RxBuf;

      // 3. 安全性检查：查找起始 '{' 和 结束 '}'
      char *start = strchr(rx_str, '{');
      char *end = strchr(rx_str, '}');

      // 确保找到了两个符号，且 '}' 在 '{' 后面
      if (start != NULL && end != NULL && end > start)
      {
        *end = '\0'; // 将 '}' 替换为结束符，截断字符串

        int btn_id = 0;
        int btn_val = 0;

        // 4. 使用 sscanf 解析：自动提取 button 后的数字和 - 后的值
        // "button%d-%d" 意思是：匹配 "button" -> 提取数字存入btn_id -> 匹配 "-" -> 提取数字存入btn_val
        // 跳过 start 指针指向的 '{' 字符，从 start + 1 开始解析
        if (sscanf(start + 1, "button%d=%d", &btn_id, &btn_val) == 2)
        {
          // 5. 校验 ID 范围 (1~4) 且 值非 0
          if (btn_id >= 1 && btn_id <= 4 && btn_val != 0)
          {
            // 这里的 btn_id - 1 将 1~4 映射为 0~3
            if (!eye_test.test_started)
            {
              if (btn_id == 1 && btn_val == 1)
                EyeTest_Start(); // 开始视力测试
              else if (btn_id == 2 && btn_val == 1)
              {
                backlight_state = !backlight_state;
                HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, backlight_state ? GPIO_PIN_SET : GPIO_PIN_RESET);
              }
            }
            else
            {
              if (eye_test.test_complete)
              {
                eye_test.test_started = 0;
                eye_test.test_complete = 0;

                // 重新显示初始界面
                OLED_Clear();
                OLED_Printf(0, 0, OLED_8X16, "视力检测系统");
                OLED_Printf(0, 16, OLED_8X16, "按Key1键开始");
                OLED_Printf(0, 32, OLED_8X16, "按Key2键补光");
                OLED_Update();
              }
              EyeTest_HandleKeyInput(btn_id - 1);
            }
          }
        }
      }

      // 可选：清空缓冲区，防止下次数据残留
      memset(Uart2.RxBuf, 0, sizeof(Uart2.RxBuf));
    }
  }
  /* USER CODE END WHILE */

  /* USER CODE BEGIN 3 */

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
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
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
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
  // 将中断分发给各个对象处理
  HCSR04_Process_IT(&sensor, htim);
}
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3)
  {
    send_sensor_data_flag = 1;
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
