#include "stm32f10x.h"
#include "Delay.h"
#include "MAX7219.h"
#include "Timer.h"
#include "LED.h"
#include "Key.h"

// 时间数据结构
typedef struct
{
	uint8_t year;	// 年 (0-99)
	uint8_t month;	// 月 (1-12)
	uint8_t day;	// 日 (1-31)
	uint8_t hour;	// 时 (0-23)
	uint8_t minute; // 分 (0-59)
	uint8_t second; // 秒 (0-59)
} DateTime;

DateTime currentTime = {25, 6, 19, 23, 58, 0}; // 初始时间 25-06-19 23:58:00

// 数码管显示缓冲区
uint8_t displayDigits[8] = {0};

// 显示模式：0 - 年月日，1 - 时分秒
uint8_t displayMode = 1;
uint8_t flag;
// 时间设置状态：0-正常模式，1-设置年，2-设置月，3-设置日，4-设置时，5-设置分，6-设置秒
uint8_t settingMode = 0;
uint8_t blinkCounter = 0;

// 更新时间设置
void UpdateTimeSetting(uint8_t key)
{
    switch (settingMode)
    {
    case 1: // 设置年
        if (key == 3) // 按键PB11增加
        {
            currentTime.year = (currentTime.year + 1) % 100;
        }
        else if (key == 4) // 按键PB12减少
        {
            currentTime.year = (currentTime.year - 1 + 100) % 100;
        }
        break;
    case 2: // 设置月
        if (key == 3)
        {
            currentTime.month = (currentTime.month + 1 > 12) ? 1 : currentTime.month + 1;
        }
        else if (key == 4)
        {
            currentTime.month = (currentTime.month - 1 < 1) ? 12 : currentTime.month - 1;
        }
        break;
    case 3: // 设置日
        if (key == 3)
        {
            currentTime.day = (currentTime.day + 1 > 31) ? 1 : currentTime.day + 1;
        }
        else if (key == 4)
        {
            currentTime.day = (currentTime.day - 1 < 1) ? 31 : currentTime.day - 1;
        }
        break;
    case 4: // 设置时
        if (key == 3)
        {
            currentTime.hour = (currentTime.hour + 1 > 23) ? 0 : currentTime.hour + 1;
        }
        else if (key == 4)
        {
            currentTime.hour = (currentTime.hour - 1 < 0) ? 23 : currentTime.hour - 1;
        }
        break;
    case 5: // 设置分
        if (key == 3)
        {
            currentTime.minute = (currentTime.minute + 1 > 59) ? 0 : currentTime.minute + 1;
        }
        else if (key == 4)
        {
            currentTime.minute = (currentTime.minute - 1 < 0) ? 59 : currentTime.minute - 1;
        }
        break;
    case 6: // 设置秒
        if (key == 3)
        {
            currentTime.second = (currentTime.second + 1 > 59) ? 0 : currentTime.second + 1;
        }
        else if (key == 4)
        {
            currentTime.second = (currentTime.second - 1 < 0) ? 59 : currentTime.second - 1;
        }
        break;
    default:
        break;
    }
}

// 更新数码管显示
void UpdateDisplay(void)
{
	if (displayMode == 0)
	{
		// 日期显示: DD-MM-YY
		displayDigits[0] = currentTime.year / 10;
		displayDigits[1] = currentTime.year % 10;
		displayDigits[2] = 0x0A; // '-'符号
		displayDigits[3] = currentTime.month / 10;
		displayDigits[4] = currentTime.month % 10;
		displayDigits[5] = 0x0A; // '-'符号
		displayDigits[6] = currentTime.day / 10;
		displayDigits[7] = currentTime.day % 10;
	}
	else
	{
		// 时间显示: HH-MM-SS
		displayDigits[0] = currentTime.hour / 10;
		displayDigits[1] = currentTime.hour % 10;
		displayDigits[2] = 0x0A; // ':'符号
		displayDigits[3] = currentTime.minute / 10;
		displayDigits[4] = currentTime.minute % 10;
		displayDigits[5] = 0x0A; // ':'符号
		displayDigits[6] = currentTime.second / 10;
		displayDigits[7] = currentTime.second % 10;
	}

	
	

	for (int i = 0; i < 8; i++)
	{
		MAX7219_ShowNum(i + 1, displayDigits[i], 0);
	}
}

// 更新时间
void UpdateTime(void)
{
	// 秒数加5
	currentTime.second+=5;

	// 判断秒数是否达到60秒
	if (currentTime.second >= 60)
	{
		currentTime.second = 0;
		currentTime.minute++;

		// 判断分钟数是否达到60分钟
		if (currentTime.minute >= 60)
		{
			currentTime.minute = 0;
			currentTime.hour++;

			// 判断小时数是否达到24小时
			if (currentTime.hour >= 24)
			{
				currentTime.hour = 0;
				currentTime.day++;

				// 简单日期处理(不考虑月份天数差异)
				if (currentTime.day > 31)
				{
					currentTime.day = 1;
					currentTime.month++;

					// 判断月份是否超过12月
					if (currentTime.month > 12)
					{
						currentTime.month = 1;
						currentTime.year++;
					}
				}
			}
		}
	}

	// 更新数码管显示
	UpdateDisplay();
}

int main(void)
{
    Timer_Init();
    MAX7219_Init(0xFF, 0x0F, 8); // 初始化MAX7219，全开BCD译码，亮度最大，显示所有数码管
    Key_Init();                  // 初始化按键

    // 初始显示
    UpdateDisplay();

    while (1)
    {
        uint8_t key = Key_GetNum();
        blinkCounter = (blinkCounter + 1) % 20; // 用于闪烁计时

        if (flag)
        {
            flag = 0;
            if (settingMode == 0)
            { // 仅在非设置模式下更新时间
                UpdateTime();
            }
        }

        if (key == 1)
        { // 按键PB6切换显示模式
            displayMode = !displayMode;
            UpdateDisplay();
        }
        else if (key == 2)
        { // 按键PB9进入/退出设置模式
            if (settingMode == 0)
            {
                settingMode = 1; // 进入设置模式，从年开始
            }
            else
            {
                settingMode = 0; // 退出设置模式
            }
            UpdateDisplay();
        }
        else if (key == 3 || key == 4)
        {
            if (settingMode > 0 && settingMode <= 6)
            {
                UpdateTimeSetting(key);
                UpdateDisplay();
            }
        }
        else if (key == 5) // 新增按键PB13处理逻辑
        {
            if (settingMode > 0 && settingMode <= 6)
            {
                settingMode = (settingMode % 6) + 1; // 自动跳转到下一设置项
                UpdateDisplay();
            }
        }
    }
}

void TIM2_IRQHandler(void)
{
	if (TIM_GetITStatus(TIM2, TIM_IT_Update) == SET)
	{
		static int count=0;
		count++;
		if(count>=5)
		{
			flag = 1;
			count=0;
		}
		TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
	}
}
