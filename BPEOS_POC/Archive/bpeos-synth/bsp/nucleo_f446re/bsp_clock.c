/* bsp_clock.c - 168 MHz system clock for NUCLEO-F446RE.
 *   HSE 8 MHz bypass (ST-LINK MCO) /M=8 -> 1 MHz, xN=336 -> VCO 336 MHz, /P=2 -> 168 MHz SYSCLK,
 *   /Q=7 -> 48 MHz (USB, for a later USB-MIDI device). Fallback: HSI 16 MHz /M=16, same VCO.
 *   AHB 168 MHz, APB1 /4 = 42 MHz, APB2 /2 = 84 MHz, flash 5 wait states.
 * 168 not 180: above 168 MHz the F446 needs over-drive mode, and USB 48 MHz would have to move to PLLSAI. */
#include "bsp.h"

extern uint32_t SystemCoreClock;

bool bsp_clock_init(void) {
  RCC_APB1ENR |= RCC_APB1ENR_PWREN;
  PWR_CR |= 3u << 14;                                   /* VOS scale 1 */
  RCC_CR |= RCC_CR_HSEBYP;
  RCC_CR |= RCC_CR_HSEON;
  bool hse = false;
  for (uint32_t n = 500000; n && !hse; n--) hse = (RCC_CR & RCC_CR_HSERDY) != 0;

  uint32_t cfg;
  if (hse) cfg = 8u | (336u << 6) | (1u << 22) | (7u << 24);          /* M=8, N=336, PLLSRC=HSE, Q=7 */
  else {
    RCC_CR &= ~(RCC_CR_HSEON | RCC_CR_HSEBYP);
    cfg = 16u | (336u << 6) | (7u << 24);                              /* M=16, N=336, PLLSRC=HSI, Q=7 */
  }
  RCC_PLLCFGR = cfg | (2u << 28);                       /* P=/2 (bits 17:16 = 00), R=2 (reset value) */
  RCC_CR |= RCC_CR_PLLON;
  while (!(RCC_CR & RCC_CR_PLLRDY)) ;

  FLASH_ACR = 5u | (1u << 8) | (1u << 9) | (1u << 10);  /* 5 WS + prefetch, I-cache, D-cache */
  while ((FLASH_ACR & 0xFu) != 5u) ;
  RCC_CFGR = (RCC_CFGR & ~0xFCF0u) | (5u << 10) | (4u << 13);   /* HPRE /1, PPRE1 /4, PPRE2 /2 */
  RCC_CFGR = (RCC_CFGR & ~3u) | 2u;                     /* SYSCLK = PLL */
  while (((RCC_CFGR >> 2) & 3u) != 2u) ;
  RCC_DCKCFGR2 &= ~(1u << 27);                          /* CK48MSEL = PLLQ */
  SystemCoreClock = CPU_HZ;
  return hse;
}

void bsp_gpio_init(void) {
  gpio_clock_on(LED_PORT);
  gpio_mode(LED_PORT, LED_PIN, GPIO_MODE_OUT, 0);
  gpio_clock_on(TRACE_PORT);
  gpio_mode(TRACE_PORT, TRACE_PIN, GPIO_MODE_OUT, 0);
  gpio_speed(TRACE_PORT, TRACE_PIN, 2u);
  TRACE_LOW();
}
