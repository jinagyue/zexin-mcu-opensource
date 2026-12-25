#include "agriculture_ui.h"                      /* OLED 业务显示接口 */

#include "OLED.h"                                /* OLED 底层绘制函数 */
#include "agriculture_control.h"                 /* 模式、报警和手动目标文本转换 */

static int agriculture_round_to_int(float value)
{
    return (value >= 0.0f) ? (int)(value + 0.5f) : (int)(value - 0.5f); /* 正负数分别四舍五入 */
}

static const char *agriculture_onoff_text(uint8_t state)
{
    return (state != 0U) ? "ON" : "OFF";          /* 将 0/1 状态转换为显示文本 */
}

static void agriculture_show_temperature(int16_t x, int16_t y, const char *label, float value)
{
    int temp_x10 = (value >= 0.0f) ? (int)(value * 10.0f + 0.5f) : (int)(value * 10.0f - 0.5f); /* 放大 10 倍保留 1 位小数 */
    int integer = temp_x10 / 10;                  /* 温度整数部分 */
    int decimal = temp_x10 % 10;                  /* 温度小数部分 */

    if (decimal < 0)                              /* 负温度时余数可能为负 */
    {
        decimal = -decimal;                       /* 小数位只显示绝对值 */
    }

    OLED_Printf(x, y, OLED_8X16, "%s%d.%dC", label, integer, decimal); /* 显示温度，例如 T:25.0C */
}

void agriculture_ui_render(void)
{
    OLED_Clear();                                 /* 每次整屏重绘，避免旧字符残留 */

    switch (g_display_page)                       /* 根据 KEY1 切换的页面选择显示内容 */
    {
    case AGRI_PAGE_THRESHOLD:                     /* 高低阈值页面 */
        OLED_Printf(0, 0, OLED_8X16, "THRESH %s", agriculture_control_mode_text(g_run_mode)); /* 标题和模式 */
        OLED_Printf(0, 16, OLED_8X16, "T:%d-%dC",
                    agriculture_round_to_int(g_temp_low_c),
                    agriculture_round_to_int(g_temp_high_c));   /* 显示低温到高温阈值 */
        OLED_Printf(0, 32, OLED_8X16, "H:%u-%u%%",
                    (unsigned int)g_humi_low_percent,
                    (unsigned int)g_humi_high_percent);         /* 显示低湿到高湿阈值 */
        OLED_Printf(0, 48, OLED_8X16, "K1 long SET");           /* 提示长按 KEY1 进入设置 */
        break;                                      /* 阈值页绘制完成 */

    case AGRI_PAGE_DEVICE:                         /* 执行器状态页面 */
        OLED_Printf(0, 0, OLED_8X16, "DEVICE %s", agriculture_control_mode_text(g_run_mode)); /* 标题和模式 */
        OLED_Printf(0, 16, OLED_8X16, "Fan:%s Heat:%s",
                    agriculture_onoff_text(g_fan_on),
                    agriculture_onoff_text(g_heater_on));        /* 显示风扇和加热片状态 */
        OLED_Printf(0, 32, OLED_8X16, "Buzz:%s",
                    agriculture_onoff_text(g_buzzer_on));        /* 显示蜂鸣器状态 */
        OLED_Printf(0, 48, OLED_8X16, "Sel:%s",
                    agriculture_control_target_text(g_manual_target)); /* 显示手动模式选中对象 */
        break;                                      /* 设备页绘制完成 */

    case AGRI_PAGE_ALARM:                          /* 报警页面 */
        OLED_Printf(0, 0, OLED_8X16, "ALARM");     /* 页面标题 */
        OLED_Printf(0, 16, OLED_8X16, "%s",
                    agriculture_control_alarm_text(g_alarm_flags)); /* 显示当前报警原因 */
        OLED_Printf(0, 32, OLED_8X16, "Mute:%s",
                    (g_alarm_mute_deadline_ms != 0U) ? "YES" : "NO"); /* 显示是否处于静音 */
        OLED_Printf(0, 48, OLED_8X16, "DHT11:%s",
                    (g_dht11_valid != 0U) ? "OK" : "ERR");       /* 显示 DHT11 通信状态 */
        break;                                      /* 报警页绘制完成 */

    case AGRI_PAGE_MAIN:                           /* 主页面 */
    default:                                       /* 页面值异常时也回到主页面 */
        OLED_Printf(0, 0, OLED_8X16, "PLANT %s", agriculture_control_mode_text(g_run_mode)); /* 系统名和模式 */
        agriculture_show_temperature(0, 16, "T:", g_temperature_c); /* 显示实时温度，0.1 摄氏度 */
        OLED_Printf(0, 32, OLED_8X16, "H:%u%%RH",
                    (unsigned int)g_humidity_percent);             /* 显示实时湿度 */
        OLED_Printf(0, 48, OLED_8X16, "Alarm:%s",
                    agriculture_control_alarm_text(g_alarm_flags)); /* 显示报警摘要 */
        break;                                      /* 主页面绘制完成 */
    }

    OLED_Update();                                  /* 将显存刷新到 OLED 硬件 */
}
