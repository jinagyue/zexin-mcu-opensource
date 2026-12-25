#include "OLED_Menue.h"

int clkflag = 1; // 首页时钟按键标志位，赋初值为1，光标一进来停在第一项

struct tm *now;
char message[200];
uint8_t KeyNum;
void Start_Countdown(int itemIndex);

// 定义活动菜单项
typedef struct
{
    char name[20];
    int duration; // 单位：分钟
} MenuItem;

// 定义闹钟结构体
typedef struct
{
    int hour;
    int minute;
    int second;
    int enabled; // 1:启用 0:禁用
} Alarm;

MenuItem menuItems[] = {
    {"衣物清洗", 5},
    {"睡前阅读", 1},
    {"晨间慢跑", 15},
    {"早餐时间", 10},
    {"超市购物", 20},
    {"电影放映", 60},
    {"好友聚餐", 30},
    {"闹钟设置", 0} // 添加闹钟设置选项

};

int menuCount = sizeof(menuItems) / sizeof(MenuItem);
int menuIndex = 0; // 菜单选择索引

// 添加倒计时相关全局变量
int countdownActive = 0;    // 倒计时活动状态
int countdownSeconds = 0;   // 剩余秒数
int countdownItemIndex = 0; // 当前倒计时项目索引

// 添加闹钟变量
Alarm alarms[3] = {
    {0, 0, 0, 0}, // 闹钟1 默认不启用
    {0, 0, 0, 0}, // 闹钟2 默认不启用
    {0, 0, 0, 0}  // 闹钟3 默认不启用
};
int alarmCount = 3;
int alarmIndex = 0;       // 闹钟选择索引
int alarmSettingFlag = 1; // 闹钟设置光标位置

// 显示首页时钟UI
void Show_Clock_UI(void)
{
    now = KK_RTC_GetTime();
    sprintf(message, "%04d-%02d-%02d", now->tm_year + 1900, now->tm_mon + 1, now->tm_mday);
    OLED_Printf(0, 0, OLED_8X16, "%s", message);
    sprintf(message, " %02d:%02d:%02d", now->tm_hour, now->tm_min, now->tm_sec);
    OLED_Printf(0, 16, OLED_12X24, "%s", message);
    OLED_ShowString(0, 48, "菜单", OLED_8X16);
    OLED_ShowString(96, 48, "设置", OLED_8X16);
}

// 显示菜单界面
void Show_Menu_UI(void)
{
    OLED_Clear();
    OLED_ShowString(0, 0, "选择活动:", OLED_8X16);

    // 显示当前页的菜单项（最多显示3项）
    for (int i = 0; i < 3 && (menuIndex - menuIndex % 3 + i) < menuCount; i++)
    {
        int itemIndex = menuIndex - menuIndex % 3 + i;
        if (itemIndex < menuCount)
        {
            sprintf(message, "%s(%d分钟)", menuItems[itemIndex].name, menuItems[itemIndex].duration);
            OLED_ShowString(8, 16 + i * 16, message, OLED_8X16);
        }
    }

    // 显示当前选择项
    OLED_ReverseArea(8, 16 + (menuIndex % 3) * 16, 120, 16);
}

// 显示闹钟设置界面
void Show_Alarm_Setting_UI(void)
{
    OLED_Clear();
    OLED_ShowString(0, 0, "闹钟设置:", OLED_8X16);

    sprintf(message, "闹钟%d  %02d:%02d:%02d", alarmIndex + 1,
            alarms[alarmIndex].hour, alarms[alarmIndex].minute, alarms[alarmIndex].second);
    OLED_ShowString(0, 16, message, OLED_8X16);

    if (alarms[alarmIndex].enabled)
    {
        OLED_ShowString(0, 32, "状态:启用", OLED_8X16);
    }
    else
    {
        OLED_ShowString(0, 32, "状态:禁用", OLED_8X16);
    }

    // 显示光标位置
    switch (alarmSettingFlag)
    {
    case 1: // 小时
        OLED_ReverseArea(48, 16, 24, 16);
        break;
    case 2: // 分钟
        OLED_ReverseArea(72, 16, 24, 16);
        break;
    case 3: // 秒
        OLED_ReverseArea(96, 16, 24, 16);
        break;
    case 4: // 状态
        OLED_ReverseArea(0, 32, 48, 16);
        break;
    }

    OLED_ShowString(0, 48, "确定", OLED_8X16);
}

