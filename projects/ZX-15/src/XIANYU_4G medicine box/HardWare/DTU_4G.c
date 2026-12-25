/*
 * DTU_4G模块驱动文件
 * 用于实现4G通信功能，包括设备连接、数据上报、时间同步等
 */

#include "DTU_4G.h"
#include "My_RTC.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 固定使用的上报/下发主题。
#define DTU_TOPIC_ATTRIBUTES "attributes"           // 设备属性上报主题
#define DTU_TOPIC_ATTRIBUTES_PUSH "attributes/push" // 服务器下发指令主题
// 属性 JSON 打印缓冲区。当前 4 组计划完整上报约 500+ 字节，
// 这里预留更大空间，避免 cJSON 再次动态申请打印缓冲失败。
#define DTU_JSON_BUFFER_SIZE 768U

// 模块运行时状态：
// g_dtu_device_name    保存设备标识（优先使用 IMEI）
// g_dtu_net_state      保存最近一次查询到的联网状态
// g_last_net_query_tick 用于控制联网状态轮询周期
static char g_dtu_device_name[32] = "medicine_box"; // 设备名称，优先存储IMEI
static uint8_t g_dtu_net_state = 0U;                // 网络连接状态
static uint32_t g_last_net_query_tick = 0U;         // 上次查询网络状态的时间戳

// 清空 USART2 接收缓存，避免旧帧干扰新命令解析。
static void DTU_ClearRxBuffer(void)
{
    Uart2.RxFlag = 0U;                                      // 清除接收完成标志
    Uart2.RxLen = 0U;                                       // 清除接收长度
    Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxBufSize); // 清空接收缓冲区
}

// 从 USART2 接收缓存中取出一整帧文本。
static uint8_t DTU_FetchFrame(char *buffer, uint16_t buffer_size)
{
    uint16_t copy_len = 0U;

    if ((Uart2.RxFlag == 0U) || (Uart2.RxLen == 0U))
    {
        return 0U; // 没有接收到数据
    }

    // 复制数据到指定缓冲区，防止缓冲区溢出
    copy_len = (Uart2.RxLen >= (buffer_size - 1U)) ? (buffer_size - 1U) : Uart2.RxLen;
    memcpy(buffer, Uart2.RxBuf, copy_len);
    buffer[copy_len] = '\0';                    // 添加字符串结束符
    Serial_Printf_huart1("[4G RX] %s", buffer); // 串口打印接收到的数据
    DTU_ClearRxBuffer();                        // 清空接收缓冲区
    return 1U;                                  // 成功获取数据
}

// 在超时时间内等待目标关键字出现。
static uint8_t DTU_WaitForPattern(const char *expected, char *buffer, uint16_t buffer_size, uint32_t timeout_ms)
{
    uint32_t start_tick = HAL_GetTick();
    char rx_frame[RX_MAXLEN_UART2 + 1U];

    while ((HAL_GetTick() - start_tick) < timeout_ms)
    {
        if (DTU_FetchFrame(rx_frame, sizeof(rx_frame)))
        {
            if (strstr(rx_frame, expected) != NULL)
            {
                if ((buffer != NULL) && (buffer_size > 0U))
                {
                    strncpy(buffer, rx_frame, buffer_size - 1U); // 复制匹配的数据到缓冲区
                    buffer[buffer_size - 1U] = '\0';
                }
                return 1U; // 找到目标关键字
            }
        }
        HAL_Delay(20U); // 延时20ms
    }

    return 0U; // 超时未找到目标关键字
}

// 发送原始 AT/配置命令字符串。
static void DTU_SendRaw(const char *raw)
{
    Serial_SendString_huart2((char *)raw);   // 通过UART2发送命令
    Serial_Printf_huart1("[4G TX] %s", raw); // 通过UART1打印发送内容
}

