#include "Key.h"

// 按键状态定义
#define KEY_PRESSED 1	// 按键按下状态
#define KEY_UNPRESSED 0 // 按键释放状态

// 按键时间参数定义(单位：ms)
#define KEY_TIME_DOUBLE 200 // 双击按键时间间隔
#define KEY_TIME_LONG 2000	// 长按按键判定时间
#define KEY_TIME_REPEAT 50	// 按键重复触发间隔

uint8_t Key_Flag[KEY_COUNT];

/**
 * @brief 按键初始化函数
 *
 * 初始化按键相关的GPIO引脚配置：
 * - KEY1(PA0)和KEY2(PA1)配置为上拉输入模式
 * - KEY3(PA4)和KEY4(PA5)配置为下拉输入模式
 */
void Key_Init(void)
{
	// 使能GPIOA时钟
	__HAL_RCC_GPIOA_CLK_ENABLE();

	GPIO_InitTypeDef GPIO_InitStruct = {0};

	// 配置KEY1和KEY2为上拉输入模式
	GPIO_InitStruct.Pin = key_1_GPIO_Pin | key_2_GPIO_Pin;
	GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
	GPIO_InitStruct.Pull = GPIO_PULLUP;
	HAL_GPIO_Init(key_1_GPIOx, &GPIO_InitStruct);

	// 配置KEY3和KEY4为下拉输入模式
	GPIO_InitStruct.Pin = key_3_GPIO_Pin | key_4_GPIO_Pin;
	GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
	GPIO_InitStruct.Pull = GPIO_PULLUP;
	HAL_GPIO_Init(key_3_GPIOx, &GPIO_InitStruct);
}

/**
 * @brief 获取按键的状态
 *
 * 该函数用于获取指定按键的按下状态。
 *
 * @param n 指定按键的编号
 *          - KEY_1: 按键1
 *          - KEY_2: 按键2
 *          - KEY_3: 按键3
 *          - KEY_4: 按键4
 *
 * @return 返回按键的状态
 *         - KEY_PRESSED: 按键被按下
 *         - KEY_UNPRESSED: 按键未被按下
 */
uint8_t Key_GetState(uint8_t n)
{
	// 判断是否为按键1
	if (n == KEY_1)
	{

		if (key_1() == 0)
		{
			// 如果按键1被按下，返回按键按下状态
			return KEY_PRESSED;
		}
	}
	// 判断是否为按键2
	else if (n == KEY_2)
	{
		// 判断按键2是否被按下
		if (key_2() == 0)
		{
			// 如果按键2被按下，返回按键按下状态
			return KEY_PRESSED;
		}
	}
	// 判断是否为按键3
	else if (n == KEY_3)
	{
		// 判断按键3是否被按下
		if (key_3() == 0)
		{
			// 如果按键3被按下，返回按键按下状态
			return KEY_PRESSED;
		}
	}
	// 判断是否为按键4
	else if (n == KEY_4)
	{
		// 判断按键4是否被按下
		if (key_4() == 0)
		{
			// 如果按键4被按下，返回按键按下状态
			return KEY_PRESSED;
		}
	}
	// 如果按键未被按下，返回按键未按下状态
	return KEY_UNPRESSED;
}

/**
 * @brief 检查Key_Flag[n]与Flag的位与运算结果
 *
 * 根据传入的索引n和标志位Flag，检查Key_Flag[n]与Flag的位与运算结果。
 *
 * @param n 索引值
 * @param Flag 要检查的标志位
 * @return 如果Key_Flag[n]与Flag的位与运算结果为真，则返回1；否则返回0
 */
uint8_t Key_Check(uint8_t n, uint8_t Flag)
{
	// 检查Key_Flag[n]与Flag的位与运算结果
	if (Key_Flag[n] & Flag)
	{
		// 如果Flag不等于KEY_HOLD
		if (Flag != KEY_HOLD)
		{
			// 将Key_Flag[n]与Flag进行位与运算后取反，再赋值给Key_Flag[n]
			Key_Flag[n] &= ~Flag;
		}
		// 返回1
		return 1;
	}
	// 返回0
	return 0;
}

