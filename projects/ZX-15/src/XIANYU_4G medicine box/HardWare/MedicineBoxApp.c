#include "MedicineBoxApp.h"

#include <stdio.h>
#include <string.h>

#include "DHT11.h"
#include "DTU_4G.h"
#include "Key.h"
#include "My_RTC.h"
#include "OLED.h"
#include "Serial.h"
#include "hx711.h"
#include "threshold_setting.h"

// OLED 页面索引。
typedef enum
{
    DISPLAY_PAGE_TIME = 0,
    DISPLAY_PAGE_MEDICINE,
    DISPLAY_PAGE_BOX,
    DISPLAY_PAGE_SCHEDULE,
    DISPLAY_PAGE_COUNT
} DisplayPage_t;

// 本地参数表索引。
// 前 12 项用于 4 组服药计划：
// 每组依次为 enable / hour / minute。
typedef enum
{
    SETTING_SCHEDULE1_ENABLE = 0,
    SETTING_SCHEDULE1_HOUR,
    SETTING_SCHEDULE1_MINUTE,
    SETTING_SCHEDULE2_ENABLE,
    SETTING_SCHEDULE2_HOUR,
    SETTING_SCHEDULE2_MINUTE,
    SETTING_SCHEDULE3_ENABLE,
    SETTING_SCHEDULE3_HOUR,
    SETTING_SCHEDULE3_MINUTE,
    SETTING_SCHEDULE4_ENABLE,
    SETTING_SCHEDULE4_HOUR,
    SETTING_SCHEDULE4_MINUTE,
    SETTING_REMIND_WINDOW_MIN,
    SETTING_WEIGHT_DELTA_THRESHOLD,
    SETTING_BUZZER_ENABLE,
    SETTING_COUNT
} SettingIndex_t;

// 红外传感器引脚定义，当前约定低电平为触发。
#define IR_PORT GPIOA
#define IR_PIN GPIO_PIN_0
#define IR_ACTIVE_LEVEL GPIO_PIN_RESET

// PC13 心跳灯定义，用于观察主循环是否正常运行。
#define HEARTBEAT_LED_PORT GPIOC
#define HEARTBEAT_LED_PIN GPIO_PIN_13

// 蜂鸣器引脚定义，当前硬件为低电平有效。
#define BUZZER_PORT GPIOB
#define BUZZER_PIN GPIO_PIN_7

// 各业务定时常量。
#define HEARTBEAT_TOGGLE_PERIOD_MS 500U
#define DHT11_SAMPLE_PERIOD_MS 1000U
#define STATUS_REPORT_PERIOD_MS 5000U
#define BUZZER_TOGGLE_PERIOD_MS 250U
#define LOCAL_ALERT_DURATION_MS 10000U
#define WRONG_TIME_GUARD_MS 15000U
#define REMINDER_WEIGHT_VALID_MIN 0.1f

#define DEFAULT_REMIND_WINDOW_MIN 30
#define DEFAULT_WEIGHT_DELTA_THRESHOLD 5
#define DEFAULT_BUZZER_ENABLE 1

// 本地阈值/参数表。
// 其中 4 组计划的默认值会在初始化时按当前 RTC 时间重新填充。
static ThresholdItemConfig g_setting_items[SETTING_COUNT] = {
    {"S1En", 1, 0, 1, 1, -1, 0},
    {"S1Hr", 0, 0, 23, 1, -1, 0},
    {"S1Min", 0, 0, 59, 1, -1, 0},
    {"S2En", 1, 0, 1, 1, -1, 0},
    {"S2Hr", 0, 0, 23, 1, -1, 0},
    {"S2Min", 0, 0, 59, 1, -1, 0},
    {"S3En", 1, 0, 1, 1, -1, 0},
    {"S3Hr", 0, 0, 23, 1, -1, 0},
    {"S3Min", 0, 0, 59, 1, -1, 0},
    {"S4En", 1, 0, 1, 1, -1, 0},
    {"S4Hr", 0, 0, 23, 1, -1, 0},
    {"S4Min", 0, 0, 59, 1, -1, 0},
    {"Window", DEFAULT_REMIND_WINDOW_MIN, 1, 180, 1, -1, 0},
    {"Delta", DEFAULT_WEIGHT_DELTA_THRESHOLD, 1, 100, 1, -1, 0},
    {"Buzzer", DEFAULT_BUZZER_ENABLE, 0, 1, 1, -1, 0},
};

