#ifndef __OCV_H
#define __OCV_H

typedef struct
{
	unsigned char voltage_V;  // 电压整数位
	unsigned char voltage_mV; // 电压小数位

	unsigned char current_A;	  // 电流整数位
	unsigned int current_mA;	  // 电流小数位
	unsigned char current_signed; // 电流方向

	unsigned char power_W;	// 功率整数位
	unsigned char power_mW; // 功率小数位

} INA226;

extern INA226 CC, OCV;

void Get_Vol(void);
void Get_Cur(void);
void Get_Pow(void);
void USB_CC_TESTER(void);
void Example_MeasureAll(void);
void Show_CC(void);
#endif
