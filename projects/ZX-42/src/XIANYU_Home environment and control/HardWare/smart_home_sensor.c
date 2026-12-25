#include "smart_home_sensor.h"

#include <string.h>

#include "adc.h"
#include "BHT1750.h"
#include "DHT11.h"
#include "MQ2.h"
#include "smart_home_filter.h"

/* 不同传感器按不同时间片采样，兼顾响应性与总线负载 */
#define SMART_HOME_FAST_SAMPLE_PERIOD_MS   200U
#define SMART_HOME_LIGHT_SAMPLE_PERIOD_MS  1000U
#define SMART_HOME_DHT11_SAMPLE_PERIOD_MS  2500U
#define SMART_HOME_MQ2_FILTER_ALPHA        0.18f

/* 人体红外输入口 */
#define SMART_HOME_PIR_PORT                GPIOA
#define SMART_HOME_PIR_PIN                 GPIO_PIN_0

/* 模块内部状态：最近采样时间、ADC DMA 缓冲和滤波器实例 */
static uint32_t s_last_fast_sample_ms = 0U;
static uint32_t s_last_light_sample_ms = 0U;
static uint32_t s_last_dht11_sample_ms = 0U;
static uint32_t s_adc_dma_value = 0U;
static low_pass_filter_t s_mq2_filter;

void smart_home_sensor_init(home_sensor_data_t *sensor_data)
{
    if (sensor_data != NULL)
    {
        /* 先清空外部传感器数据结构 */
        (void)memset(sensor_data, 0, sizeof(*sensor_data));
    }

    /* 初始化 MQ-2 PPM 滤波器 */
    low_pass_filter_init(&s_mq2_filter, SMART_HOME_MQ2_FILTER_ALPHA);

    /* 启动 ADC 校准与 DMA 连续采样。
     * 当前只搬运 1 个 ADC 值，即 MQ2 模拟量通道的最新结果。 */
    (void)HAL_ADCEx_Calibration_Start(&hadc1);
    (void)HAL_ADC_Start_DMA(&hadc1, &s_adc_dma_value, 1U);

    /* BH1750 若初始化成功，则标记为有效 */
    if ((sensor_data != NULL) && (bh1750_init() == HAL_OK))
    {
        sensor_data->bh1750_valid = 1U;
    }
}

void smart_home_sensor_update(home_sensor_data_t *sensor_data, uint32_t now_ms)
{
    uint16_t adc_code;
    float mq2_ppm;
    float light_lux;
    float temperature_c;
    float humidity_percent;

    if (sensor_data == NULL)
    {
        return;
    }

    if ((s_last_fast_sample_ms == 0U) ||
        ((now_ms - s_last_fast_sample_ms) >= SMART_HOME_FAST_SAMPLE_PERIOD_MS))
    {
        s_last_fast_sample_ms = now_ms;
        /* 读取 ADC DMA 最新值，并更新 MQ-2 浓度与人体状态。
         * 这里的 MQ2_ADC_To_PPM() 负责工程量换算，low_pass_filter_apply() 负责抑制抖动。 */
        adc_code = (uint16_t)s_adc_dma_value;
        mq2_ppm = MQ2_ADC_To_PPM(adc_code);
        sensor_data->mq2_ppm = low_pass_filter_apply(&s_mq2_filter, mq2_ppm);
        sensor_data->mq2_adc = adc_code;
        sensor_data->presence_detected =
            (HAL_GPIO_ReadPin(SMART_HOME_PIR_PORT, SMART_HOME_PIR_PIN) == GPIO_PIN_SET) ? 1U : 0U;
    }

    if ((s_last_light_sample_ms == 0U) ||
        ((now_ms - s_last_light_sample_ms) >= SMART_HOME_LIGHT_SAMPLE_PERIOD_MS))
    {
        s_last_light_sample_ms = now_ms;
        /* 周期性读取光照值，失败则拉低有效标志 */
        if (bh1750_read_lux(&light_lux) == HAL_OK)
        {
            /* BH1750 输出为浮点 lux，这里转为整数便于显示与上报 */
            sensor_data->light_lux = (uint16_t)light_lux;
            sensor_data->bh1750_valid = 1U;
        }
        else
        {
            sensor_data->bh1750_valid = 0U;
        }
    }

    if ((s_last_dht11_sample_ms == 0U) ||
        ((now_ms - s_last_dht11_sample_ms) >= SMART_HOME_DHT11_SAMPLE_PERIOD_MS))
    {
        s_last_dht11_sample_ms = now_ms;
        /* DHT11 读取频率不能过高，因此单独限频 */
        if (dht11_read_data(&temperature_c, &humidity_percent) != 0U)
        {
            /* 读取成功后刷新温湿度值并置有效标志。
             * 后续温湿度自动控制和高温报警都依赖这两个值。 */
            sensor_data->temperature_c = temperature_c;
            sensor_data->humidity_percent = humidity_percent;
            sensor_data->dht11_valid = 1U;
        }
        else
        {
            /* 读取失败时仅清有效标志，由控制层决定是否告警 */
            sensor_data->dht11_valid = 0U;
        }
    }
}
