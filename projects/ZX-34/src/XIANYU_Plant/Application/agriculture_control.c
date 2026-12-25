#include "agriculture_control.h"                 /* 执行器控制业务接口 */

#include "Key.h"                                 /* 普通模式按键控制接口 */

#define AGRI_BUZZER_PORT GPIOA                   /* 蜂鸣器端口：PA4 */
#define AGRI_BUZZER_PIN GPIO_PIN_4               /* 蜂鸣器引脚：PA4 */
#define AGRI_FAN_PORT GPIOB                      /* 风扇端口：PB10 */
#define AGRI_FAN_PIN GPIO_PIN_10                 /* 风扇引脚 */
#define AGRI_HEATER_PORT GPIOB                   /* 加热片端口：PB11 */
#define AGRI_HEATER_PIN GPIO_PIN_11              /* 加热片引脚 */

#define AGRI_BUZZER_ACTIVE_LEVEL GPIO_PIN_RESET  /* 蜂鸣器模块低电平触发 */
#define AGRI_FAN_ACTIVE_LEVEL GPIO_PIN_RESET     /* 风扇继电器低电平打开，高电平关闭 */
#define AGRI_HEATER_ACTIVE_LEVEL GPIO_PIN_RESET  /* 加热继电器低电平打开，高电平关闭 */
#define AGRI_BUZZER_PERIOD_MS 500U               /* 报警蜂鸣器断续鸣叫翻转周期 */
#define AGRI_ALARM_SILENCE_MS 15000U             /* 自动模式下一键静音持续时间 */

static GPIO_PinState agriculture_inactive_level(GPIO_PinState active_level)
{
    return (active_level == GPIO_PIN_SET) ? GPIO_PIN_RESET : GPIO_PIN_SET; /* 根据有效电平反推出关闭电平 */
}

static void agriculture_write_output(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState active_level, uint8_t on)
{
    GPIO_PinState level = (on != 0U) ? active_level : agriculture_inactive_level(active_level); /* 生成实际输出电平 */
    HAL_GPIO_WritePin(port, pin, level);           /* 按模块有效电平写入 GPIO */
}

static void agriculture_apply_outputs(uint8_t fan_on, uint8_t heater_on, uint8_t buzzer_on)
{
    agriculture_write_output(AGRI_FAN_PORT, AGRI_FAN_PIN, AGRI_FAN_ACTIVE_LEVEL, fan_on);          /* 写入风扇输出 */
    agriculture_write_output(AGRI_HEATER_PORT, AGRI_HEATER_PIN, AGRI_HEATER_ACTIVE_LEVEL, heater_on); /* 写入加热片输出 */
    agriculture_write_output(AGRI_BUZZER_PORT, AGRI_BUZZER_PIN, AGRI_BUZZER_ACTIVE_LEVEL, buzzer_on); /* 写入蜂鸣器输出 */
}

void agriculture_control_init(void)
{
    agriculture_data_reset_defaults();                /* 恢复所有业务变量默认值 */
    agriculture_apply_outputs(0U, 0U, 0U);            /* 上电后立即关闭全部执行器 */
}

void agriculture_control_process_keys(uint32_t now_ms)
{
    if (Key_Check(KEY_1, KEY_SINGLE) != 0U)           /* KEY1 短按：切换 OLED 页面 */
    {
        g_display_page = (agriculture_display_page_t)((g_display_page + 1U) % AGRI_PAGE_COUNT); /* 页面循环切换 */
    }

    if (Key_Check(KEY_2, KEY_SINGLE) != 0U)           /* KEY2 短按：自动/手动模式切换 */
    {
        g_run_mode = (g_run_mode == AGRI_MODE_AUTO) ? AGRI_MODE_MANUAL : AGRI_MODE_AUTO; /* 模式取反 */
    }

    if (g_run_mode == AGRI_MODE_MANUAL)               /* 手动模式下 KEY3/KEY4 控制设备 */
    {
        if (Key_Check(KEY_3, KEY_SINGLE) != 0U)       /* KEY3 短按：切换当前选中的设备 */
        {
            g_manual_target =
                (agriculture_manual_target_t)((g_manual_target + 1U) % AGRI_MANUAL_TARGET_COUNT); /* 风扇/加热/蜂鸣器循环 */
        }

        if (Key_Check(KEY_4, KEY_SINGLE) != 0U)       /* KEY4 短按：开关当前选中的设备 */
        {
            if (g_manual_target == AGRI_MANUAL_TARGET_FAN) /* 当前选中风扇 */
            {
                g_manual_fan_request ^= 1U;          /* 翻转风扇手动请求 */
            }
            else if (g_manual_target == AGRI_MANUAL_TARGET_HEATER) /* 当前选中加热片 */
            {
                g_manual_heater_request ^= 1U;       /* 翻转加热片手动请求 */
            }
            else                                     /* 当前选中蜂鸣器 */
            {
                g_manual_buzzer_request ^= 1U;       /* 翻转蜂鸣器手动请求 */
            }
        }
    }
    else if (Key_Check(KEY_4, KEY_SINGLE) != 0U)     /* 自动模式下 KEY4：报警静音 */
    {
        g_alarm_mute_deadline_ms = now_ms + AGRI_ALARM_SILENCE_MS; /* 设置静音截止时间 */
    }
}

