/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.h
 * @brief          : Header for main.c file.
 *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "i2c.h"
#include "usart.h"
#include "gpio.h"
#include "Serial.h"
#include "Delay.h"
#include "OLED.h"
#include "tim.h"
#include "DS18B20.h"
#include "MAX30102.h"
#include "blood.h"
#include "DHT11.h"
#include "adc.h"
#include "MQ.h"
#include "MyI2C.h"
#include "FreeRTOS.h"
#include "task.h"
#include "cmsis_os.h"
#include "BMP280.h"
#include "O2.h"
/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */
  extern uint8_t Data[5];       // Data存储读取的温湿度信息
  extern uint32_t ADC_Value[3]; // 存储ADC采样值的数组
  void UART2_IDLECallBack(UART_HandleTypeDef *huart);
  void UART_IDLECallBack(UART_HandleTypeDef *huart);
/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */
  extern uint8_t flag_oled, alarm_state, flag_send;
  extern int SMV;
  extern char json_buffer[200];
  extern int heart;
  extern float SpO2;
  extern float Temper;
  extern float MQ2, co_ppm;
	extern double BMP_Pressure, BMP_Temperature, BMP_Altitude;
// extern IMU_Parameter IMU_Data;
/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */
#define Beep(x) HAL_GPIO_WritePin(GPIOA, GPIO_PIN_12, (GPIO_PinState)x)
/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
