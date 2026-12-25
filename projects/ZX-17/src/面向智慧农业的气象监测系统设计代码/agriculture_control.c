#include "agriculture_control.h" /* 报警控制业务接口 */

#include "Key.h" /* 按键检测接口 */

#define AGRI_BUZZER_PORT GPIOB             /* 蜂鸣器端口 */
#define AGRI_BUZZER_PIN GPIO_PIN_7         /* 蜂鸣器引脚 PB7 */
#define AGRI_BUZZER_PERIOD_MS 500U         /* 报警时蜂鸣器断续响的翻转周期 */
#define AGRI_ALARM_SILENCE_MS 15000U       /* 一键静音持续时间 */
#define AGRI_LINK_ONLINE_TIMEOUT_MS 15000U /* 通信链路无活动超时判离线 */

static void agriculture_apply_buzzer(uint8_t buzzer_on) /* 根据逻辑状态驱动蜂鸣器 GPIO */
{
    HAL_GPIO_WritePin(AGRI_BUZZER_PORT,                                   /* 低电平触发蜂鸣器模块 */
                      AGRI_BUZZER_PIN,                                    /* 输出到 PB7 */
                      (buzzer_on != 0U) ? GPIO_PIN_RESET : GPIO_PIN_SET); /* ON 输出低电平，OFF 输出高电平 */
}

void agriculture_control_init(void) /* 初始化控制层 */
{
    agriculture_data_reset_defaults(); /* 恢复业务全局变量默认值 */
    agriculture_apply_buzzer(0U);      /* 确保上电后蜂鸣器关闭 */
}

void agriculture_control_process_keys(uint32_t now_ms) /* 普通模式按键处理 */
{
    if (Key_Check(KEY_1, KEY_SINGLE) != 0U) /* KEY1 短按切换 OLED 页面 */
    {
        g_display_page = (agriculture_display_page_t)((g_display_page + 1U) % AGRI_PAGE_COUNT); /* 页面循环递增 */
    }

    if (Key_Check(KEY_2, KEY_SINGLE) != 0U) /* KEY2 短按切换自动/手动模式 */
    {
        g_run_mode = (g_run_mode == AGRI_MODE_AUTO) ? AGRI_MODE_MANUAL : AGRI_MODE_AUTO; /* AUTO 与 MANUAL 互切 */
    }

    if (g_run_mode == AGRI_MODE_MANUAL) /* 手动模式下 KEY3/KEY4 控制执行对象 */
    {
        if (Key_Check(KEY_3, KEY_SINGLE) != 0U) /* KEY3 切换手动控制目标 */
        {
            g_manual_target =
                (agriculture_manual_target_t)((g_manual_target + 1U) % AGRI_MANUAL_TARGET_COUNT); /* 当前只有蜂鸣器，保留扩展 */
        }

        if (Key_Check(KEY_4, KEY_SINGLE) != 0U) /* KEY4 手动开关当前目标 */
        {
            g_manual_buzzer_request ^= 1U; /* 翻转手动蜂鸣器请求 */
        }
    }
    else if (Key_Check(KEY_4, KEY_SINGLE) != 0U) /* 自动模式下 KEY4 用于报警静音 */
    {
        g_alarm_mute_deadline_ms = now_ms + AGRI_ALARM_SILENCE_MS; /* 设置静音截止时间 */
    }
}

