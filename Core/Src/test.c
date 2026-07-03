#include "test.h"
#include "Freertos_demo.h"
#include <stdio.h>
#include <string.h>

uint8_t esp32_rx_byte;

/* USART2 DMA receive buffer.
 * After HAL_UARTEx_ReceiveToIdle_DMA() is started, the DMA controller moves
 * bytes from USART2->DR into this buffer without CPU copying each byte.
 */
uint8_t esp32_dma_rx_buf[ESP32_DMA_RX_BUF_LEN];

volatile uint16_t esp32_rx_index = 0U;
volatile uint8_t esp32_rx_ready = 0U;

char b[100];
void send(void)
{
    HAL_UART_Transmit(&huart1, (uint8_t*)"Hello World!", 12, 1000);
    HAL_Delay(1000);
}

void UART_PrintText(const char *text)
{
    uint16_t len = 0;

    if (text == NULL)
    {
        return;
    }

    while (text[len] != '\0')
    {
        len++;
    }

    HAL_UART_Transmit(&huart1, (uint8_t *)text, len, 1000);
}

void read(void)
{   
    HAL_UART_Receive_IT(&huart1, (uint8_t*)b, 12);
}

void BME280_UART_PrintData(const BME280_Data_t *data)
{
    char msg[96];
    int len;
    int32_t temp;
    char temp_sign = '+';

    if (data == NULL)
    {
        return;
    }

    temp = data->temperature;
    if (temp < 0)
    {
        temp_sign = '-';
        temp = -temp;
    }

    len = snprintf(msg,
                   sizeof(msg),
                    "BME T:%c%ld.%02ld C H:%lu.%02lu %% P:%lu.%02lu hPa\r\n",
                   temp_sign,
                   (long)(temp / 100),
                   (long)(temp % 100),
                   (unsigned long)(data->humidity / 100U),
                   (unsigned long)(data->humidity % 100U),
                   (unsigned long)(data->pressure / 100U),
                   (unsigned long)(data->pressure % 100U));

    if (len > 0)
    {
        if (len >= (int)sizeof(msg))
        {
            len = sizeof(msg) - 1;
        }
        HAL_UART_Transmit(&huart1, (uint8_t *)msg, (uint16_t)len, 100);
    }
}

static int32_t UART_FloatToCenti(float value)
{
    if (value >= 0.0f)
    {
        return (int32_t)(value * 100.0f + 0.5f);
    }

    return (int32_t)(value * 100.0f - 0.5f);
}

void MPU6050_UART_PrintData(float pitch, float roll, float yaw)
{
    char msg[96];
    int len;
    int32_t pitch_centi;
    int32_t roll_centi;
    int32_t yaw_centi;
    char pitch_sign = '+';
    char roll_sign = '+';
    char yaw_sign = '+';

    pitch_centi = UART_FloatToCenti(pitch);
    roll_centi = UART_FloatToCenti(roll);
    yaw_centi = UART_FloatToCenti(yaw);

    if (pitch_centi < 0)
    {
        pitch_sign = '-';
        pitch_centi = -pitch_centi;
    }

    if (roll_centi < 0)
    {
        roll_sign = '-';
        roll_centi = -roll_centi;
    }

    if (yaw_centi < 0)
    {
        yaw_sign = '-';
        yaw_centi = -yaw_centi;
    }

    len = snprintf(msg,
                   sizeof(msg),
                   "MPU Pitch:%c%ld.%02ld Roll:%c%ld.%02ld Yaw:%c%ld.%02ld\r\n",
                   pitch_sign,
                   (long)(pitch_centi / 100),
                   (long)(pitch_centi % 100),
                   roll_sign,
                   (long)(roll_centi / 100),
                   (long)(roll_centi % 100),
                   yaw_sign,
                   (long)(yaw_centi / 100),
                   (long)(yaw_centi % 100));

    if (len > 0)
    {
        if (len >= (int)sizeof(msg))
        {
            len = sizeof(msg) - 1;
        }
        HAL_UART_Transmit(&huart1, (uint8_t *)msg, (uint16_t)len, 100);
    }
}

// void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
// {
//     if(huart->Instance == USART2)
//     {
//         if((esp32_rx_byte == '\n') || (esp32_rx_byte == '\r'))
//         {
//             if(esp32_rx_index > 0)
//             {
//                 Esp32CmdMsg_t cmd_msg;
//                 BaseType_t higher_priority_task_woken = pdFALSE;

