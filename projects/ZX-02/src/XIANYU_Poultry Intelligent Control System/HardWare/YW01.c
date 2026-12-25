#include "YW01.h"

/*-------------------- 变量定义区 --------------------*/
uint16_t Level = 0;  // 液位等级初始化
float BL = 0.0f;     // 液位原始值初始化

/*-------------------- 私有常量区 --------------------*/
// 液位等级映射表，按阈值从高到低排序
// 仅供本文件内部查表使用
static const struct
{
  int threshold;
  int level;
} levelMap[] =
{
  {1100, 100},
  {1000, 90},
  {700,  80},
  {540,  70},
  {400,  60},
  {370,  50},
  {330,  40},
  {307,  30},
  {260,  20},
  {194,  10}
};

/*-------------------- 函数定义区 --------------------*/
/**
 * @brief 液位等级计算，根据BL值查表
 * @param BL 液位原始值
 * @retval 液位等级
 */
int calculateLevel(int BL)
{
  int numLevels = sizeof(levelMap) / sizeof(levelMap[0]);
  for (int i = 0; i < numLevels; i++)
    {
      if (BL >= levelMap[i].threshold)
        {
          return levelMap[i].level;
        }
    }
  return 0; // 所有阈值都不满足时的默认等级
}