/**
  ******************************************************************************
  * @file    stusb4710.c
  * @brief   STUSB4710 USB PD 控制器 I2C 驱动及应用层实现
  * @note    I2C 读时序 (标准 Philips I2C v2.1):
  *          Start → DevAddr(Write) → WaitAck → RegAddr → WaitAck →
  *          Restart → DevAddr(Read) → WaitAck → ReadData → SendNack → Stop
  *
  *          I2C 写时序:
  *          Start → DevAddr(Write) → WaitAck → RegAddr → WaitAck →
  *          WriteData → WaitAck → Stop
  ******************************************************************************
  */

#include "stusb4710.h"
#include <stdio.h>

/* ======================== 内部辅助宏 ======================== */

/* PDO 基地址查找表索引 → 寄存器地址 */
static const uint8_t PDO_REG_ADDR[] = {
    STUSB4710_REG_SRC_PDO1,    /* 索引 0 → PDO1 */
    STUSB4710_REG_SRC_PDO2,    /* 索引 1 → PDO2 */
    STUSB4710_REG_SRC_PDO3,    /* 索引 2 → PDO3 */
    STUSB4710_REG_SRC_PDO4,    /* 索引 3 → PDO4 */
    STUSB4710_REG_SRC_PDO5     /* 索引 4 → PDO5 */
};

/* ======================== 底层 I2C 单字节读写 ======================== */

/**
  * @brief  向 STUSB4710 指定寄存器写入单字节数据
  * @param  regAddr : 寄存器地址 (0x00 ~ 0xFF)
  * @param  data    : 待写入的 8 位数据
  * @retval 0 = 成功, 1 = 通信失败 (NACK)
  */
uint8_t STUSB4710_WriteReg(uint8_t regAddr, uint8_t data)
{
    uint8_t err = 0;

    I2C_Start();

    /* 发送器件地址 (写方向) */
    I2C_SendByte(STUSB4710_ADDR_WRITE);
    if (I2C_WaitAck()) { err = 1; goto exit; }

    /* 发送寄存器地址 */
    I2C_SendByte(regAddr);
    if (I2C_WaitAck()) { err = 1; goto exit; }

    /* 发送寄存器数据 */
    I2C_SendByte(data);
    if (I2C_WaitAck()) { err = 1; goto exit; }

exit:
    I2C_Stop();
    return err;
}

/**
  * @brief  从 STUSB4710 指定寄存器读取单字节数据
  * @param  regAddr : 寄存器地址
  * @param  data    : 接收数据的指针
  * @retval 0 = 成功, 1 = 通信失败 (NACK)
  */
uint8_t STUSB4710_ReadReg(uint8_t regAddr, uint8_t *data)
{
    uint8_t err = 0;

    if (data == NULL) return 1;

    /* === 第一阶段: 发送寄存器地址 (伪写) === */
    I2C_Start();

    I2C_SendByte(STUSB4710_ADDR_WRITE);
    if (I2C_WaitAck()) { err = 1; goto exit; }

    I2C_SendByte(regAddr);
    if (I2C_WaitAck()) { err = 1; goto exit; }

    /* === 第二阶段: 重复起始 + 读取数据 === */
    I2C_Start();                          /* Restart 条件 */

    I2C_SendByte(STUSB4710_ADDR_READ);
    if (I2C_WaitAck()) { err = 1; goto exit; }

    *data = I2C_ReadByte(1);              /* 读取数据, 发送 NACK (最后一个字节) */

exit:
    I2C_Stop();
    return err;
}

/* ======================== 底层 I2C 多字节读写 ======================== */

/**
  * @brief  从 STUSB4710 指定起始地址连续写入多个字节
  * @note   适用于写入 PDO 等多字节寄存器, STUSB4710 支持地址自动递增
  * @param  startRegAddr : 起始寄存器地址
  * @param  data         : 数据缓冲区指针
  * @param  len          : 写入字节数
  * @retval 0 = 成功, 1 = 通信失败
  */
