#ifndef __WATER_H
#define __WATER_H

#include "main.h"
#include "adc.h"

// ===================== 水位传感器配置 =====================
/**
 * @brief 水位传感器参考电压选择
 *  0x01: 5V供电（参考电压5000mV）
 *  0x00: 3.3V供电（参考电压3300mV）
 */
#define WATER_REF_VOLTAGE_FUNCTION 0x00

/**
 * @brief 传感器灵敏度（ADC满量程值）
 *  12位ADC满量程 = 4096
 */
#define WATER_SENSITIVITY_FUNCTION 4096

/**
 * @brief 最大水位量程(mm)
 *  根据实际传感器量程设定
 */
#define WATER_LEVEL_FUNCTION 60

/**
 * @brief ADC采样滤波次数
 */
#define WATER_SAMPLE_COUNT 10

// ===================== 水位传感器结构体 =====================
typedef struct
{
    uint32_t adcx;           /**< ADC采样累加值 */
    float voltage;           /**< 换算水位电压(mV) */
    uint16_t wat_Refvol;     /**< 参考电压(mV) */
    float adc_avg;           /**< ADC采样滤波平均值 */
    uint16_t sensitivity;    /**< 灵敏度(ADC满量程) */
    uint8_t max_water_level; /**< 最大水位量程(mm) */
    float water_level;       /**< 实际水位(mm) */
} Water_TypeDef;

// ===================== 函数声明 =====================

/**
 * @brief  水位传感器参数初始化
 */
void Water_Init(void);

/**
 * @brief  获取当前水位值
 * @param  adc_dma_value  ADC DMA缓冲区中对应通道的值
 * @return 水位值(mm)
 */
float Water_GetLevel(uint32_t adc_dma_value);

/**
 * @brief  获取水位传感器ADC原始值（DMA方式）
 * @return ADC原始值(0~4095)
 */
uint32_t Water_GetADC_Raw(void);

/**
 * @brief  获取当前水位结构体（用于调试查看详细参数）
 * @return 水位结构体指针
 */
Water_TypeDef *Water_GetInfo(void);

#endif /* __WATER_H */
