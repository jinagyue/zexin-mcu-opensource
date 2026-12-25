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
 *   STM32F103C6 (32KB):  页大小1024,  最后一页 0x08007C00
 *   STM32F103C8 (64KB):  页大小1024,  最后一页 0x0800FC00
 *   STM32F103CB (128KB): 页大小1024,  最后一页 0x0801FC00
 *   STM32F103RC (256KB): 页大小2048,  最后一页 0x0803F800
 *   STM32F103ZE (512KB): 页大小2048,  最后一页 0x0807F800
 *   STM32F401RE (512KB): 扇区擦除，需修改擦除函数
 */
#define THRESHOLD_FLASH_PAGE_SIZE 1024   ///< Flash页大小（字节）
#define THRESHOLD_FLASH_ADDR 0x08007C00  ///< 阈值存储起始地址（最后一页）
#define THRESHOLD_MAX_ITEMS 16           ///< 最大支持阈值项数
#define THRESHOLD_FLASH_MAGIC 0xA5A5A5A6 ///< Flash数据有效性标识（修改此值可强制恢复默认阈值）

// ===================== 移植配置区结束 =====================

// ================== 阈值配置接口 ==================
/**
 * @brief 阈值配置结构体
 */
typedef struct
{
    const char *name;  ///< 阈值项名称 (如 "电流下限(mA)")
    int default_value; ///< 默认值
    int min_value;     ///< 允许最小值
    int max_value;     ///< 允许最大值
} ThresholdItemConfig;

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

void ThresholdSetting_Init(ThresholdItemConfig *config, uint8_t count);
void ThresholdSetting_Enter(void);
void ThresholdSetting_Exit(void);
uint8_t ThresholdSetting_GetCurrentIndex(void);
const char *ThresholdSetting_GetItemName(uint8_t index);
int ThresholdSetting_GetCurrentValue(uint8_t index);
void ThresholdSetting_SetCurrentValue(uint8_t index, int value);
void ThresholdSetting_HandleKey(uint8_t key1, uint8_t key2, uint8_t key3, uint8_t key4);
int ThresholdSetting_NeedAdjust(void);
void ThresholdSetting_Display(void);
uint8_t ThresholdSetting_GetItemCount(void);
ThresholdSettingMode ThresholdSetting_GetMode(void);

// ================== Flash存储接口 ==================

/**
 * @brief 将当前阈值保存到Flash
 * @return 0:成功, -1:失败
 */
int ThresholdSetting_SaveToFlash(void);

/**
 * @brief 从Flash加载阈值（若Flash无有效数据则加载默认值）
 * @return 0:从Flash加载成功, 1:使用默认值
 */
int ThresholdSetting_LoadFromFlash(void);

#endif // THRESHOLD_SETTING_H
