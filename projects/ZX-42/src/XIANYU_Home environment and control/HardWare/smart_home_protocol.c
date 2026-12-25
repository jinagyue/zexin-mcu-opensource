#include "smart_home_protocol.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Serial.h"

static void smart_home_protocol_reset_command(home_command_t *command)
{
    if (command != NULL)
    {
        /* 每次解析新命令前先清空命令结构体 */
        (void)memset(command, 0, sizeof(*command));
    }
}

static void smart_home_protocol_copy_frame(char *buffer,
                                           uint16_t buffer_size,
                                           const uint8_t *data,
                                           uint16_t length)
{
    uint16_t index;
    uint16_t copy_length;

    if ((buffer == NULL) || (buffer_size == 0U))
    {
        return;
    }

    if (data == NULL)
    {
        buffer[0] = '\0';
        return;
    }

    /* 安全拷贝接收帧并补字符串结束符 */
    copy_length = (length < (uint16_t)(buffer_size - 1U)) ? length : (uint16_t)(buffer_size - 1U);
    for (index = 0U; index < copy_length; ++index)
    {
        buffer[index] = (char)data[index];
    }
    buffer[copy_length] = '\0';
}

static void smart_home_protocol_to_uppercase(char *buffer)
{
    uint16_t index = 0U;

    if (buffer == NULL)
    {
        return;
    }

    /* 统一转为大写，便于兼容大小写不同的命令输入 */
    while (buffer[index] != '\0')
    {
        buffer[index] = (char)toupper((unsigned char)buffer[index]);
        ++index;
    }
}

static uint8_t smart_home_protocol_extract_int_field(const char *frame,
                                                     const char *key,
                                                     long *value)
{
    const char *found;
    const char *cursor;
    char *end_ptr;

    if ((frame == NULL) || (key == NULL) || (value == NULL))
    {
        return 0U;
    }

    /* 在字符串中定位指定字段名 */
    found = strstr(frame, key);
    if (found == NULL)
    {
        return 0U;
    }

    /* 跳过冒号、等号、空格或引号，准备读取数值 */
    cursor = found + strlen(key);
    while ((*cursor == ' ') || (*cursor == '\"') || (*cursor == ':') || (*cursor == '='))
    {
        ++cursor;
    }

    /* 使用 strtol 解析整数，成功则返回 1 */
    *value = strtol(cursor, &end_ptr, 10);
    return (end_ptr != cursor) ? 1U : 0U;
}

static void smart_home_protocol_format_fixed1(char *buffer, uint16_t buffer_size, float value)
{
    long scaled_value;
    long absolute_value;

    if ((buffer == NULL) || (buffer_size == 0U))
    {
        return;
    }

    scaled_value = (long)(value * 10.0f);
    absolute_value = (scaled_value < 0L) ? -scaled_value : scaled_value;
    /* 将浮点数按 1 位小数格式化，避免直接使用 %f 带来较大代码体积 */
    (void)snprintf(buffer,
                   buffer_size,
                   "%ld.%01ld",
                   scaled_value / 10L,
                   absolute_value % 10L);
}

