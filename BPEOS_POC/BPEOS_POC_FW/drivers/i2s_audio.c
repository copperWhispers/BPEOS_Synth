/* i2s_audio.c - I2S2 + PLLI2S + DMA1 Stream4 double buffer.
 * PLLI2S: 1 MHz in (HSE 8/8 or HSI 16/16), N=384 -> VCO 384 MHz, R=5 -> I2SCLK 76.8 MHz.
 * With 32-bit channel frames and MCKOE=0: Fs = I2SCLK / (64 x (2 x DIV + ODD))
 *    = 76.8 MHz / (64 x 25) = 48 000 Hz exactly (DIV=12, ODD=1). BCK = 64 x Fs = 3.072 MHz.
 * 16-bit data in a 32-bit frame: one 16-bit DMA write per channel, the I2S pads 16 zero bits.
 * 64 x Fs is the most widely compatible BCK for the PCM5102A's internal PLL (SCK tied low).
 * The I2S APB1 clock source (RCC_DCKCFGR I2S1SRC) is left at its reset value, 00 = PLLI2S_R. */
#include "i2s_audio.h"
#include "board.h"
#include "app_config.h"

int16_t audio_buf[2 * AUDIO_BLOCK * 2];
static audio_half_cb_t cb;
static volatile uint32_t halves, dma_errors;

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
  /* M = 8 (HSE) or 16 (HSI) -> 1 MHz; N = 384; P = /4 (01); Q = 4; R = 5 */
  RCC_PLLI2SCFGR = (hse ? 8u : 16u) | (384u << 6) | (1u << 16) | (4u << 24) | (5u << 28);
  RCC_CR |= RCC_CR_PLLI2SON;
  uint32_t n = 1000000u;
  while (!(RCC_CR & RCC_CR_PLLI2SRDY) && --n) ;
  if (!n) return -1;

  I2S_SPI->I2SCFGR = 0;
  I2S_SPI->I2SPR = 12u | (1u << 8);              /* I2SDIV=12, ODD=1, MCKOE=0 */
  I2S_SPI->I2SCFGR = (1u << 11) | (2u << 8) | 1u;/* I2SMOD, master TX, Philips, 16-bit data, CHLEN=32-bit */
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

uint32_t audio_i2s_halves(void) { return halves; }
uint32_t audio_i2s_dma_errors(void) { return dma_errors; }

void DMA1_Stream4_IRQHandler(void) {
  uint32_t f = DMA1->HISR & DMA_ALLF;
  DMA1->HIFCR = f;
  if (f & DMA_TEIF) dma_errors++;
  if (f & DMA_HTIF) { halves++; if (cb) cb(0); }  /* DMA now reads half 1: half 0 is free */
  if (f & DMA_TCIF) { halves++; if (cb) cb(1); }  /* DMA wrapped to half 0: half 1 is free */
}
