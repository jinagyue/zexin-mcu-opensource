#ifndef __DTU_4G_H
#define __DTU_4G_H

#include "main.h"
#include "Serial.h"

// 系统固定支持 4 组服药计划。
#define MED_SCHEDULE_COUNT 4U

// 服药结果状态：
// idle       = 当前无服药事件
// on_time    = 提醒窗口内按时取药
// missed     = 超时未取药
// wrong_time = 非计划时间发生取药风险
typedef enum
{
    MED_TAKE_IDLE = 0,
    MED_TAKE_ON_TIME,
    MED_TAKE_MISSED,
    MED_TAKE_WRONG_TIME
} MedicineTakeState_t;

// 当前异常类型：
// none       = 无异常
// missed     = 漏服
// wrong_time = 错服风险
typedef enum
{
    MED_EXCEPTION_NONE = 0,
    MED_EXCEPTION_MISSED,
    MED_EXCEPTION_WRONG_TIME
} MedicineException_t;

// 单个服药计划配置。
typedef struct
{
    uint8_t enable; // 该组计划是否启用
    uint8_t hour;   // 计划小时
    uint8_t minute; // 计划分钟
} MedicineSchedule_t;

// 设备本地/云端共享的可配置参数。
typedef struct
{
    MedicineSchedule_t schedules[MED_SCHEDULE_COUNT]; // 4 组服药计划
    uint16_t remind_window_min;                       // 提醒窗口长度，单位：分钟
    uint16_t weight_delta_threshold;                  // 判定真实取药的重量变化阈值
    uint8_t buzzer_enable;                            // 蜂鸣器使能
} DTU_Config_t;

// 解析云端下发后返回给应用层的动作标志。
typedef struct
{
    uint8_t config_updated;      // 表示本次下发修改了配置
    uint8_t time_sync_requested; // 表示云端要求重新同步时间
    uint8_t clear_exception;     // 表示云端要求清除当前异常状态
} DTU_CommandFlags_t;

// 设备状态快照，用于统一上报 attributes。
typedef struct
{
    float temperature;                                // 温度
    float humidity;                                   // 湿度
    uint8_t bin_open;                                 // 药仓状态，当前使用红外信号代理
    uint8_t ir_triggered;                             // 红外是否触发
    float pill_weight;                                // 当前药品重量
    uint8_t reminder_active;                          // 是否处于提醒窗口
    uint8_t schedule_active;                          // 4 组计划中是否至少有 1 组开启
    uint8_t active_schedule_slot;                     // 当前正在执行的是第几组计划，0 表示无
    MedicineSchedule_t schedules[MED_SCHEDULE_COUNT]; // 当前 4 组计划的完整快照
    MedicineTakeState_t take_state;                   // 当前服药结果状态
    uint16_t exception_total;                         // 累计异常次数
    MedicineException_t current_exception;            // 当前异常类型
    uint8_t net_state;                                // 网络在线状态
    char device_time[24];                             // 当前设备时间字符串
} DTU_Status_t;

// 初始化 4G 模块，读取设备号并检测联网状态。
void DTU_Init(void);
// 使用 4G 网络时间校准 RTC。
void DTU_SyncTime(void);
// 解析串口接收到的下行数据，并更新配置/动作标志。
void DTU_ProcessRx(DTU_Config_t *config, DTU_CommandFlags_t *flags);
// 上报属性快照。
void DTU_ReportAttributes(const DTU_Status_t *status);
// 上报事件型消息，例如 on_time / missed / wrong_time。
void DTU_ReportEvent(const char *event_type, const DTU_Status_t *status);
// 获取当前网络在线状态。
uint8_t DTU_GetNetState(void);
// 将内部枚举状态转成上报字符串。
const char *DTU_TakeStateString(MedicineTakeState_t state);
const char *DTU_ExceptionString(MedicineException_t exception_type);
// 获取设备标识（IMEI 或模块返回的设备号）。
const char *DTU_GetDeviceName(void);

#endif
