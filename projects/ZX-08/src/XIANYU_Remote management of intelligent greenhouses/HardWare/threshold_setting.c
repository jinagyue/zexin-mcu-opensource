#include "threshold_setting.h"
#include "OLED.h"
#include "Key.h"
#include <string.h>

// ===================== Flash存储格式 =====================
// | MAGIC(4B) | count(4B) | value[0](4B) | value[1](4B) | ... |
// Flash写入以字(32位)为单位，总大小 = (2 + count) * 4 字节

// ================== 模块内部状态 ==================
static ThresholdItemConfig *g_items = NULL;                    ///< 阈值配置数组指针
static int g_current_values[THRESHOLD_MAX_ITEMS];              ///< 当前阈值值数组
static uint8_t g_item_count = 0;                               ///< 阈值项数量
static ThresholdSettingMode g_mode = THRESHOLD_SETTING_NORMAL; ///< 模块当前工作模式
static uint8_t g_current_index = 0;                            ///< 当前选中的阈值项索引
static int g_adjust_value = 0;                                 ///< 调整值（1:增加, -1:减少）

// ================== Flash读写实现 ==================

/**
 * @brief 擦除Flash页
 * @param page_addr 页起始地址
 * @return HAL_OK:成功
 * @note 移植到非F1系列时需修改此函数
 */
static HAL_StatusTypeDef Flash_ErasePage(uint32_t page_addr)
{
    FLASH_EraseInitTypeDef erase; // 擦除初始化结构体
    uint32_t page_error = 0;      // 擦除错误标志

    // 配置擦除参数：单页擦除
    erase.TypeErase = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = page_addr;
    erase.NbPages = 1;

    // 执行擦除操作
    return HAL_FLASHEx_Erase(&erase, &page_error);
}

/**
 * @brief 将阈值保存到内部Flash
 * @return 0:成功, -1:失败
 *
 * @note 写入格式: [MAGIC][count][value0][value1]...[valueN-1]
 *       每个字段为32位，Flash按字(32位)写入
 */
int ThresholdSetting_SaveToFlash(void)
{
    uint32_t addr = THRESHOLD_FLASH_ADDR; // 当前写入地址
    HAL_StatusTypeDef status;

    // 1. 解锁Flash
    HAL_FLASH_Unlock();

    // 2. 擦除目标页
    status = Flash_ErasePage(addr);
    if (status != HAL_OK)
    {
        HAL_FLASH_Lock(); // 操作失败时锁定Flash
        return -1;
    }

    // 3. 写入魔术字（有效性标识）
    uint32_t magic = THRESHOLD_FLASH_MAGIC;
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, magic);
    addr += 4;

    // 4. 写入阈值数量
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, (uint32_t)g_item_count);
    addr += 4;

    // 5. 依次写入每个阈值
    for (uint8_t i = 0; i < g_item_count; i++)
    {
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, (uint32_t)g_current_values[i]);
        addr += 4;
    }

    // 6. 锁定Flash
    HAL_FLASH_Lock();
    return 0;
}

/**
 * @brief 从内部Flash加载阈值
 * @return 0:从Flash加载成功, 1:无有效数据使用默认值
 *
 * @note 会检查MAGIC标识和数量是否匹配，不匹配则使用默认值
 */
int ThresholdSetting_LoadFromFlash(void)
{
    uint32_t addr = THRESHOLD_FLASH_ADDR; // 读取起始地址

    // 1. 检查魔术字是否正确
    uint32_t magic = *(__IO uint32_t *)addr;
    if (magic != THRESHOLD_FLASH_MAGIC)
        return 1; // 魔术字不匹配，表示无有效数据

    addr += 4;

    // 2. 检查存储的阈值数量是否与当前配置匹配
    uint32_t count = *(__IO uint32_t *)addr;
    if (count != g_item_count)
        return 1; // 数量不匹配，使用默认值

    addr += 4;

    // 3. 读取每个阈值并限幅到有效范围内
    for (uint8_t i = 0; i < g_item_count; i++)
    {
        int val = (int)(*(__IO uint32_t *)addr);
        addr += 4;

        // 确保读取的值在有效范围内
        if (val < g_items[i].min_value)
            val = g_items[i].min_value;
        else if (val > g_items[i].max_value)
            val = g_items[i].max_value;

        g_current_values[i] = val;
    }

    return 0; // 成功从Flash加载
}

// ================== 内部辅助函数 ==================
/**
 * @brief 更新当前选中的阈值，确保其在有效范围内
 *
 * @note 自动将当前阈值限制在min_value和max_value之间
 */
