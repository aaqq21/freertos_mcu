#include "main.h"


/*
 * 任务/同步对象总览：
 * 1) Task2/Task3：周期性刷新 OLED，并周期性通过串口打印任务标识。
 * 2) key_Task：扫描按键；按键切换挂起/恢复 Task2；同时 Give 信号量唤醒 vSemaphore_Task。
 * 3) Semaphore_Task(vSemaphore_Task)：等待“收到一行字符串”的事件，然后把该行回发到串口。
 *
 * 同步对象：
 * - OLED_Mutex：保护 OLED（软件 I2C）访问，避免多个任务同时写 OLED 产生乱码。
 * - usart_Mutex：保护串口发送，避免多个任务同时发送导致输出交叉。
 * - B_Semaphore：二值信号量，作为“事件通知”。
 *   在本工程里它可能在两种情况下被 Give：
 *   (1) 按键任务按下时 Give；(2) 串口 RX 中断接收到一行（Serial_GetLine 就绪）时 Give。
 */


TaskHandle_t Semaphore_Task;         // vSemaphore_Task 任务句柄
TaskHandle_t Task2;                  // Task2 任务句柄
TaskHandle_t Task3;                  // Task3 任务句柄
TaskHandle_t key_Task;               // 按键任务句柄


SemaphoreHandle_t OLED_Mutex;        // OLED 互斥锁
SemaphoreHandle_t usart_Mutex;       // 串口互斥锁


SemaphoreHandle_t B_Semaphore;       // 二值信号量句柄


volatile int num1, num2;

void vSemaphore_Task(void *pvParameters) // 回发任务：等待“收到一行”事件，然后回发
{
    char line[64]; // 行缓冲区


    while (1)
    {
        /* 等待事件：B_Semaphore 被 Give 时，说明“有事情需要处理”。
         * 在本工程里主要用于：串口收到一行字符串后唤醒本任务进行回发。
         */
        xSemaphoreTake(B_Semaphore, portMAX_DELAY);


        /* Serial_GetLine(): 从 Serial.c 的“行缓冲”里取出一整行（以 '\n' 结束）。
         * - 成功返回 1，line 是以 '\0' 结尾的 C 字符串
         * - 失败返回 0，表示当前没有完整的一行
         */
        if (Serial_GetLine(line, sizeof(line)))
        {
					if (xSemaphoreTake(usart_Mutex, pdMS_TO_TICKS(200)) == pdTRUE)
					{
							/* 串口互斥锁：保证多个任务的串口输出不会交叉。 */
							Serial_SendString("回发:");
							Serial_SendString(line);                                                                                                                                                                                    // send UART
							Serial_SendString("\r\n");                                                                                                                                                                                    // send UART
							xSemaphoreGive(usart_Mutex);                                                                                                                                                                                    // return UART mutex
					}
        }
    }
}

void vTask2(void *pvParameters) // task2: OLED 更新 + 串口打印
{
    while (1)
    {
        /* 周期性串口打印（演示串口互斥锁的使用）。 */
			if (xSemaphoreTake(usart_Mutex, pdMS_TO_TICKS(200)) == pdTRUE)
        {
            Serial_SendString("task2\r\n");
            xSemaphoreGive(usart_Mutex);
        }
        /* OLED 互斥锁：使 OLED（软件 I2C）访问成为互斥的。 */
        xSemaphoreTake(OLED_Mutex, portMAX_DELAY);
        OLED_ShowNum(1, 1, num1, 2);
        xSemaphoreGive(OLED_Mutex);
        vTaskDelay(pdMS_TO_TICKS(1000));
        num1++;
    }
}

void vTask3(void *pvParameters)
{
    while (1)
    {
        if (xSemaphoreTake(usart_Mutex, pdMS_TO_TICKS(200)) == pdTRUE)
        {
            Serial_SendString("task3\n\r");
            xSemaphoreGive(usart_Mutex);
        }
        xSemaphoreTake(OLED_Mutex, portMAX_DELAY);
        OLED_ShowNum(2, 1, num2, 2);
        xSemaphoreGive(OLED_Mutex);
				
        vTaskDelay(pdMS_TO_TICKS(1000));  
        num2++;
    }
}

void vkey_Task(void *pvParameters) // 按键扫描任务
{
    uint8_t key;        // 按键编号
    uint8_t keynum = 0; // 按键次数（用于切换挂起/恢复）
    while (1)
    {
        key=Key_GetNum();
        if(key == 1)
        {
            /* Give 一次信号量，用来唤醒 vSemaphore_Task。
             * 你也可以改成：只在“串口收到一行”时 Give；按键不 Give。
             */
            if(B_Semaphore!=NULL)
            {
                xSemaphoreGive(B_Semaphore);
            }
            keynum++;
            switch (keynum)
            {
                case 1:
                    vTaskSuspend(Task2);
                    xSemaphoreTake(OLED_Mutex, portMAX_DELAY);
                    OLED_ShowString(1, 5, "Suspend");
                    xSemaphoreGive(OLED_Mutex);
                    break;
                case 2:
					vTaskResume(Task2);
                    xSemaphoreTake(OLED_Mutex, portMAX_DELAY);
                    OLED_ShowString(1, 5, "Resume");
                    xSemaphoreGive(OLED_Mutex);
                    keynum = 0;
                    break;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void vTask1(void *pvParameters)
{
   
    
    xTaskCreate(vTask2, "Task2", 512, NULL, 2, &Task2);												//创建任务
    
    xTaskCreate(vTask3, "Task3", 512, NULL, 2, &Task3);
   
    
    xTaskCreate(vkey_Task, "key_task", 512, NULL, 4, &key_Task);
    
    
    xTaskCreate(vSemaphore_Task, "Semaphore_Task", 512, NULL, 3, &Semaphore_Task);
    if(B_Semaphore == NULL)																										//二值化信号量创建失败就串口发送
    {
        xSemaphoreTake(usart_Mutex, portMAX_DELAY);
        Serial_SendString("B_Semaphore NULL\r\n");
        xSemaphoreGive(usart_Mutex);
        vTaskSuspend(NULL);
    }
    
    vTaskDelete(NULL);   																											//解放任务创建
}

int main(void)
{	
     
    OLED_Init();
    Key_Init();
    Serial_Init();
    OLED_Mutex = xSemaphoreCreateMutex();																			//创建 OLED 互斥锁：保证多个任务写 OLED 不会互相打断
    
    usart_Mutex = xSemaphoreCreateMutex();
    B_Semaphore = xSemaphoreCreateBinary();																		//创建二值信号量：用于“事件通知”（收到一行串口/按键事件）
    
    
    xTaskCreate(vTask1, "Task1", 512, NULL, 1, NULL);													//创建任务1
    
     
    vTaskStartScheduler();																										//开启任务调度器
    
     
    OLED_ShowString(4, 1, "Scheduler Fail");
    while(1)
    {
    }
}

 
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
     
    OLED_Clear();
    OLED_ShowString(1, 1, "STACK OVERFLOW!");
    OLED_ShowString(2, 1, "Task:");
    OLED_ShowString(3, 1, (char*)pcTaskName);
    OLED_ShowString(4, 1, "System Halted");
    
    while(1)
    {
         
        Delay_ms(1000);
    }
}