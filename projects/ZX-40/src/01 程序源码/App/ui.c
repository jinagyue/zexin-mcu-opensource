/**
 * @file ui.c
 * @brief 绘制四行照明仪表、报警和设置界面。
 * @details 每路保留单独的电流、灯号和故障状态。
 * @note 失联数据显示为横线，避免和零电流混淆。
 */
#include "ui.h"
#include "glyphs.inc"
#include <stdio.h>
static const char *const faults[]={"",Z_BREAK Z_ROAD,Z_OVER Z_CURRENT,Z_DIFF Z_OK,Z_STICK Z_JOIN,Z_UNDER Z_VOLT};
enum { POPUP_MS=5000, ROTATE_MS=2000, BLINK_MS=500, PRESENCE_MS=5000 };
/** @brief 从上一项之后选择下一条有效故障，编号一至三为灯具，四和五为传感器。 */
static unsigned NextAlarm(unsigned mask,unsigned previous)
{
    unsigned j;
    for (j=0;j<5;j++) {
        unsigned pos=(previous+j)%5u;
        if (mask&(1u<<pos)) return pos+1u;
    }
    return 0;
}
/**
 * @brief 更新面板有人无人状态与报警节拍，真实红外采用 5 秒软件可重复触发保持。
 * @param p 面板显示状态指针，不可为 NULL。
 * @param s 照明控制器状态指针，不可为 NULL。
 * @param now 毫秒系统节拍，支持无符号回绕。
 * @param online OLED 当前是否在线，非零表示在线。
 * @return 非零表示画面状态发生变化需要立即重绘，0 表示无需立即重绘。
 * @note 按键模拟立即切换；真实红外下每次检测到活动都会刷新 5 秒保持计时，无活动满 5 秒后切为无人。
 */
