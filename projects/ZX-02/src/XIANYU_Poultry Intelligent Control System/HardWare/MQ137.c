#include "MQ137.h"
#include <math.h>
#include <stddef.h>  // 添加这一行来解决 NULL 报错
/**
 * @brief  将ADC值转换为电压
 */
static float ADC_To_Voltage(float adc_val)
{
  return adc_val * (MQ137_VREF / MQ137_ADC_RES);
}

/**
 * @brief  计算环境空气中的基础 Ro 值
 * @param  adc_avg_value: 多次采样平均后的ADC值
 * @retval 计算得出的 Ro 值
 */
float MQ137_Find_Ro(float adc_avg_value)
{
  float sensor_volt;
  float rs_air;
  float ro_val;

  // 转换为电压
  sensor_volt = ADC_To_Voltage(adc_avg_value);

  // 防止除以0
  if (sensor_volt <= 0.0f)
  {
    sensor_volt = 0.001f;
  }

  // 计算洁净空气中的 Rs
  rs_air = ((MQ137_VREF * MQ137_RL) / sensor_volt) - MQ137_RL;

  // MQ137 (HANWEI) 的洁净空气中 Rs/Ro 约为 3.6
  // 注意: 如果是 Winsen 传感器，此处除数应改为 1.0
  ro_val = rs_air / 3.6f;

  return ro_val;
}

/**
 * @brief  获取氨气浓度并进行温湿度补偿
 * @param  adc_value: 当前ADC采样值
 * @param  temperature: 实时温度
 * @param  rh: 实时湿度
 * @param  pResult: 存放结果的指针
 */
void MQ137_Get_PPM(uint32_t adc_value, float temperature, float rh, MQ137_Result_t *pResult)
{
  float multipier = 1.0f;

  if (pResult == NULL)
    return;

  // 1. 获取电压并计算当前 Rs
  pResult->voltage = ADC_To_Voltage((float)adc_value);

  if (pResult->voltage <= 0.0f)
    pResult->voltage = 0.001f;

  pResult->rs = ((MQ137_VREF * MQ137_RL) / pResult->voltage) - MQ137_RL;

  // 2. 计算 20℃, 33% RH 环境下的标准 Ratio (Rs/Ro)
  pResult->ratio = pResult->rs / MQ137_RO_DEFAULT;

  // 3. 计算温湿度补偿乘数 (Multiplier)
  if (rh < RH85_VAL)
  {
    // 使用 33% RH 补偿公式
    if (pResult->ratio < T33_RATIO1)
    {
      multipier = (T33_M1 * temperature) + T33_B1;
    }
    else if (pResult->ratio < T33_RATIO2)
    {
      multipier = (T33_M2 * temperature) + T33_B2; // 修正了原代码的笔误，将 t33b3 改为 t33b2
    }
    else
    {
      multipier = (T33_M3 * temperature) + T33_B3;
    }
  }
  else
  {
    // 使用 85% RH 补偿公式
    if (pResult->ratio < T85_RATIO1)
    {
      multipier = (T85_M1 * temperature) + T85_B1;
    }
    else if (pResult->ratio < T85_RATIO2)
    {
      multipier = (T85_M2 * temperature) + T85_B3; // 保持原代码逻辑
    }
    else
    {
      multipier = (T85_M3 * temperature) + T85_B3;
    }
  }

  // 应用补偿
  pResult->ratio *= multipier;

  // 防止 ratio 为负数或极小值导致 log10 报错
  if (pResult->ratio <= 0.0f)
    pResult->ratio = 0.001f;

  // 4. 计算常规 PPM
  pResult->ppm = pow(10.0f, ((log10(pResult->ratio) - MQ137_B) / MQ137_M));

  // 5. 使用分段图表 (HANWEI 数据手册) 计算 MOS PPM
  if (pResult->ratio < MOS_RATIO1)
  {
    pResult->mos_ppm = pow(10.0f, ((log10(pResult->ratio) - MOS_B1) / MOS_M1));
  }
  else if (pResult->ratio <= MOS_RATIO2)
  {
    pResult->mos_ppm = pow(10.0f, ((log10(pResult->ratio) - MOS_B2) / MOS_M2));
  }
  else
  {
    pResult->mos_ppm = pow(10.0f, ((log10(pResult->ratio) - MOS_B3) / MOS_M3));
  }
}
