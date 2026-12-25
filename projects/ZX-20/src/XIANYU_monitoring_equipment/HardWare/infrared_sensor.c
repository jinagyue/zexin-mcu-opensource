#include "infrared_sensor.h"
#include "gpio.h"

/**
 * @brief 初始化红外传感器
 */
void InfraredSensor_Init(void)
{
    // GPIO引脚已由MX_GPIO_Init()初始化
    // 红外传感器连接到PA1
}

/**
 * @brief 读取红外传感器状态
 * @return 红外传感器状态
 */
InfraredStatus_t InfraredSensor_Read(void)
{
    if (HAL_GPIO_ReadPin(INFRARED_SENSOR_GPIO_PORT, INFRARED_SENSOR_PIN) == GPIO_PIN_SET)
    {
        // 引脚为低电平表示检测到红外信号，即舱门关闭
        return INFRARED_DOOR_CLOSED;
    }
    else
    {
        // 引脚为高电平表示未检测到红外信号，即舱门打开
        return INFRARED_DOOR_OPENED;
    }
}

/**
 * @brief 检测舱门是否被非法打开
 * @return true表示舱门被打开，false表示舱门关闭
 */
bool InfraredSensor_IsDoorOpened(void)
{
    return (InfraredSensor_Read() == INFRARED_DOOR_OPENED);
}