void agriculture_control_apply_command(const agriculture_command_t *command, uint32_t now_ms) /* 应用串口/语音命令 */
{
    if (command == NULL) /* 空命令保护 */
    {
        return;
    }

    if (command->link_activity != 0U) /* 远程链路有活动 */
    {
        g_last_cellular_activity_ms = now_ms; /* 记录 4G 最近活动时间 */
        g_cellular_online = 1U;               /* 标记 4G 在线 */
    }

    if (command->mode_present != 0U) /* 下发了工作模式 */
    {
        g_run_mode = command->mode; /* 切换 AUTO/MANUAL */
    }

    if (command->buzzer_present != 0U) /* 下发了蜂鸣器命令 */
    {
        if (command->buzzer_on == 0U) /* buzzer=0 表示静音当前报警 */
        {
            g_alarm_mute_deadline_ms = now_ms + AGRI_ALARM_SILENCE_MS; /* 设置静音倒计时 */
        }
        else
        {
            g_run_mode = AGRI_MODE_MANUAL; /* 手动打开蜂鸣器时切到手动模式 */
            g_manual_buzzer_request = 1U;  /* 请求蜂鸣器开启 */
        }
    }

    if (command->silence_alarm != 0U) /* 语音或远程静音命令 */
    {
        g_alarm_mute_deadline_ms = now_ms + AGRI_ALARM_SILENCE_MS; /* 刷新静音截止时间 */
    }

    if (command->cellular_present != 0U) /* 下发/解析到 4G 状态 */
    {
        g_cellular_online = command->cellular_online;                                 /* 同步 4G 在线状态 */
        g_last_cellular_activity_ms = (command->cellular_online != 0U) ? now_ms : 0U; /* 在线记录时间，离线清零 */
    }

    if (command->lora_present != 0U) /* 下发/解析到 LoRa 状态 */
    {
        g_lora_online = command->lora_online;                                 /* 同步 LoRa 在线状态 */
        g_last_lora_activity_ms = (command->lora_online != 0U) ? now_ms : 0U; /* 在线记录时间，离线清零 */
    }

    if (command->air_temp_high_present != 0U) /* 高温阈值命令 */
    {
        g_air_temp_high_c = command->air_temp_high_c; /* 更新高温阈值 */
    }
    if (command->air_temp_low_present != 0U) /* 低温阈值命令 */
    {
        g_air_temp_low_c = command->air_temp_low_c; /* 更新低温阈值 */
    }
    if (command->uv_high_present != 0U) /* 紫外线阈值命令 */
    {
        g_uv_high_index = command->uv_high_index; /* 更新紫外线阈值 */
    }
    if (command->rain_high_present != 0U) /* 暴雨阈值命令 */
    {
        g_rain_high_percent = command->rain_high_percent; /* 更新雨滴阈值 */
    }
    if (command->soil_low_present != 0U) /* 土壤缺水阈值命令 */
    {
        g_soil_low_percent = command->soil_low_percent; /* 更新土壤湿度下限 */
    }
    if (command->wind_high_present != 0U) /* 大风阈值命令 */
    {
        g_wind_high_ms = command->wind_high_ms; /* 更新风速阈值 */
    }
}

