/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart.c
  * @brief   This file provides code for the configuration
  *          of the USART instances.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "usart.h"

/* USER CODE BEGIN 0 */
#include "stdarg.h"
#include "stdio.h"
#include "string.h"
#include "Freertos_demo.h"
/*  freertos相关的头文件，必须的*/
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
/* USER CODE END 0 */

UART_HandleTypeDef huart1;

/* USART1 init function */

void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

void HAL_UART_MspInit(UART_HandleTypeDef* uartHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  if(uartHandle->Instance==USART1)
  {
  /* USER CODE BEGIN USART1_MspInit 0 */

  /* USER CODE END USART1_MspInit 0 */
    /* USART1 clock enable */
    __HAL_RCC_USART1_CLK_ENABLE();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    /**USART1 GPIO Configuration
    PA9     ------> USART1_TX
    PA10     ------> USART1_RX
    */
    GPIO_InitStruct.Pin = GPIO_PIN_9|GPIO_PIN_10;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* USART1 interrupt Init */
    HAL_NVIC_SetPriority(USART1_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(USART1_IRQn);
  /* USER CODE BEGIN USART1_MspInit 1 */

  /* USER CODE END USART1_MspInit 1 */
  }
}

void HAL_UART_MspDeInit(UART_HandleTypeDef* uartHandle)
{

  if(uartHandle->Instance==USART1)
  {
  /* USER CODE BEGIN USART1_MspDeInit 0 */

  /* USER CODE END USART1_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_USART1_CLK_DISABLE();

    /**USART1 GPIO Configuration
    PA9     ------> USART1_TX
    PA10     ------> USART1_RX
    */
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_9|GPIO_PIN_10);

    /* USART1 interrupt Deinit */
    HAL_NVIC_DisableIRQ(USART1_IRQn);
  /* USER CODE BEGIN USART1_MspDeInit 1 */

  /* USER CODE END USART1_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */
void UART_Log(const char*fmt, ...)
{
    /* UartMsg_t 是放进串口队列的数据类型，里面只有一个 text 字符数组。
     * 这里先在当前任务栈上创建一个临时消息，后面再把它拷贝进队列。
     */
    UartMsg_t msg;
    va_list args;
    int len;

    /* fmt 是格式字符串，例如 "T:%d\r\n"。
     * 如果传进来的是空指针，vsnprintf 会出错，所以直接返回。
     */
    if(fmt == NULL)
    {
        return;
    }

    /* uart_queue_handle 在 freertos_start() 里通过 xQueueCreate() 创建。
     * 如果队列还没创建成功，就不能往队列里发送数据。
     */
    if(uart_queue_handle==NULL)
    {
        return;
    }

    /* va_list 用来接收可变参数。
     * 例如 UART_Log("T:%d H:%d\r\n", temp, hum);
     * fmt 后面的 temp、hum 就是通过 args 取出来的。
     */
    va_start(args,fmt);
    len = vsnprintf(msg.text,sizeof(msg.text),fmt,args);
    va_end(args);

    /* vsnprintf 返回负数表示格式化失败，例如格式字符串非法。 */
    if(len < 0)
    {
        return;
    }

    /* 如果字符串太长，vsnprintf 会截断。
     * 这里强制最后一个字节为 '\0'，保证 msg.text 一定是合法字符串。
     */
    msg.text[sizeof(msg.text) - 1U] = '\0';

    /* 把格式化好的字符串发送到串口队列。
     * 最后一个参数为 0：如果队列满了就立刻返回，不阻塞当前任务。
     * 日志允许丢一条，但不应该卡住传感器读取、OLED刷新等关键任务。
     */
    xQueueSend(uart_queue_handle,&msg,0);
}
/* USER CODE END 1 */
void SD_Log(const char*fmt,...)
{
  SD_Msg_t SD_msg;
  va_list args;
  int len;
  if(fmt==NULL)
  {
    return;
  }
  if(SD_queue_handle==NULL)
  {
    return;
  }
  va_start(args,fmt);
  len=vsnprintf((char*)SD_msg.text,sizeof(SD_msg.text),fmt,args);
  va_end(args);
  if(len<0)
  {
    return;
  }
  SD_msg.text[sizeof(SD_msg.text) - 1U] = '\0';
  xQueueSend(SD_queue_handle,&SD_msg,0);
}