#ifndef __MQ2_H
#define __MQ2_H

#include <stdint.h>

/*********************************************************
 * 说明：MQ-2 烟雾传感器数据转换驱动 (HAL库/无硬件依赖版)
 * 适用于已在应用层实现 ADC+DMA 采集的场景
 *********************************************************/

/* 传感器计算相关参数定义 (根据实际硬件模块调整) */
// ADC 分辨率，STM32 默认为 12 位 (即 4096)
#define MQ2_ADC_RESOLUTION 4096.0f

// 传感器供电/基准电压 (原代码为5V。注意：若STM32 ADC参考电压为3.3V，请改为3.3f)
#define MQ2_VREF 5.0f

// 传感器模块上的负载电阻 RL 的值 (原代码公式中推算为 0.5，单位可能是 kΩ)
#define MQ2_RL 0.5f

// 传感器在洁净空气中的校准电阻值 R0
#define MQ2_R0 6.64f

/**
 * @brief  将原始 ADC 值转换为烟雾浓度 PPM 值
 * @param  adc_value: ADC 采集到的原始数值 (0~4095)
 * @retval 计算出的 PPM 值 (float)
 */
float MQ2_ADC_To_PPM(uint16_t adc_value);

/**
 * @brief  (可选) 多次采样求平均后再转换 PPM，适用于需要软件滤波的场景
 * @param  adc_buffer: 存储 ADC 值的数组指针 (例如 DMA 缓冲区)
 * @param  len: 数组长度
 * @retval 计算出的平均 PPM 值 (float)
 */
float MQ2_Buffer_To_PPM(uint16_t *adc_buffer, uint16_t len);

#endif /* __MQ2_H */