// 将 topic + JSON 打包成模块约定的文本格式发出。
static void DTU_SendJsonTopic(const char *topic, cJSON *root)
{
    static char payload[DTU_JSON_BUFFER_SIZE]; // JSON数据缓冲区

    if ((topic == NULL) || (root == NULL))
    {
        Serial_Printf_huart1("[4G TX] payload skipped: invalid input\r\n");
        return;
    }

    memset(payload, 0, sizeof(payload)); // 清空缓冲区

    // 将JSON对象转换为预分配的字符串格式
    if (cJSON_PrintPreallocated(root, payload, (int)sizeof(payload), 0) == 0)
    {
        Serial_Printf_huart1("[4G TX] payload build failed: buf=%u\r\n", (unsigned int)sizeof(payload));
        return;
    }

    // 发送 topic 和 JSON 数据
    Serial_Printf_huart1("[4G TX] topic=%s len=%u\r\n", topic, (unsigned int)strlen(payload));
    Serial_SendString_huart2((char *)topic); // 发送主题
    Serial_SendString_huart2(",");           // 分隔符
    Serial_SendString_huart2(payload);       // 发送JSON数据
    Serial_SendString_huart2("\r\n");        // 结束符

    // 同时在调试串口输出发送内容
    Serial_SendString_huart1("[4G TX] ");
    Serial_SendString_huart1((char *)topic);
    Serial_SendString_huart1(",");
    Serial_SendString_huart1(payload);
    Serial_SendString_huart1("\r\n");
}

// 查询当前网络注册状态。当前实现约定模块返回状态码 4 表示在线。
static uint8_t DTU_QueryNetStateInternal(void)
{
    char rx_frame[256];      // 接收缓冲区
    char *status_ptr = NULL; // 状态指针
    int status = 0;          // 网络状态

    DTU_ClearRxBuffer();                // 清空接收缓冲区
    DTU_SendRaw("config,get,ssta\r\n"); // 发送查询网络状态命令

    // 等待响应，如果在1200ms内没有收到预期响应则返回失败
    if (DTU_WaitForPattern("config,ssta,ok,", rx_frame, sizeof(rx_frame), 1200U) == 0U)
    {
        g_dtu_net_state = 0U; // 设置网络状态为离线
        return 0U;
    }

    // 查找状态信息起始位置
    status_ptr = strstr(rx_frame, "config,ssta,ok,");
    if (status_ptr == NULL)
    {
        g_dtu_net_state = 0U;
        return 0U;
    }

    status_ptr += strlen("config,ssta,ok,");   // 移动到状态值位置
    status = atoi(status_ptr);                 // 将字符串转为整数
    g_dtu_net_state = (status == 4) ? 1U : 0U; // 状态码4表示在线
    g_last_net_query_tick = HAL_GetTick();     // 更新上次查询时间
    return g_dtu_net_state;
}

// 读取设备标识，优先解析模块返回的 IMEI 字段。
static void DTU_ReadDeviceName(void)
{
    char rx_frame[256]; // 接收缓冲区
    char *start = NULL; // 起始位置
    char *end = NULL;   // 结束位置

    DTU_ClearRxBuffer();                // 清空接收缓冲区
    DTU_SendRaw("config,get,imei\r\n"); // 发送查询IMEI命令

    if (DTU_WaitForPattern("config,imei,ok,", rx_frame, sizeof(rx_frame), 1200U) == 0U)
    {
        return; // 未收到响应则返回
    }

    start = strstr(rx_frame, "config,imei,ok,"); // 查找IMEI开始位置
    if (start == NULL)
    {
        return; // 未找到则返回
    }

    start += strlen("config,imei,ok,"); // 移动到IMEI数值位置
    end = start;
    // 查找数字结束位置
    while ((*end >= '0') && (*end <= '9'))
    {
        end++;
    }

    // 如果IMEI有效且长度合适，则复制到全局变量
    if ((end > start) && ((size_t)(end - start) < sizeof(g_dtu_device_name)))
    {
        memcpy(g_dtu_device_name, start, (size_t)(end - start));
        g_dtu_device_name[end - start] = '\0';
    }
}

