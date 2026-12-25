#include "OLED_Menu.h"
#include "OLED.h"
#include "math.h"
#include "string.h"
#include <stdlib.h>
// 菜单全局变量
uint8_t current_level = 0;       // 当前菜单层级：0-主菜单，1-二级菜单，2-三级菜单
uint8_t current_index[3] = {0};  // 当前选中索引数组：[主菜单索引, 二级菜单索引, 三级菜单索引]
MenuItem *parent_stack[3] = {0}; // 父菜单指针堆栈，用于记录菜单导航路径
uint8_t stack_top = 0;           // 堆栈指针，指示当前堆栈深度
int8_t scroll_offset = 0;        // 滚动动画偏移量(像素)
uint32_t last_scroll_time = 0;   // 上次滚动时间
 uint8_t level_offset[] = {0, 0, 0}; // 各层级缩进像素值(主菜单0，二级16，三级32)
// 三级菜单定义 ---------------------------------------------------------------
// 三级菜单（设备设置）
static void apply_fan_pwm(void);
// 风扇控制参数
static uint8_t fan_pwm = 50; // 默认PWM值(0-100)

// PWM参数修改函数（增加刷新显示）
static void adjust_pwm_up(void)
{
    if (fan_pwm < 100)
    {
        fan_pwm += 5;
    }
}

static void adjust_pwm_down(void)
{
    if (fan_pwm > 0)
    {
        fan_pwm -= 5;
    }
}

// 三级菜单定义
static MenuItem third_level[8] = {
    {"风扇控制", NULL, 0, apply_fan_pwm},
    {"增加PWM", NULL, 0, adjust_pwm_up},
    {"减少PWM", NULL, 0, adjust_pwm_down},
    {"三级菜单4", NULL, 0, NULL},
    {"三级菜单5", NULL, 0, NULL},
    {"三级菜单6", NULL, 0, NULL},
    {"三级菜单7", NULL, 0, NULL},
    {"返回", NULL, 0, NULL}};

// 二级菜单定义
static MenuItem second_level[8] = {
    {"二级菜单1", third_level, 8, NULL},
    {"二级菜单2", third_level, 8, NULL},
    {"二级菜单3", third_level, 8, NULL},
    {"二级菜单4", third_level, 8, NULL},
    {"二级菜单5", third_level, 8, NULL},
    {"二级菜单6", third_level, 8, NULL},
    {"二级菜单7", third_level, 8, NULL},
    {"返回", NULL, 0, NULL}};

// 一级主菜单定义
MenuItem main_menu[8] = {
    {"设备状态", NULL, 0, NULL},
    {"风扇控制", second_level, 8, NULL},
    {"主菜单3", second_level, 8, NULL},
    {"主菜单4", second_level, 8, NULL},
    {"主菜单5", second_level, 8, NULL},
    {"主菜单6", second_level, 8, NULL},
    {"主菜单7", second_level, 8, NULL},
    {"系统设置", NULL, 0, NULL}};

// 应用PWM值到风扇（优化显示方式）
static void apply_fan_pwm(void)
{
    char buf[32];
    snprintf(buf, sizeof(buf), "风扇控制:%d%%", fan_pwm);
    ModifyMenuItem(third_level, 0, buf, NULL, 0, apply_fan_pwm);
    // Menu_Update(); // 强制刷新菜单显示
}

#define MAIN_MENU_NUM 8     // 主菜单固定8项
#define MAX_VISIBLE_ITEMS 4 // 每屏显示4项（支持8项菜单的滚动显示）

