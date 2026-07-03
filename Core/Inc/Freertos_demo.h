#ifndef __FREERTOS_DEMO_H
#define __FREERTOS_DEMO_H

#include <stdint.h>
#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"

#define UART_QUEUE_LEN 8
#define UART_MSG_MAX_LEN 96

#define SD_QUEUE_LEN 8
#define SD_MSG_MAX_DATA_LEN 512

#define ESP32_CMD_LEN   64
#define ESP32_CMD_QUEUE_LEN 4

typedef struct
{
    char text[ESP32_CMD_LEN];
}Esp32CmdMsg_t;
extern QueueHandle_t esp32_cmd_queue_handle;

typedef struct
{
    char text[UART_MSG_MAX_LEN];
} UartMsg_t;

typedef struct
{
    uint8_t text[SD_MSG_MAX_DATA_LEN];
} SD_Msg_t;

typedef struct
{
    /*BME280数据*/
    float temperature;
    float humidity;
    float pressure;

    /*MPU6050数据*/
    float pitch;
    float roll;
    float yaw;

    /*传感器状态*/
    uint8_t bme_ok;
    uint8_t mpu_ok;

    /*报警状态*/
    uint8_t alarm_level;

    /*当前OLED页面*/
    uint8_t oled_page;
}SystemData_t;


typedef struct
{
    float temp_high_limit;
    float temp_low_limit;
    float humidity_high_limit;
    float humidity_low_limit;
    uint8_t eco_mode_mode;
    uint8_t log_enabled;
    uint8_t upload_enabled;
}Systemconfig_t;




extern volatile uint8_t g_freertos_started;
extern QueueHandle_t uart_queue_handle;
extern QueueHandle_t SD_queue_handle;
extern SemaphoreHandle_t esp32_uart_mutex;
extern Systemconfig_t g_system_config;

void freertos_start(void);

#endif
