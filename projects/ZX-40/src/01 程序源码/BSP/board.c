/**
 * @file board.c
 * @brief 配置 F103 时钟、开漏总线、独立看门狗和串口中断队列。
 * @details 使用内部时钟倍频至 64 MHz，以独立的 TIM2 计数器约束 I2C 时序。
 * @note PB3 和 PB4 须先释放 JTAG，保留 PA13、PA14 的 SWD。
 */
#include "board.h"
#include "stm32f1xx_hal.h"
#include <string.h>
#define BIT(n) (1u<<(n))
#define SCL BIT(8)
#define SDA BIT(9)
#define RELAYS (BIT(4)|BIT(5)|BIT(6))
static volatile uint8_t rxbuf[32],wr,rd;
static volatile char txbuf[192];
static volatile unsigned txpos,txlen;

/** @brief 累加毫秒节拍，供 HAL 和调度器共用。 */
void SysTick_Handler(void) { HAL_IncTick(); }
/** @brief 返回自启动以来的毫秒数。 */
uint32_t Millis(void) {return HAL_GetTick();}
/** @brief 刷新独立看门狗计数器。 */
void Feed(void) {IWDG->KR=0xAAAA;}
/** @brief 每经过 500 ms 翻转一次 PC13，不在中断中代替主循环更新。 */
void Heartbeat(uint32_t now)
{
    static uint32_t last;
    if (now-last>=500u) {
        last+=((now-last)/500u)*500u;
        HAL_GPIO_TogglePin(GPIOC,GPIO_PIN_13);
    }
}
/** @brief 读取从上往下四个按键，交换 PCB 上的第二、三键。 */
unsigned Keys(void)
{
    unsigned v=~GPIOB->IDR;
    return ((v>>10)&9u)|((v>>11)&2u)|((v>>9)&4u);
}
/** @brief 读取硬件人体传感器高电平。 */
int Pir(void) {return (GPIOB->IDR&BIT(3))!=0;}
/** @brief 原子更新三路继电器和低电平有效的 PB7 蜂鸣器。 */
void Drive(unsigned lights,int beep)
{
    unsigned pins=((lights&1u)<<6)|((lights&2u)<<4)|((lights&4u)<<2);
    if (!beep) pins|=BIT(7); /* PB7 低电平鸣叫，高电平静音。 */
    GPIOB->BSRR=pins|(((RELAYS|BIT(7))&~pins)<<16);
}
/** @brief 捕获硬件异常后撤销全部输出，等待看门狗复位。 */
void HardFault_Handler(void)
{
    Drive(0,0);
    for (;;) {}
}
/** @brief 收取命令字节并在发送寄存器空闲时取出下个日志字符。 */
void USART1_IRQHandler(void)
{
    unsigned sr=USART1->SR;
    if (sr&(USART_SR_RXNE|USART_SR_ORE|USART_SR_FE|USART_SR_NE)) {
        unsigned c=USART1->DR, next=(wr+1u)&31u;
        if (next!=rd && !(sr&(USART_SR_FE|USART_SR_ORE|USART_SR_NE))) {
            rxbuf[wr]=(uint8_t)c;wr=(uint8_t)next;
        }
    }
    if ((sr&USART_SR_TXE) && (USART1->CR1&USART_CR1_TXEIE)) {
        if (txpos<txlen) USART1->DR=(unsigned char)txbuf[txpos++];
        else USART1->CR1&=~USART_CR1_TXEIE;
    }
}
/** @brief 从串口环形缓冲取出一条单字符命令。 */
int Receive(void)
{
    int c;
    if (rd==wr) return 0;
    c=rxbuf[rd];rd=(rd+1u)&31u;return c;
}
/** @brief 在前一行发完后复制日志并启动串口异步发送。 */
void LogLine(const char *line)
{
    unsigned n=0;
    if (USART1->CR1&USART_CR1_TXEIE) return;
    while (line[n] && n<sizeof(txbuf)-1) {txbuf[n]=line[n];n++;}
    txpos=0;txlen=n;USART1->CR1|=USART_CR1_TXEIE;
}
/** @brief 配置 64 MHz 内部时钟、GPIO、115200 串口和约两秒看门狗。 */
void Board_Init(void)
{
    GPIO_InitTypeDef led={0};
    RCC_OscInitTypeDef osc={0};
    RCC_ClkInitTypeDef clk={0};
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_AFIO_CLK_ENABLE();
    Drive(0,0); /* 先预置 PB7 为高，再切换推挽输出。 */
    __HAL_AFIO_REMAP_SWJ_NOJTAG();
    GPIOB->CRL=0x22228444u;
    GPIOB->BSRR=SCL|SDA|(15u<<10);
    GPIOB->CRH=0x44888866u;
    HAL_Init();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    HAL_GPIO_WritePin(GPIOC,GPIO_PIN_13,GPIO_PIN_SET);
    led.Pin=GPIO_PIN_13;
    led.Mode=GPIO_MODE_OUTPUT_PP;
    led.Pull=GPIO_NOPULL;
    led.Speed=GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC,&led);
    osc.OscillatorType=RCC_OSCILLATORTYPE_HSI;
    osc.HSIState=RCC_HSI_ON;
    osc.HSICalibrationValue=RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLState=RCC_PLL_ON;
    osc.PLL.PLLSource=RCC_PLLSOURCE_HSI_DIV2;
    osc.PLL.PLLMUL=RCC_PLL_MUL16;
    if (HAL_RCC_OscConfig(&osc)!=HAL_OK) NVIC_SystemReset();
    clk.ClockType=RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource=RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider=RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider=RCC_HCLK_DIV2;
    clk.APB2CLKDivider=RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk,FLASH_LATENCY_2)!=HAL_OK) NVIC_SystemReset();
    /* SWD 重新连接可能调整 DWT，I2C 不依赖调试单元。 */
    __HAL_RCC_TIM2_CLK_ENABLE();
    TIM2->PSC=0;TIM2->ARR=65535;TIM2->EGR=TIM_EGR_UG;TIM2->CR1=TIM_CR1_CEN;
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();
    GPIOA->CRH=(GPIOA->CRH&~0xFF0u)|0x8B0u;
    GPIOA->BSRR=BIT(10);
    USART1->BRR=(SystemCoreClock+57600u)/115200u;
    USART1->CR1=USART_CR1_UE|USART_CR1_RE|USART_CR1_TE|USART_CR1_RXNEIE;
    NVIC_SetPriority(USART1_IRQn,4);
    NVIC_EnableIRQ(USART1_IRQn);
    IWDG->KR=0x5555;IWDG->PR=4;IWDG->RLR=1249;
    Feed(); IWDG->KR=0xCCCC;
}
/**
 * @brief 用 64 MHz TIM2 保持软件 I2C 半周期至少 7.5 微秒，提高多从机抗干扰能力。
 * @param 无输入参数。
 * @return 无返回值，通过 TIM2 计数器忙等实现稳定时序。
 * @note 仅在主循环软件 I2C 事务中调用，兼容 16 位计数器回绕。
 */
