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
#include "max30102.h"
#include "MAX30102.h"
#include "algorithm.h"
#include "blood.h"
#include "string.h"
#include "Key.h"
#include "MPU6050.h"
#include <math.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
// 调用外部变量
#define FSR402_READ_TIMES 50
extern int heart;
extern float SpO2;
extern IMU_Parameter IMU_Data;
extern Uart_Tpye_t Uart2;
uint32_t ADC_Value[1];
uint8_t wifi_flag = 0;
// 工作模式定义
typedef enum
{
  MODE_NORMAL = 0, // 正常模式（显示姿态、温度）
  MODE_HEART_SPO2, // 心率血氧测量模式
  MODE_PRESSURE    // 压力显示模式
} WorkMode_t;

WorkMode_t g_work_mode = MODE_NORMAL; // 当前工作模式

// ==================== 跌倒检测配置 ====================
#define FALL_ANGLE_THRESHOLD 50.0f // 姿态角阈值（度），超过此值判定为倒地姿态
#define FALL_CONFIRM_TIME 500      // 跌倒确认时间（ms），持续倒地姿态才报警
#define FALL_ALARM_DURATION 3000   // 报警持续时间（ms）

// ==================== 压力检测配置 ====================
#define PRESSURE_THRESHOLD 3000    // 压力阈值，超过此值认为压力过大
#define PRESSURE_CONFIRM_TIME 2000 // 压力过大确认时间（ms），持续超过阈值才报警
#define PRESSURE_ALARM_DURATION 3000 // 压力报警持续时间（ms）

uint8_t g_fall_detected = 0;    // 跌倒检测标志
uint32_t g_fall_alarm_tick = 0; // 跌倒报警计时
uint8_t g_pressure_exceeded = 0;    // 压力过大检测标志
uint32_t g_pressure_alarm_tick = 0; // 压力报警计时

// 蜂鸣器控制宏（PB7）
#define BEEP_ON() HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET)
#define BEEP_OFF() HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET)

// ==================== WiFi数据上传配置 ====================
char json_buffer[256];      // JSON数据缓冲区
float g_temperature = 0.0f; // 全局温度变量
uint16_t g_pressure = 0;    // 全局压力变量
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
 * @brief 压力过大检测函数
 * @note  当压力超过阈值且持续一段时间则触发报警
 */
void Pressure_Exceed_Detection(void)
{
  static uint32_t pressure_start_tick = 0;
  static uint8_t pressure_over_threshold = 0;

  // 检测压力是否超过阈值
  if (g_pressure > PRESSURE_THRESHOLD)
  {
    if (!pressure_over_threshold)
    {
      // 首次检测到压力过大，开始计时
      pressure_over_threshold = 1;
      pressure_start_tick = HAL_GetTick();
    }
    else
    {
      // 持续超过确认时间，判定为压力过大
      if ((HAL_GetTick() - pressure_start_tick) > PRESSURE_CONFIRM_TIME && !g_pressure_exceeded)
      {
        g_pressure_exceeded = 1;
        g_pressure_alarm_tick = HAL_GetTick();
      }
    }
  }
  else
  {
    // 压力恢复正常，重置检测
    pressure_over_threshold = 0;
  }

  // 报警处理
  if (g_pressure_exceeded)
  {
    // 报警持续时间内蜂鸣器响
    if ((HAL_GetTick() - g_pressure_alarm_tick) < PRESSURE_ALARM_DURATION)
    {
      // 间歇报警（300ms响，300ms停）
      if (((HAL_GetTick() - g_pressure_alarm_tick) / 300) % 2 == 0)
      {
        BEEP_ON();
      }
      else
      {
        BEEP_OFF();
      }
    }
    else
    {
      // 报警结束
      BEEP_OFF();
      g_pressure_exceeded = 0;
    }
  }
}

/**
 * @brief 跌倒检测函数
 * @note  仅基于姿态角检测，当roll或pitch超过阈值且持续一段时间则判定为跌倒
 */
