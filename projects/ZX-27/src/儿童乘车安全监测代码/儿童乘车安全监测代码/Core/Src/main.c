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

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
uint8_t flag_oled = 1, alarm_state;
char json_buffer[200];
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
  // 用户自定义初始化代码
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init(); // 初始化HAL库

  /* USER CODE BEGIN Init */
  // 用户自定义初始化代码
  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config(); // 配置系统时钟

  /* USER CODE BEGIN SysInit */
  // 用户自定义系统初始化代码
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();        // 初始化GPIO
  MX_DMA_Init();         // 初始化DMA
  MX_I2C1_Init();        // 初始化I2C1
  MX_USART1_UART_Init(); // 初始化USART1
  MX_USART2_UART_Init(); // 初始化USART2
  MX_TIM4_Init();        // 初始化TIM4
  MX_I2C2_Init();        // 初始化I2C2
  MX_TIM3_Init();        // 初始化TIM3
  /* USER CODE BEGIN 2 */
  OLED_Init();                                     // 初始化OLED显示屏
  OLED_Printf(10, 16, OLED_8X16, "正在初始化中!"); // 在OLED上显示初始化信息
  OLED_Printf(10, 32, OLED_8X16, "正在初始化中!"); // 再次显示初始化信息
  OLED_Update();                                   // 更新OLED显示
  uint8_t res = MPU6050_Init();                    // 初始化MPU6050传感器
  uint8_t erro = mpu_dmp_init();                   // 初始化MPU6050的DMP功能
  TVOC_Init();                                     // 初始化SGP30传感器（耗时较长）

  HAL_TIM_Base_Start_IT(&htim3); // 启动定时器3的中断
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    DHT_Read();     // 读取DHT传感器数据
    TVOC_DISPLAY(); // 读取SGP30传感器数据并更新CO2和TVOC值
    Get_Angle();    // 获取角度数据

    if (flag_oled) // 根据标志位决定是否更新OLED显示
    {
      OLED_Clear();                                                          // 清除OLED屏幕
      OLED_Printf(0, 0, OLED_8X16, "温度:%dC湿度:%d%%  ", Data[2], Data[0]); // 显示温度和湿度
      OLED_Printf(0, 16, OLED_8X16, "CO2:%dPPM     ", CO2Data);              // 显示CO2浓度
      OLED_Printf(0, 32, OLED_8X16, "TVOC:%dPPD    ", TVOCData);             // 显示TVOC浓度

      // 判断是否需要报警
      if (Data[2] > 50 || Data[0] > 80 || IMU_Data.roll > 30 || IMU_Data.pitch > 30 || IMU_Data.yaw > 30 || IMU_Data.roll < -30 || IMU_Data.pitch < -30 || IMU_Data.yaw < -30 || CO2Data > 800)
      {
        OLED_Printf(0, 48, OLED_8X16, "是否报警:是     ");    // 显示报警状态
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET); // 控制报警灯
        alarm_state = 1;                                      // 设置报警状态
      }
      else
      {
        OLED_Printf(0, 48, OLED_8X16, "是否报警:否     ");  // 显示无报警状态
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET); // 关闭报警灯
        alarm_state = 0;                                    // 清除报警状态
      }
      OLED_Update(); // 更新OLED显示
    }
    else
    {
      OLED_Clear(); // 清除OLED屏幕
      // 判断是否需要报警
      if (Data[2] > 50 || Data[0] > 80 || IMU_Data.roll > 30 || IMU_Data.pitch > 30 || IMU_Data.yaw > 30 || IMU_Data.roll < -30 || IMU_Data.pitch < -30 || IMU_Data.yaw < -30 || CO2Data > 800)
      {
        OLED_Printf(0, 48, OLED_8X16, "是否报警:是     ");    // 显示报警状态
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET); // 控制报警灯
        alarm_state = 1;                                      // 设置报警状态
      }
      else
      {
        OLED_Printf(0, 48, OLED_8X16, "是否报警:否     ");  // 显示无报警状态
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET); // 关闭报警灯
        alarm_state = 0;                                    // 清除报警状态
      }
      MPU6050_Serial(); // 串口输出MPU6050数据
    }

    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13); // 翻转LED状态

    HAL_Delay(20); // 延时20ms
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
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == GPIO_PIN_11)
  {
    Delay_us(2000);
    if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_11) == 0)
    {
      flag_oled = !flag_oled;
    }
  }
}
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
                       "\"roll\":%.1f,"
                       "\"pitch\":%.1f,"
                       "\"yaw\":%.1f,"
                       "\"alarm_state\":%d"
                       "}",
                       Data[2], Data[0], CO2Data, TVOCData, IMU_Data.roll, IMU_Data.pitch, IMU_Data.yaw, alarm_state);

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
