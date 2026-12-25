#include "agriculture_protocol.h"                 /* 农业系统协议接口 */

#include "Serial.h"                               /* 提供 RX_MAXLEN_UARTx 缓冲大小 */
#include "agriculture_control.h"                  /* 提供模式/报警文本转换函数 */
#include <ctype.h>                                /* 使用 toupper 进行大小写兼容 */
#include <stdio.h>                                /* 使用 snprintf 组包 */
#include <stdlib.h>                               /* 使用 strtol 解析整数 */
#include <string.h>                               /* 使用 memset/strstr/strlen */

static void agriculture_protocol_reset_command(agriculture_command_t *command) /* 清空命令结构体 */
{
    if (command != NULL)                          /* 空指针保护 */
    {
        (void)memset(command, 0, sizeof(*command)); /* 所有 present 标志和数值清零 */
    }
}

static void agriculture_protocol_copy_frame(char *buffer,        /* 目标字符串缓存 */
                                            uint16_t buffer_size, /* 目标缓存大小 */
                                            const uint8_t *data,  /* 串口原始字节 */
                                            uint16_t length)      /* 原始字节长度 */
{
    uint16_t copy_length;                         /* 实际复制长度 */
    uint16_t index;                               /* 循环索引 */

    if ((buffer == NULL) || (buffer_size == 0U))  /* 输出缓存非法 */
    {
        return;
    }

    if (data == NULL)                             /* 输入数据为空 */
    {
        buffer[0] = '\0';                         /* 返回空字符串 */
        return;
    }

    copy_length = (length < (uint16_t)(buffer_size - 1U)) ? length : (uint16_t)(buffer_size - 1U); /* 预留结束符空间 */
    for (index = 0U; index < copy_length; ++index) /* 逐字节复制，避免原数据不是字符串 */
    {
        buffer[index] = (char)data[index];        /* 转成 char，后续按字符串解析 */
    }
    buffer[copy_length] = '\0';                   /* 补 C 字符串结束符 */
}

static uint8_t agriculture_protocol_contains_ignore_case(const char *frame, const char *keyword) /* 不复制字符串，直接忽略大小写查找 */
{
    uint16_t frame_index = 0U;                    /* 原始帧扫描索引 */
    uint16_t keyword_index;                       /* 关键字扫描索引 */

    if ((frame == NULL) || (keyword == NULL))     /* 参数检查 */
    {
        return 0U;
    }

    while (frame[frame_index] != '\0')            /* 从原始帧每个位置开始尝试匹配 */
    {
        keyword_index = 0U;                       /* 每次从关键字开头匹配 */
        while ((keyword[keyword_index] != '\0') &&
               (frame[frame_index + keyword_index] != '\0') &&
               (toupper((unsigned char)frame[frame_index + keyword_index]) ==
                toupper((unsigned char)keyword[keyword_index]))) /* 当前字符忽略大小写相等 */
        {
            ++keyword_index;                      /* 继续匹配下一个字符 */
        }
        if (keyword[keyword_index] == '\0')       /* 关键字全部匹配完成 */
        {
            return 1U;
        }
        ++frame_index;                            /* 换下一个起始位置继续找 */
    }

    return 0U;                                    /* 未找到关键字 */
}

static uint8_t agriculture_protocol_extract_int_field(const char *frame, const char *key, long *value) /* 提取整数字段 */
{
    const char *found;                            /* 字段名匹配位置 */
    const char *cursor;                           /* 数值开始位置 */
    char *end_ptr;                                /* strtol 解析结束位置 */

    if ((frame == NULL) || (key == NULL) || (value == NULL))
    {
        return 0U;
    }

    found = strstr(frame, key);                   /* 查找字段名 */
    if (found == NULL)
    {
        return 0U;
    }

    cursor = found + strlen(key);                 /* 跳过字段名 */
    while ((*cursor == ' ') || (*cursor == '\"') || (*cursor == ':') || (*cursor == '='))
    {
        ++cursor;                                 /* 跳过分隔符 */
    }

    *value = strtol(cursor, &end_ptr, 10);        /* 解析整数 */
    return (end_ptr != cursor) ? 1U : 0U;
}

