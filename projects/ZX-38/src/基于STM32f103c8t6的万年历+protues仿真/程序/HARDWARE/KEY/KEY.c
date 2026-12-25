/******************************************************************************

 ******************************************************************************
*  文 件 名   : KEY.c
KEY键盘相关子程序
******************************************************************************/
#include "key.h"
#include "delay.h"
#include "LCD1602.h"
#include "ds1302.h"

	
#include "string.h"
#include "stdio.h"

unsigned char Ahour = 8;		//默认闹钟8:30
unsigned char Amin = 30;


unsigned char RRhour = 0;		//默认倒计时
unsigned char RRmin = 0;
unsigned char RRSec = 0;

unsigned int RRtime = 0;;

/************************************************************************
* 函数: void KEY_Init(void)
* 描述: 按键相关端口初始化
* 参数: none.
* 返回: none.
* 备注:    
************************************************************************/
void KEY_Init(void) //IO初始化
{ 
 	GPIO_InitTypeDef GPIO_InitStructure;
 
 	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB,ENABLE);//使能PORTB 时钟
	
	GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_11|GPIO_Pin_12|GPIO_Pin_13|GPIO_Pin_14|GPIO_Pin_15;//KEY0-3
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU; 		//设置成上拉输入
 	GPIO_Init(GPIOB, &GPIO_InitStructure);				//初始化GPIO
	
 
 	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA,ENABLE);//使能PORTB 时钟
	
	GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_4|GPIO_Pin_5|GPIO_Pin_6;//
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU; 		//设置成上拉输入
 	GPIO_Init(GPIOA, &GPIO_InitStructure);				//初始化GPIO
}

/************************************************************************
* 函数: unsigned char KEY_Scan(unsigned char mode)
* 描述: 按键扫描程序
* 参数: mode: 0 不支持连续按下 1：支持连续按
* 返回: 0：无按键按下 1：key0按下 2：key1按下	 3：key2按下
* 备注:    
************************************************************************/
unsigned char KEY_Scan(unsigned char mode)
{
	static unsigned char Key_flag = 0; 			//按键松开标志位
	unsigned char Status = 0;					//按键状态标志位
	if(mode==1)	 Key_flag = 0; 					//支持连续按键触发
	if((KEY0==0||KEY1==0||KEY2==0||KEY3==0||KEY4==0||KEY7==0)&&Key_flag==0)//判断哪个按键按下 且按下之前按键是松开状态
	{
		delay_ms(30);							//消抖
		Key_flag = 1;  							//标志位为1说明按键按下了
		if(KEY0==0)	 Status = 1;	  			//赋值给状态标志
		else if(KEY1==0)	 Status = 2;
		else if(KEY2==0)	 Status = 3;	
		else if(KEY3==0)	 Status = 4;
		else if(KEY4==0)	 Status = 5;
		else if(KEY7==0)	 Status = 6;
	}
	else if(KEY0==1&&KEY1==1&&KEY2==1&&KEY3==1&&KEY4==1&&KEY7==1)			//按键被释放
	{	
		Key_flag = 0;							//释放标志位置0
		Status = 0;								//状态为0说明按键未按下
	}
	return Status;
}