// 运行时核心状态：
// g_dtu_config         当前有效配置
// g_dtu_status         当前上报状态快照
// g_display_page       OLED 当前显示页
// g_active_schedule_index 当前处于提醒窗口的是第几组计划，0xFF 表示无
static DTU_Config_t g_dtu_config;
static DTU_Status_t g_dtu_status;
static DisplayPage_t g_display_page = DISPLAY_PAGE_TIME;

static uint8_t g_prev_ir_triggered = 0U;
static uint8_t g_buzzer_output = 0U;
static uint8_t g_active_schedule_index = 0xFFU;
static uint8_t g_reminder_ir_seen = 0U;
static uint32_t g_last_schedule_date_key[MED_SCHEDULE_COUNT] = {0U};
static uint32_t g_reminder_start_tick = 0U;
static uint32_t g_last_dht11_tick = 0U;
static uint32_t g_last_report_tick = 0U;
static uint32_t g_next_report_tick = 0U;
static uint32_t g_last_heartbeat_tick = 0U;
static uint32_t g_last_buzzer_toggle_tick = 0U;
static uint32_t g_local_alert_deadline = 0U;
static uint32_t g_wrong_time_guard_deadline = 0U;
static float g_reminder_start_weight = 0.0f;
static float g_last_valid_weight = 0.0f;
static uint8_t g_force_report = 1U;
static const char *g_pending_event = NULL;

static void LoadConfigFromThresholds(void);
static void SaveConfigToThresholds(const DTU_Config_t *config, uint8_t save_to_flash);
static uint8_t IR_IsTriggered(void);
static void SetBuzzerOutput(uint8_t on);
static void UpdateHeartbeatLed(void);
static void UpdateSensors(void);
static void ProcessReminderState(void);
static void ProcessCloudCommands(void);
static void UpdateBuzzerState(void);
static void BuildStatusSnapshot(void);
static void DisplayCurrentPage(void);
static void DisplayTimePage(void);
static void DisplayMedicinePage(void);
static void DisplayBoxPage(void);
static void DisplaySchedulePage(void);
static void HandleNormalKeys(void);
static void PrepareDefaultScheduleItems(void);
static void ApplyCurrentTimeSchedulesToThresholds(void);
static uint8_t IsAnyScheduleEnabled(void);
static uint8_t IsAttributeReportDue(uint32_t now);
static const char *GetDisplayTakeStateString(void);
static float GetCurrentWeightDelta(void);

// 从阈值参数模块中读取当前配置，写入业务配置结构。
static void LoadConfigFromThresholds(void)
{
    g_dtu_config.schedules[0].enable = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_SCHEDULE1_ENABLE);
    g_dtu_config.schedules[0].hour = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_SCHEDULE1_HOUR);
    g_dtu_config.schedules[0].minute = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_SCHEDULE1_MINUTE);
    g_dtu_config.schedules[1].enable = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_SCHEDULE2_ENABLE);
    g_dtu_config.schedules[1].hour = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_SCHEDULE2_HOUR);
    g_dtu_config.schedules[1].minute = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_SCHEDULE2_MINUTE);
    g_dtu_config.schedules[2].enable = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_SCHEDULE3_ENABLE);
    g_dtu_config.schedules[2].hour = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_SCHEDULE3_HOUR);
    g_dtu_config.schedules[2].minute = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_SCHEDULE3_MINUTE);
    g_dtu_config.schedules[3].enable = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_SCHEDULE4_ENABLE);
    g_dtu_config.schedules[3].hour = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_SCHEDULE4_HOUR);
    g_dtu_config.schedules[3].minute = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_SCHEDULE4_MINUTE);
    g_dtu_config.remind_window_min = (uint16_t)ThresholdSetting_GetCurrentValue(SETTING_REMIND_WINDOW_MIN);
    g_dtu_config.weight_delta_threshold = (uint16_t)ThresholdSetting_GetCurrentValue(SETTING_WEIGHT_DELTA_THRESHOLD);
    g_dtu_config.buzzer_enable = (uint8_t)ThresholdSetting_GetCurrentValue(SETTING_BUZZER_ENABLE);
}

