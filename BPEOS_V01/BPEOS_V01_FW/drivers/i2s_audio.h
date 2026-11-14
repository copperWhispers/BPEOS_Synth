/* i2s_audio - PCM5102A on I2S2 master TX, 48 kHz, 16-bit samples in 32-bit Philips frames
 * (BCK = 64 x Fs = 3.072 MHz), DMA1 Stream4 Ch0 circular over two halves of AUDIO_BLOCK frames.
 * RTOS-agnostic: the DMA ISR calls `on_half(h)` with the half that is now FREE to render. */
#ifndef I2S_AUDIO_H
#define I2S_AUDIO_H
#include <stdint.h>
#include <stdbool.h>
typedef void (*audio_half_cb_t)(uint32_t half);   /* ISR context */
extern int16_t audio_buf[];                        /* [half][frame][L,R] */
int  audio_i2s_init(bool hse, audio_half_cb_t on_half, unsigned nvic_prio);  /* 0 ok, -1 PLLI2S no lock */
void audio_i2s_start(void);                        /* render both halves before calling */
void audio_i2s_stop(void);
uint32_t audio_i2s_halves(void);                   /* DMA half-transfers so far: 750/s when running */
uint32_t audio_i2s_dma_errors(void);
#endif
