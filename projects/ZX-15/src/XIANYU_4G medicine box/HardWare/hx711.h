#ifndef __HX711_H
#define __HX711_H

#include "main.h"
#include "Delay.h"

/***************根据自己需求更改****************/
// HX711 GPIO宏定义
#define HX711_SCK_GPIO_PORT GPIOB
#define HX711_SCK_GPIO_PIN GPIO_PIN_4

#define HX711_DT_GPIO_PORT GPIOB
#define HX711_DT_GPIO_PIN GPIO_PIN_5
/*********************END**********************/

// HAL库引脚操作宏定义
#define HX711_SCK_H HAL_GPIO_WritePin(HX711_SCK_GPIO_PORT, HX711_SCK_GPIO_PIN, GPIO_PIN_SET)
#define HX711_SCK_L HAL_GPIO_WritePin(HX711_SCK_GPIO_PORT, HX711_SCK_GPIO_PIN, GPIO_PIN_RESET)

// 读取DT引脚状态，返回 1 (高电平) 或 0 (低电平)
#define HX711_DT_READ (HAL_GPIO_ReadPin(HX711_DT_GPIO_PORT, HX711_DT_GPIO_PIN) == GPIO_PIN_SET)

// HX711 应用层默认参数
#define HX711_DEFAULT_SCALE 430.0f         // 默认比例系数：每 1g 对应的 ADC 计数值
#define HX711_DEFAULT_DIRECTION (-1.0f)    // 默认方向：用于修正“加重时 ADC 增/减”的硬件差异
#define HX711_DEFAULT_SAMPLE_PERIOD_MS 10U // 默认采样周期，单位 ms
#define HX711_DEFAULT_TARE_SAMPLE_COUNT 5U // 去皮时的平均采样次数

// 去皮功能总开关：
// 1 = 启用去皮，重量换算时扣除 offset
// 0 = 禁用去皮，重量换算时直接使用原始滤波值
#define HX711_ENABLE_TARE 1

/**
 * @brief  读取一次 HX711 的 24 位原始 ADC 数据
 * @retval 返回符号扩展后的 32 位有符号原始值
 */
int32_t HX711_GetData(void);

/**
 * @brief  初始化 HX711 软件状态
 * @note   只初始化软件变量，不重复初始化 GPIO
 */
void HX711_Init(void);

/**
 * @brief  按设定周期执行一次 HX711 采样与滤波
 * @note   建议在主循环中持续调用
 */
void HX711_Process(void);

/**
 * @brief  以当前称重状态作为空载基准，执行去皮
 * @note   会连续采样多次并取平均值作为 offset
 */
void HX711_Tare(void);

/**
 * @brief  设置重量换算比例系数
 * @param  scale 每克对应的 ADC 计数值，必须大于 0
 */
void HX711_SetScale(float scale);

/**
 * @brief  设置称重方向
 * @param  direction 通常为 1.0f 或 -1.0f，用于适配不同接线方向
 */
void HX711_SetDirection(float direction);

/**
 * @brief  设置自动采样周期
 * @param  sample_period_ms 采样周期，单位 ms
 */
void HX711_SetSamplePeriod(uint32_t sample_period_ms);

/**
 * @brief  获取当前滤波后的实际重量
 * @retval 单位为克（g）
 */
float HX711_GetWeight(void);

/**
 * @brief  获取当前滤波后的原始 ADC 值
 * @retval 经过一阶滤波后的有符号 ADC 原始值
 */
int32_t HX711_GetRawFiltered(void);

/**
 * @brief  获取当前去皮偏移值
 * @retval 去皮时记录的原始 ADC offset
 */
int32_t HX711_GetOffset(void);

#endif /* __HX711_H */
