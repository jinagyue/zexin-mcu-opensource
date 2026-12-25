
/**
 * @file INA226.c
 * @brief INA226电流/功率监测芯片的驱动程序
 * 使用硬件I2C2接口与INA226通信
 */

#include "ina226.h"
#include "i2c.h"

/**
 * @brief INA226 I2C初始化
 * @note 使用Core/Src/i2c.c中已初始化的hi2c1，无需重复初始化
 */
void INA226_IIC_Init(void)
{
    // 使用项目中已初始化的hi2c1
}

/**
 * @brief 初始化INA226芯片
 * 配置芯片工作模式和校准值
 */
void INA226_Init(void)
{
    INA226_IIC_Init();
    HAL_Delay(10); // 等待芯片上电稳定

    // 配置寄存器: 64次平均值，全功能，连续模式
    INA226_SendData(WRITE_ADDR, Config_Reg, 0x4727);
    // 校准寄存器: 0.1R=0x33, 0.01R=0x200, 0.002R=0xA00 (单位1mA)
    INA226_SendData(WRITE_ADDR, Calib_Reg, 0x33);
}

/**
 * @brief 向INA226写入数据
 * @param addr 器件地址(7位)
 * @param reg 寄存器地址
 * @param data 要写入的16位数据
 */
void INA226_SendData(uint8_t addr, uint8_t reg, uint16_t data)
{
    uint8_t buf[2] = {(uint8_t)(data >> 8), (uint8_t)(data & 0xFF)};
    HAL_I2C_Mem_Write(&hi2c1, addr, reg, I2C_MEMADD_SIZE_8BIT, buf, 2, 100);
}

/**
 * @brief 从TNA226读取2字节数据
 * @param addr 器件地址(8位格式)
 * @param reg 寄存器地址
 * @return 读取到的16位数据
 */
uint16_t INA226_ReadReg(uint8_t addr, uint8_t reg)
{
    uint8_t buf[2] = {0};
    HAL_I2C_Mem_Read(&hi2c1, addr, reg, I2C_MEMADD_SIZE_8BIT, buf, 2, 100);
    return (buf[0] << 8) | buf[1];
}

/**
 * @brief 获取分流电流值
 * @param addr 器件地址(8位格式)
 * @return 分流电流值(原始数据)
 */
uint16_t INA226_GetShuntCurrent(uint8_t addr)
{
    return INA226_ReadReg(addr, Current_Reg);
}

/**
 * @brief 获取器件ID
 * @param addr 器件地址(8位格式)
 * @return 器件ID(应为0x2260)
 */
uint16_t INA226_Get_ID(uint8_t addr)
{
    return INA226_ReadReg(addr, ID_Reg);
}

/**
 * @brief 获取校准寄存器值
 * @param addr 器件地址(8位格式)
 * @return 校准寄存器当前值
 */
uint16_t INA226_GET_CAL_REG(uint8_t addr)
{
    return INA226_ReadReg(addr, Calib_Reg);
}

/**
 * @brief 获取总线电压值
 * @param addr 器件地址(8位格式)
 * @return 总线电压值(1.25mV/bit)
 */
uint16_t INA226_GetVoltage(uint8_t addr)
{
    return INA226_ReadReg(addr, Bus_V_Reg);
}

/**
 * @brief 获取分流电压值
 * @param addr 器件地址(8位格式)
 * @return 分流电压值(2.5uV/bit)，已处理负数情况
 */
uint16_t INA226_GetShuntVoltage(uint8_t addr)
{
    uint16_t temp = INA226_ReadReg(addr, Shunt_V_Reg);
    if (temp & 0x8000) // 处理负数情况
        temp = ~(temp - 1);
    return temp;
}

/**
 * @brief 获取功率值
 * @param addr 器件地址(8位格式)
 * @return 功率值(2.5mW/bit)
 */
uint16_t INA226_Get_Power(uint8_t addr)
{
    return INA226_ReadReg(addr, Power_Reg);
}
