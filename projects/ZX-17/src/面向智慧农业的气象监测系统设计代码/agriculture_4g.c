#include "agriculture_4g.h" /* 引入农业 4G 业务层接口 */

#include "DTU_4G.h"               /* 引入 4G DTU 底层收发接口 */
#include "agriculture_protocol.h" /* 引入农业 JSON 打包和命令解析接口 */
#include <string.h>               /* 使用 strlen/memset 等字符串函数 */

static char s_4g_rx_frame[RX_MAXLEN_UART2 + 1U]; /* 保存从 DTU 取出的云端下发业务帧 */
static char s_4g_status_frame[1024];             /* 保存待上报的农业气象状态 JSON */

static void agriculture_4g_trim_line_end(char *text) /* 去掉 JSON 末尾的 \r\n，避免 topic,payload 后重复换行 */
{
    uint16_t length; /* 当前字符串长度 */

    if (text == NULL) /* 空指针保护 */
    {
        return; /* 无文本可处理 */
    }

    length = (uint16_t)strlen(text);                                     /* 计算字符串长度 */
    while ((length > 0U) &&                                              /* 从字符串尾部开始检查 */
           ((text[length - 1U] == '\r') || (text[length - 1U] == '\n'))) /* 判断末尾是否为换行符 */
    {
        text[length - 1U] = '\0'; /* 删除一个末尾换行符 */
        --length;                 /* 长度同步减一 */
    }
}

void agriculture_4g_init(uint32_t now_ms) /* 初始化农业 4G 业务层 */
{
    DTU_Init();                                                            /* 初始化 4G DTU，读取 IMEI 并查询网络 */
    g_cellular_online = DTU_GetNetState();                                 /* 将 DTU 在线状态同步到农业全局变量 */
    g_last_cellular_activity_ms = (g_cellular_online != 0U) ? now_ms : 0U; /* 在线时记录最近活动时间 */
}

uint8_t agriculture_4g_fetch_command(agriculture_command_t *command, uint32_t now_ms) /* 接收并解析云端命令 */
{
    uint8_t recognized; /* 标记本次下发是否被识别为有效农业命令 */

    if (command == NULL) /* 命令输出指针为空 */
    {
        return 0U; /* 无法保存解析结果 */
    }

    if (DTU_FetchCloudFrame(s_4g_rx_frame, (uint16_t)sizeof(s_4g_rx_frame)) == 0U) /* 从 DTU 取业务帧 */
    {
        return 0U; /* 没有收到新的云端命令 */
    }

    g_cellular_online = 1U;               /* 能收到下发帧，说明 4G 链路有活动 */
    g_last_cellular_activity_ms = now_ms; /* 记录最近一次 4G 活动时间 */

    recognized = agriculture_protocol_parse_remote_frame((const uint8_t *)s_4g_rx_frame,  /* 解析 JSON/文本命令 */
                                                         (uint16_t)strlen(s_4g_rx_frame), /* 传入实际帧长度 */
                                                         command);                        /* 保存解析出的控制/阈值命令 */
    if (recognized != 0U)                                                                 /* 如果命令内容被识别 */
    {
        command->link_activity = 1U; /* 标记远程链路有效，控制层会刷新在线时间 */
    }

    return recognized; /* 返回命令识别结果 */
}

void agriculture_4g_report_status(void) /* 通过 4G 上报当前农业气象状态 */
{
    uint32_t now_ms = HAL_GetTick(); /* 读取当前系统 tick，用于更新活动时间 */

    (void)memset(s_4g_status_frame, 0, sizeof(s_4g_status_frame));                                   /* 清空上报缓存 */
    agriculture_protocol_build_status_frame(s_4g_status_frame, (uint16_t)sizeof(s_4g_status_frame)); /* 生成农业 JSON 状态帧 */
    agriculture_4g_trim_line_end(s_4g_status_frame);                                                 /* 去掉协议层默认追加的换行 */
    DTU_ReportAttributes(s_4g_status_frame);                                                         /* 使用 DTU 的 attributes 主题发送状态 */
    g_cellular_online = 1U;                                                                         /* 上报路径不再查询模块，避免等待回复 */
    g_last_cellular_activity_ms = now_ms;                                                           /* 按发送动作刷新活动时间 */
}

uint8_t agriculture_4g_is_online(void) /* 查询农业业务层看到的 4G 在线状态 */
{
    uint32_t now_ms = HAL_GetTick(); /* 获取当前系统 tick */

    g_cellular_online = DTU_GetNetState(); /* 从 DTU 底层同步最新网络状态 */
    if (g_cellular_online != 0U)           /* 如果 DTU 在线 */
    {
        g_last_cellular_activity_ms = now_ms; /* 刷新链路活动时间 */
    }
    return g_cellular_online; /* 返回全局在线状态 */
}
