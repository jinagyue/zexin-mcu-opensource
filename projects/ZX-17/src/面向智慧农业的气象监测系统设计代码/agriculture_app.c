#include "agriculture_app.h" /* 系统业务总调度接口 */

#include "Key.h"                   /* 按键底层驱动 */
#include "OLED.h"                  /* OLED 显示底层驱动 */
#include "Serial.h"                /* 串口收发与 DMA 空闲中断缓存 */
#include "agriculture_4g.h"        /* 4G DTU 农业业务封装 */
#include "agriculture_control.h"   /* 报警、蜂鸣器和按键控制逻辑 */
#include "agriculture_protocol.h"  /* JSON/语音协议打包和解析 */
#include "agriculture_sensor.h"    /* 传感器采集调度 */
#include "agriculture_threshold.h" /* 阈值设置业务桥接 */
#include "agriculture_ui.h"        /* OLED 业务页面渲染 */
#include <string.h>                /* 使用 memset 清空发送缓存 */

#define AGRI_HEARTBEAT_PORT GPIOC           /* 板载心跳灯所在 GPIO 端口 */
#define AGRI_HEARTBEAT_PIN GPIO_PIN_13      /* 板载心跳灯引脚 */
#define AGRI_HEARTBEAT_PERIOD_MS 500U       /* 心跳灯翻转周期 */
#define AGRI_DISPLAY_REFRESH_PERIOD_MS 250U /* OLED 页面刷新周期 */
#define AGRI_4G_UPLOAD_PERIOD_MS 6000U      /* 4G 云端上报周期，避免平台流控 */
#define AGRI_LORA_UPLOAD_PERIOD_MS 2000U    /* LoRa 本地汇聚上报周期 */
#define AGRI_SPLASH_DELAY_MS 700U           /* 上电启动页停留时间 */

static uint32_t s_last_heartbeat_ms = 0U;       /* 上一次心跳灯翻转时间 */
static uint32_t s_last_display_refresh_ms = 0U; /* 上一次 OLED 刷新时间 */
static uint32_t s_last_4g_upload_ms = 0U;       /* 上一次 4G 上报时间 */
static uint32_t s_last_lora_upload_ms = 0U;     /* 上一次 LoRa 上报时间 */
static char s_status_buffer[520];               /* LoRa 状态 JSON 发送缓存 */
static char s_voice_buffer[180];                /* ASRPRO 语音播报文本缓存 */

static void agriculture_upload_status_4g(void); /* 4G 上报函数前置声明 */

static void agriculture_clear_uart_rx(Uart_Tpye_t *uart) /* 清空指定串口的接收缓存 */
{
    if (uart == NULL) /* 空指针保护 */
    {
        return;
    }

    Serial_BUF_Clear((char *)uart->RxBuf, uart->RxLen); /* 清除已经处理过的数据 */
    uart->RxLen = 0U;                                   /* 接收长度复位 */
    uart->RxFlag = 0U;                                  /* 接收完成标志复位 */
}

static void agriculture_send_voice_report(void) /* 生成并发送语音播报文本 */
{
    (void)memset(s_voice_buffer, 0, sizeof(s_voice_buffer));                                   /* 清空旧播报文本 */
    agriculture_protocol_build_voice_report(s_voice_buffer, (uint16_t)sizeof(s_voice_buffer)); /* 打包当前传感器摘要 */
    Serial_SendString_huart1(s_voice_buffer);                                                  /* 通过 USART1 发给 ASRPRO */
}

static void agriculture_process_4g_rx(uint32_t now_ms) /* 处理 4G 云端下发命令 */
{
    agriculture_command_t command; /* 保存解析出的远程命令 */

    if (agriculture_4g_fetch_command(&command, now_ms) != 0U) /* 有有效云端命令才继续处理 */
    {
        agriculture_control_apply_command(&command, now_ms); /* 应用模式、蜂鸣器、联网状态等控制命令 */
        agriculture_threshold_apply_command(&command, 1U);   /* 应用阈值修改，并允许保存到 Flash */
        if (command.request_report != 0U)                    /* 云端请求立即上报 */
        {
            s_last_4g_upload_ms = 0U; /* 让主循环下一轮触发 4G 上报 */
        }
    }
}

