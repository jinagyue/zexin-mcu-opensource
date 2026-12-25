/**
 * @file settings.c
 * @brief 用末尾两页保存带序号和校验的参数。
 * @details 新页完整写入后才提交标识，上一页保留用于掉电恢复。
 * @note 仅在全部灯具关闭时调用写入流程。
 */
#include "board.h"
#include <string.h>
#include "stm32f1xx_hal.h"
#define MAGIC 0x434C3101u
typedef struct { uint32_t seq,packed,sim,check,magic; } Page;
static const Page *const pages[2]={(const Page *)0x0800F800u,(const Page *)0x0800FC00u};
static int active=-1;

/** @brief 使用逐位 CRC32 校验序号、照度、延时和模拟模式。 */
static uint32_t Check(const Page *p)
{
    const uint8_t *b=(const uint8_t *)p;
    unsigned i,j;
    uint32_t crc=~0u;
    for (i=0;i<12;i++) {
        crc^=b[i];
        for (j=0;j<8;j++) crc=(crc>>1)^((crc&1u)?0xEDB88320u:0);
    }
    return ~crc;
}
/** @brief 验证提交标识、范围和校验值后选取最新页。 */
Config Load(void)
{
    Config c={30,30,0};
    int i;
    active=-1;
    for (i=0;i<2;i++) {
        const Page *p=pages[i];
        unsigned l=p->packed&65535u, d=p->packed>>16;
        if (p->magic!=MAGIC || Check(p)!=p->check || p->sim>1 || l<1 || l>1000 || d<5 || d>300) continue;
        if (active>=0 && (int32_t)(p->seq-pages[active]->seq)<=0) continue;
        active=i;c.lux=(uint16_t)l;c.delay=(uint16_t)d;c.simulated=(uint8_t)p->sim;
    }
    return c;
}
/** @brief 擦除非活动页并依序写入，校验不符则继续使用上一份配置。 */
int Save(Config cfg)
{
    FLASH_EraseInitTypeDef e={0};
    uint32_t err,addr,i,word;
    int dest=active==0?1:0,ok=0;
    Page p;
    p.seq=active<0?1u:pages[active]->seq+1u;
    p.packed=cfg.lux|((uint32_t)cfg.delay<<16);
    p.sim=cfg.simulated;p.check=Check(&p);p.magic=MAGIC;
    if (active>=0 && p.packed==pages[active]->packed && p.sim==pages[active]->sim) return 1;
    addr=(uint32_t)pages[dest];
    e.TypeErase=FLASH_TYPEERASE_PAGES;e.PageAddress=addr;e.NbPages=1;
    if (HAL_FLASH_Unlock()!=HAL_OK) return 0;
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP|FLASH_FLAG_WRPERR|FLASH_FLAG_PGERR);
    if (HAL_FLASHEx_Erase(&e,&err)==HAL_OK) {
        for (i=0;i<sizeof(Page);i+=4) {
            memcpy(&word,(const uint8_t *)&p+i,4);
            if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD,addr+i,word)!=HAL_OK ||
                *(volatile uint32_t *)(addr+i)!=word) break;
        }
        if (i==sizeof(Page)) {active=dest;ok=1;}
    }
    HAL_FLASH_Lock();return ok;
}
