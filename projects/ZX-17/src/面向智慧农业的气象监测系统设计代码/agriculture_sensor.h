#ifndef AGRICULTURE_SENSOR_H                    /* 头文件宏保护 */
#define AGRICULTURE_SENSOR_H

#include "agriculture_data.h"                   /* 引入传感器采集结果全局变量 */

void agriculture_sensor_init(void);             /* 初始化 ADC DMA 和数字传感器 */
void agriculture_sensor_update(uint32_t now_ms);/* 按周期更新传感器数据 */
uint16_t agriculture_sensor_get_rain_ao(void);  /* 获取雨滴 AO 原始值 */
uint8_t agriculture_sensor_get_rain_percent(void); /* 获取降雨强度百分比 */
uint16_t agriculture_sensor_get_soil_ao(void);  /* 获取土壤湿度 AO 原始值 */
uint8_t agriculture_sensor_get_soil_percent(void); /* 获取土壤湿度百分比 */

#endif /* AGRICULTURE_SENSOR_H */
