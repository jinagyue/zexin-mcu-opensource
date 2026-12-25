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



MenuItem menuItems[] = {
		{"1分钟闹钟", 1},
    {"衣物清洗", 5},
    {"睡前阅读", 3},
    {"晨间慢跑", 15},
    {"早餐时间", 10},
    {"超市购物", 20},
    {"电影放映", 60},
    {"好友聚餐", 30},
};

int menuCount = sizeof(menuItems) / sizeof(MenuItem);
int menuIndex = 0; // 菜单选择索引

// 添加倒计时相关全局变量
int countdownActive = 0;    // 倒计时活动状态
int countdownSeconds = 0;   // 剩余秒数
int countdownItemIndex = 0; // 当前倒计时项目索引



// 显示首页时钟UI
void Show_Clock_UI(void)
{
  // 获取当前时间
  now = KK_RTC_GetTime();

  // 格式化日期字符串
  // 例如：2023-04-01
  sprintf(message, "%04d-%02d-%02d", now->tm_year + 1900, now->tm_mon + 1, now->tm_mday);
  // 在OLED上显示日期
  OLED_Printf(0, 0, OLED_8X16, "%s", message);

  // 格式化时间字符串
  // 例如： 14:30:00
  sprintf(message, " %02d:%02d:%02d", now->tm_hour, now->tm_min, now->tm_sec);
  // 在OLED上显示时间
  OLED_Printf(0, 16, OLED_12X24, "%s", message);

  // 在OLED上显示"菜单"字符串
  OLED_ShowString(0, 48, "菜单", OLED_8X16);
  // 在OLED上显示"设置"字符串
  OLED_ShowString(96, 48, "设置", OLED_8X16);
}

// 显示菜单界面
void Show_Menu_UI(void)
{
  // 清除OLED显示
  OLED_Clear();

  // 在OLED上显示标题
  OLED_ShowString(0, 0, "选择活动:", OLED_8X16);

  // 显示当前页的菜单项（最多显示3项）
  for (int i = 0; i < 3 && (menuIndex - menuIndex % 3 + i) < menuCount; i++)
  {
    int itemIndex = menuIndex - menuIndex % 3 + i;
    // 检查索引是否越界
    if (itemIndex < menuCount)
    {
      // 格式化消息字符串
      sprintf(message, "%s(%d分钟)", menuItems[itemIndex].name, menuItems[itemIndex].duration);
      // 在OLED上显示消息字符串
      OLED_ShowString(8, 16 + i * 16, message, OLED_8X16);
    }
  }

  // 显示当前选择项
  // 反转当前选择项的背景色
  OLED_ReverseArea(8, 16 + (menuIndex % 3) * 16, 120, 16);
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
    if (Key_Check(KEY_4, KEY_SINGLE))
    {
      KeyNum = 3;
    }
    if (Key_Check(KEY_2, KEY_SINGLE))
    {
      KeyNum = 2;
    }
    if (Key_Check(KEY_5, KEY_SINGLE))
    {
      KeyNum = 4;
    }
    if (Key_Check(KEY_3, KEY_SINGLE))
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
        // 开始倒计时
      Start_Countdown(menuIndex);
      
      OLED_Clear();
      OLED_Update();
      return 0;
    }

    Show_Menu_UI();
    OLED_Update();
  }
}
// 增加一个蜂鸣器状态标志
uint8_t beepState = 0; // 0-关闭, 1-开启, 2-等待关闭
uint32_t beepStartTime = 0;

// 修改蜂鸣器提醒函数，不包含延时
void Beep_Start(void)
{
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_RESET); // 蜂鸣器开启
  beepState = 1;
  beepStartTime = HAL_GetTick(); // 记录开始时间
}

void Beep_Stop(void)
{
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_SET); // 蜂鸣器关闭
  beepState = 0;
}


void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
	 if (beepState == 1)
    {
      // 检查是否已经过了3秒
      if (HAL_GetTick() - beepStartTime >= 3000)
      {
        Beep_Stop();
      }
    }
  if (htim->Instance == TIM3)
  {
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
    // 检查闹钟是否触发
   

    if (countdownActive && countdownSeconds > 0)
    {
      countdownSeconds--;
      // 更新显示
      OLED_Clear();
      int minutes = countdownSeconds / 60;
      int seconds = countdownSeconds % 60;
     
      sprintf(message, "%s", menuItems[countdownItemIndex].name);
      
      OLED_ShowString(0, 0, message, OLED_8X16);
			OLED_Printf(0, 16,OLED_12X24,"剩余:%02d:%02d", minutes, seconds);
      OLED_ShowString(0, 48, "取消", OLED_8X16);
      OLED_Update();
    }
    else if (countdownActive && countdownSeconds <= 0)
    {
      countdownActive = 0;
      // 倒计时结束，蜂鸣提醒
      Beep_Start();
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
  OLED_Printf(0, 16,OLED_12X24,"剩余:%02d:%02d", minutes, seconds);
  OLED_ShowString(0, 48, "取消", OLED_8X16);
  OLED_Update();

  // 等待倒计时完成或取消
  while (countdownActive)
  {
    // 检查是否需要取消
    if (Key_Check(KEY_3, KEY_SINGLE))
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
    if (Key_Check(KEY_4, KEY_SINGLE))
    {
      KeyNum = 3;
    }
    if (Key_Check(KEY_2, KEY_SINGLE))
    {
      KeyNum = 2;
    }
    if (Key_Check(KEY_5, KEY_SINGLE))
    {
      KeyNum = 4;
    }
    if (Key_Check(KEY_3, KEY_SINGLE))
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
        Update_Page_Clock(); // 设置界面逻辑可以在这里添加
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
