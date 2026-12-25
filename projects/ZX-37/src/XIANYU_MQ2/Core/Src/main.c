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

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

// 定义一个字符数组，用于存储JSON格式的缓冲区
char json_buffer[200];

// 定义一个uint32_t类型的数组，用于存储ADC值
uint32_t ADC_Value[1];

// 定义一个float类型的变量，用于存储MQ-2传感器的PPM值
float MQ_2_PPM;

// 定义一个int32_t类型的变量，用于设置MQ-2传感器的目标PPM值
int32_t MQ_set_PPM = 200;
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
/**
 * @brief 主函数入口
 *
 * 本函数是程序的入口点，负责初始化系统，配置时钟，初始化外设，并进入主循环，执行用户定义的代码逻辑。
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
  // 初始化GPIO接口
  MX_GPIO_Init();
  // 初始化DMA控制器，用于高效数据传输
  MX_DMA_Init();
  // 初始化I2C1接口，用于与OLED等设备通信
  MX_I2C1_Init();
  // 初始化USART1串口，用于调试输出
  MX_USART1_UART_Init();
  // 初始化TIM4定时器
  MX_TIM4_Init();
  // 初始化ADC1模数转换器，用于读取MQ2传感器值
  MX_ADC1_Init();
  /* USER CODE BEGIN 2 */
  // 开始ADC DMA传输，自动将ADC转换结果存入ADC_Value数组
  HAL_ADC_Start_DMA(&hadc1, ADC_Value, 1);
  // 初始化OLED显示屏，准备显示信息
  OLED_Init();
  // 在OLED屏幕顶部(0,0)位置显示8x16字体大小的标题
  OLED_Printf(0, 0, OLED_8X16, "烟雾报警器装置");
  // 更新OLED显示屏，使更改生效
  OLED_Update();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // 检查KEY_1按键状态，无论是单次按下还是长按
    if (Key_Check(KEY_1, KEY_SINGLE) || Key_Check(KEY_1, KEY_REPEAT))
    {
      // 增加报警阈值10ppm
      MQ_set_PPM += 10;
    }
    // 检查KEY_2按键状态，无论是单次按下还是长按
    if (Key_Check(KEY_2, KEY_SINGLE) || Key_Check(KEY_2, KEY_REPEAT))
    {
      // 减少报警阈值10ppm
      MQ_set_PPM -= 10;
    }
    // 保证MQ_set_PPM的值在0到10000之间
    MQ_set_PPM = (MQ_set_PPM < 0) ? 0 : MQ_set_PPM;
    MQ_set_PPM = (MQ_set_PPM > 10000) ? 10000 : MQ_set_PPM;

    // 从MQ2传感器获取当前烟雾浓度值(单位:ppm)
    MQ_2_PPM = MQ2_GetPPM();
    // 检查当前烟雾浓度是否超过设定阈值
    if ((uint32_t)MQ_2_PPM > MQ_set_PPM)
    {
      // 烟雾超标，设置GPIOB_PIN_1为低电平，触发报警
      HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, (GPIO_PinState)0);
      // 在OLED屏幕底部(0,48)位置显示报警状态
      OLED_Printf(0, 48, OLED_8X16, "已报警  ");
    }
    else
    {
      // 烟雾浓度正常，设置GPIOB_PIN_1为高电平，关闭报警
      HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, (GPIO_PinState)1);
      // 在OLED屏幕底部显示正常状态
      OLED_Printf(0, 48, OLED_8X16, "未报警  ");
    }
    // 在OLED上显示烟雾浓度和报警阈值
    OLED_Printf(0, 16, OLED_8X16, "烟雾浓度:%dppm   ", (uint32_t)MQ_2_PPM);
    OLED_Printf(0, 32, OLED_8X16, "报警阈值:%dppm   ", MQ_set_PPM);

    // 更新OLED显示屏
    OLED_Update();

    // 切换LED状态
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
    // 切换LED状态（已注释）
    // HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_1);
    // 延时100毫秒
    HAL_Delay(100);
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
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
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