// 解析下发 JSON 中的配置字段，并直接写入配置结构。
// 这里既支持新的 4 组计划字段，也兼容旧的单计划字段。
static void DTU_ParseConfigObject(cJSON *root, DTU_Config_t *config, DTU_CommandFlags_t *flags)
{
    cJSON *item = NULL;
    char key_name[24];
    uint8_t i = 0U;

    if ((root == NULL) || (config == NULL) || (flags == NULL))
    {
        return;
    }

    // 新版协议：schedule1~schedule4，解析4组服药计划
    for (i = 0U; i < MED_SCHEDULE_COUNT; i++)
    {
        // 解析第i+1组计划的启用状态
        snprintf(key_name, sizeof(key_name), "schedule%u_enable", (unsigned int)(i + 1U));
        item = cJSON_GetObjectItemCaseSensitive(root, key_name);
        if (cJSON_IsNumber(item))
        {
            config->schedules[i].enable = (item->valueint != 0) ? 1U : 0U;
            flags->config_updated = 1U; // 标记配置已更新
        }

        // 解析第i+1组计划的小时设置
        snprintf(key_name, sizeof(key_name), "schedule%u_hour", (unsigned int)(i + 1U));
        item = cJSON_GetObjectItemCaseSensitive(root, key_name);
        if (cJSON_IsNumber(item))
        {
            // 限制小时范围在0-23之间
            config->schedules[i].hour = (uint8_t)((item->valueint < 0) ? 0 : (item->valueint > 23 ? 23 : item->valueint));
            flags->config_updated = 1U;
        }

        // 解析第i+1组计划的分钟设置
        snprintf(key_name, sizeof(key_name), "schedule%u_minute", (unsigned int)(i + 1U));
        item = cJSON_GetObjectItemCaseSensitive(root, key_name);
        if (cJSON_IsNumber(item))
        {
            // 限制分钟范围在0-59之间
            config->schedules[i].minute = (uint8_t)((item->valueint < 0) ? 0 : (item->valueint > 59 ? 59 : item->valueint));
            flags->config_updated = 1U;
        }
    }

    /* 兼容旧版单计划字段，将其映射到第 1 组计划。 */
    item = cJSON_GetObjectItemCaseSensitive(root, "schedule_enable");
    if (cJSON_IsNumber(item))
    {
        config->schedules[0].enable = (item->valueint != 0) ? 1U : 0U;
        flags->config_updated = 1U;
    }

    item = cJSON_GetObjectItemCaseSensitive(root, "schedule_hour");
    if (cJSON_IsNumber(item))
    {
        config->schedules[0].hour = (uint8_t)((item->valueint < 0) ? 0 : (item->valueint > 23 ? 23 : item->valueint));
        flags->config_updated = 1U;
    }

    item = cJSON_GetObjectItemCaseSensitive(root, "schedule_minute");
    if (cJSON_IsNumber(item))
    {
        config->schedules[0].minute = (uint8_t)((item->valueint < 0) ? 0 : (item->valueint > 59 ? 59 : item->valueint));
        flags->config_updated = 1U;
    }

    // 解析提醒窗口时间
    item = cJSON_GetObjectItemCaseSensitive(root, "remind_window_min");
    if (cJSON_IsNumber(item))
    {
        // 限制提醒窗口在1-180分钟之间
        config->remind_window_min = (uint16_t)((item->valueint < 1) ? 1 : (item->valueint > 180 ? 180 : item->valueint));
        flags->config_updated = 1U;
    }

    // 解析重量变化阈值
    item = cJSON_GetObjectItemCaseSensitive(root, "weight_delta_threshold");
    if (cJSON_IsNumber(item))
    {
        // 限制重量阈值在1-100之间
        config->weight_delta_threshold = (uint16_t)((item->valueint < 1) ? 1 : (item->valueint > 100 ? 100 : item->valueint));
        flags->config_updated = 1U;
    }

    // 解析蜂鸣器使能状态
    item = cJSON_GetObjectItemCaseSensitive(root, "buzzer_enable");
    if (cJSON_IsNumber(item))
    {
        config->buzzer_enable = (item->valueint != 0) ? 1U : 0U;
        flags->config_updated = 1U;
    }

    // 解析时间同步请求
    item = cJSON_GetObjectItemCaseSensitive(root, "time_sync");
    if (cJSON_IsNumber(item) && (item->valueint != 0))
    {
        flags->time_sync_requested = 1U; // 请求时间同步
    }

    // 解析异常清除请求
    item = cJSON_GetObjectItemCaseSensitive(root, "clear_exception");
    if (cJSON_IsNumber(item) && (item->valueint != 0))
    {
        flags->clear_exception = 1U; // 请求清除异常
    }
}

