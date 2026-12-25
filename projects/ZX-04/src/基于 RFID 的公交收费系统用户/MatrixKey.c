#include <REGX52.H>
#include "Delay.h"

/**
  * @brief  矩阵键盘读取按键键码
  * @param  无
  * @retval KeyNumber 按下按键的键码值
			如果按键按下不放，程序会停留在此函数，松手的一瞬间，返回按键键码，没有按键按下时，返回0
  */
unsigned char MatrixKey()
{
	unsigned char KeyNumber=0;
	
	P2=0xFF;
	P2_3=0;
	if(P2_7==0){Delay(20);while(P2_7==0);Delay(20);KeyNumber=16;}
	if(P2_6==0){Delay(20);while(P2_6==0);Delay(20);KeyNumber=12;}
	if(P2_5==0){Delay(20);while(P2_5==0);Delay(20);KeyNumber=8;}
	if(P2_4==0){Delay(20);while(P2_4==0);Delay(20);KeyNumber=4;}
	
	P2=0xFF;
	P2_2=0;
	if(P2_7==0){Delay(20);while(P2_7==0);Delay(20);KeyNumber=15;}
	if(P2_6==0){Delay(20);while(P2_6==0);Delay(20);KeyNumber=11;}
	if(P2_5==0){Delay(20);while(P2_5==0);Delay(20);KeyNumber=7;}
	if(P2_4==0){Delay(20);while(P2_4==0);Delay(20);KeyNumber=3;}
	
	P2=0xFF;
	P2_1=0;
	if(P2_7==0){Delay(20);while(P2_7==0);Delay(20);KeyNumber=14;}
	if(P2_6==0){Delay(20);while(P2_6==0);Delay(20);KeyNumber=10;}
	if(P2_5==0){Delay(20);while(P2_5==0);Delay(20);KeyNumber=6;}
	if(P2_4==0){Delay(20);while(P2_4==0);Delay(20);KeyNumber=2;}
	
	P2=0xFF;
	P2_0=0;
	if(P2_7==0){Delay(20);while(P2_7==0);Delay(20);KeyNumber=13;}
	if(P2_6==0){Delay(20);while(P2_6==0);Delay(20);KeyNumber=9;}
	if(P2_5==0){Delay(20);while(P2_5==0);Delay(20);KeyNumber=5;}
	if(P2_4==0){Delay(20);while(P2_4==0);Delay(20);KeyNumber=1;}
	
	return KeyNumber;
}
