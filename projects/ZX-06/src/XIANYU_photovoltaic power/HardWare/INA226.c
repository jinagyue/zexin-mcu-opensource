/**
 * @file INA226.c
 * @brief INA226电流/功率监测芯片的驱动程序
 * 使用硬件I2C接口与INA226通信
 */

#include "ina226.h"
#include "i2c.h" // 确保项目中包含了STM32 HAL库生成的i2c头文件
#include "serial.h"
// 如果OLED和串口输出函数定义在其他文件，请确保在这里引入相应的头文件
// #include "oled.h"
// #include "usart.h"
// #include "ocv.h"

INA226 CC;  // 充电电流监测结构体实例
INA226 OCV; // 开路电压监测结构体实例

#define INA226_BUS_VOLTAGE_LSB_V 0.00125f
#define INA226_SHUNT_VOLTAGE_LSB_MV 0.0025f
#define INA226_CURRENT_LSB_A 0.001f
#define INA226_POWER_LSB_W (25.0f * INA226_CURRENT_LSB_A)

uint8_t CC_MODE[] = "CC MODE";
uint8_t Vol[] = "Voltage:";
uint8_t Cur[] = "Current:";
uint8_t Power[] = "Power:";

/* ========================================================================= */
/* ========================== 底层 I2C 及 寄存器配置 ========================== */
/* ========================================================================= */

/**
 * @brief INA226 I2C初始化
 * @note 使用项目中已初始化的hi2c1，无需重复初始化
 */
