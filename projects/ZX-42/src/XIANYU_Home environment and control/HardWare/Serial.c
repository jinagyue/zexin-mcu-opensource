/*
 * @Description: 全能串口驱动 (分离 FreeRTOS 与 裸机 内存管理)
 */
#include "Serial.h"

/* ================= 外部变量引用 ================= */
#if ENABLE_UART1
extern DMA_HandleTypeDef hdma_usart1_rx;
#endif
#if ENABLE_UART2
extern DMA_HandleTypeDef hdma_usart2_rx;
#endif
#if ENABLE_UART3
extern DMA_HandleTypeDef hdma_usart3_rx;
#endif
#if ENABLE_UART4
extern DMA_HandleTypeDef hdma_uart4_rx;
#endif

/* ================= 变量定义 ================= */

// 1. 结构体实例
#if ENABLE_UART1
Uart_Tpye_t Uart1;
#endif
#if ENABLE_UART2
Uart_Tpye_t Uart2;
#endif
#if ENABLE_UART3
Uart_Tpye_t Uart3;
#endif
#if ENABLE_UART4
Uart_Tpye_t Uart4;
#endif

// 2. 裸机模式专用缓冲区 (FreeRTOS模式下不定义，节省内存)
#if !SERIAL_USE_FREERTOS
#if ENABLE_UART1
uint8_t Uart1_RxBuf[RX_MAXLEN_UART1];
#endif
#if ENABLE_UART2
uint8_t Uart2_RxBuf[RX_MAXLEN_UART2];
#endif
#if ENABLE_UART3
uint8_t Uart3_RxBuf[RX_MAXLEN_UART3];
#endif
#if ENABLE_UART4
uint8_t Uart4_RxBuf[RX_MAXLEN_UART4];
#endif
#else
// FreeRTOS模式下 RingBuffer 的底层存储数组
#if ENABLE_UART1
uint8_t Uart1_RingBuffer[RX_MAXLEN_UART1];
#endif
#if ENABLE_UART2
uint8_t Uart2_RingBuffer[RX_MAXLEN_UART2];
#endif
#if ENABLE_UART3
uint8_t Uart3_RingBuffer[RX_MAXLEN_UART3];
#endif
#if ENABLE_UART4
uint8_t Uart4_RingBuffer[RX_MAXLEN_UART4];
#endif
#endif

// 3. RTOS 同步对象句柄
#if SERIAL_USE_FREERTOS
#if ENABLE_UART1
osMutexId_t serial1Handle;
const osSemaphoreAttr_t Uart1_Sem_Attr = {.name = "Uart1_RxSem"};
const osMutexAttr_t serial1_Mutex_Attr = {.name = "Serial1Mutex"};
#endif
#if ENABLE_UART2
osMutexId_t serial2Handle;
const osSemaphoreAttr_t Uart2_Sem_Attr = {.name = "Uart2_RxSem"};
const osMutexAttr_t serial2_Mutex_Attr = {.name = "Serial2Mutex"};
#endif
#if ENABLE_UART3
osMutexId_t serial3Handle;
const osSemaphoreAttr_t Uart3_Sem_Attr = {.name = "Uart3_RxSem"};
const osMutexAttr_t serial3_Mutex_Attr = {.name = "Serial3Mutex"};
#endif
#if ENABLE_UART4
osMutexId_t serial4Handle;
const osSemaphoreAttr_t Uart4_Sem_Attr = {.name = "Uart4_RxSem"};
const osMutexAttr_t serial4_Mutex_Attr = {.name = "Serial4Mutex"};
#endif
#endif

/* ========================================================== */
/* RTOS模式 接收核心逻辑                                       */
/* ========================================================== */
#if SERIAL_USE_FREERTOS

/**
 * @brief  [RTOS] 根据DMA计数器更新RingBuffer写指针
 */