// 将业务配置结构回写到阈值参数模块。
// save_to_flash = 1 时立即保存到 Flash。
static void SaveConfigToThresholds(const DTU_Config_t *config, uint8_t save_to_flash)
{
    ThresholdSetting_SetCurrentValue(SETTING_SCHEDULE1_ENABLE, config->schedules[0].enable);
    ThresholdSetting_SetCurrentValue(SETTING_SCHEDULE1_HOUR, config->schedules[0].hour);
    ThresholdSetting_SetCurrentValue(SETTING_SCHEDULE1_MINUTE, config->schedules[0].minute);
    ThresholdSetting_SetCurrentValue(SETTING_SCHEDULE2_ENABLE, config->schedules[1].enable);
    ThresholdSetting_SetCurrentValue(SETTING_SCHEDULE2_HOUR, config->schedules[1].hour);
    ThresholdSetting_SetCurrentValue(SETTING_SCHEDULE2_MINUTE, config->schedules[1].minute);
    ThresholdSetting_SetCurrentValue(SETTING_SCHEDULE3_ENABLE, config->schedules[2].enable);
    ThresholdSetting_SetCurrentValue(SETTING_SCHEDULE3_HOUR, config->schedules[2].hour);
    ThresholdSetting_SetCurrentValue(SETTING_SCHEDULE3_MINUTE, config->schedules[2].minute);
    ThresholdSetting_SetCurrentValue(SETTING_SCHEDULE4_ENABLE, config->schedules[3].enable);
    ThresholdSetting_SetCurrentValue(SETTING_SCHEDULE4_HOUR, config->schedules[3].hour);
    ThresholdSetting_SetCurrentValue(SETTING_SCHEDULE4_MINUTE, config->schedules[3].minute);
    ThresholdSetting_SetCurrentValue(SETTING_REMIND_WINDOW_MIN, config->remind_window_min);
    ThresholdSetting_SetCurrentValue(SETTING_WEIGHT_DELTA_THRESHOLD, config->weight_delta_threshold);
    ThresholdSetting_SetCurrentValue(SETTING_BUZZER_ENABLE, config->buzzer_enable);

    if (save_to_flash != 0U)
    {
        (void)ThresholdSetting_SaveToFlash();
    }

    LoadConfigFromThresholds();
}

// 为 4 组计划准备默认值。
// 默认规则为：当前时间 +1/+2/+3/+4 分钟。
static void PrepareDefaultScheduleItems(void)
{
    RTC_TimeTypeDef time = {0};
    RTC_DateTypeDef date = {0};
    uint8_t i = 0U;
    uint16_t total_minute = 0U;

    MyRTC_GetDateTime(&date, &time);
    (void)date;

    for (i = 0U; i < MED_SCHEDULE_COUNT; i++)
    {
        total_minute = (uint16_t)time.Hours * 60U + (uint16_t)time.Minutes + (uint16_t)(i + 1U);
        total_minute %= (24U * 60U);

        g_setting_items[i * 3U].default_value = 1;
        g_setting_items[i * 3U + 1U].default_value = (int)(total_minute / 60U);
        g_setting_items[i * 3U + 2U].default_value = (int)(total_minute % 60U);
    }

    g_setting_items[SETTING_REMIND_WINDOW_MIN].default_value = DEFAULT_REMIND_WINDOW_MIN;
    g_setting_items[SETTING_WEIGHT_DELTA_THRESHOLD].default_value = DEFAULT_WEIGHT_DELTA_THRESHOLD;
    g_setting_items[SETTING_BUZZER_ENABLE].default_value = DEFAULT_BUZZER_ENABLE;
}

