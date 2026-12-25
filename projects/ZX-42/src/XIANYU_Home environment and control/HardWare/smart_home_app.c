#include "smart_home_app.h"

#include <string.h>

#include "Key.h"
#include "OLED.h"
#include "Serial.h"
#include "smart_home_control.h"
#include "smart_home_protocol.h"
#include "smart_home_sensor.h"
#include "smart_home_threshold.h"
#include "smart_home_ui.h"

/* 主应用调度中的周期参数 */
#define SMART_HOME_HEARTBEAT_PORT              GPIOC
#define SMART_HOME_HEARTBEAT_PIN               GPIO_PIN_13
#define SMART_HOME_HEARTBEAT_PERIOD_MS         500U
#define SMART_HOME_DISPLAY_REFRESH_PERIOD_MS   250U
#define SMART_HOME_STATUS_UPLOAD_PERIOD_MS     1000U
#define SMART_HOME_SPLASH_DELAY_MS             600U

/* 应用层运行态与周期调度时间戳 */
static smart_home_state_t s_home_state;
static uint32_t s_last_heartbeat_ms = 0U;
static uint32_t s_last_display_refresh_ms = 0U;
static uint32_t s_last_status_upload_ms = 0U;
static char s_status_buffer[320];

static void smart_home_clear_uart_rx(Uart_Tpye_t *uart)
{
    if (uart == NULL)
    {
        return;
    }

    /* 清空 DMA 接收缓存标志，准备下一帧数据 */
    Serial_BUF_Clear((char *)uart->RxBuf, uart->RxLen);
    uart->RxLen = 0U;
    uart->RxFlag = 0U;
}

static void smart_home_process_remote_rx(uint32_t now_ms)
{
    home_command_t command;

    /* Uart2 对接 ESP32-C3，只有收到完整一帧才继续解析 */
    if (Uart2.RxFlag == 0U)
    {
        return;
    }

    /* 解析成功后交给控制层应用 */
    if (smart_home_protocol_parse_remote_frame(Uart2.RxBuf, Uart2.RxLen, &command) != 0U)
    {
        /* 控制命令和阈值命令共用同一帧，因此分别喂给两个子模块：
         * - control 负责模式、执行器、静音、WiFi 在线状态
         * - threshold 负责参数修改与 Flash 保存 */
        smart_home_control_apply_command(&s_home_state, &command, now_ms);
        smart_home_threshold_apply_command(&command, &s_home_state.thresholds);
    }

    smart_home_clear_uart_rx(&Uart2);
}

static void smart_home_process_voice_rx(uint32_t now_ms)
{
    home_command_t command;

    /* Uart3 对接 ASRPRO，解析结果作为控制命令输入 */
    if (Uart3.RxFlag == 0U)
    {
        return;
    }

    if (smart_home_protocol_parse_voice_frame(Uart3.RxBuf, Uart3.RxLen, &command) != 0U)
    {
        /* 语音命令一般以开关和模式切换为主，但仍复用同一命令结构。 */
        smart_home_control_apply_command(&s_home_state, &command, now_ms);
        smart_home_threshold_apply_command(&command, &s_home_state.thresholds);
    }

    smart_home_clear_uart_rx(&Uart3);
}

static void smart_home_process_heartbeat(uint32_t now_ms)
{
    /* 周期翻转板载 LED，表示系统主循环仍在运行 */
    if ((s_last_heartbeat_ms == 0U) ||
        ((now_ms - s_last_heartbeat_ms) >= SMART_HOME_HEARTBEAT_PERIOD_MS))
    {
        s_last_heartbeat_ms = now_ms;
        HAL_GPIO_TogglePin(SMART_HOME_HEARTBEAT_PORT, SMART_HOME_HEARTBEAT_PIN);
    }
}

void smart_home_app_init(void)
{
    /* 先初始化本地输入输出与通信接口 */
    Key_Init();
    OLED_Init();
    Serial_Init();
    /* 再初始化控制层状态、阈值模块与传感器模块。
     * 顺序上先 control 再 threshold，是因为 threshold 会覆盖 control 里给的默认阈值。 */
    smart_home_control_init(&s_home_state);
    smart_home_threshold_init(&s_home_state.thresholds);
    smart_home_sensor_init(&s_home_state.sensor_data);

    /* 显示简短启动画面，便于确认模块连接关系 */
    OLED_Clear();
    OLED_Printf(0, 0, OLED_8X16, "Smart Home");
    OLED_Printf(0, 16, OLED_8X16, "Init System");
    OLED_Printf(0, 32, OLED_8X16, "UART2:ESP32");
    OLED_Printf(0, 48, OLED_8X16, "UART3:ASR");
    OLED_Update();
    HAL_Delay(SMART_HOME_SPLASH_DELAY_MS);
}

void smart_home_app_process(void)
{
    uint32_t now_ms = HAL_GetTick();

    /* 按固定顺序执行各任务，保证数据流清晰稳定 */
    smart_home_process_heartbeat(now_ms);
    smart_home_process_remote_rx(now_ms);
    smart_home_process_voice_rx(now_ms);

    /* 先处理阈值设置状态机：
     * 如果当前已经进入阈值设置界面，普通按键逻辑必须让位，避免功能冲突。 */
    smart_home_threshold_process_keys(&s_home_state.thresholds);
    if (smart_home_threshold_is_active() == 0U)
    {
        smart_home_control_process_keys(&s_home_state, now_ms);
    }

    /* 采样和控制始终运行，不因为阈值设置界面而停摆。 */
    smart_home_sensor_update(&s_home_state.sensor_data, now_ms);
    smart_home_control_update(&s_home_state, now_ms);

    if ((s_last_display_refresh_ms == 0U) ||
        ((now_ms - s_last_display_refresh_ms) >= SMART_HOME_DISPLAY_REFRESH_PERIOD_MS))
    {
        /* OLED 刷新频率低于主循环频率，避免闪烁和 I2C 占用过高 */
        s_last_display_refresh_ms = now_ms;
        if (smart_home_threshold_is_active() != 0U)
        {
            /* 设置模式下 OLED 由阈值模块专门接管。 */
            smart_home_threshold_render();
        }
        else
        {
            smart_home_ui_render(&s_home_state);
        }
    }

    if ((s_last_status_upload_ms == 0U) ||
        ((now_ms - s_last_status_upload_ms) >= SMART_HOME_STATUS_UPLOAD_PERIOD_MS))
    {
        /* 周期向 ESP32-C3 上报完整状态快照 */
        s_last_status_upload_ms = now_ms;
        (void)memset(s_status_buffer, 0, sizeof(s_status_buffer));
        smart_home_protocol_build_status_frame(&s_home_state,
                                               s_status_buffer,
                                               (uint16_t)sizeof(s_status_buffer));
        /* 当前设计中 UART2 既承担控制命令下行，也承担状态上行。 */
        Serial_SendString_huart2(s_status_buffer);
    }
}