static void update_thresholds(void)
{
    if (g_current_index >= g_item_count)
        return;

    int *current_val = &g_current_values[g_current_index];
    if (*current_val < g_items[g_current_index].min_value)
    {
        *current_val = g_items[g_current_index].min_value;
    }
    else if (*current_val > g_items[g_current_index].max_value)
    {
        *current_val = g_items[g_current_index].max_value;
    }
}

/**
 * @brief 限制指定索引处的阈值在有效范围内
 * @param index 要限制的阈值项索引
 */
static void clamp_threshold_value(uint8_t index)
{
    if (index >= g_item_count)
        return;

    if (g_current_values[index] < g_items[index].min_value)
    {
        g_current_values[index] = g_items[index].min_value;
    }
    else if (g_current_values[index] > g_items[index].max_value)
    {
        g_current_values[index] = g_items[index].max_value;
    }
}

/**
 * @brief 获取实际阈值项数量
 *
 * @return 实际阈值项数量
 */
uint8_t ThresholdSetting_GetItemCount(void)
{
    return g_item_count;
}

/**
 * @brief 获取当前模块工作模式
 *
 * @return 当前模块工作模式
 */
ThresholdSettingMode ThresholdSetting_GetMode(void)
{
    return g_mode;
}

// ================== 模块接口实现 ==================
/**
 * @brief 初始化阈值设置模块
 *
 * @param config 阈值配置数组
 * @param count 配置项数量
 *
 * @note 自动从Flash加载阈值，若无有效数据则使用默认值
 */
void ThresholdSetting_Init(ThresholdItemConfig *config, uint8_t count)
{
    g_items = config;
    g_item_count = (count > THRESHOLD_MAX_ITEMS) ? THRESHOLD_MAX_ITEMS : count;

    // 先用默认值初始化所有阈值
    for (uint8_t i = 0; i < g_item_count; i++)
    {
        g_current_values[i] = config[i].default_value;
    }

    // 尝试从Flash加载已保存的阈值（若有有效数据则覆盖默认值）
    ThresholdSetting_LoadFromFlash();

    // 初始化模块状态
    g_mode = THRESHOLD_SETTING_NORMAL; // 正常模式
    g_current_index = 0;               // 选择第一个阈值项
    g_adjust_value = 0;                // 无调整值
}

/**
 * @brief 进入阈值设置模式
 * @note 初始化设置状态，准备进行阈值调整
 */
void ThresholdSetting_Enter(void)
{
    if (g_item_count == 0)
        return; // 如果没有配置阈值项，则不进入设置模式

    g_mode = THRESHOLD_SETTING_WAIT_CONFIRM; // 设置为等待确认模式
    g_current_index = 0;                     // 从第一个阈值项开始
}

/**
 * @brief 退出阈值设置模式
 * @note 退出设置模式时自动保存当前阈值到Flash
 */
void ThresholdSetting_Exit(void)
{
    // 退出设置时自动保存到Flash
    ThresholdSetting_SaveToFlash();
    g_mode = THRESHOLD_SETTING_NORMAL; // 恢复到正常模式
}

/**
 * @brief 获取当前选中的阈值项索引
 * @return 当前选中的阈值项索引
 */
uint8_t ThresholdSetting_GetCurrentIndex(void)
{
    return g_current_index;
}

/**
 * @brief 获取指定索引处阈值项的名称
 * @param index 阈值项索引
 * @return 阈值项名称字符串
 */
const char *ThresholdSetting_GetItemName(uint8_t index)
{
    if (index >= g_item_count)
        return "Invalid";       // 索引超出范围时返回无效标识
    return g_items[index].name; // 返回阈值项名称
}

/**
 * @brief 获取指定索引处阈值项的当前值
 * @param index 阈值项索引
 * @return 阈值项当前值
 */
int ThresholdSetting_GetCurrentValue(uint8_t index)
{
    if (index >= g_item_count)
        return 0;                   // 索引超出范围时返回0
    return g_current_values[index]; // 返回当前阈值
}

/**
 * @brief 设置指定索引处阈值项的值
 * @param index 阈值项索引
 * @param value 要设置的值
 */
void ThresholdSetting_SetCurrentValue(uint8_t index, int value)
{
    if (index >= g_item_count)
        return; // 索引超出范围时不执行操作

    g_current_values[index] = value; // 设置新值
    clamp_threshold_value(index);    // 限制值在有效范围内
    update_thresholds();             // 更新当前选中项的有效性
}

