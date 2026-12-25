#include "agriculture_threshold.h"                    /* 农业阈值业务接口 */

#include "Key.h"                                      /* 阈值设置复用四个按键 */
#include "threshold_setting.h"                        /* 通用阈值设置/Flash 保存模块 */

typedef enum                                           /* 阈值配置表索引 */
{
    AGRI_THRESHOLD_AIR_TEMP_HIGH = 0,                  /* 空气高温阈值 */
    AGRI_THRESHOLD_AIR_TEMP_LOW,                       /* 空气低温阈值 */
    AGRI_THRESHOLD_UV_HIGH,                            /* 紫外线阈值 */
    AGRI_THRESHOLD_RAIN_HIGH,                          /* 暴雨阈值 */
    AGRI_THRESHOLD_SOIL_LOW,                           /* 土壤缺水阈值 */
    AGRI_THRESHOLD_WIND_HIGH,                          /* 大风阈值 */
    AGRI_THRESHOLD_COUNT                               /* 阈值项数量 */
} agriculture_threshold_index_t;

static ThresholdItemConfig s_threshold_items[AGRI_THRESHOLD_COUNT] = { /* 通用阈值模块配置表 */
    {"AirHi", 38, 20, 60, 1, AGRI_THRESHOLD_AIR_TEMP_LOW, 1},  /* 高温：默认38，范围20~60，需高于低温 */
    {"AirLo", 0, -20, 25, 1, AGRI_THRESHOLD_AIR_TEMP_HIGH, 0},  /* 低温：默认0，范围-20~25，需低于高温 */
    {"UVHi", 8, 1, 11, 1, -1, 1},                              /* 紫外线：默认8，范围1~11 */
    {"RainHi", 80, 10, 100, 5, -1, 1},                          /* 暴雨：默认80%，步进5 */
    {"SoilLo", 25, 0, 80, 5, -1, 0},                            /* 缺水：默认25%，步进5 */
    {"WindHi", 12, 1, 30, 1, -1, 1},                            /* 大风：默认12m/s，范围1~30 */
};

static void agriculture_threshold_sync_to_globals(void)          /* 将阈值模块当前值同步到业务全局变量 */
{
    g_air_temp_high_c = (float)ThresholdSetting_GetCurrentValue(AGRI_THRESHOLD_AIR_TEMP_HIGH); /* 同步高温阈值 */
    g_air_temp_low_c = (float)ThresholdSetting_GetCurrentValue(AGRI_THRESHOLD_AIR_TEMP_LOW);   /* 同步低温阈值 */
    g_uv_high_index = (uint8_t)ThresholdSetting_GetCurrentValue(AGRI_THRESHOLD_UV_HIGH);       /* 同步紫外线阈值 */
    g_rain_high_percent = (uint8_t)ThresholdSetting_GetCurrentValue(AGRI_THRESHOLD_RAIN_HIGH); /* 同步暴雨阈值 */
    g_soil_low_percent = (uint8_t)ThresholdSetting_GetCurrentValue(AGRI_THRESHOLD_SOIL_LOW);   /* 同步缺水阈值 */
    g_wind_high_ms = (float)ThresholdSetting_GetCurrentValue(AGRI_THRESHOLD_WIND_HIGH);        /* 同步大风阈值 */
}

void agriculture_threshold_init(void)                         /* 初始化阈值设置业务 */
{
    ThresholdSetting_Init(s_threshold_items, AGRI_THRESHOLD_COUNT); /* 注册阈值表 */
    agriculture_threshold_sync_to_globals();                       /* 将初始值同步到全局变量 */
}

void agriculture_threshold_process_keys(void)                /* 处理阈值设置按键 */
{
    int adjust_value;                                        /* 通用模块返回的本次数值调整量 */
    uint8_t current_index;                                   /* 当前正在编辑的阈值索引 */

    ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);  /* 将四个按键交给通用阈值模块 */
    adjust_value = ThresholdSetting_NeedAdjust();            /* 查询是否需要增减当前值 */
    if (adjust_value != 0)                                   /* 有增减请求 */
    {
        current_index = ThresholdSetting_GetCurrentIndex();  /* 获取当前阈值项 */
        ThresholdSetting_SetCurrentValue(current_index,
                                         ThresholdSetting_GetCurrentValue(current_index) + adjust_value); /* 应用增减 */
    }

    agriculture_threshold_sync_to_globals();                 /* 每轮同步，保证控制层用最新阈值 */
}

void agriculture_threshold_apply_command(const agriculture_command_t *command, uint8_t save_to_flash) /* 应用远程阈值命令 */
{
    uint8_t changed = 0U;                                    /* 标记本次是否修改了阈值 */

    if (command == NULL)                                     /* 空命令保护 */
    {
        return;
    }

    if (command->air_temp_high_present != 0U)                /* 远程修改高温阈值 */
    {
        ThresholdSetting_SetCurrentValue(AGRI_THRESHOLD_AIR_TEMP_HIGH, (int)command->air_temp_high_c); /* 写入阈值模块 */
        changed = 1U;                                        /* 标记已变化 */
    }
    if (command->air_temp_low_present != 0U)                 /* 远程修改低温阈值 */
    {
        ThresholdSetting_SetCurrentValue(AGRI_THRESHOLD_AIR_TEMP_LOW, (int)command->air_temp_low_c);
        changed = 1U;
    }
    if (command->uv_high_present != 0U)                      /* 远程修改紫外线阈值 */
    {
        ThresholdSetting_SetCurrentValue(AGRI_THRESHOLD_UV_HIGH, (int)command->uv_high_index);
        changed = 1U;
    }
    if (command->rain_high_present != 0U)                    /* 远程修改暴雨阈值 */
    {
        ThresholdSetting_SetCurrentValue(AGRI_THRESHOLD_RAIN_HIGH, (int)command->rain_high_percent);
        changed = 1U;
    }
    if (command->soil_low_present != 0U)                     /* 远程修改土壤缺水阈值 */
    {
        ThresholdSetting_SetCurrentValue(AGRI_THRESHOLD_SOIL_LOW, (int)command->soil_low_percent);
        changed = 1U;
    }
    if (command->wind_high_present != 0U)                    /* 远程修改大风阈值 */
    {
        ThresholdSetting_SetCurrentValue(AGRI_THRESHOLD_WIND_HIGH, (int)command->wind_high_ms);
        changed = 1U;
    }

    if ((changed != 0U) && (save_to_flash != 0U))            /* 有变化且允许掉电保存 */
    {
        (void)ThresholdSetting_SaveToFlash();               /* 写入 Flash 保存阈值 */
    }

    agriculture_threshold_sync_to_globals();                 /* 修改后同步到业务变量 */
}

uint8_t agriculture_threshold_is_active(void)                /* 判断是否处于阈值设置界面 */
{
    return (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL) ? 1U : 0U; /* 非普通模式即阈值设置中 */
}

void agriculture_threshold_render(void)                      /* 渲染阈值设置界面 */
{
    ThresholdSetting_Display();                              /* 调用通用阈值模块显示函数 */
}
