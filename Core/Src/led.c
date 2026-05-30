#include "led.h"
#include "stm32f4xx_hal.h"
#include "gpio.h"

void LED_ON(uint8_t led)
{
    switch(led)
    {
        case LED1:
            HAL_GPIO_WritePin(GPIOE, GPIO_PIN_3, GPIO_PIN_SET);
            break;
        case LED2:
            HAL_GPIO_WritePin(GPIOE, GPIO_PIN_4, GPIO_PIN_SET);
            break;
        case LED3:
            HAL_GPIO_WritePin(GPIOE, GPIO_PIN_5, GPIO_PIN_SET);
            break;
        
        default:
            break;
    }
}

void LED_OFF(uint8_t led)
{
    switch(led)
    {
        case LED1:
            HAL_GPIO_WritePin(GPIOE, GPIO_PIN_3, GPIO_PIN_RESET);
            break;
        case LED2:
            HAL_GPIO_WritePin(GPIOE, GPIO_PIN_4, GPIO_PIN_RESET);
            break;
        case LED3:
            HAL_GPIO_WritePin(GPIOE, GPIO_PIN_5, GPIO_PIN_RESET);
            break;
        
        default:
            break;
    }
}

void LED_TOGGLE(uint8_t led)
{
    switch(led)
    {
        case LED1:
            HAL_GPIO_TogglePin(GPIOE, GPIO_PIN_3);
            break;
        case LED2:
            HAL_GPIO_TogglePin(GPIOE, GPIO_PIN_4);
            break;
        case LED3:
            HAL_GPIO_TogglePin(GPIOE, GPIO_PIN_5);
            break;
        
        default:
            break;
    }
}