uint8_t agriculture_protocol_parse_remote_frame(const uint8_t *data,
                                                uint16_t length,
                                                agriculture_command_t *command) /* 解析 4G/LoRa 下发命令 */
{
    char frame[RX_MAXLEN_UART2 + 1U];             /* 串口原始帧，只复制一次 */
    long value;                                   /* 临时保存解析出的整数 */
    uint8_t recognized = 0U;                      /* 标记是否识别到有效命令 */

    agriculture_protocol_reset_command(command);  /* 每次解析前清空命令结构 */
    if (command == NULL)                          /* 空指针保护 */
    {
        return 0U;
    }

    agriculture_protocol_copy_frame(frame, sizeof(frame), data, length);             /* 复制串口帧 */
    command->link_activity = 1U;                                                     /* 收到远程帧即认为链路有活动 */

    if ((agriculture_protocol_contains_ignore_case(frame, "PING") != 0U) ||
        (agriculture_protocol_contains_ignore_case(frame, "HELLO") != 0U)) /* 心跳/握手帧 */
    {
        recognized = 1U;                         /* 识别但不改变业务状态 */
    }

    if (agriculture_protocol_contains_ignore_case(frame, "REPORT") != 0U) /* 请求立即上报 */
    {
        command->request_report = 1U;            /* 标记需要尽快上报状态 */
        recognized = 1U;                         /* 命令有效 */
    }

    if ((agriculture_protocol_contains_ignore_case(frame, "\"mode\":\"auto\"") != 0U) ||
        (agriculture_protocol_contains_ignore_case(frame, "mode=auto") != 0U)) /* 支持 JSON 和 MODE=AUTO 两种写法 */
    {
        command->mode_present = 1U;              /* 标记模式字段有效 */
        command->mode = AGRI_MODE_AUTO;          /* 切换自动模式 */
        recognized = 1U;                         /* 命令有效 */
    }
    else if ((agriculture_protocol_contains_ignore_case(frame, "\"mode\":\"manual\"") != 0U) ||
             (agriculture_protocol_contains_ignore_case(frame, "mode=manual") != 0U)) /* 支持 JSON 和 MODE=MANUAL */
    {
        command->mode_present = 1U;              /* 标记模式字段有效 */
        command->mode = AGRI_MODE_MANUAL;        /* 切换手动模式 */
        recognized = 1U;                         /* 命令有效 */
    }

    if (agriculture_protocol_extract_int_field(frame, "\"buzzer\"", &value) != 0U) /* 解析蜂鸣器字段 */
    {
        command->buzzer_present = 1U;            /* 标记蜂鸣器字段有效 */
        command->buzzer_on = (value != 0L) ? 1U : 0U; /* 非 0 表示开启 */
        command->silence_alarm = (value == 0L) ? 1U : 0U; /* 0 同时作为静音命令 */
        recognized = 1U;                         /* 命令有效 */
    }

    if (agriculture_protocol_extract_int_field(frame, "\"cellular\"", &value) != 0U) /* 解析 4G 在线状态 */
    {
        command->cellular_present = 1U;          /* 标记 4G 字段有效 */
        command->cellular_online = (value != 0L) ? 1U : 0U; /* 非 0 表示在线 */
        recognized = 1U;                         /* 命令有效 */
    }

    if (agriculture_protocol_extract_int_field(frame, "\"lora\"", &value) != 0U) /* 解析 LoRa 在线状态 */
    {
        command->lora_present = 1U;              /* 标记 LoRa 字段有效 */
        command->lora_online = (value != 0L) ? 1U : 0U; /* 非 0 表示在线 */
        recognized = 1U;                         /* 命令有效 */
    }

    if (agriculture_protocol_extract_int_field(frame, "\"air_temp_high\"", &value) != 0U) /* 解析空气高温阈值 */
    {
        command->air_temp_high_present = 1U;     /* 标记字段有效 */
        command->air_temp_high_c = (float)value; /* 保存阈值 */
        recognized = 1U;                         /* 命令有效 */
    }

    if (agriculture_protocol_extract_int_field(frame, "\"air_temp_low\"", &value) != 0U) /* 解析空气低温阈值 */
    {
        command->air_temp_low_present = 1U;      /* 标记字段有效 */
        command->air_temp_low_c = (float)value;  /* 保存阈值 */
        recognized = 1U;                         /* 命令有效 */
    }

    if (agriculture_protocol_extract_int_field(frame, "\"uv_high\"", &value) != 0U) /* 解析紫外线阈值 */
    {
        command->uv_high_present = 1U;           /* 标记字段有效 */
        command->uv_high_index = (uint8_t)value; /* 保存紫外线等级阈值 */
        recognized = 1U;                         /* 命令有效 */
    }

    if (agriculture_protocol_extract_int_field(frame, "\"rain_high\"", &value) != 0U) /* 解析暴雨阈值 */
    {
        command->rain_high_present = 1U;         /* 标记字段有效 */
        command->rain_high_percent = (uint8_t)value; /* 保存百分比阈值 */
        recognized = 1U;                         /* 命令有效 */
    }

    if (agriculture_protocol_extract_int_field(frame, "\"soil_low\"", &value) != 0U) /* 解析土壤缺水阈值 */
    {
        command->soil_low_present = 1U;          /* 标记字段有效 */
        command->soil_low_percent = (uint8_t)value; /* 保存百分比下限 */
        recognized = 1U;                         /* 命令有效 */
    }

    if (agriculture_protocol_extract_int_field(frame, "\"wind_high\"", &value) != 0U) /* 解析大风阈值 */
    {
        command->wind_high_present = 1U;         /* 标记字段有效 */
        command->wind_high_ms = (float)value;    /* 保存风速阈值 */
        recognized = 1U;                         /* 命令有效 */
    }

    return recognized;                           /* 返回是否识别到有效命令 */
}

