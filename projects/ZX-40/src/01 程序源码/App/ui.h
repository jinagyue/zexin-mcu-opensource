/**
 * @file ui.h
 * @brief 定义主界面和设置页共享的显示状态。
 * @details 设置期间只编辑参数副本。
 * @note 页号零表示正常运行。
 */
#ifndef UI_H
#define UI_H
#include "lighting.h"
#include "devices.h"
typedef struct {
    Config edit;
    unsigned page, failed, presence; /* 仅用于主页的活动指示 */
    unsigned alarms, popup, inverted, luxReady, online;
    uint32_t opened, rotated, lastMotion;
} Panel;
/** @brief 更新报警轮换及闪烁状态，画面需要立即重绘时返回非零。 */
int Panel_Update(Panel *p,Light *s,uint32_t now,int online);
/** @brief 返回蜂鸣器本拍是否需要鸣叫，不改变保护锁定。 */
int Panel_Beep(const Panel *p,const Light *s,uint32_t now);
/** @brief 按当前界面选择更新 OLED 画布。 */
void Paint(const Panel *p,const Light *s,const Readings *r);
#endif
