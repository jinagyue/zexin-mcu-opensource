/**
  ******************************************************************************
  * @file    esp8266.c
  * @brief   ESP8266 WiFi 模块驱动实现
  * @note    硬件 USART2, PA2(TX)/PA3(RX), 115200-8-N-1
  *          中断接收 + 环形缓冲区, AT 指令解析
  ******************************************************************************
  */

#include "esp8266.h"

/* ======================== 环形接收缓冲区 ======================== */
static uint8_t  rx_buf[ESP8266_RX_BUF_SIZE];
static volatile uint16_t rx_head = 0;
static volatile uint16_t rx_tail = 0;

/**
  * @brief  USART2 中断服务函数
  */
void USART2_IRQHandler(void)
{
    if (USART_GetITStatus(ESP8266_USART, USART_IT_RXNE) != RESET)
    {
        uint8_t ch = (uint8_t)(ESP8266_USART->DR);
        uint16_t next = (rx_head + 1) % ESP8266_RX_BUF_SIZE;

        if (next != rx_tail)
        {
            rx_buf[rx_head] = ch;
            rx_head = next;
        }

        USART_ClearITPendingBit(ESP8266_USART, USART_IT_RXNE);
    }
}

/* ======================== 缓冲区操作 ======================== */

static int16_t RxBuf_Read(void)
{
    uint8_t ch;
    if (rx_tail == rx_head)
        return -1;
    ch = rx_buf[rx_tail];
    rx_tail = (rx_tail + 1) % ESP8266_RX_BUF_SIZE;
    return (int16_t)ch;
}

static uint16_t RxBuf_Available(void)
{
    if (rx_head >= rx_tail)
        return rx_head - rx_tail;
    else
        return ESP8266_RX_BUF_SIZE - rx_tail + rx_head;
}

static void RxBuf_Flush(void)
{
    rx_head = 0;
    rx_tail = 0;
}

/* ======================== USART2 初始化 ======================== */

/**
  * @brief  初始化 USART2 及 GPIO
  * @note   PA2=TX(AF_PP), PA3=RX(浮空输入), 115200-8-N-1
  */
static void ESP8266_USART_Init(void)
{
    GPIO_InitTypeDef  GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef  NVIC_InitStructure;

    /* 使能时钟 */
    RCC_APB2PeriphClockCmd(ESP8266_GPIO_RCC, ENABLE);
    RCC_APB1PeriphClockCmd(ESP8266_USART_RCC, ENABLE);

    /* TX: PA2 复用推挽输出 */
    GPIO_InitStructure.GPIO_Pin   = ESP8266_TX_PIN;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_Init(ESP8266_TX_PORT, &GPIO_InitStructure);

    /* RX: PA3 浮空输入 */
    GPIO_InitStructure.GPIO_Pin   = ESP8266_RX_PIN;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(ESP8266_RX_PORT, &GPIO_InitStructure);

    /* USART2: 115200-8-N-1 */
    USART_InitStructure.USART_BaudRate            = ESP8266_BAUD;
    USART_InitStructure.USART_WordLength          = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits            = USART_StopBits_1;
    USART_InitStructure.USART_Parity              = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(ESP8266_USART, &USART_InitStructure);

    /* 使能接收中断 */
    USART_ITConfig(ESP8266_USART, USART_IT_RXNE, ENABLE);

    /* NVIC 配置 */
    NVIC_InitStructure.NVIC_IRQChannel                   = USART2_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 3;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    /* 使能 USART2 */
    USART_Cmd(ESP8266_USART, ENABLE);
}

/* ======================== 基础收发 ======================== */

static void ESP8266_PutChar(uint8_t ch)
{
    while (USART_GetFlagStatus(ESP8266_USART, USART_FLAG_TXE) == RESET);
    USART_SendData(ESP8266_USART, ch);
}

static void ESP8266_SendStr(const char *str)
{
    while (*str)
        ESP8266_PutChar((uint8_t)*str++);
}

