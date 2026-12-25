#ifndef __INFRARED_SENSOR_H
#define __INFRARED_SENSOR_H

#include "main.h"
#include <stdint.h>
#include <stdbool.h>

// 红外传感器配置
#define INFRARED_SENSOR_GPIO_PORT GPIOA
#define INFRARED_SENSOR_PIN GPIO_PIN_7 // 使用PA7作为红外传感器输入

// 红外传感器状态定义
typedef enum
{
    INFRARED_DOOR_CLOSED = 0, // 舱门关闭（红外信号被遮挡）
    INFRARED_DOOR_OPENED,     // 舱门打开（红外信号未被遮挡）
} InfraredStatus_t;

/**
 * @brief 初始化红外传感器
 */
void InfraredSensor_Init(void);

/**
 * @brief 读取红外传感器状态
 * @return 红外传感器状态
 */
InfraredStatus_t InfraredSensor_Read(void);

/**
 * @brief 检测舱门是否被非法打开
 * @return true表示舱门被打开，false表示舱门关闭
 */
bool InfraredSensor_IsDoorOpened(void);

#endif
