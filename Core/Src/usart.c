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
UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_usart2_rx;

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
/* USART2 init function */

void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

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
  else if(uartHandle->Instance==USART2)
  {
  /* USER CODE BEGIN USART2_MspInit 0 */

  /* USER CODE END USART2_MspInit 0 */
    /* USART2 clock enable */
    __HAL_RCC_USART2_CLK_ENABLE();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    /**USART2 GPIO Configuration
    PA2     ------> USART2_TX
    PA3     ------> USART2_RX
    */
    GPIO_InitStruct.Pin = GPIO_PIN_2|GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* USART2 DMA Init */
    /* USART2_RX Init */
    /* On STM32F407, USART2_RX uses DMA1 Stream5 Channel4.
     * DMA receives from the USART data register and writes into memory.
     */
    hdma_usart2_rx.Instance = DMA1_Stream5;
    hdma_usart2_rx.Init.Channel = DMA_CHANNEL_4;
    hdma_usart2_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;

    /* USART data register address must stay fixed, so PeriphInc is disabled.
     * Memory address must move forward for each received byte, so MemInc is enabled.
     */
    hdma_usart2_rx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart2_rx.Init.MemInc = DMA_MINC_ENABLE;

    /* USART receives byte data, so both peripheral and memory alignment are byte. */
    hdma_usart2_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart2_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;

    /* Normal mode stops on transfer/event completion.
     * HAL_UARTEx_RxEventCallback() restarts ReceiveToIdle DMA for the next frame.
     */
    hdma_usart2_rx.Init.Mode = DMA_NORMAL;
    hdma_usart2_rx.Init.Priority = DMA_PRIORITY_HIGH;
    hdma_usart2_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart2_rx) != HAL_OK)
    {
      Error_Handler();
    }

    /* Link this DMA handle to huart2.hdmarx.
     * HAL_UARTEx_ReceiveToIdle_DMA() uses huart2.hdmarx to start/stop RX DMA.
     */
    __HAL_LINKDMA(uartHandle,hdmarx,hdma_usart2_rx);

    /* USART2 interrupt Init */
    HAL_NVIC_SetPriority(USART2_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
  /* USER CODE BEGIN USART2_MspInit 1 */

  /* USER CODE END USART2_MspInit 1 */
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
  else if(uartHandle->Instance==USART2)
  {
  /* USER CODE BEGIN USART2_MspDeInit 0 */

  /* USER CODE END USART2_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_USART2_CLK_DISABLE();

    /**USART2 GPIO Configuration
    PA2     ------> USART2_TX
    PA3     ------> USART2_RX
    */
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_2|GPIO_PIN_3);

    /* USART2 DMA DeInit */
    HAL_DMA_DeInit(uartHandle->hdmarx);

    /* USART2 interrupt Deinit */
    HAL_NVIC_DisableIRQ(USART2_IRQn);
  /* USER CODE BEGIN USART2_MspDeInit 1 */

  /* USER CODE END USART2_MspDeInit 1 */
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

void SD_Log(const char*fmt,...)
{
    /* SD_Log() 和 UART_Log() 的思路一样：
     * 先把格式化后的字符串放进 SD_Msg_t，再发送到 SD 队列。
     * task6 会从 SD_queue_handle 中取出消息，并真正写入 SD 卡。
     */
    SD_Msg_t SD_msg;
    va_list args;
    int len;

    /* fmt 是格式化字符串，不能是 NULL。 */
    if(fmt == NULL)
    {
        return;
    }

    /* SD_queue_handle 在 freertos_start() 中创建。
     * 如果队列还没创建，就不能发送 SD 日志消息。
     */
    if(SD_queue_handle == NULL)
    {
        return;
    }

    /* 把可变参数格式化成字符串。
     * 例如 SD_Log("T=%.2f\r\n", temperature);
     */
    va_start(args,fmt);
    len = vsnprintf((char*)SD_msg.text,sizeof(SD_msg.text),fmt,args);
    va_end(args);

    /* len < 0 表示格式化失败，直接返回。 */
    if(len < 0)
    {
        return;
    }

    /* 保证字符串最后一定有 '\0'，即使内容太长被 vsnprintf 截断。 */
    SD_msg.text[sizeof(SD_msg.text) - 1U] = '\0';

    /* 发送到 SD 队列。
     * 这里等待时间为 0：队列满了就丢弃本条日志，避免传感器任务被 SD 卡写入阻塞。
     */
    xQueueSend(SD_queue_handle,&SD_msg,0);
}
void ESP32_SendText(const char *text)
{
    uint16_t len;

    if(text==NULL)
    {
        return;
    }

    len = (uint16_t)strlen(text);

    /* USART2 同时承担两类发送：
     * 1. task8 周期性上传传感器数据到 ESP32；
     * 2. task9 收到 TCP 命令后回复 ACK/ERR。
     * 用 esp32_uart_mutex 串行化发送，避免两条字符串交叉混在一起。
     */
    if(esp32_uart_mutex != NULL)
    {
        if(xSemaphoreTake(esp32_uart_mutex, pdMS_TO_TICKS(200U)) == pdTRUE)
        {
            (void)HAL_UART_Transmit(&huart2,
                                    (uint8_t *)text,
                                    len,
                                    200);
            xSemaphoreGive(esp32_uart_mutex);
        }
    }
    else
    {
        /* 兜底：如果 FreeRTOS 还没创建互斥锁，就直接发送。
         * 当前设计里 ESP32_SendText() 主要在任务中使用，正常不会走到这里。
         */
        (void)HAL_UART_Transmit(&huart2,
                                (uint8_t *)text,
                                len,
                                200);
    }
}

void ESP32_SendSetTempAck(long temp_limit_c)
{
  char ack_buf[48];
  snprintf(ack_buf,sizeof(ack_buf),
           "ACK:SET_TEMP=%ld\r\n",
           temp_limit_c);
  ESP32_SendText(ack_buf);
}
/* USER CODE END 1 */
