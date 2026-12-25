#include <REGX52.H>

/**
 * @brief  定时器0初始化，10ms@12.000MHz
 * @param  无
 * @retval 无
 */
//void Timer0_Init(void)
//{
//	TMOD &= 0xF0; // 设置定时器模式
//	TMOD |= 0x01; // 设置定时器模式
//	TL0 = 0xB0;	  // 设置定时初值
//	TH0 = 0x3C;	  // 设置定时初值
//	TF0 = 0;	  // 清除TF0标志
//	TR0 = 1;	  // 定时器0开始计时
//	ET0 = 1;
//	EA = 1;
//	PT0 = 0;
//}




/**
  * @brief  定时器2初始化，100us@12.000MHz
  * @param  无
  * @retval 无
  */
void Timer2_Init(void)		
{
	T2MOD = 0;	//初始化模式寄存器
	T2CON = 0;	//初始化控制寄存器
	TL2 =0xF6;	//设置定时初值
	TH2 =0xFF;		//设置定时初值
	ET2=1;
	EA=1;
	PT2=0;
  TR2 = 1;		//定时器2开始计时
}


/*定时器中断函数模板
void Timer0_Routine() interrupt 1
{
	static unsigned int T0Count;
	TL0 = 0x9C;		//设置定时初值
	TH0 = 0xFF;		//设置定时初值
	T0Count++;
	if(T0Count>=1000)
	{
		T0Count=0;

	}
}
*/
