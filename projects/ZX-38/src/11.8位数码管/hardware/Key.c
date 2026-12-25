#include "Key.h"

void Key_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOE,ENABLE);
	
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode=GPIO_Mode_IPU;
	GPIO_InitStructure.GPIO_Pin=GPIO_Pin_3|GPIO_Pin_4;//初始化oc通道的io口，设置成复用推挽输出
	GPIO_InitStructure.GPIO_Speed=GPIO_Speed_50MHz;
	GPIO_Init(GPIOE,&GPIO_InitStructure);
	
	GPIO_InitStructure.GPIO_Mode=GPIO_Mode_Out_PP;
	GPIO_InitStructure.GPIO_Pin=GPIO_Pin_10;//初始化oc通道的io口，设置成复用推挽输出
	GPIO_Init(GPIOE,&GPIO_InitStructure);
	
}


uint8_t Get_KeyNum(void)
{
	uint8_t Keynum=0;
	if(GPIO_ReadInputDataBit(GPIOE,GPIO_Pin_3)==0)
	{
		delay_us(50);
		while(GPIO_ReadInputDataBit(GPIOE,GPIO_Pin_3)==0);
		delay_us(50);
		Keynum= 1;
	}
	
	if(GPIO_ReadInputDataBit(GPIOE,GPIO_Pin_4)==0)
	{
		delay_us(50);
		while(GPIO_ReadInputDataBit(GPIOE,GPIO_Pin_4)==0);
		delay_us(50);
		Keynum= 2;
	}
	return Keynum;
}


