#include "Freertos_demo.h"
/*  freertos相关的头文件，必须的*/
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "event_groups.h"
#include "queue.h"
/*  其他的头文件*/
#include "led.h"
#include "bme280.h"
#include "oled.h"
#include "buzzer.h"
#include "usart.h"
#include "test.h"
#include "MPU6050.h"
#include "inv_mpu.h"
#include "fatfs.h"
#include "spi.h"
#include "ff.h"
#include "sd_spi.h"

#include <stdio.h>
#include <string.h>

SystemData_t g_system_data;
SemaphoreHandle_t data_mutex;/*保护系统数据的互斥锁*/

extern uint8_t mpu_ready;   
extern uint8_t bme_ready;
extern uint8_t oled_page;
BME280_Data_t bme_data;
static SemaphoreHandle_t i2c_mutex = NULL;

float mpu_pitch = 0.0f;
float mpu_roll = 0.0f;  
float mpu_yaw = 0.0f;

/*启动任务的配置*/
#define  START_TASK_STACK 128
#define  START_TASK_PRIO  1
TaskHandle_t start_task_handle;
void start_task(void *pvParameters);


/*启动任务1的配置*/
#define  TASK1_STACK 128
#define  TASK1_PRIO  2
TaskHandle_t task1_handle;
void task1(void *pvParameters);

/*启动任务2的配置*/
#define  TASK2_STACK 512
#define  TASK2_PRIO  4
TaskHandle_t task2_handle;
void task2(void *pvParameters);

/*启动任务3的配置*/
#define  TASK3_STACK 512
#define  TASK3_PRIO 5
TaskHandle_t task3_handle;
void task3(void *pvParameters);

/*启动任务4的配置*/
#define  TASK4_STACK 384
#define  TASK4_PRIO  3
TaskHandle_t task4_handle;
void task4(void *pvParameters);

/*启动任务5的配置*/
#define TASK5_STACK 256
#define TASK5_PRIO  3
TaskHandle_t task5_handle;
void task5(void *pvParameters);

/*启动任务6的配置*/
#define TASK6_STACK 512
#define TASK6_PRIO 2
#define SD_LOG_CLEAR_INTERVAL_MS 240000U
#define SD_LOG_QUEUE_WAIT_MS     1000U
TaskHandle_t task6_handle;
void task6(void *pvParameters);
/*启动任务7的配置*/
#define TASK7_STACK 128
#define TASK7_PRIO 2
TaskHandle_t task7_handle;
void task7(void *pvParameters);

static int32_t float_to_centi(float value);
// static uint32_t abs_i32_to_u32(int32_t value);
/**
 * @description: 启动FreeRTOS
 * @return {*}
 */

//互斥锁的创建(由于当多个硬件被挂在同一个I2C上会导致访问冲突，所以创建一个互斥锁来保护I2C总线的访问)
/*队列句柄*/
QueueHandle_t uart_queue_handle;
QueueHandle_t SD_queue_handle;
EventGroupHandle_t event_group_handle;/*事件标志组句柄*/
EventGroupHandle_t event_alarm_handle;/*报警事件标志组句柄*/
void freertos_start(void)
{   
    BaseType_t create_ret;
    /*创建事件标志组*/
    uart_queue_handle=xQueueCreate(UART_QUEUE_LEN,sizeof(UartMsg_t));
    SD_queue_handle=xQueueCreate(SD_QUEUE_LEN,sizeof(SD_Msg_t));
    if(uart_queue_handle==NULL)
    {
        UART_PrintText("UART QUEUE CREATE ERR\r\n");
        taskDISABLE_INTERRUPTS();
        while(1)
        {
        }
    }
    if(SD_queue_handle==NULL)
    {
        UART_PrintText("SD QUEUE CREATE ERR\r\n");
        taskDISABLE_INTERRUPTS();
        while(1)
        {
        }
    }
    
    /* 创建 I2C 互斥锁。
     * BME280、MPU6050、OLED 如果共用同一个 I2C，总线访问必须串行执行。
     */
    i2c_mutex = xSemaphoreCreateMutex();
    if (i2c_mutex == NULL)
    {
        UART_PrintText("I2C MUTEX ERR\r\n");
        LED_ON(3);
        taskDISABLE_INTERRUPTS();
        while (1)
        {
        }
    }
    event_group_handle = xEventGroupCreate();
    if(event_group_handle==NULL)
    {
        UART_PrintText("EVENT GROUP CREATE ERR\r\n");
        LED_TOGGLE(3);
        taskDISABLE_INTERRUPTS();
        while(1)
        {
        }
    }
    event_alarm_handle=xEventGroupCreate();
    if(event_alarm_handle==NULL)
    {
        UART_PrintText("EVENT ALARM GROUP CREATE ERR\r\n");
        LED_TOGGLE(3);
        taskDISABLE_INTERRUPTS();
        while(1)
        {
        }
    }
    /* 创建保护系统数据的互斥锁即保护g_system_data*/
    data_mutex = xSemaphoreCreateMutex();
    {
        if(data_mutex == NULL)
        {
            UART_PrintText("DATA MUTEX ERR\r\n");
            LED_TOGGLE(3);
            taskDISABLE_INTERRUPTS();
            while(1)
            {
            }
        }
    }
    
    /*1.创建一个启动任务*/
    create_ret = xTaskCreate( (TaskFunction_t) start_task,       /*任务函数*/
               ( char *)  "start_task",/*任务名字*/
               (configSTACK_DEPTH_TYPE) START_TASK_STACK,/*任务堆栈大小*/
               (void *)NULL,       /*传递给任务函数的参数*/
               (UBaseType_t) START_TASK_PRIO,   /*任务优先级，数值越大优先级越高*/
               (TaskHandle_t*)&start_task_handle);/*返回创建的任务句柄*/
    if (create_ret != pdPASS)
    {
        LED_ON(3);
        while (1)
        {
        }
    }
           
   /* 2.启动调度器*/

    vTaskStartScheduler();
    UART_Log("SCHED RETURN ERR\r\n");
    LED_ON(3);
    while (1)
    {
    }

}