void INA226_IIC_Init(void)
{
    // 已由CubeMX或外部代码初始化 hi2c1，此处留空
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
 * @param addr 器件地址(8位格式)
 * @param reg 寄存器地址
 * @param data 要写入的16位数据
 */
void INA226_SendData(uint8_t addr, uint8_t reg, uint16_t data)
{
    uint8_t buf[2] = {(uint8_t)(data >> 8), (uint8_t)(data & 0xFF)};
    HAL_I2C_Mem_Write(&hi2c1, addr, reg, I2C_MEMADD_SIZE_8BIT, buf, 2, 100);
}

/**
 * @brief 从INA226读取2字节数据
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

/* ========================================================================= */
/* ========================== 数据读取底层封装 ============================== */
/* ========================================================================= */

uint16_t INA226_GetShuntCurrent(uint8_t addr)
{
    return INA226_ReadReg(addr, Current_Reg);
}

uint16_t INA226_Get_ID(uint8_t addr)
{
    return INA226_ReadReg(addr, ID_Reg);
}

uint16_t INA226_GET_CAL_REG(uint8_t addr)
{
    return INA226_ReadReg(addr, Calib_Reg);
}

uint16_t INA226_GetVoltage(uint8_t addr)
{
    return INA226_ReadReg(addr, Bus_V_Reg);
}

uint16_t INA226_GetShuntVoltage(uint8_t addr)
{
    uint16_t temp = INA226_ReadReg(addr, Shunt_V_Reg);
    if (temp & 0x8000) // 处理负数情况
        temp = ~(temp - 1);
    return temp;
}

uint16_t INA226_Get_Power(uint8_t addr)
{
    return INA226_ReadReg(addr, Power_Reg);
}

void INA226_ReadRawData(uint8_t addr, INA226_RawData *raw)
{
    if (raw == NULL)
    {
        return;
    }

    raw->config_raw = INA226_ReadReg(addr, Config_Reg);
    raw->shunt_voltage_raw = (int16_t)INA226_ReadReg(addr, Shunt_V_Reg);
    raw->bus_voltage_raw = INA226_ReadReg(addr, Bus_V_Reg);
    raw->power_raw = INA226_ReadReg(addr, Power_Reg);
    raw->current_raw = (int16_t)INA226_ReadReg(addr, Current_Reg);
    raw->calibration_raw = INA226_ReadReg(addr, Calib_Reg);
    raw->manufacturer_id = INA226_ReadReg(addr, Manuf_ID_Reg);
    raw->die_id = INA226_ReadReg(addr, ID_Reg);
}

void INA226_PrintRawData(uint8_t addr)
{
    INA226_RawData raw;
    float bus_voltage_v;
    float shunt_voltage_mv;
    float current_a;
    float power_w;

    INA226_ReadRawData(addr, &raw);

    bus_voltage_v = raw.bus_voltage_raw * INA226_BUS_VOLTAGE_LSB_V;
    shunt_voltage_mv = raw.shunt_voltage_raw * INA226_SHUNT_VOLTAGE_LSB_MV;
    current_a = raw.current_raw * INA226_CURRENT_LSB_A;
    power_w = raw.power_raw * INA226_POWER_LSB_W;

    Serial_Printf_huart1("[INA226] CFG=0x%04X CAL=0x%04X MID=0x%04X DID=0x%04X\r\n",
                         raw.config_raw, raw.calibration_raw, raw.manufacturer_id, raw.die_id);
    Serial_Printf_huart1("[INA226] VBUS=0x%04X %.4fV VSHUNT=0x%04X %d %.4fmV\r\n",
                         raw.bus_voltage_raw, bus_voltage_v,
                         (uint16_t)raw.shunt_voltage_raw, (int)raw.shunt_voltage_raw, shunt_voltage_mv);
    Serial_Printf_huart1("[INA226] CURRENT=0x%04X %d %.4fA POWER=0x%04X %.4fW\r\n",
                         (uint16_t)raw.current_raw, (int)raw.current_raw, current_a,
                         raw.power_raw, power_w);
}

/* ========================================================================= */
/* ============================ 应用层 测量转换 ============================= */
/* ========================================================================= */

/**
 * @brief 获取电压测量值
 * 将原始数据转换为实际电压值(V)并存入结构体
 */
void Get_Vol(void)
{
    uint16_t Vol;
    Vol = INA226_GetVoltage(WRITE_ADDR) / 8; // 1.25mV/bit -> 缩放处理
    CC.voltage_V = Vol / 100;                // 整数部分
    CC.voltage_mV = Vol % 100;               // 小数部分
}

/**
 * @brief 获取电流测量值
 * 自动检测电流方向(充电/放电)并存入结构体
 */
void Get_Cur(void)
{
    uint16_t Cur;
    Cur = INA226_GetShuntCurrent(WRITE_ADDR);
    CC.current_signed = 1; // 默认充电状态
    if (Cur & 0x8000)      // 检测最高位符号位
    {
        Cur = ~(Cur - 1);      // 负数取反加一还原绝对值
        CC.current_signed = 0; // 设置为放电状态
    }
    CC.current_A = Cur / 1000;  // 整数部分(A)
    CC.current_mA = Cur % 1000; // 小数部分(mA)
}

/**
 * @brief 获取功率测量值
 * 将原始数据转换为实际功率值(W)并存入结构体
 */
void Get_Pow(void)
{
    uint16_t Pow;
    Pow = (INA226_Get_Power(WRITE_ADDR) * 5) / 2; // 2.5mW/bit 处理
    CC.power_W = Pow / 100;                       // 整数部分(W)
    CC.power_mW = Pow % 100;                      // 小数部分(mW)
}

/* ========================================================================= */
/* ============================ 应用层 显示与测试 =========================== */
/* ========================================================================= */

/**
 * @brief 测试USB CC模式函数：静态显示框架
 */
void USB_CC_TESTER(void)
{
    // 注意：需要确保项目中包含相关的OLED驱动函数
    OLED_Printf(0, 0, OLED_8X16, "电压电流功率仪");
    OLED_ShowString(0, 16, (char *)Vol, OLED_8X16);
    OLED_ShowString(0, 32, (char *)Cur, OLED_8X16);
    OLED_ShowString(0, 48, (char *)Power, OLED_8X16);
    OLED_Update();
}

/**
 * @brief 动态显示实时电压、电流和功率信息
 */
void Show_CC(void)
{
    OLED_Clear();
    OLED_Printf(0, 0, OLED_8X16, "电压电流功率仪");

    // 使用提取的数据结合具体硬件公式进行计算和显示
    float disp_voltage = ((float)CC.voltage_V + ((float)CC.voltage_mV / 100)) * 500;
    float disp_current = (float)CC.current_A + ((float)CC.current_mA / 1000);
    float disp_power = ((float)CC.power_W + ((float)CC.power_mW / 100)) * 500;

    OLED_Printf(0, 16, OLED_8X16, "Voltage:%.2f", disp_voltage);
    OLED_Printf(0, 32, OLED_8X16, "Current:%.2f", disp_current);
    OLED_Printf(0, 48, OLED_8X16, "Power:%.2f", disp_power);
    OLED_Update();

    // 串口打印 (假定Serial_Printf_huart2已在串口驱动中定义)
    printf("Voltage:%.2f,Current:%.2f,Power:%.2f\r\n", disp_voltage, disp_current, disp_power);
}

/* 示例1: 完整测量流程 */
void Example_MeasureAll(void)
{
    INA226_Init();

    Get_Vol(); // 获取电压
    Get_Cur(); // 获取电流
    Get_Pow(); // 获取功率
}

/* 示例2: 仅获取电压并返回浮点值 */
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
