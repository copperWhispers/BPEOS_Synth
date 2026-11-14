# BPEOS synth: architecture (v0.2)

## Hardware
NUCLEO-F446RE (Cortex-M4F, 168 MHz) on a breadboard with a PCM5102A I2S DAC, SSD1306 OLED,
6N138 MIDI input, W25Q128 flash, one pot and two buttons. Wiring: `hw/bpeos_wiring.pdf`, `hw/WIRING.md`.

| Function | Peripheral | Pins | Notes |
|---|---|---|---|
| Audio out | I2S2 master TX + DMA1 S4 | PB12 LRCK, PB13 BCK, PB15 DIN | 48 kHz, 16-bit in 32-bit frames, BCK 3.072 MHz |
| MIDI in | USART1 RX, IRQ | PA10 (D2) | 31 250 baud via 6N138 |
| Console | USART2, IRQ TX ring | PA2/PA3 (ST-LINK VCP) | 115 200 baud |
| OLED | I2C1, polled 100 kHz | PB8 SCL, PB9 SDA | 0x3C, per-page updates |
| Pot | ADC1_IN0, polled | PA0 (A0) | filter cutoff |
| Buttons | GPIO, polled + debounce | PC0 UP (A5), PC2 DOWN | internal pull-ups |
| Flash | QUADSPI (stub) | PB2, PB6, PC9, PC10 | single/dual SPI only on the 64-pin part |
| Status LED | GPIO | PA5 (LD2) | 1 Hz OK, 5 Hz audio failed, ~8 Hz flicker crashed |
| Trace | GPIO | PA8 (D7) | high while a block renders |

Clocks: HSE 8 MHz bypass from the ST-LINK -> PLL 336 MHz VCO -> 168 MHz SYSCLK, APB1 42 MHz,
APB2 84 MHz, 48 MHz for USB. PLLI2S: 1 MHz x 384 / 5 = 76.8 MHz -> 48 000 Hz exactly.

## Software layers
```
app/      main.c (tasks + RTOS glue), synth.c (engine), midi.c (parser)   portable C except main.c
drivers/  console_uart, midi_uart, i2s_audio, display, controls, qspi_flash   register level, RTOS-agnostic
bsp/      board.h (every pin/IRQ/priority), bsp_clock.c, register map      replace for the custom PCB
rtos/     FreeRTOS-Kernel V11.3.1, ARM_CM4F port, heap_4                   pinned upstream source
startup/  vector table, reset, newlib syscalls;  linker/ memory map;  tst/ fault handlers + stats clock
```
Drivers never call FreeRTOS. They take a callback, which `main.c` turns into a notification or
buffer write. That keeps them host-testable and portable.

## Tasks and objects
| Task | Prio | Wakes on | Job |
|---|---|---|---|
| audio | 5 | task notification from DMA half/full ISR | render 64 frames, 1.33 ms deadline |
| midi | 4 | `sb_midi` stream buffer (USART1 ISR) | parse; notes/bend -> `q_note_evt`; CC/program -> params |
| ctrl | 3 | 10 ms period | pot -> cutoff, buttons -> `q_ui_evt` |
| ui | 2 | `q_ui_evt` or 200 ms | wave select, OLED status |
| store | 1 | - | flash/profiles (TODO) |
| log | 1 | 5 s | run-time stats, audio health, stacks, heap |
| Tmr Svc | 2 | kernel | LD2 status pattern (100 ms timer) |

`q_params` is a length-1 queue written with `xQueueOverwrite` (latest value wins), so the audio
task never blocks on a parameter change. `m_console` serialises printf (newlib is not reentrant).

Interrupt priorities: DMA audio 5, MIDI UART 6, console 7. Syscall ceiling 5 (`configMAX_SYSCALL_INTERRUPT_PRIORITY`).

## Audio path
DMA reads `audio_buf` (2 halves x 64 frames x L/R) in a circle. At half and full transfer the ISR
notifies the audio task with the half that is free; the task applies queued events and renders that
half. Both halves pending = late (counted as an underrun). No notification for 10 ms = DMA stopped.

Synth: up to 8 voices, 4 waveforms, linear ADSR (5/100/0.7/200 ms), oldest-voice stealing, pitch
bend +/-2 semitones, one-pole low-pass, mix gain 0.35 into a cubic soft clipper.
