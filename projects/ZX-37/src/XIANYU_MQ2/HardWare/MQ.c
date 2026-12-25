#include "MQ.h"                  // Device header

#define CAL_PPM  10  // 校准环境中PPM值
#define RL	     10  // RL阻值
#define R0	     16  // R0阻值
#define CO_READ_TIMES	10
u16 MQ7_Buffer[4];



//计算平均值
u16 ADC2_Average_Data(u8 ADC_Channel)
{
	u16 temp_val=0;
	u8 t;
	for(t=0;t<CO_READ_TIMES;t++)	//#define CO_READ_TIMES	10	定义烟雾传感器读取次数,读这么多次,然后取平均值

	{
		temp_val+=ADC_Value[0];	//读取ADC值
		HAL_Delay(5);
	}
	temp_val/=CO_READ_TIMES;//得到平均值
    return (u16)temp_val;//返回算出的ADC平均值
}

//float voltage = adc_value * (3.3 / 4096.0);  将ADC值转换为电压

/***********************************
		计算Rs的两种公式
float Rs = (3.3 * RL) / voltage - RL; 计算传感器的电阻  RL：负载电阻阻值
float RS = (3.3f - voltage) / voltage * RL;
************************************/

//float co_ppm = a * pow(Rs/R0, b); 使用校准曲线计算一氧化碳浓度
//a, b是MQ-7传感器模块校准曲线的系数.其值来源于MQ7的手册资料，a = 98.322, b = -1.458
//R0是器件在洁净空气中的电阻值，来自于MQ-7灵敏度特性曲线，R0 = RS / pow(CAL_PPM / 98.322, 1 / -1.458f);

//读取MQ7传感器的电压值
float CO_Get_Vol()
{
	u16 adc_value = 0;//这是从MQ-7传感器模块电压输出的ADC转换中获得的原始数字值，该值的范围为0到4095，将模拟电压表示为数字值
	float voltage = 0;//MQ-7传感器模块的电压输出，与一氧化碳的浓度成正比
	
	adc_value =ADC_Value[0];
	HAL_Delay(5);
	
    voltage  = (3.3/4096.0)*(adc_value);
	
	return voltage;
}


// 传感器校准函数，根据当前环境PPM值与测得的RS电压值，反推出R0值。
// 经过个人测试，在空气中测出R0为16
float MQ7_PPM_Calibration()
{
	float RS = 0;
	float R0S = 0;
	RS = (3.3f - CO_Get_Vol()) / CO_Get_Vol() * RL;//RL	10  // RL阻值
	R0S = RS / pow(CAL_PPM / 98.322, 1 / -1.458f);//CAL_PPM  10  // 校准环境中PPM值
	return R0S;
}



// 根据公式计算CO_ppm
float MQ7_GetPPM()
{
	float RS = (3.3f - CO_Get_Vol()) / CO_Get_Vol() * RL;
	float ppm = 98.322f * pow(RS/R0, -1.458f);
	if(ppm>500)
		ppm=500;
	return  ppm;
}

#define CAL_PPM_MQ_2 	20  	// 校准环境中PPM值
#define RL_MQ_2 			5		// RL阻值
static float R0_MQ_2  = 6.00; 	// 元件在洁净空气中的阻值

//得到ADC采样内部传感器的值
//取10次,然后平均
vu16 Get_ADCValue_MQ2(void)
{
	u32 val = 0;
	u8 times = 10;
	u8 count;
	for(count = 0; count < times; count++)
	{
		val += ADC_Value[0];//获取DMA通道值
		HAL_Delay(5);
	}
	return val/times;
}
 
// 传感器校准函数
void MQ2_PPM_Calibration(float RS)
{
    R0_MQ_2  = RS / pow(CAL_PPM_MQ_2  / 613.9f, 1 / -2.074f);
}
 
// MQ2传感器数据处理
float MQ2_GetPPM(void)
{	
		float Vrl = 3.3f * Get_ADCValue_MQ2() / 4096.f;  // 计算电压值
    Vrl = ( (float)( (int)( (Vrl + 0.005) * 100 ) ) ) / 100;  // 四舍五入保留两位小数
    float RS = (3.3f - Vrl) / Vrl * RL_MQ_2;  // 计算传感器电阻
    
    // 计算当前PPM值（使用临时变量）
    float current_ppm = 613.9f * pow(RS / R0_MQ_2, -2.074f);
    
    // 对当前计算结果进行限制
    if(current_ppm > 10000.0f) {
        current_ppm = 10000.0f;  // 限制最大值
    }
    else if(current_ppm < 0) {
        current_ppm = 0.0f;  // 防止负值
    }
    
    return current_ppm;  // 返回处理后的有效值
}

