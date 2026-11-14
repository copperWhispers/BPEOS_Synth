/* console_uart.c - see console_uart.h. Lock-free single-producer / single-consumer ring:
 * the writer only moves `head`, the USART2 ISR only moves `tail`. */
#include "console_uart.h"
#include "board.h"

#define RING 2048u                              /* power of two */
static char ring[RING];
static volatile uint32_t head, tail, dropped;

void console_init(unsigned nvic_prio) {
  gpio_clock_on(CON_PORT);
  RCC_APB1ENR |= RCC_APB1ENR_USART2EN;
  gpio_mode(CON_PORT, CON_TX_PIN, GPIO_MODE_AF, CON_AF);
  gpio_mode(CON_PORT, CON_RX_PIN, GPIO_MODE_AF, CON_AF);
  /* BRR = fPCLK / baud with OVER8 = 0: 42 MHz / 115200 = 364.6 -> 365 (0.11 % error) */
  CON_USART->BRR = (CON_PCLK_HZ + CON_BAUD / 2u) / CON_BAUD;
  CON_USART->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
  nvic_set_priority(CON_IRQn, nvic_prio);
  nvic_enable(CON_IRQn);
}

size_t console_write(const char *s, size_t n) {
  size_t i = 0;
  for (; i < n; i++) {
    uint32_t h = head;
    if (h - tail >= RING) { dropped += (uint32_t)(n - i); break; }
    ring[h & (RING - 1u)] = s[i];
    __asm volatile("dmb" ::: "memory");         /* byte visible before head moves */
    head = h + 1u;
  }
  CON_USART->CR1 |= USART_CR1_TXEIE;            /* ISR drains the ring */
  return i;
}

void console_write_polled(const char *s, size_t n) {
  CON_USART->CR1 &= ~USART_CR1_TXEIE;
  for (size_t i = 0; i < n; i++) {
    while (!(CON_USART->SR & USART_SR_TXE)) ;
    CON_USART->DR = (uint8_t)s[i];
  }
}

uint32_t console_dropped(void) { return dropped; }

void USART2_IRQHandler(void) {
  if ((CON_USART->SR & USART_SR_TXE) && (CON_USART->CR1 & USART_CR1_TXEIE)) {
    uint32_t t = tail;
    if (t != head) { CON_USART->DR = (uint8_t)ring[t & (RING - 1u)]; tail = t + 1u; }
    else CON_USART->CR1 &= ~USART_CR1_TXEIE;    /* empty: stop TXE interrupts */
  }
}