static void Update_RingBuf_WriteIndex(Uart_Tpye_t *uart, UART_HandleTypeDef *huart)
{
	// 1. 获取DMA剩余传输量
	uint32_t dma_remain = __HAL_DMA_GET_COUNTER(huart->hdmarx);

	// 2. 计算DMA当前的写位置 (这是硬件真实写入到的位置)
	uint32_t dma_head_pos = uart->RingBuf.Size - dma_remain;
	uint32_t new_write_index = dma_head_pos & uart->RingBuf.Mask;

	// 3. 计算本次新增数据的长度
	uint32_t old_write_index = uart->RingBuf.WriteIndex;
	uint32_t received_len = (new_write_index - old_write_index) & uart->RingBuf.Mask;

	// 4. 获取当前剩余空间
	uint32_t remain_space = RingBuf_GetRemain(&uart->RingBuf);

	// 5. 检查是否溢出
	// 如果 received_len >= remain_space，说明数据填满了缓冲区或发生了覆盖
	// (保留1字节空隙以区分满和空，或者防止 W=R 导致判空)
	if (received_len >= remain_space)
	{
		// 溢出处理：回退头指针 (即不更新 WriteIndex)，丢弃该段数据
		// 这样应用层读取时不会读到被踩坏的数据流，而是停留在旧数据末尾
		return;
	}

	// 6. 更新环形缓冲区写指针
	uart->RingBuf.WriteIndex = new_write_index;
}

/**
 * @brief  [RTOS] 释放信号量通知任务
 */
static void Notify_Task_FromISR(Uart_Tpye_t *uart)
{
	if (uart->RxSem != NULL)
	{
		osSemaphoreRelease(uart->RxSem);
	}
}

/**
 * @brief  [RTOS] 串口错误回调函数 (主要处理 ORE 上溢错误)
 * 当 DMA 传输正常但软件处理不过来，或者电气噪声导致帧错误时触发
 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
	Uart_Tpye_t *pUart = NULL;

	if (huart->Instance == USART1)
	{
#if ENABLE_UART1
		pUart = &Uart1;

#endif
	}
	else if (huart->Instance == USART2)
	{
#if ENABLE_UART2
		pUart = &Uart2;
#endif
	}
	else if (huart->Instance == USART3)
	{
#if ENABLE_UART3
		pUart = &Uart3;
#endif
	}
	else if (huart->Instance == UART4)
	{
#if ENABLE_UART4
		pUart = &Uart4;
#endif
	}

	if (pUart != NULL)
	{
		// 1. 获取错误代码
		uint32_t isrflags = huart->ErrorCode;

		// 调试日志 (建议调试完成后注释掉，避免在中断中耗时过多)
		// 错误 0x04 (FE) 是帧错误，通常发生在 RS485 收发切换时的总线冲突或噪声
		// user_main_error(" UART Error: %08X\r\n", isrflags);
		// 2. 如果是上溢错误 (ORE) 或 噪声/帧错误 (NE/FE)
		if ((isrflags & HAL_UART_ERROR_ORE) || (isrflags & HAL_UART_ERROR_NE) || (isrflags & HAL_UART_ERROR_FE))
		{
			// 清除错误标志 (读取 SR 和 DR 寄存器通常可以清除，HAL 库已有处理)
			// 但我们需要重启接收，因为出错后 DMA 可能会停止

			// 3. 复位环形缓冲区 (可选，视需求而定，这里选择清空以防错乱)
			// pUart->RingBuf.WriteIndex = 0;
			// pUart->RingBuf.ReadIndex = 0;

			// 打印出错的串口以及串口标志
			Serial_Printf_huart1("Error UART: %s\r\n", huart->Instance == USART1 ? "USART1" : huart->Instance == USART2 ? "USART2"
																						  : huart->Instance == USART3	? "USART3"
																						  : huart->Instance == UART4	? "UART4"
																														: "Unknown");
			Serial_Printf_huart1(" UART Error: %08X\r\n", isrflags);
			// 实际上，为了保险起见，建议让环形缓冲区“跳过”当前所有数据
			RingBuf_Skip(&pUart->RingBuf, RingBuf_GetLen(&pUart->RingBuf));

			// 4. 重新启动 DMA 接收 (Circular 模式)
			HAL_UART_DMAStop(huart);

			// 必须重新开启，否则后续数据全收不到
			// 注意：这里使用 RingBuf.Size 而不是 宏
			HAL_UART_Receive_DMA(huart, pUart->RingBuf.Buffer, pUart->RingBuf.Size);

			// 5. 重新开启空闲中断
			__HAL_UART_ENABLE_IT(huart, UART_IT_IDLE);
		}
	}
}

// 半传输与全传输中断回调
void HAL_UART_RxHalfCpltCallback(UART_HandleTypeDef *huart)
{
#if ENABLE_UART1
	if (huart->Instance == USART1)
	{
		Update_RingBuf_WriteIndex(&Uart1, huart);
		Notify_Task_FromISR(&Uart1);
	}
#endif
#if ENABLE_UART2
	if (huart->Instance == USART2)
	{
		Update_RingBuf_WriteIndex(&Uart2, huart);
		Notify_Task_FromISR(&Uart2);
	}
#endif
#if ENABLE_UART3
	if (huart->Instance == USART3)
	{
		Update_RingBuf_WriteIndex(&Uart3, huart);
		Notify_Task_FromISR(&Uart3);
	}
#endif
#if ENABLE_UART4
	if (huart->Instance == UART4)
	{
		Update_RingBuf_WriteIndex(&Uart4, huart);
		Notify_Task_FromISR(&Uart4);
	}
#endif
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	// 逻辑同上
	HAL_UART_RxHalfCpltCallback(huart);
}

#endif // SERIAL_USE_FREERTOS

/* ========================================================== */
/* 初始化函数                                                 */
/* ========================================================== */
void Serial_Init(void)
{
#if SERIAL_USE_FREERTOS
	/* ============= RTOS 模式 (Circular Mode + Mutex) ============= */

#if ENABLE_UART1
	// 1. 初始化 RingBuffer
	RingBuf_Init(&Uart1.RingBuf, Uart1_RingBuffer, RX_MAXLEN_UART1);
	// 2. 创建信号量
	Uart1.RxSem = osSemaphoreNew(1, 0, &Uart1_Sem_Attr);
	// 3. 创建互斥量 (User Request: Use Function Style)
	serial1Handle = osMutexNew(&serial1_Mutex_Attr);
	// 4. 开启 DMA Circular (直接使用 RingBuffer 内部数组)
	HAL_UART_Receive_DMA(&huart1, Uart1.RingBuf.Buffer, RX_MAXLEN_UART1);
	// 5. 开启空闲中断
	__HAL_UART_ENABLE_IT(&huart1, UART_IT_IDLE);
#endif

#if ENABLE_UART2
	RingBuf_Init(&Uart2.RingBuf, Uart2_RingBuffer, RX_MAXLEN_UART2);
	Uart2.RxSem = osSemaphoreNew(1, 0, &Uart2_Sem_Attr);
	serial2Handle = osMutexNew(&serial2_Mutex_Attr);
	HAL_UART_Receive_DMA(&huart2, Uart2.RingBuf.Buffer, RX_MAXLEN_UART2);
	__HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);
