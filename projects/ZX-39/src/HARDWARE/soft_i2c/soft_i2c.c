/**
  ******************************************************************************
  * @file    soft_i2c.c
  * @brief   软件模拟 I2C (Bit-banging) 驱动实现
  * @note    基于 Philips I2C v2.1 协议
  *          I2C_Start / I2C_SendByte / I2C_WaitAck / I2C_Stop
  *          SCL = PB10, SDA = PB11, 开漏输出 + 内部上拉
  ******************************************************************************
  */

#include "soft_i2c.h"

/**
  * @brief  初始化软件 I2C 的 GPIO 引脚
  * @note   PB10(SCL), PB11(SDA) 配置为开漏输出, 启用内部上拉
  *         总线空闲状态: SCL=H, SDA=H
  * @param  无
  * @retval 无
  */
void Soft_I2C_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    /* 使能 GPIOB 时钟 */
    RCC_APB2PeriphClockCmd(SOFT_I2C_RCC, ENABLE);

    /* 配置 SCL (PB10) 和 SDA (PB11) 为开漏输出 */
    GPIO_InitStructure.GPIO_Pin  = SOFT_I2C_SCL_PIN | SOFT_I2C_SDA_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_OD;   /* 开漏输出 */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(SOFT_I2C_PORT, &GPIO_InitStructure);

    /* 总线空闲状态: SCL=H, SDA=H */
    SCL_H;
    SDA_H;
}

/**
  * @brief  产生 I2C 起始信号 (Start Condition)
  * @note   SCL 为高电平时, SDA 从高到低的跳变
  * @param  无
  * @retval 无
  */
void I2C_Start(void)
{
    /* 总线空闲态: SDA_H, SCL_H */

    SDA_H;
    I2C_HALF_PERIOD_DELAY;

    SCL_H;
    I2C_HALF_PERIOD_DELAY;

    /* SCL 为高时 SDA 下降 → 起始条件 */
    SDA_L;
    I2C_HALF_PERIOD_DELAY;

    /* 拉低 SCL, 准备发送数据 */
    SCL_L;
    I2C_HALF_PERIOD_DELAY;
}

/**
  * @brief  产生 I2C 停止信号 (Stop Condition)
  * @note   SCL 为高电平时, SDA 从低到高的跳变
  * @param  无
  * @retval 无
  */
void I2C_Stop(void)
{
    /* 先确保 SDA 为低 */
    SDA_L;
    I2C_HALF_PERIOD_DELAY;

    /* 释放 SCL */
    SCL_H;
    I2C_HALF_PERIOD_DELAY;

    /* SCL 为高时 SDA 上升 → 停止条件 */
    SDA_H;
    I2C_HALF_PERIOD_DELAY;
}

/**
  * @brief  等待从机应答 (ACK)
  * @note   主机释放 SDA 后发送第 9 个 SCL 脉冲, 读取 SDA 电平
  *         SDA=0: ACK (从机应答) → 返回 0
  *         SDA=1: NACK (从机不应答) → 返回 1
  * @param  无
  * @retval 0 = ACK (成功), 1 = NACK (失败)
  */
uint8_t I2C_WaitAck(void)
{
    uint8_t ack;

    /* 释放 SDA, 让从机驱动应答 */
    SDA_H;
    I2C_HALF_PERIOD_DELAY;

    /* 发送第 9 个 SCL 脉冲 */
    SCL_H;
    I2C_HALF_PERIOD_DELAY;

    /* 在 SCL 高电平期间读取 SDA */
    if (SDA_R)
        ack = 1;    /* NACK — 从机未应答 */
    else
        ack = 0;    /* ACK  — 从机应答 */

    SCL_L;
    I2C_HALF_PERIOD_DELAY;

    return ack;
}

/**
  * @brief  主机发送 ACK (应答) 信号
  * @note   在第 9 个 SCL 脉冲期间拉低 SDA
  * @param  无
  * @retval 无
  */
void I2C_Ack(void)
{
    /* 拉低 SDA 表示 ACK */
    SDA_L;
    I2C_HALF_PERIOD_DELAY;

    SCL_H;
    I2C_HALF_PERIOD_DELAY;

    SCL_L;
    I2C_HALF_PERIOD_DELAY;

    /* 释放 SDA */
    SDA_H;
}

/**
  * @brief  主机发送 NACK (不应答) 信号
  * @note   在第 9 个 SCL 脉冲期间保持 SDA 为高
  * @param  无
  * @retval 无
  */
void I2C_Nack(void)
{
    /* SDA 保持高电平表示 NACK */
    SDA_H;
    I2C_HALF_PERIOD_DELAY;

    SCL_H;
    I2C_HALF_PERIOD_DELAY;

    SCL_L;
    I2C_HALF_PERIOD_DELAY;

    /* 释放 SDA */
    SDA_H;
}

/**
  * @brief  通过 I2C 总线发送一个字节 (MSB 优先)
  * @note   发送 8 位数据, 不包含 ACK 处理(由调用者负责)
  * @param  data : 待发送的 8 位数据
  * @retval 无
  */
void I2C_SendByte(uint8_t data)
{
    uint8_t i;

    for (i = 0; i < 8; i++)
    {
        /* 从 MSB(bit7) 开始发送 */
        if (data & 0x80)
            SDA_H;
        else
            SDA_L;

        I2C_HALF_PERIOD_DELAY;

        /* SCL 上升沿锁存数据 */
        SCL_H;
        I2C_HALF_PERIOD_DELAY;

        /* SCL 下降沿准备下一位 */
        SCL_L;
        I2C_HALF_PERIOD_DELAY;

        data <<= 1;     /* 左移, 准备下一位 */
    }
}

/**
  * @brief  从 I2C 总线读取一个字节 (MSB 优先)
  * @note   读取 8 位数据, 最后发送 ACK 或 NACK
  * @param  ack : 0 = 发送 ACK, 1 = 发送 NACK
  * @retval 读取到的 8 位数据
  */
uint8_t I2C_ReadByte(uint8_t ack)
{
    uint8_t i;
    uint8_t data = 0;

    /* 释放 SDA, 让从机驱动数据线 */
    SDA_H;
    I2C_HALF_PERIOD_DELAY;

    for (i = 0; i < 8; i++)
    {
        data <<= 1;

        /* SCL 上升沿锁存从机数据 */
        SCL_H;
        I2C_HALF_PERIOD_DELAY;

        /* 读取 SDA (MSB 优先) */
        if (SDA_R)
            data |= 0x01;

        /* SCL 下降沿, 从机准备下一位 */
        SCL_L;
        I2C_HALF_PERIOD_DELAY;
    }

    /* 发送 ACK 或 NACK */
    if (ack)
        I2C_Nack();
    else
        I2C_Ack();

    return data;
}
