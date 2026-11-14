/* console_uart - USART2 console on the ST-LINK virtual COM port, 115200 8N1.
 * TX is interrupt-driven from a 2 KB ring buffer, so writers never wait for the UART:
 * a full buffer drops bytes (counted) instead of blocking a task. RTOS-agnostic.
 * Single writer at a time: app code serialises printf with a mutex (newlib is not reentrant here). */
#ifndef CONSOLE_UART_H
#define CONSOLE_UART_H
#include <stddef.h>
#include <stdint.h>
void   console_init(unsigned nvic_prio);
size_t console_write(const char *s, size_t n);        /* non-blocking; returns bytes queued */
void   console_write_polled(const char *s, size_t n); /* fault handlers only: interrupts off, busy-waits */
uint32_t console_dropped(void);                       /* bytes lost to a full ring */
#endif
