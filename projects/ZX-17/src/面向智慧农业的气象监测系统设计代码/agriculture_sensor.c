#include "agriculture_sensor.h"                  /* 传感器采集业务接口 */

#include "DS18B20.h"                             /* DS18B20 土壤温度驱动 */
#include "DHT11.h"                               /* DHT11 空气温湿度驱动 */
#include "S12SD_ultraviolet.h"                   /* 紫外线 ADC 等级换算驱动 */
#include "adc.h"                                 /* CubeMX 生成的 ADC 句柄 */
#include "agriculture_filter.h"                  /* 一阶低通滤波器 */
#include "BMP_Sensor.h"                          /* BMP180/BMP280 气压传感器适配层 */

#define AGRI_ADC_CHANNEL_COUNT 4U                 /* ADC DMA 扫描通道数量 */
#define AGRI_ADC_UV_INDEX 0U                      /* DMA 缓冲索引 0：PA0 紫外线 */
#define AGRI_ADC_RAIN_INDEX 1U                    /* DMA 缓冲索引 1：PA1 雨滴 */
#define AGRI_ADC_SOIL_INDEX 2U                    /* DMA 缓冲索引 2：PA4 土壤湿度 */
#define AGRI_ADC_WIND_INDEX 3U                    /* DMA 缓冲索引 3：PA5 模拟风速 */
#define AGRI_ADC_MAX_VALUE 4095.0f                /* STM32F103 12 位 ADC 最大码值 */
#define AGRI_WIND_MAX_MS 30.0f                    /* 风速模拟量满量程映射到 30 m/s */
#define AGRI_FAST_SAMPLE_PERIOD_MS 200U           /* ADC 模拟量刷新周期 */
#define AGRI_DHT11_SAMPLE_PERIOD_MS 1000U         /* DHT11 采样周期 */
#define AGRI_DS18B20_SAMPLE_PERIOD_MS 1000U       /* DS18B20 采样周期 */
#define AGRI_BMP_SAMPLE_PERIOD_MS 1000U           /* BMP 气压传感器采样周期 */
#define AGRI_ANALOG_FILTER_ALPHA 0.22f            /* 一阶滤波系数，越小越平滑 */

static uint32_t s_adc_dma_buffer[AGRI_ADC_CHANNEL_COUNT]; /* ADC DMA 循环写入的原始数据缓存 */
static agriculture_filter_t s_rain_filter;               /* 雨滴百分比滤波器 */
static agriculture_filter_t s_soil_filter;               /* 土壤湿度百分比滤波器 */
static agriculture_filter_t s_wind_filter;               /* 风速滤波器 */
static uint32_t s_last_fast_sample_ms = 0U;               /* 上一次 ADC 快速采样处理时间 */
static uint32_t s_last_dht11_sample_ms = 0U;              /* 上一次 DHT11 采样时间 */
static uint32_t s_last_ds18b20_sample_ms = 0U;            /* 上一次 DS18B20 采样时间 */
static uint32_t s_last_bmp_sample_ms = 0U;                /* 上一次 BMP 采样时间 */

static uint8_t agriculture_percent_from_adc(uint16_t adc_code, uint8_t invert) /* ADC 码值换算为 0~100 百分比 */
{
    float value = (float)adc_code * 100.0f / AGRI_ADC_MAX_VALUE; /* 正向百分比 */

    if (invert != 0U)                                      /* 雨滴/土壤模块常见为越湿电压越低 */
    {
        value = 100.0f - value;                           /* 反向后数值越大表示越湿/雨越强 */
    }

    if (value < 0.0f)                                      /* 防止异常码值导致负数 */
    {
        value = 0.0f;
    }
    else if (value > 100.0f)                               /* 限幅到百分比最大值 */
    {
        value = 100.0f;
    }

    return (uint8_t)(value + 0.5f);                        /* 四舍五入为整数百分比 */
}

