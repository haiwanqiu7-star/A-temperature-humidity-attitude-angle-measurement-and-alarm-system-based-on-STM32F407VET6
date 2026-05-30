#ifndef TEST_H
#define TEST_H

#include "main.h"
#include "usart.h"
#include "bme280.h"

void send(void);
void read(void);
void UART_PrintText(const char *text);
void BME280_UART_PrintData(const BME280_Data_t *data);
void MPU6050_UART_PrintData(float pitch, float roll, float yaw);
// 你的函数声明写这里

#endif
