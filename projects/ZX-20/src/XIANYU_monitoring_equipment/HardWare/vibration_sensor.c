#include "vibration_sensor.h"
#include "gpio.h"

/**
 * @brief 初始化振动传感器
 */
void VibrationSensor_Init(void)
{
    // GPIO引脚已由MX_GPIO_Init()初始化
}

/**
 * @brief 读取振动传感器状态
 * @return 振动传感器状态
 */
VibrationStatus_t VibrationSensor_Read(void)
{
    if(HAL_GPIO_ReadPin(VIBRATION_SENSOR_GPIO_PORT, VIBRATION_SENSOR_PIN) == GPIO_PIN_SET)
    {
        return VIBRATION_STATUS_DETECTED;
    }
    else
    {
        return VIBRATION_STATUS_NONE;
    }
}

/**
 * @brief 检测设备是否正在移动
 * @return true表示设备正在移动，false表示静止
 */
bool VibrationSensor_IsMoving(void)
{
    // 如果检测到振动，则认为设备在移动
    return (VibrationSensor_Read() == VIBRATION_STATUS_DETECTED);
}