// 闹钟设置处理函数
int Handle_Alarm_Setting(void)
{
    while (1)
    {
        if (Uart1.RxFlag == 1) // 接收完数据 串口不定长接受数据
        {
            KeyNum = Uart1.RxBuf[0] - '0';
            Uart1.RxFlag = 0;
            Serial_Printf_huart1("%s\r\n", Uart1.RxBuf);
            Serial_BUF_Clear((char *)Uart1.RxBuf, strlen((char *)Uart1.RxBuf));
        }

        if (Key_Check(KEY_1, KEY_SINGLE))
        {
            KeyNum = 1;
        }
        if (Key_Check(KEY_1, KEY_DOUBLE))
        {
            KeyNum = 3;
        }
        if (Key_Check(KEY_2, KEY_SINGLE))
        {
            KeyNum = 2;
        }
        if (Key_Check(KEY_2, KEY_DOUBLE))
        {
            KeyNum = 4;
        }
        if (Key_Check(KEY_1, KEY_LONG))
        {
            KeyNum = 5;
        }

        if (KeyNum == 1)
        { // 上一项/增加数值
            if (alarmSettingFlag <= 3)
            { // 时间设置
                switch (alarmSettingFlag)
                {
                case 1: // 小时
                    alarms[alarmIndex].hour++;
                    if (alarms[alarmIndex].hour > 23)
                        alarms[alarmIndex].hour = 0;
                    break;
                case 2: // 分钟
                    alarms[alarmIndex].minute++;
                    if (alarms[alarmIndex].minute > 59)
                        alarms[alarmIndex].minute = 0;
                    break;
                case 3: // 秒
                    alarms[alarmIndex].second++;
                    if (alarms[alarmIndex].second > 59)
                        alarms[alarmIndex].second = 0;
                    break;
                }
            }
            else
            { // 状态设置
                alarms[alarmIndex].enabled = !alarms[alarmIndex].enabled;
            }
            KeyNum = 0;
        }
        else if (KeyNum == 2)
        { // 下一项/减少数值
            if (alarmSettingFlag <= 3)
            { // 时间设置
                switch (alarmSettingFlag)
                {
                case 1: // 小时
                    alarms[alarmIndex].hour--;
                    if (alarms[alarmIndex].hour < 0)
                        alarms[alarmIndex].hour = 23;
                    break;
                case 2: // 分钟
                    alarms[alarmIndex].minute--;
                    if (alarms[alarmIndex].minute < 0)
                        alarms[alarmIndex].minute = 59;
                    break;
                case 3: // 秒
                    alarms[alarmIndex].second--;
                    if (alarms[alarmIndex].second < 0)
                        alarms[alarmIndex].second = 59;
                    break;
                }
            }
            else
            { // 状态设置
                alarms[alarmIndex].enabled = !alarms[alarmIndex].enabled;
            }
            KeyNum = 0;
        }
        else if (KeyNum == 3)
        { // 切换光标位置
            alarmSettingFlag++;
            if (alarmSettingFlag > 4)
                alarmSettingFlag = 1;
            KeyNum = 0;
        }
        else if (KeyNum == 4)
        { // 切换闹钟
            alarmIndex++;
            if (alarmIndex >= alarmCount)
                alarmIndex = 0;
            alarmSettingFlag = 1; // 重置光标位置
            KeyNum = 0;
        }
        else if (KeyNum == 5)
        { // 确认返回
            KeyNum = 0;
            OLED_Clear();
            OLED_Update();
            return 0;
        }

        Show_Alarm_Setting_UI();
        OLED_Update();
    }
}

// 菜单导航处理
int Handle_Menu_Navigation(void)
{
    while (1)
    {
        if (Uart1.RxFlag == 1) // 接收完数据 串口不定长接受数据
        {
            KeyNum = Uart1.RxBuf[0] - '0';
            Uart1.RxFlag = 0;
            Serial_Printf_huart1("%s\r\n", Uart1.RxBuf);
            Serial_BUF_Clear((char *)Uart1.RxBuf, strlen((char *)Uart1.RxBuf));
        }

        if (Key_Check(KEY_1, KEY_SINGLE))
        {
            KeyNum = 1;
        }
        if (Key_Check(KEY_1, KEY_DOUBLE))
        {
            KeyNum = 3;
        }
        if (Key_Check(KEY_2, KEY_SINGLE))
        {
            KeyNum = 2;
        }
        if (Key_Check(KEY_2, KEY_DOUBLE))
        {
            KeyNum = 4;
        }
        if (Key_Check(KEY_1, KEY_LONG))
        {
            KeyNum = 5;
        }

        if (KeyNum == 1)
        { // 上一项
            menuIndex--;
            if (menuIndex < 0)
                menuIndex = menuCount - 1;
            KeyNum = 0;
        }
        else if (KeyNum == 2)
        { // 下一项
            menuIndex++;
            if (menuIndex >= menuCount)
                menuIndex = 0;
            KeyNum = 0;
        }
        else if (KeyNum == 3)
        { // 返回首页
            KeyNum = 0;
            OLED_Clear();
            OLED_Update();
            return 0;
        }
        else if (KeyNum == 5)
        { // 确认选择
            KeyNum = 0;
            // 检查是否选择的是闹钟设置
            if (menuIndex == menuCount - 1)
            {
                // 进入闹钟设置界面
                Handle_Alarm_Setting();
            }
            else
            {
                // 开始倒计时
                Start_Countdown(menuIndex);
            }
            OLED_Clear();
            OLED_Update();
            return 0;
        }

        Show_Menu_UI();
        OLED_Update();
    }
}

