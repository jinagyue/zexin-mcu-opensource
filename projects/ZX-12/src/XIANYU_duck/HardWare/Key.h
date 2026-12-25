#ifndef __KEY_H
#define __KEY_H

#include "main.h"

#define KEY_COUNT 2

#define KEY_1 0
#define KEY_2 1
#define KEY_3 2
#define KEY_4 3

#define KEY_HOLD 0x01
#define KEY_DOWN 0x02
#define KEY_UP 0x04
#define KEY_SINGLE 0x08
#define KEY_DOUBLE 0x10
#define KEY_LONG 0x20
#define KEY_REPEAT 0x40

#define key_1_GPIOx GPIOA
#define key_1_GPIO_Pin GPIO_PIN_0

#define key_2_GPIOx GPIOA
#define key_2_GPIO_Pin GPIO_PIN_1

#define key_3_GPIOx GPIOA
#define key_3_GPIO_Pin GPIO_PIN_8

#define key_4_GPIOx GPIOC
#define key_4_GPIO_Pin GPIO_PIN_13

#define key_1() HAL_GPIO_ReadPin(key_1_GPIOx, key_1_GPIO_Pin)
#define key_2() HAL_GPIO_ReadPin(key_2_GPIOx, key_2_GPIO_Pin)
#define key_3() HAL_GPIO_ReadPin(key_3_GPIOx, key_3_GPIO_Pin)
#define key_4() HAL_GPIO_ReadPin(key_4_GPIOx, key_4_GPIO_Pin)

void Key_Init(void);
uint8_t Key_Check(uint8_t n, uint8_t Flag);
void Key_Tick(void);
void key_Call(void);

// ================== 阈值代码区域（用户可自由修改） ==================
#include "stdint.h"

// ================== 阈值配置区域（用户可自由修改） ==================
// 1. 修改阈值项数量
#define THRESHOLD_ITEM_COUNT 6

// 2. 修改阈值项名称（按顺序填写）
#define THRESHOLD_ITEM_NAMES { \
    "CO2上限",                 \
    "NH3上限",                 \
    "温度下限",                \
    "温度上限",                \
    "湿度下限",                \
    "湿度上限"}

// 3. 修改阈值范围（可选，不修改则使用默认值）
#define THRESHOLD_MIN_CO2 500
#define THRESHOLD_MAX_CO2 2000
#define THRESHOLD_MIN_NH3 10
#define THRESHOLD_MAX_NH3 100
#define THRESHOLD_MIN_TEMP 0
#define THRESHOLD_MAX_TEMP 50
#define THRESHOLD_MIN_HUMID 0
#define THRESHOLD_MAX_HUMID 100

// ================== 模块接口定义 ==================
typedef enum
{
    THRESHOLD_SETTING_NORMAL = 0,   // 正常模式
    THRESHOLD_SETTING_WAIT_CONFIRM, // 等待确认进入设置
    THRESHOLD_SETTING_EDIT          // 阈值编辑模式
} ThresholdSettingMode;

// 初始化阈值设置模块
void ThresholdSetting_Init(void);

// 进入阈值设置模式
void ThresholdSetting_Enter(void);

// 退出阈值设置模式
void ThresholdSetting_Exit(void);

// 获取当前设置的阈值项索引
uint8_t ThresholdSetting_GetCurrentIndex(void);

// 获取当前阈值项名称
const char *ThresholdSetting_GetItemName(uint8_t index);

// 获取当前阈值项的当前值
int ThresholdSetting_GetCurrentValue(uint8_t index);

// 设置当前阈值项的值
void ThresholdSetting_SetCurrentValue(uint8_t index, int value);

// 处理按键事件（需在主循环中调用）
void ThresholdSetting_HandleKey(uint8_t key1_state, uint8_t key2_state);

// 检查是否需要调整阈值（返回+1/-1，0表示无调整）
int ThresholdSetting_NeedAdjust(void);

// 显示阈值设置界面（需由外部调用）
void ThresholdSetting_Display(void);

#endif
