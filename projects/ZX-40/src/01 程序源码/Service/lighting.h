/**
 * @file lighting.h
 * @brief 定义三路照明控制器的输入、输出与故障码。
 * @details 单线程调用，灯号按灯珠排列，时间单位为毫秒。
 * @note 所有故障锁定均优先于手动指令。
 */
#ifndef LIGHTING_H
#define LIGHTING_H
#include <stdint.h>
enum { NORMAL, OPEN_LOAD, OVER_CURRENT, ABNORMAL, STUCK, LOW_BUS };
#include "config_types.h"
typedef struct {
    Config cfg;
    uint8_t manual, demand, output, dark, holding, motion, muted, lost;
    uint8_t fault[3], bad[3], luxOk, inaOk;
    uint32_t edge[3], darkSince, lastSeen, lockUntil;
    uint32_t tripAt[3];
    int16_t tripMa[3];
    uint16_t tripMv[3], remain;
    uint8_t settling, linked; /* 手动模拟跟随光照和人体延时 */
    uint8_t inaMiss, inaGood; /* INA3221 离线消抖与通信恢复计数 */
} Light;
/** @brief 用用户参数初始化关灯状态。 */
void Light_Init(Light *s, Config cfg);
/** @brief 切换运行模式，清除旧的开灯请求。 */
void Light_Mode(Light *s, unsigned manual);
/** @brief 根据照度和人体状态计算需求，返回允许输出的位图。 */
uint8_t Light_Step(Light *s, uint32_t now, int lux, int motion);
/** @brief 检查新鲜电流和母线电压样本，锁定异常通道。 */
void Light_Check(Light *s, uint32_t now, int valid, const int16_t *ma, const uint16_t *mv);
/** @brief 所有支路已关断且无残余电流时复核故障。 */
int Light_Reset(Light *s, const int16_t *ma);
/** @brief 判断本轮是否由按键提供人体状态，手动模式始终使用按键。 */
int Light_UsesKeys(const Light *s);
/** @brief 读取当前需要提示的故障位图。 */
unsigned Light_Alarm(const Light *s);
#endif
