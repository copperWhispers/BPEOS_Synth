/* controls.c - pot on PA0 (ADC1_IN0) and buttons on PC0/PC2 (active low, internal pull-ups).
 * ADC clock = PCLK2 84 MHz / 4 = 21 MHz (max 36 MHz). 480-cycle sampling suits a 10k pot without
 * a buffer: one conversion takes (480 + 12) / 21 MHz = 23 us. */
#include "controls.h"
#include "board.h"

void controls_init(void) {
  gpio_clock_on(POT_PORT);
  gpio_mode(POT_PORT, POT_PIN, GPIO_MODE_AN, 0);
  RCC_APB2ENR |= RCC_APB2ENR_ADC1EN;
  ADC_CCR = (ADC_CCR & ~(3u << 16)) | (1u << 16);        /* ADCPRE = /4 */
  ADC1->CR1 = 0;                                          /* 12-bit, no scan */
  ADC1->SMPR2 = (ADC1->SMPR2 & ~(7u << (3 * POT_ADC_CH))) | (7u << (3 * POT_ADC_CH));  /* 480 cycles */
  ADC1->SQR1 = 0;                                         /* 1 conversion */
  ADC1->SQR3 = POT_ADC_CH;
  ADC1->CR2 = ADC_CR2_ADON;

  gpio_clock_on(BTN_PORT);
  gpio_mode(BTN_PORT, BTN_UP_PIN, GPIO_MODE_IN, 0);
  gpio_pull(BTN_PORT, BTN_UP_PIN, 1u);
  gpio_mode(BTN_PORT, BTN_DOWN_PIN, GPIO_MODE_IN, 0);
  gpio_pull(BTN_PORT, BTN_DOWN_PIN, 1u);
}

uint16_t controls_read_pot(void) {
  ADC1->CR2 |= ADC_CR2_SWSTART;
  for (uint32_t i = 0; i < 10000u && !(ADC1->SR & ADC_SR_EOC); i++) ;
  return (uint16_t)(ADC1->DR & 0xFFFu);                   /* reading DR clears EOC */
}

uint32_t controls_read_buttons(void) {
  uint32_t b = 0;
  if (!gpio_read(BTN_PORT, BTN_UP_PIN))   b |= BTN_MASK(BTN_UP);
  if (!gpio_read(BTN_PORT, BTN_DOWN_PIN)) b |= BTN_MASK(BTN_DOWN);
  return b;
}
