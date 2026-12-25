#include "SGP30.h"
#include "Delay.h"

uint32_t CO2Data, TVOCData; // 定义CO2浓度变量与TVOC浓度变量
unsigned long sgp30_dat;

// IIC发送一个字节
// 返回从机无应答
// 1，有应答
// 0，无应答
// 定义I2C2句柄（需在全局范围声明）
extern I2C_HandleTypeDef hi2c2;

// SGP30的I2C地址（7位地址）
#define SGP30_ADDR 0x58 << 1  // 左移1位包含读写位

/**
 * @brief 向SGP30发送一个字节数据
 * @param txd: 要发送的字节
 * @retval HAL状态: HAL_OK/HAL_ERROR/HAL_BUSY/HAL_TIMEOUT
 */
HAL_StatusTypeDef SGP30_IIC_Send_Byte(uint8_t txd)
{
    // 使用HAL库硬件I2C发送数据
    return HAL_I2C_Master_Transmit(&hi2c2, SGP30_ADDR, &txd, 1, 100);
}

/**
 * @brief 向SGP30发送多个字节数据
 * @param data: 数据缓冲区指针
 * @param len: 数据长度
 * @retval HAL状态: HAL_OK/HAL_ERROR/HAL_BUSY/HAL_TIMEOUT
 */
HAL_StatusTypeDef SGP30_IIC_Send_MultiByte(uint8_t *data, uint16_t len)
{
    return HAL_I2C_Master_Transmit(&hi2c2, SGP30_ADDR, data, len, 100);
}

/**
 * @brief 从SGP30读取一个字节数据
 * @param ack: 1-发送ACK，0-发送NACK
 * @retval 读取到的字节数据（0-255）
 */
uint8_t SGP30_IIC_Read_Byte(uint8_t ack)
{
    uint8_t data;
    // 读取1个字节，最后一个参数控制是否发送ACK
    // 硬件I2C中通过控制接收完成后的ACK行为
    HAL_I2C_Master_Receive(&hi2c2, SGP30_ADDR | 0x01, &data, 1, 100);
     
    return data;
}

/**
 * @brief 从SGP30读取多个字节数据
 * @param data: 接收数据缓冲区指针
 * @param len: 要读取的数据长度
 * @retval HAL状态: HAL_OK/HAL_ERROR/HAL_BUSY/HAL_TIMEOUT
 */
HAL_StatusTypeDef SGP30_IIC_Read_MultiByte(uint8_t *data, uint16_t len)
{
    // 读取多个字节（读操作需设置地址最低位为1）
    return HAL_I2C_Master_Receive(&hi2c2, SGP30_ADDR | 0x01, data, len, 100);
}

// 初始化IIC接口
void SGP30_Init(void)
{
  SGP30_Write(0x20, 0x03);
  //	SGP30_ad_write(0x20,0x61);
  //	SGP30_ad_write(0x01,0x00);
}



/**
 * @brief 向SGP30写入两个字节数据
 * @param a: 第一个字节
 * @param b: 第二个字节
 * @retval HAL状态: HAL_OK/HAL_ERROR/HAL_BUSY/HAL_TIMEOUT
 */
HAL_StatusTypeDef SGP30_Write(uint8_t a, uint8_t b)
{
    uint8_t data[2] = {a, b};
    
    // 硬件I2C自动处理起始位、地址发送、数据传输和停止位
    HAL_StatusTypeDef status = HAL_I2C_Master_Transmit(
        &hi2c2,       // I2C2句柄
        SGP30_ADDR_WRITE,  // 设备写地址
        data,         // 要发送的数据
        2,            // 数据长度
        100           // 超时时间(ms)
    );
    
    HAL_Delay(100);  // 保持原有的延迟
    return status;
}

/**
 * @brief 从SGP30读取数据（按原逻辑返回32位数据）
 * @retval 读取到的32位数据（包含4个字节，忽略CRC）
 */
uint32_t SGP30_Read(void)
{
    uint8_t data[5];  // 存储读取的数据（4字节有效数据+1字节CRC）
    uint32_t dat = 0;
    HAL_StatusTypeDef status;
    
    // 读取5个字节（硬件I2C自动处理ACK和NACK）
    status = HAL_I2C_Master_Receive(
        &hi2c2,       // I2C2句柄
        SGP30_ADDR_READ,   // 设备读地址
        data,         // 接收缓冲区
        5,            // 数据长度
        100           // 超时时间(ms)
    );
    
    if (status != HAL_OK)
    {
        return 0;  // 读取失败返回0
    }
    
    // 按原逻辑组合数据（忽略CRC字节，即data[2]）
    dat = (uint32_t)data[0] << 24;
    dat |= (uint32_t)data[1] << 16;
    dat |= (uint32_t)data[3] << 8;
    dat |= data[4];
    
    return dat;
}

void TVOC_Init(void)
{
  SGP30_Init(); // 初始化SGP30
  HAL_Delay(100);
  SGP30_Write(0x20, 0x08);
  sgp30_dat = SGP30_Read(); // 读取SGP30的值
  CO2Data = (sgp30_dat & 0xffff0000) >> 16;
  TVOCData = sgp30_dat & 0x0000ffff;
  // SGP30模块启动需要一定时间初始化，在初始化期间读取的CO2浓度为400ppm，TVOC为0ppd且稳定，因此上电后每隔500ms读取一次
  // SGP30模块的值，如果CO2浓度为400ppm，TVOC为0ppd，则显示错误信息“正在检测...”，直到SGP30模块初始化完成。
//  while (CO2Data == 400 && TVOCData == 0)
//  {
    SGP30_Write(0x20, 0x08);
    sgp30_dat = SGP30_Read();                 // 读取SGP30的值
    CO2Data = (sgp30_dat & 0xffff0000) >> 16; // 取出CO2浓度值
    TVOCData = sgp30_dat & 0x0000ffff;        // 取出TVOC值
//  }
}

void TVOC_DISPLAY(void)
{
  SGP30_Write(0x20, 0x08);
  sgp30_dat = SGP30_Read();                 // 读取SGP30的值
  CO2Data = (sgp30_dat & 0xffff0000) >> 16; // 取出CO2浓度值
  TVOCData = sgp30_dat & 0x0000ffff;        // 取出TVOC值
}
