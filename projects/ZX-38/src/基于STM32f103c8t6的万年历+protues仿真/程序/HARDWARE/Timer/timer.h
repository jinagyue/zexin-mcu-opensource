#ifndef __timer_H
#define __timer_H
#include "sys.h"


extern _Bool flag_timer;			//定时时间到标志位
extern _Bool flag_beep;				//报警标志位

void TIM2_Int_Init(u16 arr,u16 psc);//定时器3初始化

	
#endif
