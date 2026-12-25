#include "SGP30.h"
#include "Delay.h"
#include "stdio.h"
uint32_t CO2Data, TVOCData; // 定义CO2浓度变量与TVOC浓度变量
unsigned long sgp30_dat;

 
// IIC发送一个字节
// 返回从机无应答
// 1，有应答
// 0，无应答
// 定义I2C2句柄（需在全局范围声明）
#if  SGP30_Hardware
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
  while (CO2Data == 400 && TVOCData == 0)
  {
    SGP30_Write(0x20, 0x08);
    sgp30_dat = SGP30_Read();                 // 读取SGP30的值
    CO2Data = (sgp30_dat & 0xffff0000) >> 16; // 取出CO2浓度值
    TVOCData = sgp30_dat & 0x0000ffff;        // 取出TVOC值
  }
}

void TVOC_DISPLAY(void)
{
  SGP30_Write(0x20, 0x08);
  sgp30_dat = SGP30_Read();                 // 读取SGP30的值
  CO2Data = (sgp30_dat & 0xffff0000) >> 16; // 取出CO2浓度值
  TVOCData = sgp30_dat & 0x0000ffff;        // 取出TVOC值
}


/************************************************************************************************************************************/


#else

/******************************************************************
 * 函 数 名 称：SGP30_GPIO_Init
 * 函 数 说 明：SGP30的引脚初始化
 * 函 数 形 参：无
 * 函 数 返 回：无
 * 作       者：LC
 * 备       注：只是引脚初始化，真正初始化： SGP30_Init
******************************************************************/
void SGP30_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStructure = {0};  // HAL库建议初始化结构体为0

  // 使能GPIO端口时钟（PORT_SGP30需替换为实际端口，如GPIOB等）

  // 配置SDA和SCL引脚参数
  GPIO_InitStructure.Pin       = GPIO_SDA | GPIO_SCL;  // 引脚定义（保持与原代码一致）
  GPIO_InitStructure.Mode      = GPIO_MODE_OUTPUT_OD;  // 开漏输出模式（整合原OType_OD）
  GPIO_InitStructure.Pull      = GPIO_PULLUP;          // 上拉电阻（对应原PuPd_UP）
  GPIO_InitStructure.Speed     = GPIO_SPEED_FREQ_HIGH; // 高速模式（对应原100MHz）

  // HAL库GPIO初始化函数
  HAL_GPIO_Init(PORT_SGP30, &GPIO_InitStructure);

  // 初始化为高电平（对应原GPIO_SetBits）
  HAL_GPIO_WritePin(PORT_SGP30, GPIO_SDA | GPIO_SCL, GPIO_PIN_SET);
}


/******************************************************************
 * 函 数 名 称：IIC_Start
 * 函 数 说 明：IIC起始时序
 * 函 数 形 参：无
 * 函 数 返 回：无
 * 作       者：LC
 * 备       注：无
******************************************************************/
void IIC_Start(void)
{
        SDA_OUT();
        SCL(0);
        Delay_us(1);

        SDA(1);
        SCL(1);
        Delay_us(5);

        SDA(0);
        Delay_us(5);
        SCL(0);
        Delay_us(5);

}
/******************************************************************
 * 函 数 名 称：IIC_Stop
 * 函 数 说 明：IIC停止信号
 * 函 数 形 参：无
 * 函 数 返 回：无
 * 作       者：LC
 * 备       注：无
******************************************************************/
void IIC_Stop(void)
{
        SDA_OUT();

        SCL(0);
        SDA(0);

        SCL(1);
        Delay_us(5);
        SDA(1);
        Delay_us(5);

}

/******************************************************************
 * 函 数 名 称：IIC_Send_Ack
 * 函 数 说 明：主机发送应答或者非应答信号
 * 函 数 形 参：0发送应答  1发送非应答
 * 函 数 返 回：无
 * 作       者：LC
 * 备       注：无
******************************************************************/
void IIC_Send_Ack(unsigned char ack)
{
        SDA_OUT();
        SCL(0);
        SDA(0);
        Delay_us(5);
        if(!ack) SDA(0);
        else     SDA(1);
        SCL(1);
        Delay_us(5);
        SCL(0);
        SDA(1);
}


/******************************************************************
 * 函 数 名 称：I2C_WaitAck
 * 函 数 说 明：等待从机应答
 * 函 数 形 参：无
 * 函 数 返 回：0有应答  1超时无应答
 * 作       者：LC
 * 备       注：无
******************************************************************/
unsigned char I2C_WaitAck(void)
{

        char ack = 0;
        unsigned char ack_flag = 10;
        SCL(0);
        SDA(1);
        SDA_IN();
        Delay_us(5);
        SCL(1);
        Delay_us(5);

        while( (SDA_GET()==1) && ( ack_flag ) )
        {
                ack_flag--;
                Delay_us(5);
        }

        if( ack_flag <= 0 )
        {
                IIC_Stop();
                return 1;
        }
        else
        {
                SCL(0);
                SDA_OUT();
        }
        return ack;
}