uint8_t STUSB4710_WriteMultiReg(uint8_t startRegAddr, uint8_t *data, uint8_t len)
{
    uint8_t err = 0;
    uint8_t i;

    if (data == NULL || len == 0) return 1;

    I2C_Start();

    I2C_SendByte(STUSB4710_ADDR_WRITE);
    if (I2C_WaitAck()) { err = 1; goto exit; }

    I2C_SendByte(startRegAddr);
    if (I2C_WaitAck()) { err = 1; goto exit; }

    /* 连续写入 len 个字节 (地址自动递增) */
    for (i = 0; i < len; i++)
    {
        I2C_SendByte(data[i]);
        if (I2C_WaitAck()) { err = 1; goto exit; }
    }

exit:
    I2C_Stop();
    return err;
}

/**
  * @brief  从 STUSB4710 指定起始地址连续读取多个字节
  * @note   地址自动递增, 最后一个字节发送 NACK
  * @param  startRegAddr : 起始寄存器地址
  * @param  data         : 接收缓冲区指针
  * @param  len          : 读取字节数
  * @retval 0 = 成功, 1 = 通信失败
  */
uint8_t STUSB4710_ReadMultiReg(uint8_t startRegAddr, uint8_t *data, uint8_t len)
{
    uint8_t err = 0;
    uint8_t i;

    if (data == NULL || len == 0) return 1;

    /* === 第一阶段: 发送起始寄存器地址 === */
    I2C_Start();

    I2C_SendByte(STUSB4710_ADDR_WRITE);
    if (I2C_WaitAck()) { err = 1; goto exit; }

    I2C_SendByte(startRegAddr);
    if (I2C_WaitAck()) { err = 1; goto exit; }

    /* === 第二阶段: 重复起始 + 连续读取 === */
    I2C_Start();                          /* Restart */

    I2C_SendByte(STUSB4710_ADDR_READ);
    if (I2C_WaitAck()) { err = 1; goto exit; }

    /* 读取 len 个字节, 前 len-1 个字节回复 ACK, 最后一个回复 NACK */
    for (i = 0; i < len; i++)
    {
        if (i == (len - 1))
            data[i] = I2C_ReadByte(1);    /* 最后一个字节 → NACK */
        else
            data[i] = I2C_ReadByte(0);    /* 中间字节 → ACK */
    }

exit:
    I2C_Stop();
    return err;
}

/* ======================== 应用层函数 ======================== */

/**
  * @brief  STUSB4710 初始化
  * @note   1. 初始化软件 I2C 引脚
  *         2. 通过读取 CC_CONNECTION_STATUS (0x0E) 验证芯片在线
  *         3. 若芯片无应答, 打印错误信息
  * @param  无
  * @retval 无
  */
void STUSB4710_Init(void)
{
    uint8_t status;

    /* 初始化 I2C 总线引脚 */
    Soft_I2C_Init();

    /* 短暂延时, 等待芯片上电稳定 */
    delay_ms(10);

    /* 验证芯片在线: 尝试读取 CC_CONNECTION_STATUS 寄存器 */
    if (STUSB4710_ReadReg(STUSB4710_REG_CC_CONNECTION_STATUS, &status) == 0)
    {
        printf("STUSB4710 detected, CC_STATUS=0x%02X\r\n", status);
    }
    else
    {
        printf("STUSB4710 NOT detected! Check I2C wiring.\r\n");
    }
}

/**
  * @brief  STUSB4710 软件复位
  * @note   向 RESET_CTRL (0x23) 写入 0x01 (SW_RESET) 触发全局软件复位
  *         复位后延时 50ms 等待芯片重新初始化
  * @param  无
  * @retval 无
  */
void STUSB4710_SoftwareReset(void)
{
    /* 触发软件复位: RESET_CTRL[0] = 1 */
    STUSB4710_WriteReg(STUSB4710_REG_RESET_CTRL, RESET_CTRL_SW_RESET);

    /* 等待芯片复位完成 (包含内部 NVM 加载) */
    delay_ms(50);
}

/**
  * @brief  获取 CC 连接状态
  * @note   读取 CC_CONNECTION_STATUS (0x0E, RO)
  *         返回值的低 6 位包含:
  *           bit0: Attach 完成 (1=设备已连接)
  *           bit1: 线缆方向 (0=CC1有效, 1=CC2有效)
  *           bit2-3: 供电模式 (00=默认USB, 01=1.5A, 10=3.0A, 11=PD)
  *           bit4: 活动连接
  *           bit5: VBUS 就绪
  * @param  无
  * @retval CC_CONNECTION_STATUS 寄存器值, 读取失败返回 0x00
  */
