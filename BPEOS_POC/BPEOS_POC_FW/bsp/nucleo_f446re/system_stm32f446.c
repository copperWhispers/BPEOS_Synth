/* system_stm32f446.c - called from Reset_Handler before main(). The chip starts on HSI 16 MHz;
 * bsp_clock_init() in main() switches to the PLL and updates SystemCoreClock. */
#include <stdint.h>
uint32_t SystemCoreClock = 16000000u;
void SystemInit(void) { }
