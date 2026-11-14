/* midi_uart - DIN MIDI IN on USART1 RX (PA10), 31250 8N1, RXNE interrupt.
 * RTOS-agnostic: each received byte is handed to `on_byte` in ISR context. */
#ifndef MIDI_UART_H
#define MIDI_UART_H
#include <stdint.h>
typedef void (*midi_byte_cb_t)(uint8_t b);
void midi_uart_init(midi_byte_cb_t on_byte, unsigned nvic_prio);
extern volatile uint32_t midi_uart_errors;   /* overrun / noise / framing count */
#endif
