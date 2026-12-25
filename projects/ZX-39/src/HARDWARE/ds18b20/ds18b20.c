/**
  ******************************************************************************
  * @file    ds18b20.c
  * @brief   DS18B20 数字温度传感器驱动实现
  * @note    单总线协议, PA0 数据引脚
  ******************************************************************************
  */

#include "ds18b20.h"

/* ======================== 单总线底层时序 (前置声明) ======================== */

/**
  * @brief  DS18B20 复位脉冲 + 应答检测
  * @retval 0=存在设备, 1=无设备
  */
static uint8_t DS18B20_Reset(void)
{
    uint8_t presence;

    /* 主机拉低 480us+ */
    DS18B20_DQ_L;
    delay_us(480);

    /* 主机释放总线 */
    DS18B20_DQ_H;
    delay_us(60);

    /* 采样应答: DS18B20 拉低 60~240us */
    presence = (uint8_t)(DS18B20_DQ_R ? 1 : 0);

    /* 等待应答完成 */
    delay_us(420);

    return presence;
}

/**
  * @brief  写一个 bit
  */
static void DS18B20_WriteBit(uint8_t bit)
{
    if (bit)
    {
        DS18B20_DQ_L;
        delay_us(2);
        DS18B20_DQ_H;
        delay_us(60);
    }
    else
    {
        DS18B20_DQ_L;
        delay_us(60);
        DS18B20_DQ_H;
        delay_us(2);
    }
}

/**
  * @brief  读一个 bit
  */
static uint8_t DS18B20_ReadBit(void)
{
    uint8_t bit;

    DS18B20_DQ_L;
    delay_us(2);
    DS18B20_DQ_H;
    delay_us(5);

    bit = (uint8_t)(DS18B20_DQ_R ? 1 : 0);

    delay_us(55);

    return bit;
}

/**
  * @brief  写一个字节 (LSB 优先)
  */
static void DS18B20_WriteByte(uint8_t data)
{
    uint8_t i;
    for (i = 0; i < 8; i++)
    {
        DS18B20_WriteBit(data & 0x01);
        data >>= 1;
    }
}

/**
  * @brief  读一个字节 (LSB 优先)
  */
static uint8_t DS18B20_ReadByte(void)
{
    uint8_t i, data = 0;
    for (i = 0; i < 8; i++)
    {
        data >>= 1;
        if (DS18B20_ReadBit())
            data |= 0x80;
    }
    return data;
}

/* ======================== 公共 API ======================== */

/**
  * @brief  初始化 DS18B20 的 GPIO 引脚
  * @retval 0=总线上有设备应答, 1=无设备
  */
uint8_t DS18B20_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    /* PA0 推挽输出 */
    RCC_APB2PeriphClockCmd(DS18B20_DQ_RCC, ENABLE);

    GPIO_InitStructure.GPIO_Pin  = DS18B20_DQ_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DS18B20_DQ_PORT, &GPIO_InitStructure);

    DS18B20_DQ_H;

    /* 执行一次复位检测 */
    return DS18B20_Reset();
}

/**
  * @brief  读取 DS18B20 温度值
  * @retval 温度值 (°C), 读取失败返回 -999.0
  */
float DS18B20_ReadTemp(void)
{
    uint8_t  tl, th;
    int16_t  temp_raw;
    float    temp;

    if (DS18B20_Reset())
        return -999.0f;

    DS18B20_WriteByte(DS18B20_CMD_SKIP_ROM);
    DS18B20_WriteByte(DS18B20_CMD_CONVERT_T);

    delay_ms(750);

    if (DS18B20_Reset())
        return -999.0f;

    DS18B20_WriteByte(DS18B20_CMD_SKIP_ROM);
    DS18B20_WriteByte(DS18B20_CMD_READ_SCRATCH);

    tl = DS18B20_ReadByte();
    th = DS18B20_ReadByte();

    temp_raw = (int16_t)(((uint16_t)th << 8) | tl);

    temp = (float)temp_raw * 0.0625f;

    return temp;
}
