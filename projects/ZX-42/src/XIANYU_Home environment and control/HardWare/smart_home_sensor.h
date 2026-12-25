#ifndef SMART_HOME_SENSOR_H
#define SMART_HOME_SENSOR_H

#include "smart_home_types.h"

/* 初始化传感器采样模块，包括 ADC、滤波器与 I2C 传感器 */
void smart_home_sensor_init(home_sensor_data_t *sensor_data);
/* 按时间片更新所有环境数据 */
void smart_home_sensor_update(home_sensor_data_t *sensor_data, uint32_t now_ms);

#endif /* SMART_HOME_SENSOR_H */
