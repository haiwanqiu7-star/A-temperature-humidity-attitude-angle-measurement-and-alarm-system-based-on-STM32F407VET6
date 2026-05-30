#ifndef __LED_H__
#define __LED_H__

#include "main.h"
#define  LED1 1
#define  LED2 2
#define  LED3 3

void LED_ON(uint8_t led);
void LED_OFF(uint8_t led);  
void LED_TOGGLE(uint8_t led);

#endif // !__LED_H__
