#ifndef THRESHOLD_SETTING_H
#define THRESHOLD_SETTING_H

#include <stdint.h>
#include "main.h"

// ===================== 移植配置区（按需修改） =====================

/**
 * @brief Flash存储配置
 *
 * 移植时需要根据目标芯片修改以下两个宏：
 *   THRESHOLD_FLASH_PAGE_SIZE  - Flash页大小（字节）
 *   THRESHOLD_FLASH_ADDR       - 存储阈值的Flash起始地址（建议使用最后一页）
 *
 * 常见STM32型号页大小参考：
 *   STM32F103C8 (64KB):  页大小1024,  最后一页 0x0800FC00
 *   STM32F103CB (128KB): 页大小1024,  最后一页 0x0801FC00
 *   STM32F103RC (256KB): 页大小2048,  最后一页 0x0803F800
 *   STM32F103ZE (512KB): 页大小2048,  最后一页 0x0807F800
 *   STM32F401RE (512KB): 扇区擦除，需修改擦除函数
 */
#define THRESHOLD_FLASH_PAGE_SIZE 1024   ///< Flash页大小（字节）
#define THRESHOLD_FLASH_ADDR 0x0800FC00  ///< 阈值存储起始地址（最后一页）
#define THRESHOLD_MAX_ITEMS 16           ///< 最大支持阈值项数
#define THRESHOLD_FLASH_MAGIC 0xA5A5B6C7 ///< Flash数据有效性标识（修改此值可强制恢复默认阈值）

// ===================== 移植配置区结束 =====================

// ================== 阈值配置接口 ==================
/**
 * @brief 阈值配置结构体
 * @note 定义了单个阈值项的基本属性
 */
typedef struct
{
    const char *name;  ///< 阈值项名称 (如 "温度上限")
    int default_value; ///< 默认值
    int min_value;     ///< 允许最小值
    int max_value;     ///< 允许最大值
    int step;          ///< 每次按键调整步进值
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
 * @param config 阈值配置数组指针
 * @param count 配置项数量
 * @note 自动从Flash加载之前保存的阈值，如果没有有效数据则使用默认值
 */
void ThresholdSetting_Init(ThresholdItemConfig *config, uint8_t count);

/**
 * @brief 进入阈值设置模式
 * @note 将模块工作模式切换到THRESHOLD_SETTING_WAIT_CONFIRM
 */
void ThresholdSetting_Enter(void);

/**
 * @brief 退出阈值设置模式
 * @note 退出设置模式时自动保存当前阈值到Flash，并切换到THRESHOLD_SETTING_NORMAL模式
 */
void ThresholdSetting_Exit(void);

/**
 * @brief 获取当前选中的阈值项索引
 * @return 当前选中的阈值项索引
 */
uint8_t ThresholdSetting_GetCurrentIndex(void);

/**
 * @brief 获取指定索引处阈值项的名称
 * @param index 阈值项索引
 * @return 阈值项名称字符串
 */
const char *ThresholdSetting_GetItemName(uint8_t index);

/**
 * @brief 获取指定索引处阈值项的当前值
 * @param index 阈值项索引
 * @return 阈值项当前值
 */
int ThresholdSetting_GetCurrentValue(uint8_t index);

/**
 * @brief 设置指定索引处阈值项的值
 * @param index 阈值项索引
 * @param value 要设置的值
 * @note 该函数会自动将值限制在允许的范围内
 */
void ThresholdSetting_SetCurrentValue(uint8_t index, int value);

/**
 * @brief 处理阈值设置相关的按键输入
 * @param key1 KEY1按键索引 (确认/进入)
 * @param key2 KEY2按键索引 (增加/上一个)
 * @param key3 KEY3按键索引 (减少/下一个)
 * @param key4 KEY4按键索引 (返回/退出)
 * @note 根据当前工作模式和按键状态切换模式或执行相应操作
 */
void ThresholdSetting_HandleKey(uint8_t key1, uint8_t key2, uint8_t key3, uint8_t key4);

/**
 * @brief 检查是否需要调整阈值
 * @return 调整值（正数表示增加，负数表示减少，0表示无需调整）
 * @note 调用后会重置内部调整值，通常在调用后立即处理调整逻辑
 */
int ThresholdSetting_NeedAdjust(void);

/**
 * @brief 显示当前阈值设置状态
 * @note 在设置模式下显示当前选中的阈值项及其值，并提供操作提示
 */
void ThresholdSetting_Display(void);

/**
 * @brief 获取阈值项总数
 * @return 阈值项数量
 */
uint8_t ThresholdSetting_GetItemCount(void);

/**
 * @brief 获取当前模块工作模式
 * @return 当前工作模式枚举值
 */
ThresholdSettingMode ThresholdSetting_GetMode(void);

// ================== Flash存储接口 ==================

/**
 * @brief 将当前阈值保存到Flash
 * @return 0:成功, -1:失败
 * @note 将当前所有阈值保存到内部Flash中，断电后仍能保持
 */
int ThresholdSetting_SaveToFlash(void);

/**
 * @brief 从Flash加载阈值
 * @return 0:从Flash加载成功, 1:无有效数据使用默认值
 * @note 从内部Flash加载之前保存的阈值，如果Flash中没有有效数据则使用默认值
 */
int ThresholdSetting_LoadFromFlash(void);

#endif // THRESHOLD