void start_task(void *pvParameters)
{
    (void)pvParameters;
    UART_PrintText("START TASK ENTER\r\n");

    /*进入临界区代码*/
    /*保护临界区里面的代码不会被打断*/
    taskENTER_CRITICAL();

    xTaskCreate((TaskFunction_t) task1,       /*任务函数*/
               ( char *)  "task1",/*任务名字*/
               (configSTACK_DEPTH_TYPE) TASK1_STACK,/*任务堆栈大小*/
               (void *)NULL,       /*传递给任务函数的参数*/
               (UBaseType_t) TASK1_PRIO,   /*任务优先级，数值越大优先级越高*/
               (TaskHandle_t*)&task1_handle);/*返回创建的任务句柄*/
        
     xTaskCreate((TaskFunction_t) task2,       /*任务函数*/
               ( char *)  "task2",/*任务名字*/
               (configSTACK_DEPTH_TYPE) TASK2_STACK,/*任务堆栈大小*/
               (void *)NULL,       /*传递给任务函数的参数*/
               (UBaseType_t) TASK2_PRIO,   /*任务优先级，数值越大优先级越高*/
               (TaskHandle_t*)&task2_handle);/*返回创建的任务句柄*/
     xTaskCreate((TaskFunction_t) task3,       /*任务函数*/
               ( char *)  "task3",/*任务名字*/
               (configSTACK_DEPTH_TYPE) TASK3_STACK,/*任务堆栈大小*/
               (void *)NULL,       /*传递给任务函数的参数*/
               (UBaseType_t) TASK3_PRIO,   /*任务优先级，数值越大优先级越高*/
               (TaskHandle_t*)&task3_handle);/*返回创建的任务句柄*/
                             
    xTaskCreate((TaskFunction_t) task4,       /*任务函数*/
               (char*) "task4",/*任务名字*/
               (configSTACK_DEPTH_TYPE) TASK4_STACK,/*任务堆栈大小*/
               (void*) NULL,       /*传递给任务函数的参数*/
               (UBaseType_t) TASK4_PRIO,   /*任务优先级，数值越大优先级越高*/
               (TaskHandle_t*) &task4_handle);/*返回创建的任务句柄*/
    xTaskCreate((TaskFunction_t) task5,
                (char*) "task5",
                (configSTACK_DEPTH_TYPE) TASK5_STACK,
                (void*)NULL,
                (UBaseType_t) TASK5_PRIO,
                (TaskHandle_t*)&task5_handle);
    xTaskCreate((TaskFunction_t) task6,
                (char*) "task6",
                (configSTACK_DEPTH_TYPE) TASK6_STACK,
                (void*)NULL,
                (configSTACK_DEPTH_TYPE) TASK6_PRIO,
                (TaskHandle_t*)&task6_handle);
    xTaskCreate((TaskFunction_t) task7,
                (char*) "task7",
                (configSTACK_DEPTH_TYPE) TASK7_STACK,
                (void*)NULL,
                (UBaseType_t) TASK7_PRIO,
                (TaskHandle_t*)&task7_handle);
    /*退出临界区后再删除启动任务，否则 taskEXIT_CRITICAL() 不会被执行*/
    taskEXIT_CRITICAL();
    vTaskDelete(NULL);/*删除启动任务*/

}
#define EVENT_BME_INIT_ERR        (1U << 0)   /* 事件标志位0：BME280 初始化失败 */
#define EVENT_MPU_INIT_ERR        (1U << 1)   /* 事件标志位1：MPU6050 初始化失败 */
#define EVENT_BME_READ_ERR        (1U << 2)   /* 事件标志位2：BME280 读取失败 */
#define EVENT_MPU_READ_ERR        (1U << 3)   /* 事件标志位3：MPU6050 读取失败 */
#define EVENT_SENSOR_ERR_MASK     (EVENT_BME_INIT_ERR | EVENT_MPU_INIT_ERR | EVENT_BME_READ_ERR | EVENT_MPU_READ_ERR)
#define EVENT_ALARM_MPPU_SHAKE    (1U << 0)   /* 报警事件标志位0：MPU6050 检测到抖动 */
#define EVENT_ALARM_TEMP_HIGH     (1U << 1)   /* 报警事件标志位1：温度过高 */
#define EVENT_ALARM_TEMP_LOW      (1U << 2)   /* 报警事件标志位2：温度过低 */
#define EVENT_ALARM_HUMIDITY_HIGH (1U << 3)   /* 报警事件标志位3：湿度过高 */
#define EVENT_ALARM_HUMIDITY_LOW  (1U << 4)   /* 报警事件标志位4：湿度过低 */
#define EVENT_ALARM_MASK         (EVENT_ALARM_MPPU_SHAKE | EVENT_ALARM_TEMP_HIGH | EVENT_ALARM_TEMP_LOW | EVENT_ALARM_HUMIDITY_HIGH | EVENT_ALARM_HUMIDITY_LOW)
#define TASK4_ERROR_DISPLAY_MS   2000U

