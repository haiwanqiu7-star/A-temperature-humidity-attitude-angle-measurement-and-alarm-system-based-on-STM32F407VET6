#ifndef __OLED_H
#define __OLED_H

#include "stm32f4xx_hal.h"
#include "bme280.h"

void OLED_Init(void);
uint8_t OLED_IsReady(void);
void OLED_Clear(void);
void OLED_SetCursor(uint8_t Y, uint8_t X);
void OLED_WriteCommand(uint8_t Command);
void OLED_WriteData(uint8_t Data);
void OLED_ShowChar(uint8_t Line, uint8_t Column, char Char);
void OLED_ShowString(uint8_t Line, uint8_t Column, char *String);
void OLED_ShowNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void OLED_ShowSignedNum(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length);
void OLED_ShowHexNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void OLED_ShowBinNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void OLED_ShowSignedFixed2(uint8_t line, uint8_t column, int32_t value, uint8_t int_len);
void OLED_ShowFixed2(uint8_t line, uint8_t column, uint32_t value, uint8_t int_len);
void OLED_ShowBME280Data(const BME280_Data_t *data);
int32_t FloatToFixed2(float value);
void OLED_ShowMPU6050Data(float pitch, float roll, float yaw);
void OLED_ShowDMPStage(uint8_t stage, char *text);
#endif
