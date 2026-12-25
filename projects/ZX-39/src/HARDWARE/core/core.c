#include "core.h"//功能函数头文件
#include "pid.h"//功能函数头文件
#include "adc.h"
#include "pwm.h"

struct  _FLAG  DF={0,0,0,0};//控制标志位

//软启动状态标志位
SState_M 	Buck_STState = SSInit;

/*****  噪声滤波     *******************
baseCoef：滤波系数，越小滤波越强；
i：通道，可供多个测量对象滤波
preCoef：上次滤波后计算的系数值
preTrend：上次滤波的数据变化方向
preData：上次滤波后的结果
newData：这次新采样的数据
***********************************************************************/
void Noise_Filter(float baseCoef, uint16_t i, float *preCoef, bool *preTrend, float *preData, float *newData)
{
  bool newTrend;
  if (newData[i] == preData[i]) return;
  if (newData[i] > preData[i]) newTrend = TRUE;
  else newTrend = FALSE;
  if (newTrend == preTrend[i])	preCoef[i] = preCoef[i] * 2;
  else preCoef[i] = baseCoef;
  preTrend[i] = newTrend;
  if(preCoef[i] < baseCoef) preCoef[i] = baseCoef;
  else if(preCoef[i] > 0.995) preCoef[i] = 0.995;
  preData[i] = preData[i] + (newData[i] - preData[i])* preCoef[i];
}

#define sCnt   8//ADC采样次数

float ADC1_RESULT_SER[2][sCnt];//ADC多次采样求平均数组
float ADVal_SUM[2]={0};//ADC多次采样总和
uint8_t pDataBuck_Iout=0,pDataBuck_Vout=0;

float Buck_Set_Run_Vout=12;//设置正常运行输出电压值 
float Buck_Set_Start_Vout=0.0;//设置启动时输出电压值 
uint32_t Buck_PID_Adjust=0;	//PID调节参数


struct  _IOP IO_Para={0.0,0.0,0,MIN_BUCK_DUTY};//输出参数
uint8_t ADC_SAMPLE_OVER_FLAG=0;


//滤波参数
float newData[2]={0.0};				//ADC 本次次的转换结果
float preCoef[2]={0.005};			//ADC 转换滤波噪声用的系数
bool preTrend[2]={TRUE};				//ADC 转换结果的变化趋势 true:变大，false:变小
float ADvalue[2]={0.0};	//ADC 前次的转换结果滤波后的值
/*
** ===================================================================
**     Funtion Name :   void ADCSample(void)
**     Description :    采样输出电压、输出电流、输入电压、输入电流、
												滑动变阻器值获取输出电压参考值
**     Parameters  :
**     Returns     :
** ===================================================================
*/

