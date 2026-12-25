#ifndef __MFRC522_H
#define __MFRC522_H

#include "Delay.h"
#include "math.h"
#include <REGX52.H>

// 定义MFRC522芯片引脚配置
#define MFRC522_GPIO_SDA_PORT P1 // SDA数据线端口
#define MFRC522_GPIO_SDA_PIN 2	 // SDA数据线引脚(SS)

#define MFRC522_GPIO_SCK_PORT P1 // SCK时钟线端口
#define MFRC522_GPIO_SCK_PIN 5	 // SCK时钟线引脚

#define MFRC522_GPIO_MOSI_PORT P1 // MOSI主输出从输入端口
#define MFRC522_GPIO_MOSI_PIN 3	  // MOSI主输出从输入引脚

#define MFRC522_GPIO_MISO_PORT P1 // MISO主输入从输出端口
#define MFRC522_GPIO_MISO_PIN 4	  // MISO主输入从输出引脚

#define MFRC522_GPIO_RST_PORT P1 // 复位端口
#define MFRC522_GPIO_RST_PIN 6	 // 复位引脚

/*********************END**********************/

// 定义SDA信号操作宏
#define MFRC522_SDA_L MFRC522_GPIO_SDA_PORT &= ~(1 << MFRC522_GPIO_SDA_PIN) // SDA拉低
#define MFRC522_SDA_H MFRC522_GPIO_SDA_PORT |= (1 << MFRC522_GPIO_SDA_PIN)	// SDA拉高

// 定义复位信号操作宏
#define MFRC522_RST_L MFRC522_GPIO_RST_PORT &= ~(1 << MFRC522_GPIO_RST_PIN) // 复位信号拉低
#define MFRC522_RST_H MFRC522_GPIO_RST_PORT |= (1 << MFRC522_GPIO_RST_PIN)	// 复位信号拉高

// 定义SCK信号操作宏
#define MFRC522_SCK_L MFRC522_GPIO_SCK_PORT &= ~(1 << MFRC522_GPIO_SCK_PIN) // SCK拉低
#define MFRC522_SCK_H MFRC522_GPIO_SCK_PORT |= (1 << MFRC522_GPIO_SCK_PIN)	// SCK拉高

// 定义MOSI信号操作宏
#define MFRC522_MOSI_L MFRC522_GPIO_MOSI_PORT &= ~(1 << MFRC522_GPIO_MOSI_PIN) // MOSI拉低
#define MFRC522_MOSI_H MFRC522_GPIO_MOSI_PORT |= (1 << MFRC522_GPIO_MOSI_PIN)  // MOSI拉高

// 定义MISO信号读取宏
#define MFRC522_MISO_READ (MFRC522_GPIO_MISO_PORT & (1 << MFRC522_GPIO_MISO_PIN)) // 读取MISO信号

// 函数声明：初始化MFRC522芯片
void MFRC522_Init(void);

/////////////////////////////////////////////////////////////////////
// MF522命令集
/////////////////////////////////////////////////////////////////////
#define PCD_IDLE 0x00		// 保持空闲状态
#define PCD_AUTHENT 0x0E	// 验证密钥
#define PCD_RECEIVE 0x08	// 接收数据
#define PCD_TRANSMIT 0x04	// 发送数据
#define PCD_TRANSCEIVE 0x0C // 全双工通信
#define PCD_RESETPHASE 0x0F // 芯片复位

#define PCD_CALCCRC 0x03 // 计算CRC校验

/////////////////////////////////////////////////////////////////////
// Mifare_One卡片命令集
/////////////////////////////////////////////////////////////////////
#define PICC_REQIDL 0x26	// 寻找处于闲置状态的卡片
#define PICC_REQALL 0x52	// 寻找所有卡片
#define PICC_ANTICOLL1 0x93 // 防冲突命令1
#define PICC_ANTICOLL2 0x95 // 防冲突命令2
#define PICC_AUTHENT1A 0x60 // 验证A密钥
#define PICC_AUTHENT1B 0x61 // 验证B密钥
#define PICC_READ 0x30		// 读取数据
#define PICC_WRITE 0xA0		// 写入数据
#define PICC_DECREMENT 0xC0 // 值递减
#define PICC_INCREMENT 0xC1 // 值递增
#define PICC_RESTORE 0xC2	// 恢复值到缓冲区
#define PICC_TRANSFER 0xB0	// 将缓冲区值写入扇区
#define PICC_HALT 0x50		// 停止卡片

/////////////////////////////////////////////////////////////////////
// MF522 FIFO相关寄存器
/////////////////////////////////////////////////////////////////////
#define DEF_FIFO_LENGTH 64 // FIFO大小为64字节
#define MAXRLEN 18		   // 最大接收长度