// 蜂鸣器提醒函数
void Beep_Alert(void)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET);   // 蜂鸣器开启
    HAL_Delay(3000);                                      // 持续3秒
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET); // 蜂鸣器关闭
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM3)
    {
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
        // 检查闹钟是否触发
        now = KK_RTC_GetTime();
        for (int i = 0; i < alarmCount; i++)
        {
            if (alarms[i].enabled &&
                now->tm_hour == alarms[i].hour &&
                now->tm_min == alarms[i].minute &&
                now->tm_sec == alarms[i].second)
            {
                Beep_Alert(); // 触发闹钟提醒
            }
        }

        if (countdownActive && countdownSeconds > 0)
        {
            countdownSeconds--;
            // 更新显示
            OLED_Clear();
            int minutes = countdownSeconds / 60;
            int seconds = countdownSeconds % 60;
            sprintf(message, "%s", menuItems[countdownItemIndex].name);
            OLED_ShowString(0, 0, message, OLED_8X16);
            sprintf(message, "剩余:%02d:%02d", minutes, seconds);
            OLED_ShowString(0, 16, message, OLED_12X24);
            OLED_ShowString(0, 48, "取消", OLED_8X16);
            OLED_Update();
        }
        else if (countdownActive && countdownSeconds <= 0)
        {
            countdownActive = 0;
            // 倒计时结束，蜂鸣提醒
            Beep_Alert();
        }
    }
}

// 倒计时函数
void Start_Countdown(int itemIndex)
{
    countdownItemIndex = itemIndex;
    countdownSeconds = menuItems[itemIndex].duration * 60;
    countdownActive = 1;

    // 显示初始倒计时
    OLED_Clear();
    int minutes = countdownSeconds / 60;
    int seconds = countdownSeconds % 60;
    sprintf(message, "%s", menuItems[itemIndex].name);
    OLED_ShowString(0, 0, message, OLED_8X16);
    sprintf(message, "剩余:%02d:%02d", minutes, seconds);
    OLED_ShowString(0, 16, message, OLED_12X24);
    OLED_ShowString(0, 48, "取消", OLED_8X16);
    OLED_Update();

    // 等待倒计时完成或取消
    while (countdownActive)
    {
        // 检查是否需要取消
        if (Key_Check(KEY_1, KEY_LONG) || Key_Check(KEY_2, KEY_LONG))
        {
            countdownActive = 0;
            break;
        }
    }

    OLED_Clear();
    OLED_Update();
}

// 控制光标在首页时钟移动的函数
int First_Page_Clock(void)
{
    while (1)
    {
        if (Uart1.RxFlag == 1) // 接收完数据 串口不定长接受数据
        {
            KeyNum = Uart1.RxBuf[0] - '0';
            Uart1.RxFlag = 0;
            Serial_Printf_huart1("%s\r\n", Uart1.RxBuf);
            Serial_BUF_Clear((char *)Uart1.RxBuf, strlen((char *)Uart1.RxBuf));
        }
        if (Key_Check(KEY_1, KEY_SINGLE))
        {
            KeyNum = 1;
        }
        if (Key_Check(KEY_1, KEY_DOUBLE))
        {
            KeyNum = 3;
        }
        if (Key_Check(KEY_2, KEY_SINGLE))
        {
            KeyNum = 2;
        }
        if (Key_Check(KEY_2, KEY_DOUBLE))
        {
            KeyNum = 4;
        }
        if (Key_Check(KEY_1, KEY_LONG))
        {
            KeyNum = 5;
        }
        if (KeyNum == 1) // 上一项
        {
            clkflag--;
            KeyNum = 0;
            if (clkflag <= 0)
                clkflag = 2;
        }
        else if (KeyNum == 2) // 下一项
        {
            clkflag++;
            KeyNum = 0;
            if (clkflag >= 3)
                clkflag = 1;
        }
        else if (KeyNum == 5) // 确认
        {
            KeyNum = 0;
            OLED_Clear();
            OLED_Update();

            // 根据选择进入不同界面
            if (clkflag == 1)
            {
                // 进入菜单选择界面
                Handle_Menu_Navigation();
                // 返回后重新显示时钟界面
                OLED_Clear();
            }
            else if (clkflag == 2)
            {
                Update_Page_Clock();
                OLED_Clear();
            }

            clkflag = 1; // 重置光标位置
            continue;    // 重新进入主循环
        }

        Show_Clock_UI();
        switch (clkflag)
        {
        case 1:
            OLED_ReverseArea(0, 48, 32, 16);
            break;
        case 2:
            OLED_ReverseArea(96, 48, 32, 16);
            break;
        }
        OLED_Update();
    }
}