
#include "My_RTC.h"
#include <stdio.h>
#include <string.h>

/* ==================== 宏定义 ==================== */
// BKP_DR1 中存储的标志值，表示 RTC 已经初始化过
#define RTC_INIT_FLAG 0x5A5A

/* ==================== 全局变量 ==================== */
// 当前 RTC 时间（由秒中断或轮询更新）
RTC_TimeTypeDef g_rtc_time = {0};
RTC_DateTypeDef g_rtc_date = {0};

/* ==================== 内部函数 ==================== */

/**
 * @brief  计算星期几（基姆拉尔森公式）
 * @param  year  完整年份 (如2026)
 * @param  month 月份 1~12
 * @param  day   日期 1~31
 * @retval 星期几: 1=Mon ... 7=Sun
 */
static uint8_t CalcWeekDay(uint16_t year, uint8_t month, uint8_t day)
{
  if (month <= 2)
  {
    month += 12;
    year--;
  }
  uint16_t c = year / 100;
  uint16_t y = year % 100;
  uint16_t w = (c / 4) - 2 * c + y + (y / 4) + (13 * (month + 1) / 5) + day - 1;
  w = ((w % 7) + 7) % 7;   // 0=Sun, 1=Mon ... 6=Sat
  return (w == 0) ? 7 : w; // 转换为 1=Mon ... 7=Sun
}

/* ==================== 初始化 ==================== */

/**
 * @brief  RTC 自定义初始化
 *         - 检查 BKP 寄存器判断 RTC 是否已经配置过
 *         - 首次上电设置默认时间并写入标志
 *         - 非首次上电保留 RTC 计数值(掉电保持)
 *         - 开启秒中断用于更新时间
 */
void MyRTC_Init(void)
{
  /* 读取 BKP 标志 */
  uint32_t initFlag = HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR1);

  if (initFlag != RTC_INIT_FLAG)
  {
    /* ===== 首次上电：设置默认日期和时间 ===== */
    RTC_TimeTypeDef sTime = {0};
    RTC_DateTypeDef sDate = {0};

    sTime.Hours = 13;
    sTime.Minutes = 52;
    sTime.Seconds = 0;
    if (HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN) != HAL_OK)
    {
      Error_Handler();
    }

    sDate.Year = 26; // 2026
    sDate.Month = RTC_MONTH_MARCH;
    sDate.Date = 6;
    sDate.WeekDay = RTC_WEEKDAY_FRIDAY;
    if (HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BIN) != HAL_OK)
    {
      Error_Handler();
    }

    /* 写入标志，下次复位不再重新设置时间 */
    HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR1, RTC_INIT_FLAG);
  }

  /* 开启 RTC 秒中断（每秒触发一次） */
  if (HAL_RTCEx_SetSecond_IT(&hrtc) != HAL_OK)
  {
    Error_Handler();
  }

  /* 读取一次当前时间 */
  MyRTC_GetTime(&g_rtc_time);
  MyRTC_GetDate(&g_rtc_date);
}

/* ==================== 时间设置 ==================== */

/**
 * @brief  设置 RTC 时间（时分秒）
 * @param  hour   时 (0~23)
 * @param  min    分 (0~59)
 * @param  sec    秒 (0~59)
 */
