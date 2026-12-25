#include "agriculture_filter.h"                  /* 算术平均滤波器接口 */

void agriculture_filter_init(agriculture_filter_t *filter)
{
    uint8_t i;                                    /* 滤波窗口清零循环索引 */

    if (filter == NULL)                          /* 防止空指针访问 */
    {
        return;                                  /* 参数非法时直接退出 */
    }

    for (i = 0U; i < AGRICULTURE_AVG_FILTER_SIZE; ++i)
    {
        filter->buffer[i] = 0.0f;                /* 清空每个历史采样槽 */
    }
    filter->index = 0U;                          /* 下一次从 0 号槽开始写入 */
    filter->count = 0U;                          /* 初始没有有效样本 */
}

float agriculture_filter_apply(agriculture_filter_t *filter, float sample)
{
    float sum = 0.0f;                             /* 保存窗口内样本总和 */
    uint8_t i;                                    /* 求和循环索引 */

    if (filter == NULL)                          /* 未传入滤波器实例 */
    {
        return sample;                           /* 直接返回原始采样值 */
    }

    filter->buffer[filter->index] = sample;      /* 将最新样本写入当前窗口位置 */
    filter->index = (uint8_t)((filter->index + 1U) % AGRICULTURE_AVG_FILTER_SIZE); /* 环形移动写指针 */
    if (filter->count < AGRICULTURE_AVG_FILTER_SIZE)
    {
        filter->count++;                         /* 窗口未填满时逐步增加有效样本数 */
    }

    for (i = 0U; i < filter->count; ++i)
    {
        sum += filter->buffer[i];                /* 累加窗口内所有有效样本 */
    }

    return sum / (float)filter->count;           /* 返回算术平均值，实现降噪 */
}