uint8_t smart_home_protocol_parse_remote_frame(const uint8_t *data,
                                               uint16_t length,
                                               home_command_t *command)
{
    char frame[RX_MAXLEN_UART2 + 1U];
    char upper_frame[RX_MAXLEN_UART2 + 1U];
    long value;
    uint8_t recognized = 0U;

    smart_home_protocol_reset_command(command);
    if (command == NULL)
    {
        return 0U;
    }

    smart_home_protocol_copy_frame(frame, sizeof(frame), data, length);
    smart_home_protocol_copy_frame(upper_frame, sizeof(upper_frame), data, length);
    smart_home_protocol_to_uppercase(upper_frame);

    /* 只要有一帧来自上位机，就认为远端链路仍有活动。 */
    command->link_activity = 1U;

    /* 识别简单心跳指令 */
    if ((strstr(upper_frame, "PING") != NULL) || (strstr(upper_frame, "HELLO") != NULL))
    {
        recognized = 1U;
    }

    /* 识别 WiFi 在线状态上报 */
    if (strstr(upper_frame, "WIFI=1") != NULL)
    {
        command->wifi_state_present = 1U;
        command->wifi_online = 1U;
        recognized = 1U;
    }
    else if (strstr(upper_frame, "WIFI=0") != NULL)
    {
        command->wifi_state_present = 1U;
        command->wifi_online = 0U;
        recognized = 1U;
    }

    /* 识别运行模式切换命令 */
    if ((strstr(upper_frame, "\"MODE\":\"AUTO\"") != NULL) ||
        (strstr(upper_frame, "MODE=AUTO") != NULL))
    {
        command->mode_present = 1U;
        command->mode = HOME_MODE_AUTO;
        recognized = 1U;
    }
    else if ((strstr(upper_frame, "\"MODE\":\"MANUAL\"") != NULL) ||
             (strstr(upper_frame, "MODE=MANUAL") != NULL))
    {
        command->mode_present = 1U;
        command->mode = HOME_MODE_MANUAL;
        recognized = 1U;
    }

    /* 识别风扇、灯光、静音及阈值字段 */
    if (smart_home_protocol_extract_int_field(frame, "\"fan\"", &value) != 0U)
    {
        command->fan_present = 1U;
        command->fan_on = (value != 0L) ? 1U : 0U;
        recognized = 1U;
    }

    if (smart_home_protocol_extract_int_field(frame, "\"light\"", &value) != 0U)
    {
        command->light_present = 1U;
        command->light_on = (value != 0L) ? 1U : 0U;
        recognized = 1U;
    }
    if (smart_home_protocol_extract_int_field(frame, "\"buzzer\"", &value) != 0U)
    {
        /* 兼容 APP 下发 {"buzzer":0} 作为静音命令；{"buzzer":1} 不强制响铃 */
        command->silence_alarm = (value) ? 1U : 0U;
        recognized = 1U;
    }

    if (smart_home_protocol_extract_int_field(frame, "\"temp_high\"", &value) != 0U)
    {
        command->temperature_high_present = 1U;
        command->temperature_high_c = (float)value;
        recognized = 1U;
    }

    if (smart_home_protocol_extract_int_field(frame, "\"humi_high\"", &value) != 0U)
    {
        command->humidity_high_present = 1U;
        command->humidity_high_percent = (float)value;
        recognized = 1U;
    }

    if (smart_home_protocol_extract_int_field(frame, "\"light_low\"", &value) != 0U)
    {
        command->light_low_present = 1U;
        command->light_low_lux = (uint16_t)value;
        recognized = 1U;
    }

    if ((smart_home_protocol_extract_int_field(frame, "\"mq2_control\"", &value) != 0U) ||
        (smart_home_protocol_extract_int_field(frame, "\"gas_high\"", &value) != 0U))
    {
        /* 兼容新字段 mq2_control 与旧字段 gas_high。
         * 这样旧版 APP 即使没改字段名，也还能继续工作。 */
        command->mq2_control_present = 1U;
        command->mq2_control_ppm = (float)value;
        recognized = 1U;
    }

    return recognized;
}

