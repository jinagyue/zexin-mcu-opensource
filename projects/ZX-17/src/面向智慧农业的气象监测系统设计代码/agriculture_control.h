#ifndef AGRICULTURE_CONTROL_H                        /* 头文件宏保护 */
#define AGRICULTURE_CONTROL_H

#include "agriculture_data.h"                        /* 引入全局数据和命令结构 */

void agriculture_control_init(void);                  /* 初始化控制层和蜂鸣器默认状态 */
void agriculture_control_process_keys(uint32_t now_ms);/* 处理普通模式下四个按键 */
void agriculture_control_apply_command(const agriculture_command_t *command,
                                       uint32_t now_ms); /* 应用串口/语音解析出的命令 */
void agriculture_control_update(uint32_t now_ms);     /* 周期更新报警位和蜂鸣器输出 */
const char *agriculture_control_mode_text(agriculture_run_mode_t run_mode); /* 模式转显示文本 */
const char *agriculture_control_target_text(agriculture_manual_target_t target); /* 手动目标转文本 */
const char *agriculture_control_alarm_text(uint16_t alarm_flags); /* 报警位图转显示文本 */

#endif /* AGRICULTURE_CONTROL_H */
