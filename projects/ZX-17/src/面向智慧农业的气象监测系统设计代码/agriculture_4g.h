#ifndef AGRICULTURE_4G_H                         /* 头文件宏保护，避免重复包含 */
#define AGRICULTURE_4G_H

#include "agriculture_data.h"                    /* 引入农业系统全局数据和命令结构体 */

void agriculture_4g_init(uint32_t now_ms);       /* 初始化 4G 业务层，并同步联网状态 */
uint8_t agriculture_4g_fetch_command(agriculture_command_t *command, uint32_t now_ms); /* 读取并解析云端下发命令 */
void agriculture_4g_report_status(void);         /* 将当前农业气象状态打包并通过 4G 上报 */
uint8_t agriculture_4g_is_online(void);          /* 查询 4G 在线状态并同步到全局变量 */

#endif /* AGRICULTURE_4G_H */