void agriculture_control_apply_command(const agriculture_command_t *command, uint32_t now_ms)
{
    if (command == NULL)                             /* 防止空指针命令 */
    {
        return;                                     /* 命令无效直接退出 */
    }

    if (command->mode_present != 0U)                 /* 串口下发了模式字段 */
    {
        g_run_mode = command->mode;                  /* 切换自动/手动模式 */
    }

    if (command->fan_present != 0U)                  /* 串口下发了风扇控制字段 */
    {
        g_run_mode = AGRI_MODE_MANUAL;               /* 远程直接控制时切入手动模式 */
        g_manual_fan_request = command->fan_on;      /* 保存风扇目标状态 */
    }

    if (command->heater_present != 0U)               /* 串口下发了加热片控制字段 */
    {
        g_run_mode = AGRI_MODE_MANUAL;               /* 远程直接控制时切入手动模式 */
        g_manual_heater_request = command->heater_on;/* 保存加热片目标状态 */
    }

    if (command->buzzer_present != 0U)               /* 串口下发了蜂鸣器控制字段 */
    {
        g_run_mode = AGRI_MODE_MANUAL;               /* 远程直接控制时切入手动模式 */
        g_manual_buzzer_request = command->buzzer_on;/* 保存蜂鸣器目标状态 */
    }

    if (command->silence_alarm != 0U)                /* 串口下发了静音命令 */
    {
        g_alarm_mute_deadline_ms = now_ms + AGRI_ALARM_SILENCE_MS; /* 刷新静音截止时间 */
    }
}

