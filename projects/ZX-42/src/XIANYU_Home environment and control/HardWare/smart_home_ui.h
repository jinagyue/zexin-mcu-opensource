#ifndef SMART_HOME_UI_H
#define SMART_HOME_UI_H

#include "smart_home_control.h"

/* 根据当前系统状态刷新 OLED 界面 */
void smart_home_ui_render(const smart_home_state_t *state);

#endif /* SMART_HOME_UI_H */
