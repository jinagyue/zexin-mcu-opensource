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
#define TS_READ_TIMES 50 // 土壤湿度ADC循环读取次数

// 定义安全阈值
#define CO2_THRESHOLD_MAX 1000   // CO2浓度上限(ppm)
#define NH3_THRESHOLD_MAX 50     // 氨气浓度上限(ppm)
#define TEMPERATURE_MIN 15       // 温度下限(℃)
#define TEMPERATURE_MAX 35       // 温度上限(℃)
#define HUMIDITY_MIN 40          // 湿度下限(%)
#define HUMIDITY_MAX 80          // 湿度上限(%)
#define LIGHT_INTENSITY_MIN 5000 // 光照强度下限(lux)

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
uint8_t  key1_flag, key2_flag, wifi_flag;
uint8_t mode;
char json_buffer[200];
float LIght;
uint32_t ADC_Vlue[1];
uint16_t Humidity;
// 小风扇控制逻辑
static uint8_t fan_state = 0; // 0:关闭 1:开启
// 加热片控制逻辑
static uint8_t heater_state = 0; // 0:关闭 1:开启
// 加湿器控制逻辑
static uint8_t humidifier_state = 0; // 0:关闭 1:开启
// 补光灯控制逻辑
static uint8_t light_state = 0; // 0:关闭 1:开启
// 报警状态
static uint8_t alarm_state = 0; // 0:正常 1:报警
// 蜂鸣器状态
static uint8_t buzzer_state = 0; // 0:关闭 1:开启
float NH3;
uint8_t uart3RxBuf[10];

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
  // 控制风扇
  if (fan_state)
  {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
  }
  else
  {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
  }

  // 控制加热片
  if (heater_state)
  {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET);
  }
  else
  {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
  }

  // 控制加湿器 (PB0)
  if (humidifier_state)
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);
  }
  else
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
  }

  // 控制补光灯 (PB1)
  if (light_state)
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET);
  }
  else
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET);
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
 * @brief  环境控制逻辑
 * @param  None
 * @retval None
 */
void EnvironmentControl(void)
{
  // 检查是否需要报警
  if (gasData.co2 > CO2_THRESHOLD_MAX || NH3 > NH3_THRESHOLD_MAX ||
      Data[2] > TEMPERATURE_MAX || Data[0] > HUMIDITY_MAX)
  {
    alarm_state = 1;  // 触发报警
    buzzer_state = 1; // 启动蜂鸣器
  }
  else
  {
    alarm_state = 0;  // 解除报警
    buzzer_state = 0; // 关闭蜂鸣器
  }

  // 控制逻辑
  // 当CO2浓度或氨气浓度超过正常范围时，启动风扇
  // 或者当温度、湿度超过上限时也启动风扇
  if (gasData.co2 > CO2_THRESHOLD_MAX || NH3 > NH3_THRESHOLD_MAX ||
      Data[2] > TEMPERATURE_MAX || Data[0] > HUMIDITY_MAX)
  {
    fan_state = 1;
  }
  // 当温度、湿度、CO2都正常时，关闭风扇
  else if (Data[2] >= TEMPERATURE_MIN && Data[2] <= (TEMPERATURE_MAX - 2) &&
           Data[0] >= HUMIDITY_MIN && Data[0] <= (HUMIDITY_MAX - 5) &&
           gasData.co2 <= 800)
  {
    fan_state = 0;
  }

  // 当温度低于正常范围时，启动加热片
  if (Data[2] < TEMPERATURE_MIN)
  {
    heater_state = 1;
  }
  else if (Data[2] > (TEMPERATURE_MIN + 2))
  { // 防止频繁启停，增加2度滞后
    heater_state = 0;
  }

  // 当湿度低于正常范围时，启动加湿器
  if (Data[0] < HUMIDITY_MIN)
  {
    humidifier_state = 1;
  }
  else if (Data[0] > (HUMIDITY_MIN + 5))
  { // 防止频繁启停，增加5%滞后
    humidifier_state = 0;
  }

  // 当光照强度低于正常范围时，开启补光灯
  if (LIght < LIGHT_INTENSITY_MIN)
  {
    light_state = 1;
  }
  else if (LIght > (LIGHT_INTENSITY_MIN + 500))
  { // 防止频繁启停，增加500lux滞后
    light_state = 0;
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
  MX_USART3_UART_Init();
  /* USER CODE BEGIN 2 */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET); // 初始化蜂鸣器引脚
  OLED_Init();

  BH1750_Init();

  HAL_ADC_Start_DMA(&hadc1, ADC_Vlue, 1);
  HAL_TIM_Base_Start_IT(&htim3);
  __HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);           // 打开串口空闲中断
  HAL_UART_Receive_DMA(&huart2, Uart2.RxBuf, RX_MAXLEN); // 串口DMA接收数据
  __HAL_UART_ENABLE_IT(&huart3, UART_IT_IDLE);           // 打开串口空闲中断
  HAL_UART_Receive_DMA(&huart3, Uart3.RxBuf, RX_MAXLEN); // 串口DMA接收数据
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {

    DHT_Read();
    NH3 = MQ135_GetNH3Concentration();
    LIght = LIght_Intensity();
		if (Key_Check(KEY_2, KEY_SINGLE))
		{
				key2_flag = !key2_flag;
		}
		else if(Key_Check(KEY_2,KEY_DOUBLE))
		{
			mode=!mode;
		}
		if(mode)
		{
			if(key2_flag)
			{
				HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
				HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
				HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
				HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET);
			}
			else
			{
				HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET);
				HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
				HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);
				HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET);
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
      OLED_Printf(0, 0, OLED_8X16, "光照强度:%.1fLUX ", LIght);
      OLED_Printf(0, 16, OLED_8X16, "NH3:%.1fPPM ", NH3);

      OLED_Update();
    }
    else
    {
      OLED_Clear();
      OLED_Printf(0, 0, OLED_8X16, "温度:%d度 ", Data[2]);
      OLED_Printf(0, 16, OLED_8X16, "湿度:%d%% ", Data[0]);
      OLED_Printf(0, 32, OLED_8X16, "CO2浓度:%dppm ", gasData.co2);
      OLED_Printf(0, 48, OLED_8X16, "TVOC浓度:%dppb ", gasData.tvoc);
      if (wifi_flag)
        OLED_Printf(78, 0, OLED_8X16, "WIFI");
			if (mode)
        OLED_Printf(78, 16, OLED_8X16, "hand");
			else
				OLED_Printf(78, 16, OLED_8X16, "auto");
      OLED_Update();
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
    if (Uart3.RxFlag == 1) // 接收完数据 串口不定长接受数据
    {
      Uart3.RxFlag = 0;
      ParseGasSensorData(Uart3.RxBuf, &gasData);

      Serial_BUF_Clear((char *)Uart3.RxBuf, Uart3.RxLen);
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
  if (htim->Instance == TIM3)
  {
    //		int len = snprintf(json_buffer, sizeof(json_buffer),
    //                       "{"
    //                       "\"temperature\":%d,"
    //                       "\"humidity\":%d,"
    //                       "\"co2\":%d,"
    //                       "\"tvoc\":%d,"
    //                       "\"luminosity\":%.1f,"
    //                       "\"Soil\":%d,"
    //                       "\"pressure\":%.1f,"
    //                       "\"altitude\":%.1f"
    //                       "}",
    //                       Data[2], Data[0], CO2Data, TVOCData,LIght,Humidity,BMP_Pressure / 1000,BMP_Altitude);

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