/************************************************************************
* 函数: void KEY_Set(void)
* 描述: 设置时间信息函数
* 参数: none.
* 返回: none.
* 备注:    
************************************************************************/
void KEY_Set(void)
{
	unsigned char ic = 0;
	unsigned char disp[20];
	unsigned int syear = 0;
	
	unsigned char buf[7];
	unsigned char key_value = 0,key_value1 = 0;	//按键返回值
	
	unsigned char smonth,sday,shour,smin;		//临时变量
	syear =  Timer_info.year + 2000;
	smonth = Timer_info.mon;
	sday =   Timer_info.day;
	shour =  Timer_info.hou;
	smin =   Timer_info.min;
	Lcd1602_Write_Com(0x01);    			//清除LCD的显示内容
	
	while(1)
	{

	
		key_value = KEY_Scan(0);		 	//按键单击
		key_value1 = KEY_Scan(1);			//支持连按
		if(key_value==1)	  				//设置键再次按下
		{
			key_value = 0;
			ic=ic+1;						//切换设置选项
			if(ic>5)
				ic=0;
		}

		if(ic==0)				//年设置
		{
			if(key_value==2)
			{
				key_value = 0;
				syear++;
			}
			if(key_value==3)
			{
				key_value = 0;
				syear--;
			}

			
			sprintf((char*)disp,"Date>%d-%02d-%02d",syear,smonth,sday);			
			Lcd1602_String(0,0,disp);

			sprintf((char*)disp,"Time:%02d:%02d:%02d",shour,smin,0);
			Lcd1602_String(0,1,disp);

		}
		if(ic==1)				//月设置
		{
			if(key_value==2)
			{
				key_value = 0;	
				smonth++;
				if(smonth>12)
					smonth = 1;
			}
			if(key_value==3)
			{
				key_value = 0;
				if(smonth>1)
					smonth--;
			}

			
			sprintf((char*)disp,"Date:%d>%02d-%02d",syear,smonth,sday);			
			Lcd1602_String(0,0,disp);

			sprintf((char*)disp,"Time:%02d:%02d:%02d",shour,smin,0);
			Lcd1602_String(0,1,disp);

						
		}
		if(ic==2)				//日设置
		{
			if(key_value==2)
			{
				key_value = 0;		
				sday++;
				if(sday>31)
					sday = 1;
			}
			if(key_value==3)
			{
				key_value = 0;
				if(sday>1)
					sday--;
			}
		
			
			sprintf((char*)disp,"Date:%d-%02d>%02d",syear,smonth,sday);			
			Lcd1602_String(0,0,disp);

			sprintf((char*)disp,"Time:%02d:%02d:%02d",shour,smin,0);
			Lcd1602_String(0,1,(u8 *)disp);	
			
		}
		if(ic==3)				//时设置
		{
			if(key_value==2)
			{
				key_value1 = 0;		
				shour++;
				if(shour>23)
					shour = 0;
			}
			if(key_value==3)
			{
				key_value = 0;
				if(shour>0)
					shour--;
			}
		
			
			sprintf((char*)disp,"Date:%d-%02d-%02d",syear,smonth,sday);			
			Lcd1602_String(0,0,(u8 *)disp);

			sprintf((char*)disp,"Time>%02d:%02d:%02d",shour,smin,0);
			Lcd1602_String(0,1,(u8 *)disp);
			
		}
		if(ic==4)				//分设置
		{
			if(key_value==2)
			{
				key_value = 0;	
				smin++;
				if(smin>59)
					smin = 0;
			}
			if(key_value==3)
			{
				key_value = 0;
				if(smin>0)
					smin--;
			}		
			sprintf((char*)disp,"Date:%d-%02d-%02d",syear,smonth,sday);			
			Lcd1602_String(0,0,(u8 *)disp);

			sprintf((char*)disp,"Time:%02d>%02d:%02d",shour,smin,0);
			Lcd1602_String(0,1,(u8 *)disp);	
			
		}	
		if(ic==5)				//退0出设置
		{	
			buf[1] = syear + 2000;
			buf[2] = smonth;
			buf[3] = sday;
			buf[4] = shour;
			buf[5] = smin;
			buf[6] = 0;
			DS1302_SetTime(buf);
			//RTC_Set(syear,smonth,sday,shour,smin,0);  //设置时间
			Lcd1602_Write_Com(0x01);    	//清除LCD的显示内容
			ic =0;
			break;
		}
	}
}
	