// 按当前状态构造统一的属性上报 JSON。
static cJSON *DTU_BuildStatusJson(const DTU_Status_t *status, const char *event_type)
{
    cJSON *root = cJSON_CreateObject();
    char key_name[24];
    uint8_t i = 0U;

    if (root == NULL)
    {
        return NULL;
    }

    // 添加设备基本信息
    cJSON_AddStringToObject(root, "device", g_dtu_device_name);                          // 设备名称/IMEI
    cJSON_AddNumberToObject(root, "temperature", status->temperature);                   // 温度
    cJSON_AddNumberToObject(root, "humidity", status->humidity);                         // 湿度
    cJSON_AddNumberToObject(root, "bin_open", status->bin_open);                         // 药盒开闭状态
    cJSON_AddNumberToObject(root, "ir_triggered", status->ir_triggered);                 // 红外触发状态
    cJSON_AddNumberToObject(root, "pill_weight", status->pill_weight);                   // 药片重量
    cJSON_AddNumberToObject(root, "reminder_active", status->reminder_active);           // 提醒激活状态
    cJSON_AddNumberToObject(root, "schedule_active", status->schedule_active);           // 计划激活状态
    cJSON_AddNumberToObject(root, "active_schedule_slot", status->active_schedule_slot); // 激活的计划槽位

    // 将 4 组计划完整带上，方便 App 或后台查看当前所有计划。
    for (i = 0U; i < MED_SCHEDULE_COUNT; i++)
    {
        snprintf(key_name, sizeof(key_name), "schedule%u_enable", (unsigned int)(i + 1U));
        cJSON_AddNumberToObject(root, key_name, status->schedules[i].enable);
        snprintf(key_name, sizeof(key_name), "schedule%u_hour", (unsigned int)(i + 1U));
        cJSON_AddNumberToObject(root, key_name, status->schedules[i].hour);
        snprintf(key_name, sizeof(key_name), "schedule%u_minute", (unsigned int)(i + 1U));
        cJSON_AddNumberToObject(root, key_name, status->schedules[i].minute);
    }

    // 添加服药状态信息
    cJSON_AddStringToObject(root, "take_state", DTU_TakeStateString(status->take_state));
    cJSON_AddNumberToObject(root, "exception_total", status->exception_total);                          // 异常总数
    cJSON_AddStringToObject(root, "current_exception", DTU_ExceptionString(status->current_exception)); // 当前异常类型
    cJSON_AddNumberToObject(root, "net_state", status->net_state);                                      // 网络状态
    cJSON_AddStringToObject(root, "device_time", status->device_time);                                  // 设备时间

    if (event_type != NULL)
    {
        cJSON_AddStringToObject(root, "event", event_type); // 事件类型
    }

    return root;
}

/**
 * @brief DTU初始化函数
 * @note  初始化过程中会尝试获取设备IMEI并检查网络连接状态
 */