static void agriculture_process_4g_upload(uint32_t now_ms) /* 按固定周期调度 4G 上报 */
{
    if (s_last_4g_upload_ms == 0U) /* 首次进入时建立时间基准 */
    {
        s_last_4g_upload_ms = now_ms; /* 不立即抢发，等待完整 6 秒周期 */
        return;
    }

    if ((now_ms - s_last_4g_upload_ms) >= AGRI_4G_UPLOAD_PERIOD_MS) /* 到达 4G 上报周期 */
    {
        s_last_4g_upload_ms += AGRI_4G_UPLOAD_PERIOD_MS; /* 固定按 6 秒步进，减少任务耗时造成的漂移 */
        if ((now_ms - s_last_4g_upload_ms) >= AGRI_4G_UPLOAD_PERIOD_MS)
        {
            s_last_4g_upload_ms = now_ms; /* 如果主循环被长时间阻塞，只补发一次并重建基准 */
        }
        agriculture_upload_status_4g(); /* 到点立即上报，不等待传感器任务 */
    }
}

static void agriculture_process_lora_rx(uint32_t now_ms) /* 处理 LoRa 侧透传命令 */
{
    agriculture_command_t command; /* 保存 LoRa 解析出的命令 */

    if (Uart3.RxFlag == 0U) /* USART3 没有收到完整帧 */
    {
        return;
    }

    g_lora_online = 1U;               /* 收到数据即认为 LoRa 在线 */
    g_last_lora_activity_ms = now_ms; /* 记录 LoRa 最近活动时间 */

    if (agriculture_protocol_parse_remote_frame(Uart3.RxBuf, Uart3.RxLen, &command) != 0U) /* 按远程协议解析 */
    {
        command.lora_present = 1U;                           /* 强制标记 LoRa 状态字段有效 */
        command.lora_online = 1U;                            /* 当前 LoRa 有活动 */
        agriculture_control_apply_command(&command, now_ms); /* 应用控制命令 */
        agriculture_threshold_apply_command(&command, 1U);   /* 应用阈值命令 */
    }

    agriculture_clear_uart_rx(&Uart3); /* 处理完成后清空 USART3 缓存 */
}

static void agriculture_process_voice_rx(uint32_t now_ms) /* 处理 ASRPRO 语音识别结果 */
{
    agriculture_command_t command; /* 保存语音命令解析结果 */

    if (Uart1.RxFlag == 0U) /* USART1 没有收到语音命令 */
    {
        return;
    }

    if (agriculture_protocol_parse_voice_frame(Uart1.RxBuf, Uart1.RxLen, &command) != 0U) /* 解析语音模块输出 */
    {
        agriculture_control_apply_command(&command, now_ms); /* 应用静音/模式切换等命令 */
        if (command.request_report != 0U)                    /* 语音请求播报传感器 */
        {
            agriculture_send_voice_report(); /* 返回简短播报文本 */
        }
    }

    agriculture_clear_uart_rx(&Uart1); /* 清空 USART1 接收缓存 */
}

static void agriculture_process_heartbeat(uint32_t now_ms) /* 周期翻转板载 LED 表示主循环正常运行 */
{
    if ((s_last_heartbeat_ms == 0U) ||                                /* 第一次进入立即翻转 */
        ((now_ms - s_last_heartbeat_ms) >= AGRI_HEARTBEAT_PERIOD_MS)) /* 到达翻转周期 */
    {
        s_last_heartbeat_ms = now_ms;                                /* 更新时间戳 */
        HAL_GPIO_TogglePin(AGRI_HEARTBEAT_PORT, AGRI_HEARTBEAT_PIN); /* 翻转 PC13 */
    }
}

static void agriculture_upload_status_4g(void) /* 通过 4G 上报状态 */
{
    agriculture_4g_report_status(); /* 4G 业务层内部会封装 attributes topic */
}

