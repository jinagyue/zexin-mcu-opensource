/**
 * @file devices.h
 * @brief 定义传感器快照和 OLED 绘图接口。
 * @details 采集失败时只更新有效标志，保留最后一帧供记录。
 * @note 电流原值带符号，校准后按负载方向显示。
 */
#ifndef DEVICES_H
#define DEVICES_H
#include <stdint.h>
typedef struct {
    int16_t ma[3];
    uint16_t mv[3];
    int lux;
    unsigned ina,bh,oled;
} Readings;
/** @brief 读取或重新配置三通道电流监测器。 */
int Current(Readings *r);
/** @brief 初始化或更新一次环境照度，负值代表未就绪。 */
void Ambient(Readings *r,uint32_t now);
/** @brief 查找显示器并发送启动命令。 */
unsigned Display_Init(void);
/** @brief 清空下一帧画布。 */
void OLED_Clear(void);
/** @brief 反转一整行十六像素高的显存，行号从零开始。 */
void InvertRow(unsigned row);
/** @brief 在指定行列绘制 ASCII 文字或以编号表示的中文字形。 */
void Draw(unsigned x,unsigned row,const char *str);
/** @brief 每次刷新至多一个脏块，掉线返回零。 */
int Flush(unsigned addr);
/** @brief 在主界面右上角绘制最多五位大号照度及 lx 单位。 */
void DrawLux(unsigned lux);
#endif
