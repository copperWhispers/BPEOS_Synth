# BPEOS synth: path to a fully working synth

Work top to bottom, as fast as each check passes. Each step ends with something you can see or hear; don't start the next one
until the exit check passes. Commit and tag after every step (`git tag step-1` ...): that history
is your DOC-01 evidence. Requirement IDs refer to requirements v0.1. Flash from the **laptop**
(the desktop's USB -71 error is a host problem: park it).

## Where it stands (20 Oct)
- [x] Toolchain, build, flash and console work on the laptop
- [x] FreeRTOS running; OLED driver proven on the bench
- [ ] Audio: no sound yet; unknown whether DMA runs or the DAC/analog side is at fault
- [ ] MIDI: wired, not confirmed

---

## Step 0: baseline v0.2
- [ ] `make clean && make && make flash`, then `make term`
- [ ] Console: `BPEOS synth v0.2 ... HSE 8 MHz bypass ...`
- [ ] LD2 blinks at 1 Hz (5 Hz = audio failed, fast flicker = crashed); OLED shows `BPEOS SYNTH` and the status rows
- [ ] Logger every 5 s shows `audio 750 blocks/s`
- **Exit:** all four true. If the OLED is blank, the console says `OLED: no ACK`.

## Step 1: sound
`TEST_TONE_MODE 2` plays a continuous A4 from boot until the first MIDI note.

1. Firmware side: read the console.
   - `AUDIO: PLLI2S did not lock` or `AUDIO: DMA not running` -> firmware/clock problem: send me the log.
   - `AUDIO: I2S DMA running` and `audio 750 blocks/s` -> the MCU is streaming. The fault is wiring or DAC. Continue.
2. Signals at the DAC (multimeter DC is enough; a scope is better):
   - [ ] BCK (PB13, CN10-30) ~1.6 V average (scope: 3.072 MHz)
   - [ ] LCK (PB12, CN10-16) ~1.6 V average (scope: 48.000 kHz)
   - [ ] DIN (PB15, CN10-26) wiggling between 0 and 3.3 V while the tone plays
   - A pin stuck at 0 or 3.3 V = wrong header pin or broken jumper.
3. DAC configuration (the usual cause of silence on PCM5102A breakouts):
   - [ ] VIN 5 V, GND common with the Nucleo
   - [ ] SCK = 0 V (tied to GND)
   - [ ] FMT = 0 V, FLT = 0 V, DEMP = 0 V
   - [ ] **XSMT > 2 V.** Low or floating = soft-muted = silence. On the purple GY-PCM5102 these four are solder bridges on the back: 1 L, 2 L, 3 **H**, 4 L.
4. Listening:
   - [ ] Headphones in the module's jack first, volume low. The line out can't drive passive speakers.
   - [ ] Then the amplifier (TPA3116 needs its own 12-24 V supply).
- **Exit:** steady 440 Hz tone (check with a tuner app). Set `TEST_TONE_MODE 1` afterwards.

## Step 2: MIDI in
- [ ] Keyboard MIDI OUT (5-pin DIN) -> J1. A USB-only keyboard needs a USB-MIDI host or a PC with a DIN MIDI interface.
- [ ] Each key prints `MIDI 90 ch1 <note> <vel>` and the OLED `NOTE` row updates; the test tone stops on the first key.
- Nothing at all: pins 4/5 swapped (D1 conducts instead of the opto LED); 6N138 pin 8 not at 5 V; pin 6 should idle at 3.3 V and dip when keys are played.
- `uart_err` rising: missing 1 k pull-up (R2) or 4k7 on pin 7 (R3).
- [ ] Chords: `VOICES` follows the keys held, up to 8; the 9th note steals the oldest.
- [ ] Pitch bend wheel bends +/-2 semitones; CC74 cutoff, CC7 volume, Program Change cycles waveforms.
- **Exit:** play a melody and chords cleanly; `underruns 0` and `midi_drops 0`. (APP-01..04, DRV-02, DRV-03)

## Step 3: front panel
- [ ] Pot: `CUTOFF` row 0..100 %, Saw/Square go from dull to bright
- [ ] UP/DOWN buttons cycle `WAVE` Sine -> Square -> Saw -> Triangle, one step per press
- **Exit:** both work without the console. (DRV-06 partial)

## Step 4: OS evidence for the module (assessed: port + test application, LO1/LO3)
- [ ] FreeRTOS standard demo tasks (`Demo/Common/Minimal`: blocktim, countsem, GenQTest, recmutex,
      semtest, TimerDemo, TaskNotify, StreamBufferDemo) in a `make DEMO=1` build with a check task
      printing PASS/FAIL. (TST-01)
- [ ] Console CLI on USART2 RX: `tasks`, `stats`, `voices`, `wave <n>`, `tone`. (TST-03)
- [ ] Scope PA8 (TRACE): render time per block vs the 1.33 ms period at 1, 4, 8 voices. (TST-04)
- [ ] Context-switch and ISR-to-task latency on GPIO toggles. (TST-04)
- [ ] `FreeRTOSConfig.h` justification table written into the design doc. (OS-03)
- **Exit:** demo build passes; measurements recorded in a results table.

## Step 5: synth quality
- [ ] Resonant state-variable filter replacing the one-pole; cutoff + resonance on CC74/CC71. (APP-05)
- [ ] Band-limited saw/square (PolyBLEP) to remove aliasing on high notes.
- [ ] ADSR times on CCs (73 attack, 75 decay, 79 sustain, 72 release). (APP-04)
- [ ] Tuning check: A4 = 440 Hz +/-2 cents at several notes. (APP-02)
- [ ] CPU load vs voice count measured and plotted; <= 70 % at 8 voices. (RT-03)
- [ ] 10-minute soak at max voices with UI + MIDI active: 0 underruns. (RT-01)
- [ ] MIDI-to-sound latency <= 10 ms (scope: MIDI RX pin vs DAC output). (RT-02)

## Step 6: display UI
- [ ] I2C at 400 kHz with DMA so frames don't block the UI task. (DRV-04)
- [ ] Live waveform view from the audio buffer, CPU %, voice count, profile name, >= 15 fps. (APP-06)

## Step 7: storage and users
- [ ] Flash driver: JEDEC ID 0xEF4018, read/program/erase on QUADSPI single/dual mode. (DRV-05)
- [ ] LittleFS on top; per-user directories of profiles; save/load from the Storage task only. (USR-01..04)
- [ ] Prove a flash erase during playback causes 0 underruns. (USR-04)

## Step 8: credit work
- [ ] 20 voices without underruns (APP-07)
- [ ] Delay or chorus effect (APP-08)
- [ ] Static allocation of all kernel objects (OS-06)
- [ ] USB-MIDI device with TinyUSB (DRV-09)
- [ ] Fault-injection tests: stack overflow, queue overflow, priority inversion (TST-05)

## Step 9: hand-in
- [ ] Design doc: task diagram, interrupt-priority table, memory map, clock tree (DOC-02)
- [ ] Test report: every requirement -> test -> result (DOC-02)
- [ ] Doxygen on public functions, README builds from a clean host, tag v1.0 (DOC-01)
- [ ] Reused/third-party code list and AI-use statement (DOC-03)
- [ ] Demo rehearsed; sign-off before the 7 Jan 14:00 deadline
