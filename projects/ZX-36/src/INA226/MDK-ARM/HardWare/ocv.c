#include "ocv.h"
#include "ina226.h"

INA226 CC, OCV; // 定义CC(充电电流)和OCV(开路电压)监测结构体

/**
 * @brief INA226应用示例
 * 使用步骤：
 * 1. 调用INA226_Init()初始化INA226芯片
 * 2. 定期调用Get_Vol()、Get_Cur()、Get_Pow()获取测量值
 * 3. 从CC结构体读取测量结果
 */

extern INA226 CC, OCV;
uint8_t CC_MODE[] = "CC MODE";
uint8_t Vol[] = "Voltage:";
uint8_t Cur[] = "Current:";
uint8_t Power[] = "Power:";

/**
 * @brief 测试USB CC模式函数
 *
 * 在OLED屏幕上显示电压、电流和功率值。
 *
 * @return 无返回值
 */
void USB_CC_TESTER(void)
{
	OLED_Printf(0, 0, OLED_8X16, "电压电流功率仪");
	OLED_ShowString(0, 16, (char *)Vol, OLED_8X16);
	OLED_ShowString(0, 32, (char *)Cur, OLED_8X16);
	OLED_ShowString(0, 48, (char *)Power, OLED_8X16);
	OLED_Update();
}

/**
 * @brief 显示电压电流功率仪信息
 *
 * 在OLED显示屏上显示电压、电流和功率信息，并通过串口输出相同的信息。
 *
 * @return 无
 */
void Show_CC(void)
{
	OLED_Clear();
	OLED_Printf(0, 0, OLED_8X16, "电压电流功率仪");
	OLED_Printf(0, 16, OLED_8X16, "Voltage:%.2f", ((float)CC.voltage_V + ((float)CC.voltage_mV / 100)) * 500);
	OLED_Printf(0, 32, OLED_8X16, "Current:%.2f", (float)CC.current_A + ((float)CC.current_mA / 1000));
	OLED_Printf(0, 48, OLED_8X16, "Power:%.2f", ((float)CC.power_W + ((float)CC.power_mW / 100)) * 500);
	OLED_Update();
	Serial_Printf_huart2("Voltage:%.2f,Current:%.2f,Power:%.2f\r\n", ((float)CC.voltage_V + ((float)CC.voltage_mV / 100)) * 500, (float)CC.current_A + ((float)CC.current_mA / 1000), ((float)CC.power_W + ((float)CC.power_mW / 100)) * 500);
}

/* 示例1: 完整测量流程 */
void Example_MeasureAll(void)
{
	// 1. 初始化INA226
	INA226_Init();

	// 2. 进行测量
	Get_Vol(); // 获取电压
	Get_Cur(); // 获取电流
	Get_Pow(); // 获取功率

	// 3. 使用测量结果
	// CC.voltage_V  - 电压整数部分(V)
	// CC.voltage_mV - 电压小数部分(mV)
	// CC.current_A  - 电流整数部分(A)
	// CC.current_mA - 电流小数部分(mA)
	// CC.power_W    - 功率整数部分(W)
	// CC.power_mW   - 功率小数部分(mW)
}

/* 示例2: 仅电压测量 */
float Example_GetVoltage(void)
{
	Get_Vol();
	return CC.voltage_V + (CC.voltage_mV / 1000.0f);
}

/* 示例3: 电流方向检测 */
uint8_t Example_IsCharging(void)
{
	Get_Cur();
	return (CC.current_signed == 1); // 1表示充电，0表示放电
}

/**
 * @brief 获取电压测量值
 * 将原始数据转换为实际电压值(V)
 */
void Get_Vol(void)
{
	uint16_t Vol;
	Vol = INA226_GetVoltage(WRITE_ADDR) / 8; // 1.25mV/bit -> V
	CC.voltage_V = Vol / 100;				 // 整数部分(V)
	CC.voltage_mV = Vol % 100;				 // 小数部分(mV)
}

/**
 * @brief 获取电流测量值
 * 自动检测电流方向(充电/放电)
 */
void Get_Cur(void)
{
	uint16_t Cur;
	Cur = INA226_GetShuntCurrent(WRITE_ADDR);
	CC.current_signed = 1; // 默认充电状态
	if (Cur & 0x8000)	   // 检测电流方向
	{
		Cur = ~(Cur - 1);	   // 处理负电流值
		CC.current_signed = 0; // 设置为放电状态
	}
	CC.current_A = Cur / 1000;	// 整数部分(A)
	CC.current_mA = Cur % 1000; // 小数部分(mA)
}

/**
 * @brief 获取功率测量值
 * 将原始数据转换为实际功率值(W)
 */
void Get_Pow(void)
{
	uint16_t Pow;
	Pow = (INA226_Get_Power(WRITE_ADDR) * 5) / 2; // 2.5mW/bit -> W
	CC.power_W = Pow / 100;						  // 整数部分(W)
	CC.power_mW = Pow % 100;					  // 小数部分(mW)
}
