#ifndef __JW01_H
#define __JW01_H


#include "main.h"
// 定义气体浓度结构体（用于存储解析结果）
typedef struct {
    uint32_t tvoc;    // TVOC浓度 (mg/cm³)
    uint32_t ch2o;    // 甲醛(CH2O)浓度 (mg/cm³)
    uint32_t co2;     // 二氧化碳(CO2)浓度 (mg/cm³)
    uint8_t check; // 校验结果：1-成功，0-失败
}GasConcentration;

extern GasConcentration gasData;
void ParseGasSensorData(const uint8_t *rxBuf, uint16_t len, GasConcentration *result);
#endif
