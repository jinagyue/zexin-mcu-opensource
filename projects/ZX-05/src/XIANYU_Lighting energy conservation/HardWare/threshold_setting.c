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

static HAL_StatusTypeDef Flash_ErasePage(uint32_t page_addr)
{
    FLASH_EraseInitTypeDef erase;
    uint32_t page_error = 0;

    erase.TypeErase = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = page_addr;
    erase.NbPages = 1;

    return HAL_FLASHEx_Erase(&erase, &page_error);
}

int ThresholdSetting_SaveToFlash(void)
{
    uint32_t addr = THRESHOLD_FLASH_ADDR;
    HAL_StatusTypeDef status;

    HAL_FLASH_Unlock();

    status = Flash_ErasePage(addr);
    if (status != HAL_OK)
    {
        HAL_FLASH_Lock();
        return -1;
    }

    uint32_t magic = THRESHOLD_FLASH_MAGIC;
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, magic);
    addr += 4;

    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, (uint32_t)g_item_count);
    addr += 4;

    for (uint8_t i = 0; i < g_item_count; i++)
    {
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, (uint32_t)g_current_values[i]);
        addr += 4;
    }

    HAL_FLASH_Lock();
    return 0;
}

int ThresholdSetting_LoadFromFlash(void)
{
    uint32_t addr = THRESHOLD_FLASH_ADDR;

    uint32_t magic = *(__IO uint32_t *)addr;
    if (magic != THRESHOLD_FLASH_MAGIC)
        return 1;

    addr += 4;

    uint32_t count = *(__IO uint32_t *)addr;
    if (count != g_item_count)
        return 1;

    addr += 4;

    for (uint8_t i = 0; i < g_item_count; i++)
    {
        int val = (int)(*(__IO uint32_t *)addr);
        addr += 4;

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
 * @brief 限制指定索引处的阈值在有效范围内，并处理高低阈值冲突
 */
static void clamp_threshold_value(uint8_t index)
{
    if (index >= g_item_count)
        return;

    // 1. 基础物理范围限制
    if (g_current_values[index] < g_items[index].min_value)
    {
        g_current_values[index] = g_items[index].min_value;
    }
    else if (g_current_values[index] > g_items[index].max_value)
    {
        g_current_values[index] = g_items[index].max_value;
    }

    // 2. 高低阈值防冲突约束
    int8_t linked_idx = g_items[index].link_index;
    if (linked_idx >= 0 && linked_idx < g_item_count) // 存在有效的关联项
    {
        if (g_items[index].is_upper)
        {
            // 当前是上限，必须大于等于下限
            if (g_current_values[index] < g_current_values[linked_idx])
            {
                g_current_values[index] = g_current_values[linked_idx];
            }
        }
        else
        {
            // 当前是下限，必须小于等于上限
            if (g_current_values[index] > g_current_values[linked_idx])
            {
                g_current_values[index] = g_current_values[linked_idx];
            }
        }
    }
}

/**
 * @brief 更新当前选中的阈值，确保其在有效范围内
 */
static void update_thresholds(void)
{
    if (g_current_index >= g_item_count)
        return;

    // 调用新增了防冲突逻辑的约束函数
    clamp_threshold_value(g_current_index);
}

uint8_t ThresholdSetting_GetItemCount(void)
{
    return g_item_count;
}

ThresholdSettingMode ThresholdSetting_GetMode(void)
{
    return g_mode;
}

// ================== 模块接口实现 ==================

void ThresholdSetting_Init(ThresholdItemConfig *config, uint8_t count)
{
    g_items = config;
    g_item_count = (count > THRESHOLD_MAX_ITEMS) ? THRESHOLD_MAX_ITEMS : count;

    for (uint8_t i = 0; i < g_item_count; i++)
    {
        g_current_values[i] = config[i].default_value;
    }

    ThresholdSetting_LoadFromFlash();

    g_mode = THRESHOLD_SETTING_NORMAL;
    g_current_index = 0;
    g_adjust_value = 0;
}

void ThresholdSetting_Enter(void)
{
    if (g_item_count == 0)
        return;

    g_mode = THRESHOLD_SETTING_WAIT_CONFIRM;
    g_current_index = 0;
}

void ThresholdSetting_Exit(void)
{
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
    clamp_threshold_value(index);
    update_thresholds();
}

void ThresholdSetting_HandleKey(uint8_t key1, uint8_t key2, uint8_t key3, uint8_t key4)
{
    switch (g_mode)
    {
    case THRESHOLD_SETTING_NORMAL:
        if (Key_Check(key1, KEY_LONG))
        {
            ThresholdSetting_Enter();
            Key_Check(key1, KEY_SINGLE);
            Key_Check(key1, KEY_UP);
        }
        break;

    case THRESHOLD_SETTING_WAIT_CONFIRM:
        if (Key_Check(key4, KEY_SINGLE))
        {
            ThresholdSetting_Exit();
        }
        else if (Key_Check(key1, KEY_SINGLE))
        {
            g_mode = THRESHOLD_SETTING_EDIT;
        }
        else if (Key_Check(key2, KEY_SINGLE) || Key_Check(key2, KEY_REPEAT))
        {
            g_current_index = (g_current_index + g_item_count - 1) % g_item_count;
        }
        else if (Key_Check(key3, KEY_SINGLE) || Key_Check(key3, KEY_REPEAT))
        {
            g_current_index = (g_current_index + 1) % g_item_count;
        }
        break;

    case THRESHOLD_SETTING_EDIT:
        if (Key_Check(key1, KEY_SINGLE))
        {
            g_mode = THRESHOLD_SETTING_WAIT_CONFIRM;
        }
        else if (Key_Check(key4, KEY_SINGLE))
        {
            g_mode = THRESHOLD_SETTING_WAIT_CONFIRM;
        }
        else if (Key_Check(key2, KEY_SINGLE) || Key_Check(key2, KEY_REPEAT))
        {
            g_adjust_value = 1;
        }
        else if (Key_Check(key3, KEY_SINGLE) || Key_Check(key3, KEY_REPEAT))
        {
            g_adjust_value = -1;
        }
        break;
    }
}

int ThresholdSetting_NeedAdjust(void)
{
    int ret = g_adjust_value;

    if (ret != 0 && g_current_index < g_item_count)
    {
        ret *= g_items[g_current_index].step;
    }

    g_adjust_value = 0;
    return ret;
}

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
