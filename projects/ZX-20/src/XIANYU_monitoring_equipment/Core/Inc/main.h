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
#include "INA226.h"           // INA226电流电压传感器
#include "vibration_sensor.h" // 振动传感器
#include "infrared_sensor.h"  // 红外传感器
#include "GPS.h"              // GPS定位模块
#include "Serial.h"           // 串口通信
#include "ocv.h"
#include <stdbool.h>
#include <string.h>
/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */
  extern uint8_t Data[5];

  // 设备状态枚举
  typedef enum
  {
    EQUIPMENT_STATUS_NORMAL = 0,  // 正常运行
    EQUIPMENT_STATUS_STOPPED,     // 设备停机
    EQUIPMENT_STATUS_MOVING,      // 非法移动
    EQUIPMENT_STATUS_INTRUSION,   // 入侵检测
    EQUIPMENT_STATUS_ENVIRONMENT, // 环境安全报警
  } EquipmentStatus_t;

  // 报警类型枚举
  typedef enum
  {
    ALARM_TYPE_NONE = 0,       // 无报警
    ALARM_TYPE_EQUIPMENT_STOP, // 设备停机报警
    ALARM_TYPE_ILLEGAL_MOVE,   // 非法移动报警
    ALARM_TYPE_INTRUSION,      // 入侵报警
    ALARM_TYPE_ENVIRONMENT,    // 环境安全报警
  } AlarmType_t;
/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

  void UART_IDLECallBack(UART_HandleTypeDef *huart);

  // extern IMU_Parameter IMU_Data;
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