CCMRAM void ADCSample(void)
{

	uint8_t pMaxBuck_Vout=0, pMaxBuck_Vout2=0, pMinBuck_Vout=0, pMinBuck_Vout2=0;
	uint8_t pMaxBuck_Iout=0, pMaxBuck_Iout2=0, pMinBuck_Iout=0, pMinBuck_Iout2=0;
	uint8_t num;


			//将DMA中ADC数据转存
		ADC1_RESULT_SER[0][pDataBuck_Vout] = ADCConvertedValue[0];
		ADC1_RESULT_SER[1][pDataBuck_Iout] = ADCConvertedValue[1]-IO_Para.IoutOffset;

		
		//求ADC采样结果总和
		ADVal_SUM[0] += ADC1_RESULT_SER[0][pDataBuck_Vout++];
		ADVal_SUM[1] += ADC1_RESULT_SER[1][pDataBuck_Iout++];

		
		if(pDataBuck_Vout >= sCnt)//数据采样完成
		{
			pDataBuck_Vout = 0;
			pDataBuck_Iout = 0;			

			for(num=0;num<sCnt;num++) //去掉最大最小
			{
				if(ADC1_RESULT_SER[0][num] < ADC1_RESULT_SER[0][pMinBuck_Vout]) pMinBuck_Vout = num;
				if(ADC1_RESULT_SER[0][num] > ADC1_RESULT_SER[0][pMaxBuck_Vout]) pMaxBuck_Vout = num;
				
				if(ADC1_RESULT_SER[1][num] < ADC1_RESULT_SER[1][pMinBuck_Iout]) pMinBuck_Iout = num;
				if(ADC1_RESULT_SER[1][num] > ADC1_RESULT_SER[1][pMaxBuck_Iout]) pMaxBuck_Iout = num;
			}
	
			for(num=0;num<sCnt;num++) //去掉次大次小
			{ 			
				if(num != pMinBuck_Vout && ADC1_RESULT_SER[0][num] < ADC1_RESULT_SER[0][pMinBuck_Vout2]) pMinBuck_Vout2 = num;
				if(num != pMaxBuck_Vout && ADC1_RESULT_SER[0][num] > ADC1_RESULT_SER[0][pMaxBuck_Vout2]) pMaxBuck_Vout2 = num;
				
				if(num != pMinBuck_Iout && ADC1_RESULT_SER[1][num] < ADC1_RESULT_SER[1][pMinBuck_Iout2]) pMinBuck_Iout2 = num;
				if(num != pMaxBuck_Iout && ADC1_RESULT_SER[1][num] > ADC1_RESULT_SER[1][pMaxBuck_Iout2]) pMaxBuck_Iout2 = num;
			
			}
			newData[0] = (ADVal_SUM[0] - ADC1_RESULT_SER[0][pMaxBuck_Vout] - ADC1_RESULT_SER[0][pMaxBuck_Vout2] - ADC1_RESULT_SER[0][pMinBuck_Vout] - ADC1_RESULT_SER[0][pMinBuck_Vout2])/(sCnt-4); //去掉最大最小次大次小求平均
			newData[1] = (ADVal_SUM[1] - ADC1_RESULT_SER[1][pMaxBuck_Iout] - ADC1_RESULT_SER[1][pMaxBuck_Iout2] - ADC1_RESULT_SER[1][pMinBuck_Iout] - ADC1_RESULT_SER[1][pMinBuck_Iout2])/(sCnt-4); //去掉最大最小次大次小求平均

		
			newData[0]=(newData[0]*33.3/4096)*CAL_BUCK_VOUT_K+CAL_BUCK_VOUT_B;//输出电压 单位V
			newData[1]=(newData[1]*13.469/4096)*CAL_BUCK_IOUT_K+CAL_BUCK_IOUT_B;//输出电流 单位A
			
			
			if(newData[0]<0)newData[0]=0;
			if(newData[1]<0)newData[1]=0;
				
			Noise_Filter(0.5, 0, preCoef, preTrend, ADvalue, newData);
			Noise_Filter(0.5, 1, preCoef, preTrend, ADvalue, newData);
	

			IO_Para.Buck_Vout=ADvalue[0];
			IO_Para.Buck_Iout=ADvalue[1];

			
			for(num=0;num<2;num++) //将求和数组清零
			{
				ADVal_SUM[num] = 0.0;
				newData[num] = 0.0;
			}
	
			if(ADC_SAMPLE_OVER_FLAG == 1)//在定时器2中断函数中不需要调用
			{
				pid1.c = IO_Para.Buck_Vout; 							//令PID的输出电压等于采样回来的电压
				Buck_PID1_realize(Buck_Set_Start_Vout);					//调用PID函数，修改pid.u参数大小(即占空比)
				
				Buck_PID_Adjust = (uint32_t)pid1.u;
				
				//环路输出最大最小占空比限制
				if(Buck_PID_Adjust > IO_Para.BuckMaxDuty)
				Buck_PID_Adjust = IO_Para.BuckMaxDuty;	
				if(Buck_PID_Adjust < MIN_BUCK_DUTY)
				Buck_PID_Adjust = MIN_BUCK_DUTY;
				TIM_SetCompare1(TIM1,Buck_PID_Adjust);	
			}		
	}
}


#define VREF_K      0.1//递增或递减步长0.4V
/** ===================================================================
**     Funtion Name :void VrefGet(void)
**     Description : 启动或则调节输出电压时，缓慢增大Set_Start_Vout，逐步
											逼近Set_Run_Vout，防止过冲
**     Parameters  :
**     Returns     :
** ===================================================================*/
void VrefGet(void)
{
		//缓慢递增或缓慢递减电压参考值
	if( Buck_Set_Run_Vout> ( Buck_Set_Start_Vout + VREF_K))
			Buck_Set_Start_Vout = Buck_Set_Start_Vout + VREF_K;
	else if( Buck_Set_Run_Vout < ( Buck_Set_Start_Vout - VREF_K ))
			Buck_Set_Start_Vout =Buck_Set_Start_Vout - VREF_K;
	else
			Buck_Set_Start_Vout = Buck_Set_Run_Vout;

}

