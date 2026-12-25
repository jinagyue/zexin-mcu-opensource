#include <intrins.h> 
/**
 * @brief 延时函数，实现毫秒级延时
 * @param xms 延时的毫秒数
 * @retval 无
 */
void Delay(unsigned int xms)
{
	unsigned char i, j;
	while(xms--)
	{
		i = 2;
		j = 239;
		do
		{
			while (--j);
		} while (--i);
	}
}

void Delay5us(void)	//@12.000MHz
{
	_nop_();
}