#include "hx711.h"

// 下面这些静态变量构成 HX711 的“软件状态机”：
// 1. g_hx711_filtered_raw 保存滤波后的原始 ADC 值
// 2. g_hx711_offset 保存去皮基准
// 3. g_hx711_scale / g_hx711_direction 控制重量换算关系
// 4. g_hx711_last_tick / g_hx711_sample_period_ms 控制采样节奏
static uint8_t g_hx711_filter_ready = 0U;
static int32_t g_hx711_filtered_raw = 0;
static int32_t g_hx711_offset = 0;
static float g_hx711_scale = HX711_DEFAULT_SCALE;
static float g_hx711_direction = HX711_DEFAULT_DIRECTION;
static uint32_t g_hx711_sample_period_ms = HX711_DEFAULT_SAMPLE_PERIOD_MS;
static uint32_t g_hx711_last_tick = 0U;

/**
 * @brief  将滤波后的原始 ADC 值转换为实际重量
 * @param  raw_value HX711 原始 ADC 值
 * @retval 单位为克（g）
 */
static float HX711_ConvertRawToWeight(int32_t raw_value)
{
    float delta = 0.0f;

#if (HX711_ENABLE_TARE != 0U)
    // 启用去皮功能时，先扣除空载基准 offset。
    delta = (float)(raw_value - g_hx711_offset) * g_hx711_direction;
#else
    // 禁用去皮功能时，直接将当前原始值参与重量换算。
    delta = (float)raw_value * g_hx711_direction;
#endif

    float weight = delta / g_hx711_scale;

    if (weight < 0.0f)
    {
        weight = 0.0f;
    }

    return weight;
}

/**
 * @brief  读取HX711原始ADC数据
 * @param  无
 * @retval 转换后的32位有符号数据 (注意返回值改为了 int32_t)
 */
int32_t HX711_GetData(void)
{
    int32_t count = 0; // 必须使用有符号整型
    uint8_t i;

    HX711_SCK_L;
    Delay_us(1);

    // 等待DT引脚变为低电平（数据就绪），带超时保护防止传感器断线死机
    uint32_t timeout = 0;
    while (HX711_DT_READ)
    {
        if (++timeout > 1000000) // 超时约1秒
            return 0;
    }

    for (i = 0; i < 24; i++)
    {
        HX711_SCK_H;
        Delay_us(1);

        count = count << 1;

        // 【修改1：时序调整】在SCK为高电平时读取DT引脚的数据，此时数据最稳定
        if (HX711_DT_READ)
        {
            count++;
        }

        HX711_SCK_L;
        Delay_us(1);
    }

    // 第25个脉冲，用于配置下一次转换：通道A，增益128
    HX711_SCK_H;
    Delay_us(1);
    HX711_SCK_L;
    Delay_us(1);

    // 【修改2：标准符号位扩展】
    // HX711输出的是24位补码。如果第24位是1（负数），需要把32位变量的高8位也全部补为1
    if (count & 0x800000)
    {
        count |= 0xFF000000;
    }

    return count;
}

void HX711_Init(void)
{
    // 只复位软件层状态，不重新配置底层 GPIO，方便和 CubeMX 工程解耦。
    g_hx711_filter_ready = 0U;
    g_hx711_filtered_raw = 0;
    g_hx711_offset = 0;
    g_hx711_scale = HX711_DEFAULT_SCALE;
    g_hx711_direction = HX711_DEFAULT_DIRECTION;
    g_hx711_sample_period_ms = HX711_DEFAULT_SAMPLE_PERIOD_MS;
    g_hx711_last_tick = 0U;
}

void HX711_Process(void)
{
    uint32_t now = HAL_GetTick();
    int32_t raw_value = 0;

    // 未到采样时间时直接返回，避免主循环频繁重复读取 HX711。
    if ((g_hx711_last_tick != 0U) && ((now - g_hx711_last_tick) < g_hx711_sample_period_ms))
    {
        return;
    }

    g_hx711_last_tick = now;
    raw_value = HX711_GetData();

    if (g_hx711_filter_ready == 0U)
    {
        // 第一次读取直接作为滤波初值，避免从 0 开始拉低初始显示。
        g_hx711_filtered_raw = raw_value;
        g_hx711_filter_ready = 1U;
    }
    else
    {
        // 使用一阶滞后滤波抑制称重抖动，整个过程保持有符号运算。
        g_hx711_filtered_raw = ((g_hx711_filtered_raw * 7) + raw_value) / 8;
    }
}

void HX711_Tare(void)
{
#if (HX711_ENABLE_TARE != 0U)
    int64_t sum = 0;
    uint8_t valid_count = 0U;

    // 去皮时对多次采样求平均，降低单次抖动带来的基准偏差。
    for (uint8_t i = 0; i < HX711_DEFAULT_TARE_SAMPLE_COUNT; i++)
    {
        sum += HX711_GetData();
        valid_count++;
        HAL_Delay(20U);
    }

    if (valid_count != 0U)
    {
        g_hx711_offset = (int32_t)(sum / valid_count);
    }
    else
    {
        g_hx711_offset = 0;
    }
#else
    // 禁用去皮时保持 offset 为 0，函数保留为空操作，
    // 这样应用层仍可继续调用 HX711_Tare() 而无需改代码。
    g_hx711_offset = 0;
#endif
}

void HX711_SetScale(float scale)
{
    // 比例系数必须为正值，否则会导致重量换算失真。
    if (scale > 0.0f)
    {
        g_hx711_scale = scale;
    }
}

void HX711_SetDirection(float direction)
{
    // 方向不能为 0，否则会把所有重量都变成 0。
    if (direction != 0.0f)
    {
        g_hx711_direction = direction;
    }
}

void HX711_SetSamplePeriod(uint32_t sample_period_ms)
{
    // 采样周期为 0 没有意义，因此直接忽略非法输入。
    if (sample_period_ms != 0U)
    {
        g_hx711_sample_period_ms = sample_period_ms;
    }
}

float HX711_GetWeight(void)
{
    return HX711_ConvertRawToWeight(g_hx711_filtered_raw);
}

int32_t HX711_GetRawFiltered(void)
{
    return g_hx711_filtered_raw;
}

int32_t HX711_GetOffset(void)
{
    return g_hx711_offset;
}
