#include "smart_home_control.h"

#include <string.h>

#include "Key.h"

/* 输出控制引脚 */
#define SMART_HOME_FAN_PORT GPIOB
#define SMART_HOME_FAN_PIN GPIO_PIN_0
#define SMART_HOME_LIGHT_PORT GPIOA
#define SMART_HOME_LIGHT_PIN GPIO_PIN_8
#define SMART_HOME_BUZZER_PORT GPIOB
#define SMART_HOME_BUZZER_PIN GPIO_PIN_7

/* 控制滞回与告警相关参数 */
#define SMART_HOME_TEMPERATURE_HYSTERESIS_C 1.0f
#define SMART_HOME_HUMIDITY_HYSTERESIS_PERCENT 4.0f
#define SMART_HOME_LIGHT_HYSTERESIS_LUX 40U
#define SMART_HOME_MQ2_HYSTERESIS_PPM 40.0f
#define SMART_HOME_BUZZER_PERIOD_MS 200U
#define SMART_HOME_ALARM_SILENCE_MS 15000U

static void smart_home_apply_outputs(const home_output_state_t *output_state)
{
    /* 将逻辑状态真正写入 GPIO，驱动风扇、灯光和蜂鸣器 */
    HAL_GPIO_WritePin(SMART_HOME_FAN_PORT,
                      SMART_HOME_FAN_PIN,
                      (output_state->fan_on != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(SMART_HOME_LIGHT_PORT,
                      SMART_HOME_LIGHT_PIN,
                      (output_state->light_on != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(SMART_HOME_BUZZER_PORT,
                      SMART_HOME_BUZZER_PIN,
                      (output_state->buzzer_on != 0U) ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

static uint8_t smart_home_presence_active(const smart_home_state_t *state, uint32_t now_ms)
{
    if (state == NULL)
    {
        return 0U;
    }

    if (state->sensor_data.presence_detected != 0U)
    {
        /* 只要当前采样周期检测到 PIR 有效，就立即认为“有人”。 */
        return 1U;
    }

    /* 即使当前没有再次触发，也在保持时间内认为“有人” */
    if ((state->presence_deadline_ms != 0U) && (now_ms < state->presence_deadline_ms))
    {
        return 1U;
    }

    return 0U;
}

void smart_home_control_init(smart_home_state_t *state)
{
    if (state == NULL)
    {
        return;
    }

    (void)memset(state, 0, sizeof(*state));
    /* 配置系统默认模式与阈值 */
    state->run_mode = HOME_MODE_AUTO;
    state->display_page = HOME_PAGE_ENVIRONMENT;
    state->manual_target = HOME_MANUAL_TARGET_FAN;
    state->thresholds.temperature_high_c = 30.0f;
    state->thresholds.humidity_high_percent = 75.0f;
    state->thresholds.light_low_lux = 120U;
    state->thresholds.mq2_control_ppm = 300.0f;
    state->thresholds.presence_hold_ms = 30000U;
    /* 上电时刷新一次输出，确保执行器处于可控初始状态 */
    smart_home_apply_outputs(&state->output_state);
}

void smart_home_control_process_keys(smart_home_state_t *state, uint32_t now_ms)
{
    if (state == NULL)
    {
        return;
    }

    if (Key_Check(KEY_1, KEY_SINGLE) != 0U)
    {
        /* KEY1：OLED 页面轮换 */
        state->display_page = (home_display_page_t)((state->display_page + 1U) % HOME_PAGE_COUNT);
    }

    if (Key_Check(KEY_2, KEY_SINGLE) != 0U)
    {
        /* KEY2：自动与手动模式切换 */
        state->run_mode = (state->run_mode == HOME_MODE_AUTO) ? HOME_MODE_MANUAL : HOME_MODE_AUTO;
        if (state->run_mode == HOME_MODE_MANUAL)
        {
            /* 每次进入手动模式都默认把焦点切回风扇，避免用户不知道当前控制对象是谁。 */
            state->manual_target = HOME_MANUAL_TARGET_FAN;
        }
    }

    if (state->run_mode == HOME_MODE_MANUAL)
    {
        if (Key_Check(KEY_3, KEY_SINGLE) != 0U)
        {
            /* 手动模式下 KEY3 在受控对象之间循环切换 */
            state->manual_target =
                (home_manual_target_t)((state->manual_target + 1U) % HOME_MANUAL_TARGET_COUNT);
        }

        if (Key_Check(KEY_4, KEY_SINGLE) != 0U)
        {
            /* 手动模式下 KEY4 对当前选中的对象执行开关控制 */
            if (state->manual_target == HOME_MANUAL_TARGET_LIGHT)
            {
                state->manual_light_request ^= 1U;
            }
            else
            {
                state->manual_fan_request ^= 1U;
            }
        }
    }
    else if (Key_Check(KEY_4, KEY_SINGLE) != 0U)
    {
        /* 自动模式下 KEY4 仅用于临时静音 */
        state->alarm_mute_deadline_ms = now_ms + SMART_HOME_ALARM_SILENCE_MS;
    }
}

void smart_home_control_apply_command(smart_home_state_t *state,
                                      const home_command_t *command,
                                      uint32_t now_ms)
{
    if ((state == NULL) || (command == NULL))
    {
        return;
    }

    if (command->link_activity != 0U)
    {
        /* 远程链路有活动时刷新在线时间戳 */
        state->last_remote_activity_ms = now_ms;
    }

    if (command->mode_present != 0U)
    {
        /* 外部命令可直接切换运行模式 */
        state->run_mode = command->mode;
        if (state->run_mode == HOME_MODE_MANUAL)
        {
            state->manual_target = HOME_MANUAL_TARGET_FAN;
        }
    }

    if (command->fan_present != 0U)
    {
        /* 直接更新手动请求，若未显式带模式则默认进入手动 */
        state->manual_fan_request = command->fan_on;
        state->manual_target = HOME_MANUAL_TARGET_FAN;
        if (command->mode_present == 0U)
        {
            state->run_mode = HOME_MODE_MANUAL;
        }
    }

    if (command->light_present != 0U)
    {
        /* 灯光控制与风扇控制采用同样的处理策略 */
        state->manual_light_request = command->light_on;
        state->manual_target = HOME_MANUAL_TARGET_LIGHT;
        if (command->mode_present == 0U)
        {
            state->run_mode = HOME_MODE_MANUAL;
        }
    }

    if (command->silence_alarm != 0U)
    {
        /* 外部命令也可以触发蜂鸣器静音 */
        state->alarm_mute_deadline_ms = now_ms + SMART_HOME_ALARM_SILENCE_MS;
    }

    if (command->wifi_state_present != 0U)
    {
        /* WiFi 在线标志来自 ESP32-C3 上报 */
        state->output_state.wifi_online = command->wifi_online;
        if (command->wifi_online != 0U)
        {
            state->last_remote_activity_ms = now_ms;
        }
        else
        {
            state->last_remote_activity_ms = 0U;
        }
    }

    if (command->temperature_high_present != 0U)
    {
        state->thresholds.temperature_high_c = command->temperature_high_c;
    }

    if (command->humidity_high_present != 0U)
    {
        state->thresholds.humidity_high_percent = command->humidity_high_percent;
    }

    if (command->light_low_present != 0U)
    {
        state->thresholds.light_low_lux = command->light_low_lux;
    }

    if (command->mq2_control_present != 0U)
    {
        state->thresholds.mq2_control_ppm = command->mq2_control_ppm;
    }
}

void smart_home_control_update(smart_home_state_t *state, uint32_t now_ms)
{
    uint16_t alarm_flags = HOME_ALARM_NONE;
    uint8_t presence_active;
    uint8_t next_fan_state = 0U;
    uint8_t next_light_state = 0U;

    if (state == NULL)
    {
        return;
    }

    if (state->sensor_data.presence_detected != 0U)
    {
        /* PIR 触发后刷新“有人保持时间” */
        state->presence_deadline_ms = now_ms + state->thresholds.presence_hold_ms;
    }
    presence_active = smart_home_presence_active(state, now_ms);
    state->output_state.occupancy_active = presence_active;

    if ((state->sensor_data.dht11_valid == 0U) || (state->sensor_data.bh1750_valid == 0U))
    {
        /* 关键传感器失效即判定为传感器故障报警。
         * 这里没有细分是哪一个设备坏了，而是统一上抛成 SENSOR。 */
        alarm_flags |= HOME_ALARM_SENSOR_FAULT;
    }

    if ((state->sensor_data.dht11_valid != 0U) &&
        (state->sensor_data.temperature_c >= state->thresholds.temperature_high_c))
    {
        /* 高温直接置位报警 */
        alarm_flags |= HOME_ALARM_TEMPERATURE_HIGH;
    }

    if (state->sensor_data.mq2_ppm >= state->thresholds.mq2_control_ppm)
    {
        /* MQ-2 超过联动阈值时同时触发报警 */
        alarm_flags |= HOME_ALARM_MQ2_HIGH;
    }

    /* 报警位图会被 OLED 和上报协议同时读取。 */
    state->output_state.alarm_flags = alarm_flags;

    if (state->run_mode == HOME_MODE_AUTO)
    {
        /* 自动模式下根据温湿度、MQ-2 和人体/光照进行联动控制 */
        if (state->sensor_data.dht11_valid != 0U)
        {
            if ((state->sensor_data.temperature_c >= state->thresholds.temperature_high_c) ||
                (state->sensor_data.humidity_percent >= state->thresholds.humidity_high_percent))
            {
                next_fan_state = 1U;
            }
            else if ((state->output_state.fan_on != 0U) &&
                     ((state->sensor_data.temperature_c >=
                       (state->thresholds.temperature_high_c - SMART_HOME_TEMPERATURE_HYSTERESIS_C)) ||
                      (state->sensor_data.humidity_percent >=
                       (state->thresholds.humidity_high_percent - SMART_HOME_HUMIDITY_HYSTERESIS_PERCENT))))
            {
                /* 通过滞回防止风扇因临界抖动频繁开关 */
                next_fan_state = 1U;
            }
        }

        if ((state->sensor_data.mq2_ppm >= state->thresholds.mq2_control_ppm) ||
            ((state->output_state.fan_on != 0U) &&
             (state->sensor_data.mq2_ppm >=
              (state->thresholds.mq2_control_ppm - SMART_HOME_MQ2_HYSTERESIS_PPM))))
        {
            next_fan_state = 1U;
        }

        if ((presence_active != 0U) && (state->sensor_data.bh1750_valid != 0U))
        {
            /* 只有确认“有人”且光照不足时才自动开灯 */
            if ((state->sensor_data.light_lux <= state->thresholds.light_low_lux) ||
                ((state->output_state.light_on != 0U) &&
                 (state->sensor_data.light_lux <=
                  (uint16_t)(state->thresholds.light_low_lux + SMART_HOME_LIGHT_HYSTERESIS_LUX))))
            {
                next_light_state = 1U;
            }
        }
    }
    else
    {
        /* 手动模式下直接采用用户请求状态；
         * 自动联动逻辑不再决定灯光和风扇。 */
        next_fan_state = state->manual_fan_request;
        next_light_state = state->manual_light_request;
    }

    if ((alarm_flags & HOME_ALARM_MQ2_HIGH) != 0U)
    {
        /* MQ-2 超限时无论模式如何，都强制开风扇排风 */
        next_fan_state = 1U;
    }

    /* 先在 RAM 中更新输出状态，再统一写 GPIO。 */
    state->output_state.fan_on = next_fan_state;
    state->output_state.light_on = next_light_state;

    /* 当前版本中 OLED 的 WiFi 显示改为“状态锁存”方式：
     * 只要 ESP32 明确上报 WIFI=1，就保持显示 ON；
     * 只有收到 WIFI=0 时才切换为 OFF。 */

    if ((state->alarm_mute_deadline_ms != 0U) && (now_ms >= state->alarm_mute_deadline_ms))
    {
        /* 静音到期后恢复报警能力 */
        state->alarm_mute_deadline_ms = 0U;
    }

    if (((alarm_flags & (HOME_ALARM_MQ2_HIGH | HOME_ALARM_SENSOR_FAULT)) == 0U) ||
        (state->alarm_mute_deadline_ms != 0U))
    {
        /* 没有高优先级报警或处于静音期间时关闭蜂鸣器 */
        state->output_state.buzzer_on = 0U;
        state->last_buzzer_toggle_ms = 0U;
    }
    else if ((state->last_buzzer_toggle_ms == 0U) ||
             ((now_ms - state->last_buzzer_toggle_ms) >= SMART_HOME_BUZZER_PERIOD_MS))
    {
        /* 通过周期翻转实现断续蜂鸣效果 */
        state->last_buzzer_toggle_ms = now_ms;
        state->output_state.buzzer_on ^= 1U;
    }

    /* 将最终状态下发到执行器 */
    smart_home_apply_outputs(&state->output_state);
}

const char *smart_home_control_mode_text(home_run_mode_t run_mode)
{
    /* 返回用于界面显示和协议上报的模式文本 */
    return (run_mode == HOME_MODE_AUTO) ? "AUTO" : "MAN";
}

const char *smart_home_control_target_text(home_manual_target_t target)
{
    /* 当前版本只有两个手动控制对象：风扇和灯光。 */
    if (target == HOME_MANUAL_TARGET_LIGHT)
    {
        return "LIGHT";
    }
    return "FAN";
}

const char *smart_home_control_alarm_text(uint16_t alarm_flags)
{
    /* 报警文本按优先级返回，便于界面和上位机快速识别 */
    if (alarm_flags == HOME_ALARM_NONE)
    {
        return "NORMAL";
    }
    if ((alarm_flags & HOME_ALARM_MQ2_HIGH) != 0U)
    {
        return "MQ2";
    }
    if ((alarm_flags & HOME_ALARM_SENSOR_FAULT) != 0U)
    {
        return "SENSOR";
    }
    if ((alarm_flags & HOME_ALARM_TEMPERATURE_HIGH) != 0U)
    {
        return "TEMP";
    }
    return "WARN";
}
