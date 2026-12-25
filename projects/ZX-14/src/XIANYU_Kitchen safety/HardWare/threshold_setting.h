#ifndef THRESHOLD_SETTING_H
#define THRESHOLD_SETTING_H

#include <stdint.h>
#include "main.h" // 假设main.h中包含HAL库定义

// ================== 阈值配置接口 ==================
/**
 * @brief 阈值配置结构体
 *
 * 用于定义系统中可配置的阈值项
 */
typedef struct
{
    const char *name;  ///< 阈值项名称 (如 "光照强度")
    int default_value; ///< 默认值
    int min_value;     ///< 允许最小值
    int max_value;     ///< 允许最大值
} ThresholdItemConfig;

// 模块模式
/**
 * @brief 阈值设置模块工作模式
 */
typedef enum
{
    THRESHOLD_SETTING_NORMAL = 0,   ///< 正常模式（不进行阈值设置）
    THRESHOLD_SETTING_WAIT_CONFIRM, ///< 等待确认进入设置模式
    THRESHOLD_SETTING_EDIT          ///< 阈值编辑模式
} ThresholdSettingMode;

// ================== 模块接口 ==================
/**
 * @brief 初始化阈值设置模块
 *
 * @param config 阈值配置数组
 * @param count 配置项数量
 *
 * @note 限制最大支持16个阈值项
 */
void ThresholdSetting_Init(ThresholdItemConfig *config, uint8_t count);

/**
 * @brief 进入阈值设置模式
 *
 * @note
 */
void ThresholdSetting_Enter(void);

/**
 * @brief 退出阈值设置模式
 */
void ThresholdSetting_Exit(void);

/**
 * @brief 获取当前选中的阈值项索引
 *
 * @return 当前选中的阈值项索引
 */
uint8_t ThresholdSetting_GetCurrentIndex(void);

/**
 * @brief 获取指定阈值项的名称
 *
 * @param index 阈值项索引
 * @return 阈值项名称字符串
 */
const char *ThresholdSetting_GetItemName(uint8_t index);

/**
 * @brief 获取指定阈值项的当前值
 *
 * @param index 阈值项索引
 * @return 当前阈值值
 */
int ThresholdSetting_GetCurrentValue(uint8_t index);

/**
 * @brief 设置指定阈值项的值
 *
 * @param index 阈值项索引
 * @param value 要设置的值
 *
 * @note 会自动将值限制在min_value和max_value范围内
 */
void ThresholdSetting_SetCurrentValue(uint8_t index, int value);

/**
 * @brief 处理按键输入
 *
 * @param key1 KEY1按键索引 (确认/进入)
 * @param key2 KEY2按键索引 (增加/上一个)
 * @param key3 KEY3按键索引 (减少/下一个)
 * @param key4 KEY4按键索引 (返回/退出)
 */
void ThresholdSetting_HandleKey(uint8_t key1, uint8_t key2, uint8_t key3, uint8_t key4);

/**
 * @brief 检查是否需要调整阈值
 *
 * @return 调整值（正数增加，负数减少）
 *
 * @note 调用后会重置内部调整值
 */
int ThresholdSetting_NeedAdjust(void);

/**
 * @brief 显示当前阈值设置状态
 *
 * @note 需在主循环中调用
 */
void ThresholdSetting_Display(void);

/**
 * @brief 获取实际阈值项数量
 *
 * @return 阈值项数量
 */
uint8_t ThresholdSetting_GetItemCount(void);

/**
 * @brief 获取当前阈值设置模式
 *
 * @return 当前阈值设置模式
 */
ThresholdSettingMode ThresholdSetting_GetMode(void);

#endif // THRESHOLD_SETTING_H
