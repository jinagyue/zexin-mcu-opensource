#ifndef AGRICULTURE_FILTER_H                   /* 头文件宏保护 */
#define AGRICULTURE_FILTER_H

#include "main.h"                              /* 提供 uint8_t 等基础类型 */

typedef struct                                 /* 一阶低通滤波器实例 */
{
    float alpha;                               /* 滤波系数，0~1，越小越平滑 */
    float state;                               /* 当前滤波状态 */
    uint8_t initialized;                       /* 是否已经接收过首个样本 */
} agriculture_filter_t;

void agriculture_filter_init(agriculture_filter_t *filter, float alpha); /* 初始化滤波器 */
float agriculture_filter_apply(agriculture_filter_t *filter, float sample); /* 输入样本并返回滤波值 */

#endif /* AGRICULTURE_FILTER_H */
