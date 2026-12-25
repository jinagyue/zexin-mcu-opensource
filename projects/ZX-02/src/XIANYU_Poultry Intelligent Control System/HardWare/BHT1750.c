#include "BHT1750.h"   
#include "i2c.h"   

#define  BHT1750_Addr	   0x23

// I2C写数据函数（HAL库版本）
void Hardware_IIC_WriteReg(uint8_t Data)
{
  // 发送起始信号
  HAL_I2C_Master_Transmit(&hi2c1, BHT1750_Addr << 1, &Data, 1, 100);
  // 自动包含地址发送、数据发送和停止信号
}

// I2C读数据函数（HAL库版本）
uint16_t Hardware_IIC_ReadReg(void)
{
  uint8_t data[2];
  uint16_t result;
  
  // 读取2个字节数据
  HAL_I2C_Master_Receive(&hi2c1, (BHT1750_Addr << 1) | 0x01, data, 2, 100);
  
  // 组合为16位数据
  result = (data[0] << 8) | data[1];
  return result;
}

// BH1750 I2C通信测试函数
uint8_t BH1750_TestConnection(void)
{
    HAL_StatusTypeDef status;
    
    // 发送电源开启命令
    status = HAL_I2C_Master_Transmit(&hi2c1, (BHT1750_Addr << 1), 
                                     (uint8_t[]){POWER_ON}, 1, 100);
    
    if (status != HAL_OK) {
        return 1; // 通信失败
    }
    
    HAL_Delay(10); // 等待设备稳定
    
    // 发送重置命令
    status = HAL_I2C_Master_Transmit(&hi2c1, (BHT1750_Addr << 1), 
                                     (uint8_t[]){MODULE_RESET}, 1, 100);
    
    if (status != HAL_OK) {
        return 1; // 通信失败
    }
    
    HAL_Delay(10); // 等待重置完成
    
    // 发送测量模式命令
    status = HAL_I2C_Master_Transmit(&hi2c1, (BHT1750_Addr << 1), 
                                     (uint8_t[]){Measure_Mode}, 1, 100);
    
    if (status != HAL_OK) {
        return 1; // 通信失败
    }
    
    return 0; // 通信成功
}

//BH1750s上电
void BH1750_Power_ON(void)
{
	Hardware_IIC_WriteReg(POWER_ON);
}

//BH1750s断电
void BH1750_Power_OFF(void)
{
	Hardware_IIC_WriteReg(POWER_OFF);
}

//BH1750复位	仅在上电时有效
void BH1750_RESET(void)
{
	Hardware_IIC_WriteReg(MODULE_RESET);
}

//BH1750初始化
void BH1750_Init(void)
{
	
	BH1750_Power_ON();	//BH1750s上电
	//BH1750_RESET();			//BH1750复位
	Hardware_IIC_WriteReg(Measure_Mode);
	HAL_Delay(120);
}

//获取光照强度
float LIght_Intensity(void)
{
	return (float)(Hardware_IIC_ReadReg()/1.1f*Resolurtion);
}
