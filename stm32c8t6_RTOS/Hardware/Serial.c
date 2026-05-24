#include "stm32f10x.h"                  // Device header
#include <stdio.h>
#include <stdarg.h>
#include "main.h"
uint8_t Serial_RxData;
uint8_t Serial_RxFlag;
uint8_t Serial_TxError;


#define SERIAL_LINE_MAX 64

static char Serial_LineBufA[SERIAL_LINE_MAX];
static char Serial_LineBufB[SERIAL_LINE_MAX];
static volatile uint16_t Serial_LineLen = 0;

static volatile char *Serial_LineWrite = Serial_LineBufA;
static volatile char *Serial_LineReady = 0;   // 指向“已完成的一行”
static volatile uint8_t Serial_LineReadyFlag = 0;



void Serial_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
	
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStructure);
	
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStructure);
	
	USART_InitTypeDef USART_InitStructure;
	USART_InitStructure.USART_BaudRate = 9600;
	USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
	USART_InitStructure.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
	USART_InitStructure.USART_Parity = USART_Parity_No;
	USART_InitStructure.USART_StopBits = USART_StopBits_1;
	USART_InitStructure.USART_WordLength = USART_WordLength_8b;
	USART_Init(USART1, &USART_InitStructure);
	
	USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
	
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
	
	NVIC_InitTypeDef NVIC_InitStructure;
	NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
	NVIC_Init(&NVIC_InitStructure);
	
	USART_Cmd(USART1, ENABLE);
}

void Serial_SendByte(uint8_t Byte)
{
	uint32_t timeout;
	USART_SendData(USART1, Byte);
	timeout = 0;
	while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
	{
		timeout++;
		if (timeout > 2000000)
		{
			Serial_TxError = 1;
			break;
		}
	}
}

void Serial_SendArray(uint8_t *Array, uint16_t Length)
{
	uint16_t i;
	for (i = 0; i < Length; i ++)
	{
		Serial_SendByte(Array[i]);
	}
}

void Serial_SendString(char *String)
{
	uint8_t i;
	for (i = 0; String[i] != '\0'; i ++)
	{
		Serial_SendByte(String[i]);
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

void Serial_SendNumber(uint32_t Number, uint8_t Length)
{
	uint8_t i;
	for (i = 0; i < Length; i ++)
	{
		Serial_SendByte(Number / Serial_Pow(10, Length - i - 1) % 10 + '0');
	}
}

int fputc(int ch, FILE *f)
{
	Serial_SendByte(ch);
	return ch;
}

void Serial_Printf(char *format, ...)
{
	char String[100];
	va_list arg;
	va_start(arg, format);
	vsprintf(String, format, arg);
	va_end(arg);
	Serial_SendString(String);
}

uint8_t Serial_GetRxFlag(void)
{
	if (Serial_RxFlag == 1)
	{
		Serial_RxFlag = 0;
		return 1;
	}
	return 0;
}

uint8_t Serial_GetRxData(void)
{
	return Serial_RxData;
}



uint8_t Serial_GetLine(char *out, uint16_t outMax)//取字符串
{
    uint16_t i;
    if (Serial_LineReadyFlag == 0 || Serial_LineReady == 0)
    {
        return 0;
    }

    // 拷贝到 out
    for (i = 0; i < (outMax - 1) && ((char*)Serial_LineReady)[i] != '\0'; i++)
    {
        out[i] = ((char*)Serial_LineReady)[i];
    }
    out[i] = '\0';

    // 标记已取走
    Serial_LineReadyFlag = 0;
    Serial_LineReady = 0;
    return 1;
}




void USART1_IRQHandler(void)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    if (USART_GetITStatus(USART1, USART_IT_RXNE) == SET)
    {
        char ch = (char)USART_ReceiveData(USART1);

        // 如果上一行还没被任务取走，就丢弃新数据（初学者最安全的策略）
        if (Serial_LineReadyFlag == 0)
        {
            if (ch == '\r')
            {
                // 忽略 \r，等 \n
            }
            else if (ch == '\n')
            {
                // 行结束：补 '\0'
                if (Serial_LineLen < (SERIAL_LINE_MAX - 1))
                {
                    Serial_LineWrite[Serial_LineLen] = '\0';
                }
                else
                {
                    Serial_LineWrite[SERIAL_LINE_MAX - 1] = '\0';
                }

                // 标记“有一行可读”
                Serial_LineReady = Serial_LineWrite;
                Serial_LineReadyFlag = 1;

                // 切换写缓冲（A<->B）
                if (Serial_LineWrite == Serial_LineBufA)
                {
                    Serial_LineWrite = Serial_LineBufB;
                }
                else
                {
                    Serial_LineWrite = Serial_LineBufA;
                }
                Serial_LineLen = 0;

                // 通知任务（你现在用的就是 B_Semaphore）
                if (B_Semaphore != NULL)
                {
                    xSemaphoreGiveFromISR(B_Semaphore, &xHigherPriorityTaskWoken);
                }
            }
            else
            {
                // 普通字符：存入当前行缓冲
                if (Serial_LineLen < (SERIAL_LINE_MAX - 1))
                {
                    Serial_LineWrite[Serial_LineLen++] = ch;
                }
                else
                {
                    // 超长策略：直接截断并等待换行
                    // 也可以选择溢出就清空重新来，看你需求
                }
            }
        }

        USART_ClearITPendingBit(USART1, USART_IT_RXNE);
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}