void DTU_Init(void)
{
    uint8_t retry = 0U;

    // 启动时先读取设备号，再尝试轮询联网状态。
    DTU_ReadDeviceName(); // 读取设备标识（通常是IMEI）

    // 最多重试5次连接网络
    while ((retry < 5U) && (DTU_QueryNetStateInternal() == 0U))
    {
        retry++;
        HAL_Delay(1000U); // 每次重试间隔1秒
    }
}

/**
 * @brief 从网络获取时间并同步到本地RTC
 * @note  此函数会通过4G模块获取网络时间并设置到设备的RTC中
 */
void DTU_SyncTime(void)
{
    char rx_frame[256]; // 接收缓冲区
    char *ptr = NULL;   // 字符串指针
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int week = 0;

    DTU_ClearRxBuffer();                   // 清空接收缓冲区
    DTU_SendRaw("config,get,nettime\r\n"); // 发送查询网络时间命令

    // 等待网络时间响应，超时时间为1800ms
    if (DTU_WaitForPattern("nettime,ok,", rx_frame, sizeof(rx_frame), 1800U) == 0U)
    {
        return; // 超时或未收到响应则返回
    }

    ptr = strstr(rx_frame, "nettime,ok,"); // 查找时间信息起始位置
    if (ptr == NULL)
    {
        return; // 未找到时间信息则返回
    }

    ptr += strlen("nettime,ok,"); // 移动到时间值开始位置
    // 解析时间字符串，格式为: 年,月,日,时,分,秒,星期
    if (sscanf(ptr, "%d,%d,%d,%d,%d,%d,%d", &year, &month, &day, &hour, &minute, &second, &week) == 7)
    {
        (void)week; // 忽略星期信息
        // 解析成功后立即同步到本地RTC。
        MyRTC_SetDateTime((uint16_t)year, (uint8_t)month, (uint8_t)day, (uint8_t)hour, (uint8_t)minute, (uint8_t)second);
    }
}

/**
 * @brief 处理来自4G模块的接收数据
 * @param config 指向配置结构体的指针，用于更新远程下发的配置
 * @param flags 指向命令标志结构体的指针，用于标记需要执行的操作
 * @note  该函数解析来自服务器的下行数据，并根据内容更新本地配置或执行相应操作
 */
void DTU_ProcessRx(DTU_Config_t *config, DTU_CommandFlags_t *flags)
{
    char rx_frame[RX_MAXLEN_UART2 + 1U]; // 接收帧缓冲区
    char *json_start = NULL;             // JSON起始位置指针
    cJSON *root = NULL;                  // JSON根节点
    cJSON *payload = NULL;               // 载荷数据节点

    if ((config == NULL) || (flags == NULL))
    {
        return;
    }

    // 每次解析前先清零动作标志，避免复用旧状态。
    memset(flags, 0, sizeof(*flags));

    if (DTU_FetchFrame(rx_frame, sizeof(rx_frame)) == 0U)
    {
        return; // 没有接收到数据则返回
    }

    // 检查是否是网络状态响应
    if (strstr(rx_frame, "config,ssta,ok,") != NULL)
    {
        g_dtu_net_state = (strstr(rx_frame, "config,ssta,ok,4") != NULL) ? 1U : 0U;
        return;
    }

    // 只有 attributes/push 才当作业务下行处理。
    json_start = strchr(rx_frame, '{'); // 查找JSON数据起始位置
    if (json_start == NULL)
    {
        return; // 没有找到JSON数据则返回
    }

    // 检查是否是推送属性更新的命令
    if ((strstr(rx_frame, DTU_TOPIC_ATTRIBUTES_PUSH) == NULL) && (strstr(json_start, "\"topic\":\"attributes/push\"") == NULL))
    {
        return; // 不是推送命令则返回
    }

    root = cJSON_Parse(json_start); // 解析JSON数据
    if (root == NULL)
    {
        return; // JSON解析失败则返回
    }

    payload = cJSON_GetObjectItemCaseSensitive(root, "data"); // 获取数据载荷
    if (!cJSON_IsObject(payload))
    {
        // 兼容两种格式：
        // 1. {"topic":"attributes/push","data":{...}}
        // 2. 直接 {...}
        payload = root; // 如果没有data字段，则整个JSON作为载荷
    }

    DTU_ParseConfigObject(payload, config, flags); // 解析配置对象
    cJSON_Delete(root);                            // 删除JSON对象释放内存
}

