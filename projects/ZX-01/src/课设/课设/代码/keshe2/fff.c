#include <REGX52.H>

// 引脚定义
sbit OneWire_DQ = P3^7;    // DS18B20单总线数据引脚
sbit ALARM_PIN = P2^2;     // 蜂鸣器控制引脚（低电平触发）
sbit LCD_RS = P2^6;        // LCD寄存器选择引脚
sbit LCD_RW = P2^5;        // LCD读写控制引脚
sbit LCD_EN = P2^7;        // LCD使能引脚
sbit MQ2_DOUT = P2^0;      // MQ-2数字信号输入引脚（P2.0）
#define LCD_DataPort P0    // LCD数据端口

// 阈值定义
#define T_HIGH 40          // 温度报警阈值（°C）
#define MQ2_TRIGGER 0      // MQ-2触发阈值（低电平触发）

// 延时函数（ms级）
void Delay(unsigned int xms) {
    unsigned char i, j;
    while(xms--) {
        i = 2;
        j = 239;
        do {
            while (--j);
        } while (--i);
    }
}

// LCD1602底层操作函数
void LCD_Delay() {
    Delay(5);  // LCD操作延时（5ms）
}

void LCD_WriteCommand(unsigned char Command) {
    LCD_RS = 0;    // 写命令模式
    LCD_RW = 0;    // 写操作
    LCD_DataPort = Command;
    LCD_EN = 1;    // 使能信号高电平
    LCD_Delay();   // 等待数据稳定
    LCD_EN = 0;    // 使能信号下降沿触发
    LCD_Delay();   // 等待命令执行
}

void LCD_WriteData(unsigned char Data) {
    LCD_RS = 1;    // 写数据模式
    LCD_RW = 0;    // 写操作
    LCD_DataPort = Data;
    LCD_EN = 1;    // 使能信号高电平
    LCD_Delay();   // 等待数据稳定
    LCD_EN = 0;    // 使能信号下降沿触发
    LCD_Delay();   // 等待数据写入
}

void LCD_SetCursor(unsigned char Line, unsigned char Column) {
    if(Line == 1) {  // 第一行（0x80为第一行起始地址）
        LCD_WriteCommand(0x80 | (Column - 1));
    } else {         // 第二行（0xC0为第二行起始地址）
        LCD_WriteCommand(0x80 | (Column - 1 + 0x40));
    }
}

void LCD_Init() {
    LCD_WriteCommand(0x38);  // 8位数据接口，2行显示，5x7点阵
    LCD_WriteCommand(0x0C);  // 显示开，光标关
    LCD_WriteCommand(0x06);  // 文字不动，地址自动加1
    LCD_WriteCommand(0x01);  // 清屏
}

// LCD显示函数
void LCD_ShowChar(unsigned char Line, unsigned char Column, unsigned char Char) {
    LCD_SetCursor(Line, Column);
    LCD_WriteData(Char);
}

void LCD_ShowString(unsigned char Line, unsigned char Column, unsigned char *String) {
    unsigned char i;
    LCD_SetCursor(Line, Column);
    for(i = 0; String[i] != '\0'; i++) {
        LCD_WriteData(String[i]);
    }
}

int LCD_Pow(int X, int Y) {  // 计算10的Y次方（用于数值显示）
    unsigned char i;
    int Result = 1;
    for(i = 0; i < Y; i++) {
        Result *= X;
    }
    return Result;
}

void LCD_ShowNum(unsigned char Line, unsigned char Column, unsigned int Number, unsigned char Length) {
    unsigned char i;
    LCD_SetCursor(Line, Column);
    for(i = Length; i > 0; i--) {  // 按位显示数值
        LCD_WriteData(Number / LCD_Pow(10, i - 1) % 10 + '0');
    }
}

void LCD_ShowFloatNum(unsigned char Line, unsigned char Column, float Number, unsigned char IntLength, unsigned char DecimalLength) {
    int IntPart = (int)Number;                  // 整数部分
    float DecimalPart = Number - IntPart;       // 小数部分
    unsigned int DecimalValue = (unsigned int)(DecimalPart * LCD_Pow(10, DecimalLength));  // 小数部分转换为整数
    
    LCD_ShowNum(Line, Column, IntPart, IntLength);          // 显示整数部分
    LCD_ShowChar(Line, Column + IntLength, '.');            // 显示小数点
    LCD_ShowNum(Line, Column + IntLength + 1, DecimalValue, DecimalLength);  // 显示小数部分
}

// 单总线通信函数（DS18B20驱动）
unsigned char OneWire_Init(void) {  // 初始化单总线
    unsigned char i;
    unsigned char AckBit;
    EA = 0;  // 关闭中断（保证时序）
    OneWire_DQ = 1;
    OneWire_DQ = 0;       // 拉低总线
    i = 247; while(--i);  // 延时500us（DS18B20要求至少480us）
    OneWire_DQ = 1;       // 释放总线
    i = 32;  while(--i);  // 延时70us（等待从机响应）
    AckBit = OneWire_DQ;  // 读取从机应答
    i = 247; while(--i);  // 延时500us（完成初始化时序）
    EA = 1;  // 恢复中断
    return AckBit;
}

