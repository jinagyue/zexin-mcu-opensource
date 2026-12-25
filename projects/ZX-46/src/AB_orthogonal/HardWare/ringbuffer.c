
/*
 *                        _oo0oo_
 *                       o8888888o
 *                       88" . "88
 *                       (| -_- |)
 *                       0\  =  /0
 *                     ___/`---'\___
 *                   .' \\|     |// '.
 *                  / \\|||  :  |||// \
 *                 / _||||| -:- |||||- \
 *                |   | \\\  - /// |   |
 *                | \_|  ''\---/''  |_/ |
 *                \  .-\__  '-'  ___/-. /
 *              ___'. .'  /--.--\  `. .'___
 *           ."" '<  `.___\_<|>_/___.' >' "".
 *          | | :  `- \`.;`\ _ /`;.`/ - ` : | |
 *          \  \ `_.   \_ __\ /__ _/   .-` /  /
 *      =====`-.____`.___ \_____/___.-`___.-'=====
 *                        `=---='
 *
 *
 *      ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
 *
 *            佛祖保佑     永不宕机     永无BUG
 */

/*
 * @Author: 'Zexin MCU OpenSource' 'opensource@zexin-mcu-shop.cn'
 * @Date: 2025-09-28 16:47:07
 * @LastEditors: 'Zexin MCU OpenSource' 'opensource@zexin-mcu-shop.cn'
 * @LastEditTime: 2025-12-23 21:37:22
 * @FilePath:
 * @Description: 环形缓冲区
 *
 * Copyright (c) 2025 by Zexin MCU OpenSource, All Rights Reserved.
 */
#include "ringbuffer.h"

/**
 * @brief 初始化环形缓冲区
 * @param rb 缓冲区控制结构体指针
 * @param buffer 实际存储数据的数组指针
 * @param size 缓冲区大小 (必须是2的幂)
 */
void RingBuf_Init(RingBuffer_t *rb, uint8_t *buffer, uint32_t size)
{
    rb->Buffer = buffer;
    rb->Size = size;
    rb->Mask = size - 1;
    rb->WriteIndex = 0;
    rb->ReadIndex = 0;
    memset(rb->Buffer, 0, rb->Size);
}

/**
 * @brief 获取当前数据长度
 * @note 使用位运算代替取模，效率更高，且自动处理溢出回卷
 */
uint32_t RingBuf_GetLen(RingBuffer_t *rb)
{
    return (rb->WriteIndex - rb->ReadIndex) & rb->Mask;
}

/**
 * @brief 获取剩余空间
 */
uint32_t RingBuf_GetRemain(RingBuffer_t *rb)
{
    return rb->Size - RingBuf_GetLen(rb);
}

/**
 * @brief 判断缓冲区是否为空
 * @return 1:空 0:非空
 */
uint8_t RingBuf_IsEmpty(RingBuffer_t *rb)
{
    return (RingBuf_GetLen(rb) == 0U) ? 1U : 0U;
}

/**
 * @brief 判断缓冲区是否已满
 * @return 1:满 0:未满
 */
uint8_t RingBuf_IsFull(RingBuffer_t *rb)
{
    return (RingBuf_GetRemain(rb) == 0U) ? 1U : 0U;
}

/**
 * @brief 向缓冲区写入数据 (通常在 DMA 中断调用)
 */
uint32_t RingBuf_Write(RingBuffer_t *rb, uint8_t *data, uint32_t length)
{
    if (RingBuf_GetRemain(rb) < length)
    {
        return 0; // 空间不足，丢弃或返回错误
    }

    uint32_t writeIdx = rb->WriteIndex; // 保存当前写位置
    uint32_t nextWriteIdx = (writeIdx + length) & rb->Mask;

    // 判断是否需要分两段写入
    if (nextWriteIdx >= writeIdx)
    {
        // 情况1: 不需要回卷，直接拷贝
        memcpy(&rb->Buffer[writeIdx], data, length);
    }
    else
    {
        // 情况2: 需要回卷，分两段
        uint32_t firstPart = rb->Size - writeIdx;
        memcpy(&rb->Buffer[writeIdx], data, firstPart);
        memcpy(&rb->Buffer[0], data + firstPart, length - firstPart);
    }

    // 更新写指针 (原子操作由硬件保证32位写入，但在多核需注意)
    rb->WriteIndex = nextWriteIdx;
    return length;
}

/**
 * @brief 查看缓冲区中的某一个字节 (不删除数据)
 * @param offset 0表示ReadIndex位置，1表示ReadIndex+1...
 */
uint8_t RingBuf_Peek(RingBuffer_t *rb, uint32_t offset)
{
    // 自动处理回卷
    uint32_t index = (rb->ReadIndex + offset) & rb->Mask;
    return rb->Buffer[index];
}

/**
 * @brief 跳过指定长度的数据 (相当于逻辑上的“读出并删除”)
 */
void RingBuf_Skip(RingBuffer_t *rb, uint32_t length)
{
    rb->ReadIndex = (rb->ReadIndex + length) & rb->Mask;
}

/**
 * @brief 从环形缓冲区提取 [...]格式的包
 * @param rb 环形缓冲区指针
 * @param outBuf 输出缓冲区 (用于存放提取出的字符串)
 * @param maxLen 输出缓冲区的最大容量
 * @return 0:未获取到完整包; >0:提取到的数据长度(包含[])
 */
uint16_t RingBuf_GetBracePacket(RingBuffer_t *rb, char *outBuf, uint16_t maxLen)
{
    // 1. 缓冲区为空直接返回
    if (RingBuf_GetLen(rb) == 0)
        return 0;

    // 2. 寻找包头 '{'
    // 如果当前第一个字符不是 '{'，就一直丢弃，直到找到 '{' 或缓冲区取空
    while (RingBuf_GetLen(rb) > 0)
    {
        if (RingBuf_Peek(rb, 0) == '[')
        {
            break; // 找到了包头
        }
        RingBuf_Skip(rb, 1); // 丢弃无效字节
    }

    // 再次检查长度，可能丢弃完没数据了
    if (RingBuf_GetLen(rb) == 0)
        return 0;

    // 3. 寻找包尾 '}'
    // 从包头位置开始向后搜索
    uint32_t len = RingBuf_GetLen(rb);
    uint32_t packetLen = 0;

    for (uint32_t i = 1; i < len; i++) // 从1开始，因为0肯定是'{'
    {
        if (RingBuf_Peek(rb, i) == ']')
        {
            packetLen = i + 1; // 找到了，计算包的总长度 (索引+1)
            break;
        }
    }

    // 如果没找到 '}'，说明包还没收完，直接返回等待下一次
    if (packetLen == 0)
        return 0;

    // 4. 安全检查：防止输出缓冲区溢出
    // 如果包长度超过用户提供的 buffer，截断处理（防止程序崩溃）
    uint32_t copyLen = packetLen;
    if (copyLen >= maxLen)
    {
        copyLen = maxLen - 1; // 留一个位置给 '\0'
    }

    // 5. 提取数据到线性缓冲区
    for (uint32_t i = 0; i < copyLen; i++)
    {
        outBuf[i] = (char)RingBuf_Peek(rb, i);
    }
    outBuf[copyLen] = '\0'; // 加上字符串结束符，变成标准C字符串

    // 6. 关键步骤：从环形缓冲区移除这部分数据
    RingBuf_Skip(rb, packetLen);

    return (uint16_t)copyLen;
}
