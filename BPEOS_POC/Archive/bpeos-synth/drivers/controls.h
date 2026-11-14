/* controls - 4 pots (ADC1 scan + DMA2 Stream0) and buttons (EXTI). STUB: pots read mid-scale. */
#ifndef CONTROLS_H
#define CONTROLS_H
#include <stdint.h>
typedef enum { BTN_UP, BTN_DOWN, BTN_SELECT, BTN_USER } button_t;
int  controls_init(void);
void controls_read_pots(uint16_t out[4]);   /* 12-bit: cutoff, resonance, volume, spare */
#endif
