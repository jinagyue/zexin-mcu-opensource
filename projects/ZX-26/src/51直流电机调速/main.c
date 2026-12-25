#include <REGX52.H>	 // 8051单片机头文件
#include "Delay.h"	 // 延时函数
#include "Key.h"	 // 按键处理
#include "Timer0.h"	 // 定时器0
#include "LCD1602.h" // LCD1602显示屏驱动
#include "UART.h"	 // 串口通信
#include <stdio.h>	 // 标准IO,用于sprintf函数

// 电机控制引脚定义
sbit Motor = P2 ^ 7; // 电机PWM控制引脚
// 编码器引脚定义
sbit ENC_A = P3 ^ 2; // 正交编码器A相输入(外部中断1)
sbit ENC_B = P0 ^ 0; // 正交编码器B相输入
sbit button1 = P1 ^ 2; 
sbit button2 = P1 ^ 3; 
// 全局变量定义
int encoder_count = 0;			   // 编码器脉冲计数(用于测速)
unsigned int time = 0;			   // 计时变量
unsigned int Counter, Compare;	   // 计数器值和比较值，用于PWM输出
unsigned char KeyNum;			   // 按键值
unsigned char flag;				   // 定时标志
unsigned char time_flag = 1;	   // 时间标志
static unsigned int timeCount = 0; // 定时器计数

// PID控制参数设置
#define Velocity_Kp 0.1 // 速度环比例系数
#define Velocity_Ki 0.01	 // 速度环积分系数(当前未使用)
#define Vertical_Kd 0.2	 // 速度环微分系数(当前未使用)
#define TargetSpeed 300	 // 目标转速(编码器脉冲数/100ms)
int error = 0;			 // 当前误差
int integral = 0;		 // 积分项
int lastError = 0;		 // 上次误差
int output = 0;			 // PID输出

char speedStr[10];	// 定义一个字符串缓冲区，足够存储5位数字加一个结束符
char TargetStr[10];	// 定义一个字符串缓冲区，足够存储5位数字加一个结束符
char CompareStr[10]; // 定义一个字符串缓冲区，足够存储5位数字加一个结束符

/**
 * 速度环PID控制算法
 * 实现原理:
 * 1. 计算速度偏差(反馈值-期望值)
 * 2. 对偏差进行低通滤波
 * 3. 对滤波后的偏差进行积分(限幅处理)
 * 4. 计算PID输出: Kp*偏差 + Ki*积分项 + Kd*微分项
 * 注: 当前仅使用比例控制(Kp), Ki和Kd设为0
 */
int Velocity_A(int encoder_A, int encoder_expect_A)
{
	static int encoder_err, low_out, low_out_last, encoder_err_sum, PD_err;
	float a = 0.7; // 可根据情况稍微修改修改
	int PWM_out;
	// 1.计算速度偏差
	encoder_err = encoder_A - encoder_expect_A; // （反馈编码器值-期望编码器值）
	// 2.对速度偏差进行低通滤波
	// 公式：low_out=(1-a)*Ek+a*low_out_last;
	low_out = (1 - a) * encoder_err + a * low_out_last;
	PD_err = low_out - low_out_last;
	low_out_last = low_out;
	// 3.对速度偏差积分，积分出位移，速度的积分是位移
	encoder_err_sum += low_out_last;
	// 4.对积分进行限幅
	if (encoder_err_sum > 1000)
		encoder_err_sum = 1000;
	if (encoder_err_sum < -1000)
		encoder_err_sum = -1000;
	// 5.进行最后的计算
	PWM_out = Velocity_Kp * low_out + Velocity_Ki * encoder_err_sum + Vertical_Kd * PD_err;
	return PWM_out;
}

// 外部中断初始化
/**
 * 外部中断初始化函数
 * 配置INT1为下降沿触发模式
 * 使能INT1中断和全局中断
 */
void ExtInt_Init()
{
	IT0 = 1; // 设置INT1为下降沿触发
	EX0 = 1; // 使能INT1中断
	EA = 1;	 // 使能全局中断
}

