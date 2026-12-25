#include "agriculture_ui.h"                         /* OLED 业务显示接口 */

#include "OLED.h"                                   /* OLED 底层绘制函数 */
#include "agriculture_control.h"                    /* 模式/报警文本转换函数 */

static int agriculture_round_to_int(float value)     /* float 四舍五入为整数，便于小屏显示 */
{
    return (value >= 0.0f) ? (int)(value + 0.5f) : (int)(value - 0.5f); /* 正负数分别处理 */
}

static const char *agriculture_ui_buzzer_text(void)  /* 根据业务状态返回蜂鸣器显示文本 */
{
    uint32_t now_ms = HAL_GetTick();                 /* 获取当前 tick 判断静音是否还有效 */

    if ((g_alarm_mute_deadline_ms != 0U) && (now_ms < g_alarm_mute_deadline_ms)) /* 静音倒计时未结束 */
    {
        return "MUTE";
    }

    if (g_alarm_flags != AGRI_ALARM_NONE)            /* 有报警时显示 ALARM，而不是瞬时 ON/OFF */
    {
        return "ALARM";
    }

    return (g_buzzer_on != 0U) ? "ON" : "OFF";       /* 无报警时显示手动蜂鸣器状态 */
}

void agriculture_ui_render(void)                     /* 根据当前页面刷新 OLED */
{
    OLED_Clear();                                    /* 每次整屏重绘，避免旧字符残留 */

    switch (g_display_page)                          /* 根据 KEY1 选择的页面渲染不同内容 */
    {
    case AGRI_PAGE_FIELD:                            /* 农田环境页面 */
        OLED_Printf(0, 0, OLED_8X16, "FIELD %s", agriculture_control_mode_text(g_run_mode)); /* 标题+模式 */
        OLED_Printf(0, 16, OLED_8X16, "SoilT:%dC H:%u%%",
                    agriculture_round_to_int(g_soil_temperature_c), /* 土壤温度 */
                    (unsigned int)g_soil_humidity_percent);         /* 土壤湿度 */
        OLED_Printf(0, 32, OLED_8X16, "Rain:%u%% UV:%u",
                    (unsigned int)g_rain_percent,       /* 降雨强度 */
                    (unsigned int)g_uv_index);          /* 紫外线等级 */
        OLED_Printf(0, 48, OLED_8X16, "Wind:%dm/s",
                    agriculture_round_to_int(g_wind_speed_ms));     /* 风速 */
        break;

    case AGRI_PAGE_NETWORK:                          /* 通信和报警状态页面 */
        OLED_Printf(0, 0, OLED_8X16, "NET %s", agriculture_control_mode_text(g_run_mode)); /* 标题+模式 */
        OLED_Printf(0, 16, OLED_8X16, "4G:%s LoRa:%s",
                    (g_cellular_online != 0U) ? "ON" : "OFF", /* 4G 在线状态 */
                    (g_lora_online != 0U) ? "ON" : "OFF");    /* LoRa 在线状态 */
        OLED_Printf(0, 32, OLED_8X16, "Buzz:%s",
                    agriculture_ui_buzzer_text());             /* 蜂鸣器业务状态 */
        OLED_Printf(0, 48, OLED_8X16, "Alarm:%s",
                    agriculture_control_alarm_text(g_alarm_flags)); /* 报警文本 */
        break;

    case AGRI_PAGE_THRESHOLD:                        /* 阈值概览页面 */
        OLED_Printf(0, 0, OLED_8X16, "THRESHOLD");   /* 页面标题 */
        OLED_Printf(0, 16, OLED_8X16, "Air:%d/%d UV:%u",
                    agriculture_round_to_int(g_air_temp_low_c),  /* 空气低温阈值 */
                    agriculture_round_to_int(g_air_temp_high_c), /* 空气高温阈值 */
                    (unsigned int)g_uv_high_index);              /* 紫外线阈值 */
        OLED_Printf(0, 32, OLED_8X16, "Rain:%u%%Soil:%u%%",
                    (unsigned int)g_rain_high_percent,           /* 暴雨阈值 */
                    (unsigned int)g_soil_low_percent);           /* 土壤缺水阈值 */
        OLED_Printf(0, 48, OLED_8X16, "Wind:%dm/s",
                    agriculture_round_to_int(g_wind_high_ms));   /* 大风阈值 */
        break;

    case AGRI_PAGE_ADC_RAW:                          /* ADC 调试页面 */
        OLED_Printf(0, 0, OLED_8X16, "ADC RAW");     /* 页面标题 */
        OLED_Printf(0, 16, OLED_8X16, "UV:%u Soil:%u",
                    (unsigned int)g_uv_adc,          /* PA0 紫外线原始值 */
                    (unsigned int)g_soil_adc);       /* PA4 土壤湿度原始值 */
        OLED_Printf(0, 32, OLED_8X16, "Rain:%u",
                    (unsigned int)g_rain_adc);       /* PA1 雨滴原始值 */
        OLED_Printf(0, 48, OLED_8X16, "Wind:%u",
                    (unsigned int)g_wind_adc);       /* PA5 风速原始值 */
        break;

    case AGRI_PAGE_MAIN:                             /* 主页面 */
    default:                                         /* 异常页面值也回到主页面 */
        OLED_Printf(0, 0, OLED_8X16, "AGRI %s", agriculture_control_mode_text(g_run_mode)); /* 标题+模式 */
        OLED_Printf(0, 16, OLED_8X16, "T:%dC H:%d%%",
                    agriculture_round_to_int(g_air_temperature_c),   /* 空气温度 */
                    agriculture_round_to_int(g_air_humidity_percent));/* 空气湿度 */
        OLED_Printf(0, 32, OLED_8X16, "P:%lukPa",
                    (unsigned long)(g_pressure_pa / 1000UL));        /* 气压换算为 kPa 显示 */
        OLED_Printf(0, 48, OLED_8X16, "Alarm:%s",
                    agriculture_control_alarm_text(g_alarm_flags));  /* 报警文本 */
        break;
    }

    OLED_Update();                                    /* 将显存内容刷新到 OLED 屏幕 */
}
