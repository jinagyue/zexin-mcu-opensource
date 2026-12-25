#ifndef __VIBRATION_SENSOR_H
#define __VIBRATION_SENSOR_H

#include "main.h"
#include <stdint.h>
#include <stdbool.h>

// 振动传感器配置
#define VIBRATION_SENSOR_GPIO_PORT GPIOA
#define VIBRATION_SENSOR_PIN GPIO_PIN_6 // 使用PA6作为振动传感器输入

// 振动传感器状态定义
typedef enum
{
    VIBRATION_STATUS_NONE = 0,
    VIBRATION_STATUS_DETECTED,
    VIBRATION_STATUS_MOVING,
} VibrationStatus_t;

/**
 * @brief 初始化振动传感器
 */
void VibrationSensor_Init(void);

/**
 * @brief 读取振动传感器状态
 * @return 振动传感器状态
 */
VibrationStatus_t VibrationSensor_Read(void);

/**
 * @brief 检测设备是否正在移动
 * @return true表示设备正在移动，false表示静止
 */
bool VibrationSensor_IsMoving(void);

#endif