/**
 * @brief 清除指定按键的标志位
 *
 * 该函数用于清除指定按键的所有状态标志或特定标志位。
 *
 * @param n 指定按键的编号 (0-3 对应 KEY_1-KEY_4)
 * @param Flag 要清除的标志位，如果为0则清除所有标志位
 *          - KEY_HOLD: 按键按下状态
 *          - KEY_DOWN: 按键按下事件
 *          - KEY_UP: 按键释放事件
 *          - KEY_SINGLE: 单击事件
 *          - KEY_DOUBLE: 双击事件
 *          - KEY_LONG: 长按事件
 *          - KEY_REPEAT: 重复按键事件
 *          - 0: 清除所有标志位
 */
void Key_ClearFlag(uint8_t n, uint8_t Flag)
{
    if (n >= KEY_COUNT)
        return;
    
    if (Flag == 0)
    {
        // 清除所有标志位
        Key_Flag[n] = 0;
    }
    else
    {
        // 清除指定标志位
        Key_Flag[n] &= ~Flag;
    }
}

/**
 * @brief 清除所有按键的标志位
 *
 * 该函数用于清除所有按键的所有状态标志。
 */
void Key_ClearAllFlags(void)
{
    for (uint8_t i = 0; i < KEY_COUNT; i++)
    {
        Key_Flag[i] = 0;
    }
}

/**
 * @brief 处理按键事件
 *
 * 该函数负责处理所有按键的按下、释放、长按和重复按下事件，并更新按键的状态和计时器。
 */
void Key_Tick(void)
{
	static uint8_t Count, i;
	static uint8_t CurrState[KEY_COUNT], PrevState[KEY_COUNT];
	static uint8_t S[KEY_COUNT];
	static uint16_t Time[KEY_COUNT];

	// 对每个按键的计时器进行减一操作
	for (i = 0; i < KEY_COUNT; i++)
	{
		if (Time[i] > 0)
		{
			Time[i]--;
		}
	}

	// 对计数器加一并判断是否达到20
	Count++;
	if (Count >= 20)
	{
		Count = 0;

		// 对每个按键进行处理
		for (i = 0; i < KEY_COUNT; i++)
		{
			// 更新按键的前一个状态为当前状态
			PrevState[i] = CurrState[i];
			// 获取当前按键状态
			CurrState[i] = Key_GetState(i);

			// 如果当前按键被按下，则设置按键为按下状态
			if (CurrState[i] == KEY_PRESSED)
			{
				Key_Flag[i] |= KEY_HOLD;
			}
			else
			{
				// 如果当前按键未被按下，则清除按键按下状态
				Key_Flag[i] &= ~KEY_HOLD;
			}

			// 如果当前按键被按下且前一个状态为未按下，则设置按键为按下事件
			if (CurrState[i] == KEY_PRESSED && PrevState[i] == KEY_UNPRESSED)
			{
				Key_Flag[i] |= KEY_DOWN;
			}

			// 如果当前按键未被按下且前一个状态为按下，则设置按键为释放事件
			if (CurrState[i] == KEY_UNPRESSED && PrevState[i] == KEY_PRESSED)
			{
				Key_Flag[i] |= KEY_UP;
			}

			// 如果S[i]为0，表示按键刚开始被检测
			if (S[i] == 0)
			{
				if (CurrState[i] == KEY_PRESSED)
				{
					Time[i] = KEY_TIME_LONG;
					S[i] = 1;
				}
			}
			// 如果S[i]为1，表示按键已被按下一段时间
			else if (S[i] == 1)
			{
				if (CurrState[i] == KEY_UNPRESSED)
				{
					Time[i] = KEY_TIME_DOUBLE;
					S[i] = 2;
				}
				else if (Time[i] == 0)
				{
					Time[i] = KEY_TIME_REPEAT;
					Key_Flag[i] |= KEY_LONG;
					S[i] = 4;
				}
			}
			// 如果S[i]为2，表示按键已被释放
			else if (S[i] == 2)
			{
				if (CurrState[i] == KEY_PRESSED)
				{
					Key_Flag[i] |= KEY_DOUBLE;
					S[i] = 3;
				}
				else if (Time[i] == 0)
				{
					Key_Flag[i] |= KEY_SINGLE;
					S[i] = 0;
				}
			}
			// 如果S[i]为3，表示按键被再次按下
			else if (S[i] == 3)
			{
				if (CurrState[i] == KEY_UNPRESSED)
				{
					S[i] = 0;
				}
			}
			// 如果S[i]为4，表示按键被长时间按下
			else if (S[i] == 4)
			{
				if (CurrState[i] == KEY_UNPRESSED)
				{
					S[i] = 0;
				}
				else if (Time[i] == 0)
				{
					Time[i] = KEY_TIME_REPEAT;
					Key_Flag[i] |= KEY_REPEAT;
					S[i] = 4;
				}
			}
		}
	}
}