void agriculture_control_update(uint32_t now_ms) /* 周期更新报警位和蜂鸣器输出 */
{
    uint16_t next_alarm_flags = AGRI_ALARM_NONE; /* 本轮重新计算得到的报警位图 */
    uint8_t buzzer_target = 0U;                  /* 本轮最终要输出的蜂鸣器逻辑状态 */

    if ((g_dht11_valid == 0U) || (g_ds18b20_valid == 0U) || (g_bmp280_valid == 0U)) /* 任一数字传感器失效 */
    {
        next_alarm_flags |= AGRI_ALARM_SENSOR_FAULT; /* 置位传感器故障报警 */
    }

    if ((g_dht11_valid != 0U) && (g_air_temperature_c >= g_air_temp_high_c)) /* 空气温度超过上限 */
    {
        next_alarm_flags |= AGRI_ALARM_AIR_TEMP_HIGH; /* 置位高温报警 */
    }

    if ((g_dht11_valid != 0U) && (g_air_temperature_c <= g_air_temp_low_c)) /* 空气温度低于下限 */
    {
        next_alarm_flags |= AGRI_ALARM_AIR_TEMP_LOW; /* 置位低温报警 */
    }

    if (g_uv_index >= g_uv_high_index) /* 紫外线等级超过阈值 */
    {
        next_alarm_flags |= AGRI_ALARM_UV_HIGH; /* 置位紫外线报警 */
    }

    if (g_rain_percent >= g_rain_high_percent) /* 降雨强度超过暴雨阈值 */
    {
        next_alarm_flags |= AGRI_ALARM_RAIN_HIGH; /* 置位暴雨报警 */
    }

    if (g_soil_humidity_percent <= g_soil_low_percent) /* 土壤湿度低于缺水阈值 */
    {
        next_alarm_flags |= AGRI_ALARM_SOIL_DRY; /* 置位土壤干旱报警 */
    }

    if (g_wind_speed_ms >= g_wind_high_ms) /* 风速超过大风阈值 */
    {
        next_alarm_flags |= AGRI_ALARM_WIND_HIGH; /* 置位大风报警 */
    }

    g_alarm_flags = next_alarm_flags; /* 用本轮结果覆盖全局报警状态 */

    if ((g_last_cellular_activity_ms != 0U) &&                                  /* 4G 曾经在线 */
        ((now_ms - g_last_cellular_activity_ms) > AGRI_LINK_ONLINE_TIMEOUT_MS)) /* 超过无活动时间 */
    {
        g_cellular_online = 0U; /* 判定 4G 离线 */
    }

    if ((g_last_lora_activity_ms != 0U) &&                                  /* LoRa 曾经在线 */
        ((now_ms - g_last_lora_activity_ms) > AGRI_LINK_ONLINE_TIMEOUT_MS)) /* 超过无活动时间 */
    {
        g_lora_online = 0U; /* 判定 LoRa 离线 */
    }

    if ((g_alarm_mute_deadline_ms != 0U) && (now_ms >= g_alarm_mute_deadline_ms)) /* 静音时间到期 */
    {
        g_alarm_mute_deadline_ms = 0U; /* 清除静音状态 */
    }

    if ((g_alarm_flags != AGRI_ALARM_NONE) && (g_alarm_mute_deadline_ms == 0U)) /* 有报警且未静音 */
    {
        if ((g_last_buzzer_toggle_ms == 0U) ||                             /* 报警刚开始 */
            ((now_ms - g_last_buzzer_toggle_ms) >= AGRI_BUZZER_PERIOD_MS)) /* 到达蜂鸣器翻转周期 */
        {
            g_last_buzzer_toggle_ms = now_ms; /* 记录本次翻转时间 */
            g_buzzer_on ^= 1U;                /* 翻转蜂鸣器，实现断续报警 */
        }
        buzzer_target = g_buzzer_on; /* 报警时输出断续状态 */
    }
    else
    {
        g_last_buzzer_toggle_ms = 0U;                        /* 无报警或静音时重置翻转计时 */
        buzzer_target = ((g_run_mode == AGRI_MODE_MANUAL) && /* 只有手动模式允许手动蜂鸣器持续开 */
                         (g_manual_buzzer_request != 0U))
                            ? 1U
                            : 0U;
        g_buzzer_on = buzzer_target; /* 同步显示/上报用蜂鸣器状态 */
    }

    agriculture_apply_buzzer(buzzer_target); /* 最终写 GPIO */
}

const char *agriculture_control_mode_text(agriculture_run_mode_t run_mode) /* 将模式枚举转为显示文本 */
{
    return (run_mode == AGRI_MODE_AUTO) ? "AUTO" : "MAN";
}

const char *agriculture_control_target_text(agriculture_manual_target_t target) /* 将手动目标转为显示文本 */
{
    (void)target;  /* 当前只有一个目标，暂时不需要区分 */
    return "BUZZ"; /* 手动目标显示为蜂鸣器 */
}

const char *agriculture_control_alarm_text(uint16_t alarm_flags) /* 将报警位图转为短文本 */
{
    if (alarm_flags == AGRI_ALARM_NONE) /* 没有任何报警 */
    {
        return "NORMAL";
    }
    if ((alarm_flags & AGRI_ALARM_SENSOR_FAULT) != 0U) /* 优先提示传感器故障 */
    {
        return "SENSOR";
    }
    if ((alarm_flags & AGRI_ALARM_RAIN_HIGH) != 0U) /* 暴雨报警 */
    {
        return "RAIN";
    }
    if ((alarm_flags & AGRI_ALARM_SOIL_DRY) != 0U) /* 土壤缺水报警 */
    {
        return "DRY";
    }
    if ((alarm_flags & AGRI_ALARM_UV_HIGH) != 0U) /* 紫外线报警 */
    {
        return "UV";
    }
    if ((alarm_flags & AGRI_ALARM_WIND_HIGH) != 0U) /* 大风报警 */
    {
        return "WIND";
    }
    if ((alarm_flags & AGRI_ALARM_AIR_TEMP_HIGH) != 0U) /* 高温报警 */
    {
        return "HOT";
    }
    if ((alarm_flags & AGRI_ALARM_AIR_TEMP_LOW) != 0U) /* 低温报警 */
    {
        return "COLD";
    }
    return "WARN"; /* 兜底文本 */
}
