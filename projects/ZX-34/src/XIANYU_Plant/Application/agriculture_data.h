#ifndef AGRICULTURE_DATA_H
#define AGRICULTURE_DATA_H

#include "main.h"

typedef enum
{
    AGRI_MODE_AUTO = 0,   /* 自动模式：按高低阈值自动控制风扇和加热片 */
    AGRI_MODE_MANUAL      /* 手动模式：按键或串口直接控制执行器 */
} agriculture_run_mode_t;

typedef enum
{
    AGRI_PAGE_MAIN = 0,   /* 温湿度主页 */
    AGRI_PAGE_THRESHOLD,  /* 高低阈值页面 */
    AGRI_PAGE_DEVICE,     /* 执行器状态页面 */
    AGRI_PAGE_ALARM,      /* 报警页面 */
    AGRI_PAGE_COUNT
} agriculture_display_page_t;

typedef enum
{
    AGRI_MANUAL_TARGET_FAN = 0,
    AGRI_MANUAL_TARGET_HEATER,
    AGRI_MANUAL_TARGET_BUZZER,
    AGRI_MANUAL_TARGET_COUNT
} agriculture_manual_target_t;

enum
{
    AGRI_ALARM_NONE = 0U,
    AGRI_ALARM_TEMP_HIGH = (1U << 0),
    AGRI_ALARM_TEMP_LOW = (1U << 1),
    AGRI_ALARM_HUMI_HIGH = (1U << 2),
    AGRI_ALARM_HUMI_LOW = (1U << 3),
    AGRI_ALARM_SENSOR_FAULT = (1U << 4)
};

typedef struct
{
    uint8_t mode_present;
    agriculture_run_mode_t mode;
    uint8_t fan_present;
    uint8_t fan_on;
    uint8_t heater_present;
    uint8_t heater_on;
    uint8_t buzzer_present;
    uint8_t buzzer_on;
    uint8_t temp_high_present;
    float temp_high_c;
    uint8_t temp_low_present;
    float temp_low_c;
    uint8_t humi_high_present;
    uint8_t humi_high_percent;
    uint8_t humi_low_present;
    uint8_t humi_low_percent;
    uint8_t silence_alarm;
    uint8_t request_report;
} agriculture_command_t;

extern float g_temperature_c;
extern uint8_t g_humidity_percent;
extern uint8_t g_dht11_valid;

extern float g_temp_high_c;
extern float g_temp_low_c;
extern uint8_t g_humi_high_percent;
extern uint8_t g_humi_low_percent;

extern uint8_t g_fan_on;
extern uint8_t g_heater_on;
extern uint8_t g_buzzer_on;
extern uint16_t g_alarm_flags;

extern agriculture_run_mode_t g_run_mode;
extern agriculture_display_page_t g_display_page;
extern agriculture_manual_target_t g_manual_target;

extern uint8_t g_manual_fan_request;
extern uint8_t g_manual_heater_request;
extern uint8_t g_manual_buzzer_request;
extern uint32_t g_alarm_mute_deadline_ms;
extern uint32_t g_last_buzzer_toggle_ms;

void agriculture_data_reset_defaults(void);

#endif /* AGRICULTURE_DATA_H */
