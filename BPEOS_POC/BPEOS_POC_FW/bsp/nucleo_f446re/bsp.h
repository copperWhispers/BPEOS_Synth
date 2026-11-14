/* bsp.h - board bring-up entry points (DRV-08). */
#ifndef BSP_H
#define BSP_H
#include <stdbool.h>
#include "board.h"
bool bsp_clock_init(void);   /* true = HSE bypass running, false = HSI fallback (I2S clock is then ~1 % off) */
void bsp_gpio_init(void);    /* LED and trace pin */
#define TRACE_HIGH() gpio_set(TRACE_PORT, TRACE_PIN)
#define TRACE_LOW()  gpio_clear(TRACE_PORT, TRACE_PIN)
#define LED_TOGGLE() (LED_PORT->ODR ^= 1u << LED_PIN)
#endif
