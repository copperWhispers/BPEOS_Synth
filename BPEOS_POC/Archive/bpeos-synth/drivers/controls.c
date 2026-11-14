/* controls.c - STUB. TODO: ADC1 scan of PA0/PA4/PB0/PC1 into a DMA2 Stream0 circular buffer,
 * TIM-triggered at 100 Hz; EXTI on PC13/PC0/PC2/PC3 feeding the UI queue. */
#include "controls.h"
static const uint16_t pots[4] = { 4095, 0, 2048, 2048 };   /* filter open, no resonance, half volume */
int  controls_init(void) { return 0; }
void controls_read_pots(uint16_t out[4]) { for (int i = 0; i < 4; i++) out[i] = pots[i]; }
