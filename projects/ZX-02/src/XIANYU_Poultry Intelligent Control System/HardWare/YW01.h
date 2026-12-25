#ifndef __YW01_H
#define __YW01_H

#include "main.h" // 包含标准整型和HAL库头文件

/*-------------------- 变量声明区 --------------------*/
extern uint16_t Level;  // 液位等级 (0-100%)
extern float BL;        // 液位原始值 (ADC采集并处理后的值)

/*-------------------- 函数声明区 --------------------*/
/**
 * @brief 液位等级计算，根据BL值查表
 * @param BL 液位原始值
 * @retval 液位等级
 */
int calculateLevel(int BL);

#endif /* __YW01_H */