void Fall_Detection(void)
{
  static uint32_t fall_start_tick = 0;
  static uint8_t angle_exceeded = 0;

  // 获取姿态角绝对值
  float roll_abs = (IMU_Data.roll > 0) ? IMU_Data.roll : -IMU_Data.roll;
  float pitch_abs = (IMU_Data.pitch > 0) ? IMU_Data.pitch : -IMU_Data.pitch;

  // 检测姿态角是否超过阈值
  if (roll_abs > FALL_ANGLE_THRESHOLD || pitch_abs > FALL_ANGLE_THRESHOLD)
  {
    if (!angle_exceeded)
    {
      // 首次检测到姿态异常，开始计时
      angle_exceeded = 1;
      fall_start_tick = HAL_GetTick();
    }
    else
    {
      // 持续超过确认时间，判定为跌倒
      if ((HAL_GetTick() - fall_start_tick) > FALL_CONFIRM_TIME && !g_fall_detected)
      {
        g_fall_detected = 1;
        g_fall_alarm_tick = HAL_GetTick();
      }
    }
  }
  else
  {
    // 姿态恢复正常，重置检测
    angle_exceeded = 0;
  }

  // 报警处理
  if (g_fall_detected)
  {
    // 报警持续时间内蜂鸣器响
    if ((HAL_GetTick() - g_fall_alarm_tick) < FALL_ALARM_DURATION)
    {
      // 间歇报警（500ms响，500ms停）
      if (((HAL_GetTick() - g_fall_alarm_tick) / 500) % 2 == 0)
      {
        BEEP_ON();
      }
      else
      {
        BEEP_OFF();
      }
    }
    else
    {
      // 报警结束
      BEEP_OFF();
      g_fall_detected = 0;
    }
  }
}

/**
 * @brief 按键处理函数
 */
void Key_Process(void)
{
  // KEY1 单击：切换心率血氧测量模式
  if (Key_Check(KEY_1, KEY_SINGLE))
  {
    if (g_work_mode == MODE_NORMAL)
    {
      g_work_mode = MODE_HEART_SPO2;
      printf("进入心率血氧测量模式\n");

      // 先更新OLED界面，再进行测量
      OLED_Printf(0, 0, OLED_8X16, "[Heart/SpO2]    ");
      OLED_Printf(0, 16, OLED_8X16, "Measuring...    ");
      OLED_Printf(0, 32, OLED_8X16, "Please wait     ");
      OLED_Printf(0, 48, OLED_8X16, "KEY1:Exit       ");
      OLED_Update();
    }
    else
    {
      g_work_mode = MODE_NORMAL;
      printf("退出心率血氧测量模式\n");
    }
  }

  // KEY2 单击：切换到压力显示界面
  if (Key_Check(KEY_2, KEY_SINGLE))
  {
    if (g_work_mode == MODE_PRESSURE)
    {
      g_work_mode = MODE_NORMAL;
      printf("退出压力显示模式\n");
    }
    else
    {
      g_work_mode = MODE_PRESSURE;
      printf("进入压力显示模式\n");
    }
  }
}

/**
 * @brief  读取FSR402传感器数据
 * @param  无
 * @return FSR402传感器值（0-4095）
 */
