#ifndef __BH1750_H
#define __BH1750_H

#include "main.h"

/* 初始化 BH1750 并切换到连续高精度测量模式 */
HAL_StatusTypeDef bh1750_init(void);
/* 读取当前光照值，单位 lux */
HAL_StatusTypeDef bh1750_read_lux(float *light_lux);
/* 检查 BH1750 是否在线 */
uint8_t BH1750_TestConnection(void);

/* 兼容旧工程接口，避免已有调用点失效 */
void BH1750_Init(void);
float LIght_Intensity(void);

#endif