static void pauseBus(void)
{
    uint32_t t=TIM2->CNT;
    while ((uint16_t)(TIM2->CNT-t)<480u) {}
}
/** @brief 释放时钟，最多等待 100 微秒的时钟拉伸，再保持高电平。 */
static int clockHigh(void)
{
    uint32_t t=TIM2->CNT;
    GPIOB->BSRR=SCL;
    while (!(GPIOB->IDR&SCL)) if ((uint16_t)(TIM2->CNT-t)>=6400u) return 0;
    pauseBus();return (GPIOB->IDR&SCL)!=0;
}
/** @brief 确认开漏总线的两根信号线均已回到高电平。 */
static int idleBus(void)
{
    return (GPIOB->IDR&(SCL|SDA))==(SCL|SDA);
}
/** @brief 先拉低时钟再产生停止条件，结束后检查实际线电平。 */
static int stopBus(void)
{
    int high;
    GPIOB->BRR=SCL;
    GPIOB->BRR=SDA;
    pauseBus();
    high=clockHigh();
    GPIOB->BSRR=SCL|SDA;
    pauseBus();
    return high && idleBus();
}
/** @brief 仅在数据线卡低时补送最多九个时钟，时钟卡低时释放引脚退出。 */
void Recover(void)
{
    unsigned i;
    GPIOB->BSRR=SCL|SDA;
    if (!clockHigh() || idleBus()) return;
    for (i=0;i<9u && !(GPIOB->IDR&SDA);i++) {
        GPIOB->BRR=SCL;
        pauseBus();
        if (!clockHigh()) return;
    }
    if (GPIOB->IDR&SDA) (void)stopBus();
}
/** @brief 发出起始或重复起始，时钟未升高或数据线被占用时终止。 */
static int startBus(void)
{
    GPIOB->BSRR=SDA;pauseBus();
    if (!clockHigh() || !idleBus()) return 0;
    GPIOB->BRR=SDA;pauseBus();GPIOB->BRR=SCL;return 1;
}
/** @brief 传输一位并在高电平后段采样，时钟超时返回负值。 */
static int bitBus(unsigned bit)
{
    int v;
    if (bit) GPIOB->BSRR=SDA; else GPIOB->BRR=SDA;
    pauseBus();if (!clockHigh()) return -1;
    v=(GPIOB->IDR&SDA)!=0;
    GPIOB->BRR=SCL;return v;
}
/** @brief 核对发送数据位及第九拍应答，发现冲突或超时立即失败。 */
static int sendBus(unsigned value)
{
    unsigned mask;
    for (mask=128;mask;mask>>=1) {
        if (bitBus(value&mask)!=(int)((value&mask)!=0u)) return 0;
    }
    return bitBus(1)==0;
}
/** @brief 完成一次写入或寄存器读取，并记录是否可从首字节重新开始。
 * @note 组合读取的写阶段只发送寄存器地址。纯写一旦开始传送负载，
 *       不重放可能已经改变 OLED 列指针的部分数据。
 */
