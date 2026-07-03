#ifndef __BUZZER_H__
#define __BUZZER_H__

#include "main.h"

#define BUZZER_GPIO_Port GPIOE
#define BUZZER_Pin GPIO_PIN_6
/* The current buzzer circuit is active-low: RESET sounds, SET turns it off. */
#define BUZZER_ACTIVE_LEVEL GPIO_PIN_RESET
#define BUZZER_INACTIVE_LEVEL GPIO_PIN_SET
#define BUZZER_MPU6050_BEEP_MS 200U

void Buzzer_On(void);
void Buzzer_Off(void);
void Buzzer_Beep(uint32_t duration_ms);
uint8_t Buzzer_MPU6050_Detect(void);
uint8_t Buzzer_BME280_Detect(void);

#endif // !__BUZZER_H__