#endif

#if ENABLE_UART3
	RingBuf_Init(&Uart3.RingBuf, Uart3_RingBuffer, RX_MAXLEN_UART3);
	Uart3.RxSem = osSemaphoreNew(1, 0, &Uart3_Sem_Attr);
	serial3Handle = osMutexNew(&serial3_Mutex_Attr);
	HAL_UART_Receive_DMA(&huart3, Uart3.RingBuf.Buffer, RX_MAXLEN_UART3);
	__HAL_UART_ENABLE_IT(&huart3, UART_IT_IDLE);
#endif

#if ENABLE_UART4
	RingBuf_Init(&Uart4.RingBuf, Uart4_RingBuffer, RX_MAXLEN_UART4);
	Uart4.RxSem = osSemaphoreNew(1, 0, &Uart4_Sem_Attr);
	serial4Handle = osMutexNew(&serial4_Mutex_Attr);
	HAL_UART_Receive_DMA(&huart4, Uart4.RingBuf.Buffer, RX_MAXLEN_UART4);
	__HAL_UART_ENABLE_IT(&huart4, UART_IT_IDLE);
#endif

#else
	/* ============= 裸机 模式 (Normal Mode + Static Buf) ============= */

#if ENABLE_UART1
	Uart1.RxBuf = Uart1_RxBuf;
	Uart1.RxBufSize = RX_MAXLEN_UART1;
	HAL_UART_Receive_DMA(&huart1, Uart1.RxBuf, Uart1.RxBufSize);
	__HAL_UART_ENABLE_IT(&huart1, UART_IT_IDLE);
