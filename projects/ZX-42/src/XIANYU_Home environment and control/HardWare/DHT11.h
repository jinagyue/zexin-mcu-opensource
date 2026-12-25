#ifndef __DHT11_H
#define __DHT11_H


#include "main.h"

/* 读取 DHT11 温湿度，成功返回 1，失败返回 0 */
uint8_t DHT11_Read(float *temperature, float *humidity);
/* 面向智能家居业务层的包装接口 */
uint8_t dht11_read_data(float *temperature_c, float *humidity_percent);

#endif
