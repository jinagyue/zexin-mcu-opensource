/**
 * @file lighting.c
 * @brief 仲裁手动、自动、故障隔离和无人延时。
 * @details 每个新采样周期执行一次保护判定，控制任务只使用最新有效样本。
 * @note 过流不经过普通故障确认延时，所有计时支持节拍回绕。
 */
#include "lighting.h"
#include <string.h>
#define TRIP_MA 335
#define OFF_MA 15
#define OPEN_MA 12
#define LOW_MA 150
#define HIGH_MA 310

/** @brief 清空历史采样状态并加载设定值。 */
void Light_Init(Light *s, Config cfg)
{
    memset(s, 0, sizeof(*s));
    s->cfg = cfg;
}
/** @brief 切换模式时清除模拟联动、灯具需求和无人倒计时。 */
void Light_Mode(Light *s, unsigned manual)
{
    s->manual = manual != 0;
    s->linked = s->demand = s->holding = s->remain = 0;
}
/** @brief 选择手动模拟或自动模式的配置输入，不修改已保存的输入源。 */
int Light_UsesKeys(const Light *s)
{
    return s->manual || s->cfg.simulated;
}
/** @brief 汇总灯具锁定、采集失联和自动或手动联动时的照度故障。 */
unsigned Light_Alarm(const Light *s)
{
    return (s->fault[0] ? 1u:0u) | (s->fault[1] ? 2u:0u) | (s->fault[2] ? 4u:0u)
           | (s->lost ? 8u:0u) | (!s->luxOk && (!s->manual || s->linked) ? 16u:0u);
}
/** @brief 在手动全关且采样恢复后清除锁定，禁止自动重合。 */
int Light_Reset(Light *s, const int16_t *ma)
{
    unsigned i;
    if (!s->manual || s->output || !s->inaOk || s->demand) return 0;
    for (i=0;i<3;i++) if (ma[i]>OFF_MA || ma[i]<-OFF_MA) return 0;
    s->lost=s->muted=0;
    memset(s->fault,0,sizeof(s->fault));
    memset(s->bad,0,sizeof(s->bad));
    return 1;
}
/**
 * @brief 对每路读数做过流、开路、欠压和残流判定，并对 INA3221 通信波动进行消抖与自动恢复。
 * @param s 照明控制器状态指针，不可为 NULL。
 * @param now 毫秒系统节拍，支持无符号回绕。
 * @param valid 本周期 INA3221 样本是否有效，非零表示有效。
 * @param ma 三路实时电流数组，单位为 mA。
 * @param mv 三路实时母线电压数组，单位为 mV。
 * @return 无返回值，故障和在线状态写入 s 结构体。
 * @note 持续离线才置 lost，通信恢复稳定后自动解除 lost，不再弹出等待复核锁定。
 */
void Light_Check(Light *s, uint32_t now, int valid, const int16_t *ma, const uint16_t *mv)
{
    unsigned i;
    if (!valid) {
        s->inaGood=0;
        if (s->inaMiss<255u) s->inaMiss++;
        if (s->inaMiss<3u) return;
        s->inaOk=0;
        if (!s->lost) s->muted=0;
        s->lost=1;
        s->demand=0;
        return;
    }
    s->inaMiss=0;
    s->inaOk=1;
    if (s->lost) {
        if (s->inaGood<255u) s->inaGood++;
        if (s->inaGood>=5u) s->lost=0;
    }
    for (i=0;i<3;i++) {
        int a=ma[i]<0 ? -(int)ma[i] : ma[i];
        unsigned on=s->output & (1u<<i);
        unsigned code=NORMAL;
        unsigned limit=25u;
        if (s->fault[i]) continue;
        if (a>=TRIP_MA) { code=OVER_CURRENT; limit=3u; }
        else if (now-s->edge[i]>=300u) {
            if (!on && a>OFF_MA) code=STUCK;
            else if (on && mv[i]<4200u) code=LOW_BUS;
            else if (on && a<OPEN_MA) code=OPEN_LOAD;
            else if (on && (a<LOW_MA || a>HIGH_MA)) code=ABNORMAL;
        }
        if (!code) { s->bad[i]=0; continue; }
        if (++s->bad[i]<limit) continue;
        s->fault[i]=(uint8_t)code;
        s->tripAt[i]=now;
        s->tripMa[i]=ma[i];
        s->tripMv[i]=mv[i];
        s->muted=0;
        s->demand &= (uint8_t)~(1u<<i);
    }
}
/** @brief 由自动红外或手动模拟共用光控、续时和保护逻辑，独立控灯时保留逐路请求。 */
uint8_t Light_Step(Light *s, uint32_t now, int lux, int motion)
{
    uint32_t elapsed, span=(uint32_t)s->cfg.delay*1000u;
    unsigned i, next, high=s->cfg.lux+(s->cfg.lux<10 ? 5 : s->cfg.lux/2);
    s->motion=motion!=0;
    if (lux<0 && s->luxOk && (!s->manual || s->linked)) s->muted=0;
    s->luxOk=lux>=0;
    if (!s->luxOk) s->dark=0;
    if (s->settling && (int32_t)(now-s->lockUntil)>=0) s->settling=0;
    if (s->output || s->settling || !s->luxOk) s->darkSince=now;
    else if ((!s->dark && lux<(int)s->cfg.lux) || (s->dark && lux>(int)high)) {
        if (now-s->darkSince>=2000u) {s->dark=!s->dark; s->darkSince=now;}
    } else s->darkSince=now;
    s->remain=0;
    if (!s->manual || s->linked) {
        if (!s->dark || !s->luxOk || !s->inaOk || s->lost) s->holding=0;
        else if (motion) {
            /* 初次点亮必须低于阈值，已经点亮后避免灯具反照中断续时。 */
            if (s->holding || lux<(int)s->cfg.lux) {s->lastSeen=now; s->holding=1;}
        }
        else if (s->holding) {
            elapsed=now-s->lastSeen;
            if (elapsed>=span) s->holding=0;
            else s->remain=(uint16_t)((span-elapsed+999u)/1000u);
        }
        s->demand=s->holding ? 7u:0u;
    }
    next=(s->inaOk && !s->lost) ? s->demand:0u;
    for (i=0;i<3;i++) {
        if (s->fault[i]) next&=~(1u<<i);
        if ((next^s->output)&(1u<<i)) {s->edge[i]=now; s->bad[i]=0;}
    }
    if (s->output && !next) {
        s->settling=1; s->lockUntil=now+500u;
        s->dark=0;
    }
    s->output=(uint8_t)next;
    return s->output;
}