/** ===================================================================
**     Funtion Name :void Buck_StateM(void)
**     Description :   状态机函数，在5ms中断中运行，5ms运行一次
**     初始化状态
**     等外启动状态
**     启动状态
**     运行状态
**     故障状态
**     Parameters  :
**     Returns     :
** ===================================================================*/
void Buck_StateM(void)
{
	//判断状态类型
	switch(DF.Buck_SMFlag)
	{
		//初始化状态
		case  Init :Buck_StateMInit();
		break;
		//等待状态
		case  Wait :Buck_StateMWait();
		break;
		//软启动状态
		case  Rise :Buck_StateMRise();
		break;
		//运行状态
		case  Run :Buck_StateMRun();
		break;
		//故障状态
		case  Err :Buck_StateMErr();
		break;
	}
}
/** ===================================================================
**     Funtion Name :void Buck_StateMInit(void)
**     Description :   初始化状态函数，参数初始化
**     Parameters  :
**     Returns     :
** ===================================================================*/
void Buck_StateMInit(void)
{
	//相关参数初始化
	Buck_ValInit();
	//状态机跳转至等待软启状态
	DF.Buck_SMFlag  = Wait;
}

/** ===================================================================
**     Funtion Name :void Buck_ValInit(void)
**     Description :   相关参数初始化函数
**     Parameters  :
**     Returns     :
** ===================================================================*/
void Buck_ValInit(void)
{
	//关闭PWM
	DF.Buck_PWMENFlag=0;
	DISABLE_BUCK_SD;
	TIM_CCxCmd(TIM1, TIM_Channel_1, TIM_CCx_Disable);
	TIM_CCxNCmd(TIM1, TIM_Channel_1, TIM_CCxN_Disable);
	TIM_Cmd(TIM3, DISABLE);  //失能TIM3
	//清除故障标志位
	DF.Buck_ErrFlag=0;
	//限制占空比
	IO_Para.BuckMaxDuty= MIN_BUCK_DUTY;
	//环路计算变量初始化
	Buck_PID_init();
}

/** ===================================================================
**     Funtion Name :void Buck_StateMWait(void)
**     Description :   等待状态机，等待1S后无故障则软启
**     Parameters  :
**     Returns     :
** ===================================================================*/
void Buck_StateMWait(void)
{
	//计数器定义
	static uint16_t Buck_CntS = 0;
	static uint32_t	IoutSum=0;
	
	//关PWM
	DF.Buck_PWMENFlag=0;
	//计数器累加
	Buck_CntS ++;
	//等待*S，采样输出电流偏置好后， 且无故障情况,进入启动状态
	if(Buck_CntS>256)
	{
		Buck_CntS=256;
		if(DF.Buck_ErrFlag==F_NOERR)
		{
			//计数器清0
			Buck_CntS=0;
			IoutSum=0;
			//状态标志位跳转至等待状态
			DF.Buck_SMFlag  = Rise;
			//软启动子状态跳转至初始化状态
			Buck_STState = SSInit;
		}
	}
	else//进行输入和输出电流1.65V偏置求平均
	{
	  //输入输出电流偏置求和
		IoutSum += ADCConvertedValue[1];
    //256次数
    if(Buck_CntS==256)
    {
        //求平均
        IO_Para.IoutOffset = IoutSum >>8;
    }	
	}
}
/*
** ===================================================================
**     Funtion Name : void Buck_StateMRise(void)
**     Description :软启阶段
**     软启初始化
**     软启等待
**     开始软启
**     Parameters  : none
**     Returns     : none
** ===================================================================
*/
#define Buck_MAX_SSCNT       20//等待100ms
void Buck_StateMRise(void)
{
	//计时器
	static  uint16_t  Buck_Cnt = 0;
	//最大占空比限制计数器
	static  uint16_t	BuckMaxDutyCnt=0;

	//判断软启状态
	switch(Buck_STState)
	{
		//初始化状态
		case    SSInit:
		{
			//关闭PWM
			DF.Buck_PWMENFlag=0;		
			DISABLE_BUCK_SD;
			TIM_CCxCmd(TIM1, TIM_Channel_1, TIM_CCx_Disable);
			TIM_CCxNCmd(TIM1, TIM_Channel_1, TIM_CCxN_Disable);
			TIM_Cmd(TIM3, DISABLE);  //失能TIM3
			IO_Para.BuckMaxDuty = MIN_BUCK_DUTY;
			//环路计算变量初始化
			Buck_PID_init();
			//跳转至软启等待状态
			Buck_STState = SSWait;
			
			BuckMaxDutyCnt = 0;
			break;
		}
		//等待软启动状态
		case    SSWait:
		{
			//计数器累加
			Buck_Cnt++;
			//等待100ms
			if(Buck_Cnt> Buck_MAX_SSCNT)
			{
				//计数器清0
				Buck_Cnt = 0;
				//限制启动占空比
				IO_Para.BuckMaxDuty = MIN_BUCK_DUTY;
				//环路计算变量初始化
				Buck_PID_init();
				Buck_Set_Start_Vout=Buck_Set_Run_Vout/2;	                                   		
				Buck_STState = SSRun;	//跳转至软启状态		
			}
			break;
		}
		//软启动状态
		case    SSRun:
		{
			if(DF.Buck_PWMENFlag==0)//正式发波前环路变量清0
			{
				//环路计算变量初始化
				Buck_PID_init();				
				TIM_CCxCmd(TIM1, TIM_Channel_1, TIM_CCx_Enable);
				TIM_CCxNCmd(TIM1, TIM_Channel_1, TIM_CCxN_Enable);
				ENABLE_BUCK_SD;
				TIM_Cmd(TIM3, ENABLE);  //使能TIM3
			}
			//发波标志位置位
			DF.Buck_PWMENFlag=1;
			//最大占空比限制逐渐增加
			BuckMaxDutyCnt++;
			//最大占空比限制累加
			IO_Para.BuckMaxDuty = IO_Para.BuckMaxDuty + BuckMaxDutyCnt*2;
			//累加到最大值
			if(IO_Para.BuckMaxDuty > MAX_BUCK_DUTY)
				IO_Para.BuckMaxDuty  = MAX_BUCK_DUTY ;
			
			if(IO_Para.BuckMaxDuty==MAX_BUCK_DUTY)			
			{
				//状态机跳转至运行状态
				DF.Buck_SMFlag  = Run;
				//软启动子状态跳转至初始化状态
				Buck_STState = SSInit;	
			}
			break;
		}
		default:
		break;
	}
}
/*
** ===================================================================
**     Funtion Name :void Buck_StateMRun(void)
**     Description :正常运行，主处理函数在中断中运行
**     Parameters  : none
**     Returns     : none
** ===================================================================
*/
void Buck_StateMRun(void)
{

}

