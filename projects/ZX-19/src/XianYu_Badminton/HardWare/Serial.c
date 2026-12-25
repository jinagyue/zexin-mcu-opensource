#include "Serial.h"
#include "main.h"
#include "usart.h"
#include "Serial.h"

#include <stdio.h>
#include <string.h>
#include <stdarg.h>



Uart_Tpye_t Uart1;
Uart_Tpye_t Uart2;
//Uart_Tpye_t Uart3;
//Uart_Tpye_t Uart5;
extern DMA_HandleTypeDef hdma_usart1_rx;
//extern DMA_HandleTypeDef hdma_usart2_rx;
//extern DMA_HandleTypeDef hdma_usart3_rx;
//uint8_t Serial_RxData;
//uint8_t Serial_RxFlag;
#define  huart2_value
//#define  huart3_value
//#define  huart4_value
void Serial_SendByte_huart1(uint8_t Byte)
{
	HAL_UART_Transmit(&huart1, &Byte, 1, 50);
}
#ifdef huart2_value
void Serial_SendByte_huart2(uint8_t Byte)
{
	HAL_UART_Transmit(&huart2, &Byte, 1, 50);
}
#else
void Serial_SendByte_huart2(uint8_t Byte)
{
}
#endif
#ifdef huart3_value
void Serial_SendByte_huart3(uint8_t Byte)
{
	HAL_UART_Transmit(&huart3, &Byte, 1, 50);
}
#else
void Serial_SendByte_huart3(uint8_t Byte)
{
}
#endif
#ifdef huart4_value
void Serial_SendByte_huart4(uint8_t Byte)
{
	HAL_UART_Transmit(&huart4, &Byte, 1, 50);
}
#else
void Serial_SendByte_huart4(uint8_t Byte)
{
}
#endif
void Serial_SendArray_huart1(uint8_t *Array, uint16_t Length)
{
	uint16_t i;
	for (i = 0; i < Length; i ++)
	{
		Serial_SendByte_huart1(Array[i]);
	}
}

void Serial_SendString_huart1(char *String)
{
	uint8_t i;
	for (i = 0; String[i] != '\0'; i ++)
	{
		Serial_SendByte_huart1(String[i]);
	}
}

void Serial_SendString_huart2(char *String)
{
	uint8_t i;
	for (i = 0; String[i] != '\0'; i ++)
	{
		Serial_SendByte_huart2(String[i]);
	}
}
void Serial_SendString_huart3(char *String)
{
	uint8_t i;
	for (i = 0; String[i] != '\0'; i ++)
	{
		Serial_SendByte_huart3(String[i]);
	}
}
void Serial_SendString_huart4(char *String)
{
	uint8_t i;
	for (i = 0; String[i] != '\0'; i ++)
	{
		Serial_SendByte_huart4(String[i]);
	}
}

uint32_t Serial_Pow(uint32_t X, uint32_t Y)
{
	uint32_t Result = 1;
	while (Y --)
	{
		Result *= X;
	}
	return Result;
}

void Serial_SendNumber_huart1(uint32_t Number, uint8_t Length)
{
	uint8_t i;
	for (i = 0; i < Length; i ++)
	{
		Serial_SendByte_huart1(Number / Serial_Pow(10, Length - i - 1) % 10 + '0');
	}
}

int fputc(int ch, FILE *f)
{
	HAL_UART_Transmit(&huart1, (uint8_t *)&ch, 1, 0xffff);
	return ch;
}

void Serial_Printf_huart1(char *format, ...)
{
	char String[100];
	va_list arg;
	va_start(arg, format);
	vsprintf(String, format, arg);
	va_end(arg);
	Serial_SendString_huart1(String);
}

void Serial_Printf_huart2(char *format, ...)
{
	char String[100];
	va_list arg;
	va_start(arg, format);
	vsprintf(String, format, arg);
	va_end(arg);
	Serial_SendString_huart2(String);
}
void Serial_Printf_huart4(char *format, ...)
{
	char String[100];
	va_list arg;
	va_start(arg, format);
	vsprintf(String, format, arg);
	va_end(arg);
	Serial_SendString_huart4(String);
}

void Serial_Printf_huart3(const char *format, ...)
{
    static char buffer[512]; // 静态缓冲区，避免栈溢出
    va_list args;
    va_start(args, format);
    
    // 安全格式化，检查长度
    int len = vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    if (len < 0) {
        // 格式化错误处理（如发送错误标识）
        Serial_SendString_huart3("[FORMAT ERROR]");
        return;
    } else if (len >= (int)sizeof(buffer)) {
        // 可选：标记数据被截断
        buffer[sizeof(buffer) - 1] = '\0';
        Serial_SendString_huart3("[TRUNCATED]");
    }

    // 发送有效数据
    Serial_SendString_huart3(buffer);

} 
//memcpy(str, bytes, len); // Copy byte array to string  复制
void Serial_BUF_Clear(char* str,uint32_t len)   //缓冲区清零
{
	
	memset(str, 0, len + 1); // 初始化为0
//	printf("byte array converted to string is: %s\n", str);
}


