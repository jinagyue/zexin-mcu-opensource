/***********************************************

***********************************************/
#include "delay.h"
#include "LCD1602.h" 
#include "key.h"
#include "TIMER.h"

#include "led.h"
#include "ds1302.h"


#include "stdio.h" 	
#include "stdlib.h" 	

extern _Bool flag_timer;			//定时时间到标志位

unsigned char Timer_star =0;		//开始启动秒表标志位
unsigned char RRTimer_star =0;		//开始启动秒表倒计时标志位


unsigned char DDhour = 0, DDmin = 0 ,DDsec = 0 ;		//计时时间

extern unsigned char RRhour ;		//默认倒计时
extern unsigned char RRmin ;
extern unsigned char RRSec ;

extern unsigned int RRtime;

int main(void)
{	
	unsigned char DDDec = 0;
	unsigned char RRRec = 0;
	_Bool Alarm = 0;
	_Bool DDAlarm = 0;
	_Bool RRAlarm = 0;
	
	unsigned char Dis_Mode = 0;
	
	unsigned char key_value = 0;					//按键返回值
	
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);	//设置中断优先级分组为组2：2位抢占优先级，2位响应优先级
	Lcd1602_Init();									//液晶1602初始化
	LED_Init();
	KEY_Init();										//初始化端口

	DS1302_Init();  			   					//DS1302初始化
	KEY_Init();
	TIM2_Int_Init(199,7199);
 	while(1)
	{	
		
		if(flag_timer==1)					    //200毫秒赋一次值 flag_timer是标志位
		{
			flag_timer = 0;					    //清除标志  等待下一次200ms
			
			DS1302_ReadTime();							//读取DS1302

		}
		if(Timer_star==1)				//启动计时
		{
			if(DDDec!=Timer_info.sec)	//时间走了一秒？
			{
				DDDec = Timer_info.sec;
				DDsec++;
				if(DDsec>=60)
				{
					DDsec = 0;
					DDmin++;
				}
				if(DDmin>=60)
				{
					DDmin = 0;
					DDhour = 0;
				}
				
			}	
		}
		

		key_value = KEY_Scan(0);		 			//按键单击
		switch(key_value)
		{
			case 1:
				KEY_Set();	
			break;
			case 2:
				BEEP = 1;						//取消报警
			break;
			
			case 4:
				KEY_Set_Alarm();				//设置闹钟	
			break;
			
			case 5:								//
				Lcd1602_Write_Com(0x01);    	//清除LCD的显示内容
				Lcd1602_String(0,0,"                 ");
				Lcd1602_String(0,1,"                 ");
				Dis_Mode++;
				if(Dis_Mode>2)
					Dis_Mode = 0;
			break;
				
			case 6:								//
				KEY_Set_DSS();					//设置倒计时
			break;

		}
		switch(Dis_Mode)
		{
			case 0:			//显示时钟
				DS1302_Time();
			break;
			case 1:			//计时功能
				Lcd1602_String(0,0,"Time:");			  		//显示时间
				Lcd1602_Write_Data(DDhour/10+0x30);
				Lcd1602_Write_Data(DDhour%10+0x30);
				Lcd1602_Write_Data(':');
				Lcd1602_Write_Data(DDmin/10+0x30);
				Lcd1602_Write_Data(DDmin%10+0x30);
				Lcd1602_Write_Data(':');
				Lcd1602_Write_Data(DDsec/10+0x30);
				Lcd1602_Write_Data(DDsec%10+0x30);
			
			
				if(KEY5==0)	   						//开始计时
				{
					while(KEY5==0);
					if(Timer_star==0||Timer_star==2)//如果没有开始计时 则打开计时
					{
						Timer_star = 1;				//开始计时
					}
					else if(Timer_star==1)
					{
						Timer_star = 2;				//暂停计时
					}	
						
				}
				if(KEY6==0)	   						//复位计时
				{
					while(KEY6==0);
					if(Timer_star==2)				//如果暂停计时了 就复位清零
					{
						Timer_star = 0;				//停止计时 
						DDhour = DDmin = DDsec = 0;	//清零
					}
					
						
				}	
			break;
				
				
			case 2:			//倒计时功能
				
				Lcd1602_String(0,0,"DTime:");			  		//显示时间
				Lcd1602_Write_Data(RRtime/3600/10+0x30);
				Lcd1602_Write_Data(RRtime/3600%10+0x30);
				Lcd1602_Write_Data(':');
				Lcd1602_Write_Data(RRtime/60/10+0x30);
				Lcd1602_Write_Data(RRtime/60%10+0x30);
				Lcd1602_Write_Data(':');
				Lcd1602_Write_Data(RRtime%60/10+0x30);
				Lcd1602_Write_Data(RRtime%60%10+0x30);
				if(RRTimer_star==1&&RRtime>0)					//D倒计时开始？
				{
					if(RRRec!=Timer_info.sec)	//时间走了一秒？
					{
						RRRec = Timer_info.sec;
						RRtime --;
						
						if(RRtime==0)
						{
							RRhour = RRmin = RRSec = 0;
							BEEP = 0;					//开报警
							RRTimer_star = 0;
						}
					}	
				}
				if(KEY5==0)	   						//开始计时
				{
					while(KEY5==0);
					if(RRTimer_star==0||RRTimer_star==2)//如果没有开始计时 则打开计时
					{
						RRTimer_star = 1;				//开始计时
					}
					else if(RRTimer_star==1)
					{
						RRTimer_star = 2;				//暂停计时
					}	
						
				}
				if(KEY6==0)	   							//复位计时
				{
					while(KEY6==0);
					if(RRTimer_star==2)					//如果暂停计时了 就复位清零
					{
						RRTimer_star = 0;				//停止计时 
						RRhour = RRmin = RRSec = 0;		//清零
					}
					
						
				}	
			break;
		}
		
		
		if(Timer_info.hou == Ahour&&Timer_info.min ==Amin )		//到达闹钟时间
		{
			if(Timer_info.sec==0)				//秒钟为0
			{
				if(Alarm==0)
				{
					Alarm = 1;
					BEEP = 0;					//开报警
			
				}
			}
			 
		}
		else
		{
			if(Alarm==1)
			{
				Alarm = 0;
				BEEP = 1;						//关报警
			
			}
		}
					
	}	
}

