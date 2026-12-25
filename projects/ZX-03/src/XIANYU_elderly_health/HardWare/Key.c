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
 * - KEY1(PB1)和KEY2(PB11)配置为上拉输入模式
 * - KEY3(PB13)和KEY4(PB15)配置为下拉输入模式
 */
void Key_Init(void)
{
	// 使能GPIOB时钟
	//	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

	//	GPIO_InitTypeDef GPIO_InitStructure;
	//	// 配置KEY1和KEY2为上拉输入模式
	//	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
	//	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1 | GPIO_Pin_11;
	//	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	//	GPIO_Init(GPIOB, &GPIO_InitStructure);

	//	// 配置KEY3和KEY4为下拉输入模式
	//	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPD;
	//	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_13 | GPIO_Pin_15;
	//	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	//	GPIO_Init(GPIOB, &GPIO_InitStructure);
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
		if (key_4() == 1)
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

// ================== 阈值代码区域（用户可自由修改） ==================
#include "oled.h"
#include "key.h"

// ================== 模块内部状态 ==================
static ThresholdSettingMode mode = THRESHOLD_SETTING_NORMAL;
static uint8_t current_index = 0;
static int adjust_value = 0; // 1:增加, -1:减少

// ================== 阈值存储（用户可修改） ==================
// 阈值存储结构（按THRESHOLD_ITEM_COUNT顺序）
static int thresholds[THRESHOLD_ITEM_COUNT] = {
	THRESHOLD_MAX_CO2,	 // CO2上限
	THRESHOLD_MAX_NH3,	 // NH3上限
	THRESHOLD_MIN_TEMP,	 // 温度下限
	THRESHOLD_MAX_TEMP,	 // 温度上限
	THRESHOLD_MIN_HUMID, // 湿度下限
	THRESHOLD_MAX_HUMID	 // 湿度上限
};

// ================== 阈值项名称（从头文件宏定义） ==================
const char *threshold_item_names[THRESHOLD_ITEM_COUNT] = THRESHOLD_ITEM_NAMES;

// ================== 模块内部函数 ==================
/**
 * @brief  更新阈值，确保阈值在合理范围内
 * @param  无
 * @retval 无
 * @note   根据当前选择的阈值项索引，确保对应阈值在有效范围内
 */
static void update_thresholds(void)
{
	// 确保阈值在合理范围内
	if (current_index == 0)
	{
		if (thresholds[0] < THRESHOLD_MIN_CO2)
			thresholds[0] = THRESHOLD_MIN_CO2;
		if (thresholds[0] > THRESHOLD_MAX_CO2)
			thresholds[0] = THRESHOLD_MAX_CO2;
	}
	else if (current_index == 1)
	{
		if (thresholds[1] < THRESHOLD_MIN_NH3)
			thresholds[1] = THRESHOLD_MIN_NH3;
		if (thresholds[1] > THRESHOLD_MAX_NH3)
			thresholds[1] = THRESHOLD_MAX_NH3;
	}
	else if (current_index == 2 || current_index == 3)
	{
		if (thresholds[current_index] < THRESHOLD_MIN_TEMP)
			thresholds[current_index] = THRESHOLD_MIN_TEMP;
		if (thresholds[current_index] > THRESHOLD_MAX_TEMP)
			thresholds[current_index] = THRESHOLD_MAX_TEMP;
	}
	else if (current_index == 4 || current_index == 5)
	{
		if (thresholds[current_index] < THRESHOLD_MIN_HUMID)
			thresholds[current_index] = THRESHOLD_MIN_HUMID;
		if (thresholds[current_index] > THRESHOLD_MAX_HUMID)
			thresholds[current_index] = THRESHOLD_MAX_HUMID;
	}
}

// ================== 模块接口实现 ==================
/**
 * @brief  阈值设置模块初始化
 * @param  无
 * @retval 无
 * @note   初始化阈值设置模块的状态和参数
 */
void ThresholdSetting_Init(void)
{
	mode = THRESHOLD_SETTING_NORMAL;
	current_index = 0;
	adjust_value = 0;
}

/**
 * @brief  进入阈值设置模式
 * @param  无
 * @retval 无
 * @note   将模块状态设置为等待确认进入阈值设置模式
 */
void ThresholdSetting_Enter(void)
{
	mode = THRESHOLD_SETTING_WAIT_CONFIRM;
	current_index = 0;
}

/**
 * @brief  退出阈值设置模式
 * @param  无
 * @retval 无
 * @note   将模块状态设置为正常模式，退出阈值设置
 */
void ThresholdSetting_Exit(void)
{
	mode = THRESHOLD_SETTING_NORMAL;
}

/**
 * @brief  获取当前阈值项索引
 * @param  无
 * @retval 当前阈值项索引
 */
uint8_t ThresholdSetting_GetCurrentIndex(void)
{
	return current_index;
}

/**
 * @brief  获取指定索引的阈值项名称
 * @param  index 阈值项索引
 * @retval 对应索引的阈值项名称字符串
 */
const char *ThresholdSetting_GetItemName(uint8_t index)
{
	if (index < THRESHOLD_ITEM_COUNT)
		return threshold_item_names[index];
	return "未知";
}

/**
 * @brief  获取指定索引的阈值项当前值
 * @param  index 阈值项索引
 * @retval 对应索引的阈值项当前数值
 */
int ThresholdSetting_GetCurrentValue(uint8_t index)
{
	if (index < THRESHOLD_ITEM_COUNT)
		return thresholds[index];
	return 0;
}

/**
 * @brief  设置指定索引的阈值项值
 * @param  index 阈值项索引
 * @param  value 要设置的数值
 * @retval 无
 * @note   设置后会自动检查并确保数值在有效范围内
 */
void ThresholdSetting_SetCurrentValue(uint8_t index, int value)
{
	if (index < THRESHOLD_ITEM_COUNT)
	{
		thresholds[index] = value;
		update_thresholds(); // 保持阈值在有效范围
	}
}

/**
 * @brief  处理阈值设置过程中的按键事件
 * @param  key1_state KEY1按键状态
 * @param  key2_state KEY2按键状态
 * @retval 无
 * @note   根据当前模式和按键状态执行相应操作
 */
void ThresholdSetting_HandleKey(uint8_t key1_state, uint8_t key2_state)
{
	switch (mode)
	{
	case THRESHOLD_SETTING_NORMAL:
		// 两个按键长按进入设置
		if (Key_Check(key1_state, KEY_LONG) && Key_Check(key2_state, KEY_LONG))
		{
			ThresholdSetting_Enter();
		}
		break;

	case THRESHOLD_SETTING_WAIT_CONFIRM:
		// 长按KEY2退出设置
		if (Key_Check(key2_state, KEY_LONG))
		{
			ThresholdSetting_Exit();
		}
		// KEY1单击切换阈值项
		else if (Key_Check(key1_state, KEY_SINGLE))
		{
			current_index = (current_index + 1) % THRESHOLD_ITEM_COUNT;
		}
		// KEY2单击进入编辑模式
		else if (Key_Check(key2_state, KEY_SINGLE))
		{
			mode = THRESHOLD_SETTING_EDIT;
		}
		break;

	case THRESHOLD_SETTING_EDIT:
		// KEY1长按返回等待确认
		if (Key_Check(key1_state, KEY_LONG))
		{
			mode = THRESHOLD_SETTING_WAIT_CONFIRM;
		}
		// KEY2单击增加阈值
		else if (Key_Check(key2_state, KEY_SINGLE))
		{
			adjust_value = 1;
		}
		// KEY1单击减少阈值
		else if (Key_Check(key1_state, KEY_SINGLE))
		{
			adjust_value = -1;
		}
		break;
	}
}

/**
 * @brief  检查是否需要调整阈值
 * @param  无
 * @retval 0:不需要调整 其他:需要调整(1表示增加，-1表示减少)
 * @note   调用后会重置调整标志
 */
int ThresholdSetting_NeedAdjust(void)
{
	int ret = adjust_value;
	adjust_value = 0;
	return ret;
}

/**
 * @brief  显示阈值设置界面
 * @param  无
 * @retval 无
 * @note   根据当前模式显示不同的操作提示
 */
void ThresholdSetting_Display(void)
{
	OLED_Clear();
	OLED_Printf(0, 0, OLED_8X16, "阈值设置:");

	if (mode == THRESHOLD_SETTING_WAIT_CONFIRM)
	{
		OLED_Printf(0, 16, OLED_8X16, "%s:%d<-",
					ThresholdSetting_GetItemName(current_index),
					ThresholdSetting_GetCurrentValue(current_index));
		OLED_Printf(0, 32, OLED_8X16, "KEY2:进入调整");
	}
	else
	{
		OLED_Printf(0, 16, OLED_8X16, "%s:%d",
					ThresholdSetting_GetItemName(current_index),
					ThresholdSetting_GetCurrentValue(current_index));
		OLED_Printf(0, 32, OLED_8X16, "KEY1:减 KEY2:加");
	}
	if (mode == THRESHOLD_SETTING_WAIT_CONFIRM)
	{
		OLED_Printf(0, 48, OLED_8X16, "长按KEY2:退出");
	}
	else
	{
		OLED_Printf(0, 48, OLED_8X16, "长按KEY1:返回");
	}

	OLED_Update();
}