uint8_t smart_home_protocol_parse_voice_frame(const uint8_t *data,
                                              uint16_t length,
                                              home_command_t *command)
{
    char frame[RX_MAXLEN_UART3 + 1U];
    char upper_frame[RX_MAXLEN_UART3 + 1U];
    uint8_t recognized = 0U;

    smart_home_protocol_reset_command(command);
    if (command == NULL)
    {
        return 0U;
    }

    smart_home_protocol_copy_frame(frame, sizeof(frame), data, length);
    smart_home_protocol_copy_frame(upper_frame, sizeof(upper_frame), data, length);
    smart_home_protocol_to_uppercase(upper_frame);

    /* 同时兼容文本关键字和 ID 编号两种语音输出格式。
     * 语音板如果后续改协议，只要在这里扩充分支即可。 */
    if ((strstr(upper_frame, "LIGHT_ON") != NULL) || (strstr(upper_frame, "ID=1") != NULL))
    {
        command->light_present = 1U;
        command->light_on = 1U;
        recognized = 1U;
    }
    else if ((strstr(upper_frame, "LIGHT_OFF") != NULL) || (strstr(upper_frame, "ID=2") != NULL))
    {
        command->light_present = 1U;
        command->light_on = 0U;
        recognized = 1U;
    }
    else if ((strstr(upper_frame, "FAN_ON") != NULL) || (strstr(upper_frame, "ID=3") != NULL))
    {
        command->fan_present = 1U;
        command->fan_on = 1U;
        recognized = 1U;
    }
    else if ((strstr(upper_frame, "FAN_OFF") != NULL) || (strstr(upper_frame, "ID=4") != NULL))
    {
        command->fan_present = 1U;
        command->fan_on = 0U;
        recognized = 1U;
    }
    else if ((strstr(upper_frame, "AUTO_MODE") != NULL) || (strstr(upper_frame, "ID=5") != NULL))
    {
        command->mode_present = 1U;
        command->mode = HOME_MODE_AUTO;
        recognized = 1U;
    }
    else if ((strstr(upper_frame, "MANUAL_MODE") != NULL) || (strstr(upper_frame, "ID=6") != NULL))
    {
        command->mode_present = 1U;
        command->mode = HOME_MODE_MANUAL;
        recognized = 1U;
    }
    return recognized;
}

void smart_home_protocol_build_status_frame(const smart_home_state_t *state,
                                            char *buffer,
                                            uint16_t buffer_size)
{
    char temperature_text[16];
    char humidity_text[16];
    char mq2_text[16];

    if ((state == NULL) || (buffer == NULL) || (buffer_size == 0U))
    {
        return;
    }

    smart_home_protocol_format_fixed1(temperature_text,
                                      (uint16_t)sizeof(temperature_text),
                                      state->sensor_data.temperature_c);
    smart_home_protocol_format_fixed1(humidity_text,
                                      (uint16_t)sizeof(humidity_text),
                                      state->sensor_data.humidity_percent);
    smart_home_protocol_format_fixed1(mq2_text,
                                      (uint16_t)sizeof(mq2_text),
                                      state->sensor_data.mq2_ppm);

    /* 按统一 JSON 协议上报当前系统快照。
     * 注意这里上报的是“当前运行态阈值”，因此包含 Flash 恢复值和 APP 动态修改值。 */
    (void)snprintf(buffer,
                   buffer_size,
                   "{"
                   "\"temperature_c\":%s,"
                   "\"humidity_percent\":%s,"
                   "\"light_lux\":%u,"
                   "\"mq2_ppm\":%s,"
                   "\"mq2_adc\":%u,"
                   "\"presence\":%u,"
                   "\"fan\":%u,"
                   "\"light\":%u,"
                   "\"buzzer\":%u,"
                   "\"wifi\":%u,"
                   "\"mode\":\"%s\","
                   "\"alarm\":\"%s\","
                   "\"temp_high\":%u,"
                   "\"humi_high\":%u,"
                   "\"light_low\":%u,"
                   "\"mq2_control\":%u"
                   "}\r\n",
                   temperature_text,
                   humidity_text,
                   (unsigned int)state->sensor_data.light_lux,
                   mq2_text,
                   (unsigned int)state->sensor_data.mq2_adc,
                   (unsigned int)state->output_state.occupancy_active,
                   (unsigned int)state->output_state.fan_on,
                   (unsigned int)state->output_state.light_on,
                   (unsigned int)state->output_state.buzzer_on,
                   (unsigned int)state->output_state.wifi_online,
                   smart_home_control_mode_text(state->run_mode),
                   smart_home_control_alarm_text(state->output_state.alarm_flags),
                   (unsigned int)state->thresholds.temperature_high_c,
                   (unsigned int)state->thresholds.humidity_high_percent,
                   (unsigned int)state->thresholds.light_low_lux,
                   (unsigned int)state->thresholds.mq2_control_ppm);
}
