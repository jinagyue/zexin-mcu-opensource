#include "smart_home_threshold.h"

#include "Key.h"
#include "threshold_setting.h"

typedef enum
{
    SMART_HOME_THRESHOLD_TEMP_HIGH = 0, /* 温度高阈值索引 */
    SMART_HOME_THRESHOLD_HUMI_HIGH,     /* 湿度高阈值索引 */
    SMART_HOME_THRESHOLD_LIGHT_LOW,     /* 光照低阈值索引 */
    SMART_HOME_THRESHOLD_MQ2_CONTROL,   /* MQ2 联动阈值索引 */
    SMART_HOME_THRESHOLD_COUNT          /* 阈值项总数 */
} smart_home_threshold_index_t;

/* 固定阈值项定义：本工程按键功能写死，不做运行时重映射 */
static ThresholdItemConfig s_threshold_items[SMART_HOME_THRESHOLD_COUNT] = {
    /* 名称、默认值、最小值、最大值、步进、关联项、是否为上限 */
    {"TempHi", 30, 15, 45, 1, -1, 1},
    {"HumiHi", 75, 40, 95, 1, -1, 1},
    {"LightL", 120, 10, 5000, 10, -1, 0},
    {"MQ2Ctl", 300, 50, 5000, 10, -1, 1},
};

static void smart_home_threshold_sync_to_state(home_threshold_config_t *thresholds)
{
    if (thresholds == NULL)
    {
        return;
    }

    /* 这一层负责把通用阈值模块中的整数值同步到业务态结构体中。
     * 控制层和显示层以后只读取 business state，不直接依赖 threshold_setting 的内部数组。 */
    thresholds->temperature_high_c =
        (float)ThresholdSetting_GetCurrentValue(SMART_HOME_THRESHOLD_TEMP_HIGH);
    thresholds->humidity_high_percent =
        (float)ThresholdSetting_GetCurrentValue(SMART_HOME_THRESHOLD_HUMI_HIGH);
    thresholds->light_low_lux =
        (uint16_t)ThresholdSetting_GetCurrentValue(SMART_HOME_THRESHOLD_LIGHT_LOW);
    thresholds->mq2_control_ppm =
        (float)ThresholdSetting_GetCurrentValue(SMART_HOME_THRESHOLD_MQ2_CONTROL);
    thresholds->presence_hold_ms = 30000U;
}

void smart_home_threshold_init(home_threshold_config_t *thresholds)
{
    /* 初始化阈值模块：
     * 1. 注册阈值项配置表
     * 2. 自动尝试从 Flash 恢复上次保存值
     * 3. 把结果同步到当前运行态 */
    ThresholdSetting_Init(s_threshold_items, SMART_HOME_THRESHOLD_COUNT);
    smart_home_threshold_sync_to_state(thresholds);
}

void smart_home_threshold_process_keys(home_threshold_config_t *thresholds)
{
    int adjust_value;
    uint8_t current_index;

    /* 固定按键功能：
     * KEY1 长按进入设置，单击确认/编辑
     * KEY2 上翻或增加
     * KEY3 下翻或减少
     * KEY4 退出或取消
     */
    ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);
    adjust_value = ThresholdSetting_NeedAdjust();
    if (adjust_value != 0)
    {
        /* 若阈值模块检测到“加/减”意图，这里再把变化真正写入当前焦点项。 */
        current_index = ThresholdSetting_GetCurrentIndex();
        ThresholdSetting_SetCurrentValue(current_index,
                                         ThresholdSetting_GetCurrentValue(current_index) + adjust_value);
    }

    /* 无论当前是否真的发生了调节，都将 RAM 中的运行态阈值刷新一遍，
     * 这样控制层始终使用最新值。 */
    smart_home_threshold_sync_to_state(thresholds);
}

void smart_home_threshold_apply_command(const home_command_t *command,
                                        home_threshold_config_t *thresholds)
{
    uint8_t threshold_changed = 0U;

    if (command == NULL)
    {
        return;
    }

    /* APP/串口命令可以像本地按键一样修改阈值；
     * 每个字段独立判断，允许上位机只改其中一项。 */
    if (command->temperature_high_present != 0U)
    {
        ThresholdSetting_SetCurrentValue(SMART_HOME_THRESHOLD_TEMP_HIGH,
                                         (int)command->temperature_high_c);
        threshold_changed = 1U;
    }

    if (command->humidity_high_present != 0U)
    {
        ThresholdSetting_SetCurrentValue(SMART_HOME_THRESHOLD_HUMI_HIGH,
                                         (int)command->humidity_high_percent);
        threshold_changed = 1U;
    }

    if (command->light_low_present != 0U)
    {
        ThresholdSetting_SetCurrentValue(SMART_HOME_THRESHOLD_LIGHT_LOW,
                                         (int)command->light_low_lux);
        threshold_changed = 1U;
    }

    if (command->mq2_control_present != 0U)
    {
        ThresholdSetting_SetCurrentValue(SMART_HOME_THRESHOLD_MQ2_CONTROL,
                                         (int)command->mq2_control_ppm);
        threshold_changed = 1U;
    }

    if (threshold_changed != 0U)
    {
        /* 只有真的发生阈值修改时才执行 Flash 写入，减少擦写次数。 */
        (void)ThresholdSetting_SaveToFlash();
    }

    smart_home_threshold_sync_to_state(thresholds);
}

uint8_t smart_home_threshold_is_active(void)
{
    /* 只要阈值模块不在 NORMAL 状态，说明 OLED/按键都应切到设置界面。 */
    return (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL) ? 1U : 0U;
}

void smart_home_threshold_render(void)
{
    /* 直接复用通用阈值模块的 OLED 渲染逻辑。 */
    ThresholdSetting_Display();
}
