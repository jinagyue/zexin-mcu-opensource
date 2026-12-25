#include "agriculture_data.h"                    /* 全局业务数据声明 */

float g_temperature_c;                           /* 当前温度值，单位：摄氏度，保留 0.1 分辨率 */
uint8_t g_humidity_percent;                      /* 当前湿度值，单位：%RH，整数分辨率 */
uint8_t g_dht11_valid;                           /* DHT11 数据有效标志，0 表示本轮读取失败 */

float g_temp_high_c;                             /* 用户设置的高温阈值 */
float g_temp_low_c;                              /* 用户设置的低温阈值 */
uint8_t g_humi_high_percent;                     /* 用户设置的高湿度阈值 */
uint8_t g_humi_low_percent;                      /* 用户设置的低湿度阈值 */

uint8_t g_fan_on;                                /* 风扇当前输出状态 */
uint8_t g_heater_on;                             /* 加热片当前输出状态 */
uint8_t g_buzzer_on;                             /* 蜂鸣器当前输出状态 */
uint16_t g_alarm_flags;                          /* 当前报警位图，可同时表示多个报警 */

agriculture_run_mode_t g_run_mode;               /* 当前运行模式：自动或手动 */
agriculture_display_page_t g_display_page;       /* OLED 当前显示页面 */
agriculture_manual_target_t g_manual_target;     /* 手动模式下当前选择的控制对象 */

uint8_t g_manual_fan_request;                    /* 手动模式下风扇开关请求 */
uint8_t g_manual_heater_request;                 /* 手动模式下加热片开关请求 */
uint8_t g_manual_buzzer_request;                 /* 手动模式下蜂鸣器开关请求 */
uint32_t g_alarm_mute_deadline_ms;               /* 自动模式下一键静音截止时间 */
uint32_t g_last_buzzer_toggle_ms;                /* 报警断续鸣叫的上次翻转时间 */

void agriculture_data_reset_defaults(void)
{
    g_temperature_c = 0.0f;                       /* 上电时温度先显示 0，等待 DHT11 更新 */
    g_humidity_percent = 0U;                      /* 上电时湿度先显示 0，等待 DHT11 更新 */
    g_dht11_valid = 0U;                           /* 上电尚未获得有效传感器数据 */

    g_temp_high_c = 30.0f;                        /* 默认高温阈值为 30 摄氏度 */
    g_temp_low_c = 18.0f;                         /* 默认低温阈值为 18 摄氏度 */
    g_humi_high_percent = 80U;                    /* 默认高湿度阈值为 80%RH */
    g_humi_low_percent = 40U;                     /* 默认低湿度阈值为 40%RH */

    g_fan_on = 0U;                                /* 风扇默认关闭 */
    g_heater_on = 0U;                             /* 加热片默认关闭 */
    g_buzzer_on = 0U;                             /* 蜂鸣器默认关闭 */
    g_alarm_flags = AGRI_ALARM_NONE;              /* 默认无报警 */

    g_run_mode = AGRI_MODE_AUTO;                  /* 默认自动控制 */
    g_display_page = AGRI_PAGE_MAIN;              /* 默认显示实时温湿度主页 */
    g_manual_target = AGRI_MANUAL_TARGET_FAN;     /* 手动模式默认选中风扇 */

    g_manual_fan_request = 0U;                    /* 手动风扇请求清零 */
    g_manual_heater_request = 0U;                 /* 手动加热片请求清零 */
    g_manual_buzzer_request = 0U;                 /* 手动蜂鸣器请求清零 */
    g_alarm_mute_deadline_ms = 0U;                /* 默认不处于静音状态 */
    g_last_buzzer_toggle_ms = 0U;                 /* 报警鸣叫计时器清零 */
}
