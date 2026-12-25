#include "Water.h"
#include "Delay.h"

// ===================== 模块内部变量 =====================
static Water_TypeDef wat;

// ===================== ADC DMA缓冲区（外部定义） =====================
extern uint32_t ADC_Value[1]; // ADC DMA缓冲区：[0]=PB1水位传感器(CH9)

/**
 * @brief  水位传感器参数初始化
 * @note   根据宏定义配置参考电压、灵敏度、量程等参数
 */
void Water_Init(void)
{
    wat.adcx = 0;
    wat.voltage = 0;
    wat.adc_avg = 0;

#if (WATER_REF_VOLTAGE_FUNCTION == 0x01)
    wat.wat_Refvol = 5000; // 5V供电
#elif (WATER_REF_VOLTAGE_FUNCTION == 0x00)
    wat.wat_Refvol = 3300; // 3.3V供电
#endif

    wat.sensitivity = WATER_SENSITIVITY_FUNCTION;
    wat.max_water_level = WATER_LEVEL_FUNCTION;
    wat.water_level = 0;
}

/**
 * @brief  获取当前水位值
 * @param  adc_dma_value  ADC DMA缓冲区中对应通道的值
 * @return 水位值(mm)
 *
 * @note   使用DMA连续采集方式，传入当前ADC缓冲区值
 *         电压 = ADC值 * 参考电压 / 灵敏度(满量程)
 *         水位 = (电压 / 参考电压) * 最大量程
 */
float Water_GetLevel(uint32_t adc_dma_value)
{
    wat.adc_avg = (float)adc_dma_value;

    // 换算电压(mV)
    wat.voltage = (float)((wat.adc_avg * wat.wat_Refvol) / wat.sensitivity);

    // 换算水位(mm)
    wat.water_level = (float)((wat.voltage / wat.wat_Refvol) * wat.max_water_level);

    return wat.water_level;
}

/**
 * @brief  获取水位传感器ADC原始值
 * @return ADC原始值(0~4095)
 */
uint32_t Water_GetADC_Raw(void)
{
    return ADC_Value[0];
}

/**
 * @brief  获取水位结构体指针（调试用）
 * @return 水位结构体指针
 */
Water_TypeDef *Water_GetInfo(void)
{
    return &wat;
}
