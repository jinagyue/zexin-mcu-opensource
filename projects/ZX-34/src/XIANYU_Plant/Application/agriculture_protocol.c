#include "agriculture_protocol.h"                 /* JSON/文本协议接口 */

#include "agriculture_control.h"                  /* 提供模式和报警文本转换函数 */
#include <ctype.h>                                /* toupper 用于忽略大小写匹配 */
#include <stdio.h>                                /* snprintf 用于组包 */
#include <stdlib.h>                               /* strtol 用于解析整数 */
#include <string.h>                               /* memset/strstr/strlen 用于字符串处理 */

static void agriculture_protocol_reset_command(agriculture_command_t *command)
{
    if (command != NULL)                          /* 命令结构体指针有效 */
    {
        (void)memset(command, 0, sizeof(*command)); /* 清零所有 present 标志和数值 */
    }
}

static void agriculture_protocol_copy_frame(char *buffer,
                                            uint16_t buffer_size,
                                            const uint8_t *data,
                                            uint16_t length)
{
    uint16_t copy_length;                         /* 实际复制到字符串缓存的长度 */
    uint16_t i;                                   /* 复制循环索引 */

    if ((buffer == NULL) || (buffer_size == 0U))  /* 输出缓存无效 */
    {
        return;                                  /* 无法复制，直接退出 */
    }

    copy_length = (length < (uint16_t)(buffer_size - 1U)) ? length : (uint16_t)(buffer_size - 1U); /* 预留字符串结束符 */
    for (i = 0U; i < copy_length; ++i)
    {
        buffer[i] = (char)data[i];               /* 逐字节复制串口数据 */
    }
    buffer[copy_length] = '\0';                  /* 补 C 字符串结束符 */
}

static uint8_t agriculture_protocol_contains_ignore_case(const char *frame, const char *keyword)
{
    uint16_t i = 0U;                              /* 原始帧扫描位置 */
    uint16_t j;                                   /* 关键字匹配位置 */

    if ((frame == NULL) || (keyword == NULL))     /* 任一字符串为空 */
    {
        return 0U;                                /* 认为未匹配 */
    }

    while (frame[i] != '\0')                      /* 遍历原始帧的每个起点 */
    {
        j = 0U;                                   /* 每次从关键字开头尝试 */
        while ((keyword[j] != '\0') &&
               (frame[i + j] != '\0') &&
               (toupper((unsigned char)frame[i + j]) == toupper((unsigned char)keyword[j]))) /* 忽略大小写比较 */
        {
            ++j;                                  /* 当前字符匹配，继续比较下一个字符 */
        }
        if (keyword[j] == '\0')                   /* 关键字全部匹配完成 */
        {
            return 1U;                            /* 找到关键字 */
        }
        ++i;                                      /* 换下一个起点继续查找 */
    }
    return 0U;                                    /* 扫描结束仍未找到 */
}

static uint8_t agriculture_protocol_extract_int_field(const char *frame, const char *key, long *value)
{
    const char *found;                            /* 字段名出现的位置 */
    const char *cursor;                           /* 数值开始位置 */
    char *end_ptr;                                /* strtol 解析停止位置 */

    if ((frame == NULL) || (key == NULL) || (value == NULL)) /* 参数合法性检查 */
    {
        return 0U;                                /* 参数非法，解析失败 */
    }

    found = strstr(frame, key);                   /* 查找字段名 */
    if (found == NULL)                            /* 未找到字段 */
    {
        return 0U;                                /* 字段不存在 */
    }

    cursor = found + strlen(key);                 /* 跳过字段名 */
    while ((*cursor == ' ') || (*cursor == '"') || (*cursor == ':') || (*cursor == '='))
    {
        ++cursor;                                 /* 跳过 JSON/文本分隔符 */
    }

    *value = strtol(cursor, &end_ptr, 10);        /* 按十进制整数解析字段值 */
    return (end_ptr != cursor) ? 1U : 0U;         /* 如果至少解析到一个数字则成功 */
}

