#include "MAX7219.h"

//void LOAD(uint8_t val)
//{
//	GPIO_WriteBit (GPIOB,load,(BitAction)val);
//}

//void CLK(uint8_t val)
//{
//	GPIO_WriteBit (GPIOB,clk,(BitAction)val);
//}

//void DIN(uint8_t val)
//{
//	GPIO_WriteBit (GPIOB,din,(BitAction)val);
//}

/*写一个字节*/
void MAX7219_WriteByte (uint8_t byte)
{
	for(int i =0;i<8;i++)
	{
		CLK(0);
		DIN(byte&0x80);
		byte=byte<<1;
		CLK(1);
	}
}
/*写寄存器*/
void MAX7219_WriteReg(uint8_t Reg,uint8_t data)
{
	LOAD(0);
	MAX7219_WriteByte (Reg);
	MAX7219_WriteByte (data);
	LOAD(1);
}

/**
  * 函    数 显示内容 该函数为在BCD译码下的显示
  * 参    数 uint8_t location：在几位显示 1~8。
  * 参    数 uint8_t num：显示的数字（0~9，Line，E,H,L,P,blank）
  * 参    数 uint8_t dot: 是否需要小数点
  */
void MAX7219_ShowNum(uint8_t location,uint8_t num,uint8_t dot)
{
	if(dot==0)	MAX7219_WriteReg (location,num);
	else	
	{
		num |=0x80;
		MAX7219_WriteReg (location,num);		
	}
}

/**
  * 函    数 MAX7219_Clear 数码管清屏
  */
void MAX7219_Clear(void)
{
	for(int i=1;i<=8;i++)
	{
		MAX7219_ShowNum(i,blank,0);
	}
}
/**
  * 函    数 初始化MAX7219
  * 参    数 uint8_t BCD：D7~D0控制对于的数码管参与BCD译码。
  * 参    数 uint8_t Intensity：控制数码管的亮度 0~15(0表示熄灭)
  * 参    数 uint8_t DisplayNum: 数码管显示的个数：1~8
  */
void MAX7219_Init (uint8_t BCD,uint8_t Intensity,uint8_t DisplayNum)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB,ENABLE);
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode=GPIO_Mode_Out_PP;
	GPIO_InitStructure.GPIO_Pin=GPIO_Pin_0|GPIO_Pin_1|GPIO_Pin_2;
	GPIO_InitStructure.GPIO_Speed=GPIO_Speed_50MHz;
	GPIO_Init (GPIOB,&GPIO_InitStructure );

	/*先配置五个控制寄存器*/
	MAX7219_WriteReg (0x0c,0x01);//设置为正常模式
	MAX7219_WriteReg (0x09,BCD);//设置BCD译码，8个数码管均使用BCD译码
	MAX7219_WriteReg (0x0a,Intensity);//设置亮度
	
	DisplayNum-=1;
	MAX7219_WriteReg (0x0b,DisplayNum);//8个数码管参与显示
	
	MAX7219_WriteReg (0x0f,0x01);//测试模式，所有数码管全亮
	delay_ms(5000);
	MAX7219_WriteReg (0x0f,0x00);//正常显示模式
	
	MAX7219_Clear();
}
/**
  * 函    数 秒表
  * 参    数 定时器总时间
  */
void MAX7219_Stopwatch(uint16_t time)
{
		uint16_t times=time;
		uint16_t weishu;
		weishu=1+log10(times);
		for(int i=weishu;i>0;i--)
		{
			if(i==2) MAX7219_ShowNum(i,times/(int)(pow(10,i-1)),1);
			else 	 MAX7219_ShowNum(i,times/(int)(pow(10,i-1)),0);
			times=times%(int)pow(10,i-1);
		}
}












