#ifndef __SERIAL_H
#define __SERIAL_H

#include "main.h"
#include <stdio.h>
#define  RX_MAXLEN  1024  //最大接收数据长度


typedef struct{
      uint8_t  RxBuf[RX_MAXLEN];//接收缓存
      uint16_t RxCnt;						//接收数据计数
      uint16_t RxLen;						//接收数据长度
      uint8_t RxStart;					//开始接收标志
      uint8_t RxFlag;						//一帧数据接收完成标志
}Uart_Tpye_t;
 


extern Uart_Tpye_t Uart1;

#define USER_MAIN_DEBUG
#ifdef USER_MAIN_DEBUG
#define user_main_printf(format, ...) Serial_Printf_huart1( format "\r\n", ##__VA_ARGS__)
#define user_main_info(format, ...) Serial_Printf_huart1("[\tmain]info:" format "\r\n", ##__VA_ARGS__)
#define user_main_debug(format, ...) Serial_Printf_huart1("[\tmain]debug:" format "\r\n", ##__VA_ARGS__)
#define user_main_error(format, ...) Serial_Printf_huart1("[\tmain]error:" format "\r\n",##__VA_ARGS__)
#else
#define user_main_printf(format, ...)
#define user_main_info(format, ...)
#define user_main_debug(format, ...)
#define user_main_error(format, ...)
#endif

void Serial_SendByte_huart1(uint8_t Byte);
void Serial_SendArray_huart1(uint8_t *Array, uint16_t Length);
void Serial_SendString_huart1(char *String);
void Serial_SendNumber_huart1(uint32_t Number, uint8_t Length);
void Serial_Printf_huart1(char *format, ...);
void Serial_Printf_huart2(char *format, ...);
void Serial_Printf_huart3(const char *format, ...);
void Serial_Printf_huart4(char *format, ...);
void Serial_BUF_Clear(char* str,uint32_t len);
void bubble_sort(int arr[], int len);
void bubble_sort_float(float arr[], int len);
void UART_IDLECallBack(UART_HandleTypeDef *huart);

#endif
