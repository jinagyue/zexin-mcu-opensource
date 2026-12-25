/**
 * @file main.c
 * @brief 调度照度、电流、人体红外、四键、显示和继电器保护。
 * @details 非阻塞主循环独占业务状态，串口和按键使用相同的命令入口。
 * @note 手动模式按键模拟，自动模式默认使用 PB3 真实红外。
 */
#include "ui.h"
#include "board.h"
#include "Key.h"
#include <stdio.h>
#define MENU_COUNT 3
static Light sys;
static Panel panel;
static Readings r;
static int simulated;
static unsigned oldManual;
enum { PIR_FILTER_MS=50u };
static struct {
    uint32_t changed, rises, falls;
    unsigned raw, stable;
} pir;
volatile uint32_t status_words[36];
static char logbuf[188];

/** @brief 切换输入源时清除滤波状态、显示保持和模拟值，立即接受新输入。 */
static void StartMotion(uint32_t now)
{
    simulated=0;
    pir.changed=now;
    pir.raw=pir.stable=pir.rises=pir.falls=0;
    panel.presence=0;
}
/** @brief 持续采样 PB3，手动时只返回按键选择，切回自动可立即使用当前红外状态。
 * @param now 毫秒时标，允许计数回绕。
 * @param raw 本轮读取的 PB3 电平，高电平表示检测到活动。
 * @return 可供照明控制使用的人体活动状态。
 */
static int Motion(uint32_t now,unsigned raw)
{
    if (raw!=pir.raw) {pir.raw=raw;pir.changed=now;}
    if (pir.stable!=pir.raw && now-pir.changed>=PIR_FILTER_MS) {
        pir.stable=pir.raw;
        if (pir.stable) pir.rises++;
        else pir.falls++;
    }
    return Light_UsesKeys(&sys)?simulated:(int)pir.stable;
}
/** @brief 取消设置或写入经确认的副本，并恢复之前的运行模式。 */
static void Leave(unsigned save,uint32_t now)
{
    if (save) {
        if (sys.output || !Save(panel.edit)) {panel.failed=1;return;}
        if (sys.cfg.simulated!=panel.edit.simulated) {
            StartMotion(now);
        }
        sys.cfg=panel.edit;
    }
    panel.page=panel.failed=0;
    Light_Mode(&sys,oldManual);
}
/** @brief 按选中的设置项增减数值并限制到有效范围。 */
static void Adjust(int delta)
{
    int v;
    if (panel.page==1) {
        v=panel.edit.lux+delta;
        panel.edit.lux=(uint16_t)(v<1?1:v>1000?1000:v);
    } else if (panel.page==2) {
        v=panel.edit.delay+delta;
        panel.edit.delay=(uint16_t)(v<5?5:v>300?300:v);
    } else if (panel.page==3) panel.edit.simulated=delta<0?1:0;
}
/**
 * @brief 处理按键与串口命令，手动短按开关灯时不改变手动模拟的有人无人状态。
 * @param c 单字符命令码，如 'p'/'n' 模拟有人无人、'1'..'3' 开关单灯。
 * @param now 毫秒系统节拍，支持无符号回绕。
 * @return 无返回值，通过更新 sys、panel 和 simulated 生效。
 * @note 手动模式下仅长按按键 2/3（对应 'p'/'n'）切换模拟有人无人，短按单灯只退出自动联动。
 */
