/******************************************************************************

 ******************************************************************************
*  文 件 名   : DS1302.c
DS1302子程序
******************************************************************************/

#include "delay.h"
#include "lcd1602.h"
#include "ds1302.h"

#include "string.h"
#include "stdio.h"
#include "stdbool.h"



/******************DS1302端口定义********************/
#define DS1302_SCLK   PAout(1)	//DS1302时钟信号
#define DS1302_DIO	  PAout(2)	//DS1302数据信号
#define DS1302_RST	  PAout(0)  //DS1302片选信号

#define DS1302_DIO_Read  PAin(2)	//输入



TIMER_INFO Timer_info;


/********************充电方式宏定义*********************/
// TCS TCS TCS TCS DS DS RS RS
//慢速充电选择（TCS）位（位4~7）控制快速充电器的选择，只有1010模式才能使慢速充电器工作
//所有其它模式将禁止慢速充电器工作
//DS1302上电时，慢速充电器被禁止
//（DS）位（位2~3）选择是一个二极管（01）还是两个二极管（10），如果DS为“00”或“11”，则充电器被禁止
//RS位（位0~1）选择连接在VCC2与VCC1之间的电阻：“00” 无；“01” 2K； “10” 4K； “11” 8K。
//如果RS为00，充电器被禁止，与TCS无关
//最大充电电流计算：Imax=(5.0V-二极管压降)/R
#define Hold_DS1302_Charge 160	//  =0XA5  即 1010 0101使用慢速充电器，选择一个二极管、一个电阻

/********************重新上电判断宏定义*********************/
#define DS1302_REINIT_DATA  6	//=0x55  即 0101 0101

