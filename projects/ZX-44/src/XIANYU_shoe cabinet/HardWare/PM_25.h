#ifndef __PM_25_H
#define __PM_25_H

#include "main.h"
#include <stdint.h>

// ===== PM2.5粉尘传感器驱动 =====
// 协议：4字节帧 [0xA5] [DataH] [DataL] [Checksum]
// 校验：(Byte0 + Byte1 + Byte2) & 0x7F == Byte3
// 数据：raw = (DataH & 0x7F) << 7 | (DataL & 0x7F)
// 浓度：concentration = raw * K_FACTOR (ug/m3)

// 标定系数（根据传感器手册调整）
#define PM25_K_FACTOR 1.0f

// 帧长度
#define PM25_FRAME_LEN 4

// 帧头特征字节
#define PM25_FRAME_HEAD 0xA5

/**
 * @brief PM2.5传感器解析器状态机
 */
typedef struct
{
    uint8_t state;                // 状态机: 0=等待帧头, 1=接收数据
    uint8_t index;                // 当前接收字节索引
    uint8_t data[PM25_FRAME_LEN]; // 帧缓冲区
} PM25_Parser_t;

/**
 * @brief  从串口接收缓冲区解析PM2.5数据
 * @param  buf   串口接收缓冲区指针
 * @param  len   接收数据长度
 * @param  pConc 输出：粉尘浓度(ug/m3)，解析成功时更新
 * @retval 0=未解析到有效帧, 1=解析成功
 */
uint8_t PM25_Parse(const uint8_t *buf, uint16_t len, float *pConc);

/**
 * @brief  逐字节喂入解析器（适用于逐字节中断接收场景）
 * @param  parser 解析器实例指针
 * @param  byte   收到的字节
 * @param  pConc  输出：粉尘浓度(ug/m3)，解析成功时更新
 * @retval 0=帧未完成, 1=解析到一帧有效数据
 */
uint8_t PM25_FeedByte(PM25_Parser_t *parser, uint8_t byte, float *pConc);

/**
 * @brief  获取最近一次有效的PM2.5浓度值
 * @retval 浓度(ug/m3)
 */
float PM25_GetConcentration(void);

#endif /* __PM_25_H */
