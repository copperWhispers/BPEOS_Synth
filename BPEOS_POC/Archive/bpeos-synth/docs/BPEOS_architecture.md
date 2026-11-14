---
title: "BPEOS: FreeRTOS Polyphonic Digital Synthesiser on STM32F446 (architecture and design)"
subtitle: "DRAFT v0.1 for Kylian's review: for the Craig Duffy meeting"
author: "Kylian Delaplassette"
date: "16 October 2026"
lang: en-GB
---

# 1 Purpose and scope
This document describes a polyphonic digital synthesiser built on FreeRTOS on a NUCLEO-F446RE. It takes MIDI in, drives audio out through a PCM5102A I2S DAC, an amplifier and a speaker, shows a waveform menu on an I2C display, takes pots and buttons as inputs, and stores samples, animations and profiles in QSPI flash. The build host is Arch Linux with arm-none-eabi-gcc, Make and OpenOCD, and Newlib (nano) is used for libm and printf. The lwIP-over-SPI-Ethernet feature is a **stretch goal**. Sources: Kylian's BPEOS design document, the draw.io "BPEOS_Digital_Synth_HL", and the Craig prep card of 15 Oct.

# 2 Requirements (from the design doc), with proposed acceptance tests

| ID | Requirement | Proposed verification [CHECK targets] |
|---|---|---|
| R1 | Decode MIDI messages and print the note on the console | Keyboard plus a log; host unit test of the parser (`make test`) |
| R2 | Output a tone matching the MIDI input to the amplifier/speaker | Scope/tuner on the DAC output; A4 = 440 Hz ± [CHECK] cents |
| R3 | Display 4 waveforms and navigate between them with buttons | Demo |
| R4 | Display the selected tone | Demo |
| R5 | Shape the filtering with pots | Audible change plus logged parameter values |
| R6 | Run everything simultaneously under FreeRTOS | No audio underruns over a [CHECK] min stress test; run-time stats |
| R7 | Log MIDI events, errors and task statistics over UART | `vTaskGetRunTimeStats` output every 5 s |
| S1 (stretch) | lwIP over an SPI Ethernet module to exchange sound settings | Out of the Core tier |

Measurable targets to agree with Craig: polyphony ([CHECK] 8 voices), sample rate (48 kHz, 16-bit stereo), MIDI-to-sound latency (< [CHECK] 5 ms), and CPU load (< [CHECK] 70 %).

# 3 Architecture

```mermaid
flowchart LR
  KB[MIDI keyboard] -->|5-pin DIN| OPTO[6N138 optoisolator] -->|31250 Bd| U1[USART1 RX ISR]
  U1 -->|q_midi_bytes| MT[MidiTask p4]
  MT -->|q_note_evt| AT[AudioTask p5]
  POTS[4 pots] --> ADC[ADC1 scan + DMA2 S0] --> CT[ControlTask p3]
  BTN[buttons EXTI] -->|q_ui_evt| UT[UiTask p2] --> OLED[SSD1306 I2C1]
  CT -->|q_params overwrite| AT
  UT -->|q_params overwrite| AT
  AT -->|render half-buffer| BUF[(audio_buf x2)] --> DMA[DMA1 S4 circular] --> I2S[I2S2] --> DAC[PCM5102A] --> AMP[Amp + speaker]
  DMA -.half/complete IRQ: task notify.-> AT
  ST[StorageTask p1] <--> QSPI[W25Q128 QUADSPI]
  LG[LoggerTask p1] --> UART2[USART2 to ST-LINK VCP]
```

## 3.1 FreeRTOS tasks

| Task | Prio | Stack (words) | Trigger | Job |
|---|---|---|---|---|
| AudioTask | 5 (highest) | 512 | Notification from the DMA half/complete ISR (every 1.33 ms at 64 frames/48 kHz) | Drain note events and params; render 64 stereo frames into the free half |
| MidiTask | 4 | 256 | `q_midi_bytes` | Run the MIDI parser (running status, vel-0 = off), send to `q_note_evt`, print to the console |
| ControlTask | 3 | 256 | Period of 10 ms | Read the pot DMA buffer and map to cutoff/resonance/volume |
| UiTask | 2 | 384 | `q_ui_evt` | Waveform menu; redraw the display |
| StorageTask | 1 | 256 | Request queue (TODO) | QSPI reads/writes: samples, animations, profiles |
| LoggerTask | 1 | 512 | Period of 5 s | Run-time stats and error log over UART |