#endif

#if ENABLE_UART2
	Uart2.RxBuf = Uart2_RxBuf;
	Uart2.RxBufSize = RX_MAXLEN_UART2;
	HAL_UART_Receive_DMA(&huart2, Uart2.RxBuf, Uart2.RxBufSize);
	__HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);
#endif

#if ENABLE_UART3
	Uart3.RxBuf = Uart3_RxBuf;
	Uart3.RxBufSize = RX_MAXLEN_UART3;
	HAL_UART_Receive_DMA(&huart3, Uart3.RxBuf, Uart3.RxBufSize);
	__HAL_UART_ENABLE_IT(&huart3, UART_IT_IDLE);
#endif

#if ENABLE_UART4
	Uart4.RxBuf = Uart4_RxBuf;
	Uart4.RxBufSize = RX_MAXLEN_UART4;
	HAL_UART_Receive_DMA(&huart4, Uart4.RxBuf, Uart4.RxBufSize);
	__HAL_UART_ENABLE_IT(&huart4, UART_IT_IDLE);
#endif

#endif
}

/* ========================================================== */
/* 统一中断处理 (IDLE)                                        */
/* ========================================================== */
void UART_IDLECallBack(UART_HandleTypeDef *huart)
{
	if (__HAL_UART_GET_FLAG(huart, UART_FLAG_IDLE) == RESET)
		return;
	__HAL_UART_CLEAR_IDLEFLAG(huart);

	Uart_Tpye_t *pUart = NULL;

#if ENABLE_UART1
	if (huart->Instance == USART1)
		pUart = &Uart1;
#endif
#if ENABLE_UART2
	else if (huart->Instance == USART2)
		pUart = &Uart2;
#endif
#if ENABLE_UART3
	else if (huart->Instance == USART3)
		pUart = &Uart3;
#endif
#if ENABLE_UART4
	else if (huart->Instance == UART4)
		pUart = &Uart4;
#endif

	if (pUart == NULL)
		return;

#if SERIAL_USE_FREERTOS
	// RTOS模式：更新索引，通知任务 (不停止DMA)
	Update_RingBuf_WriteIndex(pUart, huart);
	Notify_Task_FromISR(pUart);
#else
	// 裸机模式：停止DMA，计算长度，置标志，重启DMA
	HAL_UART_DMAStop(huart);
	uint32_t len = pUart->RxBufSize - __HAL_DMA_GET_COUNTER(huart->hdmarx);
	pUart->RxLen = len;

	// 防止溢出截断
	if (pUart->RxLen < pUart->RxBufSize)
		pUart->RxBuf[pUart->RxLen] = '\0';
	else
		pUart->RxBuf[pUart->RxBufSize - 1] = '\0';

	if (pUart->RxLen > 0)
		pUart->RxFlag = 1;

	HAL_UART_Receive_DMA(huart, pUart->RxBuf, pUart->RxBufSize);
#endif
}

/* ========================================================== */
/* 发送与打印函数 (函数形式实现)                              */
/* ========================================================== */

// --- 串口 1 ---
#if ENABLE_UART1
void Serial_SendByte_huart1(uint8_t Byte)
{
#if SERIAL_USE_FREERTOS
	if (serial1Handle != NULL)
		osMutexAcquire(serial1Handle, osWaitForever);
#endif
	HAL_UART_Transmit(&huart1, &Byte, 1, 10);
#if SERIAL_USE_FREERTOS
	if (serial1Handle != NULL)
		osMutexRelease(serial1Handle);
#endif
}

void Serial_SendString_huart1(char *String)
{
#if SERIAL_USE_FREERTOS
	if (serial1Handle != NULL)
		osMutexAcquire(serial1Handle, osWaitForever);
#endif
	HAL_UART_Transmit(&huart1, (uint8_t *)String, strlen(String), 100);
#if SERIAL_USE_FREERTOS
	if (serial1Handle != NULL)
		osMutexRelease(serial1Handle);
#endif
}

void Serial_Printf_huart1(char *format, ...)
{
	char String[256];
	va_list arg;
	va_start(arg, format);
	vsnprintf(String, sizeof(String), format, arg);
	va_end(arg);
	Serial_SendString_huart1(String);
}