uint8_t agriculture_protocol_parse_remote_frame(const uint8_t *data,
                                                uint16_t length,
                                                agriculture_command_t *command)
{
    char frame[256];                              /* 保存可按字符串处理的串口帧 */
    long value;                                   /* 临时保存解析出的整数 */
    uint8_t recognized = 0U;                      /* 标记是否识别到有效命令 */

    agriculture_protocol_reset_command(command);  /* 每次解析前清空命令结构 */
    if ((command == NULL) || (data == NULL) || (length == 0U)) /* 入参检查 */
    {
        return 0U;                                /* 无有效输入 */
    }

    agriculture_protocol_copy_frame(frame, sizeof(frame), data, length); /* 将原始字节复制为字符串 */

    if ((agriculture_protocol_contains_ignore_case(frame, "REPORT") != 0U) ||
        (agriculture_protocol_contains_ignore_case(frame, "\"report\"") != 0U))
    {
        command->request_report = 1U;             /* 请求系统立即回传状态 */
        recognized = 1U;                          /* 标记命令有效 */
    }

    if ((agriculture_protocol_contains_ignore_case(frame, "SILENCE") != 0U) ||
        (agriculture_protocol_contains_ignore_case(frame, "\"mute\"") != 0U))
    {
        command->silence_alarm = 1U;              /* 请求静音当前报警 */
        recognized = 1U;                          /* 标记命令有效 */
    }

    if ((agriculture_protocol_contains_ignore_case(frame, "\"mode\":\"auto\"") != 0U) ||
        (agriculture_protocol_contains_ignore_case(frame, "mode=auto") != 0U))
    {
        command->mode_present = 1U;               /* 模式字段有效 */
        command->mode = AGRI_MODE_AUTO;           /* 切换自动模式 */
        recognized = 1U;                          /* 标记命令有效 */
    }
    else if ((agriculture_protocol_contains_ignore_case(frame, "\"mode\":\"manual\"") != 0U) ||
             (agriculture_protocol_contains_ignore_case(frame, "mode=manual") != 0U))
    {
        command->mode_present = 1U;               /* 模式字段有效 */
        command->mode = AGRI_MODE_MANUAL;         /* 切换手动模式 */
        recognized = 1U;                          /* 标记命令有效 */
    }

    if (agriculture_protocol_extract_int_field(frame, "\"fan\"", &value) != 0U)
    {
        command->fan_present = 1U;                /* 风扇字段有效 */
        command->fan_on = (value != 0L) ? 1U : 0U;/* 非 0 表示开启风扇 */
        recognized = 1U;                          /* 标记命令有效 */
    }

    if (agriculture_protocol_extract_int_field(frame, "\"heater\"", &value) != 0U)
    {
        command->heater_present = 1U;             /* 加热片字段有效 */
        command->heater_on = (value != 0L) ? 1U : 0U; /* 非 0 表示开启加热片 */
        recognized = 1U;                          /* 标记命令有效 */
    }

    if (agriculture_protocol_extract_int_field(frame, "\"buzzer\"", &value) != 0U)
    {
        command->buzzer_present = 1U;             /* 蜂鸣器字段有效 */
        command->buzzer_on = (value != 0L) ? 1U : 0U; /* 非 0 表示开启蜂鸣器 */
        command->silence_alarm = (value == 0L) ? 1U : command->silence_alarm; /* buzzer=0 兼作静音 */
        recognized = 1U;                          /* 标记命令有效 */
    }

    if ((agriculture_protocol_extract_int_field(frame, "\"temp_high\"", &value) != 0U) ||
        (agriculture_protocol_extract_int_field(frame, "\"temp_high_c\"", &value) != 0U) ||
        (agriculture_protocol_extract_int_field(frame, "\"temperature_high\"", &value) != 0U))
    {
        command->temp_high_present = 1U;          /* 高温阈值字段有效 */
        command->temp_high_c = (float)value;      /* 保存新的高温阈值 */
        recognized = 1U;                          /* 标记命令有效 */
    }

    if ((agriculture_protocol_extract_int_field(frame, "\"temp_low\"", &value) != 0U) ||
        (agriculture_protocol_extract_int_field(frame, "\"temp_low_c\"", &value) != 0U) ||
        (agriculture_protocol_extract_int_field(frame, "\"temperature_low\"", &value) != 0U))
    {
        command->temp_low_present = 1U;           /* 低温阈值字段有效 */
        command->temp_low_c = (float)value;       /* 保存新的低温阈值 */
        recognized = 1U;                          /* 标记命令有效 */
    }

    if ((agriculture_protocol_extract_int_field(frame, "\"humi_high\"", &value) != 0U) ||
        (agriculture_protocol_extract_int_field(frame, "\"humidity_high\"", &value) != 0U))
    {
        command->humi_high_present = 1U;          /* 高湿阈值字段有效 */
        command->humi_high_percent = (uint8_t)value; /* 保存新的高湿阈值 */
        recognized = 1U;                          /* 标记命令有效 */
    }

    if ((agriculture_protocol_extract_int_field(frame, "\"humi_low\"", &value) != 0U) ||
        (agriculture_protocol_extract_int_field(frame, "\"humidity_low\"", &value) != 0U))
    {
        command->humi_low_present = 1U;           /* 低湿阈值字段有效 */
        command->humi_low_percent = (uint8_t)value; /* 保存新的低湿阈值 */
        recognized = 1U;                          /* 标记命令有效 */
    }

    return recognized;                            /* 返回是否识别到有效命令 */
}