/************************************************************************
* 函数: void DS1302_InitPort(void)
* 描述: DS1302端口初始化
* 参数: none.
* 返回: none.
* 备注： 
************************************************************************/
void DS1302_InitPort(void)
{
	GPIO_InitTypeDef  GPIO_InitStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);	 //使能端口时钟
	
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0|GPIO_Pin_1;	//
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; 		 //推挽输出
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;		 //IO口速度为50MHz
	GPIO_Init(GPIOA, &GPIO_InitStructure);					 //根据设定参数初始化
	GPIO_SetBits(GPIOA,GPIO_Pin_0|GPIO_Pin_1);				//输出高

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;	//
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; 		 //开漏模式
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;		 //IO口速度为50MHz
	GPIO_Init(GPIOA, &GPIO_InitStructure);					 //根据设定参数初始化
}
void DS1302_DIO_OUT(void)
{
	GPIO_InitTypeDef  GPIO_InitStructure;
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);	 //使能端口时钟

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;	//
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; 		 //开漏模式
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;		 //IO口速度为50MHz
	GPIO_Init(GPIOA, &GPIO_InitStructure);					 //根据设定参数初始化
	GPIO_SetBits(GPIOA,GPIO_Pin_2);							//输出高
}
void DS1302_DIO_IN(void)
{
	GPIO_InitTypeDef  GPIO_InitStructure;
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);	 //使能端口时钟

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;	//
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU; 		 	 //上拉模式
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;		 //IO口速度为50MHz
	GPIO_Init(GPIOA, &GPIO_InitStructure);					 //根据设定参数初始化

}
/************************************************************************
* 函数: void DS1302_Write(unsigned char addr,unsigned char dat)
* 描述: DS1302写对应地址数据
* 参数: addr：要写数据的地址    dat：要写的数据
* 返回: none.
* 备注：为了方便此处的dat为十进制
************************************************************************/ 
/*
0x81  36 秒寄存器  写36秒
0x81  1000 0001 &0000 0001 = 0000 0001   = 1
      0100 0000	&0000 0001 = 0000 0000	 = 0
	  0010 0000 &0000 0000 = 0000 0000   = 0
	  0001 0000 &0000 0001 = 0000 0000   = 0 
	  0000 1000 &0000 0001 = 0000 0000 = 0
	  0000 0100 &0000 0001 = 0000 0000 = 0
	  0000 0010 &0000 0001 = 0000 0000 = 0
	  0000 0001 &0000 0001 = 0000 0001 = 1
17 - > 0x11	 0001 0001
      00001 00001 &0000 00001   = 1
*/  
void DS1302_Write(unsigned char addr,unsigned char dat)	 
{
	unsigned char i,temp;
	dat=(dat/10)*16+dat%10;			//十进制转化成十六进制
	DS1302_RST=0;	  				//没有先前的低电平不能工作。，，，DS1302_CE的高电平启动一次数据的传输 
	DS1302_SCLK=0;
	DS1302_RST=1;					//DS1302片选上跳变打开数据传输
	for(i=0;i<8;i++)  				//循环8次位移
	{
		DS1302_SCLK=0;
		temp=addr;
		DS1302_DIO=(_Bool)(temp&0x01); //每次传送低字节
		addr=addr>>1;				 //右移一位
		delay_us(100);
		DS1302_SCLK=1;
	}

	for(i=0;i<8;i++)  				 //循环8次位移
	{
		DS1302_SCLK=0;
		temp=dat;
		DS1302_DIO=(_Bool)(temp&0x01); //每次传送低字节 
		dat=dat>>1;				 	 //右移一位
		delay_us(100);
		DS1302_SCLK=1;
	}
	DS1302_RST=0;					 //DS1302片选下跳变关闭数据传输
}
/************************************************************************
* 函数: void DS1302_Write(unsigned char addr,unsigned char dat)
* 描述: DS1302读对应地址写数据
* 参数: addr：要读数据的地址    
* 返回: dat：读到的数据
* 备注：为了方便此处的dat为十进制
************************************************************************/
unsigned char DS1302_Read(unsigned char addr)
{
	unsigned char i,temp,dat;
	DS1302_RST=0;	  				//没有先前的低电平不能工作。，，，DS1302_CE的高电平启动一次数据的传输 
	DS1302_SCLK=0;
	DS1302_RST=1;					//DS1302片选上跳变打开数据传输
	for(i=0;i<8;i++)  				//循环8次位移
	{
		DS1302_SCLK=0;
		temp=addr;
		DS1302_DIO = (_Bool)(temp&0x01);//每次传送低字节
		addr=addr>>1;				//右移一位
		delay_us(100);
		DS1302_SCLK=1;
	}

	for(i=0;i<8;i++)
	{
		DS1302_DIO_IN();
		if(DS1302_DIO_Read==1)
			dat|=0x80;
		DS1302_SCLK=1;
		dat=dat>>1;
		delay_us(100);
		DS1302_SCLK=0;
	}
	DS1302_DIO_OUT();
	DS1302_RST=0;					 //DS1302片选下跳变关闭数据传输
	dat=(dat/16)*10+dat%16;			 //十六进制转化成十进制
	return dat; 					 //注意：为了方便此处返回的值为十进制
}
/************************************************************************
* 函数: void DS1302_SetTime(unsigned char* buf)
* 描述: 设定时钟数据 年月日时分秒
* 参数: buf：数据缓存 buf格式为	    buf[0]为空 buf[1-6]为 年月日 时分秒 
* 返回: dat：读到的数据
* 备注：为了方便此处的dat为十进制
************************************************************************/
void DS1302_SetTime(unsigned char* buf)
{
	DS1302_Write(DS1302_WRITE_PROTECT,DS1302_WRITE_PROTECT_NO);	 //禁止写保护
	DS1302_Write(WRITE_DS1302_SECOND,buf[6]);	          	     //秒
	DS1302_Write(WRITE_DS1302_MINUTE,buf[5]);	 				 //分
	DS1302_Write(WRITE_DS1302_HOUR,buf[4]);	     				 //小时
	DS1302_Write(WRITE_DS1302_DAY,buf[3]);	     				 //日期
	DS1302_Write(WRITE_DS1302_MONTH,buf[2]);	 				 //月份
//	DS1302_Write(WRITE_DS1302_WEEK,0);	     					 //星期	 星期可利用公式计算出来 这个不用内部寄存器了
	DS1302_Write(WRITE_DS1302_YEAR,buf[1]);	     				 //年
	DS1302_Write(DS1302_Trickl_Charge,Hold_DS1302_Charge);	     //充电方式设置
	DS1302_Write(WRITE_DS1302_REINIT_ADDR,DS1302_REINIT_DATA);	 //用于主控制器重新上电判断

	DS1302_Write(DS1302_WRITE_PROTECT,DS1302_WRITE_PROTECT_OFF); //允许写保护
}

