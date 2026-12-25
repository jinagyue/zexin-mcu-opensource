#ifndef __MQ136_H
#define __MQ136_H

#include <stdint.h>

/* -------------------- 硬件与系统配置 -------------------- */
// 请根据实际使用的MCU修改此处配置（默认适配 STM32 的 3.3V, 12位ADC）
#define MQ136_VREF 3.3f       // 系统参考电压 (V)
#define MQ136_ADC_RES 4095.0f // ADC最大量程 (12-bit)

/* -------------------- 传感器参数与系数 -------------------- */
// 负载电阻值 RL (KΩ) - 注意：请根据你实际传感器模块背后的电阻丝印修改！
// 常见的有 1K(102), 10K(103), 47K(473)。库中默认常取 10.0f
#define MQ136_RL 10.0f

// 洁净空气中的 Rs/Ro 比值 (基于库代码 RatioMQ136CleanAir = 3.6)
#define MQ136_RATIO_CLEAN_AIR 3.6f

// 默认的 Ro 值 (需在洁净空气中通过校准函数获取并替换此值)
#define MQ136_RO_DEFAULT 10.0f

// 指数回归算法参数 (针对 H2S 硫化氢气体)
// 公式: PPM = a * (Rs/Ro)^b
#define MQ136_A 36.737f
#define MQ136_B -3.536f

/*
 附其它气体的参考参数 (来自库注释) :
 GAS      | a      | b
 H2S      | 36.737 | -3.536
 NH4      | 98.551 | -2.475
 CO       | 503.34 | -3.774
*/

/* -------------------- 结构体定义 -------------------- */
// 用于存储传感器计算结果的结构体
typedef struct
{
    float voltage; // 传感器两端电压 (V)
    float rs;      // 当前环境下的传感器电阻 Rs (KΩ)
    float ratio;   // Rs/Ro 比例
    float ppm;     // 计算得出的 H2S 浓度 (PPM)
} MQ136_Result_t;

/* -------------------- 函数声明 -------------------- */

/**
 * @brief  计算洁净空气中的基础 Ro 值 (用于初始化标定)
 * @param  adc_avg_value: 在洁净空气中多次采样求均值后的ADC原始值
 * @retval 计算得到的 Ro 值
 * @note   建议在开机时预热后，在无污染的空气中调用此函数
 */
float MQ136_Find_Ro(float adc_avg_value);

/**
 * @brief  获取 H2S (硫化氢) 气体浓度
 * @param  adc_value: 当前ADC原始值 (例如 0-4095)
 * @param  ro_value:  预先标定好的 Ro 值 (如果未标定，可传入 MQ136_RO_DEFAULT)
 * @param  pResult:   指向结果结构体的指针，用于输出各项计算值
 */
void MQ136_Get_PPM(uint32_t adc_value, float ro_value, MQ136_Result_t *pResult);

#endif /* __MQ136_H */