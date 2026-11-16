# bpeos-synth v0.2: FreeRTOS polyphonic MIDI synth on the NUCLEO-F446RE

FreeRTOS-Kernel V11.3.1 from upstream source, register-level drivers, arm-none-eabi-gcc + Make +
OpenOCD on Arch Linux. Builds with `-Wall -Wextra -Werror`.
Next steps: **`docs/ROADMAP.md`**. How it fits together: `docs/ARCHITECTURE.md`. Changes: `CHANGELOG.md`.

## Setup (once, Arch)
```sh
sudo pacman -S --needed arm-none-eabi-gcc arm-none-eabi-newlib arm-none-eabi-binutils \
    arm-none-eabi-gdb openocd make gcc picocom git
sudo usermod -aG uucp "$USER"        # serial port access; log out and back in
```

## Build, flash, watch
```sh
make test          # host tests: MIDI parser 9/9, synth 30/30
make               # build/bpeos-synth.elf
make flash         # OpenOCD via the on-board ST-LINK
make term          # console, 115200 on /dev/ttyACM0 (quit: Ctrl-A Ctrl-X)
make ocd / make gdb   # debug, two terminals
```

## What you should see
- LD2 (green, user LED): 1 Hz even blink = running and audio OK; 5 Hz = running but audio failed;
  ~8 Hz flicker = crashed (console says why); off or stuck = firmware not running.
- Console: `BPEOS synth v0.2 on NUCLEO-F446RE, HSE 8 MHz bypass, FreeRTOS V11.3.1`, then
  `AUDIO: I2S DMA running ...`, then every 5 s a task table and `audio 750 blocks/s ... underruns 0`.
- OLED: `BPEOS SYNTH`, wave, cutoff %, voices, last note, audio state.
- With the DAC wired: a continuous A4 (440 Hz) until the first MIDI note (`TEST_TONE_MODE` in `config/app_config.h`).
- Scope: PB13 BCK 3.072 MHz, PB12 LRCK 48 kHz, PA8 high while a block renders.

## Controls
| Input | Does |
|---|---|
| Pot (PA0) | filter cutoff |
| UP / DOWN (PC0 / PC2) | waveform: Sine, Square, Saw, Triangle, Arp |
| MIDI note on/off, velocity | play, up to 8 voices, oldest stolen |
| Pitch bend | +/-2 semitones |
| CC74 / CC71 / CC7 | cutoff / resonance (stored, filter not resonant yet) / volume |
| Program Change | waveform (0 sine, 1 square, 2 saw, 3 triangle, 4 arp, wraps) |
| CC120 / CC123 | all off |

Arp is a square wave. Hold one key and it loops four notes from that key: root, major third, fifth, octave (200 ms each).

## Troubleshooting
- **`can't set config #1, error -71` in dmesg**: host-side USB problem (seen on the desktop, not the
  laptop). Flash from the laptop. Sometimes `echo 1 | sudo tee /sys/bus/usb/devices/<bus-port>/bConfigurationValue` revives it.
- **OpenOCD `init failed` with no `STLINK` line**: the ST-LINK isn't enumerated; check `lsusb | grep 0483`.
- **No sound**: follow `docs/ROADMAP.md` step 1; the console says whether the I2S DMA is running.
- **`*** HARDFAULT ***`**: `arm-none-eabi-addr2line -e build/bpeos-synth.elf 0x<PC>`.

## Layout
```
app/        main.c tasks + RTOS glue, synth.c engine, midi.c parser
drivers/    console_uart, midi_uart, i2s_audio, display, controls, qspi_flash (stub)
bsp/        nucleo_f446re/board.h (all pins, IRQs, priorities), clocks, register map
config/     FreeRTOSConfig.h, app_config.h
rtos/       FreeRTOS-Kernel V11.3.1 (ARM_CM4F, heap_4)
startup/    vector table, reset, newlib syscalls
linker/     stm32f446re.ld
tst/        HardFault report, hooks, run-time stats clock
tests/host/ host unit tests
hw/         KiCad wiring schematic + PDF, tick-off wire list, generator script
docs/       ARCHITECTURE.md, ROADMAP.md
```
