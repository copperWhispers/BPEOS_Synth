# bpeos-fw: FreeRTOS polyphonic synth (NUCLEO-F446RE)

arm-none-eabi-gcc + Make + OpenOCD. FreeRTOS-Kernel **V11.3.1** (ARM_CM4F port, heap_4), vendored in `third_party/` (MIT).
Design: `../../docs/bpeos/BPEOS_architecture.md`. **Nothing here has run on hardware.**

## Build / flash
```
make            # build/bpeos-fw.elf + .bin; -Wall -Wextra -Werror on every file, kernel included
make test       # host test of the MIDI parser (4/4)
make flash      # OpenOCD, board/st_nucleo_f4.cfg
make debug      # OpenOCD + gdb; on a hang: `p assert_file`, `p assert_line`
make freertos   # re-clone the V11.3.1 tag to /tmp/frk (then copy the subset listed in VERSION.txt)
```
Build on 16 Oct 2026: 0 warnings, text 29192 B, data 140 B, bss 51180 B (48 KB of that is the FreeRTOS heap).
The FreeRTOS kernel sources build warning-free with these flags, so no per-file suppression is used (the old `-w` override was removed).

## Layout
```
include/FreeRTOSConfig.h   168 MHz, 1 kHz tick, prio bits 4, syscall ceiling 5, assert, stack check 2, run-time stats
include/bpeos_hw.h         extra RCC/PLL/FLASH/DMA1/NVIC registers (extends ../common/stm32f446_regs.h)
src/clock_f446.c           168 MHz PLL (HSE bypass, HSI fallback), ported from team/firmwore/common/board.c
src/audio_i2s.c            I2S2 + PLLI2S 48 kHz + DMA1 S4 circular double buffer, ported from team/firmwore/synth/i2s_audio.c
src/midi_uart.c            USART1 RX 31250 Bd (DIN MIDI), RXNE IRQ
src/midi.c, src/synth.c    portable MIDI parser and 8-voice/4-wave engine (unchanged)
src/drivers_stub.c         display, pots/buttons, QSPI: still stubs
src/main.c                 the only RTOS glue: queues, tasks, ISR->task callbacks, hooks
```
The drivers know nothing about FreeRTOS: each takes a plain C callback that runs in the ISR. `main.c` turns that callback into a task notification or a queue send.

## Architecture
```mermaid
flowchart LR
  KB[MIDI keyboard] -->|DIN, 6N138| U1[USART1 RX ISR prio 6]
  U1 -->|q_midi_bytes 64 x u8| MT[MidiTask p4]
  MT -->|q_note_evt 16 x midi_msg_t| AT[AudioTask p5]
  MT -->|LOG mutex| CON[USART2 console]
  CT[ControlTask p3, 10 ms] -->|q_params len 1, overwrite| AT
  BTN[buttons EXTI prio 10, TODO] -->|q_ui_evt 8 x button_t| UT[UiTask p2] -->|q_params| AT
  UT --> OLED[SSD1306 stub]
  AT -->|render free half| BUF[(audio_buf 2 x 64 frames)] --> DMA[DMA1 S4 circular] --> I2S[I2S2] --> DAC[PCM5102A]
  DMA -.HT/TC IRQ prio 5: xTaskNotifyFromISR bit0/bit1.-> AT
  ST[StorageTask p1] --> QSPI[W25Q128 stub]
  LG[LoggerTask p1, 5 s] --> CON
  HB[HeartbeatTask p1] --> LED[LD2 PA5]
```

## Tasks and queues
| Task | Prio | Stack (words) | Wakes on | Job |
|---|---|---|---|---|
| AudioTask | 5 | 512 | Notification from DMA1_Stream4 ISR (every 1.33 ms) | Drain notes/params, render the free half (64 frames) |
| MidiTask | 4 | 384 | `q_midi_bytes` | Parse MIDI, send to `q_note_evt`, log |
| ControlTask | 3 | 256 | `vTaskDelayUntil` 10 ms | Pots → cutoff/res/volume → `q_params` |
| UiTask | 2 | 384 | `q_ui_evt` | Change waveform, redraw |
| StorageTask | 1 | 384 | — (TODO request queue) | QSPI ID / samples |
| LoggerTask | 1 | 512 | 5 s | Run-time stats, stack high-water marks, heap, underruns, MIDI drops, UART errors |
| HeartbeatTask | 1 | 128 | 500 ms | Toggle LD2 (proves tick + scheduler are running) |
| Idle / Tmr Svc | 0 / 2 | 128 / 256 | kernel | |

| Queue / object | Size | Producer → consumer |
|---|---|---|
| `q_midi_bytes` | 64 × u8 | USART1 ISR → MidiTask |
| `q_note_evt` | 16 × midi_msg_t | MidiTask → AudioTask |
| `q_ui_evt` | 8 × button_t | EXTI ISR (TODO) → UiTask |
| `q_params` | 1 × synth_params_t, `xQueueOverwrite` | Control/UI → AudioTask (mailbox) |
| `m_console` | mutex | anyone calling `LOG`/printf |
| AudioTask notification | bits 0/1 | DMA ISR → AudioTask |

