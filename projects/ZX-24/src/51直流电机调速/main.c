#include <intrins.h>
#include <reg52.h>
#include <stdio.h>

#define uchar unsigned char
#define uint unsigned int

// 定义引脚
sbit motor = P2 ^ 7;

sbit A_MOTOR_A = P3 ^ 3; // 左电机A相编码器
sbit A_MOTOR_B = P0 ^ 2; // 左电机B相编码器

int speedA = 0;
int speedB = 0;

int currentCountA = 0;
int currentCountB = 0;

uint tuint = 65535;
uint tpwm = 1; // pwm周期为10000us tpwm变量表示pwm高电平时间，也相当于占空比 (仿真时，频率高时，电机反应慢。在实物上要加大频率)

uint A_B_flag = 0;
uint flagSpeed = 0;
uint GetSpeed_flag = 0;

//************************ PID *************************************
float err_now = 0, last_err = 0, last_last_err = 0; // 本次采样值，上次采样值，上上次采样值
float targetSpeed = 11;
float currentSpeed = 0;
float I = 0;

float kp = 300;
// float kp=250;
float ki = 0.5;
float kd = 0;

// 数据处理函数
float getfabs(float a)
{
	if (a >= 0)
		return a;
	else
		return -a;
}
// 初始化外部中断0用于左电机霍尔编码器
void initExtInt0()
{
	IT0 = 1; // 电平下降沿触发
	EX0 = 1; // 开启INT0中断
	EA = 1;	 // 开总中断
}

外部中断0中断服务程序
void extInt0_ISR(void) interrupt 0
{
	if (A_MOTOR_A == 0 && A_MOTOR_B == 1) // A相为高电平/B相为低电平  //正转
		currentCountA++;

	if (A_MOTOR_A == 1 && A_MOTOR_B == 0) // A相为低电平/B相为高电平  //反转
		currentCountA--;
}

// 定时器初始化函数
void Time0_Init()
{
}

/**
 * @brief Timer2初始化，用于PWM生成
 * @param freq PWM频率(Hz)
 */
void Timer2_Init(unsigned int freq)
{
	// 计算定时器重装值(12MHz时钟)
	unsigned int reload = 65536 - (12000000 / 12 / freq);
	RCAP2L = reload & 0xFF;
	RCAP2H = (reload >> 8) & 0xFF;

	// 定时器2配置
	T2CON = 0x00; // 16位自动重装模式
	ET2 = 1;	  // 使能定时器2中断
	TR2 = 1;	  // 启动定时器2
}
// 定时器0，1工作方式1
TMOD = 0x11; // 定时或者计数模式控制寄存器
ET0 = 1;	 // 打开定时器中断允许
EA = 1;		 // 打开总中断
TR0 = 1;	 // 打开定时器
}
void GetSpeed()
{
	// 求速度
	currentSpeed = 12000 * getfabs(currentCountA / 0.1); // 10us更新一次速度//只认大小不看方向
	currentCountA = 0;									 // 重新计数
}
//************************************************************************
/* PID 口诀
参数整定找最佳，从小到大顺序查
先是比例后积分，最后再把微分加
曲线振荡很频繁，比例度盘要放大
曲线漂浮绕大湾，比例度盘往小扳
曲线偏离回复慢，积分时间往下降
曲线波动周期长，积分时间再加长
曲线振荡频率快，先把微分降下来
动差大来波动慢。微分时间应加长
理想曲线两个波，前高后低4比1
一看二调多分析，调节质量不会低
*/
// 电机闭环调速
int PID() // 增量式PID
{
	int change = 0;

	err_now = targetSpeed - currentSpeed; // 当前误差
	if (targetSpeed >= currentSpeed)
	{
		if (targetSpeed - currentSpeed > 3)
			change = kp * (err_now - last_err) + I + kd * (err_now - 2 * last_err + last_last_err);
		else
			change = 0.2 * kp * (err_now - last_err) + 0.5 * I + kd * (err_now - 2 * last_err + last_last_err);
	}
	else if (currentSpeed > targetSpeed)
	{
		if (currentSpeed - targetSpeed > 3)
			change = kp * (err_now - last_err) + I + kd * (err_now - 2 * last_err + last_last_err);
		else
			change = 0.2 * kp * (err_now - last_err) + 0.5 * I + kd * (err_now - 2 * last_err + last_last_err);
	}

	// 存储上一次偏差
	last_last_err = last_err; // 上上时刻误差
	last_err = err_now;		  // 上时刻误差
	// 积分限幅
	I = I + ki * err_now * 10;
	if (I >= 100)
		I = 100;
	if (I <= -100)
		I = -100;
	return (change);
}
// 产生PWM
void timer0() interrupt 1
{

	GetSpeed();
	TH0 = (tuint - tpwm + 1) / 256;
	TL0 = (tuint - tpwm + 1) % 256;

	tpwm = tpwm + PID(); // 增量式PID
}

void Init_Ext_Time()
{
	initExtInt0(); // 初始化外部中断0
	initExtInt1(); // 初始化外部中断1
	Time0_Init();

	TH0 = TL0 = 255;
}
