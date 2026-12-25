/**
 * @file INA226.h
 * @brief INA226电流/功率监测芯片驱动头文件
 */

#ifndef __INA226_H
#define __INA226_H

#include <stdint.h>
#include "main.h" // 包含HAL库相关定义

/* ----------------- 芯片I2C地址定义 ----------------- */
// 默认地址：A1=GND, A0=GND 时，7位地址为0x40，8位写地址为0x80
#define WRITE_ADDR 0x80

/* ----------------- INA226 寄存器地址 ----------------- */
#define Config_Reg 0x00   // 配置寄存器
#define Shunt_V_Reg 0x01  // 分流电压寄存器
#define Bus_V_Reg 0x02    // 总线电压寄存器
#define Power_Reg 0x03    // 功率寄存器
#define Current_Reg 0x04  // 电流寄存器
#define Calib_Reg 0x05    // 校准寄存器
#define Mask_En_Reg 0x06  // 屏蔽/使能寄存器
#define Alert_Reg 0x07    // 报警限值寄存器
#define Manuf_ID_Reg 0xFE // 制造商ID寄存器
#define ID_Reg 0xFF       // 芯片ID寄存器 (默认值: 0x2260)

/* ----------------- 数据结构体定义 ----------------- */
/**
 * @brief INA226 测量数据结构体
 */
typedef struct
{
    uint16_t voltage_V;     // 电压整数部分 (V)
    uint16_t voltage_mV;    // 电压小数部分 (mV)
    uint16_t current_A;     // 电流整数部分 (A)
    uint16_t current_mA;    // 电流小数部分 (mA)
    uint16_t power_W;       // 功率整数部分 (W)
    uint16_t power_mW;      // 功率小数部分 (mW)
    uint8_t current_signed; // 电流方向标志：1为充电，0为放电
} INA226;

/**
 * @brief INA226 原始寄存器快照
 */
typedef struct
{
    uint16_t config_raw;        // 配置寄存器原始值
    int16_t shunt_voltage_raw;  // 分流电压寄存器原始值（有符号）
    uint16_t bus_voltage_raw;   // 总线电压寄存器原始值
    uint16_t power_raw;         // 功率寄存器原始值
    int16_t current_raw;        // 电流寄存器原始值（有符号）
    uint16_t calibration_raw;   // 校准寄存器原始值
    uint16_t manufacturer_id;   // 厂商ID
    uint16_t die_id;            // 芯片ID
} INA226_RawData;

/* ----------------- 全局变量声明 ----------------- */
extern INA226 CC;
extern INA226 OCV;

/* ----------------- 底层驱动函数声明 ----------------- */
void INA226_IIC_Init(void);
void INA226_Init(void);
void INA226_SendData(uint8_t addr, uint8_t reg, uint16_t data);
uint16_t INA226_ReadReg(uint8_t addr, uint8_t reg);

uint16_t INA226_GetShuntCurrent(uint8_t addr);
uint16_t INA226_Get_ID(uint8_t addr);
uint16_t INA226_GET_CAL_REG(uint8_t addr);
uint16_t INA226_GetVoltage(uint8_t addr);
uint16_t INA226_GetShuntVoltage(uint8_t addr);
uint16_t INA226_Get_Power(uint8_t addr);
void INA226_ReadRawData(uint8_t addr, INA226_RawData *raw);
void INA226_PrintRawData(uint8_t addr);

/* ----------------- 应用层函数声明 ----------------- */
void Get_Vol(void);
void Get_Cur(void);
void Get_Pow(void);

void USB_CC_TESTER(void);
void Show_CC(void);
void Example_MeasureAll(void);
float Example_GetVoltage(void);
uint8_t Example_IsCharging(void);

#endif /* __INA226_H */
