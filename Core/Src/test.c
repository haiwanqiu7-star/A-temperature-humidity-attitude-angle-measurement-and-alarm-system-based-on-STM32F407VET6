#include "test.h"
#include <stdio.h>

//hello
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
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if(huart->Instance == USART1)
    {
        HAL_UART_Transmit(&huart1, (uint8_t*)b, 12, 1000);
        HAL_UART_Receive_IT(&huart1, (uint8_t*)b, 12);
    }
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