static void Command(int c,uint32_t now)
{
    if (c=='x') {
        panel.page=0;simulated=0;Light_Mode(&sys,1);return;
    }
    if (c=='s' && Light_Alarm(&sys)) {sys.muted=1;return;}
    if (panel.popup && c!='r' && c!='n' && c!='m') return;
    if (panel.page) {
        if (c=='k') panel.page=panel.page%MENU_COUNT+1;
        if (c=='e') Leave(1,now);
        if (c=='q') Leave(0,now);
        if (c=='-' || c=='+') Adjust(c=='+'?1:-1);
        if (c=='<' || c=='>') Adjust(c=='>'?10:-10);
        return;
    }
    if (c=='e') {
        simulated=0;
        panel.edit=sys.cfg;panel.page=1;panel.failed=0;
        oldManual=sys.manual;Light_Mode(&sys,1);return;
    }
    if (c=='m' || c=='a' || c=='k') {
        simulated=0;panel.presence=0;
        Light_Mode(&sys,c=='k'?!sys.manual:c=='m');
    }
    if (Light_UsesKeys(&sys)) {
        if (c=='p') simulated=1;
        if (c=='n') simulated=0;
        if (c=='t') simulated=!simulated;
        if (sys.manual && (c=='p' || c=='t') && simulated) sys.linked=1;
    }
    if (c=='r' && (sys.lost || (Light_Alarm(&sys)&7u))) {
        simulated=0;sys.linked=0;sys.holding=0;
        if (!sys.manual || sys.output || sys.demand) Light_Mode(&sys,1);
        else (void)Light_Reset(&sys,r.ma);
    }
    if (sys.manual && sys.inaOk && !sys.lost && c>='1' && c<='3' && !sys.fault[c-'1']) {
        if (sys.linked) {
            sys.linked=0;
            sys.holding=0;
            sys.remain=0;
            sys.demand=sys.output;
        }
        sys.demand^=(uint8_t)(1u<<(c-'1'));
    }
}
/** @brief 手动主页短按控灯，长按 SW3 设为有人、SW2 设为无人，设置和报警优先。 */
static void PanelKeys(uint32_t now)
{
    unsigned i;
    for (i=0;i<4;i++) {
        int click=Key_Check((uint8_t)i,KEY_SINGLE);
        int hold=Key_Check((uint8_t)i,KEY_LONG);
        int repeat=Key_Check((uint8_t)i,KEY_REPEAT);
        if (i==3 && click && Light_Alarm(&sys) && !sys.muted) {
            Command('s',now);
        } else if (panel.popup) {
            if (i==3 && hold) Command('r',now);
            else if (i==0 && click && !panel.page) Command('x',now);
            else if (i==2 && ((click && !sys.manual) || (hold && sys.manual))) Command('n',now);
        } else if (i==0) {
            if (hold) Command('e',now);
            else if (click) Command('k',now);
        } else if (panel.page) {
            if (i==3 && click) Command('q',now);
            if (i<3 && (click || hold || repeat)) {
                if (panel.page==1 && (hold || repeat)) Command(i==1?'<':'>',now);
                else Command(i==1?'-':'+',now);
            }
        } else if (i==3 && hold) Command('r',now);
        else if (sys.manual && hold && (i==1 || i==2)) Command(i==1?'p':'n',now);
        else if (click && sys.manual) Command('0'+(int)i,now);
        else if (click && i==1) Command('p',now);
        else if (click && i==2) Command('n',now);
    }
}
/** @brief 发布实际输出、故障与参数，状态字 22 的第 24 位标识手动模拟联动。 */
static void Publish(uint32_t now)
{
    unsigned i;
    status_words[0]=now;status_words[1]=r.ina;status_words[2]=r.bh;status_words[3]=r.oled;
    status_words[4]=(uint32_t)r.lux;status_words[5]=sys.output;
    status_words[6]=sys.motion;status_words[7]=sys.remain;
    for (i=0;i<3;i++) {
        status_words[8+i]=(uint32_t)(int32_t)r.ma[i];status_words[11+i]=r.mv[i];
        status_words[14+i]=sys.fault[i];status_words[23+i]=(uint32_t)(int32_t)sys.tripMa[i];
        status_words[26+i]=sys.tripAt[i];status_words[29+i]=sys.tripMv[i];
    }
    status_words[17]=Light_Alarm(&sys);status_words[18]=sys.manual;status_words[19]=sys.dark;
    status_words[20]=sys.cfg.lux;status_words[21]=sys.cfg.delay;
    status_words[32]=pir.raw;status_words[33]=panel.presence;
    status_words[34]=pir.rises;status_words[35]=pir.falls;
    status_words[22]=sys.cfg.simulated|(panel.page<<8)|(sys.muted<<16)|(sys.linked<<24);
}
/** @brief 记录有效人体输入源及原始 PB3，便于比对模拟状态与传感器电平。 */
static void Report(uint32_t now)
{
    sprintf(logbuf,"T=%lu INA=%02X BH=%02X OLED=%02X L=%d %s %s=%d OUT=%u MA=%d,%d,%d MV=%u,%u,%u LEFT=%u F=%u,%u,%u A=%u PB3=%u UI=%u\r\n",
        (unsigned long)now,r.ina,r.bh,r.oled,r.lux,sys.manual?"MAN":"AUTO",Light_UsesKeys(&sys)?"SIM":"PIR",
        sys.motion,sys.output,r.ma[0],r.ma[1],r.ma[2],r.mv[0],r.mv[1],r.mv[2],sys.remain,
        sys.fault[0],sys.fault[1],sys.fault[2],Light_Alarm(&sys),pir.raw,panel.presence);
    LogLine(logbuf);
}
/** @brief 优先检查电流和关断条件，再分时更新显示及日志。 */
int main(void)
{
    uint32_t now,lastKey,lastIna=0,lastBh=0,lastUi=0,lastLog=0,lastBlock=0,lastDisp=0,lastPub=0;
    unsigned lastAlarm=0,lastOut=0,haveIna=0;
    int c,v,redraw;
    Board_Init();
    Light_Init(&sys,Load());
    StartMotion(Millis());
    r.lux=-1;
    lastKey=Millis();
    LogLine("CommunityLighting relay v1.7 READY\r\n");
    for (;;) {
        now=Millis();
        if (now-lastIna>=(r.ina?20u:(haveIna?200u:20u))) {
            lastIna=now;v=Current(&r);
            if (v==1) {haveIna=1;Light_Check(&sys,now,1,r.ma,r.mv);}
            else if (v==0 && (haveIna || now>500u)) {haveIna=1;Light_Check(&sys,now,0,r.ma,r.mv);}
        }
        if (now-lastBh>=(r.bh?10u:100u)) {lastBh=now;Ambient(&r,now);}
        while (now!=lastKey) {lastKey++;Key_Tick();}
        PanelKeys(now);
        c=Receive();
        if (c) Command(c,now);
        Light_Step(&sys,now,r.lux,Motion(now,(unsigned)Pir()));
        redraw=Panel_Update(&panel,&sys,now,r.oled!=0);
        Drive(sys.output,Panel_Beep(&panel,&sys,now));
        if (now-lastPub>=20u) {lastPub=now;Publish(now);}
        if (now-lastLog>=1000u || lastOut!=sys.output || lastAlarm!=Light_Alarm(&sys)) {
            lastLog=now;lastAlarm=Light_Alarm(&sys);lastOut=sys.output;Report(now);
        }
        if (redraw || now-lastUi>=200u) {lastUi=now;Paint(&panel,&sys,&r);}
        if (!r.oled && now-lastDisp>=500u) {lastDisp=now;r.oled=Display_Init();}
        if (r.oled && now!=lastBlock) {lastBlock=now;if (!Flush(r.oled)) r.oled=0;}
        Heartbeat(now);
        Feed();
    }
}
