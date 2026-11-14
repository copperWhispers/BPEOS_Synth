/* midi_uart.c - see midi_uart.h. */
#include "midi_uart.h"
#include "board.h"

static midi_byte_cb_t cb;
volatile uint32_t midi_uart_errors;

void midi_uart_init(midi_byte_cb_t on_byte, unsigned nvic_prio) {
  cb = on_byte;
  gpio_clock_on(MIDI_PORT);
  RCC_APB2ENR |= RCC_APB2ENR_USART1EN;
  gpio_mode(MIDI_PORT, MIDI_RX_PIN, GPIO_MODE_AF, MIDI_AF);
  gpio_pull(MIDI_PORT, MIDI_RX_PIN, 1u);       /* weak pull-up; fit the external 1k on the 6N138 too */
  MIDI_USART->BRR = MIDI_PCLK_HZ / 31250u;     /* 84 MHz / 31250 = 2688 exactly */
  MIDI_USART->CR1 = USART_CR1_UE | USART_CR1_RXNEIE | USART_CR1_RE;
  nvic_set_priority(MIDI_IRQn, nvic_prio);
  nvic_enable(MIDI_IRQn);
}

void USART1_IRQHandler(void) {
  uint32_t sr = MIDI_USART->SR;
  if (sr & 0x0Fu) midi_uart_errors++;          /* PE/FE/NF/ORE; the DR read below clears them */
  if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
    uint8_t b = (uint8_t)MIDI_USART->DR;
    if ((sr & USART_SR_RXNE) && cb) cb(b);
  }
}
