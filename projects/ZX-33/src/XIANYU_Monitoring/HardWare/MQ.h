#ifndef __MQ_H
#define __MQ_H

#include "main.h"

#define SMOG_PIN46_R	1000			//烟雾传感器管脚4、6接出到地的电阻值
#define CO_READ_TIMES	10				//定义CO传感器读取次数,读这么多次,然后取平均值

//C文件中定义的函数的声明
void CO_Init(void);
uint16_t ADC2_Average_Data(uint8_t ADC_Channel);
float CO_Get_Vol(void);
//float MQ7_PPM_Calibration();
float MQ7_GetPPM(void);
float MQ7_PPM_Calibration(void);
float MQ2_GetPPM(void);
#endif
