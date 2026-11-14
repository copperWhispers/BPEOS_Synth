# BPEOS synth: breadboard wire list

Generated from `bpeos_wiring.kicad_sch`; net names match `bsp/nucleo_f446re/board.h`. Tick a net once every point on it is joined.
Nucleo pins are morpho connector pins (CN7 left, CN10 right; UM1724). Power comes from the ST-LINK USB.

## Power rails (do first)
- [ ] **+5V**: Nucleo CN7-18 [+5V], C1 100n, PCM5102A VIN, 6N138 pin 8
- [ ] **+3V3**: Nucleo CN7-16 [+3V3], C2 100n, R2 1k, R4 10k, pot end, OLED VCC, W25Q128 pin 3, W25Q128 pin 7, W25Q128 pin 8
- [ ] **GND**: Nucleo CN7-20 [GND], C1 100n, C2 100n, R3 4k7, pot other end, SW1 (UP), SW2 (DOWN), PCM5102A GND, PCM5102A MCK, OLED GND, 6N138 pin 5, W25Q128 pin 4

## Audio: PCM5102A
Board: Adafruit PCM5102. WSEL = LRCK, MCK = SCK, MU = XSMT.
- [ ] **I2S_LRCK**: Nucleo CN10-16 [PB12] ↔ PCM5102A WSEL
- [ ] **I2S_BCK**: Nucleo CN10-30 [PB13] ↔ PCM5102A BCK
- [ ] **I2S_DIN**: Nucleo CN10-26 [PB15] ↔ PCM5102A DIN
- [ ] **MCK** ↔ GND (must not float)
- [ ] **LOUT / ROUT / G** ↔ amplifier line input L / R / ground
- [ ] **3V, DE, FIL, MU, FM**: leave unconnected (3V is an output; the others default safely)

## MIDI IN
- [ ] **MIDI_SRC**: MIDI DIN pin 4 ↔ R1 220R
- [ ] **MIDI_A**: 1N4148 cathode (band) ↔ R1 220R ↔ 6N138 pin 2
- [ ] **MIDI_K**: 1N4148 anode ↔ MIDI DIN pin 5 ↔ 6N138 pin 3
- [ ] **OPTO_VB**: R3 4k7 ↔ 6N138 pin 7
- [ ] **MIDI_RX**: Nucleo CN10-33 [PA10 (D2)] ↔ R2 1k ↔ 6N138 pin 6

## Display: SSD1306
- [ ] **I2C_SCL**: Nucleo CN10-3 [PB8 (D15)] ↔ OLED SCL
- [ ] **I2C_SDA**: Nucleo CN10-5 [PB9 (D14)] ↔ OLED SDA

## Flash: W25Q128
- [ ] **QSPI_CLK**: Nucleo CN10-22 [PB2] ↔ W25Q128 pin 6
- [ ] **QSPI_NCS**: Nucleo CN10-17 [PB6 (D10)] ↔ R4 10k ↔ W25Q128 pin 1
- [ ] **QSPI_IO0**: Nucleo CN10-1 [PC9] ↔ W25Q128 pin 5
- [ ] **QSPI_IO1**: Nucleo CN7-1 [PC10] ↔ W25Q128 pin 2

## Controls and trace
- [ ] **POT_CUTOFF**: Nucleo CN7-28 [PA0 (A0)] ↔ pot wiper
- [ ] **BTN_UP**: Nucleo CN7-38 [PC0 (A5)] ↔ SW1 (UP)
- [ ] **BTN_DOWN**: Nucleo CN7-35 [PC2] ↔ SW2 (DOWN)
- [ ] **TRACE_RENDER**: Nucleo CN10-23 [PA8 (D7)] ↔ TP1 (scope probe)

## Leave unconnected
- [ ] MIDI DIN pins 1, 2 (shield) and 3; 6N138 pins 1 and 4. PCM5102A line out goes to the amplifier.

## Check before power-up
- [ ] +5V reaches only PCM5102A VIN, 6N138 pin 8 and C1. No STM32 pin sees 5 V (6N138 output is pulled to 3V3 by R2).
- [ ] Pot ends on 3V3 and GND, never 5V.
- [ ] 1N4148 band (cathode) on the R1 / 6N138 pin 2 side.
- [ ] OLED wired by its own silkscreen (GND/VCC order varies between modules).
- [ ] PCM5102A: MCK to GND, MU not pulled low, nothing driving the 3V pin.
- [ ] DIN socket pin numbers checked against its datasheet (the solder-side view is mirrored).
