#ifndef AGRICULTURE_FILTER_H
#define AGRICULTURE_FILTER_H

#include "main.h"

#define AGRICULTURE_AVG_FILTER_SIZE 5U

typedef struct
{
    float buffer[AGRICULTURE_AVG_FILTER_SIZE]; /* 固定窗口缓存，保存最近 5 次采样 */
    uint8_t index;                             /* 下一次写入的位置 */
    uint8_t count;                             /* 当前有效样本数量，未填满前小于窗口长度 */
} agriculture_filter_t;

void agriculture_filter_init(agriculture_filter_t *filter);
float agriculture_filter_apply(agriculture_filter_t *filter, float sample);

#endif /* AGRICULTURE_FILTER_H */
