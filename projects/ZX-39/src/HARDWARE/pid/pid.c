#include "pid.h"

struct _pid pid1;

/*************************************************************
函数名称：float  Buck_PID1_realize(float ob)
功能描述：电压单环PID函数，改变PWM变换占空比(pid.u)
输入:参考电压
输出:输出电压 
*************************************************************/
float  Buck_PID1_realize(float ob)
{
	pid1.r=ob;
	pid1.e[0]=pid1.r-pid1.c;
  pid1.u+=pid1.Kp*(pid1.e[0]-pid1.e[1])+pid1.Ki*pid1.e[0]+pid1.Kd*(pid1.e[0]-2*pid1.e[1]+pid1.e[2]);
	
	pid1.e[2]=pid1.e[1];
	pid1.e[1]=pid1.e[0];
	
	if(pid1.u>=PWM_MAX_CMP) pid1.u = PWM_MAX_CMP;
	if(pid1.u<=0) pid1.u = 0;
	
	return pid1.c;
}

/*************************************************************
函数名称：void Buck_PID_init(void)
功能描述：PID1初始化函数
输入:无
输出:无
*************************************************************/
void Buck_PID_init(void)
{
	pid1.r=0.0;
	pid1.c=0.0;
	pid1.u=0.0;
	pid1.e[0]=0.0;pid1.e[1]=0.0;pid1.e[2]=0.0;

	pid1.Kp=10;								//电压PID的比例系数
	pid1.Ki=0.3;									//电压PID的积分系数，减小静态误差（系数减小）
	pid1.Kd=2;								//电压PID的微分系数，增大系统阻尼（系数增加）
	pid1.integral1 = 0.0;
	
}


