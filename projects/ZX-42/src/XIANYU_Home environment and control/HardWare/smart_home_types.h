#ifndef SMART_HOME_TYPES_H
#define SMART_HOME_TYPES_H

#include "main.h"

typedef enum
{
    HOME_MODE_AUTO = 0,   /* 自动控制模式 */
    HOME_MODE_MANUAL      /* 手动控制模式 */
} home_run_mode_t;

typedef enum
{
    HOME_PAGE_ENVIRONMENT = 0, /* 环境数据页 */
    HOME_PAGE_DEVICE,          /* 设备状态页 */
    HOME_PAGE_THRESHOLD,       /* 阈值参数页 */
    HOME_PAGE_COUNT            /* 页面总数 */
} home_display_page_t;

typedef enum
{
    HOME_MANUAL_TARGET_FAN = 0, /* 手动控制目标：风扇 */
    HOME_MANUAL_TARGET_LIGHT,   /* 手动控制目标：灯光 */
    HOME_MANUAL_TARGET_COUNT    /* 手动控制目标总数 */
} home_manual_target_t;

enum
{
    HOME_ALARM_NONE = 0U,                     /* 无报警 */
    HOME_ALARM_TEMPERATURE_HIGH = (1U << 0), /* 高温报警 */
    HOME_ALARM_MQ2_HIGH = (1U << 1),         /* MQ-2 浓度超限报警 */
    HOME_ALARM_SENSOR_FAULT = (1U << 2)      /* 传感器故障报警 */
};

typedef struct
{
    float temperature_c;       /* 当前温度，单位摄氏度 */
    float humidity_percent;    /* 当前湿度，单位百分比 */
    uint16_t light_lux;        /* 当前光照，单位 lux */
    float mq2_ppm;             /* MQ-2 烟雾/可燃气体浓度，单位 ppm */
    uint16_t mq2_adc;          /* MQ-2 原始 ADC 码值 */
    uint8_t presence_detected; /* 人体红外实时检测状态 */
    uint8_t dht11_valid;       /* DHT11 数据有效标志 */
    uint8_t bh1750_valid;      /* BH1750 数据有效标志 */
} home_sensor_data_t;

typedef struct
{
    float temperature_high_c;    /* 温度控制上限 */
    float humidity_high_percent; /* 湿度控制上限 */
    uint16_t light_low_lux;      /* 光照过低阈值 */
    float mq2_control_ppm;       /* MQ-2 联动风扇阈值 */
    uint32_t presence_hold_ms;   /* 人体存在保持时间 */
} home_threshold_config_t;

typedef struct
{
    uint8_t fan_on;           /* 风扇输出状态 */
    uint8_t light_on;         /* 灯光输出状态 */
    uint8_t buzzer_on;        /* 蜂鸣器输出状态 */
    uint8_t wifi_online;      /* WiFi 在线状态 */
    uint8_t occupancy_active; /* 当前是否判定有人 */
    uint16_t alarm_flags;     /* 报警位图 */
} home_output_state_t;

typedef struct
{
    uint8_t mode_present;               /* 是否携带模式字段 */
    home_run_mode_t mode;              /* 目标运行模式 */
    uint8_t fan_present;               /* 是否携带风扇控制字段 */
    uint8_t fan_on;                    /* 风扇目标状态 */
    uint8_t light_present;             /* 是否携带灯光控制字段 */
    uint8_t light_on;                  /* 灯光目标状态 */
    uint8_t silence_alarm;             /* 是否请求报警静音 */
    uint8_t wifi_state_present;        /* 是否携带 WiFi 状态字段 */
    uint8_t wifi_online;               /* WiFi 在线状态值 */
    uint8_t temperature_high_present;  /* 是否携带温度阈值字段 */
    float temperature_high_c;          /* 温度阈值 */
    uint8_t humidity_high_present;     /* 是否携带湿度阈值字段 */
    float humidity_high_percent;       /* 湿度阈值 */
    uint8_t light_low_present;         /* 是否携带光照阈值字段 */
    uint16_t light_low_lux;            /* 光照阈值 */
    uint8_t mq2_control_present;       /* 是否携带 MQ-2 联动阈值字段 */
    float mq2_control_ppm;             /* MQ-2 联动阈值 */
    uint8_t link_activity;             /* 是否刷新链路活动时间 */
} home_command_t;

#endif /* SMART_HOME_TYPES_H */
