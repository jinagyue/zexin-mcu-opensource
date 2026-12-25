#ifndef __RINGBUFFER_H
#define __RINGBUFFER_H

#include <stdint.h>
#include <string.h>

/* ================= 配置区域 ================= */
// 默认大小宏可以移除或保留作为参考，实际大小由 Init 函数决定
// #define RING_BUFFER_SIZE 4096
// #define RING_BUFFER_MASK (RING_BUFFER_SIZE - 1)

/* ================= 结构体定义 ================= */
typedef struct
{
    uint8_t *Buffer;              // 指向外部定义的数组
    uint32_t Size;                // 缓冲区大小 (必须是2的幂)
    uint32_t Mask;                // 掩码 (Size - 1)
    volatile uint32_t WriteIndex; // 写指针
    volatile uint32_t ReadIndex;  // 读指针
} RingBuffer_t;

/* ================= 函数声明 ================= */
void RingBuf_Init(RingBuffer_t *rb, uint8_t *buffer, uint32_t size);
uint32_t RingBuf_GetLen(RingBuffer_t *rb);
uint32_t RingBuf_GetRemain(RingBuffer_t *rb);
uint8_t RingBuf_IsEmpty(RingBuffer_t *rb);
uint8_t RingBuf_IsFull(RingBuffer_t *rb);
uint32_t RingBuf_Write(RingBuffer_t *rb, uint8_t *data, uint32_t length);
uint8_t RingBuf_Peek(RingBuffer_t *rb, uint32_t offset);
void RingBuf_Skip(RingBuffer_t *rb, uint32_t length);

uint16_t RingBuf_GetBracePacket(RingBuffer_t *rb, char *outBuf, uint16_t maxLen);

#endif