/**
 * @brief 上报设备属性信息到服务器
 * @param status 指向设备状态结构体的指针
 * @note  该函数将设备当前的所有状态信息打包成JSON格式并发送到服务器
 */
void DTU_ReportAttributes(const DTU_Status_t *status)
{
    cJSON *root = NULL;

    if (status == NULL)
    {
        Serial_Printf_huart1("[REPORT] attributes skipped: status null\r\n");
        return;
    }

    Serial_Printf_huart1("[REPORT] attributes build\r\n");
    root = DTU_BuildStatusJson(status, NULL); // 构建状态JSON
    if (root == NULL)
    {
        Serial_Printf_huart1("[REPORT] attributes build failed\r\n");
        return;
    }

    Serial_Printf_huart1("[REPORT] attributes send\r\n");
    DTU_SendJsonTopic(DTU_TOPIC_ATTRIBUTES, root); // 发送属性数据
    cJSON_Delete(root);                            // 删除JSON对象释放内存
}

/**
 * @brief 上报事件信息到服务器
 * @param event_type 事件类型字符串
 * @param status 指向设备状态结构体的指针
 * @note  该函数用于上报特定事件，如异常情况或重要状态变化
 */
void DTU_ReportEvent(const char *event_type, const DTU_Status_t *status)
{
    cJSON *root = NULL;

    if ((event_type == NULL) || (status == NULL))
    {
        return;
    }

    root = DTU_BuildStatusJson(status, event_type); // 构建包含事件类型的JSON
    if (root == NULL)
    {
        return;
    }

    DTU_SendJsonTopic(DTU_TOPIC_ATTRIBUTES, root); // 发送事件数据
    cJSON_Delete(root);                            // 删除JSON对象释放内存
}

/**
 * @brief 获取当前网络状态
 * @return 返回网络连接状态，1表示在线，0表示离线
 * @note  该函数会在超过15秒未查询时自动查询网络状态
 */
uint8_t DTU_GetNetState(void)
{
    // 如果距离上次查询时间超过15秒，则重新查询网络状态
    if ((HAL_GetTick() - g_last_net_query_tick) > 15000U)
    {
        (void)DTU_QueryNetStateInternal();
    }

    return g_dtu_net_state; // 返回当前网络状态
}

/**
 * @brief 将服药状态枚举转换为字符串
 * @param state 服药状态枚举值
 * @return 对应的状态字符串
 */
const char *DTU_TakeStateString(MedicineTakeState_t state)
{
    switch (state)
    {
    case MED_TAKE_ON_TIME: // 按时服药
        return "on_time";
    case MED_TAKE_MISSED: // 错过服药
        return "missed";
    case MED_TAKE_WRONG_TIME: // 错误时间服药
        return "wrong_time";
    case MED_TAKE_IDLE: // 空闲状态
    default:
        return "idle";
    }
}

/**
 * @brief 将异常类型枚举转换为字符串
 * @param exception_type 异常类型枚举值
 * @return 对应的异常类型字符串
 */
const char *DTU_ExceptionString(MedicineException_t exception_type)
{
    switch (exception_type)
    {
    case MED_EXCEPTION_MISSED: // 错过服药异常
        return "missed";
    case MED_EXCEPTION_WRONG_TIME: // 错误时间服药异常
        return "wrong_time";
    case MED_EXCEPTION_NONE: // 无异常
    default:
        return "none";
    }
}

/**
 * @brief 获取设备名称
 * @return 返回设备名称字符串
 */
const char *DTU_GetDeviceName(void)
{
    return g_dtu_device_name; // 返回设备名称（通常是IMEI）
}