/*
** ===================================================================
**     Funtion Name :void StateMErr(void)
**     Description :故障状态
**     Parameters  : none
**     Returns     : none
** ===================================================================
*/
void Buck_StateMErr(void)
{
	//关闭PWM
	DF.Buck_PWMENFlag=0;
	DISABLE_BUCK_SD;
	TIM_CCxCmd(TIM1, TIM_Channel_1, TIM_CCx_Disable);
	TIM_CCxNCmd(TIM1, TIM_Channel_1, TIM_CCxN_Disable);
	TIM_Cmd(TIM3, DISABLE);  //失能TIM3
	//若故障消除跳转至等待重新软启
	if(DF.Buck_ErrFlag==F_NOERR)
			DF.Buck_SMFlag  = Rise;
}

/*
** ===================================================================
**     Funtion Name :void ShortOff(void)
**     Description :短路保护，可以重启10次
**     Parameters  : none
**     Returns     : none
** ===================================================================
*/
#define MAX_SHORT_I     5//短路电流判据5A
#define MIN_SHORT_V     3//短路电压判据3V

void ShortOff(void)
{
	static int32_t RSCnt = 0;
	static uint8_t RSNum =0 ;

	//当输出电流大于 *A，且电压小于*V时，可判定为发生短路保护
	if((IO_Para.Buck_Iout> MAX_SHORT_I)&&(IO_Para.Buck_Vout <MIN_SHORT_V))
	{
		//关闭PWM
		DF.Buck_PWMENFlag=0;
		DISABLE_BUCK_SD;
		TIM_CCxCmd(TIM1, TIM_Channel_1, TIM_CCx_Disable);
		TIM_CCxNCmd(TIM1, TIM_Channel_1, TIM_CCxN_Disable);
		TIM_Cmd(TIM3, DISABLE);  //失能TIM3
		//故障标志位
		setRegBits(DF.Buck_ErrFlag,F_SW_SHORT);
		//跳转至故障状态
		DF.Buck_SMFlag  =Err;
	}
	//输出短路保护恢复
	//当发生输出短路保护，关机后等待4S后清楚故障信息，进入等待状态等待重启
	if(getRegBits(DF.Buck_ErrFlag,F_SW_SHORT))
	{
		//等待故障清楚计数器累加
		RSCnt++;
		//等待2S
		if(RSCnt >400)
		{
			//计数器清零
			RSCnt=0;
			//短路重启只重启10次，10次后不重启
			if(RSNum > 10)
			{
				//确保不清除故障，不重启
				RSNum =11;
				//关闭PWM
				DF.Buck_PWMENFlag=0;
				DISABLE_BUCK_SD;
				TIM_CCxCmd(TIM1, TIM_Channel_1, TIM_CCx_Disable);
				TIM_CCxNCmd(TIM1, TIM_Channel_1, TIM_CCxN_Disable);
				TIM_Cmd(TIM3, DISABLE);  //失能TIM3
			}
			else
			{
				//短路重启计数器累加
				RSNum++;
				//清除过流保护故障标志位
				clrRegBits(DF.Buck_ErrFlag,F_SW_SHORT);
			}
		}
	}
}
/*
** ===================================================================
**     Funtion Name :void SwOCP(void)
**     Description :软件过流保护，可重启
**     Parameters  : none
**     Returns     : none
** ===================================================================
*/
#define MAX_OCP_VAL     3//3A过流保护点 
void SwOCP(void)
{
	//过流保护判据保持计数器定义
	static  uint16_t  OCPCnt=0;
	//故障清楚保持计数器定义
	static  uint16_t  RSCnt=0;
	//保留保护重启计数器
	static  uint16_t  RSNum=0;


	//当输出电流大于*A，且保持500ms
	if((IO_Para.Buck_Iout > MAX_OCP_VAL)&&(DF.Buck_SMFlag  ==Run))
	{
		//条件保持计时
		OCPCnt++;
		//条件保持50ms，则认为过流发生
		if(OCPCnt > 10)
		{
			//计数器清0
			OCPCnt  = 0;
			//关闭PWM
			DF.Buck_PWMENFlag=0;
			DISABLE_BUCK_SD;
			TIM_CCxCmd(TIM1, TIM_Channel_1, TIM_CCx_Disable);
			TIM_CCxNCmd(TIM1, TIM_Channel_1, TIM_CCxN_Disable);
			TIM_Cmd(TIM3, DISABLE);  //失能TIM3		
			//故障标志位
			setRegBits(DF.Buck_ErrFlag,F_SW_IOUT_OCP);
			//跳转至故障状态
			DF.Buck_SMFlag  =Err;
		}
	}
	else
		//计数器清0
		OCPCnt  = 0;

	//输出过流后恢复
	//当发生输出软件过流保护，关机后等待4S后清楚故障信息，进入等待状态等待重启
	if(getRegBits(DF.Buck_ErrFlag,F_SW_IOUT_OCP))
	{
		//等待故障清楚计数器累加
		RSCnt++;
		//等待2S
		if(RSCnt > 400)
		{
			//计数器清零
			RSCnt=0;
			//过流重启计数器累加
			RSNum++;
			//过流重启只重启10次，10次后不重启（严重故障）
			if(RSNum > 10 )
			{
				//确保不清除故障，不重启
				RSNum =11;
				//关闭PWM
				DF.Buck_PWMENFlag=0;
				DISABLE_BUCK_SD;
				TIM_CCxCmd(TIM1, TIM_Channel_1, TIM_CCx_Disable);
				TIM_CCxNCmd(TIM1, TIM_Channel_1, TIM_CCxN_Disable);
				TIM_Cmd(TIM3, DISABLE);  //失能TIM3			
			}
			else
			{
			 //清除过流保护故障标志位
				clrRegBits(DF.Buck_ErrFlag,F_SW_IOUT_OCP);
			}
		}
	}
}

