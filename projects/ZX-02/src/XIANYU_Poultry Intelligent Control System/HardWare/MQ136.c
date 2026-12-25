#include "MQ136.h"
#include <stddef.h>  // 添加这一行来解决 NULL 报错
#include <math.h>

static float MQ136_ADCToVoltage(float adc_value)
{
  return adc_value * (MQ136_VREF / MQ136_ADC_RES);
}

float MQ136_Find_Ro(float adc_avg_value)
{
  float sensor_voltage = MQ136_ADCToVoltage(adc_avg_value);
  float rs_air;

  if (sensor_voltage <= 0.0f)
  {
    sensor_voltage = 0.001f;
  }

  rs_air = ((MQ136_VREF * MQ136_RL) / sensor_voltage) - MQ136_RL;
  return rs_air / MQ136_RATIO_CLEAN_AIR;
}

void MQ136_Get_PPM(uint32_t adc_value, float ro_value, MQ136_Result_t *pResult)
{
  if (pResult == NULL)
  {
    return;
  }

  if (ro_value <= 0.0f)
  {
    ro_value = MQ136_RO_DEFAULT;
  }

  pResult->voltage = MQ136_ADCToVoltage((float)adc_value);
  if (pResult->voltage <= 0.0f)
  {
    pResult->voltage = 0.001f;
  }

  pResult->rs = ((MQ136_VREF * MQ136_RL) / pResult->voltage) - MQ136_RL;
  pResult->ratio = pResult->rs / ro_value;

  if (pResult->ratio <= 0.0f)
  {
    pResult->ratio = 0.001f;
  }

  pResult->ppm = MQ136_A * powf(pResult->ratio, MQ136_B);
  if (pResult->ppm < 0.0f)
  {
    pResult->ppm = 0.0f;
  }
}
