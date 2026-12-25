#ifndef __SERIAL_H
#define __SERIAL_H

#include "main.h"
#include "usart.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

/* ========================================================== */
/* 核心配置开关                                              */
/* ========================================================== */

/**
 * @brief  模式选择
 * 1: FreeRTOS高效模式 (DMA循环 + RingBuffer + 信号量 + 互斥锁)
 * 注意：此模式下直接使用 RingBuffer 内部存储，不分配额外 RxBuf
 * 0: 裸机通用模式     (DMA单次 + 线性缓冲 + 标志位)
 */
#define SERIAL_USE_FREERTOS 0

// 通用RX缓冲区大小（兼容旧代码）
#define RX_MAXLEN RX_MAXLEN_UART2

/* 串口通道使能开关 (1:开启, 0:关闭) */
#define ENABLE_UART1 1
#define ENABLE_UART2 0
#define ENABLE_UART3 0
#define ENABLE_UART4 0

/* ========================================================== */

/* 模式相关依赖 */
#if SERIAL_USE_FREERTOS
#include "cmsis_os.h"
#include "FreeRTOS.h"
#include "ringbuffer.h" // RTOS模式下必须包含，且 RingBuffer_t 需包含 Buffer[SIZE]

// RTOS模式下的缓冲区大小定义
#define RX_MAXLEN_UART1 2048
#define RX_MAXLEN_UART2 4096
#define RX_MAXLEN_UART3 1024
#define RX_MAXLEN_UART4 1024

#else
// 裸机模式下的缓冲区大小定义
#define RX_MAXLEN_UART1 512
#define RX_MAXLEN_UART2 512
#define RX_MAXLEN_UART3 2048
#define RX_MAXLEN_UART4 512
#endif

/* ================= 结构体定义 ================= */
typedef struct
{
#if SERIAL_USE_FREERTOS
      // --- RTOS 模式专用 ---
      // 直接使用 RingBuffer 内部存储，无需外部 RxBuf 指针
      RingBuffer_t RingBuf;
      osSemaphoreId_t RxSem; // 接收通知信号量
#else
      // --- 裸机 模式专用 ---
      uint8_t *RxBuf;          // 接收缓存指针
      uint16_t RxBufSize;      // 接收缓存大小
      volatile uint16_t RxLen; // 本次接收长度
      volatile uint8_t RxFlag; // 接收完成标志
#endif
} Uart_Tpye_t;

/* ================= 外部变量声明 ================= */
#if ENABLE_UART1
extern Uart_Tpye_t Uart1;
#endif
#if ENABLE_UART2
extern Uart_Tpye_t Uart2;
#endif
#if ENABLE_UART3
extern Uart_Tpye_t Uart3;
#endif
#if ENABLE_UART4
extern Uart_Tpye_t Uart4;
#endif

/* ================= 函数声明 ================= */
void Serial_Init(void);

// 核心中断回调
void UART_IDLECallBack(UART_HandleTypeDef *huart);
void Serial_Rx_Callback_Handler(UART_HandleTypeDef *huart);

#define USER_MAIN_DEBUG
#ifdef USER_MAIN_DEBUG
#define user_main_printf(format, ...) Serial_Printf_huart1(format "\r\n", ##__VA_ARGS__)
#define user_main_info(format, ...) Serial_Printf_huart1("[\tmain]info:" format "\r\n", ##__VA_ARGS__)
#define user_main_debug(format, ...) Serial_Printf_huart1("[\tmain]debug:" format "\r\n", ##__VA_ARGS__)
#define user_main_error(format, ...) Serial_Printf_huart1("[\tmain]error:" format "\r\n", ##__VA_ARGS__)
#else
#define user_main_printf(format, ...)
#define user_main_info(format, ...)
#define user_main_debug(format, ...)
#define user_main_error(format, ...)
#endif

// --- 串口1 发送函数 ---
#if ENABLE_UART1
void Serial_SendByte_huart1(uint8_t Byte);
void Serial_SendString_huart1(char *String);
void Serial_Printf_huart1(char *format, ...);
#endif

// --- 串口2 发送函数 ---
#if ENABLE_UART2
void Serial_SendByte_huart2(uint8_t Byte);
void Serial_SendString_huart2(char *String);
void Serial_Printf_huart2(char *format, ...);
#endif

// --- 串口3 发送函数 ---
#if ENABLE_UART3
void Serial_SendByte_huart3(uint8_t Byte);
void Serial_SendString_huart3(char *String);
void Serial_Printf_huart3(char *format, ...);
#endif

// --- 串口4 发送函数 ---
#if ENABLE_UART4
void Serial_SendByte_huart4(uint8_t Byte);
void Serial_SendString_huart4(char *String);
void Serial_Printf_huart4(char *format, ...);
#endif

// 清除串口接收缓冲区
void Serial_BUF_Clear(char *buf, uint16_t len);

#endif