void agriculture_control_update(uint32_t now_ms)
{
    uint16_t next_alarm_flags = AGRI_ALARM_NONE;     /* 本轮重新计算报警状态 */
    uint8_t fan_target = 0U;                         /* 本轮风扇目标输出 */
    uint8_t heater_target = 0U;                      /* 本轮加热片目标输出 */
    uint8_t buzzer_target = 0U;                      /* 本轮蜂鸣器目标输出 */

    if (g_dht11_valid == 0U)                         /* DHT11 数据无效 */
    {
        next_alarm_flags |= AGRI_ALARM_SENSOR_FAULT; /* 置位传感器故障报警 */
    }
    else                                             /* DHT11 数据有效时比较高低阈值 */
    {
        if (g_temperature_c >= g_temp_high_c)        /* 温度达到或超过高温阈值 */
        {
            next_alarm_flags |= AGRI_ALARM_TEMP_HIGH; /* 置位高温报警 */
        }
        else if (g_temperature_c <= g_temp_low_c)    /* 温度达到或低于低温阈值 */
        {
            next_alarm_flags |= AGRI_ALARM_TEMP_LOW;  /* 置位低温报警 */
        }

        if (g_humidity_percent >= g_humi_high_percent) /* 湿度达到或超过高湿阈值 */
        {
            next_alarm_flags |= AGRI_ALARM_HUMI_HIGH; /* 置位高湿报警 */
        }
        else if (g_humidity_percent <= g_humi_low_percent) /* 湿度达到或低于低湿阈值 */
        {
            next_alarm_flags |= AGRI_ALARM_HUMI_LOW;  /* 置位低湿报警 */
        }
    }

    g_alarm_flags = next_alarm_flags;                 /* 发布本轮报警结果 */

    if ((g_alarm_mute_deadline_ms != 0U) && (now_ms >= g_alarm_mute_deadline_ms)) /* 静音倒计时到期 */
    {
        g_alarm_mute_deadline_ms = 0U;                /* 退出静音状态 */
    }

    if (g_run_mode == AGRI_MODE_AUTO)                 /* 自动模式由温湿度偏差决定执行器 */
    {
        fan_target = ((g_alarm_flags & (AGRI_ALARM_TEMP_HIGH | AGRI_ALARM_HUMI_HIGH)) != 0U) ? 1U : 0U; /* 高温或高湿时通风 */
        heater_target = ((g_alarm_flags & AGRI_ALARM_TEMP_LOW) != 0U) ? 1U : 0U; /* 低温时加热 */
        if (fan_target != 0U)                         /* 风扇已经开启 */
        {
            heater_target = 0U;                       /* 通风优先，避免风扇和加热同时对冲 */
        }
    }
    else                                             /* 手动模式由按键/串口请求决定执行器 */
    {
        fan_target = g_manual_fan_request;            /* 使用手动风扇请求 */
        heater_target = g_manual_heater_request;      /* 使用手动加热请求 */
        buzzer_target = g_manual_buzzer_request;      /* 使用手动蜂鸣器请求 */
    }

    if ((g_alarm_flags != AGRI_ALARM_NONE) && (g_alarm_mute_deadline_ms == 0U)) /* 有报警且未静音 */
    {
        if ((g_last_buzzer_toggle_ms == 0U) ||        /* 报警刚开始 */
            ((now_ms - g_last_buzzer_toggle_ms) >= AGRI_BUZZER_PERIOD_MS)) /* 到达翻转周期 */
        {
            g_last_buzzer_toggle_ms = now_ms;         /* 记录蜂鸣器翻转时间 */
            g_buzzer_on ^= 1U;                        /* 翻转蜂鸣器，实现断续提示 */
        }
        buzzer_target = g_buzzer_on;                  /* 报警时蜂鸣器由断续状态控制 */
    }
    else if (g_run_mode == AGRI_MODE_AUTO)            /* 自动模式无报警或处于静音 */
    {
        g_last_buzzer_toggle_ms = 0U;                 /* 重置断续鸣叫时间基准 */
        g_buzzer_on = 0U;                             /* 自动模式下关闭蜂鸣器 */
    }

    g_fan_on = fan_target;                            /* 保存风扇状态，供显示和上报使用 */
    g_heater_on = heater_target;                      /* 保存加热片状态，供显示和上报使用 */
    g_buzzer_on = buzzer_target;                      /* 保存蜂鸣器状态，供显示和上报使用 */
    agriculture_apply_outputs(g_fan_on, g_heater_on, g_buzzer_on); /* 最终写入 GPIO */
}

const char *agriculture_control_mode_text(agriculture_run_mode_t run_mode)
{
    return (run_mode == AGRI_MODE_AUTO) ? "AUTO" : "MAN"; /* 转为 OLED/JSON 文本 */
}

const char *agriculture_control_target_text(agriculture_manual_target_t target)
{
    if (target == AGRI_MANUAL_TARGET_FAN)            /* 当前选中风扇 */
    {
        return "FAN";                                /* 显示风扇 */
    }
    if (target == AGRI_MANUAL_TARGET_HEATER)         /* 当前选中加热片 */
    {
        return "HEAT";                               /* 显示加热 */
    }
    return "BUZZ";                                   /* 其余情况显示蜂鸣器 */
}

const char *agriculture_control_alarm_text(uint16_t alarm_flags)
{
    if (alarm_flags == AGRI_ALARM_NONE)              /* 没有任何报警 */
    {
        return "NORMAL";                             /* 显示正常 */
    }
    if ((alarm_flags & AGRI_ALARM_SENSOR_FAULT) != 0U) /* 传感器故障优先级最高 */
    {
        return "SENSOR";                             /* 显示传感器故障 */
    }
    if ((alarm_flags & AGRI_ALARM_TEMP_HIGH) != 0U)  /* 温度偏高 */
    {
        return "HOT";                                /* 显示高温 */
    }
    if ((alarm_flags & AGRI_ALARM_TEMP_LOW) != 0U)   /* 温度偏低 */
    {
        return "COLD";                               /* 显示低温 */
    }
    if ((alarm_flags & AGRI_ALARM_HUMI_HIGH) != 0U)  /* 湿度偏高 */
    {
        return "HUMI_H";                             /* 显示高湿 */
    }
    if ((alarm_flags & AGRI_ALARM_HUMI_LOW) != 0U)   /* 湿度偏低 */
    {
        return "HUMI_L";                             /* 显示低湿 */
    }
    return "WARN";                                   /* 兜底报警文本 */
}