## 3.2 Queues, synchronisation and ISRs
- `q_midi_bytes` (64 × u8): USART1 RXNE ISR → MidiTask. A DMA2 Stream2 circular RX with idle-line detection is an alternative.
- `q_note_evt` (16 × midi_msg_t): MidiTask → AudioTask.
- `q_ui_evt` (8 × button_t): EXTI ISRs → UiTask (debounced in the task).
- `q_params` (length 1, `xQueueOverwrite`): latest-value mailbox → AudioTask. This avoids a mutex in the audio path.
- AudioTask is woken by a direct-to-task notification from `DMA1_Stream4_IRQHandler`.
- Interrupt priorities: ISRs that call FreeRTOS APIs use NVIC priority ≥ 5 (`configMAX_SYSCALL_INTERRUPT_PRIORITY`). Suggested: DMA audio 5, USART1 6, EXTI 10.

## 3.3 DMA plan [CHECK against RM0390 DMA request tables]

| Function | DMA | Stream / channel | Mode |
|---|---|---|---|
| I2S2 TX (SPI2_TX) audio | DMA1 | S4 / Ch0 | Circular, half + complete interrupts |
| ADC1 pots | DMA2 | S0 / Ch0 | Circular, TIM-triggered scan |
| USART1 RX (MIDI) option | DMA2 | S2 / Ch4 | Circular + IDLE |
| I2C1 TX display | DMA1 | S6 / Ch1 | Normal, per frame |
| USART2 TX logs (optional) | DMA1 | S6 / Ch4: **clashes with I2C1 TX on S6**, so use S7 or interrupt-driven TX | [CHECK] |

# 4 Pin map proposal (NUCLEO-F446RE) [CHECK every AF in DS10693 Table 11]

| Function | Pin | AF | Note |
|---|---|---|---|
| I2S2_WS | PB12 | AF5 | To PCM5102A LRCK |
| I2S2_CK | PB13 | AF5 | To BCK; PCM5102A SCK tied to GND (internal PLL) |
| I2S2_SD | PB15 | AF5 | To DIN |
| USART1_RX (MIDI) | PA10 | AF7 | Optoisolator output, pull-up to 3V3 |
| I2C1_SCL / SDA | PB8 / PB9 | AF4 | SSD1306, 0x3C, 400 kHz |
| QUADSPI_CLK | PB2 | AF9 | W25Q128 |
| QUADSPI_BK1_NCS | PB6 | AF10 | |
| QUADSPI_BK1_IO0..1 | PC9, PC10 | AF9 | No BK1_IO2 pin on the 64-pin F446RE: single/dual SPI, /WP and /HOLD tied high |
| Pots ADC1 | PA0 (IN0), PA4 (IN4), PB0 (IN8), PC1 (IN11) | analogue | |
| Buttons | PC13 (user), PC0, PC2, PC3 | EXTI | Internal pull-ups |
| Console | PA2 / PA3 | AF7 | USART2 to the ST-LINK VCP |
| LED | PA5 | GPIO | LD2 |
| Stretch: Ethernet (ENC28J60/W5500) | SPI1 PA5/PA6/PA7 + CS PB4 | AF5 | PA5 is shared with LD2, so drop the LED in that build |

The meeting card says "W25Q128 on SPI" while the design doc says "QSPI flash". This proposal uses QUADSPI; plain SPI3 is the fallback.

# 5 Clocks
The skeleton currently runs on the 16 MHz HSI. Target: an HSE bypass from the ST-LINK 8 MHz MCO and the PLL to 180 MHz SYSCLK (APB1 45 MHz, APB2 90 MHz), with PLLI2S configured for 48 kHz (or 44.1 kHz) with low error [CHECK RM0390 I2S clock table].

# 6 Firmware structure
See `fw/bpeos-fw/README.md`. Modules: `midi` (parser, host-tested), `synth` (voices, 4 waveforms, filter), `audio_i2s`, `display`, `controls`, `qspi_flash` (stubs), `main.c` (tasks/queues), and the FreeRTOS V11.3.1 kernel (ARM_CM4F port, heap_4).

# 7 Open questions for Craig (pick two or three)
1. Does this task/queue design meet the Core-tier bar, or does he want a specific pattern (for example, a stream buffer for MIDI, or a mutex instead of the overwrite mailbox)?
2. Freeze this pin map now (I2S2, QUADSPI, I2C1, USART1), or after the first scheduler tick on hardware?
3. Bare-metal register drivers or ST HAL/LL? This skeleton is bare metal.
4. Target numbers: polyphony, latency, sample rate, CPU load. What counts as "rapid audio processing"?
5. Keep the lwIP stretch goal, given the 31 Dec own target and the 7 Jan 2027 deadline?
6. Can toolchain/driver code be shared with his BCI FYP (same STM32F446)? How should he declare reuse?
7. University IP for coursework designs that could later be sold as kits.
