/**
 * @file BHT1750.c
 * @brief 按上电、复位和连续测量顺序非阻塞采集照度。
 * @details 移植自 XIANYU_Home environment and control 的 HardWare 模块。
 * @note 按实际面板顺序使用板级接口。
 */
#include "devices.h"
#include "board.h"
/* BH1750 7 位设备地址与常用命令 */
#define BH1750_I2C_ADDRESS            0x23U
#define BH1750_CMD_POWER_ON           0x01U
#define BH1750_CMD_RESET              0x07U
#define BH1750_CMD_CONTINUOUS_HI_RES  0x10U
#define BH1750_MEASURE_DELAY_MS       180U

/** @brief 从共用总线获取高分辨率原始码值并换算照度。 */
static int bh1750_read_lux(unsigned addr,float *light_lux)
{
    uint8_t raw_data[2] = {0U, 0U};
    uint16_t raw_code;
    if (!Bus(addr,0,0,raw_data,2)) return 0;
    /* 按数据手册公式将原始码值换算为 lux */
    raw_code = (uint16_t)(((uint16_t)raw_data[0] << 8U) | raw_data[1]);
    *light_lux = ((float)raw_code) / 1.2f;
    return 1;
}
/**
 * @brief 将原阻塞等待拆为定时阶段，兼容两种地址并对偶发 I2C 干扰进行容错重试。
 * @param r 传感器快照指针，更新照度值(lx)与在线地址。
 * @param now 毫秒系统节拍，支持无符号回绕。
 * @return 无返回值，状态通过 r->bh 和 r->lux 传播。
 * @note 连续 5 次通信失败才将 r->lux 置为 -1 并重新探测地址。
 */
void Ambient(Readings *r,uint32_t now)
{
    static uint32_t started;
    static unsigned phase,bh_fail;
    float lux;
    uint8_t cmd;
    if (!r->bh) {
        cmd=BH1750_CMD_POWER_ON;
        if (Bus(BH1750_I2C_ADDRESS,&cmd,1,0,0)) r->bh=BH1750_I2C_ADDRESS;
        else if (Bus(0x5C,&cmd,1,0,0)) r->bh=0x5C;
        started=now;phase=1;bh_fail=0;r->lux=-1;return;
    }
    if (phase<3) {
        if (now-started<10) return;
        cmd=phase==1?BH1750_CMD_RESET:BH1750_CMD_CONTINUOUS_HI_RES;
        if (!Bus(r->bh,&cmd,1,0,0)) {
            Recover();
            if (++bh_fail>=5u) {r->bh=0;r->lux=-1;bh_fail=0;}
            started=now;return;
        }
        bh_fail=0;phase++;started=now;return;
    }
    if (now-started<BH1750_MEASURE_DELAY_MS) return;
    started=now;
    if (bh1750_read_lux(r->bh,&lux)) {bh_fail=0;r->lux=(int)(lux+0.5f);}
    else {
        Recover();
        if (++bh_fail>=5u) {r->bh=0;r->lux=-1;bh_fail=0;}
    }
}
