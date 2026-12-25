/**
 * @file Key.h
 * @brief 定义四键事件及状态查询接口。
 * @details 移植自 XIANYU_Home environment and control 的 HardWare 模块。
 * @note 按实际面板顺序使用板级接口。
 */
#ifndef LIGHT_KEY_H
#define LIGHT_KEY_H
#include <stdint.h>
#define KEY_COUNT 4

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

/** @brief 读取指定键事件并清除一次性标识。 */
uint8_t Key_Check(uint8_t n,uint8_t Flag);
/** @brief 每毫秒推进一次消抖、长按和连发状态机。 */
void Key_Tick(void);
#endif