/*
** ===================================================================
**     Funtion Name :void SwOVP(void)
**     Description :软件输出过压保护，不重启
**     Parameters  : none
**     Returns     : none
** ===================================================================
*/

#define MAX_VOUT_OVP_VAL    32//过压保护32V

void VoutSwOVP(void)
{
	//过压保护判据保持计数器定义
	static  uint16_t  OVPCnt=0;
	
	//当输出电压大于40V，且保持100ms
	if (IO_Para.Buck_Vout > MAX_VOUT_OVP_VAL)
	{
		//条件保持计时
		OVPCnt++;
		//条件保持10ms
		if(OVPCnt > 2)
		{
			//计时器清零
			OVPCnt=0;
			//关闭PWM
			DF.Buck_PWMENFlag=0;	
			DISABLE_BUCK_SD;
			TIM_CCxCmd(TIM1, TIM_Channel_1, TIM_CCx_Disable);
			TIM_CCxNCmd(TIM1, TIM_Channel_1, TIM_CCxN_Disable);
			TIM_Cmd(TIM3, DISABLE);  //失能TIM3		
			//故障标志位
			setRegBits(DF.Buck_ErrFlag,F_SW_VOUT_OVP);
			//跳转至故障状态
			DF.Buck_SMFlag  =Err;
		}
	}
	else
		OVPCnt = 0;
}


