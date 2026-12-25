#include "smart_home_filter.h"

void low_pass_filter_init(low_pass_filter_t *filter, float alpha)
{
    if (filter == NULL)
    {
        return;
    }

    if (alpha < 0.0f)
    {
        alpha = 0.0f;
    }
    else if (alpha > 1.0f)
    {
        alpha = 1.0f;
    }

    /* 记录滤波参数，并清空历史状态 */
    filter->alpha = alpha;
    filter->state = 0.0f;
    filter->initialized = 0U;
}

float low_pass_filter_apply(low_pass_filter_t *filter, float sample)
{
    /* 一阶指数平滑：
     * y[n] = y[n-1] + alpha * (x[n] - y[n-1])
     * 适合在 Cortex-M3 上以较低开销抑制模拟量抖动。 */
    if (filter == NULL)
    {
        return sample;
    }

    if (filter->initialized == 0U)
    {
        /* 首次采样直接作为初始状态，避免开机阶段突变 */
        filter->state = sample;
        filter->initialized = 1U;
        return sample;
    }

    /* 将新采样融合进历史状态，得到平滑后的结果 */
    filter->state += filter->alpha * (sample - filter->state);
    return filter->state;
}
