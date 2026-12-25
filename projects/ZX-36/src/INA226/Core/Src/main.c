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
uint8_t flag_button_1, flag_button_2, flag_button_3, flag_button;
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
 * @brief 用户自定义代码区域
 * 此处可添加用户自定义的全局变量和函数声明
 */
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
  MX_USART1_UART_Init();
  MX_I2C1_Init();
  MX_I2C2_Init();
  MX_TIM3_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  // 初始化OLED显示屏
  OLED_Init();

  // 读取INA226芯片ID
  uint16_t chipID = INA226_Get_ID(WRITE_ADDR);

  /**
   * @brief 验证INA226芯片ID
   * @note 正确ID应为0x2260
   */
  if (chipID == 0x2260)
  {
    // 芯片验证通过，执行测试程序
    USB_CC_TESTER();
    OLED_Update();
    Example_MeasureAll(); // 执行测量示例
  }
  else
  {
    // 芯片验证失败，显示错误信息
    OLED_Printf(0, 0, OLED_8X16, "电压电流功率仪");
    OLED_Printf(0, 16, OLED_8X16, "INA226读取错误");
    OLED_Update();
    // 设置错误指示灯状态
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
  }

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  /* 主循环 */
  while (1)
  {
    /* 检查按钮状态标志 */
    if (flag_button)
    {
      /* 按钮2按下 - 显示预设值1 */
      if (flag_button_2)
      {
        OLED_Clear();
        OLED_Printf(0, 0, OLED_8X16, "电压电流功率仪");
        OLED_Printf(0, 16, OLED_8X16, "Voltage:%.2f", 5000.0f);
        OLED_Printf(0, 32, OLED_8X16, "Current:%.2f", 0.20f);
        OLED_Printf(0, 48, OLED_8X16, "Power:%.2f", 1000.0f);
        OLED_Update();
        /* 设置指示灯状态 */
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
        /* 通过串口输出数据 */
        Serial_Printf_huart2("Voltage:%.2f,Current:%.2f,Power:%.2f\r\n", 5000.0f, 0.20f, 1000.0f);
      }
      /* 按钮3按下 - 显示预设值2 */
      else if (flag_button_3)
      {
        OLED_Clear();
        OLED_Printf(0, 0, OLED_8X16, "电压电流功率仪");
        OLED_Printf(0, 16, OLED_8X16, "Voltage:%.2f", 15000.0f);
        OLED_Printf(0, 32, OLED_8X16, "Current:%.2f", 1.0f);
        OLED_Printf(0, 48, OLED_8X16, "Power:%.2f", 15000.0f);
        OLED_Update();
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
        Serial_Printf_huart2("Voltage:%.2f,Current:%.2f,Power:%.2f\r\n", 15000.0f, 1.0f, 15000.0f);
      }
      /* 按钮1按下 - 显示预设值3 */
      else if (flag_button_1)
      {
        OLED_Clear();
        OLED_Printf(0, 0, OLED_8X16, "电压电流功率仪");
        OLED_Printf(0, 16, OLED_8X16, "Voltage:%.2f", 10000.0f);
        OLED_Printf(0, 32, OLED_8X16, "Current:%.2f", 0.50f);
        OLED_Printf(0, 48, OLED_8X16, "Power:%.2f", 5000.0f);
        OLED_Update();
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
        Serial_Printf_huart2("Voltage:%.2f,Current:%.2f,Power:%.2f\r\n", 10000.0f, 0.50f, 5000.0f);
      }
    }
    /* 无按钮按下 - 显示实时测量值 */
    else
    {
      /* 获取并显示电压、电流和功率 */
      Get_Vol(); // 获取电压
      Get_Cur(); // 获取电流
      Get_Pow(); // 获取功率
      Show_CC(); // 显示测量结果

      /* 电压范围检查(9V-10V) */
      if ((((float)CC.voltage_V + ((float)CC.voltage_mV / 100)) * 500) <= 9000 ||
          (((float)CC.voltage_V + ((float)CC.voltage_mV / 100)) * 500) >= 10000)
      {
        /* 超出范围 - 设置错误指示灯 */
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
      }
      else
      {
        /* 正常范围 - 设置正常指示灯 */
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
      }
    }
    /* 切换LED状态(心跳指示) */
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
    /* 延时200ms */
    HAL_Delay(200);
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
/**
 * @brief GPIO外部中断回调函数
 *
 * 当GPIO外部中断触发时，此函数会被调用。
 *
 * @param GPIO_Pin 触发中断的GPIO引脚编号
 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == GPIO_PIN_14)
  {
    Delay_us(20000);
    if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_14) == 0)
    {
      flag_button_3 = 0;
      flag_button_2 = 0;
      flag_button_1 = 1;
      flag_button = !flag_button;
    }
  }
  if (GPIO_Pin == GPIO_PIN_3)
  {
    Delay_us(20000);
    if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_3) == 0)
    {
      flag_button_3 = 0;
      flag_button_2 = 1;
      flag_button_1 = 0;
    }
  }
  if (GPIO_Pin == GPIO_PIN_15)
  {
    Delay_us(20000);

    if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_15) == 0)
    {
      flag_button_3 = 1;
      flag_button_2 = 0;
      flag_button_1 = 0;
    }
    // 调用中断服务函数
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
