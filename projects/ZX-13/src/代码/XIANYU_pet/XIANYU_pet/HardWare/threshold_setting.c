#include "threshold_setting.h"
#include "OLED.h"
#include "key.h"

// ================== 模块内部状态 ==================
static ThresholdItemConfig *g_items = NULL;                    ///< 阈值配置数组
static int *g_current_values = NULL;                           ///< 当前阈值值数组
static uint8_t g_item_count = 0;                               ///< 阈值项数量
static ThresholdSettingMode g_mode = THRESHOLD_SETTING_NORMAL; ///< 模块当前模式
static uint8_t g_current_index = 0;                            ///< 当前选中的阈值项索引
static int g_adjust_value = 0;                                 ///< 调整值（1:增加, -1:减少）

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
 * @note 限制最大支持16个阈值项，避免内存溢出
 */
void ThresholdSetting_Init(ThresholdItemConfig *config, uint8_t count)
{
    g_items = config;
    g_item_count = count;

    // 限制最大支持项数 (避免内存溢出)
    if (count > 16)
        count = 16; // 16是安全上限

    // 静态分配当前值数组 (避免动态内存)
    static int static_values[16];
    g_current_values = static_values;

    // 初始化当前值为默认值
    for (uint8_t i = 0; i < count; i++)
    {
        g_current_values[i] = config[i].default_value;
    }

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
 * @param key1_state KEY1按键状态
 * @param key2_state KEY2按键状态
 */
void ThresholdSetting_HandleKey(uint8_t key1_state, uint8_t key2_state)
{
    switch (g_mode)
    {
    case THRESHOLD_SETTING_NORMAL:
        // 两个按键长按进入设置
        if (Key_Check(key1_state, KEY_LONG) && Key_Check(key2_state, KEY_LONG))
        {
            ThresholdSetting_Enter();
        }
        break;

    case THRESHOLD_SETTING_WAIT_CONFIRM:
        // 长按KEY2退出设置
        if (Key_Check(key2_state, KEY_LONG))
        {
            ThresholdSetting_Exit();
        }
        // KEY1单击切换阈值项
        else if (Key_Check(key1_state, KEY_SINGLE))
        {
            g_current_index = (g_current_index + 1) % g_item_count;
        }
        // KEY2单击进入编辑模式
        else if (Key_Check(key2_state, KEY_SINGLE))
        {
            g_mode = THRESHOLD_SETTING_EDIT;
        }
        break;

    case THRESHOLD_SETTING_EDIT:
        // KEY1长按返回等待确认
        if (Key_Check(key1_state, KEY_LONG))
        {
            g_mode = THRESHOLD_SETTING_WAIT_CONFIRM;
        }
        // KEY2单击增加阈值
        else if (Key_Check(key2_state, KEY_SINGLE))
        {
            g_adjust_value = 5; // 每次增加5
        }
        // KEY1单击减少阈值
        else if (Key_Check(key1_state, KEY_SINGLE))
        {
            g_adjust_value = -5; // 每次减少5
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
    OLED_Printf(0, 0, OLED_8X16, "阈值设置:");

    if (g_mode == THRESHOLD_SETTING_WAIT_CONFIRM)
    {
        OLED_Printf(0, 16, OLED_8X16, "%s:%d<-",
                    ThresholdSetting_GetItemName(g_current_index),
                    ThresholdSetting_GetCurrentValue(g_current_index));
        OLED_Printf(0, 32, OLED_8X16, "K1:切换  K2:调整");
    }
    else
    {
        OLED_Printf(0, 16, OLED_8X16, "%s:%d",
                    ThresholdSetting_GetItemName(g_current_index),
                    ThresholdSetting_GetCurrentValue(g_current_index));
        OLED_Printf(0, 32, OLED_8X16, "KEY1:减 KEY2:加");
    }

    if (g_mode == THRESHOLD_SETTING_WAIT_CONFIRM)
    {
        OLED_Printf(0, 48, OLED_8X16, "长按KEY2:退出");
    }
    else
    {
        OLED_Printf(0, 48, OLED_8X16, "长按KEY1:返回");
    }

    OLED_Update();
}
