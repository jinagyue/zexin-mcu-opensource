#include "sgp30.h"
#include "Delay.h"

u32 CO2Data, TVOCData; // 定义CO2浓度变量与TVOC浓度变量
unsigned long sgp30_dat;

void HX711_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOB_CLK_ENABLE(); // 使能GPIOB时钟

  // 配置SCL引脚
  GPIO_InitStruct.Pin = GPIO_PIN_5;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD; // 开漏输出
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  // 配置SDA引脚
  GPIO_InitStruct.Pin = GPIO_PIN_4;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

void SDA_OUT(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  GPIO_InitStruct.Pin = GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD; // 开漏输出
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

void SDA_IN(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  GPIO_InitStruct.Pin = GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT; // 输入模式
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

// 产生IIC起始信号
void SGP30_IIC_Start(void)
{
  SDA_OUT();
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_SET); // SDA = 1
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET); // SCL = 1
  Delay_us(20);

  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_RESET); // SDA = 0
  Delay_us(20);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET); // SCL = 0
}

// 产生IIC停止信号
void SGP30_IIC_Stop(void)
{
  SDA_OUT();
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_RESET); // STOP:when CLK is high DATA change form low to high
  Delay_us(20);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_SET); // 发送I2C总线结束信号
  Delay_us(20);
}

// 等待应答信号到来
// 返回值：1，接收应答失败
//        0，接收应答成功
u8 SGP30_IIC_Wait_Ack(void)
{
  u8 ucErrTime = 0;
  SDA_IN();
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_SET);
  Delay_us(10);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET);
  Delay_us(10);
  while (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_4))
  {
    ucErrTime++;
    if (ucErrTime > 250)
    {
      SGP30_IIC_Stop();
      return 1;
    }
  }
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET); // 时钟输出0
  return 0;
}

// 产生ACK应答
void SGP30_IIC_Ack(void)
{
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET);
  SDA_OUT();
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_RESET);
  Delay_us(20);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET);
  Delay_us(20);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET);
}

// 不产生ACK应答
void SGP30_IIC_NAck(void)
{
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET);
  SDA_OUT();
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_SET);
  Delay_us(20);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET);
  Delay_us(20);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET);
}

// IIC发送一个字节
// 返回从机无应答
// 1，有应答
// 0，无应答
void SGP30_IIC_Send_Byte(u8 txd)
{
  u8 t;
  SDA_OUT();
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET); // 拉低时钟开始数据传输
  for (t = 0; t < 8; t++)
  {
    if ((txd & 0x80) >> 7)
      HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_SET);
    else
      HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_RESET);
    txd <<= 1;
    Delay_us(20);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET);
    Delay_us(20);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET);
    Delay_us(20);
  }
  Delay_us(20);
}

// 读1个字节，ack=1时，发送ACK，ack=0，发送nACK
u16 SGP30_IIC_Read_Byte(u8 ack)
{
  u8 i;
  u16 receive = 0;
  SDA_IN();
  for (i = 0; i < 8; i++)
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET); // SCL = 0
    Delay_us(20);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET); // SCL = 1
    receive <<= 1;
    if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_4)) // 读取SDA
      receive++;
    Delay_us(20);
  }
  if (!ack)
    SGP30_IIC_NAck(); // 发送NACK
  else
    SGP30_IIC_Ack(); // 发送ACK
  return receive;
}

// 初始化IIC接口
void SGP30_Init(void)
{
  HX711_GPIO_Init();
  SGP30_Write(0x20, 0x03);
  //	SGP30_ad_write(0x20,0x61);
  //	SGP30_ad_write(0x01,0x00);
}

void SGP30_Write(u8 a, u8 b)
{
  SGP30_IIC_Start();
  SGP30_IIC_Send_Byte(SGP30_write); // 发送设备地址+写指令
  SGP30_IIC_Wait_Ack();
  SGP30_IIC_Send_Byte(a); // 发送控制字节
  SGP30_IIC_Wait_Ack();
  SGP30_IIC_Send_Byte(b);
  SGP30_IIC_Wait_Ack();
  SGP30_IIC_Stop();
  HAL_Delay(100);
}

u32 SGP30_Read(void)
{
  u32 dat;
  u8 crc;
  SGP30_IIC_Start();
  SGP30_IIC_Send_Byte(SGP30_read); // 发送设备地址+读指令
  SGP30_IIC_Wait_Ack();
  dat = SGP30_IIC_Read_Byte(1);
  dat <<= 8;
  dat += SGP30_IIC_Read_Byte(1);
  crc = SGP30_IIC_Read_Byte(1); // crc数据，忽略
  crc = crc;                    // 为了不出现编译警告
  dat <<= 8;
  dat += SGP30_IIC_Read_Byte(1);
  dat <<= 8;
  dat += SGP30_IIC_Read_Byte(0);
  SGP30_IIC_Stop();
  return (dat);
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