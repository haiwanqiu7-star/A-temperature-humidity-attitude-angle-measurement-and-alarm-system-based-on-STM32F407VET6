/* STM32F407 HAL 串口发送示例
 * 注意：需要包含 stdio.h 和 string.h
 */

#include "usart.h"
#include <stdio.h>
#include <string.h>

void PC_SendSensorData(float temp, float hum, float pitch, float roll, float yaw, unsigned char alarm)
{
    char msg[128];

    snprintf(msg, sizeof(msg),
             "TEMP=%.2f,HUM=%.2f,PITCH=%.2f,ROLL=%.2f,YAW=%.2f,ALARM=%u\r\n",
             temp,
             hum,
             pitch,
             roll,
             yaw,
             (unsigned int)alarm);

    HAL_UART_Transmit(&huart1, (uint8_t *)msg, strlen(msg), 100);
}

/* 示例：
while (1)
{
    PC_SendSensorData(temp, hum, pitch, roll, yaw, alarm_flag);
    HAL_Delay(200);
}
*/