/************************************************************************
* 函数: void DS1302_Init(void)
* 描述: DS1302初始化
* 参数: none.
* 返回: none.
* 备注： 
************************************************************************/
void DS1302_Init(void)
{ 
	 unsigned char T_buf[7]={0,19,7,27,9,47,20};					 	//用与手动修改时间 修改相应参数即可		
	 DS1302_InitPort();
	 if(DS1302_Read(READ_DS1302_REINIT_ADDR)!=DS1302_REINIT_DATA)		 //判断是否是重新上电
	 {
		 DS1302_Write(DS1302_WRITE_PROTECT,DS1302_WRITE_PROTECT_NO);	 //禁止写保护
		 DS1302_SetTime(T_buf);	  										 //写入校准的参数

		 DS1302_Write(DS1302_Trickl_Charge,Hold_DS1302_Charge);	     	 //充电方式设置
		 DS1302_Write(WRITE_DS1302_REINIT_ADDR,DS1302_REINIT_DATA);	     //用于主控制器重新上电判断
		 DS1302_Write(WRITE_DS1302_Timing_Hour1,6);	          	 
		 DS1302_Write(WRITE_DS1302_Timing_Min1,30);	 			
		 DS1302_Write(WRITE_DS1302_Timing_Hour2,18);	     				 
		 DS1302_Write(WRITE_DS1302_Timing_Min2,20);	     				
		 DS1302_Write(DS1302_WRITE_PROTECT,DS1302_WRITE_PROTECT_OFF); 	 //允许写保护
	 }
	 else
	 {	   
	 	 DS1302_Write(DS1302_WRITE_PROTECT,DS1302_WRITE_PROTECT_NO);	 //禁止写保护
		 DS1302_Write(DS1302_Trickl_Charge,Hold_DS1302_Charge);	     	 //充电方式设置
		 DS1302_Write(DS1302_WRITE_PROTECT,DS1302_WRITE_PROTECT_OFF); 	 //允许写保护
	 }
	 
}
/************************************************************************
* 函数: void DS1302_ReadTime(void)
* 描述: DS1302读取日期时间
* 参数: none.
* 返回: none.
* 备注：读到的数据都已经转换为十进制了 
************************************************************************/
void DS1302_ReadTime(void)
{ 
	Timer_info.year=DS1302_Read(READ_DS1302_YEAR);
	Timer_info.mon=DS1302_Read(READ_DS1302_MONTH);
	Timer_info.day=DS1302_Read(READ_DS1302_DAY);
	Timer_info.hou=DS1302_Read(READ_DS1302_HOUR);
	Timer_info.min=DS1302_Read(READ_DS1302_MINUTE);
	Timer_info.sec=DS1302_Read(READ_DS1302_SECOND);
	Timer_info.week=RTC_Get_Week(Timer_info.year+2000,Timer_info.mon,Timer_info.day);
	
}

//月份数据表											 
 unsigned char const table_week[12]={0,3,3,6,1,4,6,2,5,0,3,5}; //月修正数据表	
/************************************************************************
* 函数: unsigned char RTC_Get_Week(unsigned int year,unsigned char month,unsigned char day)
* 描述: 获得现在是星期几	 功能描述:输入公历日期得到星期(只允许1901-2099年)
* 参数: 输入参数：公历年月日
* 返回: 星期号
* 备注：
************************************************************************/																						 
unsigned char RTC_Get_Week(unsigned int year,unsigned char month,unsigned char day)
{	
	unsigned short temp2;
	unsigned char yearH,yearL;
	
	yearH=year/100;	yearL=year%100; 
	// 如果为21世纪,年份数加100  
	if (yearH>19)   yearL+=100;
	// 所过闰年数只算1900年之后的  
	temp2=yearL+yearL/4;
	temp2=temp2%7; 
	temp2=temp2+day+table_week[month-1];
	if (yearL%4==0&&month<3)temp2--;
	return(temp2%7);
}	

/************************************************************************
* 函数: void Get_Week(unsigned char week)
* 描述: 显示星期
* 参数: week：星期
* 返回: none
* 备注：
************************************************************************/
void Get_Week(unsigned char week)
{
	switch(week)
	{
		case 1:
			Lcd1602_String(0,1,"Mon");
		break;
		
		case 2:
			Lcd1602_String(0,1,"Thu");
		break;
		
		case 3:
			Lcd1602_String(0,1,"Wed");
		break;
		
		case 4:
			Lcd1602_String(0,1,"Whu");
		break;
		
		case 5:
			Lcd1602_String(0,1,"Fri");
		break;
		
		case 6:
			Lcd1602_String(0,1,"Sat");
		break;
		
		case 0:
			Lcd1602_String(0,1,"Sun");
		break;
	
	}
}
/************************************************************************
* 函数: void DS1302_Time(void)	
* 描述: 格式化输出日期时间信息显示
* 参数: none.
* 返回: none.
* 备注: 
************************************************************************/
void DS1302_Time(void)								//格式化输出日期时间信息显示
{		
	Lcd1602_Write_Com(0x80);			  			//显示日期
	Lcd1602_Write_Data('2');
	Lcd1602_Write_Data('0');
	Lcd1602_Write_Data(Timer_info.year/10+0x30);
	Lcd1602_Write_Data(Timer_info.year%10+0x30);
	Lcd1602_Write_Data('-');
	Lcd1602_Write_Data(Timer_info.mon/10+0x30);
	Lcd1602_Write_Data(Timer_info.mon%10+0x30);
	Lcd1602_Write_Data('-');
	Lcd1602_Write_Data(Timer_info.day/10+0x30);
	Lcd1602_Write_Data(Timer_info.day%10+0x30);				

	Lcd1602_Write_Com(0xc0+8);				  		//显示时间
	Lcd1602_Write_Data(Timer_info.hou/10+0x30);
	Lcd1602_Write_Data(Timer_info.hou%10+0x30);
	Lcd1602_Write_Data(':');
	Lcd1602_Write_Data(Timer_info.min/10+0x30);
	Lcd1602_Write_Data(Timer_info.min%10+0x30);
	Lcd1602_Write_Data(':');
	Lcd1602_Write_Data(Timer_info.sec/10+0x30);
	Lcd1602_Write_Data(Timer_info.sec%10+0x30);
	
	Get_Week(Timer_info.week);						//显示周	
}
