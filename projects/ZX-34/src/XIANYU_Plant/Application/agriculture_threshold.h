#ifndef AGRICULTURE_THRESHOLD_H                       /* 头文件宏保护 */
#define AGRICULTURE_THRESHOLD_H

#include "agriculture_data.h"                         /* 引入阈值相关全局变量和命令结构 */

void agriculture_threshold_init(void);                 /* 初始化阈值配置表 */
void agriculture_threshold_process_keys(void);         /* 处理阈值设置按键 */
void agriculture_threshold_apply_command(const agriculture_command_t *command,
                                         uint8_t save_to_flash); /* 应用远程阈值命令 */
uint8_t agriculture_threshold_is_active(void);         /* 判断是否处于阈值设置模式 */
void agriculture_threshold_render(void);               /* 渲染阈值设置页面 */

#endif /* AGRICULTURE_THRESHOLD_H */
