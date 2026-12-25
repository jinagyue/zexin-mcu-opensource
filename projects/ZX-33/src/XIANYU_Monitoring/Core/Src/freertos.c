/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * File Name          : freertos.c
 * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
extern Uart_Tpye_t Uart1;
extern Uart_Tpye_t Uart2;
float Temper;
int SMV;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
uint32_t ADC_Value[3]; // 存储ADC采样值的数组
float co_ppm;          // C0浓度
float MQ2;             // MQ2浓度
uint16_t O2_Votage;    // 传感器输出电压的adc
uint16_t O2Value;      // 氧气浓度
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
#include <math.h>

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for Sensor_TASK */
osThreadId_t Sensor_TASKHandle;
const osThreadAttr_t Sensor_TASK_attributes = {
    .name = "Sensor_TASK",
    .stack_size = 256 * 4,
    .priority = (osPriority_t)osPriorityNormal,
};
/* Definitions for Blood_oxygen */
osThreadId_t Blood_oxygenHandle;
const osThreadAttr_t Blood_oxygen_attributes = {
    .name = "Blood_oxygen",
    .stack_size = 512 * 4,
    .priority = (osPriority_t)osPriorityNormal,
};
/* Definitions for myTimer01 */
osTimerId_t myTimer01Handle;
const osTimerAttr_t myTimer01_attributes = {
    .name = "myTimer01"};
/* Definitions for myMutex01 */
osMutexId_t myMutex01Handle;
const osMutexAttr_t myMutex01_attributes = {
    .name = "myMutex01"};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void app_Sensor_TASK(void *argument);
void app_Blood_oxygen(void *argument);
void Callback01(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
 * @brief  FreeRTOS initialization
 * @param  None
 * @retval None
 */
void MX_FREERTOS_Init(void)
{
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */
  /* Create the mutex(es) */
  /* creation of myMutex01 */
  myMutex01Handle = osMutexNew(&myMutex01_attributes);

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* Create the timer(s) */
  /* creation of myTimer01 */
  myTimer01Handle = osTimerNew(Callback01, osTimerPeriodic, NULL, &myTimer01_attributes);

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of Sensor_TASK */
  Sensor_TASKHandle = osThreadNew(app_Sensor_TASK, NULL, &Sensor_TASK_attributes);

  /* creation of Blood_oxygen */
  Blood_oxygenHandle = osThreadNew(app_Blood_oxygen, NULL, &Blood_oxygen_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */
}

/* USER CODE BEGIN Header_app_Sensor_TASK */
/**
 * @brief  Function implementing the Sensor_TASK thread.
 * @param  argument: Not used
 * @retval None
 */
/* USER CODE END Header_app_Sensor_TASK */
void app_Sensor_TASK(void *argument)
{
  /* USER CODE BEGIN app_Sensor_TASK */
  // 使用DMA方式启动ADC采样
  HAL_ADC_Start_DMA(&hadc1, ADC_Value, 3);
  // 初始化OLED显示屏
  OLED_Init();
  // 在OLED上显示初始化信息
  OLED_Printf(10, 16, OLED_8X16, "正在初始化中!");
  // 再次显示初始化信息
  OLED_Printf(10, 32, OLED_8X16, "正在初始化中!");
  // 更新OLED显示
  OLED_Update();
  // 清除OLED屏幕
  OLED_Clear();
  // 初始化DS18B20传感器
  DS18B20_ConvertT();
  // 延时1秒
  HAL_Delay(1000);

  // 打开串口空闲中断
  __HAL_UART_ENABLE_IT(&huart1, UART_IT_IDLE);
  // 串口DMA接收数据
  HAL_UART_Receive_DMA(&huart1, Uart1.RxBuf, RX_MAXLEN);
  // 打开串口空闲中断
  __HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);
  // 串口DMA接收数据
  HAL_UART_Receive_DMA(&huart2, Uart2.RxBuf, RX_MAXLEN);
  // 启动定时器3的中断
  HAL_TIM_Base_Start_IT(&htim3);
  // 初始化BMP280传感器
  BMP280_sensor_init();
  // 启动定时器01
  osTimerStart(myTimer01Handle, 10000);

  /* Infinite loop */
  for (;;)
  {
    // 如果需要发送数据
    if (flag_send == 1)
    {
      // 重置发送标志
      flag_send = 0;
      // 格式化JSON字符串
      int len = snprintf(json_buffer, sizeof(json_buffer),
                         "{"
                         "\"pressure\":%.2fkPa,"
                         "\"temperature\":%.2fC,"
                         "\"humidity\":%d%%,"
                         "\"heart_rate\":%d/min,"
                         "\"spo2\":%d%%,"
                         "\"co\":%.2fppm,"
                         "\"smoke\":%.2fppm,"
                         "\"o2\":%.1f%%"
                         "}\r\n",
                         BMP_Pressure / 1000, Temper, Data[0],
                         (int)(heart / 3), (uint32_t)SpO2, co_ppm, MQ2, (float)O2Value / 10);
      // 通过串口2发送JSON数据
      Serial_Printf_huart2("%s", json_buffer);
    }

    // 进入临界区
    taskENTER_CRITICAL();
    // 获取DS18B20温度
    Temper = Ds18b20_Get_Temp();
    // 读取DHT传感器数据
    DHT_Read();
    // 退出临界区
    taskEXIT_CRITICAL();
    // 读取BMP280传感器数据
    BMP280_sensor();
    // 获取CO浓度
    co_ppm = MQ7_GetPPM();
    // 获取烟雾浓度
    MQ2 = MQ2_GetPPM();
    // 获取氧气传感器ADC值
    O2_Votage = Get_Adc_Average(100); // mv
    // 计算氧气浓度
    O2Value = (O2_Votage - 0) * 209 / (2222 - 0);
    // 调整氧气浓度显示值
    if (O2Value <= 211 && O2Value >= 207)
    {
      O2Value = 209;
    }
    // 打印氧气ADC值
    printf("O2_Votage:  %d \r\n", O2_Votage);
    // 打印氧气浓度
    printf("O2Value:  %.1f\r\n", (float)O2Value / 10);
    // 打印CO、MQ2和氧气浓度
    printf("CO: %.2f ppm MQ2: %.2fppm O2:%d%%\r\n", co_ppm, MQ2, ADC_Value[2]);

    // 清除OLED屏幕
    OLED_Clear();
    // 如果报警状态为true
    if (alarm_state)
    {
      // 显示心率、血氧、体温和温湿度信息
      OLED_Printf(0, 0, OLED_8X16, "心率:%d/min", (int)(heart / 3));
      OLED_Printf(0, 16, OLED_8X16, "血氧:%d%%", (uint32_t)SpO2);
      OLED_Printf(0, 32, OLED_8X16, "体温:%.2f℃", Temper);
      OLED_Printf(0, 48, OLED_8X16, "温湿度:%d℃ %d%%", Data[2], Data[0]);
    }
    // 如果报警状态为false
    else
    {
      // 显示气压、CO、O2和烟雾浓度信息
      OLED_Printf(0, 0, OLED_8X16, "气压:%.2fkPa", BMP_Pressure / 1000);
      OLED_Printf(0, 16, OLED_8X16, "CO:%.2fppm", co_ppm);
      OLED_Printf(0, 32, OLED_8X16, "O2:%.1f%%", (float)O2Value / 10);
      OLED_Printf(0, 48, OLED_8X16, "烟雾:%.2fppm", MQ2);
    }
    // 更新OLED显示
    OLED_Update();

    // 如果串口2有数据接收
    if (Uart2.RxFlag == 1)
    {
      // 重置接收标志
      Uart2.RxFlag = 0;
      // 处理接收数据
      // printf("Uart2.RxBuf=%s\r\n", Uart2.RxBuf);
      // 清除接收缓冲区
      Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxLen);
    }

    // 传感器阈值检测与报警控制
    if ((BMP_Pressure / 1000) < 80.0 || (BMP_Pressure / 1000) > 105.0 ||
        Temper < 5.0 || Temper > 35.0 || Data[0] < 30 || Data[0] > 80 ||
        ((uint32_t)SpO2 < 90 && (uint32_t)SpO2 != 0) || (int)(heart / 3) > 100 ||
        co_ppm > 30 || MQ2 > 10.0 || O2Value < 20)
    {
      // 报警
      Beep(0);
    }
    else
    {
      // 停止报警
      Beep(1);
    }

    // 切换LED状态
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
    // 延时100毫秒
    osDelay(100);
  }
  /* USER CODE END app_Sensor_TASK */
}