static void agriculture_upload_status_lora(void) /* 通过 LoRa 上报状态 */
{
    (void)memset(s_status_buffer, 0, sizeof(s_status_buffer));                                   /* 清空旧 JSON */
    agriculture_protocol_build_status_frame(s_status_buffer, (uint16_t)sizeof(s_status_buffer)); /* 生成状态 JSON */
    Serial_SendString_huart3(s_status_buffer);                                                   /* USART3 发送给 LoRa */
}

void agriculture_app_init(void) /* 系统业务初始化入口 */
{
    Key_Init();    /* 初始化按键扫描模块 */
    OLED_Init();   /* 初始化 OLED */
    Serial_Init(); /* 初始化 USART1/2/3 DMA 接收 */

    agriculture_control_init();         /* 初始化全局数据和蜂鸣器默认状态 */
    agriculture_threshold_init();       /* 初始化阈值表并同步默认阈值 */
    agriculture_sensor_init();          /* 初始化 ADC DMA 和数字传感器 */
    agriculture_4g_init(HAL_GetTick()); /* 初始化 4G DTU 并同步在线状态 */

    OLED_Clear();                                   /* 清屏准备显示启动页 */
    OLED_Printf(0, 0, OLED_8X16, "Agri Weather");   /* 系统名称 */
    OLED_Printf(0, 16, OLED_8X16, "ADC DMA Ready"); /* 提示 ADC DMA 已配置 */
    OLED_Printf(0, 32, OLED_8X16, "4G:U2 LoRa:U3"); /* 提示串口分配 */
    OLED_Printf(0, 48, OLED_8X16, "ASRPRO:U1");     /* 提示语音模块串口 */
    OLED_Update();                                  /* 刷新启动页到屏幕 */
    HAL_Delay(AGRI_SPLASH_DELAY_MS);                /* 启动页短暂停留 */
}

void agriculture_app_process(void) /* 主循环中反复调用的业务调度函数 */
{
    uint32_t now_ms = HAL_GetTick(); /* 统一读取当前 tick，减少各模块时间偏差 */

    agriculture_process_heartbeat(now_ms); /* 先处理心跳，方便观察系统是否卡死 */
    agriculture_process_4g_rx(now_ms);     /* 处理云端命令 */
    agriculture_process_4g_upload(now_ms); /* 4G 上报提前执行，尽量固定 6 秒 */
    agriculture_process_lora_rx(now_ms);   /* 处理 LoRa 命令 */
    agriculture_process_voice_rx(now_ms);  /* 处理语音命令 */

    agriculture_threshold_process_keys();        /* 阈值设置按键优先处理 */
    if (agriculture_threshold_is_active() == 0U) /* 阈值模式下不执行普通按键逻辑 */
    {
        agriculture_control_process_keys(now_ms); /* 普通模式按键：切页、切模式、静音等 */
    }

    agriculture_sensor_update(now_ms);  /* 按周期刷新传感器数据 */
    agriculture_control_update(now_ms); /* 根据最新数据刷新报警和蜂鸣器 */

    if ((s_last_display_refresh_ms == 0U) ||                                      /* 第一次进入立即刷新 */
        ((now_ms - s_last_display_refresh_ms) >= AGRI_DISPLAY_REFRESH_PERIOD_MS)) /* 到达 OLED 周期 */
    {
        s_last_display_refresh_ms = now_ms;          /* 记录刷新时间 */
        if (agriculture_threshold_is_active() != 0U) /* 阈值设置模式显示设置界面 */
        {
            agriculture_threshold_render(); /* 渲染阈值设置界面 */
        }
        else
        {
            agriculture_ui_render(); /* 渲染普通业务页面 */
        }
    }

    if ((s_last_lora_upload_ms == 0U) ||                                  /* 第一次进入立即 LoRa 上报 */
        ((now_ms - s_last_lora_upload_ms) >= AGRI_LORA_UPLOAD_PERIOD_MS)) /* 到达 LoRa 上报周期 */
    {
        s_last_lora_upload_ms = now_ms;   /* 记录 LoRa 上报时间 */
        agriculture_upload_status_lora(); /* 上报 LoRa 局域节点 */
    }
}