/////////////////////////////////////////////////////////////////////
// MF522寄存器地址
/////////////////////////////////////////////////////////////////////
// PAGE 0
#define RFU00 0x00
#define CommandReg 0x01	   // 命令寄存器
#define ComIEnReg 0x02	   // 中断使能寄存器
#define DivlEnReg 0x03	   // 分频中断使能寄存器
#define ComIrqReg 0x04	   // 中断请求寄存器
#define DivIrqReg 0x05	   // 分频中断请求寄存器
#define ErrorReg 0x06	   // 错误寄存器
#define Status1Reg 0x07	   // 状态1寄存器
#define Status2Reg 0x08	   // 状态2寄存器
#define FIFODataReg 0x09   // FIFO数据寄存器
#define FIFOLevelReg 0x0A  // FIFO级别寄存器
#define WaterLevelReg 0x0B // 水平触发寄存器
#define ControlReg 0x0C	   // 控制寄存器
#define BitFramingReg 0x0D // 位帧寄存器
#define CollReg 0x0E	   // 冲突检测寄存器
#define RFU0F 0x0F

// PAGE 1
#define RFU10 0x10
#define ModeReg 0x11		// 工作模式寄存器
#define TxModeReg 0x12		// 发送模式寄存器
#define RxModeReg 0x13		// 接收模式寄存器
#define TxControlReg 0x14	// 发送控制寄存器
#define TxAutoReg 0x15		// 自动发送寄存器
#define TxSelReg 0x16		// 发送选择寄存器
#define RxSelReg 0x17		// 接收选择寄存器
#define RxThresholdReg 0x18 // 接收阈值寄存器
#define DemodReg 0x19		// 解调寄存器
#define RFU1A 0x1A
#define RFU1B 0x1B
#define MifareReg 0x1C // Mifare寄存器
#define RFU1D 0x1D
#define RFU1E 0x1E
#define SerialSpeedReg 0x1F // 序列速度寄存器

// PAGE 2
#define RFU20 0x20
#define CRCResultRegM 0x21 // CRC结果高位寄存器
#define CRCResultRegL 0x22 // CRC结果低位寄存器
#define RFU23 0x23
#define ModWidthReg 0x24 // 调制宽度寄存器
#define RFU25 0x25
#define RFCfgReg 0x26		   // 射频配置寄存器
#define GsNReg 0x27			   // GSN寄存器
#define CWGsCfgReg 0x28		   // 载波宽度配置寄存器
#define ModGsCfgReg 0x29	   // 调制GS配置寄存器
#define TModeReg 0x2A		   // 时间模式寄存器
#define TPrescalerReg 0x2B	   // 时间预分频寄存器
#define TReloadRegH 0x2C	   // 时间重载高位寄存器
#define TReloadRegL 0x2D	   // 时间重载低位寄存器
#define TCounterValueRegH 0x2E // 时间计数器高位寄存器
#define TCounterValueRegL 0x2F // 时间计数器低位寄存器

// PAGE 3
#define RFU30 0x30
#define TestSel1Reg 0x31	 // 测试选择1寄存器
#define TestSel2Reg 0x32	 // 测试选择2寄存器
#define TestPinEnReg 0x33	 // 测试引脚使能寄存器
#define TestPinValueReg 0x34 // 测试引脚值寄存器
#define TestBusReg 0x35		 // 测试总线寄存器
#define AutoTestReg 0x36	 // 自动测试寄存器
#define VersionReg 0x37		 // 版本寄存器
#define AnalogTestReg 0x38	 // 模拟测试寄存器
#define TestDAC1Reg 0x39	 // DAC1测试寄存器
#define TestDAC2Reg 0x3A	 // DAC2测试寄存器
#define TestADCReg 0x3B		 // ADC测试寄存器
#define RFU3C 0x3C
#define RFU3D 0x3D
#define RFU3E 0x3E
#define RFU3F 0x3F

/////////////////////////////////////////////////////////////////////
// 与MF522通信相关的错误码
/////////////////////////////////////////////////////////////////////
#define MI_OK 0x26		 // 成功
#define MI_NOTAGERR 0xcc // 未找到标签
#define MI_ERR 0xbb		 // 错误

/////////////////////////////////////////////////////////////////////
// 与MF522通信相关的函数声明
/////////////////////////////////////////////////////////////////////

// 函数声明：复位MFRC522芯片
char MFRC522_Reset(void);

// 函数声明：向MFRC522芯片指定地址写入一个字节的数据
void Write_MFRC522(unsigned char Address, unsigned char value);

// 函数声明：从MFRC522芯片读取一个字节的数据
unsigned char Read_MFRC522(unsigned char Address);

// 函数声明：打开天线
void MFRC522_AntennaOn(void);

// 函数声明：关闭天线
void MFRC522_AntennaOff(void);

// 函数声明：寻卡
char MFRC522_Request(unsigned char req_code, unsigned char *pTagType);

// 函数声明：防冲突，读取选中的卡片的序列号
char MFRC522_Anticoll(unsigned char *pSnr);

// 函数声明：选中卡片
char MFRC522_SelectTag(unsigned char *pSnr);

// 函数声明：验证卡片密码
char MFRC522_AuthState(unsigned char auth_mode, unsigned char addr, unsigned char *pKey, unsigned char *pSnr);

// 函数声明：读取M1的一段数据
char MFRC522_Read(unsigned char addr, unsigned char *pData);

// 函数声明：使卡片进入休眠状态
char MFRC522_Halt(void);

// 函数声明：写数据到M1的一段
char MFRC522_Write(unsigned char addr, unsigned char *pData);

#endif /* __MFRC522__H */