/**
  * @brief  查找接收缓冲区中是否存在指定字符串
  * @param  pattern : 目标字符串
  * @param  timeout_ms : 超时时间(ms)
  * @retval 1=找到, 0=超时未找到
  */
static uint8_t ESP8266_WaitResponse(const char *pattern, uint32_t timeout_ms)
{
    uint32_t elapsed = 0;
    uint16_t plen = 0, match_idx = 0;
    int16_t ch;

    while (pattern[plen]) plen++;

    while (elapsed < timeout_ms)
    {
        ch = RxBuf_Read();
        if (ch >= 0)
        {
            if ((uint8_t)ch == (uint8_t)pattern[match_idx])
            {
                match_idx++;
                if (match_idx >= plen)
                    return 1;
            }
            else
            {
                match_idx = 0;
                if ((uint8_t)ch == (uint8_t)pattern[0])
                    match_idx = 1;
            }
        }
        else
        {
            delay_ms(10);
            elapsed += 10;
        }
    }

    return 0;
}

/**
  * @brief  发送 AT 命令并等待应答
  * @param  cmd     : AT 命令字符串 (不含 \r\n)
  * @param  timeout_ms : 超时(ms)
  * @retval 1=收到 OK, 0=超时
  */
static uint8_t ESP8266_SendATCmd(const char *cmd, uint32_t timeout_ms)
{
    RxBuf_Flush();

    ESP8266_SendStr(cmd);
    ESP8266_SendStr("\r\n");

    return ESP8266_WaitResponse(AT_RESP_OK, timeout_ms);
}

/* ======================== 应用层 API ======================== */

void ESP8266_Init(void)
{
    ESP8266_USART_Init();
    delay_ms(1000);
    RxBuf_Flush();

    if (ESP8266_SendATCmd("AT", 2000))
        printf("ESP8266 Ready\r\n");
    else
        printf("ESP8266 NOT Responding!\r\n");

    ESP8266_SendATCmd("ATE0", 1000);
    ESP8266_SendATCmd("AT+CWMODE=1", 1000);
}

uint8_t ESP8266_ConnectWiFi(const char *ssid, const char *pwd)
{
    char cmd[128];

    ESP8266_SendATCmd("AT+CWQAP", 2000);
    delay_ms(500);

    snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"", ssid, pwd);

    printf("Connecting to WiFi: %s...\r\n", ssid);

    if (ESP8266_SendATCmd(cmd, 15000))
    {
        printf("WiFi Connected!\r\n");
        return 1;
    }
    else
    {
        printf("WiFi Connection Failed!\r\n");
        return 0;
    }
}

uint8_t ESP8266_ConnectServer(const char *ip, uint16_t port)
{
    char cmd[64];

    ESP8266_SendATCmd("AT+CIPCLOSE", 1000);

    snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"TCP\",\"%s\",%u", ip, port);

    printf("Connecting to server %s:%u...\r\n", ip, port);

    if (ESP8266_SendATCmd(cmd, 10000))
    {
        printf("TCP Connected!\r\n");
        return 1;
    }
    else
    {
        printf("TCP Connection Failed!\r\n");
        return 0;
    }
}

uint8_t ESP8266_SendData(const char *data, uint16_t len)
{
    char cmd[32];

    snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%u", len);

    RxBuf_Flush();
    ESP8266_SendStr(cmd);
    ESP8266_SendStr("\r\n");

    if (!ESP8266_WaitResponse("> ", 5000))
        return 0;

    ESP8266_SendStr(data);

    if (ESP8266_WaitResponse(AT_RESP_SEND_OK, 5000))
        return 1;
    else
        return 0;
}

void ESP8266_ProcessData(const char *prefix)
{
    int16_t ch;

    if (RxBuf_Available() > 0)
    {
        printf("%s", prefix);
        while ((ch = RxBuf_Read()) >= 0)
        {
            putchar((uint8_t)ch);
        }
        printf("\r\n");
    }
}

uint8_t ESP8266_TcpDataAvailable(void)
{
    return (RxBuf_Available() > 0) ? 1 : 0;
}
