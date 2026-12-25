#ifndef	_DS1302_H_
#define	_DS1302_H_


/******************寄存器宏定义********************/
#define WRITE_DS1302_SECOND  0X80		  //写入“秒”寄存器
#define	WRITE_DS1302_MINUTE  0X82		  //写入“分”寄存器
#define	WRITE_DS1302_HOUR    0X84		  //写入“小时”寄存器
#define	WRITE_DS1302_DAY     0X86		  //写入“日”寄存器
#define	WRITE_DS1302_MONTH   0X88 		  //写入“月”寄存器
#define	WRITE_DS1302_WEEK    0X8A		  //写入“星期”寄存器
#define	WRITE_DS1302_YEAR    0X8C		  //写入“年”寄存器
#define WRITE_DS1302_REINIT_ADDR 0XC0		  //写入上电判断RAM寄存器
#define	READ_DS1302_SECOND	 0X81		  //读出“秒”寄存器
#define	READ_DS1302_MINUTE   0X83		  //读出“分”寄存器
#define	READ_DS1302_HOUR     0X85		  //读出“小时”寄存器
#define	READ_DS1302_DAY      0X87		  //读出“日期”寄存器
#define	READ_DS1302_MONTH    0X89		  //读出“月”寄存器
#define	READ_DS1302_WEEK     0X8B		  //读出“星期”寄存器
#define	READ_DS1302_YEAR	 0X8D		  //读出“年”寄存器
#define READ_DS1302_REINIT_ADDR 0XC1	  //读出上电判断RAM寄存器

#define WRITE_DS1302_Timing_Hour1 0XC2
#define WRITE_DS1302_Timing_Min1  0XC4
#define WRITE_DS1302_Timing_Hour2 0XC6
#define WRITE_DS1302_Timing_Min2  0XC8 
#define WRITE_MODE_STA			  0XCA
#define WRITE_WIN_STA             0XCC

#define READ_DS1302_Timing_Hour1 0XC3
#define READ_DS1302_Timing_Min1  0XC5
#define READ_DS1302_Timing_Hour2 0XC7
#define READ_DS1302_Timing_Min2  0XC9
#define READ_MODE_STA			 0XCB
#define READ_WIN_STA             0XCD

#define	DS1302_WRITE_PROTECT 0X8E 		  //写保护寄存器
#define DS1302_Trickl_Charge 0X90		  //慢速充电寄存器

/******************写保护设置宏定义********************/
// 注意:此处是十进制，下面“地址，数据发送子程序”中有转换
#define	DS1302_WRITE_PROTECT_NO 0 		  //写保护禁止
#define	DS1302_WRITE_PROTECT_OFF 128      //写保护允许


typedef struct
{	
	unsigned char year,mon,day,hou,min,week,sec;	

}TIMER_INFO;

extern TIMER_INFO Timer_info;


void DS1302_Init(void);

void DS1302_Time(void);				//格式化输出日期时间信息

void DS1302_SetTime(unsigned char* buf);

unsigned char RTC_Get_Week(unsigned int year,unsigned char month,unsigned char day);

void DS1302_ReadTime(void);


#endif
