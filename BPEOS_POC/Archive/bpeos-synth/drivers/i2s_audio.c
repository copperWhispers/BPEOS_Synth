/* i2s_audio.c - I2S2 + PLLI2S + DMA1 Stream4 double buffer.
 * PLLI2S: 1 MHz in (HSE 8/8 or HSI 16/16), N=192 -> VCO 192 MHz, R=5 -> I2SCLK 38.4 MHz.
 * Fs = I2SCLK / (32 * (2*DIV + ODD)) with MCKOE=0 and 16-bit frames
 *    = 38.4 MHz / (32 * 25) = 48 000 Hz exactly (DIV=12, ODD=1). BCK = 32 * Fs = 1.536 MHz.
 * The I2S APB1 clock source (RCC_DCKCFGR I2S1SRC) is left at its reset value, 00 = PLLI2S_R. */
#include "i2s_audio.h"
#include "board.h"
#include "app_config.h"

int16_t audio_buf[2 * AUDIO_BLOCK * 2];
static audio_half_cb_t cb;

static void pin_af(unsigned pin) {
  gpio_mode(I2S_PORT, pin, GPIO_MODE_AF, I2S_AF);
  gpio_speed(I2S_PORT, pin, 2u);
}

int audio_i2s_init(bool hse, audio_half_cb_t on_half, unsigned nvic_prio) {
  cb = on_half;
  gpio_clock_on(I2S_PORT);
  RCC_AHB1ENR |= RCC_AHB1ENR_DMA1EN;
  RCC_APB1ENR |= RCC_APB1ENR_SPI2EN;
  pin_af(I2S_WS_PIN); pin_af(I2S_CK_PIN); pin_af(I2S_SD_PIN);

  RCC_CR &= ~RCC_CR_PLLI2SON;
  RCC_PLLI2SCFGR = (hse ? 8u : 16u) | (192u << 6) | (2u << 24) | (5u << 28);   /* M, N, Q=2, R=5 */
  RCC_CR |= RCC_CR_PLLI2SON;
  while (!(RCC_CR & RCC_CR_PLLI2SRDY)) ;

  I2S_SPI->I2SCFGR = 0;
  I2S_SPI->I2SPR = 12u | (1u << 8);              /* I2SDIV=12, ODD=1, MCKOE=0 */
  I2S_SPI->I2SCFGR = (1u << 11) | (2u << 8);     /* I2SMOD, master TX, Philips, 16-bit data/channel */
  I2S_SPI->CR2 = 1u << 1;                        /* TXDMAEN */

  dma_stream_t *s = &DMA1->S[I2S_DMA_STREAM];
  s->CR = 0;
  while (s->CR & DMA_CR_EN) ;
  s->PAR  = (uint32_t)&I2S_SPI->DR;
  s->M0AR = (uint32_t)audio_buf;
  s->NDTR = 2u * AUDIO_BLOCK * 2u;               /* half-words, both halves */
  s->CR = DMA_CR_CHSEL(I2S_DMA_CH) | DMA_CR_DIR_M2P | DMA_CR_MINC | DMA_CR_CIRC | DMA_CR_PSIZE16 |
          DMA_CR_MSIZE16 | DMA_CR_PL(3) | DMA_CR_HTIE | DMA_CR_TCIE | DMA_CR_TEIE;
  nvic_set_priority(I2S_DMA_IRQn, nvic_prio);
  nvic_enable(I2S_DMA_IRQn);
  return 0;
}

void audio_i2s_start(void) {
  DMA1->HIFCR = DMA_ALLF;                        /* stream 4 flags = HISR bits 5:0 */
  DMA1->S[I2S_DMA_STREAM].CR |= DMA_CR_EN;
  I2S_SPI->I2SCFGR |= 1u << 10;                  /* I2SE */
}

void audio_i2s_stop(void) {
  I2S_SPI->I2SCFGR &= ~(1u << 10);
  DMA1->S[I2S_DMA_STREAM].CR &= ~DMA_CR_EN;
}

void DMA1_Stream4_IRQHandler(void) {
  uint32_t f = DMA1->HISR & DMA_ALLF;
  DMA1->HIFCR = f;
  if ((f & DMA_HTIF) && cb) cb(0);               /* DMA now reads half 1: half 0 is free */
  if ((f & DMA_TCIF) && cb) cb(1);               /* DMA wrapped to half 0: half 1 is free */
}
