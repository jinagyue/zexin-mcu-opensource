#include "agriculture_sensor.h"                  /* DHT11 采集业务接口 */

#include "DHT11.h"                               /* DHT11 底层单总线驱动 */
#include "agriculture_filter.h"                  /* 算术平均滤波器 */

#define AGRI_DHT11_SAMPLE_PERIOD_MS 2000U        /* DHT11 建议采样间隔不小于 1~2 秒 */
#define AGRI_TEMP_MIN_C (-20.0f)                 /* 需求规定温度测量下限 */
#define AGRI_TEMP_MAX_C (50.0f)                  /* 需求规定温度测量上限 */
#define AGRI_HUMI_MIN_PERCENT 20U                /* 需求规定湿度测量下限 */
#define AGRI_HUMI_MAX_PERCENT 90U                /* 需求规定湿度测量上限 */

static agriculture_filter_t s_temp_filter;       /* 温度 5 点算术平均滤波器 */
static agriculture_filter_t s_humi_filter;       /* 湿度 5 点算术平均滤波器 */
static uint32_t s_last_dht11_sample_ms = 0U;     /* 上一次读取 DHT11 的系统 tick */

static float agriculture_limit_float(float value, float min_value, float max_value)
{
    if (value < min_value)                       /* 低于允许范围 */
    {
        return min_value;                        /* 限制为最小值 */
    }
    if (value > max_value)                       /* 高于允许范围 */
    {
        return max_value;                        /* 限制为最大值 */
    }
    return value;                                /* 在范围内则保持原值 */
}

static uint8_t agriculture_limit_u8(uint8_t value, uint8_t min_value, uint8_t max_value)
{
    if (value < min_value)                       /* 低于允许范围 */
    {
        return min_value;                        /* 限制为最小值 */
    }
    if (value > max_value)                       /* 高于允许范围 */
    {
        return max_value;                        /* 限制为最大值 */
    }
    return value;                                /* 在范围内则保持原值 */
}

void agriculture_sensor_init(void)
{
    agriculture_filter_init(&s_temp_filter);     /* 初始化温度平均滤波窗口 */
    agriculture_filter_init(&s_humi_filter);     /* 初始化湿度平均滤波窗口 */
    s_last_dht11_sample_ms = 0U;                 /* 清空采样时间戳，使首次进入立即采样 */
}

void agriculture_sensor_update(uint32_t now_ms)
{
    float raw_temp_c;                            /* DHT11 读取到的原始温度 */
    float raw_humi_percent;                      /* DHT11 读取到的原始湿度 */
    float filtered_temp_c;                       /* 算术平均滤波后的温度 */
    float filtered_humi_percent;                 /* 算术平均滤波后的湿度 */

    if ((s_last_dht11_sample_ms != 0U) &&        /* 已经采样过一次 */
        ((now_ms - s_last_dht11_sample_ms) < AGRI_DHT11_SAMPLE_PERIOD_MS))
    {
        return;                                  /* 未到采样周期，直接返回 */
    }

    s_last_dht11_sample_ms = now_ms;             /* 更新时间戳，避免过快访问 DHT11 */
    if (dht11_read_data(&raw_temp_c, &raw_humi_percent) != 0U)
    {
        raw_temp_c = agriculture_limit_float(raw_temp_c, AGRI_TEMP_MIN_C, AGRI_TEMP_MAX_C); /* 温度限幅 */
        raw_humi_percent = agriculture_limit_float(raw_humi_percent,
                                                  (float)AGRI_HUMI_MIN_PERCENT,
                                                  (float)AGRI_HUMI_MAX_PERCENT); /* 湿度限幅 */

        filtered_temp_c = agriculture_filter_apply(&s_temp_filter, raw_temp_c);  /* 温度算术平均降噪 */
        filtered_humi_percent = agriculture_filter_apply(&s_humi_filter, raw_humi_percent); /* 湿度算术平均降噪 */

        g_temperature_c = ((float)((int)(filtered_temp_c * 10.0f + 0.5f))) / 10.0f; /* 四舍五入到 0.1 摄氏度 */
        g_humidity_percent = agriculture_limit_u8((uint8_t)(filtered_humi_percent + 0.5f),
                                                  AGRI_HUMI_MIN_PERCENT,
                                                  AGRI_HUMI_MAX_PERCENT); /* 四舍五入为整数 %RH */
        g_dht11_valid = 1U;                       /* 标记本次数据有效 */
    }
    else
    {
        g_dht11_valid = 0U;                       /* 读取失败，控制层会触发传感器报警 */
    }
}
