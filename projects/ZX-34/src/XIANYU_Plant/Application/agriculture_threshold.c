#include "agriculture_threshold.h"               /* 温湿度高低阈值业务接口 */

#include "Key.h"                                 /* 阈值设置使用四个按键 */
#include "threshold_setting.h"                   /* 通用阈值设置与 Flash 保存模块 */

typedef enum
{
    AGRI_THRESHOLD_TEMP_HIGH = 0,                 /* 高温阈值配置项索引 */
    AGRI_THRESHOLD_TEMP_LOW,                      /* 低温阈值配置项索引 */
    AGRI_THRESHOLD_HUMI_HIGH,                     /* 高湿度阈值配置项索引 */
    AGRI_THRESHOLD_HUMI_LOW,                      /* 低湿度阈值配置项索引 */
    AGRI_THRESHOLD_COUNT                          /* 配置项总数量 */
} agriculture_threshold_index_t;

static ThresholdItemConfig s_threshold_items[AGRI_THRESHOLD_COUNT] = {
    {"T_High", 30, -20, 50, 1, AGRI_THRESHOLD_TEMP_LOW, 1},   /* 高温阈值：默认 30，范围 -20~50，且不低于低温阈值 */
    {"T_Low", 18, -20, 50, 1, AGRI_THRESHOLD_TEMP_HIGH, 0},   /* 低温阈值：默认 18，范围 -20~50，且不高于高温阈值 */
    {"H_High", 80, 20, 90, 1, AGRI_THRESHOLD_HUMI_LOW, 1},    /* 高湿阈值：默认 80，范围 20~90，且不低于低湿阈值 */
    {"H_Low", 40, 20, 90, 1, AGRI_THRESHOLD_HUMI_HIGH, 0},    /* 低湿阈值：默认 40，范围 20~90，且不高于高湿阈值 */
};

static void agriculture_threshold_sync_to_globals(void)
{
    g_temp_high_c = (float)ThresholdSetting_GetCurrentValue(AGRI_THRESHOLD_TEMP_HIGH); /* 同步高温阈值 */
    g_temp_low_c = (float)ThresholdSetting_GetCurrentValue(AGRI_THRESHOLD_TEMP_LOW);   /* 同步低温阈值 */
    g_humi_high_percent = (uint8_t)ThresholdSetting_GetCurrentValue(AGRI_THRESHOLD_HUMI_HIGH); /* 同步高湿阈值 */
    g_humi_low_percent = (uint8_t)ThresholdSetting_GetCurrentValue(AGRI_THRESHOLD_HUMI_LOW);   /* 同步低湿阈值 */
}

void agriculture_threshold_init(void)
{
    ThresholdSetting_Init(s_threshold_items, AGRI_THRESHOLD_COUNT); /* 注册四个阈值项，并从 Flash 尝试恢复 */
    agriculture_threshold_sync_to_globals();                        /* 将通用模块中的值同步到业务全局变量 */
}

void agriculture_threshold_process_keys(void)
{
    int adjust_value;                             /* 本轮按键产生的增减量 */
    uint8_t current_index;                        /* 当前正在编辑的阈值索引 */

    ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4); /* 交给通用设置状态机处理按键 */
    adjust_value = ThresholdSetting_NeedAdjust();            /* 读取是否需要调整当前值 */
    if (adjust_value != 0)                        /* 按键产生了加减动作 */
    {
        current_index = ThresholdSetting_GetCurrentIndex();  /* 获取当前光标所在配置项 */
        ThresholdSetting_SetCurrentValue(current_index,
                                         ThresholdSetting_GetCurrentValue(current_index) + adjust_value); /* 写回新值 */
    }

    agriculture_threshold_sync_to_globals();      /* 每轮同步，保证控制层立刻使用最新阈值 */
}

void agriculture_threshold_apply_command(const agriculture_command_t *command, uint8_t save_to_flash)
{
    uint8_t changed = 0U;                         /* 标记串口命令是否修改了阈值 */

    if (command == NULL)                          /* 防止空指针访问 */
    {
        return;                                  /* 命令无效，直接退出 */
    }

    if (command->temp_high_present != 0U)         /* 串口下发了高温阈值 */
    {
        ThresholdSetting_SetCurrentValue(AGRI_THRESHOLD_TEMP_HIGH, (int)command->temp_high_c); /* 更新高温阈值 */
        changed = 1U;                             /* 标记发生修改 */
    }

    if (command->temp_low_present != 0U)          /* 串口下发了低温阈值 */
    {
        ThresholdSetting_SetCurrentValue(AGRI_THRESHOLD_TEMP_LOW, (int)command->temp_low_c); /* 更新低温阈值 */
        changed = 1U;                             /* 标记发生修改 */
    }

    if (command->humi_high_present != 0U)         /* 串口下发了高湿阈值 */
    {
        ThresholdSetting_SetCurrentValue(AGRI_THRESHOLD_HUMI_HIGH, (int)command->humi_high_percent); /* 更新高湿阈值 */
        changed = 1U;                             /* 标记发生修改 */
    }

    if (command->humi_low_present != 0U)          /* 串口下发了低湿阈值 */
    {
        ThresholdSetting_SetCurrentValue(AGRI_THRESHOLD_HUMI_LOW, (int)command->humi_low_percent); /* 更新低湿阈值 */
        changed = 1U;                             /* 标记发生修改 */
    }

    if ((changed != 0U) && (save_to_flash != 0U)) /* 如果有修改且允许掉电保存 */
    {
        (void)ThresholdSetting_SaveToFlash();     /* 写入 Flash，保证重启后仍然有效 */
    }

    agriculture_threshold_sync_to_globals();      /* 修改后同步到控制层使用的全局变量 */
}

uint8_t agriculture_threshold_is_active(void)
{
    return (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL) ? 1U : 0U; /* 非普通模式即正在设置 */
}

void agriculture_threshold_render(void)
{
    ThresholdSetting_Display();                   /* 复用通用阈值模块的 OLED 设置界面 */
}