uint8_t agriculture_protocol_parse_voice_frame(const uint8_t *data,
                                               uint16_t length,
                                               agriculture_command_t *command)
{
    return agriculture_protocol_parse_remote_frame(data, length, command); /* 语音文本复用远程命令解析 */
}

void agriculture_protocol_build_status_frame(char *buffer, uint16_t buffer_size)
{
    if ((buffer == NULL) || (buffer_size == 0U))  /* 输出缓存检查 */
    {
        return;                                  /* 缓存无效时无法组包 */
    }

    (void)snprintf(buffer,                        /* 打包当前完整状态为 JSON */
                   buffer_size,
                   "{"
                   "\"temperature_c\":%.1f,"
                   "\"humidity_percent\":%u,"
                   "\"fan\":%u,"
                   "\"heater\":%u,"
                   "\"buzzer\":%u,"
                   "\"mode\":\"%s\","
                   "\"alarm\":\"%s\","
                   "\"temp_high\":%.1f,"
                   "\"temp_low\":%.1f,"
                   "\"humi_high\":%u,"
                   "\"humi_low\":%u"
                   "}\r\n",
                   g_temperature_c,              /* 当前温度 */
                   (unsigned int)g_humidity_percent, /* 当前湿度 */
                   (unsigned int)g_fan_on,        /* 风扇状态 */
                   (unsigned int)g_heater_on,     /* 加热片状态 */
                   (unsigned int)g_buzzer_on,     /* 蜂鸣器状态 */
                   agriculture_control_mode_text(g_run_mode), /* 当前模式 */
                   agriculture_control_alarm_text(g_alarm_flags), /* 当前报警文本 */
                   g_temp_high_c,                 /* 高温阈值 */
                   g_temp_low_c,                  /* 低温阈值 */
                   (unsigned int)g_humi_high_percent, /* 高湿阈值 */
                   (unsigned int)g_humi_low_percent); /* 低湿阈值 */
}

void agriculture_protocol_build_voice_report(char *buffer, uint16_t buffer_size)
{
    if ((buffer == NULL) || (buffer_size == 0U))  /* 输出缓存检查 */
    {
        return;                                  /* 缓存无效时无法组包 */
    }

    (void)snprintf(buffer,                        /* 打包简短文本，便于语音或调试模块播报 */
                   buffer_size,
                   "T=%.1fC H=%u%% FAN=%u HEAT=%u ALARM=%s\r\n",
                   g_temperature_c,              /* 当前温度 */
                   (unsigned int)g_humidity_percent, /* 当前湿度 */
                   (unsigned int)g_fan_on,        /* 风扇状态 */
                   (unsigned int)g_heater_on,     /* 加热片状态 */
                   agriculture_control_alarm_text(g_alarm_flags)); /* 报警文本 */
}
