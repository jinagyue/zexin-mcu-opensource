#include "agriculture_data.h"                  /* 全局业务数据声明 */

float g_air_temperature_c;                     /* DHT11 空气温度，单位：摄氏度 */
float g_air_humidity_percent;                  /* DHT11 空气湿度，单位：百分比 */
float g_soil_temperature_c;                    /* DS18B20 土壤温度，单位：摄氏度 */
float g_bmp_temperature_c;                     /* BMP 气压传感器温度，单位：摄氏度 */
uint32_t g_pressure_pa;                        /* BMP 气压传感器压强，单位：Pa */
uint16_t g_uv_adc;                             /* 紫外线传感器 ADC 原始值 */
uint8_t g_uv_index;                            /* 紫外线等级，0~11 */
uint16_t g_rain_adc;                           /* 雨滴传感器 AO 原始 ADC 值 */
uint8_t g_rain_percent;                        /* 降雨强度百分比 */
uint16_t g_soil_adc;                           /* 土壤湿度 AO 原始 ADC 值 */
uint8_t g_soil_humidity_percent;               /* 土壤湿度百分比 */
uint16_t g_wind_adc;                           /* 模拟风速 ADC 原始值 */
float g_wind_speed_ms;                         /* 模拟风速，单位：m/s */
uint8_t g_dht11_valid;                         /* DHT11 数据有效标志 */
uint8_t g_ds18b20_valid;                       /* DS18B20 数据有效标志 */
uint8_t g_bmp280_valid;                        /* BMP 气压传感器数据有效标志 */

float g_air_temp_high_c;                       /* 空气高温报警阈值 */
float g_air_temp_low_c;                        /* 空气低温报警阈值 */
uint8_t g_uv_high_index;                       /* 紫外线高报警阈值 */
uint8_t g_rain_high_percent;                   /* 暴雨报警阈值 */
uint8_t g_soil_low_percent;                    /* 土壤缺水报警阈值 */
float g_wind_high_ms;                          /* 大风报警阈值 */

uint8_t g_buzzer_on;                           /* 蜂鸣器逻辑状态 */
uint8_t g_cellular_online;                     /* 4G 在线状态 */
uint8_t g_lora_online;                         /* LoRa 在线状态 */
uint16_t g_alarm_flags;                        /* 当前报警位图 */

agriculture_run_mode_t g_run_mode;             /* 当前工作模式：自动/手动 */
agriculture_display_page_t g_display_page;     /* OLED 当前显示页面 */
agriculture_manual_target_t g_manual_target;   /* 手动控制目标 */
uint8_t g_manual_buzzer_request;               /* 手动模式下蜂鸣器请求 */
uint32_t g_alarm_mute_deadline_ms;             /* 报警静音截止 tick */
uint32_t g_last_buzzer_toggle_ms;              /* 蜂鸣器断续报警上次翻转时间 */
uint32_t g_last_cellular_activity_ms;          /* 4G 最近活动时间 */
uint32_t g_last_lora_activity_ms;              /* LoRa 最近活动时间 */

void agriculture_data_reset_defaults(void)      /* 恢复业务默认值 */
{
    g_air_temperature_c = 0.0f;                 /* 空气温度默认 0 */
    g_air_humidity_percent = 0.0f;              /* 空气湿度默认 0 */
    g_soil_temperature_c = 0.0f;                /* 土壤温度默认 0 */
    g_bmp_temperature_c = 0.0f;                 /* BMP 温度默认 0 */
    g_pressure_pa = 0U;                         /* 气压默认 0 */
    g_uv_adc = 0U;                              /* 紫外线原始值默认 0 */
    g_uv_index = 0U;                            /* 紫外线等级默认 0 */
    g_rain_adc = 0U;                            /* 雨滴原始值默认 0 */
    g_rain_percent = 0U;                        /* 降雨百分比默认 0 */
    g_soil_adc = 0U;                            /* 土壤湿度原始值默认 0 */
    g_soil_humidity_percent = 0U;               /* 土壤湿度默认 0 */
    g_wind_adc = 0U;                            /* 风速原始值默认 0 */
    g_wind_speed_ms = 0.0f;                     /* 风速默认 0 */
    g_dht11_valid = 0U;                         /* 上电时 DHT11 未读到有效数据 */
    g_ds18b20_valid = 0U;                       /* 上电时 DS18B20 未读到有效数据 */
    g_bmp280_valid = 0U;                        /* 上电时 BMP 未读到有效数据 */

    g_air_temp_high_c = 38.0f;                  /* 默认高温阈值 */
    g_air_temp_low_c = 0.0f;                    /* 默认低温阈值 */
    g_uv_high_index = 8U;                       /* 默认紫外线阈值 */
    g_rain_high_percent = 80U;                  /* 默认暴雨阈值 */
    g_soil_low_percent = 25U;                   /* 默认土壤缺水阈值 */
    g_wind_high_ms = 12.0f;                     /* 默认大风阈值 */

    g_buzzer_on = 0U;                           /* 默认蜂鸣器关闭 */
    g_cellular_online = 0U;                     /* 默认 4G 未在线 */
    g_lora_online = 0U;                         /* 默认 LoRa 未在线 */
    g_alarm_flags = AGRI_ALARM_NONE;            /* 默认无报警 */

    g_run_mode = AGRI_MODE_AUTO;                /* 默认自动模式 */
    g_display_page = AGRI_PAGE_MAIN;            /* 默认主页面 */
    g_manual_target = AGRI_MANUAL_TARGET_BUZZER;/* 默认手动目标为蜂鸣器 */
    g_manual_buzzer_request = 0U;               /* 默认无手动蜂鸣器请求 */
    g_alarm_mute_deadline_ms = 0U;              /* 默认不处于静音状态 */
    g_last_buzzer_toggle_ms = 0U;               /* 蜂鸣器翻转计时清零 */
    g_last_cellular_activity_ms = 0U;           /* 4G 活动时间清零 */
    g_last_lora_activity_ms = 0U;               /* LoRa 活动时间清零 */
}
