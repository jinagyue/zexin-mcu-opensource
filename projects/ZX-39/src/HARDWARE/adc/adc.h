#ifndef __ADC_H
#define __ADC_H	
#include "sys.h"

//2个通道, 每个通道4个采样
#define ARRAYSIZE 2*1
extern u16 ADCConvertedValue[ARRAYSIZE];
void ADCx_InitConfig(void);
#endif 
