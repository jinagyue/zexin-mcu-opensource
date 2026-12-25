/**
  ******************************************************************************
  * @file    main.c
  * @brief   BUCK 数字电源主程序
  * @note    集成模块:
  *          - BUCK PID 闭环控制 (TIM1 PWM, TIM2/TIM3 中断)
  *          - STUSB4710 USB PD 控制器 (软件 I2C, PB6/PB7)
  *          - DS18B20 温度传感器 (单总线, PA0)
  *          - ESP8266 WiFi 数据上报 (USART2, PA2/PA3)
  ******************************************************************************
  */

#include "stm32f10x.h"
#include "delay.h"
#include "usart.h"
#include "core.h"
#include "timer.h"
#include "adc.h"
#include "pwm.h"
#include "ds18b20.h"
#include "stusb4710.h"
#include "esp8266.h"
#include <stdio.h>
#include <string.h>

/* ======================== WiFi 配置 ======================== */
#define WIFI_SSID       "YOUR_WIFI_SSID"
#define WIFI_PASSWORD   "YOUR_WIFI_PASSWORD"
#define SERVER_IP       "192.168.1.100"
#define SERVER_PORT     8080

/* 数据上报间隔 (ms) */
#define UPLOAD_INTERVAL 5000

int main(void)
{
    /* 用于周期性上报的循环计数器 (500ms/loop × 10 = 5s 上报间隔) */
    uint16_t upload_loop_cnt = 0;
    float    temp = 0.0f;
    uint8_t  cc_status = 0;
    uint8_t  hw_fault  = 0;
    char     json_buf[256];

    /* ===== 阶段 1: 系统基础初始化 ===== */
    delay_init();
    SystemInit();
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    uart_init(9600);
    printf("\r\n=== BUCK Digital Power Controller ===\r\n");
    printf("System booting...\r\n");

    /* ===== 阶段 2: BUCK 功率级初始化 ===== */
    BUCK_SDIO_Init();
    ADCx_InitConfig();
    TIM1_PWM_Init(720, 0);       /* 100kHz PWM */
    TIM2_Int_Init(20000, 36);    /* 5ms 控制循环 */
    TIM3_Int_Init(720, 4);       /* 10us PID 调节 */

    /* ===== 阶段 3: 外设初始化 ===== */
    /* DS18B20 温度传感器 */
    if (DS18B20_Init() == 0)
        printf("DS18B20 detected on PA0\r\n");
    else
        printf("DS18B20 NOT found! Check wiring.\r\n");

    /* STUSB4710 USB PD 控制器 */
    STUSB4710_Init();

    /* ESP8266 WiFi 模块 */
    ESP8266_Init();

    /* ===== 阶段 4: WiFi + TCP 连接 ===== */
    if (ESP8266_ConnectWiFi(WIFI_SSID, WIFI_PASSWORD))
    {
        delay_ms(500);
        ESP8266_ConnectServer(SERVER_IP, SERVER_PORT);
    }
    else
    {
        printf("WiFi failed. Running offline mode.\r\n");
    }

    printf("\r\n=== System Ready ===\r\n\r\n");

    /* ===== 主循环 ===== */
    while (1)
    {
        /* ---- 读取温度 ---- */
        temp = DS18B20_ReadTemp();

        /* ---- 读取 STUSB4710 状态 ---- */
        cc_status = STUSB4710_GetConnectionStatus();
        hw_fault  = STUSB4710_GetHardwareFaultStatus();

        /* ---- 串口打印调试信息 ---- */
        printf("=== BUCK Status ===\r\n");
        printf("  Vout:   %6.2f V\r\n", IO_Para.Buck_Vout);
        printf("  Iout:   %6.2f A\r\n", IO_Para.Buck_Iout);
        printf("  MaxDuty:%d / 670\r\n", IO_Para.BuckMaxDuty);
        if (temp > -900.0f)
            printf("  Temp:   %6.2f C\r\n", temp);
        else
            printf("  Temp:   Sensor Error\r\n");
        printf("  CC:     0x%02X  Fault: 0x%02X\r\n", cc_status, hw_fault);

        /* ---- 处理 ESP8266 接收数据 (透传到调试串口) ---- */
        ESP8266_ProcessData("TCP RX: ");

        /* ---- 周期性数据上报 (每 10 次循环 ≈ 5 秒) ---- */
        upload_loop_cnt++;
        if (upload_loop_cnt >= (UPLOAD_INTERVAL / 500))
        {
            upload_loop_cnt = 0;

            /* 构建 JSON 数据 */
            snprintf(json_buf, sizeof(json_buf),
                "{\"type\":\"data\","
                "\"vout\":%.2f,"
                "\"iout\":%.2f,"
                "\"temp\":%.2f,"
                "\"duty\":%d,"
                "\"cc_status\":%u,"
                "\"fault\":%u}",
                IO_Para.Buck_Vout,
                IO_Para.Buck_Iout,
                (temp > -900.0f) ? temp : 0.0,
                IO_Para.BuckMaxDuty,
                cc_status,
                hw_fault);

            /* 通过 ESP8266 上报 */
            if (ESP8266_SendData(json_buf, strlen(json_buf)))
            {
                printf("Data uploaded OK\r\n");
            }
            else
            {
                printf("Upload failed\r\n");
            }
        }

        printf("\r\n");
        delay_ms(500);
    }
}
