#ifndef TEST_H
#define TEST_H

#include "main.h"
#include "usart.h"
#include "bme280.h"

/* USART2 DMA receive buffer length.
 * ESP32 sends short TCP commands such as "SET_TEMP=26\r\n", so 128 bytes is
 * enough for one command frame and leaves margin for status strings.
 */
#define ESP32_DMA_RX_BUF_LEN 128

/* esp32_rx_byte is kept for the old one-byte interrupt receive path.
 * The current USART2 receive path uses esp32_dma_rx_buf with DMA + IDLE.
 */
extern uint8_t esp32_rx_byte;

/* DMA writes USART2 RX data directly into this memory buffer.
 * HAL_UARTEx_RxEventCallback() copies valid bytes from here to the FreeRTOS
 * command queue when an IDLE event marks the end of one received frame.
 */
extern uint8_t esp32_dma_rx_buf[ESP32_DMA_RX_BUF_LEN];

extern volatile uint16_t esp32_rx_index;
extern volatile uint8_t esp32_rx_ready;

void send(void);
void read(void);
void UART_PrintText(const char *text);
void BME280_UART_PrintData(const BME280_Data_t *data);
void MPU6050_UART_PrintData(float pitch, float roll, float yaw);

// 你的函数声明写这里

#endif
