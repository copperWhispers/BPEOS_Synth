# Changelog

## v0.2 (2026-10-20)
- **Audio**: I2S now uses 32-bit channel frames (BCK 64 x Fs = 3.072 MHz, PLLI2S N=384), the most
  compatible mode for the PCM5102A PLL. PLLI2S lock has a timeout. DMA half-transfers and transfer
  errors are counted; the console and OLED report whether audio is actually running.
- **Test tone**: `TEST_TONE_MODE` 0 off / 1 one second / 2 held until the first MIDI note (default).
- **Output stage**: mix gain 0.35 + cubic soft clip; default volume 0.8 (was ~4x quieter).
- **Display**: the bench-proven SSD1306 driver, moved onto `board.h`, static framebuffer (was 1 KB on
  the UI task stack), full 5x7 font with digits and punctuation, per-row updates, disables itself
  if the display doesn't ACK. Status screen: wave, cutoff, voices, last note, audio health.
- **Controls**: real pot on PA0 (ADC1, smoothed) -> cutoff; buttons PC0/PC2 (debounced) -> waveform.
- **Logger**: audio blocks/s (expect 750), DMA errors, OLED state.
- **LD2 status codes**: 1 Hz OK, 5 Hz audio failed, ~8 Hz flicker after a crash.
- **Cleanup**: removed outdated docs; added `docs/ARCHITECTURE.md`, `docs/ROADMAP.md`.

## v0.1 (2026-10-20)
- First tree: FreeRTOS V11.3.1 port, clocks, console, MIDI UART, I2S DMA, synth engine, host tests.
