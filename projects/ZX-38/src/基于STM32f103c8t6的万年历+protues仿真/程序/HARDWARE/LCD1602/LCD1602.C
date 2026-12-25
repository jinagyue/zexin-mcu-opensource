/******************************************************************************

 ******************************************************************************
*  文 件 名   : LCD1602.c
LCD1602驱动相关程序
******************************************************************************/
#include "LCD1602.h"
#include "delay.h"
#include "stdbool.h"


/************************************************************************
* 函数: void Lcd1602_InitPort(void)
* 描述: 液晶1602接口初始化
* 参数: none.
* 返回: none.
************************************************************************/
void Lcd1602_InitPort(void)
{
	GPIO_InitTypeDef  GPIO_InitStructure;						//定义结构体		
	
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA|GPIOCLK|RCC_APB2Periph_AFIO, ENABLE);//使能功能复用IO时钟，不开启复用时钟不能显示
 	GPIO_PinRemapConfig(GPIO_Remap_SWJ_Disable,ENABLE);     	//禁止JTAG和SWD
	GPIO_PinRemapConfig(GPIO_Remap_SWJ_JTAGDisable,ENABLE);     //禁止JTAG使能SWD 如果用到PB3 PB4需要加这句话

	
	GPIO_InitStructure.GPIO_Pin  = LCD_GPIO_DAT;				//数据口配置成开漏输出模式，此模式下读输入寄存器的值得到IO口状态
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_OD;   			//开漏输出
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;  
	GPIO_Init(LCD1602_GPIO , &GPIO_InitStructure);   			//IO口初始化函数（使能上述配置）

	GPIO_InitStructure.GPIO_Pin  = LCD_GPIO_CMD;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;  			//推挽输出   
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA , &GPIO_InitStructure); 
		
	GPIO_Write(LCD1602_GPIO ,0xffff);	 

}
/************************************************************************
* 函数: bit Lcd1602_Check_Busy(void)
* 描述: 查忙函数
* 参数: none.
* 返回: 1 ：忙
		0 ：不忙
************************************************************************/ 
_Bool Lcd1602_Check_Busy(void)     //查忙函数
{
	unsigned char busy;
	LCD_RS(0); 
	LCD_RW(1);  
	LCD_EN(1); 
	delay_us(10);
	busy=Text_Busy;
	LCD_EN(0); 
	return (busy);
}
/************************************************************************
* 函数: void Lcd1602_Lcd1602_Write_Com(unsigned char com)
* 描述: 液晶写命令
* 参数: com : 要写的命令
* 返回: none.
************************************************************************/
void Lcd1602_Write_Com(unsigned char dat)
{
	while(Lcd1602_Check_Busy());	//忙检测
	LCD_RS(0);      				//写指令时 RS = 0 RW = 0 ..EN 1->0
	LCD_RW(0);
	LCD_EN(0);
	delay_us(10);
	LCD_WriteData(dat);	  
	delay_us(10);
	LCD_EN(1);
	delay_us(10);
	LCD_EN(0);
}
/************************************************************************
* 函数: void Lcd1602_Write_Data(unsigned char dat)
* 描述: 液晶写数据  要显示什么字符就写入
* 参数: dat ：要写的数据
* 返回: none. 
************************************************************************/
void Lcd1602_Write_Data(unsigned char dat)
{
	while(Lcd1602_Check_Busy());	//忙检测
	LCD_RS(1);      				//写数据时 RS = 1 RW = 0 ..EN 1->0
	LCD_RW(0);
	LCD_EN(0);
	delay_us(10);
	LCD_WriteData(dat);	 
	delay_us(10);
	LCD_EN(1);
	delay_us(10);
	LCD_EN(0);
}
/************************************************************************
* 函数: void Lcd_Init(void)	
* 描述: LCD1602液晶初始化
* 参数: none.
* 返回: none. 
************************************************************************/
void Lcd1602_Init(void)
{	
	Lcd1602_InitPort();    			//初始化LCD1602 GPIO
	Lcd1602_Write_Com(0x38);    	//扩充指令操作
	Lcd1602_Write_Com(0x0c);    	//基本指令操作
	Lcd1602_Write_Com(0x06);    	//显示开，关光标;
	Lcd1602_Write_Com(0x01);    	//清除LCD的显示内容
}
/************************************************************************
* 函数: void write_string(unsigned char x,unsigned char y,unsigned char *string)
* 描述: 显示字符串函数
* 参数: x : x坐标
		y : y坐标
		*string : 要显示的字符串
* 返回: none.
************************************************************************/
void Lcd1602_String(unsigned char x,unsigned char y,unsigned char *string)	
{
	if(y==0)                  			 //设置行
		Lcd1602_Write_Com(0x80+x);       //第一行0x80开头
	else
		Lcd1602_Write_Com(0xc0+x);		 //第二行0xc0开头 
	while(*string)                       //字符串传地址			
	{
		Lcd1602_Write_Data(*string);
		string++;
	}
}


