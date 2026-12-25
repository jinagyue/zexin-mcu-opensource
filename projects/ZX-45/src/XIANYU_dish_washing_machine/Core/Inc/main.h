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
extern "C"
{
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

  // ===== 智能洗碗机系统状态枚举 =====
  typedef enum
  {
    WASH_STATE_IDLE = 0,    // 待机状态
    WASH_STATE_FILLING,     // 加水中（舵机180°）
    WASH_STATE_WATER_CHECK, // 检测水位
    WASH_STATE_HEATING,     // 加热中
    WASH_STATE_WASHING,     // 洗碗中（电机运转）
    WASH_STATE_DRAINING,    // 排水中（舵机0°）
    WASH_STATE_DRAIN_CHECK, // 检测是否排空
    WASH_STATE_DRYING,      // 烘干中（风扇）
    WASH_STATE_STERILIZING, // 消毒中（UV灯）
    WASH_STATE_COMPLETE,    // 洗碗完成
    WASH_STATE_PAUSED,      // 暂停状态
    WASH_STATE_ERROR,       // 异常状态
  } WashState_t;

  // ===== 报警类型枚举 =====
  typedef enum
  {
    ALARM_NONE = 0,       // 无报警
    ALARM_WATER_OVERFLOW, // 水位过高
    ALARM_TEMP_OVER,      // 温度过高
    ALARM_TIMEOUT,        // 流程超时
  } AlarmType_t;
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