void MyRTC_SetTime(uint8_t hour, uint8_t min, uint8_t sec)
{
  RTC_TimeTypeDef sTime = {0};
  sTime.Hours = hour;
  sTime.Minutes = min;
  sTime.Seconds = sec;

  if (HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
 * @brief  设置 RTC 日期（年月日，自动计算星期）
 * @param  year   年 (0~99, 表示 2000~2099)
 * @param  month  月 (1~12)
 * @param  date   日 (1~31)
 */
void MyRTC_SetDate(uint8_t year, uint8_t month, uint8_t date)
{
  RTC_DateTypeDef sDate = {0};
  sDate.Year = year;
  sDate.Month = month;
  sDate.Date = date;
  sDate.WeekDay = CalcWeekDay(2000 + year, month, date);

  if (HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BIN) != HAL_OK)
  {
    Error_Handler();
  }
}

/* ==================== 时间获取 ==================== */

/**
 * @brief  获取当前 RTC 时间
 * @param  pTime  输出时间结构体指针
 */
void MyRTC_GetTime(RTC_TimeTypeDef *pTime)
{
  HAL_RTC_GetTime(&hrtc, pTime, RTC_FORMAT_BIN);
}

/**
 * @brief  获取当前 RTC 日期
 * @param  pDate  输出日期结构体指针
 * @note   STM32F1 HAL 要求在 GetTime 之后调用 GetDate 以解锁日期寄存器
 */
void MyRTC_GetDate(RTC_DateTypeDef *pDate)
{
  HAL_RTC_GetDate(&hrtc, pDate, RTC_FORMAT_BIN);
}

/**
 * @brief  获取格式化的时间字符串 "HH:MM:SS"
 * @param  buf    输出缓冲区（至少9字节）
 * @param  size   缓冲区大小
 */
void MyRTC_GetTimeStr(char *buf, uint16_t size)
{
  RTC_TimeTypeDef sTime = {0};
  HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
  // 必须读取 Date 以解锁影子寄存器
  RTC_DateTypeDef sDate = {0};
  HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);
  snprintf(buf, size, "%02d:%02d:%02d", sTime.Hours, sTime.Minutes, sTime.Seconds);
}

/**
 * @brief  获取格式化的日期字符串 "YYYY-MM-DD"
 * @param  buf    输出缓冲区（至少11字节）
 * @param  size   缓冲区大小
 */
void MyRTC_GetDateStr(char *buf, uint16_t size)
{
  RTC_TimeTypeDef sTime = {0};
  HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
  RTC_DateTypeDef sDate = {0};
  HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);
  snprintf(buf, size, "20%02d-%02d-%02d", sDate.Year, sDate.Month, sDate.Date);
}

void MyRTC_GetDateTime(RTC_DateTypeDef *pDate, RTC_TimeTypeDef *pTime)
{
  RTC_DateTypeDef dummyDate = {0};

  if (pTime != NULL)
  {
    HAL_RTC_GetTime(&hrtc, pTime, RTC_FORMAT_BIN);
  }

  if (pDate != NULL)
  {
    HAL_RTC_GetDate(&hrtc, pDate, RTC_FORMAT_BIN);
  }
  else
  {
    HAL_RTC_GetDate(&hrtc, &dummyDate, RTC_FORMAT_BIN);
  }
}

void MyRTC_SetDateTime(uint16_t year, uint8_t month, uint8_t date, uint8_t hour, uint8_t min, uint8_t sec)
{
  MyRTC_SetDate((uint8_t)((year > 2000U) ? (year - 2000U) : year), month, date);
  MyRTC_SetTime(hour, min, sec);
}

void MyRTC_FormatDateTime(char *buf, uint16_t size)
{
  RTC_TimeTypeDef sTime = {0};
  RTC_DateTypeDef sDate = {0};

  MyRTC_GetDateTime(&sDate, &sTime);
  snprintf(buf, size, "20%02d-%02d-%02d %02d:%02d:%02d",
           sDate.Year, sDate.Month, sDate.Date,
           sTime.Hours, sTime.Minutes, sTime.Seconds);
}

uint32_t MyRTC_GetDateKey(void)
{
  RTC_TimeTypeDef sTime = {0};
  RTC_DateTypeDef sDate = {0};

  MyRTC_GetDateTime(&sDate, &sTime);
  (void)sTime;
  return ((uint32_t)sDate.Year * 10000UL) + ((uint32_t)sDate.Month * 100UL) + sDate.Date;
}

/* ==================== 秒中断回调 ==================== */

/**
 * @brief  RTC 秒中断回调函数（每秒自动调用一次）
 *         更新全局时间变量，可在此添加定时任务调度
 * @param  hrtc  RTC 句柄
 */
void HAL_RTCEx_RTCEventCallback(RTC_HandleTypeDef *hrtc)
{
  /* 更新全局时间 */
  HAL_RTC_GetTime(hrtc, &g_rtc_time, RTC_FORMAT_BIN);
  HAL_RTC_GetDate(hrtc, &g_rtc_date, RTC_FORMAT_BIN);
}