// 重定向 fputc (仅针对串口1示例)
int fputc(int ch, FILE *f)
{
	(void)f;
	Serial_SendByte_huart1(ch);
	return ch;
}
#endif // ENABLE_UART1

// --- 串口 2 ---
#if ENABLE_UART2
void Serial_SendByte_huart2(uint8_t Byte)
{
#if SERIAL_USE_FREERTOS
	if (serial2Handle != NULL)
		osMutexAcquire(serial2Handle, osWaitForever);
#endif
	HAL_UART_Transmit(&huart2, &Byte, 1, 10);
#if SERIAL_USE_FREERTOS
	if (serial2Handle != NULL)
		osMutexRelease(serial2Handle);
#endif
}

void Serial_SendString_huart2(char *String)
{
#if SERIAL_USE_FREERTOS
	if (serial2Handle != NULL)
		osMutexAcquire(serial2Handle, osWaitForever);
#endif
	HAL_UART_Transmit(&huart2, (uint8_t *)String, strlen(String), 100);
#if SERIAL_USE_FREERTOS
	if (serial2Handle != NULL)
		osMutexRelease(serial2Handle);
#endif
}

void Serial_Printf_huart2(char *format, ...)
{
	char String[500];
	va_list arg;
	va_start(arg, format);
	vsnprintf(String, sizeof(String), format, arg);
	va_end(arg);
	Serial_SendString_huart2(String);
}
#endif // ENABLE_UART2

// --- 串口 3 ---
#if ENABLE_UART3
void Serial_SendByte_huart3(uint8_t Byte)
{
#if SERIAL_USE_FREERTOS
	if (serial3Handle != NULL)
		osMutexAcquire(serial3Handle, osWaitForever);
#endif
	HAL_UART_Transmit(&huart3, &Byte, 1, 10);
#if SERIAL_USE_FREERTOS
	if (serial3Handle != NULL)
		osMutexRelease(serial3Handle);
#endif
}

void Serial_SendString_huart3(char *String)
{
#if SERIAL_USE_FREERTOS
	if (serial3Handle != NULL)
		osMutexAcquire(serial3Handle, osWaitForever);
#endif
	HAL_UART_Transmit(&huart3, (uint8_t *)String, strlen(String), 100);
#if SERIAL_USE_FREERTOS
	if (serial3Handle != NULL)
		osMutexRelease(serial3Handle);
#endif
}

void Serial_Printf_huart3(char *format, ...)
{
	char String[256];
	va_list arg;
	va_start(arg, format);
	vsnprintf(String, sizeof(String), format, arg);
	va_end(arg);
	Serial_SendString_huart3(String);
}
#endif // ENABLE_UART3

// --- 串口 4 ---
#if ENABLE_UART4
void Serial_SendByte_huart4(uint8_t Byte)
{
#if SERIAL_USE_FREERTOS
	if (serial4Handle != NULL)
		osMutexAcquire(serial4Handle, osWaitForever);
#endif
	HAL_UART_Transmit(&huart4, &Byte, 1, 10);
#if SERIAL_USE_FREERTOS
	if (serial4Handle != NULL)
		osMutexRelease(serial4Handle);
#endif
}

void Serial_SendString_huart4(char *String)
{
#if SERIAL_USE_FREERTOS
	if (serial4Handle != NULL)
		osMutexAcquire(serial4Handle, osWaitForever);
#endif
	HAL_UART_Transmit(&huart4, (uint8_t *)String, strlen(String), 100);
#if SERIAL_USE_FREERTOS
	if (serial4Handle != NULL)
		osMutexRelease(serial4Handle);
#endif
}

void Serial_Printf_huart4(char *format, ...)
{
	char String[256];
	va_list arg;
	va_start(arg, format);
	vsnprintf(String, sizeof(String), format, arg);
	va_end(arg);
	Serial_SendString_huart4(String);
}
#endif // ENABLE_UART4

/**
 * @brief 清除串口接收缓冲区
 * @param buf 缓冲区指针
 * @param len 缓冲区长度
 */
void Serial_BUF_Clear(char *buf, uint16_t len)
{
	memset(buf, 0, len);
}
