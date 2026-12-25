#include "OLED_Menue.h"

int clkflag_1 = 1; // 修改时钟按键标志位，赋初值为1，光标一进来停在第一项

// 显示修改时钟UI
void Update_Clock_UI(void)
{
    now = KK_RTC_GetTime();
    sprintf(message, "%04d-%02d-%02d", now->tm_year + 1900, now->tm_mon + 1, now->tm_mday);
    OLED_Printf(0, 0, OLED_8X16, "%s", message);
    sprintf(message, " %02d:%02d:%02d  ", now->tm_hour, now->tm_min, now->tm_sec);
    OLED_Printf(0, 16, OLED_12X24, "%s", message);
    OLED_ShowString(0, 48, "确定", OLED_8X16);
}

// 控制光标在修改时钟移动的函数
int Update_Page_Clock(void)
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
            clkflag_1--;
            KeyNum = 0;
            if (clkflag_1 <= 0)
                clkflag_1 = 7;
        }
        else if (KeyNum == 2) // 下一项
        {
            clkflag_1++;
            KeyNum = 0;
            if (clkflag_1 >= 8)
                clkflag_1 = 1;
        }
        else if (KeyNum == 5) // 确认
        {
            KeyNum = 0;
            OLED_Clear();
            OLED_Update();
            return clkflag_1;
        }
        else if (KeyNum == 4) // 增加
        {
            KeyNum = 0;
            if (clkflag_1 == 1)
                now->tm_year++;
            else if (clkflag_1 == 2)
                now->tm_mon++;
            else if (clkflag_1 == 3)
                now->tm_mday++;
            else if (clkflag_1 == 4)
                now->tm_hour++;
            else if (clkflag_1 == 5)
                now->tm_min++;
            else if (clkflag_1 == 6)
                now->tm_sec++;
            KK_RTC_SetTime(now);
        }
        else if (KeyNum == 3) // 减少
        {
            KeyNum = 0;
            if (clkflag_1 == 1)
                now->tm_year--;
            else if (clkflag_1 == 2)
                now->tm_mon--;
            else if (clkflag_1 == 3)
                now->tm_mday--;
            else if (clkflag_1 == 4)
                now->tm_hour--;
            else if (clkflag_1 == 5)
                now->tm_min--;
            else if (clkflag_1 == 6)
                now->tm_sec--;
            KK_RTC_SetTime(now);
        }

        Update_Clock_UI();
        switch (clkflag_1)
        {
        case 1:
            OLED_ReverseArea(0, 0, 32, 16);
            break;

        case 2:
            OLED_ReverseArea(40, 0, 16, 16);
            break;
        case 3:
            OLED_ReverseArea(64, 0, 16, 16);
            break;
        case 4:
            OLED_ReverseArea(12, 16, 24, 24);
            break;
        case 5:
            OLED_ReverseArea(36 + 12, 16, 24, 24);
            break;
        case 6:
            OLED_ReverseArea(72 + 12, 16, 24, 24);
            break;
        case 7:
            OLED_ReverseArea(0, 48, 32, 16);
            break;
        }
        OLED_Update();
    }
}