/******************************************************************
 * 函 数 名 称：Send_Byte
 * 函 数 说 明：写入一个字节
 * 函 数 形 参：dat要写人的数据
 * 函 数 返 回：无
 * 作       者：LC
 * 备       注：无
******************************************************************/
void Send_Byte(uint8_t dat)
{
        int i = 0;
        SDA_OUT();
        SCL(0);//拉低时钟开始数据传输

        for( i = 0; i < 8; i++ )
        {
                SDA( (dat & 0x80) >> 7 );
                Delay_us(1);
                SCL(1);
                Delay_us(5);
                SCL(0);
                Delay_us(5);
                dat<<=1;
        }
}

/******************************************************************
 * 函 数 名 称：Read_Byte
 * 函 数 说 明：IIC读时序
 * 函 数 形 参：无
 * 函 数 返 回：读到的数据
 * 作       者：LC
 * 备       注：无
******************************************************************/
unsigned char Read_Byte(void)
{
        unsigned char i,receive=0;
        SDA_IN();//SDA设置为输入
        for(i=0;i<8;i++ )
        {
                SCL(0);
                Delay_us(5);
                SCL(1);
                Delay_us(5);
                receive<<=1;
                if( SDA_GET() )
                {
                        receive|=1;
                }
                Delay_us(5);
        }
        SCL(0);
  return receive;
}

/******************************************************************
 * 函 数 名 称：SGP30_Write
 * 函 数 说 明：SGP30写命令
 * 函 数 形 参：regaddr_H命令高8位   regaddr_L命令低8位
 * 函 数 返 回：无
 * 作       者：LC
 * 备       注：无
******************************************************************/
void SGP30_Write_cmd(uint8_t regaddr_H, uint8_t regaddr_L)
{
  IIC_Start();
  Send_Byte(0XB0); //发送器件地址+写指令
  I2C_WaitAck();
  Send_Byte(regaddr_H);           //发送控制地址
  I2C_WaitAck();
  Send_Byte(regaddr_L);    //发送数据
  I2C_WaitAck();
  IIC_Stop();
  HAL_Delay(100);
}

/******************************************************************
 * 函 数 名 称：
 * 函 数 说 明：
 * 函 数 形 参：
 * 函 数 返 回：
 * 作       者：LC
 * 备       注：SGP30获取的数据格式为：2位CO2数据+1位CO2的CRC校验+2位TVOC数据+1位TVOC的CRC校验。
                模块上电需要15s左右初始化，在初始化阶段读取的CO2浓度为400ppm，TVOC为0ppd且恒定不变。
                因此上电后一直读，直到TVOC不为0并且CO2不为400，SGP30模块才初始化完成。
                初始化完成后刚开始读出数据会波动比较大，属于正常现象，一段时间后会逐渐趋于稳定。
                气体类传感器比较容易受环境影响，测量数据出现波动是正常的，可以添加滤波函数进行滤波。
******************************************************************/
uint32_t SGP30_Read(void)
{
  uint32_t dat;
  uint8_t crc;

  IIC_Start();
  Send_Byte(0XB1); //发送器件地址+读指令
  I2C_WaitAck();

  dat = Read_Byte();//CO2数据高8位
  IIC_Send_Ack(0);
  dat <<= 8;

  dat += Read_Byte();//CO2数据低8位
  IIC_Send_Ack(0);

  crc = Read_Byte(); //CO2的CRC校验
  IIC_Send_Ack(0);
  crc = crc;


  dat <<= 8;
  dat += Read_Byte();//TVOC数据高8位
  IIC_Send_Ack(0);

  dat <<= 8;
  dat += Read_Byte();//TVOC数据低8位
  IIC_Send_Ack(1);

  IIC_Stop();
  return(dat);
}

/******************************************************************
 * 函 数 名 称：SGP30_Init
 * 函 数 说 明：SGP30初始化
 * 函 数 形 参：无
 * 函 数 返 回：无
 * 作       者：LC
 * 备       注：无
******************************************************************/
void SGP30_Init(void)
{
    SGP30_GPIO_Init();
    SGP30_Write_cmd(0x20, 0x03);
}


      
void TVOC_Init(void)
{
  SGP30_Init(); // 初始化SGP30
  HAL_Delay(100);
  SGP30_Write_cmd(0x20, 0x08);
  sgp30_dat = SGP30_Read(); // 读取SGP30的值
  CO2Data = (sgp30_dat & 0xffff0000) >> 16;
  TVOCData = sgp30_dat & 0x0000ffff;
  // SGP30模块启动需要一定时间初始化，在初始化期间读取的CO2浓度为400ppm，TVOC为0ppd且稳定，因此上电后每隔500ms读取一次
  // SGP30模块的值，如果CO2浓度为400ppm，TVOC为0ppd，则显示错误信息“正在检测...”，直到SGP30模块初始化完成。
//  while (CO2Data == 400 && TVOCData == 0)
//  {
    SGP30_Write_cmd(0x20, 0x08);
    sgp30_dat = SGP30_Read();                 // 读取SGP30的值
    CO2Data = (sgp30_dat & 0xffff0000) >> 16; // 取出CO2浓度值
    TVOCData = sgp30_dat & 0x0000ffff;        // 取出TVOC值
//  }
}
void TVOC_DISPLAY(void)
{
  SGP30_Write_cmd(0x20, 0x08);
  sgp30_dat = SGP30_Read();                 // 读取SGP30的值
  CO2Data = (sgp30_dat & 0xffff0000) >> 16; // 取出CO2浓度值
  TVOCData = sgp30_dat & 0x0000ffff;        // 取出TVOC值
}

#endif
