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

/* Wired on the breadboard, drivers still stubs (see hw/bpeos_wiring.kicad_sch):
 *   OLED SSD1306  I2C1 PB8 SCL / PB9 SDA AF4, addr 0x3C
 *   W25Q128       QUADSPI PB2 CLK AF9, PB6 NCS AF10, PC9 IO0 AF9, PC10 IO1 AF9.
 *                 The 64-pin F446RE has no QUADSPI_BK1_IO2 pin, so quad mode is impossible:
 *                 single/dual SPI only, /WP and /HOLD tied to 3V3. [CHECK DS10693 table 11]
 *   Pot (cutoff)  PA0 = ADC1_IN0 (A0). Spare ADC inputs: PA4 IN4, PB0 IN8, PC1 IN11.
 *   Buttons       PC0 = UP, PC2 = DOWN, to GND with internal pull-ups; PC13 = on-board user button */

/* NVIC priorities (0 = most urgent). Any ISR that calls a FromISR API must be
 * >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY (5). Checked with _Static_assert in app/main.c. */
#define PRIO_DMA_AUDIO 5u
#define PRIO_MIDI_UART 6u
#define PRIO_CONSOLE   7u
#define PRIO_EXTI      10u
#endif
