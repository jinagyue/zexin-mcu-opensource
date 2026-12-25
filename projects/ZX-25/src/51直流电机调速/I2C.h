#ifndef __I2C_H__
#define __I2C_H__

// 函数名称: I2C_Start
// 功能描述: 产生I2C通信的起始信号。
// 参数说明: 无
// 返回值: 无
void I2C_Start(void);

// 函数名称: I2C_Stop
// 功能描述: 产生I2C通信的停止信号。
// 参数说明: 无
// 返回值: 无
void I2C_Stop(void);

// 函数名称: I2C_SendByte
// 功能描述: 通过I2C总线发送一个字节的数据。
// 参数说明:
//   - Byte: 需要发送的字节数据。
// 返回值: 无
void I2C_SendByte(unsigned char Byte);

// 函数名称: I2C_ReceiveByte
// 功能描述: 从I2C总线接收一个字节的数据。
// 参数说明: 无
// 返回值:
//   - 返回接收到的字节数据。
unsigned char I2C_ReceiveByte(void);

// 函数名称: I2C_SendAck
// 功能描述: 在I2C通信中发送ACK（确认）或NACK（非确认）信号。
// 参数说明:
//   - AckBit: 发送的确认位，通常0表示ACK，1表示NACK。
// 返回值: 无
void I2C_SendAck(unsigned char AckBit);

// 函数名称: I2C_ReceiveAck
// 功能描述: 在I2C通信中接收ACK（确认）信号。
// 参数说明: 无
// 返回值:
//   - 返回接收到的ACK状态，通常0表示接收到ACK，1表示未接收到ACK（可能是NACK或超时）。
unsigned char I2C_ReceiveAck(void);

#endif
