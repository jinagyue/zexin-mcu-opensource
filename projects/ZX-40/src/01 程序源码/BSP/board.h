/**
 * @file board.h
 * @brief 提供 PCB17 的引脚、总线和非易失存储访问。
 * @details 屏蔽寄存器和时钟配置，所有地址均使用七位格式。
 * @note 软件总线在主循环独占。
 */
#ifndef BOARD_H
#define BOARD_H
#include <stdint.h>
#include "config_types.h"
/** @brief 启动时钟、看门狗、串口并关闭输出。 */
void Board_Init(void);
/** @brief 获取系统毫秒节拍。 */
uint32_t Millis(void);
/** @brief 主循环完成一次调度后重装看门狗。 */
void Feed(void);
/** @brief 主循环按毫秒节拍调用，独立于所有灯具与报警状态。 */
void Heartbeat(uint32_t now);
/** @brief 读取物理面板自上而下的按下位图。 */
unsigned Keys(void);
/** @brief 读取 PB3 的人体输入电平。 */
int Pir(void);
/** @brief 按实体灯号更新继电器和蜂鸣器。 */
void Drive(unsigned lights, int beep);
/** @brief 从接收队列取一个调试字符，零代表空。 */
int Receive(void);
/** @brief 异步发送一行诊断数据，忙时丢弃本行。 */
void LogLine(const char *line);
/** @brief 写入命令后可选重复起始读取数据，失败返回零。 */
int Bus(unsigned addr,const uint8_t *tx,unsigned nt,uint8_t *rx,unsigned nr);
/** @brief 尝试释放被从机拉低的总线。 */
void Recover(void);
/** @brief 读取最近一次完整保存的参数或默认值。 */
Config Load(void);
/** @brief 保存参数到备用页并校验成功标记。 */
int Save(Config cfg);
#endif