uint8_t agriculture_protocol_parse_voice_frame(const uint8_t *data,
                                               uint16_t length,
                                               agriculture_command_t *command) /* 解析 ASRPRO 语音模块输出 */
{
    char frame[RX_MAXLEN_UART1 + 1U];             /* 原始语音帧，只复制一次 */
    uint8_t recognized = 0U;                      /* 是否识别到有效语音命令 */

    agriculture_protocol_reset_command(command);  /* 清空命令结构体 */
    if (command == NULL)                          /* 空指针保护 */
    {
        return 0U;
    }

    agriculture_protocol_copy_frame(frame, sizeof(frame), data, length);             /* 保存语音帧 */

    if ((agriculture_protocol_contains_ignore_case(frame, "REPORT") != 0U) ||
        (agriculture_protocol_contains_ignore_case(frame, "SENSOR") != 0U) ||
        (agriculture_protocol_contains_ignore_case(frame, "ID=1") != 0U))  /* 播报传感器参数 */
    {
        command->request_report = 1U;            /* 请求发送语音播报文本 */
        recognized = 1U;                         /* 识别成功 */
    }
    else if ((agriculture_protocol_contains_ignore_case(frame, "SILENCE") != 0U) ||
             (agriculture_protocol_contains_ignore_case(frame, "ID=2") != 0U)) /* 静音报警 */
    {
        command->silence_alarm = 1U;             /* 设置静音命令 */
        recognized = 1U;                         /* 识别成功 */
    }
    else if ((agriculture_protocol_contains_ignore_case(frame, "AUTO_MODE") != 0U) ||
             (agriculture_protocol_contains_ignore_case(frame, "ID=3") != 0U)) /* 切自动模式 */
    {
        command->mode_present = 1U;              /* 模式字段有效 */
        command->mode = AGRI_MODE_AUTO;          /* 自动模式 */
        recognized = 1U;                         /* 识别成功 */
    }
    else if ((agriculture_protocol_contains_ignore_case(frame, "MANUAL_MODE") != 0U) ||
             (agriculture_protocol_contains_ignore_case(frame, "ID=4") != 0U)) /* 切手动模式 */
    {
        command->mode_present = 1U;              /* 模式字段有效 */
        command->mode = AGRI_MODE_MANUAL;        /* 手动模式 */
        recognized = 1U;                         /* 识别成功 */
    }

    return recognized;                           /* 返回识别结果 */
}