// 长按进入设置时，先按“当前时间 + 1~4 分钟”重新填充 4 组计划，
// 然后再进入参数设置界面供用户微调。
static void ApplyCurrentTimeSchedulesToThresholds(void)
{
    RTC_TimeTypeDef time = {0};
    RTC_DateTypeDef date = {0};
    uint8_t i = 0U;
    uint16_t total_minute = 0U;

    MyRTC_GetDateTime(&date, &time);
    (void)date;

    for (i = 0U; i < MED_SCHEDULE_COUNT; i++)
    {
        total_minute = (uint16_t)time.Hours * 60U + (uint16_t)time.Minutes + (uint16_t)(i + 1U);
        total_minute %= (24U * 60U);

        /* 长按进入设置时，先基于当前时间重新填充 4 组计划。
           第 1/2/3/4 组分别为当前时间后推 1/2/3/4 分钟，默认全部开启。 */
        ThresholdSetting_SetCurrentValue((uint8_t)(i * 3U), 1);
        ThresholdSetting_SetCurrentValue((uint8_t)(i * 3U + 1U), (int)(total_minute / 60U));
        ThresholdSetting_SetCurrentValue((uint8_t)(i * 3U + 2U), (int)(total_minute % 60U));
    }
}

// 判断 4 组计划中是否至少有 1 组开启。
static uint8_t IsAnyScheduleEnabled(void)
{
    uint8_t i = 0U;

    for (i = 0U; i < MED_SCHEDULE_COUNT; i++)
    {
        if (g_dtu_config.schedules[i].enable != 0U)
        {
            return 1U;
        }
    }

    return 0U;
}

// 判断当前是否到了属性上报时机。
// 属性上报与事件上报分离：
// 1. g_force_report 用于要求立即补发一次完整 attributes
// 2. g_next_report_tick 用于固定周期上报 attributes
static uint8_t IsAttributeReportDue(uint32_t now)
{
    if (g_force_report != 0U)
    {
        return 1U;
    }

    if (g_next_report_tick == 0U)
    {
        return 1U;
    }

    return ((int32_t)(now - g_next_report_tick) >= 0) ? 1U : 0U;
}

// OLED 本地显示用的状态字符串。
// 当系统处于提醒窗口时，虽然内部 take_state 仍为 idle，
// 但界面上显示为 REMIND 会更符合用户理解。
static const char *GetDisplayTakeStateString(void)
{
    if (g_dtu_status.reminder_active != 0U)
    {
        return "REMIND";
    }

    return DTU_TakeStateString(g_dtu_status.take_state);
}

// 计算当前相对“提醒开始时刻”的重量变化量。
// 仅关心取药导致的减重，因此若结果为负则强制归零。
static float GetCurrentWeightDelta(void)
{
    float delta = g_reminder_start_weight - g_dtu_status.pill_weight;

    if (delta < 0.0f)
    {
        delta = 0.0f;
    }

    return delta;
}

// 读取红外触发状态。
static uint8_t IR_IsTriggered(void)
{
    return (HAL_GPIO_ReadPin(IR_PORT, IR_PIN) == IR_ACTIVE_LEVEL) ? 1U : 0U;
}

