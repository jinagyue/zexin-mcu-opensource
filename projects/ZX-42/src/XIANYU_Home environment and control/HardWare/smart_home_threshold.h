#ifndef SMART_HOME_THRESHOLD_H
#define SMART_HOME_THRESHOLD_H

#include "smart_home_types.h"

/* 初始化本地阈值设置模块，并从 Flash 恢复历史参数 */
void smart_home_threshold_init(home_threshold_config_t *thresholds);
/* 处理固定按键映射下的阈值设置状态机 */
void smart_home_threshold_process_keys(home_threshold_config_t *thresholds);
/* 将 APP 下发的阈值命令写入本地阈值模块并保存到 Flash */
void smart_home_threshold_apply_command(const home_command_t *command,
                                        home_threshold_config_t *thresholds);
/* 判断当前是否处于阈值设置界面 */
uint8_t smart_home_threshold_is_active(void);
/* 使用阈值模块自带界面渲染 OLED */
void smart_home_threshold_render(void);

#endif /* SMART_HOME_THRESHOLD_H */
