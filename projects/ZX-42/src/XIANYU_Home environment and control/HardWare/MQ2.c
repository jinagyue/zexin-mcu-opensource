#include "MQ2.h"

#include <stddef.h>
#include <math.h>

/**
 * @brief  将单次/平均 ADC 值转换为烟雾浓度 PPM 值
 * @param  adc_value: 传入的 ADC 值 (0 ~ 4095)
 * @retval 烟雾浓度 (PPM)
 */
float MQ2_ADC_To_PPM(uint16_t adc_value)
{
  float Vol;
  float RS;
  float ppm;

  // 防止除以 0 的异常保护
  if (adc_value == 0)
    adc_value = 1;

  // 1. 计算传感器输出电压
  Vol = ((float)adc_value * MQ2_VREF) / MQ2_ADC_RESOLUTION;

  // 保护机制，防止电压等于或超过基准电压导致 RS 计算出现负数或除零
  if (Vol >= MQ2_VREF)
    Vol = MQ2_VREF - 0.001f;
  if (Vol <= 0.0f)
    Vol = 0.001f;

  // 2. 根据电压计算传感器当前电阻 RS
  // 根据原代码公式推导: RS = (VREF - Vol) / (Vol * RL)
  RS = (MQ2_VREF - Vol) / (Vol * MQ2_RL);

  // 3. 根据 RS/R0 比例计算 PPM (基于幂函数拟合)
  // 原代码公式: ppm = pow(11.5428 * R0 / RS, 0.6549)
  ppm = powf(11.5428f * MQ2_R0 / RS, 0.6549f);

  return ppm;
}

/**
 * @brief  计算 DMA 缓冲区中数据的平均 PPM 值
 * @param  adc_buffer: DMA 数组首地址
 * @param  len: 采集点数
 * @retval 烟雾浓度 (PPM)
 */
float MQ2_Buffer_To_PPM(uint16_t *adc_buffer, uint16_t len)
{
  uint32_t sum = 0;

  if (len == 0 || adc_buffer == NULL)
    return 0.0f;

  // 累加所有 ADC 值
  for (uint16_t i = 0; i < len; i++)
  {
    sum += adc_buffer[i];
  }

  // 计算平均 ADC 值
  uint16_t avg_adc = sum / len;

  // 转换为 PPM
  return MQ2_ADC_To_PPM(avg_adc);
}