// 修改任意层级菜单项
void ModifyMenuItem(MenuItem menu[], uint8_t index, const char *newName,
                    MenuItem *newChild, uint8_t newChildNum,
                    void (*newAction)(void))
{
    // 检查参数有效性
    if (menu == NULL)
        return;

    // 检查索引是否合法
    if (index < sizeof(third_level) / sizeof(MenuItem)) // 使用数组长度检查
    {
        // 如果提供了新名称
        if (newName != NULL)
        {
            // 安全拷贝，防止溢出
            strncpy(menu[index].name, newName, sizeof(menu[index].name) - 1);
            // 确保字符串以空字符结尾
            menu[index].name[sizeof(menu[index].name) - 1] = '\0';
        }
        // 设置新的子菜单项
        menu[index].child = newChild;
        // 设置新的子菜单项数量
        menu[index].child_num = newChildNum;
        // 设置新的操作函数
        menu[index].action = newAction;
    }
}

// 菜单显示函数
void Menu_Show(void)
{
    MenuItem *current_menu;               // 当前显示的菜单指针
    uint8_t num_items;                    // 当前菜单项数量
   

    OLED_Clear(); // 清屏

    // 获取当前菜单数据
    if (current_level == 0)
    {
        current_menu = main_menu;

        num_items = MAIN_MENU_NUM;
    }
    else
    {
        current_menu = parent_stack[stack_top - 1]->child;
        num_items = parent_stack[stack_top - 1]->child_num;
    }

    uint8_t current_idx = current_index[current_level];
    uint8_t start_idx = 0;

    // 计算起始显示索引（支持滚动）
    if (num_items > MAX_VISIBLE_ITEMS)
    {
        if (current_idx > MAX_VISIBLE_ITEMS - 1)
        {
            start_idx = current_idx - (MAX_VISIBLE_ITEMS - 1);
            if (start_idx + MAX_VISIBLE_ITEMS > num_items)
            {
                start_idx = num_items - MAX_VISIBLE_ITEMS;
            }
        }
    }

    uint8_t font_h = 16;
    uint8_t start_y = 0;

    // 仅绘制可视项(最多MAX_VISIBLE_ITEMS个)
    for (uint8_t i = 0; i < MAX_VISIBLE_ITEMS; i++)
    {
        uint8_t item_idx = start_idx + i; // 计算实际菜单项索引
        if (item_idx >= num_items)        // 超出范围则终止
            break;

        // 计算当前项Y坐标(添加平滑滚动偏移)
        uint8_t y = start_y + i * font_h;

        // 如果是选中项且正在滚动，添加动画偏移
        if (item_idx == current_idx && scroll_offset != 0)
        {
            y += scroll_offset;
        }

        // 显示菜单文本(带层级缩进)
        OLED_ShowString(8 + level_offset[current_level], y, current_menu[item_idx].name, OLED_8X16);

        // 反转选中项(高亮显示当前选中项)
        if (item_idx == current_idx)
        {
            uint8_t len = strlen(current_menu[item_idx].name);
            // 修复反转区域计算
            OLED_ReverseArea(8 + level_offset[current_level], y, len * 8, font_h); // 正确的参数数量
        }
    }
}

// 进入子菜单函数
// 功能：处理进入子菜单逻辑，执行当前菜单项动作或进入子菜单
void Menu_EnterSub(void)
{
    MenuItem *current_item = NULL; // 当前选中菜单项指针

    // 获取当前选中菜单项
    // 如果当前层级为0，表示在主菜单中
    if (current_level == 0)
    {
        current_item = &main_menu[current_index[0]]; // 获取主菜单中的当前选中项
    }
    else
    {
        current_item = &parent_stack[stack_top - 1]->child[current_index[current_level]]; // 从父菜单中获取当前选中项
    }

    // 优先执行action
    // 如果当前选中项有action函数，则调用该函数
    if (current_item->action)
    {
        current_item->action(); // 无参数调用
    }
    // 若无action但有子菜单，进入子菜单
    else if (current_item->child && current_item->child_num > 0)
    {
        parent_stack[stack_top++] = current_item; // 将当前选中项压入父菜单栈
        current_level++;                          // 当前层级加1
        current_index[current_level] = 0;         // 设置当前层级中的选中项索引为0
    }
}

