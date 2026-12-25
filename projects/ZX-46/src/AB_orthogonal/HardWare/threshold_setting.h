#ifndef THRESHOLD_SETTING_H
#define THRESHOLD_SETTING_H

#include <stdint.h>
#include "main.h"

/*
 * ===================== 移植配置区（按需修改） =====================
 *
 * 自动识别 MCU 系列以切换 Flash 擦除模式 
 * 兼容 STM32F1/GD32F1 (按页擦除) 和 STM32F4 (按扇区擦除)
 *
 * ------------------------------------------------------------------
 * 【附录 A：STM32F1 / GD32F1 常规芯片 Flash 尾部地址映射表】(按页擦除)
 * 适用于简单的单体裸机程序，建议将参数存在最后 1 页：
 * 容量    | 典型型号                 | 页大小 | 最后一页起始地址
 * 32 KB   | STM32F103K6 / T6         | 1024   | 0x08007C00
 * 64 KB   | STM32F103C8 / GD32F103C8 | 1024   | 0x0800FC00
 * 128 KB  | STM32F103CB / GD32F103CB | 1024   | 0x0801FC00
 * 256 KB  | STM32F103RC / GD32F103RC | 2048   | 0x0803F800
 * 512 KB  | STM32F103ZE / GD32F103VE | 2048   | 0x0807F800
 *
 * ------------------------------------------------------------------
 * 【附录 B：STM32F4 常规芯片 Flash 尾部地址映射表】(按扇区擦除)
 * 适用于简单的单体裸机程序，建议将参数存在最后 1 个扇区：
 * 容量    | 典型型号                 | 尾部扇区号      | 扇区大小 | 扇区起始地址
 * 256 KB  | STM32F401CC / RC         | FLASH_SECTOR_5  | 128KB    | 0x08020000
 * 512 KB  | STM32F401CE / F407VE     | FLASH_SECTOR_7  | 128KB    | 0x08060000
 * 1 MB    | STM32F405RG / F407ZG     | FLASH_SECTOR_11 | 128KB    | 0x080E0000
 * 2 MB    | STM32F429ZI / IG         | FLASH_SECTOR_23 | 128KB    | 0x081E0000
 *
 * ------------------------------------------------------------------
 * 【⚠️ 带有 OTA 升级与 Bootloader 架构的特别注意事项】
 * 如果系统包含了 Bootloader 或支持 OTA 升级功能，
 * 绝对不能将参数硬编码在 Flash 的最后面（尾部通常需要预留给 OTA 下载暂存区或升级状态标志区）。
 * 推荐的参数区划分方案：
 * - F1/GD32F1：在 Bootloader (假设占用 16KB) 和 App 固件之间，单独划出 1~2 页作为参数区 (如 0x08004000)。
 * - F4 系列  ：利用前面较小的扇区 (如 Sector 1 或 Sector 2，均为 16KB，地址为 0x08004000 或 0x08008000) 
 * 专门用于存储参数，将后面的 128KB 大扇区完整保留给 App 和 OTA 固件包。
 * ------------------------------------------------------------------
 */

#if defined(STM32F4) || defined(STM32F401xE) || defined(STM32F405xx) || defined(STM32F407xx)
    // --- STM32F4 系列配置 (扇区擦除) ---
    // 默认配置为 F401RE/F407VE (512KB) 的最后一个扇区，请对照上方【附录 B】或【OTA 说明】修改
    #define THRESHOLD_FLASH_SECTOR     FLASH_SECTOR_5   ///< 存储阈值数据的 Flash 扇区号
    #define THRESHOLD_FLASH_ADDR       0x08020000       ///< 该扇区的物理起始地址
#else
    // --- STM32F1 / GD32F1 等系列配置 (页擦除) ---
    // 默认配置为 103C8 (64KB) 的最后一页，请对照上方【附录 A】或【OTA 说明】修改
    #define THRESHOLD_FLASH_PAGE_SIZE  1024             ///< 单个 Flash 页的大小（字节）
    #define THRESHOLD_FLASH_ADDR       0x08007C00       ///< 存储阈值数据的 Flash 起始地址
#endif

#define THRESHOLD_MAX_ITEMS 16           ///< 系统最大支持的阈值参数个数
#define THRESHOLD_FLASH_MAGIC 0xA5A5B6C6 ///< Flash数据有效性校验码（修改此宏可强制系统在下次上电时恢复默认阈值）

// ===================== 移植配置区结束 =====================


// ================== 阈值配置接口 ==================