void main()
{
	P0 = 1; // 初始化P0端口

	// 初始化各功能模块
	ExtInt_Init(); // 初始化外部中断(编码器)
	Timer0_Init(); // 初始化定时器0(10ms定时)
	LCD_Init();	   // 初始化LCD1602显示屏
	UART_Init();   // 初始化串口
	Timer2_Init(); // 初始化定时器2(PWM生成)

	// LCD显示初始化
	LCD_PutString(0, 0, "Speed:      RPM");
	LCD_PutString(1, 0, "PWM=");

	// 电机控制初始化
	Compare =20; // 初始PWM占空比
	P2_4 = 1;	 // 设置电机方向(正转)
	P2_5 = 0;	 // 设置电机方向(正转)
	P2_6= 1;	 // 设置电机方向(正转)
	while (1)
	{
		KeyNum = Key();
		if (KeyNum == 1) // 按键1增加占空比
		{
			KeyNum=0;
			Compare += 5;
			if (Compare > 100)
				Compare = 100;
		}
		if (KeyNum == 2) // 按键2减少占空比
		{
			KeyNum=0;
			Compare -= 5;
			if (Compare < 0)
				Compare = 0;
		}
		if (flag == 1) // 10ms * 10 = 100ms
		{
			LCD_PutString(0, 7, "     "); // 第0行显示实际转速
			LCD_PutString(1, 4, "      "); // 第0行显示实际转速
//			LCD_PutString(1, 7, "    "); // 第0行显示实际转速
										 // 显示实际转速和目标转速
			sprintf(speedStr, "%d", (encoder_count/6));
//			sprintf(TargetStr, "%d", TargetSpeed);
			sprintf(CompareStr, "%d%%", Compare);
			LCD_PutString(0, 7, speedStr);	// 第0行显示实际转速
//			LCD_PutString(1, 7, TargetStr); // 第1行显示目标转速
			LCD_PutString(1, 5, CompareStr); // 第1行显示目标转速
//			output = Velocity_A(encoder_count, TargetSpeed); // 调用PID算法计算PWM占空比

//			Compare = (unsigned int)output; // PWN输出
//			if(Compare>=100)
//				Compare=0;
//			if(Compare<=0)
//				Compare=0;
			encoder_count = 0; // 重置计数器
			timeCount = 0;
			flag = 0;
			EX0 = 1;
			TR0 = 1;
		}
	}
}

// INT0中断服务函数（处理A相边沿）
void Int0_ISR() interrupt 0 {
    // 根据B相电平判断方向
    if (ENC_B) {
        encoder_count++;  // A相边沿+B相高→正转
    } else {
        encoder_count--;  // A相边沿+B相低→反转
    }
}

///**
// * INT1中断服务函数(处理编码器A相信号)
// * 根据A相和B相电平变化判断电机转向并计数
// */
//void Int1_ISR() interrupt 2
//{
//	if (!ENC_A)
//	{
//		encoder_count++; // B相边沿触发时A相为低→正转
//	}
//	else
//	{
//		encoder_count--; // B相边沿触发时A相为高→反转
//	}
//}



/**
 * 定时器0中断服务函数(10ms定时)
 * 用于:
 * 1. 维护定时计数器
 * 2. 每100ms触发一次速度计算和显示更新
 */
void Timer0_Routine() interrupt 1
{
	TL0 = 0xE0;	 // 重装定时初值(10ms)
	TH0 = 0xB1;	 // 重装定时初值(10ms)
	timeCount++; // 定时计数器递增

	// 每1000ms(10*10ms)执行一次
	if (timeCount >= 50)
	{
		flag = 1; // 设置标志位触发主循环处理
		EX0 = 0;  // 暂时关闭外部中断
		TR0 = 0;  // 暂停定时器0
	}
}

/**
 * 定时器2中断服务函数(PWM生成)
 * 产生1ms周期的PWM信号控制电机速度
 * 占空比由Compare值决定
 */
void Timer2_Routine() interrupt 5
{
	TF2 = 0;	   // 清除中断标志
	RCAP2L = 0x9C; // 重装定时初值低位
	RCAP2H = 0xFF; // 重装定时初值高位

	Counter++;		// 计数器递增
	Counter %= 100; // 限制计数范围(0-99),周期1ms

	// PWM输出控制
	if (Counter < Compare)
	{
		Motor = 1; // 输出高电平
	}
	else
	{
		Motor = 0; // 输出低电平
	}
}
