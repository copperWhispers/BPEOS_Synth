/* controls - front panel: one pot on ADC1 (polled single conversion) and two buttons (polled,
 * debounced by the caller). RTOS-agnostic; ControlTask calls it every 10 ms. */
#ifndef CONTROLS_H
#define CONTROLS_H
#include <stdint.h>
typedef enum { BTN_UP, BTN_DOWN } button_t;
#define BTN_MASK(b) (1u << (b))
void     controls_init(void);
uint16_t controls_read_pot(void);      /* 0..4095, ~15 us blocking conversion */
uint32_t controls_read_buttons(void);  /* raw, BTN_MASK bits set while a button is held */
#endif
