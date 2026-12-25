#ifndef PID_H_
#define PID_H_
#include "core.h"

#define PWM_MAX_CMP 720

extern struct _pid pid1;

struct _pid
{
	float r;   			//定义设定值
	float c; 			//定义实际值
	float u; 			//定义控制控制器的输出值
	float e[3]; 		//定义上偏差值
	float Kp,Ki,Kd;     //定义比例、积分、微分系数
	float integral1;	//定义积分值
};

float  Buck_PID1_realize(float ob);		//PID函数的声明
void Buck_PID_init(void);				 	//PID参数初始化函数声明

#endif
