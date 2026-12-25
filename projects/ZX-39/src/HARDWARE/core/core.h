#ifndef __CORE_H
#define __CORE_H	 

#include "sys.h"


//滤波变量类型
typedef enum {FALSE = 0,TRUE = 1} bool;

extern uint32_t PID_Adjust;	//PID调节参数
extern float Set_Start_Vout;//设置启动时输出电压值 
extern struct  _FLAG    DF;
extern struct  _IOP IO_Para;//输入输出参数
extern uint8_t ADC_SAMPLE_OVER_FLAG;

//函数声明
void ADCSample(void);

void Buck_StateM(void);
void Buck_StateMInit(void);
void Buck_StateMWait(void);
void Buck_StateMRise(void);
void Buck_StateMRun(void);
void Buck_StateMErr(void);
void Buck_ValInit(void);

void VrefGet(void);
void ShortOff(void);
void SwOCP(void);
void VoutSwOVP(void);

/*****************************故障类型*****************/
#define     F_NOERR      			0x0000//无故障
#define     F_SW_VOUT_UVP  		0x0004//输出欠压
#define     F_SW_VOUT_OVP    	0x0008//输出过压
#define     F_SW_IOUT_OCP    	0x0010//输出过流
#define     F_SW_SHORT  			0x0020//输出短路

#define MIN_BUCK_DUTY	50//BUCK最小占空比
#define MAX_BUCK_DUTY 670//BUCK最大占空比，93%
//输出参数结构体
struct _IOP
{
	float   Buck_Vout;//Buck 输出电压
	float   Buck_Iout;//输出电流
	int32_t		IoutOffset;//输出电流采样偏置
	int16_t		BuckMaxDuty;//Buck最大占空比
};

#define CAL_BUCK_VOUT_K	1.0057//Buck输出电压矫正K值
#define CAL_BUCK_VOUT_B	-0.1186//Buck输出电压矫正B值

#define CAL_BUCK_IOUT_K	1//输出电流矫正K值
#define CAL_BUCK_IOUT_B	0//输出电流矫正B值


//标志位定义
struct  _FLAG
{
	uint16_t	Buck_SMFlag;//状态机标志位
	uint16_t	Buck_CtrFlag;//控制标志位
	uint16_t  Buck_ErrFlag;//故障标志位
	uint8_t 	Buck_PWMENFlag;//启动标志位	
};

//状态机枚举量
typedef enum
{
    Init,//初始化
    Wait,//空闲等待
    Rise,//软启
    Run,//正常运行
    Err//故障
}STATE_M;


//软启动枚举变量
typedef enum
{
	SSInit,//软启初始化
	SSWait,//软启等待
	SSRun//开始软启
 } SState_M;



#define setRegBits(reg, mask)   (reg |= (unsigned int)(mask))
#define clrRegBits(reg, mask)  	(reg &= (unsigned int)(~(unsigned int)(mask)))
#define getRegBits(reg, mask)   (reg & (unsigned int)(mask))
#define getReg(reg)           	(reg)

#define CCMRAM  __attribute__((section("ccmram")))

#endif