void agriculture_protocol_build_status_frame(char *buffer, uint16_t buffer_size) /* 打包完整状态 JSON */
{
    if ((buffer == NULL) || (buffer_size == 0U))  /* 输出缓存非法 */
    {
        return;
    }

    (void)snprintf(buffer,                         /* 将所有传感器、状态和阈值组装成一条 JSON */
                   buffer_size,
                   "{"
                   "\"air_temp_c\":%.1f,"
                   "\"air_humi_percent\":%.1f,"
                   "\"soil_temp_c\":%.1f,"
                   "\"bmp_temp_c\":%.1f,"
                   "\"pressure_pa\":%lu,"
                   "\"uv_index\":%u,"
                   "\"uv_adc\":%u,"
                   "\"rain_percent\":%u,"
                   "\"rain_adc\":%u,"
                   "\"soil_humi_percent\":%u,"
                   "\"soil_adc\":%u,"
                   "\"wind_speed_ms\":%.1f,"
                   "\"wind_adc\":%u,"
                   "\"cellular_online\":%u,"
                   "\"lora_online\":%u,"
                   "\"buzzer\":%u,"
                   "\"mode\":\"%s\","
                   "\"alarm\":\"%s\","
                   "\"air_temp_high\":%u,"
                   "\"air_temp_low\":%d,"
                   "\"uv_high\":%u,"
                   "\"rain_high\":%u,"
                   "\"soil_low\":%u,"
                   "\"wind_high\":%u"
                   "}\r\n",
                   g_air_temperature_c,           /* 空气温度 */
                   g_air_humidity_percent,        /* 空气湿度 */
                   g_soil_temperature_c,          /* 土壤温度 */
                   g_bmp_temperature_c,           /* BMP280 内部温度 */
                   (unsigned long)g_pressure_pa,  /* 大气压强 Pa */
                   (unsigned int)g_uv_index,      /* 紫外线等级 */
                   (unsigned int)g_uv_adc,        /* 紫外线 ADC 原始值 */
                   (unsigned int)g_rain_percent,  /* 降雨强度百分比 */
                   (unsigned int)g_rain_adc,      /* 雨滴 ADC 原始值 */
                   (unsigned int)g_soil_humidity_percent, /* 土壤湿度百分比 */
                   (unsigned int)g_soil_adc,      /* 土壤湿度 ADC 原始值 */
                   g_wind_speed_ms,               /* 风速 m/s */
                   (unsigned int)g_wind_adc,      /* 风速 ADC 原始值 */
                   (unsigned int)g_cellular_online, /* 4G 在线状态 */
                   (unsigned int)g_lora_online,   /* LoRa 在线状态 */
                   (unsigned int)g_buzzer_on,     /* 蜂鸣器逻辑状态 */
                   agriculture_control_mode_text(g_run_mode), /* 当前模式 */
                   agriculture_control_alarm_text(g_alarm_flags), /* 当前报警文本 */
                   (unsigned int)g_air_temp_high_c,       /* 高温阈值 */
                   (int)g_air_temp_low_c,                 /* 低温阈值 */
                   (unsigned int)g_uv_high_index,         /* 紫外线阈值 */
                   (unsigned int)g_rain_high_percent,     /* 暴雨阈值 */
                   (unsigned int)g_soil_low_percent,      /* 土壤缺水阈值 */
                   (unsigned int)g_wind_high_ms);         /* 大风阈值 */
}

void agriculture_protocol_build_voice_report(char *buffer, uint16_t buffer_size) /* 打包 ASRPRO 播报文本 */
{
    if ((buffer == NULL) || (buffer_size == 0U))  /* 输出缓存非法 */
    {
        return;
    }

    (void)snprintf(buffer,                         /* 语音模块使用短文本，避免播报内容过长 */
                   buffer_size,
                   "AIR=%dC HUMI=%d SOIL=%dC PRESS=%lu UV=%u RAIN=%u SOILH=%u WIND=%u ALARM=%s\r\n",
                   (int)g_air_temperature_c,       /* 空气温度整数值 */
                   (int)g_air_humidity_percent,    /* 空气湿度整数值 */
                   (int)g_soil_temperature_c,      /* 土壤温度整数值 */
                   (unsigned long)g_pressure_pa,   /* 气压 Pa */
                   (unsigned int)g_uv_index,       /* 紫外线等级 */
                   (unsigned int)g_rain_percent,   /* 降雨强度 */
                   (unsigned int)g_soil_humidity_percent, /* 土壤湿度 */
                   (unsigned int)g_wind_speed_ms,  /* 风速整数值 */
                   agriculture_control_alarm_text(g_alarm_flags)); /* 报警文本 */
}
