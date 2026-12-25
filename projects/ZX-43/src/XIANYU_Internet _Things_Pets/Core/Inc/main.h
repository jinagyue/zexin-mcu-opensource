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
#include <stdbool.h>
#include "math.h"
#include "OLED.h"
#include "Key.h"
#include "threshold_setting.h"
#include "Serial.h"
#include <string.h>
/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */
  extern uint8_t Data[5];

  // ===== 宠物投喂系统模式枚举 =====
  typedef enum
  {
    PET_MODE_AUTO = 0, // 自动模式（定时投喂 + 自动加水）
    PET_MODE_MANUAL,   // 手动模式（按键/远程控制投食加水）
  } PetMode_t;

  // ===== 投喂状态机枚举 =====
  typedef enum
  {
    FEED_IDLE = 0,   // 空闲
    FEED_OPENING,    // 舵机打开投食口
    FEED_DISPENSING, // 正在投食（等待重量达标）
    FEED_CLOSING,    // 舵机关闭投食口
  } FeedState_t;

  // ===== 报警类型枚举 =====
  typedef enum
  {
    ALARM_NONE = 0,  // 无报警
    ALARM_LOW_FOOD,  // 食物不足
    ALARM_LOW_WATER, // 水位过低
    ALARM_HIGH_TEMP, // 温度过高
  } PetAlarmType_t;
/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

  void UART_IDLECallBack(UART_HandleTypeDef *huart);

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */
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
