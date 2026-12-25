/**
  ******************************************************************************
  * @file    esp8266.h
  * @brief   ESP8266 WiFi 模块驱动头文件
  * @note    硬件 USART2: PA2(TX), PA3(RX), 115200bps
  *          使用 AT 指令集控制, 中断接收 + 环形缓冲区
  ******************************************************************************
  */

#ifndef __ESP8266_H
#define __ESP8266_H

#include "sys.h"
#include "delay.h"
#include <stdio.h>

/* ======================== USART2 引脚 ======================== */
#define ESP8266_USART           USART2
#define ESP8266_USART_RCC       RCC_APB1Periph_USART2
#define ESP8266_TX_PORT         GPIOA
#define ESP8266_TX_PIN          GPIO_Pin_2
#define ESP8266_RX_PORT         GPIOA
#define ESP8266_RX_PIN          GPIO_Pin_3
#define ESP8266_GPIO_RCC        RCC_APB2Periph_GPIOA

/* ======================== 通信参数 ======================== */
#define ESP8266_BAUD            115200
#define ESP8266_RX_BUF_SIZE     512

/* ======================== 默认服务器配置 ======================== */
#define ESP8266_DEFAULT_SERVER_IP   "192.168.1.100"
#define ESP8266_DEFAULT_SERVER_PORT 8080

/* ======================== AT 命令应答 ======================== */
#define AT_RESP_OK              "OK\r\n"
#define AT_RESP_ERROR           "ERROR\r\n"
#define AT_RESP_SEND_OK         "SEND OK\r\n"
#define AT_RESP_READY           "ready\r\n"
#define AT_RESP_LINKED          "Linked\r\n"
#define AT_RESP_UNLINK          "Unlink\r\n"

/* ======================== API ======================== */

void ESP8266_Init(void);
uint8_t ESP8266_ConnectWiFi(const char *ssid, const char *pwd);
uint8_t ESP8266_ConnectServer(const char *ip, uint16_t port);
uint8_t ESP8266_SendData(const char *data, uint16_t len);
void ESP8266_ProcessData(const char *prefix);

uint8_t ESP8266_TcpDataAvailable(void);

#endif /* __ESP8266_H */