//                 esp32_rx_buf[esp32_rx_index] = '\0';

//                 memset(&cmd_msg, 0, sizeof(cmd_msg));
//                 strncpy(cmd_msg.text, esp32_rx_buf, ESP32_CMD_LEN - 1U);

//                 /* USART2 中断里只做轻量工作：收满一条命令后放入队列。
//                  * 真正的字符串解析放到 task9 里做，避免中断执行时间过长。
//                  */
//                 if(esp32_cmd_queue_handle != NULL)
//                 {
//                     (void)xQueueSendFromISR(esp32_cmd_queue_handle,
//                                             &cmd_msg,
//                                             &higher_priority_task_woken);
//                     portYIELD_FROM_ISR(higher_priority_task_woken);
//                 }

//                 esp32_rx_index = 0;
//             }
//         }
//         else
//         {
//             if(esp32_rx_index < (ESP32_RX_BUF_LEN - 1U))
//             {
//                 esp32_rx_buf[esp32_rx_index++] = (char)esp32_rx_byte;
//             }
//             else
//             {
//                 esp32_rx_index = 0;
//             }
//         }

//        HAL_UARTEx_ReceiveToIdle_DMA(&huart2,
//                                     esp32_dma_rx_buf,
//                                     ESP32_DMA_RX_BUF_LEN);

//     }
//     else if(huart->Instance == USART1)
//     {
//         HAL_UART_Transmit(&huart1, (uint8_t*)b, 12, 1000);
//         HAL_UART_Receive_IT(&huart1, (uint8_t*)b, 12);
//     }
// }
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart,uint16_t Size)
{
    if(huart->Instance==USART2)
    {
        Esp32CmdMsg_t cmd_msg;
        BaseType_t higher_priority_task_woken=pdFALSE;

        /* This callback is called by the HAL when USART2 ReceiveToIdle DMA
         * gets an event. For the ESP32 command path, the useful event is IDLE:
         * RX line has been silent long enough, so the bytes currently in
         * esp32_dma_rx_buf are treated as one command frame.
         */
        memset(&cmd_msg,0,sizeof(cmd_msg));

        /* Size is the number of bytes received by DMA before the event.
         * Esp32CmdMsg_t has a fixed text buffer, so clamp Size and keep one
         * byte for the string terminator '\0'.
         */
        if(Size>=ESP32_CMD_LEN)
        {
            Size=ESP32_CMD_LEN-1U;
        }

        /* Copy the DMA bytes into a queue message.
         * DMA data is raw bytes and does not automatically end with '\0',
         * so the terminator is added manually before task9 parses it.
         */
        memcpy(cmd_msg.text,esp32_dma_rx_buf,Size);
        cmd_msg.text[Size]='\0';

        /* The callback runs in interrupt context, so normal xQueueSend()
         * cannot be used here. xQueueSendFromISR() is the FreeRTOS-safe API
         * for sending a complete ESP32 command to task9.
         */
        if(esp32_cmd_queue_handle!=NULL)
        {
            xQueueSendFromISR(esp32_cmd_queue_handle,
                              &cmd_msg,
                              &higher_priority_task_woken);

            /* If sending to the queue wakes a higher-priority task, request
             * a context switch after the interrupt exits.
             */
            portYIELD_FROM_ISR(higher_priority_task_woken);
        }

        /* Clear old bytes for easier debugging. This is not required by DMA,
         * because Size tells us how many bytes are valid, but it makes memory
         * inspection less confusing.
         */
        memset(esp32_dma_rx_buf,0,ESP32_DMA_RX_BUF_LEN);

        /* ReceiveToIdle DMA in normal mode stops after an event.
         * Restart it here so USART2 can receive the next ESP32/TCP command.
         */
        HAL_UARTEx_ReceiveToIdle_DMA(&huart2,
                                     esp32_dma_rx_buf,
                                     ESP32_DMA_RX_BUF_LEN);

        /* Disable half-transfer interrupt.
         * We only want complete command frames marked by IDLE, not callbacks
         * when DMA has received half of the buffer.
         */
        __HAL_DMA_DISABLE_IT(huart2.hdmarx,DMA_IT_HT);
    }
}
