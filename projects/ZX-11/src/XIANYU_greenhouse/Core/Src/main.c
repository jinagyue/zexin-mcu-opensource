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

#define TS_READ_TIMES 50 // 土壤湿度ADC循环读取次数
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
uint8_t key1_flag, key2_flag,wifi_flag;
char json_buffer[200];
float LIght;
uint32_t ADC_Vlue[1];
uint16_t Humidity;
// 小风扇控制逻辑
static uint8_t fan_state = 0; // 0:关闭 1:开启
// 加热片控制逻辑
static uint8_t heater_state = 0; // 0:关闭 1:开启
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
uint16_t TS_GetData(void)
{
  uint32_t tempData = 0;
  for (uint8_t i = 0; i < TS_READ_TIMES; i++)
  {
    tempData += ADC_Vlue[0];
    HAL_Delay(1);
  }

  tempData /= TS_READ_TIMES;
  return 100 - (float)tempData / 40.96;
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
  MX_I2C2_Init();
  MX_TIM3_Init();
  MX_TIM4_Init();
  MX_ADC1_Init();
  /* USER CODE BEGIN 2 */
	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
  OLED_Init();
  BMP280_sensor_init();
  BH1750_Init();
	TVOC_Init();
  HAL_ADC_Start_DMA(&hadc1, ADC_Vlue, 1);
	HAL_TIM_Base_Start_IT(&htim3);
	__HAL_UART_ENABLE_IT(&huart2,UART_IT_IDLE);//打开串口空闲中断 
	HAL_UART_Receive_DMA(&huart2, Uart2.RxBuf, RX_MAXLEN); //串口DMA接收数据
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {

    DHT_Read();
    BMP280_sensor();
    LIght = LIght_Intensity();
    Humidity = TS_GetData();
		TVOC_DISPLAY();
		if (Key_Check(KEY_2, KEY_SINGLE))
    {
			key2_flag=!key2_flag;
			if(key2_flag)
			{
				HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET);
				HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
			}
			else
			{
				HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
				HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
			}
    }
    if (!heater_state)
    {
      // 加热片当前关闭，判断是否需要启动
      if (Data[2] <= 15)
      {
        // 温度<=15℃直接启动
        heater_state = 1;
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET); // 启动加热片
      }
      else if (Data[2] <= 18 && LIght <= 5000)
      {
        // 温度<=18℃且光照<=5000lux启动
        heater_state = 1;
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET); // 启动加热片
      }
    }
    else
    {
      // 加热片当前开启，判断是否需要关闭
      if (Data[2] >= 20)
      {
        // 温度>=20℃关闭
        heater_state = 0;
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET); // 关闭加热片
      }
    }

    if (!fan_state)
    {
      // 风扇当前关闭，判断是否需要启动
      if (Data[2] >= 30)
      {
        // 温度>=30℃启动
        fan_state = 1;
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET); // 启动风扇
      }
      else if (Data[0] >= 85)
      {
        // 湿度>=85%启动
        fan_state = 1;
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET); // 启动风扇
      }
    }
    else
    {
      // 风扇当前开启，判断是否需要关闭
      if (Data[2] <= 28 && Data[0] <= 75 )
      {
        // 温度<=28℃ 且 湿度<=75% 且 CO2浓度
        fan_state = 0;
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET); // 关闭风扇
      }
    }

    if (Key_Check(KEY_1, KEY_SINGLE))
    {
      key1_flag = !key1_flag;
    }
    if (Key_Check(KEY_2, KEY_SINGLE))
    {
      key2_flag = 1;
    }
    if (key1_flag)
    {
      OLED_Clear();
      OLED_Printf(0, 0, OLED_8X16, "光照强度:%.1fLUX ", LIght);
      OLED_Printf(0, 16, OLED_8X16, "土壤湿度:%d%% ", Humidity);
      OLED_Printf(0, 32, OLED_8X16, "CO2浓度:%dppm ", CO2Data);
      OLED_Printf(0, 48, OLED_8X16, "TVOC浓度:%dppb ",TVOCData);
			
      OLED_Update();
    }
    else
    {
      OLED_Clear();
      OLED_Printf(0, 0, OLED_8X16, "温度:%d度 ", Data[2]);
      OLED_Printf(0, 16, OLED_8X16, "湿度:%d%% ", Data[0]);
      OLED_Printf(0, 32, OLED_8X16, "大气压强:%.1fkPa ", BMP_Pressure / 1000);
      OLED_Printf(0, 48, OLED_8X16, "海拔高度:%.2fm ", BMP_Altitude);
			if(wifi_flag)
				OLED_Printf(78, 0, OLED_8X16, "WIFI");
      OLED_Update();
    }
		if(Uart2.RxFlag == 1)//接收完数据 串口不定长接受数据
		{
			Uart2.RxFlag=0; 
			
			 if (strncmp((char *)Uart2.RxBuf, "WIFI=", 5) == 0)
			{
        // 2. 检查等号后面是否为'1'（索引5的位置）
        // 同时确保字符串有效（避免越界）
        if (Uart2.RxBuf[5] == '1')
        {
            wifi_flag = 1;  // 解析到WIFI=1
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
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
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
	if(htim->Instance==TIM3)
	{
		int len = snprintf(json_buffer, sizeof(json_buffer),
                       "{"
                       "\"temperature\":%d,"
                       "\"humidity\":%d,"
                       "\"co2\":%d,"
                       "\"tvoc\":%d,"
                       "\"luminosity\":%.1f,"
                       "\"Soil\":%d,"
                       "\"pressure\":%.1f,"
                       "\"altitude\":%.1f"
                       "}",
                       Data[2], Data[0], CO2Data, TVOCData,LIght,Humidity,BMP_Pressure / 1000,BMP_Altitude);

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