/* USER CODE BEGIN Header_app_Blood_oxygen */
/**
 * @brief Function implementing the Blood_oxygen thread.
 * @param argument: Not used
 * @retval None
 */
/* USER CODE END Header_app_Blood_oxygen */
void app_Blood_oxygen(void *argument)
{
  /* USER CODE BEGIN app_Blood_oxygen */

  // 重启max30102
  Max30102_reset(); // 重启max30102
  // 配置max30102
  MAX30102_Config(); // 配置max30102
  // printf("MAX30102初始化完成\n");

  /* Infinite loop */
  for (;;)
  {

    // 执行血液循环检测函数
    blood_Loop();

    // 延时100毫秒
    osDelay(100);
  }
  /* USER CODE END app_Blood_oxygen */
}

/* Callback01 function */
void Callback01(void *argument)
{
  /* USER CODE BEGIN Callback01 */
  alarm_state = !alarm_state;
  /* USER CODE END Callback01 */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */
// void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
//{
//   if (htim->Instance == TIM3)
//   {
//     int len = snprintf(json_buffer, sizeof(json_buffer),
//                        "{"
//                        "\"Temper\":%.2f,"
//                        "\"heart\":%d,"
//                        "\"SpO2\":%d,"
//											 "\"latitude\":%.2f,"
//                        "\"longitude\":%.2f,"
//                        "\"altitude\":%.2f,"
//                        "\"Fall_down\":%d"
//                        "}",
//                        Temper,heart,(uint32_t)SpO2,gps.latitude,gps.longitude,gps.altitude,Fall_down);

//    Serial_Printf_huart2("%s", json_buffer);
//  }
//}
/* USER CODE END Application */
