#ifndef __DHT11_H
#define __DHT11_H


#include "main.h"

uint8_t DHT11_Read(float* temperature, float* humidity);
uint8_t DHT11_Check(void);
#endif