int Panel_Update(Panel *p,Light *s,uint32_t now,int online)
{
    unsigned active=Light_Alarm(s), old=p->popup, inv=p->inverted;
    unsigned added,prior=p->alarms,previous=p->presence;
    uint32_t hold=(uint32_t)s->cfg.delay*1000u;
    if (hold>PRESENCE_MS) hold=PRESENCE_MS;
    if (Light_UsesKeys(s)) p->presence=s->motion;
    else if (s->motion) {p->lastMotion=now;p->presence=1;}
    else if (p->presence && now-p->lastMotion>=hold) p->presence=0;
    /* BH1750 的首帧转换等待不应触发上电报警。 */
    if (s->luxOk || now>=1000u) p->luxReady=1;
    if (!p->luxReady) active&=~16u;
    added=active&~prior;
    if (added) s->muted=0;
    if (!active || s->muted) p->popup=0;
    else if (added || (online && !p->online)) {
        p->popup=NextAlarm(added?added:active,0);
        p->opened=p->rotated=now;
    } else if (p->popup) {
        if (now-p->opened>=POPUP_MS) p->popup=0;
        else if (!(active&(1u<<(p->popup-1))) || now-p->rotated>=ROTATE_MS) {
            p->popup=NextAlarm(active,p->popup);
            p->rotated=now;
        }
    }
    p->online=online!=0;
    p->alarms=active;
    p->inverted=p->popup && ((now-p->opened)/BLINK_MS)%2u==0;
    return previous!=p->presence || old!=p->popup || inv!=p->inverted || active!=prior || added;
}
/** @brief 以新故障发生时刻为起点，每两秒发出一次 120 ms 脉冲。 */
int Panel_Beep(const Panel *p,const Light *s,uint32_t now)
{
    return p->alarms && !s->muted && (now-p->opened)%2000u<120u;
}
/** @brief 显示触发瞬间的电流或电压，并对通信故障单独提示。 */
static void PaintAlarm(const Panel *p,const Light *s)
{
    unsigned id=p->popup;
    char line[24];
    Draw(32,0,Z_FAIL Z_FAULT Z_ALERT Z_REPORT);
    Draw(8,0,"!");Draw(112,0,"!");
    if (p->inverted) InvertRow(0);
    if (id<=3) {
        unsigned i=id-1u,code=s->fault[i];
        int a=s->tripMa[i];
        Draw(24,1,Z_LAMP);
        line[0]=(char)('0'+id);line[1]=0;Draw(40,1,line);
        Draw(72,1,faults[code]);
        if (code==LOW_BUS) {
            unsigned cv=((unsigned)s->tripMv[i]+5u)/10u;
            Draw(16,2,Z_ELEC Z_VOLT);
            sprintf(line,"%u.%02u V",cv/100u,cv%100u);
        } else {
            Draw(16,2,Z_ELEC Z_CURRENT);
            sprintf(line,"%d mA",a<0?-a:a);
        }
        Draw(56,2,line);
    } else {
        Draw(16,1,id==4?"INA3221":"BH1750");
        Draw(80,1,(id==4 && s->inaOk)?Z_AGAIN Z_CHECK:Z_AWAY Z_LINE);
        Draw(32,2,(id==4 && s->inaOk)?Z_WAIT Z_STAY Z_AGAIN Z_CHECK:Z_LINK Z_SIGNAL Z_DIFF Z_OK);
    }
    Draw(16,3,"SW4 " Z_PRESS Z_KEY Z_SILENCE Z_SOUND);
}
/** @brief 将设置副本或实时状态转换为一帧中文画面。 */
void Paint(const Panel *p,const Light *s,const Readings *r)
{
    char line[28];
    unsigned i;
    OLED_Clear();
    if (p->popup) {PaintAlarm(p,s);return;}
    if (p->page) {
        Draw(0,0,p->failed?Z_KEEP Z_SAVE Z_LOSS Z_BAD:Z_SET Z_CONFIG "  K1 2s " Z_KEEP Z_SAVE);
        Draw(0,p->page,">");
        Draw(16,1,Z_LUX Z_DEG);
        sprintf(line,"%4ulx",(unsigned)p->edit.lux);Draw(64,1,line);
        Draw(16,2,Z_DELAY Z_TIME);
        sprintf(line,"%3us",(unsigned)p->edit.delay);Draw(64,2,line);
        Draw(16,3,Z_IN Z_ENTER);
        Draw(64,3,p->edit.simulated?Z_PRESS Z_KEY:"PB3");
        return;
    }
    if (s->lost) Draw(0,0,s->inaOk?"INA " Z_WAIT Z_AGAIN Z_CHECK:"INA3221 " Z_AWAY Z_LINE);
    else if (!s->luxOk) Draw(0,0,"BH1750 " Z_AWAY Z_LINE);
    else {
        Draw(0,0,s->manual?Z_HAND Z_MOVE:Z_AUTO Z_MOVE);
        if (p->presence) Draw(36,0,Z_YES Z_HUMAN);
        else if (s->remain) {
            sprintf(line,"%3us",(unsigned)s->remain);
            Draw(36,0,line);
        } else Draw(36,0,Z_NO Z_HUMAN);
        DrawLux((unsigned)r->lux);
    }
    if (s->lost || !s->luxOk) InvertRow(0);
    for (i=0;i<3;i++) {
        int a=r->ma[i];
        Draw(0,i+1,Z_LAMP);
        line[0]=(char)('1'+i);line[1]=0;Draw(16,i+1,line);
        if (s->inaOk) sprintf(line,"%4dmA",a<0?-a:a);
        else sprintf(line,"  --mA");
        Draw(32,i+1,line);
        if (s->fault[i]) Draw(84,i+1,s->muted?"M":"!");
        Draw(96,i+1,s->fault[i]?faults[s->fault[i]]:((s->output&(1u<<i))?Z_ON:Z_OFF));
        if (s->fault[i]) InvertRow(i+1);
    }
}