void OneWire_SendBit(unsigned char Bit) {  // 发送单总线位
    unsigned char i;
    EA = 0;  // 关闭中断
    OneWire_DQ = 0;       // 拉低总线
    i = 4;   while(--i);  // 延时10us（起始低电平）
    OneWire_DQ = Bit;     // 写入位数据
    i = 24;  while(--i);  // 延时50us（保持数据）
    OneWire_DQ = 1;       // 释放总线
    EA = 1;  // 恢复中断
}

unsigned char OneWire_ReceiveBit(void) {  // 接收单总线位
    unsigned char i;
    unsigned char Bit;
    EA = 0;  // 关闭中断
    OneWire_DQ = 0;       // 拉低总线（起始信号）
    i = 2;   while(--i);  // 延时5us
    OneWire_DQ = 1;       // 释放总线
    i = 2;   while(--i);  // 延时5us（等待从机数据）
    Bit = OneWire_DQ;     // 读取数据
    i = 24;  while(--i);  // 延时50us（完成位时序）
    EA = 1;  // 恢复中断
    return Bit;
}

void OneWire_SendByte(unsigned char Byte) {  // 发送单总线字节
    unsigned char i;
    for(i = 0; i < 8; i++) {
        OneWire_SendBit(Byte & (0x01 << i));  // 从低位到高位发送
    }
}

unsigned char OneWire_ReceiveByte(void) {  // 接收单总线字节
    unsigned char i;
    unsigned char Byte = 0x00;
    for(i = 0; i < 8; i++) {
        if(OneWire_ReceiveBit()) {
            Byte |= (0x01 << i);  // 从低位到高位接收
        }
    }
    return Byte;
}

// DS18B20温度传感器函数
#define DS18B20_SKIP_ROM 0xCC  // 跳过ROM操作指令
#define DS18B20_CONVERT_T 0x44  // 温度转换指令
#define DS18B20_READ_SCRATCHPAD 0xBE  // 读取暂存器指令

void DS18B20_ConvertT(void) {  // 启动温度转换
    OneWire_Init();
    OneWire_SendByte(DS18B20_SKIP_ROM);  // 跳过ROM
    OneWire_SendByte(DS18B20_CONVERT_T);  // 发送转换指令
}

float DS18B20_ReadT(void) {  // 读取温度值（°C）
    unsigned char TLSB, TMSB;  // 温度低字节、高字节
    int Temp;                  // 原始温度值（16位）
    float T;                   // 实际温度值
    
    OneWire_Init();
    OneWire_SendByte(DS18B20_SKIP_ROM);      // 跳过ROM
    OneWire_SendByte(DS18B20_READ_SCRATCHPAD);  // 读取暂存器
    TLSB = OneWire_ReceiveByte();            // 读取低字节
    TMSB = OneWire_ReceiveByte();            // 读取高字节
    Temp = (TMSB << 8) | TLSB;               // 合并为16位整数
    T = Temp / 16.0;                         // 转换为实际温度（精度0.0625°C）
    return T;
}

void main() {
    float temperature;         // 温度值（°C）
    bit mq2_triggered;         // MQ-2触发标志（1=触发，0=未触发）
    
    LCD_Init();                // 初始化LCD
    
    // 初始化显示固定信息
    LCD_ShowString(1, 1, "Temp:    C TH:40");  // 第一行格式：Temp:XX.XX C TH:40
    LCD_ShowString(2, 1, "MQ2:       TH:0");       // 第二行格式：MQ2:YES/NO TH:0
    
    while(1) {
        // 1. 读取温度数据
        DS18B20_ConvertT();      // 启动温度转换
        Delay(750);              // 等待转换完成（DS18B20最大转换时间750ms）
        temperature = DS18B20_ReadT();  // 读取温度值
        
        // 2. 读取MQ-2触发状态（低电平触发）
        mq2_triggered = (MQ2_DOUT == MQ2_TRIGGER) ? 1 : 0;
        
        // 3. 显示温度值（第一行6-9位显示XX.XX）
        LCD_ShowFloatNum(1, 6, temperature, 2, 2);  // 温度值显示（XX.XX）
        LCD_ShowChar(1, 10, 'C');                   // 温度单位
        
        // 4. 显示MQ-2状态（第二行6-8位显示YES/NO）
        LCD_ShowString(2, 6, mq2_triggered ? "YES" : "NO ");
        
        // 5. 报警逻辑（温度超阈值或MQ2触发时报警）
        if(temperature >= T_HIGH || mq2_triggered) {
            ALARM_PIN = 0;  // 低电平触发蜂鸣器
        } else {
            ALARM_PIN = 1;  // 关闭蜂鸣器
        }
        
        Delay(500);  // 延时500ms刷新显示
    }
}
