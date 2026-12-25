#ifndef SMART_HOME_PROTOCOL_H
#define SMART_HOME_PROTOCOL_H

#include "smart_home_control.h"

/* 解析来自 ESP32-C3 的文本或 JSON 控制帧 */
uint8_t smart_home_protocol_parse_remote_frame(const uint8_t *data,
                                               uint16_t length,
                                               home_command_t *command);
/* 解析来自 ASRPRO 的语音识别结果帧 */
uint8_t smart_home_protocol_parse_voice_frame(const uint8_t *data,
                                              uint16_t length,
                                              home_command_t *command);
/* 将当前系统状态打包成上报 JSON */
void smart_home_protocol_build_status_frame(const smart_home_state_t *state,
                                            char *buffer,
                                            uint16_t buffer_size);

#endif /* SMART_HOME_PROTOCOL_H */
