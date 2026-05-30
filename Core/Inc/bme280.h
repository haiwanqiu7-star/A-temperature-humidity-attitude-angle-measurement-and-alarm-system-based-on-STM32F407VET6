#ifndef __BME280_H__
#define __BME280_H__

#include "main.h"
#include "i2c.h"

#define BME280_ADDR_76 (0x76<<1)        //BME的起始地址，在stm32HAL库中I2C地址需要左移一格
#define BME280_ADDR_77 (0x77<<1)        //BME的终止地址
#define BME280_I2C_ADDR     BME280_ADDR_76  //BME的I2C地址

typedef struct
{
    int32_t temperature;   // BME280_ReadData 写入：温度，单位 0.01 C，例 2534 表示 25.34 C
    uint32_t humidity;     // BME280_ReadData 写入：湿度，单位 0.01 %RH
    uint32_t pressure;     // BME280_ReadData 写入：气压，单位 Pa
} BME280_Data_t;

/*
    BME280 初始化函数
    Function:
    1:检测设备是否在线
    2.读取芯片ID
    3.软件复位
    4.读出出场校准参数
    5。配置测量模式
*/
HAL_StatusTypeDef BME280_Init(void);
/*
    读取BME280芯片ID
    正常情况下,BME280的ID应该是0x60
*/
HAL_StatusTypeDef BME280_ReadID(uint8_t *id);

/*
    读取温度、气压、湿度
    读取结果会保存到 BME280_Data_t 结构体中
*/
HAL_StatusTypeDef BME280_ReadData(BME280_Data_t *data);

#endif // !__BME280_H__