static float agriculture_wind_from_adc(uint16_t adc_code) /* ADC 码值线性换算为风速 */
{
    return ((float)adc_code * AGRI_WIND_MAX_MS) / AGRI_ADC_MAX_VALUE; /* 0~4095 对应 0~30m/s */
}

void agriculture_sensor_init(void)                         /* 初始化传感器采集模块 */
{
    agriculture_filter_init(&s_rain_filter, AGRI_ANALOG_FILTER_ALPHA); /* 初始化雨滴滤波 */
    agriculture_filter_init(&s_soil_filter, AGRI_ANALOG_FILTER_ALPHA); /* 初始化土壤湿度滤波 */
    agriculture_filter_init(&s_wind_filter, AGRI_ANALOG_FILTER_ALPHA); /* 初始化风速滤波 */

    DQ_GPIO_Init();                                        /* 初始化 DS18B20 单总线 GPIO */
    g_ds18b20_valid = (Ds18b20_Init() == 0U) ? 1U : 0U;    /* 初始化 DS18B20 并记录是否成功 */
    g_bmp280_valid = bmp_sensor_init() ? 1U : 0U;          /* 初始化当前 BMP 模块并记录是否成功 */

    (void)HAL_ADCEx_Calibration_Start(&hadc1);             /* 启动 ADC 校准，提高模拟量精度 */
    (void)HAL_ADC_Start_DMA(&hadc1, s_adc_dma_buffer, AGRI_ADC_CHANNEL_COUNT); /* 开启 ADC+DMA 循环采样 */
}