// 控制蜂鸣器输出。
static void SetBuzzerOutput(uint8_t on)
{
    g_buzzer_output = on ? 1U : 0U;
    HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, g_buzzer_output ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

// 使用 HAL_GetTick() 实现 PC13 非阻塞闪烁。
// 每 500ms 翻转一次，不占用延时，便于观察系统是否仍在运行。
static void UpdateHeartbeatLed(void)
{
    uint32_t now = HAL_GetTick();

    if ((g_last_heartbeat_tick == 0U) || ((now - g_last_heartbeat_tick) >= HEARTBEAT_TOGGLE_PERIOD_MS))
    {
        g_last_heartbeat_tick = now;
        HAL_GPIO_TogglePin(HEARTBEAT_LED_PORT, HEARTBEAT_LED_PIN);
    }
}

// 更新传感器数据：
// 1. 红外触发
// 2. 温湿度
// 3. HX711 重量
static void UpdateSensors(void)
{
    uint32_t now = HAL_GetTick();

    g_dtu_status.ir_triggered = IR_IsTriggered();
    g_dtu_status.bin_open = g_dtu_status.ir_triggered;
    g_dtu_status.schedule_active = IsAnyScheduleEnabled();

    if ((g_last_dht11_tick == 0U) || ((now - g_last_dht11_tick) >= DHT11_SAMPLE_PERIOD_MS))
    {
        float temperature = g_dtu_status.temperature;
        float humidity = g_dtu_status.humidity;

        g_last_dht11_tick = now;
        if (DHT11_Read(&temperature, &humidity) != 0U)
        {
            g_dtu_status.temperature = temperature;
            g_dtu_status.humidity = humidity;
        }
    }

    HX711_Process();
    g_dtu_status.pill_weight = HX711_GetWeight();

    // 缓存“最近一次有效重量”。
    // 进入提醒窗口时如果当前瞬间读到 0，就回退到这个值作为提醒基准，
    // 避免 W0 被错误记成 0，导致后续 Delta 计算失效。
    if (g_dtu_status.pill_weight > REMINDER_WEIGHT_VALID_MIN)
    {
        g_last_valid_weight = g_dtu_status.pill_weight;
    }
}

// 服药提醒状态机。
// 当前逻辑支持 4 组独立计划，每组每天只触发一次。
static void ProcessReminderState(void)
{
    RTC_TimeTypeDef time = {0};
    RTC_DateTypeDef date = {0};
    uint32_t now = HAL_GetTick();
    uint32_t date_key = 0U;
    uint8_t i = 0U;
    uint8_t ir_edge = 0U;
    float weight_delta = 0.0f;

    MyRTC_GetDateTime(&date, &time);
    date_key = MyRTC_GetDateKey();
    ir_edge = ((g_dtu_status.ir_triggered != 0U) && (g_prev_ir_triggered == 0U)) ? 1U : 0U;

    // 不在提醒状态时，检查当前时间是否命中某一组计划。
    if (g_dtu_status.reminder_active == 0U)
    {
        for (i = 0U; i < MED_SCHEDULE_COUNT; i++)
        {
            if ((g_dtu_config.schedules[i].enable != 0U) &&
                (date_key != g_last_schedule_date_key[i]) &&
                (time.Hours == g_dtu_config.schedules[i].hour) &&
                (time.Minutes == g_dtu_config.schedules[i].minute))
            {
                g_dtu_status.reminder_active = 1U;
                g_dtu_status.take_state = MED_TAKE_IDLE;
                g_dtu_status.current_exception = MED_EXCEPTION_NONE;
                g_active_schedule_index = i;
                g_reminder_ir_seen = 0U;
                g_dtu_status.active_schedule_slot = (uint8_t)(i + 1U);
                g_reminder_start_tick = now;
                if (g_dtu_status.pill_weight > REMINDER_WEIGHT_VALID_MIN)
                {
                    g_reminder_start_weight = g_dtu_status.pill_weight;
                }
                else
                {
                    g_reminder_start_weight = g_last_valid_weight;
                }
                g_local_alert_deadline = 0U;
                g_force_report = 1U;
                break;
            }
        }
    }

    // 已经进入提醒窗口后，判断是“按时服药”还是“超时漏服”。
    if (g_dtu_status.reminder_active != 0U)
    {
        // 在提醒窗口内，只要曾经检测到一次红外触发，就把它锁存下来。
        // 这样即便用户取药动作很快，红外信号已经恢复，也不会错过后续重量变化判定。
        if ((ir_edge != 0U) || (g_dtu_status.ir_triggered != 0U))
        {
            g_reminder_ir_seen = 1U;
        }

        weight_delta = g_reminder_start_weight - g_dtu_status.pill_weight;
        if (weight_delta < 0.0f)
        {
            weight_delta = 0.0f;
        }

        if ((g_reminder_ir_seen != 0U) && (weight_delta >= (float)g_dtu_config.weight_delta_threshold))
        {
            g_dtu_status.reminder_active = 0U;
            g_dtu_status.take_state = MED_TAKE_ON_TIME;
            g_dtu_status.current_exception = MED_EXCEPTION_NONE;
            if (g_active_schedule_index < MED_SCHEDULE_COUNT)
            {
                g_last_schedule_date_key[g_active_schedule_index] = date_key;
            }
            g_wrong_time_guard_deadline = now + WRONG_TIME_GUARD_MS;
            g_local_alert_deadline = 0U;
            g_pending_event = "on_time";
            g_active_schedule_index = 0xFFU;
            g_reminder_ir_seen = 0U;
            g_dtu_status.active_schedule_slot = 0U;
            g_force_report = 1U;
        }
        else if ((now - g_reminder_start_tick) >= ((uint32_t)g_dtu_config.remind_window_min * 60000UL))
        {
            g_dtu_status.reminder_active = 0U;
            g_dtu_status.take_state = MED_TAKE_MISSED;
            g_dtu_status.current_exception = MED_EXCEPTION_MISSED;
            g_dtu_status.exception_total++;
            if (g_active_schedule_index < MED_SCHEDULE_COUNT)
            {
                g_last_schedule_date_key[g_active_schedule_index] = date_key;
            }
            g_local_alert_deadline = now + LOCAL_ALERT_DURATION_MS;
            g_pending_event = "missed";
            g_active_schedule_index = 0xFFU;
            g_reminder_ir_seen = 0U;
            g_dtu_status.active_schedule_slot = 0U;
            g_force_report = 1U;
        }
    }
    // 非提醒时间下，如果检测到新的取药触发，则判定为错服风险。
    else if ((ir_edge != 0U) && (now >= g_wrong_time_guard_deadline))
    {
        g_dtu_status.take_state = MED_TAKE_WRONG_TIME;
        g_dtu_status.current_exception = MED_EXCEPTION_WRONG_TIME;
        g_dtu_status.exception_total++;
        g_local_alert_deadline = now + LOCAL_ALERT_DURATION_MS;
        g_wrong_time_guard_deadline = now + WRONG_TIME_GUARD_MS;
        g_pending_event = "wrong_time";
        g_force_report = 1U;
    }

    g_prev_ir_triggered = g_dtu_status.ir_triggered;
}

// 处理 4G 云端下发的配置命令。
static void ProcessCloudCommands(void)
{
    DTU_CommandFlags_t flags = {0};
    ThresholdSettingMode old_mode = ThresholdSetting_GetMode();

    DTU_ProcessRx(&g_dtu_config, &flags);

    if (flags.config_updated != 0U)
    {
        SaveConfigToThresholds(&g_dtu_config, 1U);
        g_force_report = 1U;
    }

    if (flags.time_sync_requested != 0U)
    {
        DTU_SyncTime();
        g_force_report = 1U;
    }

    if (flags.clear_exception != 0U)
    {
        g_dtu_status.current_exception = MED_EXCEPTION_NONE;
        g_dtu_status.take_state = MED_TAKE_IDLE;
        g_dtu_status.active_schedule_slot = 0U;
        g_active_schedule_index = 0xFFU;
        g_reminder_ir_seen = 0U;
        g_local_alert_deadline = 0U;
        g_pending_event = NULL;
        g_force_report = 1U;
    }

    if (old_mode != ThresholdSetting_GetMode())
    {
        LoadConfigFromThresholds();
    }
}

// 根据当前提醒/异常状态控制蜂鸣器节奏。
static void UpdateBuzzerState(void)
{
    uint32_t now = HAL_GetTick();
    uint8_t buzzer_active = 0U;

    if (g_dtu_config.buzzer_enable == 0U)
    {
        SetBuzzerOutput(0U);
        return;
    }

    buzzer_active = (g_dtu_status.reminder_active != 0U) || (now < g_local_alert_deadline);
    if (buzzer_active == 0U)
    {
        SetBuzzerOutput(0U);
        return;
    }

    if ((now - g_last_buzzer_toggle_tick) >= BUZZER_TOGGLE_PERIOD_MS)
    {
        g_last_buzzer_toggle_tick = now;
        SetBuzzerOutput(g_buzzer_output ? 0U : 1U);
    }
}

// 构造当前状态快照，为 OLED 显示和 4G 上报提供统一数据源。
static void BuildStatusSnapshot(void)
{
    uint8_t i = 0U;

    MyRTC_FormatDateTime(g_dtu_status.device_time, sizeof(g_dtu_status.device_time));
    g_dtu_status.net_state = DTU_GetNetState();
    g_dtu_status.schedule_active = IsAnyScheduleEnabled();
    for (i = 0U; i < MED_SCHEDULE_COUNT; i++)
    {
        g_dtu_status.schedules[i] = g_dtu_config.schedules[i];
    }
}

// 时间页：显示当前时间、网络、温湿度以及第 1/2 组计划。
static void DisplayTimePage(void)
{
    RTC_TimeTypeDef time = {0};
    RTC_DateTypeDef date = {0};

    MyRTC_GetDateTime(&date, &time);
    OLED_Printf(0, 0, OLED_8X16, "20%02u-%02u-%02u", date.Year, date.Month, date.Date);
    OLED_Printf(0, 16, OLED_8X16, "%02u:%02u:%02u Net:%s",
                time.Hours, time.Minutes, time.Seconds, g_dtu_status.net_state ? "ON" : "OFF");
    OLED_Printf(0, 32, OLED_8X16, "T:%2.1fC H:%2.0f%%", g_dtu_status.temperature, g_dtu_status.humidity);
    /* 时间页最后一行改为显示当前重量，避免与其他页面的计划时间信息重复。 */
    OLED_Printf(0, 48, OLED_8X16, "Weight:%5.1f", g_dtu_status.pill_weight);
}

// 服药页：面向日常使用，突出显示当前计划、提醒状态、服药状态和异常次数。
static void DisplayMedicinePage(void)
{
    OLED_Printf(0, 0, OLED_8X16, "Take:%s", GetDisplayTakeStateString());
    OLED_Printf(0, 16, OLED_8X16, "Plan:%u",
                g_dtu_status.active_schedule_slot,
                g_dtu_status.reminder_active ? "ON" : "OFF");
    OLED_Printf(0, 32, OLED_8X16, "Exc:%s", DTU_ExceptionString(g_dtu_status.current_exception));
    OLED_Printf(0, 48, OLED_8X16, "Count:%u Bz:%s",
                g_dtu_status.exception_total,
                g_dtu_config.buzzer_enable ? "ON" : "OFF");
}

// 调试页：保留重量、红外和 Delta，便于现场定位“为什么没有判定成功”。
static void DisplayBoxPage(void)
{
    float weight_delta = GetCurrentWeightDelta();

    /* 调试页优先显示“提醒开始重量”和“当前重量”，便于现场判断
       为什么 Delta 不变化，或者为什么未判定为已服药。 */
    OLED_Printf(0, 0, OLED_8X16, "W_start:%.1f ", g_reminder_start_weight);
    OLED_Printf(0, 16, OLED_8X16, "Weight:%.1f ", g_dtu_status.pill_weight);
    OLED_Printf(0, 32, OLED_8X16, "IR:%u Delta:%.1f ",
                g_dtu_status.ir_triggered,
                weight_delta);
    OLED_Printf(0, 48, OLED_8X16, "Plan%u Rem:%s",
                g_dtu_status.active_schedule_slot,
                g_dtu_status.reminder_active ? "ON" : "OFF");
}

// 计划页：显示 4 组定时计划的启用状态和时间，方便整体查看。
static void DisplaySchedulePage(void)
{
    OLED_Printf(0, 0, OLED_8X16, "S1 %s %02u:%02u",
                g_dtu_config.schedules[0].enable ? "ON " : "OFF",
                g_dtu_config.schedules[0].hour, g_dtu_config.schedules[0].minute);
    OLED_Printf(0, 16, OLED_8X16, "S2 %s %02u:%02u",
                g_dtu_config.schedules[1].enable ? "ON " : "OFF",
                g_dtu_config.schedules[1].hour, g_dtu_config.schedules[1].minute);
    OLED_Printf(0, 32, OLED_8X16, "S3 %s %02u:%02u",
                g_dtu_config.schedules[2].enable ? "ON " : "OFF",
                g_dtu_config.schedules[2].hour, g_dtu_config.schedules[2].minute);
    OLED_Printf(0, 48, OLED_8X16, "S4 %s %02u:%02u",
                g_dtu_config.schedules[3].enable ? "ON " : "OFF",
                g_dtu_config.schedules[3].hour, g_dtu_config.schedules[3].minute);
}

// 根据页面索引刷新 OLED。
static void DisplayCurrentPage(void)
{
    OLED_Clear();

    switch (g_display_page)
    {
    case DISPLAY_PAGE_MEDICINE:
        DisplayMedicinePage();
        break;
    case DISPLAY_PAGE_BOX:
        DisplayBoxPage();
        break;
    case DISPLAY_PAGE_SCHEDULE:
        DisplaySchedulePage();
        break;
    case DISPLAY_PAGE_TIME:
    default:
        DisplayTimePage();
        break;
    }

    OLED_Update();
}

// 处理本地按键。
// 正常模式下：
// - KEY1 单击切页
// - KEY1 长按：按当前时间预填 4 组计划后进入设置
// 设置模式下：
// - 由 threshold_setting 模块继续处理浏览/编辑逻辑
static void HandleNormalKeys(void)
{
    static ThresholdSettingMode last_mode = THRESHOLD_SETTING_NORMAL;
    ThresholdSettingMode mode = ThresholdSetting_GetMode();
    int adjust = 0;

    if ((mode == THRESHOLD_SETTING_NORMAL) && Key_Check(KEY_1, KEY_LONG))
    {
        ApplyCurrentTimeSchedulesToThresholds();
        LoadConfigFromThresholds();
        ThresholdSetting_Enter();
        Key_Check(KEY_1, KEY_SINGLE);
        Key_Check(KEY_1, KEY_UP);
        g_force_report = 1U;
        last_mode = ThresholdSetting_GetMode();
        return;
    }

    ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);
    adjust = ThresholdSetting_NeedAdjust();
    if (adjust != 0)
    {
        uint8_t current_index = ThresholdSetting_GetCurrentIndex();
        ThresholdSetting_SetCurrentValue(current_index, ThresholdSetting_GetCurrentValue(current_index) + adjust);
        LoadConfigFromThresholds();
        g_force_report = 1U;
    }

    mode = ThresholdSetting_GetMode();

    if ((mode == THRESHOLD_SETTING_NORMAL) && Key_Check(KEY_1, KEY_SINGLE))
    {
        g_display_page = (DisplayPage_t)((g_display_page + 1U) % DISPLAY_PAGE_COUNT);
    }

    if ((last_mode != THRESHOLD_SETTING_NORMAL) && (mode == THRESHOLD_SETTING_NORMAL))
    {
        LoadConfigFromThresholds();
        g_force_report = 1U;
    }

    last_mode = mode;
}

