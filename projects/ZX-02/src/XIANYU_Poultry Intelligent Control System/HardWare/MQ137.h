#ifndef __MQ137_H
#define __MQ137_H

#include <stdint.h>

/* -------------------- 硬件与系统配置 -------------------- */
// 请根据实际使用的MCU修改此处配置（默认适配 3.3V, 12位ADC）
#define MQ137_VREF 3.3f       // 系统参考电压 (V)
#define MQ137_ADC_RES 4095.0f // ADC最大量程 (12-bit)

/* -------------------- 传感器校准参数 -------------------- */
#define MQ137_RL 47.0f         // 负载电阻值 RL (KΩ)
#define MQ137_RO_DEFAULT 8.68f // 预设的洁净空气中 Ro 值 (需通过校准获取)

// Instructables 提供的常规计算斜率与截距
#define MQ137_M -0.263f
#define MQ137_B 0.42f

// MOS PPM 和 Ratio 曲线参数 (来自 HANWEI 数据手册计算)
#define MOS_M1 -0.5f
#define MOS_M2 -0.27116f
#define MOS_M3 -0.37851f
#define MOS_B1 0.801f
#define MOS_B2 0.4344f
#define MOS_B3 0.6491f
#define MOS_RATIO1 1.0f
#define MOS_RATIO2 0.78f

/* -------------------- 温湿度补偿系数 -------------------- */
// RH 33% 时的温补参数
#define RH33_VAL 33.0f
#define T33_M1 -0.03167f
#define T33_M2 -0.015f
#define T33_M3 -0.00333f
#define T33_B1 1.3833f
#define T33_B2 1.3f
#define T33_B3 1.0667f
#define T33_RATIO1 1.225f
#define T33_RATIO2 1.0f

// RH 85% 时的温补参数
#define RH85_VAL 85.0f
#define T85_M1 -0.027f
#define T85_M2 -0.017f
#define T85_M3 -0.00333f
#define T85_B1 1.31f
#define T85_B2 1.26f
#define T85_B3 0.98667f
#define T85_RATIO1 1.175f
#define T85_RATIO2 0.92f

/* -------------------- 结构体定义 -------------------- */
// 用于存储传感器计算结果的结构体
typedef struct
{
    float voltage; // 传感器两端电压
    float rs;      // 当前环境下的传感器电阻 Rs
    float ratio;   // 补偿后的 Rs/Ro 比例
    float ppm;     // 常规算法计算得出的 PPM
    float mos_ppm; // 分段拟合算法计算得出的 PPM
} MQ137_Result_t;

/* -------------------- 函数声明 -------------------- */

/**
 * @brief  计算环境空气中的基础 Ro 值 (用于校准)
 * @param  adc_avg_value: 多次采集求均值后的ADC原始值
 * @retval 计算得到的 Ro 值
 * @note   需在无氨气的洁净空气环境中运行此函数
 */
float MQ137_Find_Ro(float adc_avg_value);

/**
 * @brief  获取氨气浓度 (PPM)
 * @param  adc_value:   当前ADC原始值 (例如 0-4095)
 * @param  temperature: 当前环境温度 (℃)
 * @param  rh:          当前环境相对湿度 (%)
 * @param  pResult:     指向结果结构体的指针，用于输出各项计算值
 */
void MQ137_Get_PPM(uint32_t adc_value, float temperature, float rh, MQ137_Result_t *pResult);

#endif /* __MQ137_H */
