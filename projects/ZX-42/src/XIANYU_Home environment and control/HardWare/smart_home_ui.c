#include "smart_home_ui.h"

#include "OLED.h"

static int smart_home_round_to_int(float value)
{
    /* 将浮点量四舍五入后显示为整数，提升 OLED 可读性 */
    return (value >= 0.0f) ? (int)(value + 0.5f) : (int)(value - 0.5f);
}

void smart_home_ui_render(const smart_home_state_t *state)
{
    if (state == NULL)
    {
        return;
    }

    /* 每次完整重绘前先清屏 */
    OLED_Clear();

    switch (state->display_page)
    {
    case HOME_PAGE_DEVICE:
        /* 设备页：将报警信息单独占一行，避免字符串过长被截断 */
        if (state->run_mode == HOME_MODE_MANUAL)
        {
            /* 手动模式下在标题里附带当前焦点对象，便于用户知道 KEY4 将控制谁。 */
            OLED_Printf(0, 0, OLED_8X16, "ACT %s %s",
                        smart_home_control_mode_text(state->run_mode),
                        smart_home_control_target_text(state->manual_target));
        }
        else
        {
            OLED_Printf(0, 0, OLED_8X16, "ACT %s",
                        smart_home_control_mode_text(state->run_mode));
        }
        OLED_Printf(0, 16, OLED_8X16, "Fan:%s Light:%s",
                    (state->output_state.fan_on != 0U) ? "ON" : "OFF",
                    (state->output_state.light_on != 0U) ? "ON" : "OFF");
        OLED_Printf(0, 32, OLED_8X16, "Buzz:%s Wi:%s",
                    (state->output_state.buzzer_on != 0U) ? "ON" : "OFF",
                    (state->output_state.wifi_online != 0U) ? "ON" : "OFF");
        OLED_Printf(0, 48, OLED_8X16, "Alarm:%s",
                    smart_home_control_alarm_text(state->output_state.alarm_flags));
        break;

    case HOME_PAGE_THRESHOLD:
        /* 阈值页：显示当前控制所依据的关键阈值。
         * 若用户长按 KEY1，则会跳到更细的参数设置界面。 */
        OLED_Printf(0, 0, OLED_8X16, "THRESHOLD");
        OLED_Printf(0, 16, OLED_8X16, "T:%d H:%d",
                    smart_home_round_to_int(state->thresholds.temperature_high_c),
                    smart_home_round_to_int(state->thresholds.humidity_high_percent));
        OLED_Printf(0, 32, OLED_8X16, "L:%u MQ:%d",
                    (unsigned int)state->thresholds.light_low_lux,
                    smart_home_round_to_int(state->thresholds.mq2_control_ppm));
        OLED_Printf(0, 48, OLED_8X16, "Wi:%s PIR:%s",
                    (state->output_state.wifi_online != 0U) ? "ON" : "OFF",
                    (state->output_state.occupancy_active != 0U) ? "Y" : "N");
        break;

    case HOME_PAGE_ENVIRONMENT:
    default:
        /* 环境页：默认主页，优先展示论文答辩最常看的监测量。 */
        OLED_Printf(0, 0, OLED_8X16, "ENV %s", smart_home_control_mode_text(state->run_mode));
        OLED_Printf(0, 16, OLED_8X16, "T:%dC H:%d%%",
                    smart_home_round_to_int(state->sensor_data.temperature_c),
                    smart_home_round_to_int(state->sensor_data.humidity_percent));
        OLED_Printf(0, 32, OLED_8X16, "L:%u MQ:%d",
                    (unsigned int)state->sensor_data.light_lux,
                    smart_home_round_to_int(state->sensor_data.mq2_ppm));
        OLED_Printf(0, 48, OLED_8X16, "PIR:%s Wifi:%s",
                    (state->output_state.occupancy_active != 0U) ? "Y" : "N",
                    (state->output_state.wifi_online != 0U) ? "ON" : "OFF");
        break;
    }

    /* 将显存刷新到 OLED 模块 */
    OLED_Update();
}
