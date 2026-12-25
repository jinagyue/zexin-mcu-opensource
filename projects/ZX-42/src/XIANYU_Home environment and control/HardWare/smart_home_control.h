#ifndef SMART_HOME_CONTROL_H
#define SMART_HOME_CONTROL_H

#include "smart_home_types.h"

typedef struct
{
    home_sensor_data_t sensor_data;            /* 环境采样结果 */
    home_threshold_config_t thresholds;        /* 控制阈值集合 */
    home_output_state_t output_state;          /* 当前输出状态 */
    home_run_mode_t run_mode;                  /* 自动/手动模式 */
    home_display_page_t display_page;          /* 当前 OLED 页面 */
    home_manual_target_t manual_target;        /* 手动模式当前选中的控制对象 */
    uint8_t manual_fan_request;                /* 手动风扇控制请求 */
    uint8_t manual_light_request;              /* 手动灯光控制请求 */
    uint32_t alarm_mute_deadline_ms;           /* 报警静音截止时间 */
    uint32_t presence_deadline_ms;             /* 人体存在保持截止时间 */
    uint32_t last_buzzer_toggle_ms;            /* 蜂鸣器上次翻转时间 */
    uint32_t last_remote_activity_ms;          /* 最近一次远程链路活动时间 */
} smart_home_state_t;

/* 初始化控制状态与默认阈值 */
void smart_home_control_init(smart_home_state_t *state);
/* 处理本地按键事件 */
void smart_home_control_process_keys(smart_home_state_t *state, uint32_t now_ms);
/* 应用来自远程或语音的外部命令 */
void smart_home_control_apply_command(smart_home_state_t *state,
                                      const home_command_t *command,
                                      uint32_t now_ms);
/* 根据采样结果与模式更新输出状态 */
void smart_home_control_update(smart_home_state_t *state, uint32_t now_ms);
/* 获取模式文本，用于显示和上报 */
const char *smart_home_control_mode_text(home_run_mode_t run_mode);
/* 获取当前手动控制目标文本 */
const char *smart_home_control_target_text(home_manual_target_t target);
/* 获取报警文本，用于显示和上报 */
const char *smart_home_control_alarm_text(uint16_t alarm_flags);

#endif /* SMART_HOME_CONTROL_H */
