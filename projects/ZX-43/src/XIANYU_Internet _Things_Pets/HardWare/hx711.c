#include "hx711.h"

/**
 * @brief  读取HX711原始ADC数据
 * @param  无
 * @retval 转换后的24位无符号数据
 */
uint32_t HX711_GetData(void)
{
    uint32_t count = 0;
    uint8_t i;

    HX711_SCK_L;
    Delay_us(1);

    // 等待DT引脚变为低电平（数据就绪），带超时保护防止传感器断线死机
    {
        uint32_t timeout = 0;
        while (HX711_DT_READ)
        {
            if (++timeout > 1000000) // 超时约1秒
                return 0;
        }
    }

    for (i = 0; i < 24; i++)
    {
        HX711_SCK_H;
        Delay_us(1);

        count = count << 1;

        HX711_SCK_L;
        Delay_us(1);

        if (HX711_DT_READ)
        {
            count++;
        }
    }

    // 第25个脉冲，用于配置下一次转换：通道A，增益128
    HX711_SCK_H;
    Delay_us(1);

    // 最高位取反，将有符号补码平移为无符号纯正数
    count = count ^ 0x800000;

    HX711_SCK_L;
    Delay_us(1);

    return count;
}
