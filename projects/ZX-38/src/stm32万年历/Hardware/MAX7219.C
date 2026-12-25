#include "MAX7219.h"
#include "Delay.h"
#include "stm32f10x.h"

/* 写一个字节到MAX7219 */
void MAX7219_WriteByte(uint8_t byte)
{
    for (int i = 0; i < 8; i++)
    {
        CLK(0);
        DIN((uint8_t)(byte & 0x80)); // 明确指定类型为uint8_t
        byte <<= 1;                  // 使用复合赋值运算符简化代码
        Delay_us(1);
        CLK(1);
    }
}

/* 写寄存器到MAX7219 */
void MAX7219_WriteReg(uint8_t Reg, uint8_t data)
{
    LOAD(0);
    MAX7219_WriteByte(Reg);
    MAX7219_WriteByte(data);
    Delay_us(1);
    LOAD(1);
}

/* 显示数字到指定位置 */
void MAX7219_ShowNum(uint8_t location, uint8_t num, uint8_t dot)
{
    if (dot == 0)
    {
        MAX7219_WriteReg(location, num);
    }
    else
    {
        num |= 0x80; // 设置小数点位
        MAX7219_WriteReg(location, num);
    }
}

/* 清除所有数码管显示 */
void MAX7219_Clear(void)
{
    for (int i = 1; i <= 8; i++)
    {
        MAX7219_ShowNum(i, blank, 0); // 使用blank常量清空每个数码管
    }
}

/* 初始化MAX7219 */
void MAX7219_Init(uint8_t BCD, uint8_t Intensity, uint8_t DisplayNum)
{
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    /* 配置控制寄存器 */
    MAX7219_WriteReg(0x0C, 0x01);      // 设置为正常模式
    MAX7219_WriteReg(0x09, BCD);       // 设置BCD译码
    MAX7219_WriteReg(0x0A, Intensity); // 设置亮度

    DisplayNum -= 1;
    MAX7219_WriteReg(0x0B, DisplayNum); // 设置显示数码管数量

    MAX7219_WriteReg(0x0F, 0x01); // 测试模式，所有数码管全亮
    Delay_ms(2000);
    MAX7219_WriteReg(0x0F, 0x00); // 正常显示模式

    MAX7219_Clear(); // 清屏
}

/* 显示倒计时 */
void MAX7219_Stopwatch(uint16_t time)
{
    if (time > 9999) // 增加输入范围校验
    {
        return; // 如果时间超过4位数，直接返回
    }

    uint16_t weishu = 1 + log10(time); // 计算位数
    for (int i = weishu; i > 0; i--)
    {
        if (i == 2)
        {
            MAX7219_ShowNum(i, time / pow(10, i - 1), 1); // 第二位带小数点
        }
        else
        {
            MAX7219_ShowNum(i, time / pow(10, i - 1), 0); // 其他位不带小数点
        }
        time %= (int)pow(10, i - 1); // 更新剩余时间
    }
}