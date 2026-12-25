#ifndef INC_MY_RTC_H_
#define INC_MY_RTC_H_

#include "rtc.h"
#include "main.h"
#include <stdio.h>

/* ==================== 全局变量声明 ==================== */
extern RTC_TimeTypeDef g_rtc_time; // 当前时间（秒中断自动更新）
extern RTC_DateTypeDef g_rtc_date; // 当前日期（秒中断自动更新）

/* ==================== 函数声明 ==================== */

/**
 * @brief  RTC 自定义初始化（BKP掉电保持 + 秒中断）
 *         在 MX_RTC_Init() 之后调用
 */
void MyRTC_Init(void);

/**
 * @brief  设置 RTC 时间
 * @param  hour  时 (0~23)
 * @param  min   分 (0~59)
 * @param  sec   秒 (0~59)
 */
void MyRTC_SetTime(uint8_t hour, uint8_t min, uint8_t sec);

/**
 * @brief  设置 RTC 日期（自动计算星期）
 * @param  year   年 (0~99, 表示 2000~2099)
 * @param  month  月 (1~12)
 * @param  date   日 (1~31)
 */
void MyRTC_SetDate(uint8_t year, uint8_t month, uint8_t date);

/**
 * @brief  获取当前 RTC 时间
 * @param  pTime  输出时间结构体指针
 */
void MyRTC_GetTime(RTC_TimeTypeDef *pTime);

/**
 * @brief  获取当前 RTC 日期
 * @param  pDate  输出日期结构体指针
 */
void MyRTC_GetDate(RTC_DateTypeDef *pDate);

/**
 * @brief  获取格式化时间字符串 "HH:MM:SS"
 */
void MyRTC_GetTimeStr(char *buf, uint16_t size);

/**
 * @brief  获取格式化日期字符串 "YYYY-MM-DD"
 */
void MyRTC_GetDateStr(char *buf, uint16_t size);

/**
 * @brief  获取当前时间和日期
 */
void MyRTC_GetDateTime(RTC_DateTypeDef *pDate, RTC_TimeTypeDef *pTime);

/**
 * @brief  设置完整日期时间
 */
void MyRTC_SetDateTime(uint16_t year, uint8_t month, uint8_t date, uint8_t hour, uint8_t min, uint8_t sec);

/**
 * @brief  获取格式化日期时间字符串 "YYYY-MM-DD HH:MM:SS"
 */
void MyRTC_FormatDateTime(char *buf, uint16_t size);

/**
 * @brief  获取日期键值 YYYYMMDD
 */
uint32_t MyRTC_GetDateKey(void);

#endif /* INC_MY_RTC_H_ */
