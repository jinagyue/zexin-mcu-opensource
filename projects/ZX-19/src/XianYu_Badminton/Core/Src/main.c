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
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
int My_count, Opposite_count;                                       // 声明两个整型变量，用于计数
uint8_t Violation_flag, Transfer_flag, Trigger_flag;                // 声明三个8位无符号整型变量，用作标志位
uint8_t My_flag, Opposite_flag, My_count_flag, Opposite_count_flag; // 声明四个8位无符号整型变量，用作标志位和计数标志
char json_buffer[200];                                              // 定义一个字符数组用于存储JSON数据
// 全局变量定义（在文件顶部）
uint8_t sendBuffer[4] = {0}; // 发送数据缓冲区
uint8_t sendRequired = 0;    // 发送请求标志
uint32_t lastKeyTime = 0;    // 最后一次按键时间戳
#define SEND_DELAY 20        // 发送延迟（毫秒）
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
  /* USER CODE BEGIN 2 */
  // 用户自定义代码块2开始
  OLED_Init();
  OLED_Printf(0, 0, OLED_8X16, "羽毛球计分器系统");
  OLED_Update();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* 检查按键状态 */
    if (Key_Check(KEY_1, KEY_SINGLE) || Key_Check(KEY_1, KEY_REPEAT))
    {
      My_count++;
      HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_10);
      // 更新当前计数值
      if (My_count <= 21)
      {
        sendBuffer[0] = 0x55;
        sendBuffer[1] = 0x01;
        sendBuffer[2] = My_count; // 更新为当前计数值
        sendBuffer[3] = 0xFF;
        sendRequired = 1;            // 标记需要发送
        lastKeyTime = HAL_GetTick(); // 更新时间戳
      }
    }
    if (Key_Check(KEY_2, KEY_SINGLE) || Key_Check(KEY_2, KEY_REPEAT))
    {
      Opposite_count++;
      HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_10);
      // 更新对方当前计数值
      if (Opposite_count <= 21)
      {
        sendBuffer[0] = 0x55;
        sendBuffer[1] = 0x02;
        sendBuffer[2] = Opposite_count;
        sendBuffer[3] = 0xFF;
        sendRequired = 1;
        lastKeyTime = HAL_GetTick(); // 更新时间戳
      }
    }
    if (Key_Check(KEY_1, KEY_DOUBLE))
    {
      My_count--;
      if (My_count >= 0)
        My_flag = 1;
      HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_10);
      // 更新我方违规扣1分
      if (My_count >= 0)
      {
        sendBuffer[0] = 0x55;
        sendBuffer[1] = 0x03;
        sendBuffer[2] = 0xFF;
        sendBuffer[3] = 0xFF;
        sendRequired = 1;
        lastKeyTime = HAL_GetTick(); // 更新时间戳
      }
    }
    if (Key_Check(KEY_2, KEY_DOUBLE))
    {
      Opposite_count--;
      if (Opposite_count >= 0)
        Opposite_flag = 1;
      // 更新对方违规扣1分
      if (Opposite_count >= 0)
      {
        sendBuffer[0] = 0x55;
        sendBuffer[1] = 0x04;
        sendBuffer[2] = 0xFF;
        sendBuffer[3] = 0xFF;
        sendRequired = 1;
        lastKeyTime = HAL_GetTick(); // 更新时间戳
      }
    }
    if (Key_Check(KEY_3, KEY_SINGLE))
    {
      My_count = 0;
      Opposite_count = 0;
      HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_10);
      // 重置得分
      sendBuffer[0] = 0x55;
      sendBuffer[1] = 0x05;
      sendBuffer[2] = 0xFF;
      sendBuffer[3] = 0xFF;
      sendRequired = 1;
      lastKeyTime = HAL_GetTick(); // 更新时间戳
    }
    // 限制得分范围
    if (My_count > 21 || Opposite_count > 21)
    {
      // 判断得分是否超过21分
      if (My_count > 21)
      {
        OLED_Printf(0, 48, OLED_8X16, "我方胜利");
        Transfer_flag = 1;
      }
      else if (Opposite_count > 21)
      {
        OLED_Printf(0, 48, OLED_8X16, "对方胜利");
        Transfer_flag = 1;
      }

      My_count = 0;
      Opposite_count = 0;
    }
    if (My_count < 0 || Opposite_count < 0)
    {
      My_count = 0;
      Opposite_count = 0;
    }

    // 显示得分
    OLED_Printf(0, 16, OLED_8X16, "我方当前得分:%d分   ", My_count);
    OLED_Printf(0, 32, OLED_8X16, "对方当前得分:%d分   ", Opposite_count);
    // 发送数据
    if (sendRequired && (HAL_GetTick() - lastKeyTime >= SEND_DELAY))
    {
      HAL_UART_Transmit(&huart2, sendBuffer, 4, 50); // 阻塞发送50ms超时
      sendRequired = 0;                              // 清除发送标志
    }
    // 处理违规扣1分
    if (My_flag || Opposite_flag)
    {
      if (My_flag)
      {
        OLED_Printf(0, 48, OLED_8X16, "我方违规扣1分");
        My_flag = 0;
        Transfer_flag = 1;
      }
      if (Opposite_flag)
      {
        OLED_Printf(0, 48, OLED_8X16, "对方违规扣1分");
        Opposite_flag = 0;
        Transfer_flag = 1;
      }
    }
    if (Violation_flag)
    {
      Violation_flag = 0;
      OLED_ClearArea(0, 48, 128, 16);
    }
    if (Trigger_flag)
    {
      Trigger_flag = 0;
      int len = snprintf(json_buffer, sizeof(json_buffer),
                         "{"
                         "我方当前得分:%d分,"
                         "对方当前得分:%d分"
                         "}",
                         My_count, Opposite_count);
      printf("%s", json_buffer);
      HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
    }

    OLED_Update();
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    // 用户自定义代码块3开始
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
