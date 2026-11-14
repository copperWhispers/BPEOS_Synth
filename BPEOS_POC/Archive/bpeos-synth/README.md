# bpeos-synth: FreeRTOS polyphonic MIDI synth on the NUCLEO-F446RE

FreeRTOS-Kernel V11.3.1 (ARM_CM4F port, heap_4) from upstream source, bare-metal register drivers,
arm-none-eabi-gcc + Make + OpenOCD on Arch Linux. Builds with `-Wall -Wextra -Werror`, kernel included.
**Not yet run on hardware.**

## 1. Arch Linux setup (once)
```sh
sudo pacman -S --needed arm-none-eabi-gcc arm-none-eabi-newlib arm-none-eabi-binutils \
    arm-none-eabi-gdb openocd make gcc picocom git
sudo usermod -aG uucp "$USER"        # access to /dev/ttyACM0; log out and back in
# The openocd package installs ST-LINK udev rules. Plug the board in (or replug) after installing.
```

## 2. Build, test, flash, watch
```sh
cd bpeos-synth
make test          # host tests: MIDI parser 9/9, synth 22/22
make               # build/bpeos-synth.elf + .bin
make flash         # OpenOCD over the on-board ST-LINK: program, verify, reset
make term          # console at 115200 on /dev/ttyACM0 (quit: Ctrl-A Ctrl-X). TTY=/dev/ttyACM1 make term
```
Debug: `make ocd` in one terminal, `make gdb` in another (`c` to run, Ctrl-C to stop, `bt`, `info threads`).

If OpenOCD can't connect: `openocd -f board/st_nucleo_f4.cfg -c "reset_config srst_only connect_assert_srst"`,
or hold the black RESET button while it starts. Permission errors: `sudo udevadm control --reload-rules && sudo udevadm trigger`, then replug.

## 3. Bring-up checklist (what you should see)
- [ ] LD2 blinks at 1 Hz: tick, scheduler and the software timer are running.
- [ ] Console: `BPEOS synth on NUCLEO-F446RE, HSE 8 MHz bypass, FreeRTOS V11.3.1`. "HSI fallback" means no ST-LINK MCO clock, and the sample rate is about 1 % off.
- [ ] Every 5 s: task table, `underruns 0`, stack high-water marks, heap. Underruns climbing at ~100/s = DMA/I2S not running.
- [ ] Scope: PB13 (BCK) 1.536 MHz, PB12 (LRCK) 48.000 kHz. Keep the captures (DRV-01).
- [ ] With the DAC wired, a 1 s A4 (440 Hz) plays at boot (`BOOT_TEST_TONE` in `config/app_config.h`).
- [ ] MIDI keyboard: notes play and each message is logged, `uart_err 0`.
- [ ] Scope PA8 (D7): high while a block renders. Width vs the 1.33 ms period = audio CPU load (TST-04).
- [ ] A fault prints `*** HARDFAULT ***` with PC/LR/xPSR: `arm-none-eabi-addr2line -e build/bpeos-synth.elf 0x<PC>`.

## 4. Wiring
Schematic: `hw/bpeos_wiring.kicad_sch` (PDF next to it); tick-off wire list: `hw/WIRING.md`.
Every part carries its datasheet link (select it in KiCad and press D). Regenerate with `python3 hw/gen_schematic.py`.

## 5. Layout (follows the requirement groups)
```
config/     FreeRTOSConfig.h (OS-03), app_config.h (sample rate, block, voices, test tone, CC map)
linker/     stm32f446re.ld (TB-02)
startup/    startup_stm32f446.c vector table + reset (TB-02), syscalls.c newlib retarget
rtos/       FreeRTOS-Kernel V11.3.1 subset, pinned (OS-01); see VERSION.txt
bsp/nucleo_f446re/  board.h pin map + IRQ priorities, bsp_clock.c 168 MHz, register map (DRV-08)
drivers/    console_uart (IRQ TX ring), midi_uart, i2s_audio (+PLLI2S, DMA); display/controls/qspi stubs
app/        main.c tasks and RTOS glue, midi.c parser, synth.c engine
tst/        fault.c HardFault/hooks/assert (TST-02), rt_stats.c run-time clock (TST-03)
tests/host/ host unit tests (make test)
hw/         KiCad wiring schematic, PDF, wire list, generator script
docs/       architecture notes
```

## 6. RTOS objects (OS-05)
| Object | Type | From -> to | Why |
|---|---|---|---|
| AudioTask notification | task notification, bits 0/1 | DMA ISR -> AudioTask | fastest wake-up; bit = which half is free, both bits = late |
| `sb_midi` | stream buffer, 128 B | USART1 ISR -> MidiTask | byte stream, one writer, one reader |
| `q_note_evt` | queue 16 x midi_msg_t | MidiTask -> AudioTask | note on/off, pitch bend, all-off |
| `q_params` | queue length 1, `xQueueOverwrite` | Control/MIDI CC/UI -> AudioTask | latest-value mailbox; audio never blocks |
| `q_ui_evt` | queue 8 x button_t | EXTI ISR -> UiTask | (no producer until the buttons exist) |
| `m_console` | mutex | any task | newlib printf isn't reentrant; priority inheritance |
| `hb` | software timer, 500 ms | timer task | LD2 heartbeat |

Interrupt priorities (board.h): DMA audio 5, MIDI UART 6, console 7, EXTI 10. Syscall ceiling 5:
anything that calls a FromISR API must be 5..15 (`_Static_assert` in main.c, `configASSERT` at run time).

## 7. MIDI map
Note on/off (velocity), pitch bend ±2 semitones, Program Change -> waveform (0 sine, 1 square, 2 saw,
3 triangle, wraps), CC74 cutoff, CC71 resonance (stored; filter not resonant yet), CC7 volume, CC120/123 all off.

## 8. Not done yet
Resonant filter (APP-05), OLED (DRV-04), pots/buttons (DRV-06), QSPI + LittleFS + users (USR),
FreeRTOS standard demo tasks (TST-01), CLI (TST-03), static allocation (OS-06), measurements (RT).
