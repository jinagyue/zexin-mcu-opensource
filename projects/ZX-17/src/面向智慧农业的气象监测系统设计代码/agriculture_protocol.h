#ifndef AGRICULTURE_PROTOCOL_H                         /* 头文件宏保护 */
#define AGRICULTURE_PROTOCOL_H

#include "agriculture_data.h"                          /* 引入命令结构体和全局数据 */

uint8_t agriculture_protocol_parse_remote_frame(const uint8_t *data,
                                                uint16_t length,
                                                agriculture_command_t *command); /* 解析 4G/LoRa 远程命令 */
uint8_t agriculture_protocol_parse_voice_frame(const uint8_t *data,
                                               uint16_t length,
                                               agriculture_command_t *command);  /* 解析 ASRPRO 语音命令 */
void agriculture_protocol_build_status_frame(char *buffer,
                                             uint16_t buffer_size);              /* 打包完整状态 JSON */
void agriculture_protocol_build_voice_report(char *buffer,
                                             uint16_t buffer_size);              /* 打包语音播报文本 */

#endif /* AGRICULTURE_PROTOCOL_H */
