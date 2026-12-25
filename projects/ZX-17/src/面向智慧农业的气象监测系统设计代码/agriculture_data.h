#ifndef AGRICULTURE_DATA_H                      /* 头文件宏保护 */
#define AGRICULTURE_DATA_H

#include "main.h"                               /* 提供 HAL 基础类型 */

typedef enum                                    /* 系统运行模式 */
{
    AGRI_MODE_AUTO = 0,                         /* 自动模式：根据阈值自动报警 */
    AGRI_MODE_MANUAL                            /* 手动模式：允许手动控制蜂鸣器 */
} agriculture_run_mode_t;

typedef enum                                    /* OLED 显示页面 */
{
    AGRI_PAGE_MAIN = 0,                         /* 主页面：空气温湿度、气压、报警 */
    AGRI_PAGE_FIELD,                            /* 农田页面：土壤、雨滴、紫外线、风速 */
    AGRI_PAGE_NETWORK,                          /* 网络页面：4G/LoRa/蜂鸣器/报警 */
    AGRI_PAGE_THRESHOLD,                        /* 阈值概览页面 */
    AGRI_PAGE_ADC_RAW,                          /* ADC 原始值调试页面 */
    AGRI_PAGE_COUNT                             /* 页面数量，用于循环切换 */
} agriculture_display_page_t;

typedef enum                                    /* 手动控制对象 */
{
    AGRI_MANUAL_TARGET_BUZZER = 0,              /* 当前手动对象：蜂鸣器 */
    AGRI_MANUAL_TARGET_COUNT                    /* 手动对象数量，便于后续扩展 */
} agriculture_manual_target_t;

enum                                            /* 报警位图定义，可组合多个报警 */
{
    AGRI_ALARM_NONE = 0U,                       /* 无报警 */
    AGRI_ALARM_AIR_TEMP_HIGH = (1U << 0),       /* 空气高温报警 */
    AGRI_ALARM_AIR_TEMP_LOW = (1U << 1),        /* 空气低温报警 */
    AGRI_ALARM_UV_HIGH = (1U << 2),             /* 紫外线超标报警 */
    AGRI_ALARM_RAIN_HIGH = (1U << 3),           /* 暴雨报警 */
    AGRI_ALARM_SOIL_DRY = (1U << 4),            /* 土壤缺水报警 */
    AGRI_ALARM_WIND_HIGH = (1U << 5),           /* 大风报警 */
    AGRI_ALARM_SENSOR_FAULT = (1U << 6)         /* 传感器故障报警 */
};

typedef struct                                  /* 串口/语音解析后的统一命令结构 */
{
    uint8_t mode_present;                       /* 模式字段是否有效 */
    agriculture_run_mode_t mode;                /* 目标模式 */
    uint8_t buzzer_present;                     /* 蜂鸣器字段是否有效 */
    uint8_t buzzer_on;                          /* 蜂鸣器目标状态 */
    uint8_t silence_alarm;                      /* 是否请求静音报警 */
    uint8_t cellular_present;                   /* 4G 状态字段是否有效 */
    uint8_t cellular_online;                    /* 4G 在线状态 */
    uint8_t lora_present;                       /* LoRa 状态字段是否有效 */
    uint8_t lora_online;                        /* LoRa 在线状态 */
    uint8_t air_temp_high_present;              /* 高温阈值字段是否有效 */
    float air_temp_high_c;                      /* 高温阈值 */
    uint8_t air_temp_low_present;               /* 低温阈值字段是否有效 */
    float air_temp_low_c;                       /* 低温阈值 */
    uint8_t uv_high_present;                    /* 紫外线阈值字段是否有效 */
    uint8_t uv_high_index;                      /* 紫外线阈值 */
    uint8_t rain_high_present;                  /* 暴雨阈值字段是否有效 */
    uint8_t rain_high_percent;                  /* 暴雨阈值 */
    uint8_t soil_low_present;                   /* 土壤缺水阈值字段是否有效 */
    uint8_t soil_low_percent;                   /* 土壤缺水阈值 */
    uint8_t wind_high_present;                  /* 大风阈值字段是否有效 */
    float wind_high_ms;                         /* 大风阈值 */
    uint8_t request_report;                     /* 是否请求立即上报/播报 */
    uint8_t link_activity;                      /* 远程链路是否有活动 */
} agriculture_command_t;

extern float g_air_temperature_c;                /* 空气温度 */
extern float g_air_humidity_percent;             /* 空气湿度 */
extern float g_soil_temperature_c;               /* 土壤温度 */
extern float g_bmp_temperature_c;                /* BMP 气压传感器温度 */
extern uint32_t g_pressure_pa;                   /* 大气压强 */
extern uint16_t g_uv_adc;                        /* 紫外线 ADC 原始值 */
extern uint8_t g_uv_index;                       /* 紫外线等级 */
extern uint16_t g_rain_adc;                      /* 雨滴 ADC 原始值 */
extern uint8_t g_rain_percent;                   /* 降雨强度 */
extern uint16_t g_soil_adc;                      /* 土壤湿度 ADC 原始值 */
extern uint8_t g_soil_humidity_percent;          /* 土壤湿度百分比 */
extern uint16_t g_wind_adc;                      /* 风速 ADC 原始值 */
extern float g_wind_speed_ms;                    /* 风速 */
extern uint8_t g_dht11_valid;                    /* DHT11 有效标志 */
extern uint8_t g_ds18b20_valid;                  /* DS18B20 有效标志 */
extern uint8_t g_bmp280_valid;                   /* BMP 气压传感器有效标志 */

extern float g_air_temp_high_c;                  /* 空气高温阈值 */
extern float g_air_temp_low_c;                   /* 空气低温阈值 */
extern uint8_t g_uv_high_index;                  /* 紫外线阈值 */
extern uint8_t g_rain_high_percent;              /* 暴雨阈值 */
extern uint8_t g_soil_low_percent;               /* 土壤缺水阈值 */
extern float g_wind_high_ms;                     /* 大风阈值 */

extern uint8_t g_buzzer_on;                      /* 蜂鸣器逻辑状态 */
extern uint8_t g_cellular_online;                /* 4G 在线状态 */
extern uint8_t g_lora_online;                    /* LoRa 在线状态 */
extern uint16_t g_alarm_flags;                   /* 当前报警位图 */

extern agriculture_run_mode_t g_run_mode;        /* 当前运行模式 */
extern agriculture_display_page_t g_display_page;/* 当前 OLED 页面 */
extern agriculture_manual_target_t g_manual_target; /* 当前手动控制目标 */
extern uint8_t g_manual_buzzer_request;          /* 手动蜂鸣器请求 */
extern uint32_t g_alarm_mute_deadline_ms;        /* 静音截止时间 */
extern uint32_t g_last_buzzer_toggle_ms;         /* 蜂鸣器翻转时间 */
extern uint32_t g_last_cellular_activity_ms;     /* 4G 最近活动时间 */
extern uint32_t g_last_lora_activity_ms;         /* LoRa 最近活动时间 */

void agriculture_data_reset_defaults(void);      /* 初始化/恢复默认业务数据 */

#endif /* AGRICULTURE_DATA_H */