uint16_t FSR402_GetData(void)
{

  uint32_t tempData = 0;
  for (uint8_t i = 0; i < FSR402_READ_TIMES; i++)
  {
    tempData += ADC_Value[0];
    HAL_Delay(5);
  }

  tempData /= FSR402_READ_TIMES;
  return 4095 - (uint16_t)tempData;
}
/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void)
{

  /* USER CODE BEGIN 1 */

  float Temper = 0.0f;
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
  MX_I2C1_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM4_Init();
  MX_I2C2_Init();
  MX_TIM3_Init();
  MX_ADC1_Init();
  /* USER CODE BEGIN 2 */

  // 1. 初始化外设
  OLED_Init();
  __HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);           // 打开串口空闲中断
  HAL_UART_Receive_DMA(&huart2, Uart2.RxBuf, RX_MAXLEN); // 串口DMA接收数据
  HAL_ADC_Start_DMA(&hadc1, ADC_Value, 1);
  HAL_TIM_Base_Start_IT(&htim3); // 启动定时器3

  MPU6050_Init();
  mpu_dmp_init();

  Max30102_reset();  // 重启max30102
  MAX30102_Config(); // 配置max30102
  printf("MAX30102初始化完成\n");
  printf("KEY1: 切换心率血氧模式, KEY2: 清除跌倒报警\n");

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // 处理按键输入
    Key_Process();

    // 始终运行姿态检测（用于跌倒检测）
    Get_Angle();

    // 跌倒检测（始终运行）
    Fall_Detection();
    
    // 压力检测（始终运行）
    Pressure_Exceed_Detection();

    // 根据工作模式执行不同任务
    if (g_work_mode == MODE_HEART_SPO2)
    {
      // ========== 心率血氧测量模式 ==========
      blood_Loop();
			OLED_Clear();
      // 显示心率血氧数据
      OLED_Printf(0, 0, OLED_8X16, "[Heart/SpO2]    ");
      OLED_Printf(0, 16, OLED_8X16, "HR: %3d bpm   ", heart);
      OLED_Printf(0, 32, OLED_8X16, "SpO2: %2d %%   ", (int)SpO2);
      OLED_Printf(0, 48, OLED_8X16, "KEY1:Exit       ");
    }
    else if (g_work_mode == MODE_PRESSURE)
    {
      // ========== 压力显示模式 ==========
      g_pressure = FSR402_GetData(); // 更新全局压力变量
			OLED_Clear();
      // 显示压力数据
      OLED_Printf(0, 0, OLED_8X16, "[Pressure]      ");
      OLED_Printf(0, 16, OLED_8X16, "ADC: %4d       ", g_pressure);
      OLED_Printf(0, 32, OLED_8X16, "Percent: %3d%%  ", g_pressure * 100 / 4095);
      OLED_Printf(0, 48, OLED_8X16, "KEY2:Exit       ");
      
      // 在压力模式下也进行压力检测
      Pressure_Exceed_Detection();
    }
    else
    {
      // ========== 正常监测模式 ==========
      DS18B20_ConvertT();
      Temper = Ds18b20_Get_Temp();
      g_temperature = Temper;        // 更新全局温度变量
      g_pressure = FSR402_GetData(); // 更新全局压力变量（后台持续采集）
			OLED_Clear();
      // 显示姿态信息
      MPU6050_Serial(); // 显示roll和pitch在0,0和0,16位置

      // 显示温度
      OLED_Printf(0, 32, OLED_8X16, "温度:%.1fC ", Temper);
      if (wifi_flag)
        OLED_Printf(90, 32, OLED_8X16, "WIFI");
      // 显示跌倒状态或操作提示
      if (g_fall_detected)
      {
        OLED_Printf(0, 48, OLED_8X16, "!! FALL !!    ");
      }
      else if (g_pressure_exceeded)
      {
        OLED_Printf(0, 48, OLED_8X16, "!! PRESSURE !! ");
      }
      else
      {
        OLED_Printf(0, 48, OLED_8X16, "K1:HR K2:Press");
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
    // 刷新显示
    OLED_Update();

    // 状态指示灯翻转
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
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
    // 发送老年人健康监测数据到WiFi模块
    snprintf(json_buffer, sizeof(json_buffer),
             "{"
             "\"temperature\":%.1f,"
             "\"heart_rate\":%d,"
             "\"spo2\":%d,"
             "\"pressure\":%d,"
             "\"roll\":%.1f,"
             "\"pitch\":%.1f,"
             "\"fall_detected\":%d"
             "}",
             g_temperature,
             heart,
             (int)SpO2,
             g_pressure * 100 / 4095,
             IMU_Data.roll,
             IMU_Data.pitch,
             g_fall_detected);

    Serial_Printf_huart2("%s", json_buffer);
  }
}

// 你的 HAL_GPIO_EXTI_Callback 可以保留为空，因为我们在 main 中使用的是轮询模式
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
