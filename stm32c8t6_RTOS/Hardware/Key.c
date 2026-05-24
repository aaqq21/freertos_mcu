#include "stm32f10x.h"                  // Device header
#include "stm32f10x.h"
#include "Delay.h"
#include "OLED.h"
#include "FreeRTOS.h"
#include "task.h"

void Key_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
	
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1 | GPIO_Pin_11;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOB, &GPIO_InitStructure);
}

uint8_t Key_GetNum(void)
{
	uint8_t KeyNum = 0;
	if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_1) == 0)
	{
		vTaskDelay(pdMS_TO_TICKS(20));  // Debounce delay (yields CPU)
		while (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_1) == 0)
		{
			vTaskDelay(pdMS_TO_TICKS(1));
		}
		vTaskDelay(pdMS_TO_TICKS(20));  // Debounce delay (yields CPU)
		KeyNum = 1;
	}
	if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_11) == 0)
	{
		vTaskDelay(pdMS_TO_TICKS(20));  // Debounce delay (yields CPU)
		while (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_11) == 0)
		{
			vTaskDelay(pdMS_TO_TICKS(1));
		}
		vTaskDelay(pdMS_TO_TICKS(20));  // Debounce delay (yields CPU)
		KeyNum = 2;
	}
	
	return KeyNum;
}