static int32_t float_to_centi(float value)
{
    if (value >= 0.0f)
    {
        return (int32_t)((value * 100.0f) + 0.5f);
    }

    return (int32_t)((value * 100.0f) - 0.5f);
}


/**
 * @description: 任务1:实现LED1闪烁（仅测试）
 * @param {void} *pvParameters
 * @return {*}
 */
void task1(void *pvParameters)
{
    (void)pvParameters;
    while(1)
    {
        LED_TOGGLE(1);
        vTaskDelay(pdMS_TO_TICKS(500U));
    }
}

/**
 * @description: 任务2:实现对于BME280传感器数据的读取（仅测试）
 * @param {void} *pvParameters
 * @return {*}
 */

void task2(void *pvParameters) 
{
    uint8_t bme_detect_result;
    (void)pvParameters;
    while(1)
    {
        if (xSemaphoreTake(i2c_mutex, portMAX_DELAY) == pdTRUE)
        {
            if(bme_ready!=1)
            {
                /* bme初始化失败，不再继续读取，避免把初始化错误误报成读取错误 */
                xEventGroupSetBits(event_group_handle, EVENT_BME_INIT_ERR);
                UART_Log("BME280 INIT ERR\r\n");
            }
            else
            {
                if(BME280_ReadData(&bme_data)!=HAL_OK)
                {                    
                    /* bme初始化成功，但是本次读取失败 */
                    xEventGroupSetBits(event_group_handle, EVENT_BME_READ_ERR);
                    UART_Log("BME280 READ ERR\r\n");
                }
                else
                {
                    /* 成功读取到 BME280 数据后，更新全局系统数据结构。 */
                    if(xSemaphoreTake(data_mutex,portMAX_DELAY)==pdTRUE)
                    {
                        /* 读取成功：LED2 亮，进行buzzer提示 */
                        LED_ON(2);
                        bme_detect_result = Buzzer_BME280_Detect();
                        if(bme_detect_result==1U)
                        {
                            /* 温度过高报警 */
                            xEventGroupSetBits(event_alarm_handle,EVENT_ALARM_TEMP_HIGH);
                        }
                        if(bme_detect_result==2U)
                        {
                            /* 温度过低报警 */
                            xEventGroupSetBits(event_alarm_handle,EVENT_ALARM_TEMP_LOW);
                        }
                        if(bme_detect_result==3U)
                        {
                            /* 湿度过高报警 */
                            xEventGroupSetBits(event_alarm_handle,EVENT_ALARM_HUMIDITY_HIGH);
                        }
                        if(bme_detect_result==4U)
                        {
                            /* 湿度过低报警 */
                            xEventGroupSetBits(event_alarm_handle,EVENT_ALARM_HUMIDITY_LOW);
                        }
                        g_system_data.temperature = bme_data.temperature / 100.0f;
                        g_system_data.humidity = bme_data.humidity / 100.0f;
                        g_system_data.pressure = bme_data.pressure;
                        g_system_data.bme_ok = 1U;
                        
                        xSemaphoreGive(data_mutex);
                    }
                    UART_Log("BME280 READ OK: T=%.2fC H=%.2f%% P=%.2fhPa\r\n",
                             g_system_data.temperature,
                             g_system_data.humidity,
                             g_system_data.pressure / 100.0f);     
                    SD_Log("BME280 READ OK: T=%.2fC H=%.2f%% P=%.2fhPa\r\n",
                           g_system_data.temperature,
                           g_system_data.humidity,
                           g_system_data.pressure / 100.0f);
                }
            }
            
            xSemaphoreGive(i2c_mutex);
        }
        

        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}
/**
 * @description: 任务3:进行MPU6050的数据读取和抖动检测，并通过蜂鸣器报警（仅测试）
 * @param {void} *pvParameters
 * @return {*}
 */
void task3(void *pvParameters)
{
   uint8_t ret;
   uint8_t mpu_detect_result;
   (void)pvParameters;

   while(1)
   {
       LED_TOGGLE(3);
       
       if(xSemaphoreTake(i2c_mutex,portMAX_DELAY)==pdTRUE)
       {
            if(mpu_ready != 1)
            {
                /* mpu初始化失败，不再继续读取DMP */
                xEventGroupSetBits(event_group_handle, EVENT_MPU_INIT_ERR);
                UART_Log("MPU6050 INIT ERR\r\n");
            }
            else
            {
                ret = mpu_dmp_get_data(&mpu_pitch, &mpu_roll, &mpu_yaw);
                if(ret != 0)
                {
                    /* mpu初始化成功，但是本次读取失败 */
                    xEventGroupSetBits(event_group_handle, EVENT_MPU_READ_ERR);
                    UART_Log("MPU6050 READ ERR\r\n");
                }
                else if(xSemaphoreTake(data_mutex,portMAX_DELAY)==pdTRUE)
                {
                    g_system_data.pitch=mpu_pitch;
                    g_system_data.roll=mpu_roll;
                    g_system_data.yaw=mpu_yaw;
                    g_system_data.mpu_ok=1U;
                    xSemaphoreGive(data_mutex);
                    UART_Log("MPU6050 READ OK: Pitch=%.2f Roll=%.2f Yaw=%.2f\r\n", mpu_pitch, mpu_roll, mpu_yaw);
                    SD_Log("MPU6050 READ OK: Pitch=%.2f Roll=%.2f Yaw=%.2f\r\n", mpu_pitch, mpu_roll, mpu_yaw);
                    mpu_detect_result = Buzzer_MPU6050_Detect();
                    if(mpu_detect_result==1U)
                    {
                        /* 检测到抖动报警 */
                        xEventGroupSetBits(event_alarm_handle,EVENT_ALARM_MPPU_SHAKE);
                    }
  
                }
            }

            xSemaphoreGive(i2c_mutex);
       }
         vTaskDelay(pdMS_TO_TICKS(1000U));       
        
    }
   
}
/**
 * @description: 任务4:实现OLED显示的页面切换，周期性刷新传感器数据（仅测试）
 * @param {void} *pvParameters
 * @return {*}
 */
void task4(void *pvParameters)
{
    SystemData_t data_snapshot = {0};
    BME280_Data_t bme_snapshot = {0};
    (void)pvParameters;
    EventBits_t event_bits = 0;
    EventBits_t last_error_bits = 0;
    uint32_t error_start_tick = 0U;

    while(1)
    {

        uint8_t show_error = 0U;
        uint8_t clear_after_error = 0U;
        uint8_t current_page;
        uint8_t error_line;
        uint32_t now;

        if(xSemaphoreTake(data_mutex,portMAX_DELAY)==pdTRUE)
        {
            /* 任务4 负责 OLED 显示，读取全局系统数据结构中的数据快照进行显示。
             * 其他任务负责更新全局系统数据结构，避免多个任务直接操作 OLED 导致竞争。
             */
            data_snapshot = g_system_data;
            xSemaphoreGive(data_mutex);
        }


        now = HAL_GetTick();
        current_page = (uint8_t)((now / 5000U) % 2U);

        event_bits = xEventGroupWaitBits(
            event_group_handle,
            EVENT_SENSOR_ERR_MASK,
            pdTRUE,  /* xClearOnExit：读取到错误事件后清除事件标志位 */
            pdFALSE, /* xWaitForAllBits：任一错误事件被置位即可返回 */
            0);      /* 不阻塞等待，否则没有错误时 OLED 不会周期刷新 */

        if (event_bits != 0U)
        {
            last_error_bits = event_bits;
            error_start_tick = now;
            /* task2/task3 已经负责串口打印错误；task4 只负责 OLED 错误显示。
             * 这样可以避免同一个错误被重复塞进 UART 队列。
             */
        }

        if (last_error_bits != 0U)
        {
            if ((now - error_start_tick) < TASK4_ERROR_DISPLAY_MS)
            {
                show_error = 1U;
            }
            else
            {
                last_error_bits = 0U;
                clear_after_error = 1U;
            }
        }

        if(xSemaphoreTake(i2c_mutex,portMAX_DELAY)==pdTRUE)
        {
            if (show_error != 0U)
            {
                error_line = 1U;
                OLED_Clear();

                if ((last_error_bits & EVENT_BME_INIT_ERR) != 0U)
                {
                    OLED_ShowString(error_line, 1, "BME280 INIT ERR");
                    error_line++;
                }
                if ((last_error_bits & EVENT_MPU_INIT_ERR) != 0U)
                {
                    OLED_ShowString(error_line, 1, "MPU6050 INIT ERR");
                    error_line++;
                }
                if ((last_error_bits & EVENT_BME_READ_ERR) != 0U)
                {
                    OLED_ShowString(error_line, 1, "BME280 READ ERR");
                    error_line++;
                }
                if ((last_error_bits & EVENT_MPU_READ_ERR) != 0U)
                {
                    OLED_ShowString(error_line, 1, "MPU6050 READ ERR");
                }
            }
            else
            {
                if ((current_page != oled_page) || (clear_after_error != 0U))
                {
                    // 页面切换时清屏，并允许 BME280 错误信息在新页面重新打印一次
                    oled_page = current_page;
                    OLED_Clear();
                    if (oled_page == 1)
                    {
                        mpu_reset_fifo();
                    }
                }
                if (oled_page == 0)
                {
                    if (data_snapshot.bme_ok == 1U)
                    {
                        /* OLED_ShowBME280Data() 需要 BME280_Data_t。
                         * g_system_data 中温度/湿度保存的是实际值，所以这里转换回
                         * BME280_Data_t 使用的 0.01 单位；气压仍然保持 Pa。
                         */
                        bme_snapshot.temperature = float_to_centi(data_snapshot.temperature);
                        bme_snapshot.humidity = (uint32_t)float_to_centi(data_snapshot.humidity);
                        bme_snapshot.pressure = (uint32_t)(data_snapshot.pressure + 0.5f);
                        OLED_ShowBME280Data(&bme_snapshot);
                    }
                    else
                    {
                        OLED_ShowString(1, 1, "BME280 NO DATA");
                    }
                }
                else
                {
                    if (data_snapshot.mpu_ok == 1U)
                    {
                        OLED_ShowMPU6050Data(data_snapshot.pitch,
                                             data_snapshot.roll,
                                             data_snapshot.yaw);
                    }
                    else
                    {
                        OLED_ShowString(1, 1, "MPU6050 NO DATA");
                    }
                }
            }
            xSemaphoreGive(i2c_mutex);
           
        }

         vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}
/**
 * @description: 任务5:实现通过任务队列向串口发送信息，节省资源防止阻塞和后期维护
 * @param {void} *pvParameters
 * @return {*}
 */
void task5(void *pvParameters)
{
    /* msg 是 96 字节左右的接收缓冲。
     * 用 static 放到全局静态区，不占 task5 的任务栈。
     */
    static UartMsg_t msg;
    (void)pvParameters;
    while(1)
    {
        if(xQueueReceive(uart_queue_handle,&msg,portMAX_DELAY)==pdTRUE)
        {
            UART_PrintText(msg.text);
        }
    }
}

/**
 * @description: 任务6:实现通过SD卡写入BME280和MPU6050的数据，进行数据记录和后期分析
 * @param {void} *pvParameters
 * @return {*}
 */
void task6(void *pvParameters)
{
    EventBits_t alarm_bits = 0;
    static SD_Msg_t SD_msg;
    static FATFS fs;
    static FIL data_file;
    static FIL alarm_file;
    FRESULT data_res;
    FRESULT alarm_res;
    UINT bw;
    uint8_t retry;
    uint8_t file_open = 0U;
    size_t len;
    size_t alarm_len;
    TickType_t last_clear_tick = 0U;
    TickType_t now;

    (void)pvParameters;

    /* 等待其它传感器初始化完成，避免刚进调度器就访问SD卡。 */
    vTaskDelay(pdMS_TO_TICKS(1000U));

    while (1)
    {
        alarm_bits=xEventGroupWaitBits(
            event_alarm_handle,
            EVENT_ALARM_MASK,
            pdTRUE,
            pdFALSE,
            0);

           
        if (file_open == 0U)
        {
            for (retry = 0U; retry < 3U; retry++)
            {
                data_res = f_mount(&fs, "", 1);
                if (data_res == FR_OK)
                {
                    break;
                }

                UART_Log("SD MOUNT ERR:%d\r\n", (int)data_res);
                vTaskDelay(pdMS_TO_TICKS(300U));
            }

            if (data_res != FR_OK)
            {
                UART_Log("SD MOUNT FAIL\r\n");
                vTaskDelay(pdMS_TO_TICKS(2000U));
                continue;
            }

            /* 当前FatFs关闭了长文件名，只用8.3格式文件名。
              * DATA.TXT 是普通传感器数据，允许定期清空；ALARM.TXT 是报警记录，不参与定期清空。
              */
            data_res = f_open(&data_file, "DATA.TXT", FA_CREATE_ALWAYS | FA_WRITE);
            /* 修改说明：DATA.TXT 的打开结果也必须检查。
             * 原来只检查 alarm_res，如果 DATA.TXT 打开失败，后面会写入无效文件对象。
             */
            if (data_res != FR_OK)
            {
                UART_Log("SD DATA OPEN ERR:%d\r\n", (int)data_res);
                vTaskDelay(pdMS_TO_TICKS(2000U));
                continue;
            }

            /* 修改说明：ALARM.TXT 不需要周期清空，所以使用 FA_OPEN_APPEND 追加写入。
             * 原来的 FA_CREATE_ALWAYS 会在每次打开时清空报警记录。
             */
            alarm_res = f_open(&alarm_file, "ALARM.TXT", FA_OPEN_APPEND | FA_WRITE);

            if (alarm_res != FR_OK)
            {
                UART_Log("SD ALARM OPEN ERR:%d\r\n", (int)alarm_res);
                f_close(&data_file);
                vTaskDelay(pdMS_TO_TICKS(2000U));
                continue;
            }

            file_open = 1U;
            last_clear_tick = xTaskGetTickCount();
            UART_Log("SD LOG READY\r\n");
        }

        now = xTaskGetTickCount();
        if ((now - last_clear_tick) >= pdMS_TO_TICKS(SD_LOG_CLEAR_INTERVAL_MS))
        {
            data_res = f_sync(&data_file);
            if (data_res == FR_OK)
            {
                data_res = f_close(&data_file);
            }
            else
            {
                f_close(&data_file);
            }

            if (data_res != FR_OK)
            {
                UART_Log("SD CLEAR CLOSE ERR:%d\r\n", (int)data_res);
                /* 修改说明：file_open 置 0 后会重新打开 DATA.TXT 和 ALARM.TXT。
                 * 因此失败分支也要关闭 alarm_file，避免下一轮重复打开同一个文件对象。
                 */
                f_close(&alarm_file);
                file_open = 0U;
                vTaskDelay(pdMS_TO_TICKS(500U));
                continue;
            }

            data_res = f_open(&data_file, "DATA.TXT", FA_CREATE_ALWAYS | FA_WRITE);
            /* 修改说明：4分钟清空后需要确认 DATA.TXT 重新打开成功。
             * 这里只处理 DATA.TXT，不处理 ALARM.TXT，因为报警日志要求保留。
             */
            if (data_res != FR_OK)
            {
                UART_Log("SD CLEAR OPEN ERR:%d\r\n", (int)data_res);
                /* 修改说明：DATA.TXT 重新打开失败时，ALARM.TXT 也一起关闭。
                 * 这样下一轮进入 file_open == 0U 后，两个文件会重新按初始化流程打开。
                 */
                f_close(&alarm_file);
                file_open = 0U;
                vTaskDelay(pdMS_TO_TICKS(500U));
                continue;
            }

            last_clear_tick = now;
            UART_Log("SD LOG CLEAR\r\n");
        }
        /* 修改说明：ALARM.TXT 已经在 file_open == 0U 时用追加方式打开。
         * 下面这段原逻辑会在每轮循环里 FA_CREATE_ALWAYS，导致报警文件被反复清空，所以保留为注释对照。
         * alarm_res = f_open(&alarm_file,"ALARM.TXT", FA_CREATE_ALWAYS | FA_WRITE);
         */

        if (xQueueReceive(SD_queue_handle, &SD_msg, pdMS_TO_TICKS(SD_LOG_QUEUE_WAIT_MS)) == pdTRUE)
        {
            len = strlen((char *)SD_msg.text);
            if (len == 0U)
            {
                continue;
            }

            data_res = f_write(&data_file, SD_msg.text, (UINT)len, &bw);
            if ((data_res == FR_OK) && (bw == (UINT)len))
            {
                data_res = f_sync(&data_file);
            }

            if (data_res != FR_OK)
            {
                UART_Log("SD WRITE ERR:%d\r\n", (int)data_res);
                f_close(&data_file);
                f_close(&alarm_file);
                file_open = 0U;
                vTaskDelay(pdMS_TO_TICKS(500U));
                continue;
            }
        }
        if((alarm_bits&EVENT_ALARM_TEMP_HIGH)!=0U)
        {
            const char *alarm_text = "ALARM: TEMP HIGH\r\n";
            /* 修改说明：报警字符串长度用 strlen() 计算，避免手写长度错误导致写入乱码。 */
            alarm_len = strlen(alarm_text);
            alarm_res = f_write(&alarm_file, alarm_text, (UINT)alarm_len, &bw);
            if ((alarm_res == FR_OK) && (bw == (UINT)alarm_len))
            {
                alarm_res = f_sync(&alarm_file);
            }

            if (alarm_res != FR_OK)
            {
                UART_Log("SD WRITE ERR:%d\r\n", (int)alarm_res);
                f_close(&data_file);
                f_close(&alarm_file);
                file_open = 0U;
                vTaskDelay(pdMS_TO_TICKS(500U));
                continue;
            }
        }
        if((alarm_bits&EVENT_ALARM_TEMP_LOW)!=0U)
        {
            const char *alarm_text = "ALARM: TEMP LOW\r\n";
            /* 修改说明：不要用 19U 这类手写长度，字符串改动后手写长度很容易忘记同步。 */
            alarm_len = strlen(alarm_text);
            alarm_res = f_write(&alarm_file, alarm_text, (UINT)alarm_len, &bw);
            if ((alarm_res == FR_OK) && (bw == (UINT)alarm_len))
            {
                alarm_res = f_sync(&alarm_file);
            }

            if (alarm_res != FR_OK)
            {
                UART_Log("SD WRITE ERR:%d\r\n", (int)alarm_res);
                f_close(&data_file);
                f_close(&alarm_file);
                file_open = 0U;
                vTaskDelay(pdMS_TO_TICKS(500U));
                continue;
            }
        }
        if((alarm_bits&EVENT_ALARM_HUMIDITY_HIGH)!=0U)
        {
           const char *alarm_text = "ALARM: HUMIDITY HIGH\r\n";
           /* 修改说明：用实际字符串长度检查 bw，才能确认本次报警内容完整写入。 */
           alarm_len = strlen(alarm_text);
           alarm_res = f_write(&alarm_file, alarm_text, (UINT)alarm_len, &bw);
            if ((alarm_res == FR_OK) && (bw == (UINT)alarm_len))
            {
                alarm_res = f_sync(&alarm_file);
            }
            if (alarm_res != FR_OK)
            {
                UART_Log("SD WRITE ERR:%d\r\n", (int)alarm_res);
                f_close(&data_file);
                f_close(&alarm_file);
                file_open = 0U;
                vTaskDelay(pdMS_TO_TICKS(500U));
                continue;
            }
        }
        if((alarm_bits&EVENT_ALARM_HUMIDITY_LOW)!=0U)
        {
           const char *alarm_text = "ALARM: HUMIDITY LOW\r\n";
           /* 修改说明：这里和上面保持一致，统一使用 strlen() 得到真实写入长度。 */
           alarm_len = strlen(alarm_text);
           alarm_res = f_write(&alarm_file, alarm_text, (UINT)alarm_len, &bw);
            if ((alarm_res == FR_OK) && (bw == (UINT)alarm_len))
            {
                alarm_res = f_sync(&alarm_file);
            }
            if (alarm_res != FR_OK)
            {
                UART_Log("SD WRITE ERR:%d\r\n", (int)alarm_res);
                f_close(&data_file);
                f_close(&alarm_file);
                file_open = 0U;
                vTaskDelay(pdMS_TO_TICKS(500U));
                continue;
            }
        }
        if(alarm_bits&EVENT_ALARM_MPPU_SHAKE)
        {
            const char *alarm_text = "ALARM: MPU SHAKE\r\n";
            /* 修改说明：MPU报警也用同一套写入长度判断，避免某一种报警单独出错。 */
            alarm_len = strlen(alarm_text);
            alarm_res = f_write(&alarm_file, alarm_text, (UINT)alarm_len, &bw);
            if ((alarm_res == FR_OK) && (bw == (UINT)alarm_len))
            {
                alarm_res = f_sync(&alarm_file);
            }
            if (alarm_res != FR_OK)
            {
                UART_Log("SD WRITE ERR:%d\r\n", (int)alarm_res);
                f_close(&data_file);
                f_close(&alarm_file);
                file_open = 0U;
                vTaskDelay(pdMS_TO_TICKS(500U));
                continue;
             }
        }
       
    }
}
/**
 * @description: 任务7:任务栈和堆的监控
 * @param {void} *pvParameters
 * @return {*}
 */
void task7(void *pvParameters)
{
    
    (void)pvParameters;
    vTaskDelay(pdMS_TO_TICKS(2000U)); /* 等待系统稳定后再开始监控，避免启动阶段的误报 */
    while(1)
    {
        UART_Log("\r\n--- TASK STACK AND HEAP MONITOR ---\r\n");
        UART_Log("task1 stack left:%u\r\n",(unsigned int)uxTaskGetStackHighWaterMark(task1_handle));
        UART_Log("task2 stack left:%u\r\n",(unsigned int)uxTaskGetStackHighWaterMark(task2_handle));
        UART_Log("task3 stack left:%u\r\n",(unsigned int)uxTaskGetStackHighWaterMark(task3_handle));
        UART_Log("task4 stack left:%u\r\n",(unsigned int)uxTaskGetStackHighWaterMark(task4_handle));
        UART_Log("task5 stack left:%u\r\n",(unsigned int)uxTaskGetStackHighWaterMark(task5_handle));
        UART_Log("task6 stack left:%u\r\n",(unsigned int)uxTaskGetStackHighWaterMark(task6_handle));
        UART_Log("===== Monitor End =====\r\n");
        vTaskDelay(pdMS_TO_TICKS(10000U)); /* 每10秒监控一次，避免监控本身对系统性能影响过大 */
    }
}



void vApplicationIdleHook(void)
{
    /* 空闲任务钩子函数。
     * configUSE_IDLE_HOOK 为 1 时必须提供该函数；当前不需要执行额外逻辑。
     */
}

void vApplicationTickHook(void)
{
    /* 系统节拍钩子函数。
     * configUSE_TICK_HOOK 为 1 时必须提供该函数；不要在这里做耗时操作。
     */
}

void vApplicationMallocFailedHook(void)
{
    /* 动态内存申请失败会进入这里，通常说明 configTOTAL_HEAP_SIZE 不够。 */
    LED_ON(3);
   
    taskDISABLE_INTERRUPTS();
    while(1)
    {
    }
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    /* 任务栈溢出会进入这里，可通过 xTask/pcTaskName 判断哪个任务栈不够。 */
    (void)xTask;
    (void)pcTaskName;

    LED_ON(3);
    
    taskDISABLE_INTERRUPTS();
    while(1)
    {
    }
}
  