//使用模版：
//  __HAL_UART_ENABLE_IT(&huart1,UART_IT_IDLE);//打开串口空闲中断 
//	HAL_UART_Receive_DMA(&huart1, Uart1.RxBuf, RX_MAXLEN); //串口DMA接收数据
void UART_IDLECallBack(UART_HandleTypeDef *huart)   
{
	//串口空闲中断
  /*uart1 idle processing function*/
    if(huart == &huart1)
    {
      if((__HAL_UART_GET_FLAG(huart,UART_FLAG_IDLE) != RESET))  
      {
        __HAL_UART_CLEAR_IDLEFLAG(&huart1);//清除标志位
        /*your own code*/
        HAL_UART_DMAStop(&huart1);//停止DMA
        Uart1.RxLen = RX_MAXLEN - __HAL_DMA_GET_COUNTER(&hdma_usart1_rx);// 获取DMA中传输的数据个数
        Uart1.RxFlag = 1;
        HAL_UART_Receive_DMA(&huart1,Uart1.RxBuf,RX_MAXLEN); //kai启下次接收
      }
    }
//		if(huart == &huart2)
//    {
//      if((__HAL_UART_GET_FLAG(huart,UART_FLAG_IDLE) != RESET))  
//      {
//        __HAL_UART_CLEAR_IDLEFLAG(&huart2);//清除标志位
//        /*your own code*/
//        HAL_UART_DMAStop(&huart2);//停止DMA
//        Uart2.RxLen = RX_MAXLEN - __HAL_DMA_GET_COUNTER(&hdma_usart2_rx);// 获取DMA中传输的数据个数
//        Uart2.RxFlag = 1;
//        HAL_UART_Receive_DMA(&huart2,Uart2.RxBuf,RX_MAXLEN); //kai启下次接收
//      }
//    }
//		if(huart == &huart3)
//    {
//      if((__HAL_UART_GET_FLAG(huart,UART_FLAG_IDLE) != RESET))  
//      {
//        __HAL_UART_CLEAR_IDLEFLAG(&huart3);//清除标志位
//        /*your own code*/
//        HAL_UART_DMAStop(&huart3);//停止DMA
//        Uart3.RxLen = RX_MAXLEN - __HAL_DMA_GET_COUNTER(&hdma_usart3_rx);// 获取DMA中传输的数据个数
//        Uart3.RxFlag = 1;
//        HAL_UART_Receive_DMA(&huart3,Uart3.RxBuf,RX_MAXLEN); //kai启下次接收
//      }
//    }
}

//冒泡排序
void bubble_sort_float(float arr[], int len) {
        int i, j;
				float temp;
        for (i = 0; i < len - 1; i++)
                for (j = 0; j < len - 1 - i; j++)
                        if (arr[j] > arr[j + 1]) {
                                temp = arr[j];
                                arr[j] = arr[j + 1];
                                arr[j + 1] = temp;
                        }
}
//冒泡排序
void bubble_sort(int arr[], int len) {
        int i, j, temp;
        for (i = 0; i < len - 1; i++)
                for (j = 0; j < len - 1 - i; j++)
                        if (arr[j] > arr[j + 1]) {
                                temp = arr[j];
                                arr[j] = arr[j + 1];
                                arr[j + 1] = temp;
                        }
}

//使用模板
//	if(Uart1.RxFlag == 1)//接收完数据 串口不定长接受数据
//		{
//			char str[50];
//			Uart1.RxFlag=0; 
//			Serial_Printf_huart1("%s\r\n",Uart1.RxBuf);
//			sprintf(str,"%s",Uart1.RxBuf);
//			strtok_Serial(str,":");  //此处第一次参数必须传递一个数字，因为指针字符串常量只能读
//			char delimiters[2]="-";
//			char *token = strtok(str, delimiters);
//			while (token != NULL) {
//					user_main_printf("%s",token);
//					Serial_Printf_huart1("%s\r\n",token);
//					
//					if(strcmp(token,str)==0)   //比较判断重点
//					{
//						flag_Rene=1;
//					}
//					else if(flag_Rene==1)
//					{
//						flag_Rene=0;
//						sprintf(str,"%s",token);  
//						sscanf(str,"%d",&mima);   //sscanf 格式转换重点
//						Serial_Printf_huart1("OK\r\n");
//					}
//					token = strtok(NULL, delimiters); // 注意传递NULL来获取下一个子串
//					}
//		}
		
//if(Uart3.RxFlag == 1)//接收完数据
//	{
//			if((char)Uart3.RxBuf[0]=='A')    //报头  
//			{
//				for(i=1;(char)Uart3.RxBuf[i]!='F';i++) //报尾
//				{
//					num=Uart3.RxBuf[i]-'0'+num;       //字符型转整形
//					if(i==Uart3.RxLen-2)
//					{}
//					else
//						num*=10;
//				}
//				speed=(float)num;   //速度赋值
//			}
//	 Uart3.RxFlag=0; 
//	}
