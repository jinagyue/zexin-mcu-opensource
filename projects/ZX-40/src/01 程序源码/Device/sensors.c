/**
 * @file sensors.c
 * @brief 读取 INA3221，支持传感器掉线后重新识别。
 * @details 使用连续转换模式，保留分流电压符号和各通道母线电压。
 * @note 默认 R100 分流器，变更模块时须同步修改毫欧值。
 */
#include "devices.h"
#include "board.h"
#include <string.h>
static const int shunt[3]={100,100,100};
static unsigned ina_fail;
/**
 * @brief 按大端格式读取一个 INA3221 寄存器。
 * @param addr 7 位 I2C 设备地址。
 * @param reg 待读取的寄存器编号。
 * @param out 输出 16 位寄存器值指针，不可为 NULL。
 * @return 1 表示读取成功，0 表示总线应答失败或超时。
 * @note 仅在主循环软件 I2C 上下文中调用。
 */
static int reg16(unsigned addr,uint8_t reg,uint16_t *out)
{
    uint8_t b[2];
    if (!Bus(addr,&reg,1,b,2)) return 0;
    *out=(uint16_t)((b[0]<<8)|b[1]);return 1;
}
/**
 * @brief 核对芯片标识并读取三路电流与母线电压，对偶发 I2C 干扰自动重试和消抖。
 * @param r 传感器快照指针，成功时更新三路电流(mA)与母线电压(mV)。
 * @return 1 表示获得有效新样本，2 表示重连初始化或偶发错误已吸收，0 表示持续掉线。
 * @note 单次继电器切换引起的瞬态 I2C 异常不会立即报离线，连续 10 次失败才释放地址。
 */
int Current(Readings *r)
{
    unsigned i,a,attempt;
    uint16_t v,mv[3];
    int16_t ma[3];
    const uint8_t init[]={0,0x71,0x27};
    if (!r->ina) {
        Recover();
        for (a=0x40;a<=0x43;a++) {
            if (reg16(a,0xFE,&v) && v==0x5449 && reg16(a,0xFF,&v) && (v>>4)==0x322) {
                if (Bus(a,init,3,0,0)) {r->ina=a;ina_fail=0;break;}
            }
        }
        if (!r->ina) return 0;
        return 2;
    }
    for (attempt=0;attempt<2u;attempt++) {
        if (!reg16(r->ina,0,&v)) {Recover();continue;}
        if (v!=0x7127) {
            /* 电源毛刺导致芯片复位时静默重写配置寄存器。 */
            if (!Bus(r->ina,init,3,0,0)) {Recover();continue;}
        }
        for (i=0;i<3;i++) {
            if (!reg16(r->ina,(uint8_t)(1+2*i),&v)) break;
            ma[i]=(int16_t)(((int16_t)v/8)*40/shunt[i]);
            if (!reg16(r->ina,(uint8_t)(2+2*i),&v)) break;
            mv[i]=v&0xFFF8u;
        }
        if (i==3) {
            ina_fail=0;
            memcpy(r->ma,ma,sizeof(ma));memcpy(r->mv,mv,sizeof(mv));
            return 1;
        }
        Recover();
    }
    if (++ina_fail<10u) return 2;
    ina_fail=0;
    r->ina=0;
    return 0;
}