/**
 * @brief 单个阈值项的配置结构体
 * @note 定义了阈值的基本物理属性（上下限、步进），以及为了防止逻辑错误加入的高低阈值互锁约束。
 */
typedef struct
{
    const char *name;  ///< 阈值在 UI 上显示的名称 (例如 "Temp_Max")
    int default_value; ///< 出厂默认值（当 Flash 为空或校验失败时使用）
    int min_value;     ///< 该参数允许设置的最小物理值
    int max_value;     ///< 该参数允许设置的最大物理值
    int step;          ///< 每次触发按键加/减时的步进跨度

    // --- 高低阈值互锁约束字段（防止下限大于上限） ---
    int8_t link_index; ///< 需要关联对比的另一个阈值的数组索引。如果该阈值是独立的，填入 -1。
    uint8_t is_upper;  ///< 角色标识：1 表示当前项是“上限”(必须 >= 关联项), 0 表示当前项是“下限”(必须 <= 关联项)
} ThresholdItemConfig;

/**
 * @brief 阈值设置模块的工作状态机枚举
 */
typedef enum
{
    THRESHOLD_SETTING_NORMAL = 0,   ///< 正常运行模式（不显示设置界面，系统执行核心业务逻辑）
    THRESHOLD_SETTING_WAIT_CONFIRM, ///< 选中待确认模式（UI 焦点在某个阈值项上，可翻页寻找目标项）
    THRESHOLD_SETTING_EDIT          ///< 参数编辑模式（UI 焦点进入编辑状态，按键用于加减具体数值）
} ThresholdSettingMode;

// ================== 模块对外 API ==================

/**
 * @brief 初始化阈值设置模块，并自动从 Flash 加载历史数据
 * @param config 用户定义的阈值配置数组指针
 * @param count  配置数组中的阈值项总数
 */
void ThresholdSetting_Init(ThresholdItemConfig *config, uint8_t count);

/**
 * @brief 强制进入阈值设置模式（通常由长按按键触发）
 */
void ThresholdSetting_Enter(void);

/**
 * @brief 退出阈值设置模式，并自动将修改后的参数保存到 Flash
 */
void ThresholdSetting_Exit(void);

/**
 * @brief 获取当前 UI 焦点所在的阈值项索引
 */
uint8_t ThresholdSetting_GetCurrentIndex(void);

/**
 * @brief 根据索引获取阈值项的名称字符串
 */
const char *ThresholdSetting_GetItemName(uint8_t index);

/**
 * @brief 获取指定索引阈值项的当前数值（供外部业务逻辑调用，如控制电机、报警等）
 */
int ThresholdSetting_GetCurrentValue(uint8_t index);

/**
 * @brief 强制修改指定索引的阈值（修改后会自动进行限幅和防冲突检查）
 */
void ThresholdSetting_SetCurrentValue(uint8_t index, int value);

/**
 * @brief 处理阈值设置模块的按键交互逻辑
 * @param key1 按键1的状态（如 KEY_SINGLE, KEY_LONG）
 * @param key2 按键2的状态
 * @param key3 按键3的状态
 * @param key4 按键4的状态
 */
void ThresholdSetting_HandleKey(uint8_t key1, uint8_t key2, uint8_t key3, uint8_t key4);

/**
 * @brief 检查当前在编辑模式下是否发生了数值增减操作，并返回带步进的调整量
 * @return 具体的调整数值（正数表示增加，负数表示减少，0表示无操作）
 */
int ThresholdSetting_NeedAdjust(void);

/**
 * @brief 将当前的设置状态和数值渲染到 OLED 屏幕上
 */
void ThresholdSetting_Display(void);

/**
 * @brief 获取系统中注册的阈值项总数
 */
uint8_t ThresholdSetting_GetItemCount(void);

/**
 * @brief 获取阈值模块当前所处的状态机模式
 */
ThresholdSettingMode ThresholdSetting_GetMode(void);

// ================== 内部 Flash 存储接口（也可手动调用） ==================

/**
 * @brief 手动将当前内存中的所有阈值阵列保存到 Flash 中
 * @return 0: 成功, -1: 擦除或写入失败
 */
int ThresholdSetting_SaveToFlash(void);

/**
 * @brief 手动从 Flash 中读取数据并覆盖内存中的阈值阵列
 * @return 0: 成功, 1: Flash数据为空、数据损坏或校验码不匹配（此时保持默认值）
 */
int ThresholdSetting_LoadFromFlash(void);

#endif // THRESHOLD_SETTING_H
