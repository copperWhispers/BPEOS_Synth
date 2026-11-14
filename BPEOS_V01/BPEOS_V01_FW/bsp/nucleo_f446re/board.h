/* board.h - BSP for NUCLEO-F446RE (DRV-08). Every pin, peripheral instance, clock and IRQ choice
 * lives here, so moving to the custom PCB means replacing this folder only.
 * [CHECK] each AF against DS10693 table 11 before wiring anything new. */
#ifndef BOARD_H
#define BOARD_H
#include "stm32f446_regs.h"

#define BOARD_NAME "NUCLEO-F446RE"

/* Clocks (set by bsp_clock_init): HSE 8 MHz bypass from the ST-LINK MCO, HSI 16 MHz fallback. */
#define CPU_HZ   168000000u
#define PCLK1_HZ  42000000u
#define PCLK2_HZ  84000000u

/* User LED LD2 */
#define LED_PORT GPIOA
#define LED_PIN  5u

/* Scope trace pin: high while AudioTask renders a block (TST-04). Arduino D7. */
#define TRACE_PORT GPIOA
#define TRACE_PIN  8u

/* Console: USART2 PA2 TX / PA3 RX -> ST-LINK virtual COM port (/dev/ttyACM0) */
#define CON_USART    USART2
#define CON_PORT     GPIOA
#define CON_TX_PIN   2u
#define CON_RX_PIN   3u
#define CON_AF       7u
#define CON_IRQn     USART2_IRQn
#define CON_PCLK_HZ  PCLK1_HZ
#define CON_BAUD     115200u

/* MIDI IN: 6N138 output -> USART1 RX PA10 (Arduino D2), 31250 baud */
#define MIDI_USART   USART1
#define MIDI_PORT    GPIOA
#define MIDI_RX_PIN  10u
#define MIDI_AF      7u
#define MIDI_IRQn    USART1_IRQn
#define MIDI_PCLK_HZ PCLK2_HZ

/* Audio: PCM5102A on I2S2 master TX, DMA1 Stream4 Channel0 (SPI2_TX).
 * PB12 = LRCK/WS, PB13 = BCK, PB15 = DIN. PCM5102A SCK -> GND (internal PLL). */
#define I2S_SPI      SPI2
#define I2S_PORT     GPIOB
#define I2S_WS_PIN   12u
#define I2S_CK_PIN   13u
#define I2S_SD_PIN   15u
#define I2S_AF       5u
#define I2S_DMA_STREAM 4u
#define I2S_DMA_CH     0u
#define I2S_DMA_IRQn   DMA1_Stream4_IRQn

/* OLED: SSD1306 128x64 on I2C1, PB8 = SCL (D15), PB9 = SDA (D14), AF4, open drain.
 * 100 kHz standard mode (the timing proven on the bench): CCR = 42 MHz / (2 x 100 kHz) = 210,
 * TRISE = 1000 ns x 42 MHz + 1 = 43. */
#define OLED_I2C_BASE 0x40005400u      /* I2C1 */
#define OLED_PORT     GPIOB
#define OLED_SCL_PIN  8u
#define OLED_SDA_PIN  9u
#define OLED_AF       4u
#define OLED_ADDR     0x3Cu
#define OLED_I2C_CCR   210u
#define OLED_I2C_TRISE 43u

/* Front panel: one pot (filter cutoff) and two buttons to GND with internal pull-ups. */
#define POT_PORT      GPIOA
#define POT_PIN       0u               /* PA0 = ADC1_IN0, Arduino A0 */
#define POT_ADC_CH    0u
#define BTN_PORT      GPIOC
#define BTN_UP_PIN    0u               /* PC0, Arduino A5 */
#define BTN_DOWN_PIN  2u               /* PC2, CN7-35 */

/* Flash (driver still a stub): W25Q128 on QUADSPI, PB2 CLK AF9, PB6 NCS AF10, PC9 IO0 AF9,
 * PC10 IO1 AF9. The 64-pin F446RE has no QUADSPI_BK1_IO2 pin, so quad mode is impossible:
 * single/dual SPI only, /WP and /HOLD tied to 3V3. */

/* NVIC priorities (0 = most urgent). Any ISR that calls a FromISR API must be
 * >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY (5). Checked with _Static_assert in app/main.c. */
#define PRIO_DMA_AUDIO 5u
#define PRIO_MIDI_UART 6u
#define PRIO_CONSOLE   7u
#endif