static int transferBus(unsigned addr,const uint8_t *tx,unsigned nt,uint8_t *rx,unsigned nr,int *retry)
{
    unsigned i,byte;
    int ok=0,v;
    *retry=1;
    if (nt || !nr) {
        if (!startBus() || !sendBus(addr<<1)) goto done;
        if (nt && !nr) *retry=0;
        while (nt--) if (!sendBus(*tx++)) goto done;
    }
    if (nr) {
        if (!startBus() || !sendBus((addr<<1)|1)) goto done;
        while (nr--) {
            byte=0;
            for (i=0;i<8;i++) {
                v=bitBus(1); if (v<0) goto done;
                byte=(byte<<1)|(unsigned)v;
            }
            *rx++=(uint8_t)byte;
            if (bitBus(nr==0)!=(int)(nr==0)) goto done;
        }
    }
    ok=1;
done:
    return stopBus() && ok;
}
/** @brief 总线异常时尝试清线，可安全重放的事务至多重试一次。
 * @return 收到完整应答且总线释放时返回一，持续故障交给原有离线保护。
 */
int Bus(unsigned addr,const uint8_t *tx,unsigned nt,uint8_t *rx,unsigned nr)
{
    int retry;
    if (transferBus(addr,tx,nt,rx,nr,&retry)) return 1;
    if (!idleBus()) Recover();
    if (!retry || !idleBus()) return 0;
    pauseBus();
    if (transferBus(addr,tx,nt,rx,nr,&retry)) return 1;
    if (!idleBus()) Recover();
    return 0;
}