uint8_t STUSB4710_GetConnectionStatus(void)
{
    uint8_t status = 0;

    if (STUSB4710_ReadReg(STUSB4710_REG_CC_CONNECTION_STATUS, &status) != 0)
    {
        /* 读取失败: 返回全 0, 调用者应检查 */
        status = 0x00;
    }

    return status;
}

/**
  * @brief  获取硬件故障状态
  * @note   读取 HW_FAULT_STATUS (0x13, RO)
  *         bit0: 过压故障
  *         bit1: 欠压故障
  *         bit2: 过温故障
  *         bit3: CC 线路短路
  *         bit4: VBUS 对地短路
  *         bit5: VBUS 放电故障
  *         返回 0x00 表示无故障
  * @param  无
  * @retval HW_FAULT_STATUS 寄存器值, 读取失败返回 0x00
  */
uint8_t STUSB4710_GetHardwareFaultStatus(void)
{
    uint8_t fault = 0;

    if (STUSB4710_ReadReg(STUSB4710_REG_HW_FAULT_STATUS, &fault) != 0)
    {
        fault = 0x00;
    }

    return fault;
}

/**
  * @brief  配置指定索引的 PDO (Power Data Object)
  * @note   将 32-bit PDO 数据拆分为 4 个字节, 按小端序写入对应寄存器
  *         PDO1 → 0x71, PDO2 → 0x75, PDO3 → 0x79, PDO4 → 0x7D, PDO5 → 0x81
  *         使用 PDO_FIXED_BUILD(voltage_50mv, current_10ma) 宏构建 PDO
  * @param  pdo_index : PDO 索引 (1 ~ 5)
  * @param  pdo_data  : 32 位 PDO 数据
  * @retval 无
  */
void STUSB4710_SetPDO(uint8_t pdo_index, uint32_t pdo_data)
{
    uint8_t buf[4];

    /* 参数检查: 索引范围 1~5 */
    if (pdo_index < 1 || pdo_index > 5)
        return;

    /* 小端序拆分: buf[0] = LSB, buf[3] = MSB */
    buf[0] = (uint8_t)(pdo_data & 0xFF);
    buf[1] = (uint8_t)((pdo_data >> 8) & 0xFF);
    buf[2] = (uint8_t)((pdo_data >> 16) & 0xFF);
    buf[3] = (uint8_t)((pdo_data >> 24) & 0xFF);

    /* 写入对应 PDO 寄存器 (连续 4 字节) */
    STUSB4710_WriteMultiReg(PDO_REG_ADDR[pdo_index - 1], buf, 4);
}

/**
  * @brief  读取被请求的 PDO (RDO — Request Data Object)
  * @note   从 SRC_RDO (0x91) 读取 4 字节并组合为 32-bit 小端序数据
  *         RDO 结构 (USB PD 3.0):
  *           bits[31:28]: 请求的 PDO 索引 (1~5)
  *           bits[27]:    GiveBack 标志
  *           bits[26]:    Capability Mismatch
  *           bits[25]:    USB Communication Capable
  *           bits[24]:    No USB Suspend
  *           bits[19:10]: 工作电流 (10mA 单位)
  *           bits[9:0]:   最大/最小工作电流 (10mA 单位)
  * @param  无
  * @retval 32 位 RDO 数据, 读取失败返回 0
  */
uint32_t STUSB4710_GetRequestedPDO(void)
{
    uint8_t buf[4];
    uint32_t rdo = 0;

    /* 从 0x91 连续读取 4 字节 */
    if (STUSB4710_ReadMultiReg(STUSB4710_REG_SRC_RDO, buf, 4) == 0)
    {
        /* 小端序组合: buf[0]=LSB, buf[3]=MSB */
        rdo  = (uint32_t)buf[0];
        rdo |= (uint32_t)buf[1] << 8;
        rdo |= (uint32_t)buf[2] << 16;
        rdo |= (uint32_t)buf[3] << 24;
    }

    return rdo;
}
