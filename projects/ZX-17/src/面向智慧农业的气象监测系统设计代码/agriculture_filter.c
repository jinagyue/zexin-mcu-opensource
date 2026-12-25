#include "agriculture_filter.h"                       /* 一阶低通滤波器接口 */

void agriculture_filter_init(agriculture_filter_t *filter, float alpha) /* 初始化滤波器参数 */
{
    if (filter == NULL)                               /* 空指针保护 */
    {
        return;
    }

    if (alpha < 0.0f)                                 /* alpha 小于 0 不合法 */
    {
        alpha = 0.0f;                                 /* 限制到最小值 */
    }
    else if (alpha > 1.0f)                            /* alpha 大于 1 不合法 */
    {
        alpha = 1.0f;                                 /* 限制到最大值 */
    }

    filter->alpha = alpha;                            /* 保存滤波系数 */
    filter->state = 0.0f;                             /* 初始滤波状态清零 */
    filter->initialized = 0U;                         /* 标记还没有接收过首个样本 */
}

float agriculture_filter_apply(agriculture_filter_t *filter, float sample) /* 输入一个新样本并返回滤波结果 */
{
    if (filter == NULL)                               /* 无滤波器时直接返回原始样本 */
    {
        return sample;
    }

    if (filter->initialized == 0U)                    /* 第一次采样不做平滑，避免从 0 慢慢爬升 */
    {
        filter->state = sample;                       /* 用首个样本作为初始状态 */
        filter->initialized = 1U;                     /* 标记滤波器已初始化 */
        return sample;                                /* 返回首个样本 */
    }

    filter->state += filter->alpha * (sample - filter->state); /* 一阶低通公式：state = state + alpha*(sample-state) */
    return filter->state;                             /* 返回平滑后的值 */
}