/************************************************************************
* 函数: void KEY_Set_Alarm(void)
* 描述: 设置闹钟
* 参数: none.
* 返回: none.
* 备注:    
************************************************************************/
void KEY_Set_Alarm(void)
{
	unsigned char ic = 0;
	unsigned char disp[20];

	unsigned char key_value = 0,key_value1 = 0;	//按键返回值
	
	Lcd1602_Write_Com(0x01);    	//清除LCD的显示内容
	Lcd1602_String(0,0,(u8 *)"   Set  Alarm   ");
	while(1)
	{

	
		key_value = KEY_Scan(0);		 	//按键单击
		key_value1 = KEY_Scan(1);			//支持连按
		if(key_value==4)	  				//设置键再次按下
		{
			key_value = 0;
			ic=ic+1;						//切换设置选项
			if(ic>2)
				ic=0;
		}
		
		if(ic==0)				//时设置
		{
			if(key_value1==2)
			{
				key_value1 = 0;		
				Ahour++;
				if(Ahour>23)
					Ahour = 0;
				delay_ms(50);
			}
			if(key_value1==3)
			{
				key_value1 = 0;
				if(Ahour>0)
					Ahour--;
				delay_ms(50);
			}
		

			sprintf((char*)disp,"Time>%02d:%02d",Ahour,Amin);
			Lcd1602_String(0,1,(u8 *)disp);
			
		}
		if(ic==1)				//分设置
		{
			if(key_value1==2)
			{
				key_value1 = 0;	
				Amin++;
				if(Amin>59)
					Amin = 0;
				delay_ms(50);
			}
			if(key_value1==3)
			{
				key_value1 = 0;
				if(Amin>0)
					Amin--;
				delay_ms(50);
			}		


			sprintf((char*)disp,"Time:%02d>%02d",Ahour,Amin);
			Lcd1602_String(0,1,(u8 *)disp);	
			
		}	
		if(ic==2)				//退0出设置
		{	
			Lcd1602_Write_Com(0x01);    	//清除LCD的显示内容
			ic =0;
			break;
		}
	}
}



/************************************************************************
* 函数: void KEY_Set_DSS(void)
* 描述: 设置倒计时
* 参数: none.
* 返回: none.
* 备注:    
************************************************************************/
void KEY_Set_DSS(void)
{
	unsigned char ic = 0;
	unsigned char disp[20];

	unsigned char key_value = 0,key_value1 = 0;	//按键返回值
	
	Lcd1602_Write_Com(0x01);    	//清除LCD的显示内容
	Lcd1602_String(0,0,(u8 *)"   Set  Time   ");
	while(1)
	{

	
		key_value = KEY_Scan(0);		 	//按键单击
		key_value1 = KEY_Scan(1);			//支持连按
		if(key_value==6)	  				//设置键再次按下
		{
			key_value = 0;
			ic=ic+1;						//切换设置选项
			if(ic>3)
				ic=0;
		}
		
		if(ic==0)				//时设置
		{
			if(key_value1==2)
			{
				key_value1 = 0;		
				RRhour++;
				if(RRhour>23)
					RRhour = 0;
				delay_ms(50);
			}
			if(key_value1==3)
			{
				key_value1 = 0;
				if(RRhour>0)
					RRhour--;
				delay_ms(50);
			}
		

			sprintf((char*)disp,"Time>%02d:%02d:%02d",RRhour,RRmin,RRSec);
			Lcd1602_String(0,1,(u8 *)disp);
			
		}
		if(ic==1)				//分设置
		{
			if(key_value1==2)
			{
				key_value1 = 0;	
				RRmin++;
				if(RRmin>59)
					RRmin = 0;
				delay_ms(50);
			}
			if(key_value1==3)
			{
				key_value1 = 0;
				if(RRmin>0)
					RRmin--;
				delay_ms(50);
			}		


			sprintf((char*)disp,"Time:%02d>%02d:%02d",RRhour,RRmin,RRSec);
			Lcd1602_String(0,1,(u8 *)disp);	
			
		}	
		if(ic==2)				//秒设置
		{
			if(key_value1==2)
			{
				key_value1 = 0;	
				RRSec++;
				if(RRSec>59)
					RRSec = 0;
				delay_ms(50);
			}
			if(key_value1==3)
			{
				key_value1 = 0;
				if(RRSec>0)
					RRSec--;
				delay_ms(50);
			}		


			sprintf((char*)disp,"Time:%02d:%02d>%02d",RRhour,RRmin,RRSec);
			Lcd1602_String(0,1,(u8 *)disp);	
			
		}
		if(ic==3)				//退0出设置
		{	
			Lcd1602_Write_Com(0x01);    	//清除LCD的显示内容
			RRtime = RRhour * 3600 + RRmin * 60 + RRSec;
			ic =0;
			break;
		}
	}
}
	