void agriculture_sensor_update(uint32_t now_ms)            /* 周期更新所有传感器数据 */
{
    float air_temp;                                        /* DHT11 读取到的空气温度 */
    float air_humi;                                        /* DHT11 读取到的空气湿度 */
    float soil_temp;                                       /* DS18B20 读取到的土壤温度 */
    bmp_sensor_data_t bmp_data;                            /* BMP 温度/气压数据结构 */
    uint16_t uv_adc;                                       /* 紫外线 ADC 原始值 */
    uint16_t rain_adc;                                     /* 雨滴 ADC 原始值 */
    uint16_t soil_adc;                                     /* 土壤湿度 ADC 原始值 */
    uint16_t wind_adc;                                     /* 风速 ADC 原始值 */
    float rain_percent;                                    /* 滤波后的降雨百分比 */
    float soil_percent;                                    /* 滤波后的土壤湿度百分比 */
    float wind_ms;                                         /* 滤波后的风速 */

    if ((s_last_fast_sample_ms == 0U) ||                   /* 首次立即处理 ADC */
        ((now_ms - s_last_fast_sample_ms) >= AGRI_FAST_SAMPLE_PERIOD_MS)) /* 到达 ADC 处理周期 */
    {
        s_last_fast_sample_ms = now_ms;                    /* 更新时间戳 */
        uv_adc = (uint16_t)s_adc_dma_buffer[AGRI_ADC_UV_INDEX];       /* 取 PA0 紫外线原始值 */
        rain_adc = (uint16_t)s_adc_dma_buffer[AGRI_ADC_RAIN_INDEX];   /* 取 PA1 雨滴原始值 */
        soil_adc = (uint16_t)s_adc_dma_buffer[AGRI_ADC_SOIL_INDEX];   /* 取 PA4 土壤湿度原始值 */
        wind_adc = (uint16_t)s_adc_dma_buffer[AGRI_ADC_WIND_INDEX];   /* 取 PA5 风速原始值 */

        rain_percent = agriculture_filter_apply(&s_rain_filter,       /* 对雨滴百分比做滤波 */
                                                (float)agriculture_percent_from_adc(rain_adc, 1U));
        soil_percent = agriculture_filter_apply(&s_soil_filter,       /* 对土壤湿度百分比做滤波 */
                                                (float)agriculture_percent_from_adc(soil_adc, 1U));
        wind_ms = agriculture_filter_apply(&s_wind_filter, agriculture_wind_from_adc(wind_adc)); /* 对风速做滤波 */

        g_uv_adc = uv_adc;                                 /* 保存紫外线原始 ADC，供调试页/上报使用 */
        g_uv_index = Get_Ultraviolet_Intensity(uv_adc);    /* 保存紫外线等级 */
        g_rain_adc = rain_adc;                             /* 保存雨滴原始 ADC */
        g_rain_percent = (uint8_t)(rain_percent + 0.5f);   /* 保存降雨百分比 */
        g_soil_adc = soil_adc;                             /* 保存土壤湿度原始 ADC */
        g_soil_humidity_percent = (uint8_t)(soil_percent + 0.5f); /* 保存土壤湿度百分比 */
        g_wind_adc = wind_adc;                             /* 保存风速原始 ADC */
        g_wind_speed_ms = wind_ms;                         /* 保存换算后的风速 */
    }

    if ((s_last_dht11_sample_ms == 0U) ||                  /* 首次立即读取 DHT11 */
        ((now_ms - s_last_dht11_sample_ms) >= AGRI_DHT11_SAMPLE_PERIOD_MS)) /* 到达 DHT11 周期 */
    {
        s_last_dht11_sample_ms = now_ms;                   /* 更新时间戳 */
        if (dht11_read_data(&air_temp, &air_humi) != 0U)   /* 读取空气温湿度 */
        {
            g_air_temperature_c = air_temp;                /* 保存空气温度 */
            g_air_humidity_percent = air_humi;             /* 保存空气湿度 */
            g_dht11_valid = 1U;                            /* 标记 DHT11 数据有效 */
        }
        else
        {
            g_dht11_valid = 0U;                            /* 读取失败，控制层会触发 SENSOR 报警 */
        }
    }

    if ((s_last_ds18b20_sample_ms == 0U) ||                /* 首次立即读取 DS18B20 */
        ((now_ms - s_last_ds18b20_sample_ms) >= AGRI_DS18B20_SAMPLE_PERIOD_MS)) /* 到达 DS18B20 周期 */
    {
        s_last_ds18b20_sample_ms = now_ms;                 /* 更新时间戳 */
        if (Ds18b20_ReadTemp(&soil_temp))                  /* 读取土壤温度 */
        {
            g_soil_temperature_c = soil_temp;              /* 保存土壤温度 */
            g_ds18b20_valid = 1U;                          /* 标记 DS18B20 数据有效 */
        }
        else
        {
            g_ds18b20_valid = 0U;                          /* 读取失败，控制层会触发 SENSOR 报警 */
        }
    }

    if ((s_last_bmp_sample_ms == 0U) ||                    /* 首次立即读取 BMP */
        ((now_ms - s_last_bmp_sample_ms) >= AGRI_BMP_SAMPLE_PERIOD_MS)) /* 到达 BMP 周期 */
    {
        s_last_bmp_sample_ms = now_ms;                     /* 更新时间戳 */
        if (bmp_sensor_read(&bmp_data))                    /* 读取气压和 BMP 内部温度 */
        {
            g_bmp_temperature_c = bmp_data.temperature_c;  /* 保存 BMP 内部温度 */
            g_pressure_pa = bmp_data.pressure_pa;          /* 保存大气压强 Pa */
            g_bmp280_valid = 1U;                           /* 标记 BMP 数据有效 */
        }
        else
        {
            g_bmp280_valid = 0U;                           /* 读取失败，控制层会触发 SENSOR 报警 */
        }
    }
}

uint16_t agriculture_sensor_get_rain_ao(void)              /* 获取雨滴 AO 原始 ADC */
{
    return g_rain_adc;
}

uint8_t agriculture_sensor_get_rain_percent(void)          /* 获取降雨强度百分比 */
{
    return g_rain_percent;
}

uint16_t agriculture_sensor_get_soil_ao(void)              /* 获取土壤湿度 AO 原始 ADC */
{
    return g_soil_adc;
}

uint8_t agriculture_sensor_get_soil_percent(void)          /* 获取土壤湿度百分比 */
{
    return g_soil_humidity_percent;
}