/**
 * @brief 处理按键输入事件
 *
 * @param key1 KEY1按键索引 (确认/进入)
 * @param key2 KEY2按键索引 (增加/上一个)
 * @param key3 KEY3按键索引 (减少/下一个)
 * @param key4 KEY4按键索引 (返回/退出)
 */
void ThresholdSetting_HandleKey(uint8_t key1, uint8_t key2, uint8_t key3, uint8_t key4)
{
    switch (g_mode)
    {
    case THRESHOLD_SETTING_NORMAL:
        // 在正常模式下，KEY1长按进入设置
        if (Key_Check(key1, KEY_LONG))
        {
            ThresholdSetting_Enter();
            // 消费掉其他可能残留的按键状态
            Key_Check(key1, KEY_SINGLE);
            Key_Check(key1, KEY_UP);
        }
        break;

    case THRESHOLD_SETTING_WAIT_CONFIRM:
        // KEY4单击退出设置（优先检测）
        if (Key_Check(key4, KEY_SINGLE))
        {
            ThresholdSetting_Exit();
        }
        // KEY1单击进入编辑模式
        else if (Key_Check(key1, KEY_SINGLE))
        {
            g_mode = THRESHOLD_SETTING_EDIT;
        }
        // KEY2单击或连击切换到上一个阈值项
        else if (Key_Check(key2, KEY_SINGLE) || Key_Check(key2, KEY_REPEAT))
        {
            g_current_index = (g_current_index + g_item_count - 1) % g_item_count;
        }
        // KEY3单击或连击切换到下一个阈值项
        else if (Key_Check(key3, KEY_SINGLE) || Key_Check(key3, KEY_REPEAT))
        {
            g_current_index = (g_current_index + 1) % g_item_count;
        }
        break;

    case THRESHOLD_SETTING_EDIT:
        // KEY1单击确认并返回确认模式
        if (Key_Check(key1, KEY_SINGLE))
        {
            g_mode = THRESHOLD_SETTING_WAIT_CONFIRM;
        }
        // KEY4单击取消并返回确认模式
        else if (Key_Check(key4, KEY_SINGLE))
        {
            g_mode = THRESHOLD_SETTING_WAIT_CONFIRM;
        }
        // KEY2单击或连击增加当前阈值
        else if (Key_Check(key2, KEY_SINGLE) || Key_Check(key2, KEY_REPEAT))
        {
            g_adjust_value = 1; // 设置调整值为+1
        }
        // KEY3单击或连击减少当前阈值
        else if (Key_Check(key3, KEY_SINGLE) || Key_Check(key3, KEY_REPEAT))
        {
            g_adjust_value = -1; // 设置调整值为-1
        }
        break;
    }
}

/**
 * @brief 检查是否需要调整阈值
 *
 * @return 调整值（正数增加，负数减少）
 *
 * @note 调用后会重置内部调整值
 */
int ThresholdSetting_NeedAdjust(void)
{
    int ret = g_adjust_value; // 获取当前调整值

    if (ret != 0 && g_current_index < g_item_count)
    {
        ret *= g_items[g_current_index].step;
    }

    g_adjust_value = 0; // 重置调整值
    return ret;         // 返回调整值
}

/**
 * @brief 显示当前阈值设置状态
 *
 * @note 需在主循环中调用
 */
void ThresholdSetting_Display(void)
{
    OLED_Clear(); // 清空OLED屏幕

    // 显示当前选中的阈值项名称
    OLED_Printf(0, 0, OLED_8X16, "SET:%s", ThresholdSetting_GetItemName(g_current_index));

    // 根据不同模式显示不同的操作提示
    if (g_mode == THRESHOLD_SETTING_WAIT_CONFIRM)
    {
        // 确认模式：显示当前值，提示如何进行编辑
        OLED_Printf(0, 16, OLED_8X16, "->%d",
                    ThresholdSetting_GetCurrentValue(g_current_index));
        OLED_Printf(0, 32, OLED_8X16, "K1:Edit K2/3:Sel");
        OLED_Printf(0, 48, OLED_8X16, "K4:Exit");
    }
    else if (g_mode == THRESHOLD_SETTING_EDIT)
    {
        // 编辑模式：显示当前值，提示如何调整
        OLED_Printf(0, 16, OLED_8X16, "%d<-",
                    ThresholdSetting_GetCurrentValue(g_current_index));
        OLED_Printf(0, 32, OLED_8X16, "K2:+ K3:-");
        OLED_Printf(0, 48, OLED_8X16, "K1:OK K4:Cancel");
    }

    OLED_Update(); // 更新OLED显示
}