// 应用初始化入口。
void MedicineBoxApp_Init(void)
{
    Serial_Init();
    Key_Init();
    OLED_Init();
    HX711_Init();
    PrepareDefaultScheduleItems();
    ThresholdSetting_Init(g_setting_items, SETTING_COUNT);
    LoadConfigFromThresholds();
    SetBuzzerOutput(0U);

    OLED_Clear();
    OLED_Printf(0, 0, OLED_8X16, "Medicine Box");
    OLED_Printf(0, 16, OLED_8X16, "4G Init...");
    OLED_Update();

    HAL_Delay(100U);
    HX711_Tare();

    HAL_Delay(200U);
    DTU_Init();
    DTU_SyncTime();
    BuildStatusSnapshot();
    DTU_ReportAttributes(&g_dtu_status);
    g_last_report_tick = HAL_GetTick();
    g_next_report_tick = g_last_report_tick + STATUS_REPORT_PERIOD_MS;
    g_force_report = 0U;
}

// 应用主循环入口。
// 依次执行：下行处理 -> 按键 -> 传感器 -> 状态机 -> 蜂鸣器 -> 上报 -> 显示。
void MedicineBoxApp_Process(void)
{
    uint32_t now = 0U;

    UpdateHeartbeatLed();
    ProcessCloudCommands();
    HandleNormalKeys();
    UpdateSensors();
    ProcessReminderState();
    UpdateBuzzerState();
    BuildStatusSnapshot();
    now = HAL_GetTick();
    if (g_pending_event != NULL)
    {
        Serial_Printf_huart1("[REPORT] event=%s\r\n", g_pending_event);
        DTU_ReportEvent(g_pending_event, &g_dtu_status);
        g_pending_event = NULL;
    }

    if (IsAttributeReportDue(now) != 0U)
    {
        Serial_Printf_huart1("[REPORT] attr due force=%u next=%lu now=%lu\r\n",
                             g_force_report,
                             (unsigned long)g_next_report_tick,
                             (unsigned long)now);
        DTU_ReportAttributes(&g_dtu_status);
        g_force_report = 0U;
        g_last_report_tick = now;
        g_next_report_tick = now + STATUS_REPORT_PERIOD_MS;
    }

    if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL)
    {
        ThresholdSetting_Display();
    }
    else
    {
        DisplayCurrentPage();
    }

    HAL_Delay(20U);
}
