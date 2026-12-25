#ifndef __Menu_H
#define __Menu_H

#include "main.h"
// 全局变量，用于显示功率设置提示
extern uint8_t show_power_set;
extern uint8_t current_power_level;
// 菜单结构体定义
typedef struct MenuItem
{
  char name[32];          // 扩展至32字节以容纳较长字符串
  struct MenuItem *child; // 子菜单数组
  uint8_t child_num;      // 子菜单数量
  void (*action)(void);   // 无参数函数
} MenuItem;

// 菜单显示函数
void Menu_Show(void);

// 进入子菜单
void Menu_EnterSub(void);
// 返回上级菜单
void Menu_Back(void);

// 菜单更新函数（需在按键扫描后调用）
void Menu_Update(void);
// 按键处理示例（需根据实际输入设备实现）
void Key_Handler(char key);
// 修改任意层级菜单项
void ModifyMenuItem(MenuItem *menu, uint8_t index, const char *newName,
                    MenuItem *newChild, uint8_t newChildNum,
                    void (*newAction)(void));

// 仅修改主菜单项(保持向后兼容)
void ModifyMainMenuItem(uint8_t index, const char *newName,
                        MenuItem *newChild, uint8_t newChildNum,
                        void (*newAction)(void));
// 菜单系统初始化
void Menu_Init(void);
#endif
