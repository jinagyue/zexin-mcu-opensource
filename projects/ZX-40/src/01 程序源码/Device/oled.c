/**
 * @file oled.c
 * @brief 使用页寻址更新 128×64 OLED，按脏块限制总线占用。
 * @details 前景绘制与已发送帧分别保存在主循环的静态存储区。
 * @note 默认 SSD1306，若换用 SH1106 可将列偏移设为二。
 */
#include "devices.h"
#include "board.h"
#include "font.inc"
#include "ascii.inc"
#include "small.inc"
#include <string.h>
#define OFFSET 0
static uint8_t OLED_DisplayBuf[8][128],sent[1024];
#define frame ((uint8_t *)OLED_DisplayBuf)
static unsigned block,force;
/** @brief 查找两个常用地址并将屏幕切换到页模式。 */
unsigned Display_Init(void)
{
    unsigned a;
    static const uint8_t init[]={0,0xAE,0xD5,0x80,0xA8,63,0xD3,0,0x40,0x8D,0x14,
        0x20,2,0xA1,0xC8,0xDA,0x12,0x81,0x80,0xD9,0xF1,0xDB,0x30,0xA4,0xA6,0xAF};
    for (a=0x3C;a<=0x3D;a++) if (Bus(a,init,sizeof(init),0,0)) {
        block=0;force=64;return a;
    }
    return 0;
}
/** @brief 在绘制整屏前清除内存中的上一帧。 */
void OLED_Clear(void)
{
	uint8_t i, j;
	for (j = 0; j < 8; j++) // 遍历8页
	{
		for (i = 0; i < 128; i++) // 遍历128列
		{
			OLED_DisplayBuf[j][i] = 0x00; // 将显存数组数据全部清零
		}
	}
}

/** @brief 在已绘制的画布上反转指定行的上下两页，越界行不处理。 */
void InvertRow(unsigned row)
{
    unsigned j;
    if (row>=4) return;
    for (j=0;j<256u;j++) frame[row*256u+j]^=0xFFu;
}
/** @brief 将字形上下两页复制到画布，超过行尾时停止。 */
void Draw(unsigned x,unsigned row,const char *str)
{
    unsigned c,w,off;
    const uint8_t *glyph;
    if (row>=4) return;
    while (*str) {
        c=(unsigned char)*str++;
        if (c<32 || c==127 || c>=128+sizeof(font)/sizeof(font[0])) c='?';
        w=c<128?8u:16u;
        if (x+w>128u) return;
        off=row*256u+x;
        glyph=c<128?OLED_F8x16[c-32]:font[c-128];
        memcpy(frame+off,glyph,w);
        memcpy(frame+off+128,glyph+w,w);
        x+=w;
    }
}
/** @brief 轮询一个十六字节块，成功写入后再更新已发送缓存。 */
int Flush(unsigned addr)
{
    unsigned pos=block*16u,col=(pos%128u)+OFFSET;
    uint8_t cmd[4]={0,(uint8_t)(0xB0u+pos/128u),(uint8_t)(col&15u),(uint8_t)(0x10u+col/16u)};
    uint8_t data[17];
    block=(block+1u)&63u;
    if (!force && !memcmp(frame+pos,sent+pos,16)) return 1;
    data[0]=0x40;memcpy(data+1,frame+pos,16);
    if (!Bus(addr,cmd,4,0,0) || !Bus(addr,data,17,0,0)) return 0;
    memcpy(sent+pos,frame+pos,16);
    if (force) force--;
    return 1;
}

/** @brief 将照度数字纵向放大两倍，按位数调整字宽，给右侧单位固定留出 16 列。 */
void DrawLux(unsigned lux)
{
    unsigned width, x, j, k;
    if (lux>99999u) {Draw(72,0,"---  lx");return;}
    width=lux<1000u?12u:(lux<10000u?10u:8u);
    x=112;
    do {
        const uint8_t *digit=OLED_F6x8['0'-' '+lux%10u];
        x-=width;
        for (j=0;j<width;j++) {
            unsigned bits=digit[(j*6u+3u)/width], expanded=0;
            for (k=0;k<7;k++) if (bits&(1u<<k)) expanded|=3u<<(2*k+1);
            OLED_DisplayBuf[0][x+j]=(uint8_t)expanded;
            OLED_DisplayBuf[1][x+j]=(uint8_t)(expanded>>8);
        }
        lux/=10;
    } while (lux);
    Draw(112,0,"lx");
}
