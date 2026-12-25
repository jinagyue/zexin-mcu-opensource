#include "main.h"
uint16_t time;
uint16_t count;
int main(void)
{
	delay_init();
	uart_init(115200);
	NVIC_PriorityGroupConfig (NVIC_PriorityGroup_2 );
 	MAX7219_Init(0XFF,8,8);// 1110 0111
    Timer_Init(1000,72);
	Key_Init();	
	while(1)
	{
		MAX7219_Stopwatch(time);
		delay_ms(1);
	}
		
 }


void TIM4_IRQHandler(void)
{
	if(TIM_GetITStatus(TIM4,TIM_IT_Update)==SET)
	{
		count ++;
		if(count==100)
		{
			count=0;
			time++;
		}
		TIM_ClearITPendingBit(TIM4,TIM_IT_Update);

	}
}













