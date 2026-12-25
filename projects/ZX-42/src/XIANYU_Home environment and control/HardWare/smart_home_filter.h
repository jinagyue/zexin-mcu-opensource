#ifndef SMART_HOME_FILTER_H
#define SMART_HOME_FILTER_H

#include "main.h"

typedef struct
{
    float alpha;       /* 滤波系数 */
    float state;       /* 当前滤波输出 */
    uint8_t initialized; /* 是否已完成首次初始化 */
} low_pass_filter_t;

/* 初始化一阶低通滤波器 */
void low_pass_filter_init(low_pass_filter_t *filter, float alpha);
/* 输入一个新采样点并输出滤波结果 */
float low_pass_filter_apply(low_pass_filter_t *filter, float sample);

#endif /* SMART_HOME_FILTER_H */
