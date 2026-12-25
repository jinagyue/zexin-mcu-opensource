#include "threshold_setting.h"
#include "OLED.h"
#include "key.h"
#include <string.h>

// ===================== Flash存储格式 =====================
// | MAGIC(4B) | count(4B) | value[0](4B) | value[1](4B) | ... |
// Flash写入以字(32位)为单位，总大小 = (2 + count) * 4 字节

// ================== 模块内部状态 ==================
static ThresholdItemConfig *g_items = NULL;                    ///< 阈值配置数组
static int g_current_values[THRESHOLD_MAX_ITEMS];              ///< 当前阈值值数组
static uint8_t g_item_count = 0;                               ///< 阈值项数量
static ThresholdSettingMode g_mode = THRESHOLD_SETTING_NORMAL; ///< 模块当前模式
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
    FLASH_EraseInitTypeDef erase;
    uint32_t page_error = 0;

    erase.TypeErase = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = page_addr;
    erase.NbPages = 1;

    return HAL_FLASHEx_Erase(&erase, &page_error);
}

/**
 * @brief 将阈值保存到内部Flash
 * @return 0:成功, -1:失败
 *
 * @note 写入格式: [MAGIC][count][value0][value1]...[valueN-1]
 *       每个字段为32位，Flash按半字(16位)写入
 */
int ThresholdSetting_SaveToFlash(void)
{
    uint32_t addr = THRESHOLD_FLASH_ADDR;
    HAL_StatusTypeDef status;

    // 1. 解锁Flash
    HAL_FLASH_Unlock();

    // 2. 擦除目标页
    status = Flash_ErasePage(addr);
    if (status != HAL_OK)
    {
        HAL_FLASH_Lock();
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
    uint32_t addr = THRESHOLD_FLASH_ADDR;

    // 1. 检查魔术字
    uint32_t magic = *(__IO uint32_t *)addr;
    if (magic != THRESHOLD_FLASH_MAGIC)
        return 1; // 无有效数据

    addr += 4;

    // 2. 检查数量是否匹配
    uint32_t count = *(__IO uint32_t *)addr;
    if (count != g_item_count)
        return 1; // 数量不匹配，使用默认值

    addr += 4;

    // 3. 读取每个阈值并限幅
    for (uint8_t i = 0; i < g_item_count; i++)
    {
        int val = (int)(*(__IO uint32_t *)addr);
        addr += 4;

        // 限制在有效范围内
        if (val < g_items[i].min_value)
            val = g_items[i].min_value;
        else if (val > g_items[i].max_value)
            val = g_items[i].max_value;

        g_current_values[i] = val;
    }

    return 0;
}

// ================== 内部辅助函数 ==================
/**
 * @brief 更新阈值，确保在有效范围内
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

    // 先用默认值初始化
    for (uint8_t i = 0; i < g_item_count; i++)
    {
        g_current_values[i] = config[i].default_value;
    }

    // 尝试从Flash加载（若有有效数据则覆盖默认值）
    ThresholdSetting_LoadFromFlash();

    // 初始化模块状态
    g_mode = THRESHOLD_SETTING_NORMAL;
    g_current_index = 0;
    g_adjust_value = 0;
}

// 进入阈值设置模式，初始化设置状态
void ThresholdSetting_Enter(void)
{
    if (g_item_count == 0)
        return;
    g_mode = THRESHOLD_SETTING_WAIT_CONFIRM;
    g_current_index = 0;
}

void ThresholdSetting_Exit(void)
{
    // 退出设置时自动保存到Flash
    ThresholdSetting_SaveToFlash();
    g_mode = THRESHOLD_SETTING_NORMAL;
}

uint8_t ThresholdSetting_GetCurrentIndex(void)
{
    return g_current_index;
}

const char *ThresholdSetting_GetItemName(uint8_t index)
{
    if (index >= g_item_count)
        return "Invalid";
    return g_items[index].name;
}

int ThresholdSetting_GetCurrentValue(uint8_t index)
{
    if (index >= g_item_count)
        return 0;
    return g_current_values[index];
}

void ThresholdSetting_SetCurrentValue(uint8_t index, int value)
{
    if (index >= g_item_count)
        return;

    g_current_values[index] = value;
    update_thresholds(); // 自动限制在有效范围内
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
        // Key1按键长按进入设置
        if (Key_Check(key1, KEY_LONG))
        {
            ThresholdSetting_Enter();
            // 消耗掉其他可能残留的按键状态
            Key_Check(key1, KEY_SINGLE);
            Key_Check(key1, KEY_UP);
        }
        break;

    case THRESHOLD_SETTING_WAIT_CONFIRM:
        // Key4退出设置（优先检测）
        if (Key_Check(key4, KEY_SINGLE))
        {
            ThresholdSetting_Exit();
        }
        // Key1进入编辑模式
        else if (Key_Check(key1, KEY_SINGLE))
        {
            g_mode = THRESHOLD_SETTING_EDIT;
        }
        // Key2切换上一个
        else if (Key_Check(key2, KEY_SINGLE) || Key_Check(key2, KEY_REPEAT))
        {
            g_current_index = (g_current_index + g_item_count - 1) % g_item_count;
        }
        // Key3切换下一个
        else if (Key_Check(key3, KEY_SINGLE) || Key_Check(key3, KEY_REPEAT))
        {
            g_current_index = (g_current_index + 1) % g_item_count;
        }
        break;

    case THRESHOLD_SETTING_EDIT:
        // Key1确认/返回
        if (Key_Check(key1, KEY_SINGLE))
        {
            g_mode = THRESHOLD_SETTING_WAIT_CONFIRM;
        }
        // Key4返回
        else if (Key_Check(key4, KEY_SINGLE))
        {
            g_mode = THRESHOLD_SETTING_WAIT_CONFIRM;
        }
        // Key2增加
        else if (Key_Check(key2, KEY_SINGLE) || Key_Check(key2, KEY_REPEAT))
        {
            g_adjust_value = 1; // 建议步进改为1，长按可由REPEAT触发连续增加
        }
        // Key3减少
        else if (Key_Check(key3, KEY_SINGLE) || Key_Check(key3, KEY_REPEAT))
        {
            g_adjust_value = -1;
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
    int ret = g_adjust_value;
    g_adjust_value = 0;
    return ret;
}

/**
 * @brief 显示当前阈值设置状态
 *
 * @note 需在主循环中调用
 */
void ThresholdSetting_Display(void)
{
    OLED_Clear();
    OLED_Printf(0, 0, OLED_8X16, "SET:%s", ThresholdSetting_GetItemName(g_current_index));

    if (g_mode == THRESHOLD_SETTING_WAIT_CONFIRM)
    {
        OLED_Printf(0, 16, OLED_8X16, "->%d",
                    ThresholdSetting_GetCurrentValue(g_current_index));
        OLED_Printf(0, 32, OLED_8X16, "K1:Edit K2/3:Sel");
        OLED_Printf(0, 48, OLED_8X16, "K4:Exit");
    }
    else if (g_mode == THRESHOLD_SETTING_EDIT)
    {
        OLED_Printf(0, 16, OLED_8X16, "%d<-",
                    ThresholdSetting_GetCurrentValue(g_current_index));
        OLED_Printf(0, 32, OLED_8X16, "K2:+ K3:-");
        OLED_Printf(0, 48, OLED_8X16, "K1:OK K4:Cancel");
    }

    OLED_Update();
}