// 返回上级菜单函数
// 功能：从当前子菜单返回到上一级菜单
// 注意：只在当前不是主菜单时有效
void Menu_Back(void)
{
    if (current_level > 0) // 确保不是主菜单
    {
        // 弹出父菜单堆栈：堆栈指针减1，菜单层级减1
        stack_top--;
        current_level--;
    }
}
// 菜单更新函数
// 功能：刷新菜单显示（通常在按键操作后调用）
// 流程：清屏 -> 显示菜单 -> 更新OLED显示
void Menu_Update(void)
{
    // 处理滚动动画（加速版）
    if (scroll_offset != 0)
    {
        uint32_t now = HAL_GetTick();
        if (now - last_scroll_time > 5) // 25ms更新一次动画（原50ms）
        {
            if (scroll_offset > 0)
                scroll_offset -= 4; // 向上滚动速度x2（原2）
            else if (scroll_offset < 0)
                scroll_offset += 4; // 向下滚动速度x2（原2）

            if (abs(scroll_offset) < 4) // 接近0时停止
                scroll_offset = 0;

            last_scroll_time = now;
        }
    }

    OLED_Clear();  // 清除屏幕内容
    Menu_Show();   // 重新绘制菜单
    OLED_Update(); // 更新OLED显示
}

// 按键处理示例（需根据实际输入设备实现）
// 按键处理函数
// 参数key: 'U'-上键, 'D'-下键, 'E'-确认键, 'B'-返回键
void Key_Handler(char key)
{
    switch (key)
    {
    case 'U':                                 // 上键 - 移动到上一个菜单项
        if (current_index[current_level] > 0) // 确保不超出最小索引
        {
            current_index[current_level]--;   // 当前层级索引减1
            scroll_offset = 16;               // 开始向上滚动动画
            last_scroll_time = HAL_GetTick(); // 记录滚动开始时间
        }
        break;

    case 'D': // 下键
        if (current_level == 0)
        {
            if (current_index[0] < MAIN_MENU_NUM - 1)
            {
                current_index[0]++;
                scroll_offset = -16; // 开始向下滚动动画
                last_scroll_time = HAL_GetTick();
            }
        }
        else
        {
            uint8_t max_index = parent_stack[stack_top - 1]->child_num - 1;
            if (current_index[current_level] < max_index)
            {
                current_index[current_level]++;
                scroll_offset = -16; // 开始向下滚动动画
                last_scroll_time = HAL_GetTick();
            }
        }
        break;

    case 'E': // 确认键 - 执行当前菜单项动作或进入子菜单
    {
        MenuItem *current_item;
        // 根据当前层级获取菜单项指针
        if (current_level == 0) // 主菜单层级
        {
            current_item = &main_menu[current_index[0]];
        }
        else // 子菜单层级
        {
            current_item = &parent_stack[stack_top - 1]->child[current_index[current_level]];
        }

        if (current_item->action) // 如果有动作函数
        {
            current_item->action(); // 执行无参数动作函数
        }
        // 如果没有动作但有子菜单则进入子菜单
        else if (current_item->child && current_item->child_num > 0)
        {
            parent_stack[stack_top++] = current_item; // 当前菜单压入堆栈
            current_level++;                          // 进入下一层级
            current_index[current_level] = 0;         // 重置子菜单选中索引
        }
        // 特殊处理"返回"菜单项
        else if (strcmp(current_item->name, "返回") == 0)
        {
            Menu_Back(); // 调用返回函数
        }
        break;
    }

    case 'B': // 返回键
        Menu_Back();
        break;
    }
    Menu_Update();
}

// 菜单系统初始化函数
// 功能：初始化菜单系统状态
// 包括：重置菜单层级、选中索引、父菜单堆栈和堆栈指针
// 最后调用Menu_Update()进行首次显示
void Menu_Init(void)
{
    current_level = 0;                               // 重置为主菜单层级
    memset(current_index, 0, sizeof(current_index)); // 清空选中索引
    memset(parent_stack, 0, sizeof(parent_stack));   // 清空父菜单堆栈
    stack_top = 0;                                   // 重置堆栈指针
    Menu_Update();                                   // 更新显示初始菜单
}
