#include "agriculture_app.h"       /* 植物养殖箱业务总调度接口 */
#include "Key.h"                   /* 四个独立按键扫描接口 */
#include "OLED.h"                  /* OLED 显示驱动接口 */
#include "Serial.h"                /* 串口收发接口，用于 JSON 上报/下发 */
#include "agriculture_control.h"   /* 风扇、加热片、蜂鸣器控制逻辑 */
#include "agriculture_protocol.h"  /* JSON 文本协议解析与打包 */
#include "agriculture_sensor.h"    /* DHT11 温湿度采集调度 */
#include "agriculture_threshold.h" /* 温湿度阈值设置与 Flash 保存 */
#include "agriculture_ui.h"        /* OLED 页面渲染 */
#include <string.h>                /* memset 用于清空发送缓存 */

#define AGRI_HEARTBEAT_PORT GPIOC           /* 板载心跳灯端口 */
#define AGRI_HEARTBEAT_PIN GPIO_PIN_13      /* 板载心跳灯引脚 */
#define AGRI_HEARTBEAT_PERIOD_MS 500U       /* 心跳灯翻转周期，便于观察主循环是否运行 */
#define AGRI_DISPLAY_REFRESH_PERIOD_MS 250U /* OLED 刷新周期，兼顾实时性和闪烁控制 */
#define AGRI_STATUS_UPLOAD_PERIOD_MS 2000U  /* 串口 JSON 状态上报周期 */
#define AGRI_SPLASH_DELAY_MS 700U           /* 开机提示页显示时间 */

static uint32_t s_last_heartbeat_ms = 0U;       /* 上一次心跳灯翻转的系统 tick */
static uint32_t s_last_display_refresh_ms = 0U; /* 上一次 OLED 刷新的系统 tick */
static uint32_t s_last_status_upload_ms = 0U;   /* 上一次 JSON 状态上报的系统 tick */
static char s_status_buffer[256];               /* JSON 状态帧缓存 */

static void agriculture_clear_uart_rx(Uart_Tpye_t *uart)
{
    if (uart == NULL) /* 防止误传空串口对象 */
    {
        return; /* 参数无效时直接退出 */
    }

    Serial_BUF_Clear((char *)uart->RxBuf, uart->RxLen); /* 清除已经处理过的接收数据 */
    uart->RxLen = 0U;                                   /* 接收长度清零 */
    uart->RxFlag = 0U;                                  /* 接收完成标志清零，等待下一帧 */
}

static void agriculture_process_uart_rx(uint32_t now_ms)
{
    agriculture_command_t command; /* 保存本次串口解析出的控制命令 */

    if (Uart1.RxFlag == 0U) /* 串口1没有收到完整帧 */
    {
        return; /* 无需解析，直接返回 */
    }

    if (agriculture_protocol_parse_remote_frame(Uart1.RxBuf, Uart1.RxLen, &command) != 0U)
    {
        agriculture_control_apply_command(&command, now_ms); /* 应用模式/执行器/静音命令 */
        agriculture_threshold_apply_command(&command, 1U);   /* 应用阈值命令并允许写 Flash */
        if (command.request_report != 0U)                    /* 上位机请求立即上报 */
        {
            s_last_status_upload_ms = 0U; /* 将时间戳清零，下一轮立即发送状态帧 */
        }
    }

    agriculture_clear_uart_rx(&Uart1); /* 处理完成后释放接收缓存 */
}

static void agriculture_process_heartbeat(uint32_t now_ms)
{
    if ((s_last_heartbeat_ms == 0U) || /* 第一次进入立即翻转一次 */
        ((now_ms - s_last_heartbeat_ms) >= AGRI_HEARTBEAT_PERIOD_MS))
    {
        s_last_heartbeat_ms = now_ms;                                /* 记录本次翻转时间 */
        HAL_GPIO_TogglePin(AGRI_HEARTBEAT_PORT, AGRI_HEARTBEAT_PIN); /* 翻转 PC13 */
    }
}

static void agriculture_upload_status(uint32_t now_ms)
{
    if ((s_last_status_upload_ms != 0U) && /* 已经建立过上报时间基准 */
        ((now_ms - s_last_status_upload_ms) < AGRI_STATUS_UPLOAD_PERIOD_MS))
    {
        return; /* 未到上报周期，避免串口频繁发送 */
    }

    s_last_status_upload_ms = now_ms;                                                            /* 更新上报时间 */
    (void)memset(s_status_buffer, 0, sizeof(s_status_buffer));                                   /* 清空旧 JSON 内容 */
    agriculture_protocol_build_status_frame(s_status_buffer, (uint16_t)sizeof(s_status_buffer)); /* 打包当前状态 */
    Serial_SendString_huart1(s_status_buffer);                                                   /* 通过 USART1 输出 JSON 状态 */
}

void agriculture_app_init(void)
{
    Key_Init();    /* 初始化按键模块 */
    OLED_Init();   /* 初始化 OLED 屏幕 */
    Serial_Init(); /* 初始化串口 DMA 接收 */

    agriculture_control_init();   /* 初始化全局数据和执行器默认状态 */
    agriculture_threshold_init(); /* 初始化温湿度阈值配置 */
    agriculture_sensor_init();    /* 初始化 DHT11 采集滤波器 */

    OLED_Clear();                               /* 清空 OLED 显存 */
    OLED_Printf(0, 0, OLED_8X16, "Plant Box");  /* 显示系统名称 */
    OLED_Printf(0, 16, OLED_8X16, "DHT11 PA5"); /* 显示 DHT11 引脚 */
    OLED_Printf(0, 32, OLED_8X16, "Fan PB10");  /* 显示风扇引脚 */
    OLED_Printf(0, 48, OLED_8X16, "Heat PB11"); /* 显示加热片引脚 */
    OLED_Update();                              /* 将启动页刷新到屏幕 */
    HAL_Delay(AGRI_SPLASH_DELAY_MS);            /* 保持启动页一小段时间 */
}

void agriculture_app_process(void)
{
    uint32_t now_ms = HAL_GetTick(); /* 本轮调度统一使用同一个时间戳 */

    agriculture_process_heartbeat(now_ms); /* 处理心跳灯 */
    agriculture_process_uart_rx(now_ms);   /* 处理串口 JSON 下发命令 */

    agriculture_threshold_process_keys();        /* 阈值设置按键优先级最高 */
    if (agriculture_threshold_is_active() == 0U) /* 阈值界面未激活时才处理普通按键 */
    {
        agriculture_control_process_keys(now_ms); /* 处理切页、切模式、手动开关等按键 */
    }

    agriculture_sensor_update(now_ms);  /* 周期读取并滤波 DHT11 数据 */
    agriculture_control_update(now_ms); /* 根据温湿度和阈值刷新执行器 */

    if ((s_last_display_refresh_ms == 0U) || /* 第一次进入立即刷新 */
        ((now_ms - s_last_display_refresh_ms) >= AGRI_DISPLAY_REFRESH_PERIOD_MS))
    {
        s_last_display_refresh_ms = now_ms; /* 记录本次刷新时间 */
        if (agriculture_threshold_is_active() != 0U)
        {
            agriculture_threshold_render(); /* 设置模式显示阈值编辑页面 */
        }
        else
        {
            agriculture_ui_render(); /* 普通模式显示实时状态页面 */
        }
    }

    agriculture_upload_status(now_ms); /* 周期通过串口上报 JSON 状态 */
}
