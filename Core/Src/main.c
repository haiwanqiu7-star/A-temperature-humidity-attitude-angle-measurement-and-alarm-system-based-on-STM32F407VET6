/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "fatfs.h"
#include "i2c.h"
#include "spi.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "test.h"
#include "LED.h"
#include "bme280.h"
#include "oled.h"
#include "buzzer.h"
// MPU6050 基础读写接口，负责普通寄存器读写和原始加速度/陀螺仪读取
#include "MPU6050.h"
// InvenSense MPU/DMP 驱动接口，负责 DMP 初始化和 FIFO 数据读取
#include "inv_mpu.h"
#include "inv_mpu_dmp_motion_driver.h"

#include "Freertos_demo.h"
#include "ff.h"
#include "sd_spi.h"

#include <stdio.h>
#include <string.h>



/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
uint8_t bme_id=0;
HAL_StatusTypeDef ret;
HAL_StatusTypeDef bme_ret;

// 保存 BME280 读取到的温度、湿度、气压数据

// 标记 BME280 是否初始化成功，成功后主循环才会读取数据
uint8_t bme_ready = 0;
// MPU6050 姿态角数据，DMP 模式下包含 pitch、roll、yaw

uint8_t oled_page = 0xFF;

uint8_t mpu_ready = 0;
// DMP 坐标方向矩阵；当前为单位矩阵，表示不改变芯片坐标方向

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
// 读取 MPU6050 的 WHO_AM_I 寄存器，确认芯片 ID 和地址正确
HAL_StatusTypeDef MPU6050_ReadID(uint8_t *id, uint8_t *addr);
uint8_t MPU6050_DMPInitDebug(void);
char esp32_boot_rx_buf[128];
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_USART1_UART_Init();
  MX_I2C1_Init();
  MX_SPI1_Init();
  MX_FATFS_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  Buzzer_Off();
  UART_PrintText("START\r\n");
  // SD_Test_WriteFile();
  UART_PrintText("SD TEST DONE\r\n");
  // 先初始化 OLED，否则后面的提示信息无法显示
  OLED_Init();
  OLED_ShowString(1, 1, "BOOT");
  HAL_Delay(500);
  OLED_Clear();

  memset(esp32_boot_rx_buf, 0, sizeof(esp32_boot_rx_buf));
  HAL_UART_Receive(&huart2,
                  (uint8_t*)esp32_boot_rx_buf,
                  sizeof(esp32_boot_rx_buf),
                  pdMS_TO_TICKS(100));
  // 初始化 BME280：读取芯片 ID、软复位、读取校准参数并配置采样模式
  bme_ret =BME280_Init();
  {
    if (bme_ret == HAL_OK)
    {
        // 初始化成功后置位 bme_ready，主循环才允许读取传感器数据
        bme_ready = 1;
        LED_ON(2);
        UART_PrintText("BME INIT OK\r\n");
        OLED_ShowString(1, 1, "OLED OK");
        HAL_Delay(500);
        OLED_Clear();
       
    }
  }

  {
      uint8_t mpu_id = 0;
      uint8_t mpu_addr = 0;
      uint8_t dmp_init_ret = 0;

      UART_PrintText("MPU BLOCK START\r\n");
      OLED_Clear();
      // 开机后先读取 MPU6050 的 WHO_AM_I，确认 I2C 总线上能找到芯片
      OLED_ShowString(1, 1, "MPU ID...");
      UART_PrintText("BEFORE MPU ID\r\n");
      if (MPU6050_ReadID(&mpu_id, &mpu_addr) == HAL_OK && mpu_id == 0x68 && mpu_addr == MPU_ADDR)
      {
          UART_PrintText("MPU ID OK\r\n");
          OLED_Clear();
          OLED_ShowString(1, 1, "MPU ID OK");
          OLED_ShowString(2, 1, "ADDR:");
          OLED_ShowHexNum(2, 6, mpu_addr, 2);
          HAL_Delay(1000);

          // 地址和 ID 都正确后，直接初始化 DMP
          UART_PrintText("BEFORE DMP INIT\r\n");
          dmp_init_ret = MPU6050_DMPInitDebug();
          UART_PrintText("AFTER DMP INIT\r\n");
          OLED_Clear();
          if (dmp_init_ret == 0)
          {
              UART_PrintText("DMP OK\r\n");
              OLED_ShowString(1, 1, "DMP OK");
              mpu_ready = 1;
          }
          else
          {
              UART_PrintText("DMP INIT ERR\r\n");
              OLED_ShowString(1, 1, "DMP INIT ERR");
              OLED_ShowString(2, 1, "CODE:");
              OLED_ShowNum(2, 6, dmp_init_ret, 2);
              LED_OFF(2);
              mpu_ready = 0;
          }
          HAL_Delay(500);
          OLED_Clear();
      }
      else
      {
          UART_PrintText("MPU ID ERR\r\n");
          OLED_Clear();
          OLED_ShowString(1, 1, "MPU ID ERR");
          OLED_ShowString(2, 1, "ID:");
          OLED_ShowHexNum(2, 4, mpu_id, 2);
          LED_OFF(2);
          mpu_ready = 0;
          HAL_Delay(500);
          OLED_Clear();
       }
      if(strstr(esp32_boot_rx_buf, "ESP32_WIFI_OK"))
      {
        OLED_ShowString(1, 1, "ESP32 WIFI OK");

      if(strstr(esp32_boot_rx_buf, "ESP32_TCP_OK"))
      {
        OLED_ShowString(2, 1, "ESP32 TCP OK");
      }
      else if(strstr(esp32_boot_rx_buf, "ESP32_TCP_ERR"))
      {
        OLED_ShowString(2, 1, "ESP32 TCP ERR");
      }
      }
      else if(strstr(esp32_boot_rx_buf, "ESP32_WIFI_ERR"))
      {
        OLED_ShowString(1, 1, "ESP32 WIFI ERR");
      }
      HAL_Delay(1000);
      
  }
  memset(esp32_dma_rx_buf, 0, sizeof(esp32_dma_rx_buf));
  esp32_rx_index = 0U;
  esp32_rx_ready = 0U;
  // HAL_UART_Receive_IT(&huart2, &esp32_rx_byte, 1);//USART2 每收到 1 个字节，就进一次接收完成回调。

  /* Start USART2 DMA + IDLE reception for ESP32 commands.
   * This call does not read data in a loop. It arms the UART and DMA hardware:
   * USART2 receives bytes, DMA moves them into esp32_dma_rx_buf, and the HAL
   * calls HAL_UARTEx_RxEventCallback() when an IDLE event marks frame end.
   * The callback restarts ReceiveToIdle DMA for the next command.
   */
  HAL_UARTEx_ReceiveToIdle_DMA(&huart2, esp32_dma_rx_buf, ESP32_DMA_RX_BUF_LEN);

  /* Do not generate callbacks at half buffer.
   * For command reception, only IDLE/end events are useful.
   */
  __HAL_DMA_DISABLE_IT(huart2.hdmarx, DMA_IT_HT);
  UART_PrintText("BEFORE FREERTOS\r\n");
  freertos_start();
  UART_PrintText("FREERTOS RETURNED\r\n");

    // read();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    
   }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 5;
  RCC_OscInitStruct.PLL.PLLN = 192;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV4;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM7 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM7)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  LED_ON(2);
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
