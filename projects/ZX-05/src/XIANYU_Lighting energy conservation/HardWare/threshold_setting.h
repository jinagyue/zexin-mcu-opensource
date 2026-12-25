#ifndef THRESHOLD_SETTING_H
#define THRESHOLD_SETTING_H

#include <stdint.h>
#include "main.h"

// ===================== 移植配置区（按需修改） =====================

/**
 * @brief Flash存储配置
 *
 * 移植时需要根据目标芯片修改以下两个宏：
 * THRESHOLD_FLASH_PAGE_SIZE  - Flash页大小（字节）
 * THRESHOLD_FLASH_ADDR       - 存储阈值的Flash起始地址（建议使用最后一页）
 *
 * 常见STM32型号页大小参考：
 * STM32F103C8 (64KB):  页大小1024,  最后一页 0x0800FC00
 * STM32F103CB (128KB): 页大小1024,  最后一页 0x0801FC00
 * STM32F103RC (256KB): 页大小2048,  最后一页 0x0803F800
 * STM32F103ZE (512KB): 页大小2048,  最后一页 0x0807F800
 * STM32F401RE (512KB): 扇区擦除，需修改擦除函数
 */
#define THRESHOLD_FLASH_PAGE_SIZE 1024   ///< Flash页大小（字节）
#define THRESHOLD_FLASH_ADDR 0x0800FC00  ///< 阈值存储起始地址（最后一页）
#define THRESHOLD_MAX_ITEMS 16           ///< 最大支持阈值项数
#define THRESHOLD_FLASH_MAGIC 0xA5A5B6C7 ///< Flash数据有效性标识（修改此值可强制恢复默认阈值）

// ===================== 移植配置区结束 =====================

// ================== 阈值配置接口 ==================
/**
 * @brief 阈值配置结构体
 * @note 定义了单个阈值项的基本属性及高低阈值防冲突约束
 */
typedef struct
{
    const char *name;  ///< 阈值项名称 (如 "温度上限")
    int default_value; ///< 默认值
    int min_value;     ///< 允许最小值
    int max_value;     ///< 允许最大值
    int step;          ///< 每次按键调整步进值

    // --- 新增：高低阈值约束字段 ---
    int8_t link_index; ///< 关联的对应阈值索引（确保不冲突），-1表示无关联
    uint8_t is_upper;  ///< 1: 当前是上限(必须 >= 关联项), 0: 当前是下限(必须 <= 关联项)
} ThresholdItemConfig;

/**
 * @brief 阈值设置模块工作模式
 * @note 定义了模块的不同工作状态
 */
typedef enum
{
    THRESHOLD_SETTING_NORMAL = 0,   ///< 正常模式（不进行阈值设置，系统正常运行）
    THRESHOLD_SETTING_WAIT_CONFIRM, ///< 等待确认进入设置模式（显示当前选中项，可选择或进入编辑）
    THRESHOLD_SETTING_EDIT          ///< 阈值编辑模式（可以调整当前选中项的值）
} ThresholdSettingMode;

// ================== 模块接口 ==================

/**
 * @brief 初始化阈值设置模块
 */
void ThresholdSetting_Init(ThresholdItemConfig *config, uint8_t count);

/**
 * @brief 进入阈值设置模式
 */
void ThresholdSetting_Enter(void);

/**
 * @brief 退出阈值设置模式
 */
void ThresholdSetting_Exit(void);

/**
 * @brief 获取当前选中的阈值项索引
 */
uint8_t ThresholdSetting_GetCurrentIndex(void);

/**
 * @brief 获取指定索引处阈值项的名称
 */
const char *ThresholdSetting_GetItemName(uint8_t index);

/**
 * @brief 获取指定索引处阈值项的当前值
 */
int ThresholdSetting_GetCurrentValue(uint8_t index);

/**
 * @brief 设置指定索引处阈值项的值
 */
void ThresholdSetting_SetCurrentValue(uint8_t index, int value);

/**
 * @brief 处理阈值设置相关的按键输入
 */
void ThresholdSetting_HandleKey(uint8_t key1, uint8_t key2, uint8_t key3, uint8_t key4);

/**
 * @brief 检查是否需要调整阈值
 */
int ThresholdSetting_NeedAdjust(void);

/**
 * @brief 显示当前阈值设置状态
 */
void ThresholdSetting_Display(void);

/**
 * @brief 获取阈值项总数
 */
uint8_t ThresholdSetting_GetItemCount(void);

/**
 * @brief 获取当前模块工作模式
 */
ThresholdSettingMode ThresholdSetting_GetMode(void);

// ================== Flash存储接口 ==================

/**
 * @brief 将当前阈值保存到Flash
 */
int ThresholdSetting_SaveToFlash(void);

/**
 * @brief 从Flash加载阈值
 */
int ThresholdSetting_LoadFromFlash(void);

#endif // THRESHOLD_SETTING_H