void key_Call(void) // 调用示例
{
	while (1)
	{
		/*示例1*/
		//		if (Key_Check(KEY_1, KEY_HOLD))
		//		{
		//			Num1 = 1;
		//		}
		//		else
		//		{
		//			Num1 = 0;
		//		}
		//		if (Key_Check(KEY_2, KEY_HOLD))
		//		{
		//			Num2 = 1;
		//		}
		//		else
		//		{
		//			Num2 = 0;
		//		}

		/*示例2*/
		//		if (Key_Check(KEY_1, KEY_DOWN))
		//		{
		//			Num1 ++;
		//		}
		//		if (Key_Check(KEY_2, KEY_UP))
		//		{
		//			Num2 ++;
		//		}

		/*示例3*/
		//		if (Key_Check(KEY_1, KEY_SINGLE))
		//		{
		//			Num1 ++;
		//		}
		//		if (Key_Check(KEY_1, KEY_DOUBLE))
		//		{
		//			Num1 += 100;
		//		}
		//		if (Key_Check(KEY_2, KEY_SINGLE))
		//		{
		//			Num1 --;
		//		}
		//		if (Key_Check(KEY_2, KEY_DOUBLE))
		//		{
		//			Num1 -= 100;
		//		}
		//		if (Key_Check(KEY_1, KEY_LONG) || Key_Check(KEY_2, KEY_LONG))
		//		{
		//			Num1 = 0;
		//		}

		/*示例4*/
		//		if (Key_Check(KEY_1, KEY_SINGLE) || Key_Check(KEY_1, KEY_REPEAT))
		//		{
		//			Num1 ++;
		//		}
		//		if (Key_Check(KEY_2, KEY_SINGLE) || Key_Check(KEY_2, KEY_REPEAT))
		//		{
		//			Num1 --;
		//		}
		//		if (Key_Check(KEY_3, KEY_SINGLE))
		//		{
		//			Num1 = 0;
		//		}
		//		if (Key_Check(KEY_3, KEY_LONG))
		//		{
		//			Num1 = 9999;
		//		}

		/*示例5*/
		//		uint8_t K1_UP = Key_Check(KEY_1, KEY_UP);
		//		uint8_t K2_UP = Key_Check(KEY_2, KEY_UP);
		//
		//		if (K1_UP && Key_Check(KEY_3, KEY_HOLD))
		//		{
		//			Num1 ++;
		//		}
		//		if (K2_UP && Key_Check(KEY_3, KEY_HOLD))
		//		{
		//			Num1 --;
		//		}
		//		if (K1_UP && Key_Check(KEY_4, KEY_HOLD))
		//		{
		//			Num2 ++;
		//		}
		//		if (K2_UP && Key_Check(KEY_4, KEY_HOLD))
		//		{
		//			Num2 --;
		//		}
	}
}