## ISR priority rules (STM32F4 has 4 priority bits, 0 = most urgent)
- `configKERNEL_INTERRUPT_PRIORITY` = 15 (lowest): SysTick and PendSV run below every peripheral.
- `configMAX_SYSCALL_INTERRUPT_PRIORITY` = 5 (`5 << 4` = 0x50 in BASEPRI). While the kernel is in a critical section, BASEPRI masks priorities 5 to 15.
- **An ISR that calls any `...FromISR` API must have priority 5 to 15.** In use: DMA audio 5, USART1 6, EXTI 10 (planned). `main.c` checks this with `_Static_assert`, and at run time `configASSERT` lets the port's `vPortValidateInterruptPriority()` catch mistakes.
- Priorities 0 to 4 are never masked by the kernel, so they get the lowest jitter, but they **must not** call FreeRTOS APIs. None are used at the moment.
- Never call a blocking API (anything without `FromISR`) from an ISR.
- SVC, PendSV and SysTick are mapped to `vPortSVCHandler`, `xPortPendSVHandler` and `xPortSysTickHandler` with `#define`s in FreeRTOSConfig.h, so port.c provides them. They replace the weak aliases in `../common/startup_f446.c` (checked in the built vector table). Nothing else touches SysTick.

## Untested / TODO
- Nothing has run on hardware: clock switch, PLLI2S 48 kHz, I2S2 framing on the PCM5102A, the DMA flag bits, USART1 at 31250 Bd, and console baud (0x16D at 42 MHz) are all unverified. Check them with a scope or logic analyser.
- USB-MIDI is not implemented (the clock is 168 MHz, so the 48 MHz USB clock is ready). DIN MIDI only.
- Display, pots (ADC + DMA2 S0), EXTI buttons and QSPI are still stubs, so `q_ui_evt` has no producer yet.
- Synth: ADSR (default 5ms/100ms/0.7/200ms) and oldest-voice stealing merged; 22 host tests pass. Untested on hardware.
- newlib-nano `printf` is not reentrant across tasks (`configUSE_NEWLIB_REENTRANT` = 0). The console mutex serialises it, but `printf` in `main()` before the scheduler starts is fine only because there is a single thread at that point.
- `rt_stats_counter` wraps after about 1.8 h, so long-run percentages get skewed.

## Study notes (study aid, not text for submission)
- **Tasks and the scheduler.** Each task has its own stack and a priority. The scheduler always runs the highest-priority task that is *Ready*. Preemption (`configUSE_PREEMPTION 1`) means a higher-priority task becomes Ready (for example, from an ISR) and switches in straight away, without waiting for the next tick. AudioTask is highest because missing its 1.33 ms deadline is audible.
- **Blocking is how tasks sleep.** `xQueueReceive(..., portMAX_DELAY)` and `ulTaskNotifyTake`/`xTaskNotifyWait` move a task to *Blocked*, so it uses no CPU. Lower tasks run only when the higher ones are blocked. That is why every task here waits on something.
- **Tick.** SysTick fires at 1 kHz (`configTICK_RATE_HZ`). It drives delays and timeouts. `vTaskDelayUntil` gives a fixed period without drift. `vTaskDelay` is relative and drifts.
- **Context switch: SVC, PendSV, SysTick.** SVC starts the first task. PendSV does the actual switch, at the lowest priority, so it never preempts a real ISR. SysTick advances time and pends PendSV when needed. `portYIELD_FROM_ISR(woken)` pends PendSV when an ISR unblocked a higher-priority task, so the switch happens as soon as the ISR exits.
- **BASEPRI and the syscall ceiling.** Kernel critical sections do not disable all interrupts. They raise BASEPRI to the ceiling (5), so urgent ISRs (0 to 4) still run. In exchange, those ISRs cannot use the kernel. On STM32 the priority value sits in the top 4 bits, which is why the config shifts by `8 - configPRIO_BITS`.
- **Direct-to-task notifications.** Each task has a built-in 32-bit notification value. It is faster and smaller than a semaphore or queue when exactly one task waits. Here `eSetBits` tells AudioTask *which* half is free, and seeing both bits at once means it fell behind (an underrun).
- **Double buffering with DMA.** DMA plays one half while the CPU fills the other. The half-transfer (HT) interrupt means half 0 is free. Transfer-complete (TC) means half 1 is free. The render must finish in under one half period.
- **Queues copy by value.** That makes them safe across tasks and ISRs. A length-1 queue with `xQueueOverwrite` is a "mailbox": the reader always gets the newest value and the writer never blocks. That suits parameters, where stale values do not matter.
- **Mutex vs. binary semaphore.** A mutex has priority inheritance, so a low-priority holder is temporarily boosted. That limits *priority inversion* while LoggerTask holds the console. ISRs cannot take a mutex.
- **Critical sections.** `taskENTER_CRITICAL()` protects the shared `params` struct between ControlTask and UiTask. Keep them a few instructions long.
- **heap_4.** First-fit allocation with coalescing of free blocks, from a static array of `configTOTAL_HEAP_SIZE`. All objects here are created once at boot, so fragmentation is not a concern. `xPortGetMinimumEverFreeHeapSize` shows the headroom.
- **Stack overflow check (method 2).** On every switch-out, the kernel checks that the last 16 bytes of the stack still hold the fill pattern, and calls `vApplicationStackOverflowHook` if not. `uxTaskGetStackHighWaterMark` reports the minimum free stack (in words) so you can size the stacks.
- **configASSERT.** Turns API misuse (a bad ISR priority, a NULL handle) into a trap at a known file and line instead of silent corruption.
- **Run-time stats.** A fast counter (DWT CYCCNT / 256) is sampled on every switch. `vTaskGetRunTimeStats` prints each task's share of CPU time. Idle% gives a direct reading of CPU load for the < 70 % target.
