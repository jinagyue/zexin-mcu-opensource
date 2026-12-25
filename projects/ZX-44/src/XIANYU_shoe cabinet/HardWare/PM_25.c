/**
 * @file    PM_25.c
 * @brief   PM2.5粉尘传感器驱动（适配HAL DMA+IDLE裸机串口框架）
 *
 * 传感器协议：4字节帧
 *   Byte0: 0xA5 (帧头)
 *   Byte1: DataH (高7位有效)
 *   Byte2: DataL (低7位有效)
 *   Byte3: Checksum = (Byte0 + Byte1 + Byte2) & 0x7F
 *
 * 使用方式：
 *   在main.c串口3 IDLE中断接收完成后调用 PM25_Parse() 解析缓冲区数据
 */

#include "PM_25.h"

// 内部存储最近一次有效浓度值
static volatile float pm25_last_concentration = 0.0f;

/**
 * @brief  解析单帧PM2.5数据
 * @param  frame 4字节帧数据
 * @param  pConc 输出浓度指针
 * @retval 1=校验通过, 0=校验失败
 */
static uint8_t PM25_DecodeFrame(const uint8_t *frame, float *pConc)
{
    // 校验: (Byte0 + Byte1 + Byte2) & 0x7F == Byte3
    uint8_t checksum = (frame[0] + frame[1] + frame[2]) & 0x7F;

    if (checksum != frame[3])
        return 0; // 校验失败

    // 数据解析: 高7位 + 低7位
    uint8_t datah = frame[1] & 0x7F;
    uint8_t datal = frame[2] & 0x7F;
    uint16_t raw = ((uint16_t)datah << 7) | datal;

    // 应用标定系数得到浓度(ug/m3)
    *pConc = (float)raw * PM25_K_FACTOR;

    return 1;
}

/**
 * @brief  从DMA接收缓冲区中搜索并解析PM2.5帧
 *
 * 适配本工程裸机串口框架：
 *   Uart3.RxBuf 中可能包含多个帧或不完整帧，
 *   本函数遍历缓冲区查找所有以0xA5开头的4字节帧，
 *   取最后一个有效帧的浓度值作为输出。
 *
 * @param  buf   串口接收缓冲区
 * @param  len   接收数据长度
 * @param  pConc 输出浓度(ug/m3)
 * @retval 0=未解析到有效帧, 1=解析成功
 */
uint8_t PM25_Parse(const uint8_t *buf, uint16_t len, float *pConc)
{
    uint8_t found = 0;
    float conc = 0.0f;

    // 遍历缓冲区，查找帧头0xA5
    for (uint16_t i = 0; i + PM25_FRAME_LEN <= len; i++)
    {
        if (buf[i] == PM25_FRAME_HEAD)
        {
            if (PM25_DecodeFrame(&buf[i], &conc))
            {
                found = 1;
                // 继续搜索，取最后一个有效帧
                i += (PM25_FRAME_LEN - 1); // 跳过已解析的帧
            }
        }
    }

    if (found)
    {
        *pConc = conc;
        pm25_last_concentration = conc;
    }

    return found;
}

/**
 * @brief  逐字节喂入解析器（备用：适用于逐字节中断场景）
 * @param  parser 解析器实例
 * @param  byte   收到的字节
 * @param  pConc  输出浓度
 * @retval 0=帧未完成, 1=解析到有效帧
 */
uint8_t PM25_FeedByte(PM25_Parser_t *parser, uint8_t byte, float *pConc)
{
    switch (parser->state)
    {
    case 0: // 等待帧头
        if (byte == PM25_FRAME_HEAD)
        {
            parser->data[0] = byte;
            parser->index = 1;
            parser->state = 1;
        }
        break;

    case 1: // 接收数据字节
        parser->data[parser->index++] = byte;
        if (parser->index >= PM25_FRAME_LEN)
        {
            parser->state = 0; // 复位状态机

            float conc;
            if (PM25_DecodeFrame(parser->data, &conc))
            {
                *pConc = conc;
                pm25_last_concentration = conc;
                return 1;
            }
        }
        break;

    default:
        parser->state = 0;
        break;
    }

    return 0;
}

/**
 * @brief  获取最近一次有效浓度
 */
float PM25_GetConcentration(void)
{
    return pm25_last_concentration;
}
