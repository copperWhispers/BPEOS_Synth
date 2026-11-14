# BPEOS synth PCB rev A0: net list

Generated from the schematic. Tick a net once it is routed / checked. `U4` is the STM32.

## Power and USB
- [ ] **+5VA**: C5 1u, FB1 600R@100MHz, U3-1 [IN], U3-3 [EN]
- [ ] **USB_CC1**: J1-A5 [CC1], R1 5k1
- [ ] **USB_CC2**: J1-B5 [CC2], R2 5k1
- [ ] **USB_DM**: J1-A7 [D-], J1-B7 [D-], U1-1 [I/O1], U1-6 [I/O1], U4-44 [PA11]
- [ ] **USB_DP**: J1-A6 [D+], J1-B6 [D+], U1-3 [I/O2], U1-4 [I/O2], U4-45 [PA12]

## MCU, clock, debug
- [ ] **AMP_EN**: R15 100k, U4-39 [PC8], U6-1 [~{SD}]
- [ ] **BOOT0**: R3 10k, SW2-2 [2], U4-60 [BOOT0]
- [ ] **BTN_BACK**: SW6-1 [1], U4-11 [PC3]
- [ ] **BTN_DOWN**: SW4-1 [1], U4-10 [PC2]
- [ ] **BTN_SEL**: SW5-1 [1], U4-9 [PC1]
- [ ] **BTN_UP**: SW3-1 [1], U4-8 [PC0]
- [ ] **CON_RX**: J2-13 [VCP_RX], U4-17 [PA3]
- [ ] **CON_TX**: J2-14 [VCP_TX], U4-16 [PA2]
- [ ] **DAC_XSMT**: R9 10k, U4-35 [PB14], U5-17 [XSMT]
- [ ] **EXP_CS**: J7-8 [Pin_8], U4-24 [PC4]
- [ ] **EXP_INT**: J7-9 [Pin_9], U4-25 [PC5]
- [ ] **EXP_MISO**: J7-7 [Pin_7], U4-22 [PA6]
- [ ] **EXP_MOSI**: J7-6 [Pin_6], U4-23 [PA7]
- [ ] **EXP_RST**: J7-10 [Pin_10], U4-27 [PB1]
- [ ] **EXP_SCK**: J7-5 [Pin_5], U4-21 [PA5]
- [ ] **HSE_IN**: C15 12p, U4-5 [PH0], Y1-1 [1]
- [ ] **HSE_OUT**: C16 12p, U4-6 [PH1], Y1-3 [3]
- [ ] **I2C_SCL**: DS1-18 [D0(SCL)], J6-3 [Pin_3], R20 2k2, U4-61 [PB8]
- [ ] **I2C_SDA**: DS1-19 [D1(SDA)], DS1-20 [D2(SDAout)], J6-4 [Pin_4], R21 2k2, U4-62 [PB9]
- [ ] **I2S_BCK**: R6 33R, U5-13 [BCK]
- [ ] **I2S_BCK_M**: R6 33R, U4-34 [PB13]
- [ ] **I2S_DIN**: R7 33R, U5-14 [DIN]
- [ ] **I2S_DIN_M**: R7 33R, U4-36 [PB15]
- [ ] **I2S_LRCK**: R5 33R, U5-15 [LRCK]
- [ ] **I2S_LRCK_M**: R5 33R, U4-33 [PB12]
- [ ] **LED_A**: D1-2 [A], R8 1k
- [ ] **LED_STATUS**: R8 1k, U4-38 [PC7]
- [ ] **MIDI_RX**: R17 1k, U4-43 [PA10], U7-6 [VO2]
- [ ] **MIDI_TX**: TP2 MIDI_TX, U4-42 [PA9]
- [ ] **NRST**: C17 100n, J2-12 [~{RST}], SW1-1 [1], U4-7 [NRST]
- [ ] **OLED_RST**: C41 100n, DS1-14 [RES#], R22 10k, U4-59 [PB7]
- [ ] **POT_CUTOFF**: C43 100n, RV1-2 [2], U4-14 [PA0]
- [ ] **POT_ENV**: C45 100n, RV3-2 [2], U4-20 [PA4]
- [ ] **POT_RESO**: C44 100n, RV2-2 [2], U4-15 [PA1]
- [ ] **POT_VOL**: C46 100n, RV4-2 [2], U4-26 [PB0]
- [ ] **QSPI_CLK**: R4 10k, U4-28 [PB2], U8-6 [CLK]
- [ ] **QSPI_IO0**: U4-40 [PC9], U8-5 [DI(IO0)]
- [ ] **QSPI_IO1**: U4-51 [PC10], U8-2 [DO(IO1)]
- [ ] **QSPI_NCS**: R23 10k, U4-58 [PB6], U8-1 [~{CS}]
- [ ] **SWCLK**: J2-6 [JCLK/SWCLK], U4-49 [PA14]
- [ ] **SWDIO**: J2-4 [JTMS/SWDIO], U4-46 [PA13]
- [ ] **SWO**: J2-8 [JTDO/SWO], U4-55 [PB3]
- [ ] **TRACE_RENDER**: TP1 TRACE, U4-41 [PA8]
- [ ] **VCAP1**: C12 4u7, U4-30 [VCAP_1]

## Audio: DAC, line out, speaker amp
- [ ] **+5V_AMP**: C31 10u, C32 100n, FB3 120R 2A, U6-6 [VDD]
- [ ] **AMP_INN**: C30 1u, U6-4 [IN-]
- [ ] **AMP_INP**: C29 1u, U6-3 [IN+]
- [ ] **AMP_MIX**: C29 1u, R12 10k, R13 10k, R14 470R
- [ ] **AMP_OUTN**: FB5 120R 2A, U6-8 [OUT-]
- [ ] **AMP_OUTP**: FB4 120R 2A, U6-5 [OUT+]
- [ ] **DAC_CAPM**: C18 2u2, U5-4 [CAPM]
- [ ] **DAC_CAPP**: C18 2u2, U5-2 [CAPP]
- [ ] **DAC_LDOO**: C20 2u2, U5-18 [LDOO]
- [ ] **DAC_OUTL**: R10 470R, U5-6 [OUTL]
- [ ] **DAC_OUTR**: R11 470R, U5-7 [OUTR]
- [ ] **DAC_VNEG**: C19 2u2, U5-5 [VNEG]
- [ ] **LINE_L**: C27 2n2 C0G, J3 LINE OUT 3.5mm, R10 470R, R12 10k
- [ ] **LINE_R**: C28 2n2 C0G, J3 LINE OUT 3.5mm, R11 470R, R13 10k
- [ ] **SPK_N**: C34 220p, FB5 120R 2A, J4-2 [Pin_2]
- [ ] **SPK_P**: C33 220p, FB4 120R 2A, J4-1 [Pin_1]

## MIDI in
- [ ] **MIDI_A**: D2-1 [K], R16 220R, U7-2 [C1]
- [ ] **MIDI_K**: D2-2 [A], J5 MIDI IN DIN-5, U7-3 [C2]
- [ ] **MIDI_SRC**: J5 MIDI IN DIN-5, R16 220R
- [ ] **OPTO_VB**: R18 4k7, U7-7 [VO1]

## Display, controls, flash, expansion
- [ ] **FLASH_IO2**: R24 10k, U8-3 [IO2]
- [ ] **FLASH_IO3**: R25 10k, U8-7 [IO3]
- [ ] **OLED_C1N**: C37 1u, DS1-5 [C1N]
- [ ] **OLED_C1P**: C37 1u, DS1-4 [C1P]
- [ ] **OLED_C2N**: C36 1u, DS1-3 [C2N]
- [ ] **OLED_C2P**: C36 1u, DS1-2 [C2P]
- [ ] **OLED_IREF**: DS1-26 [IREF], R19 390k
- [ ] **OLED_VCC**: C39 2u2, DS1-28 [VCC]
- [ ] **OLED_VCOMH**: C38 2u2, DS1-27 [VCOMH]

## Power rails
- [ ] **+3.3VA**: C6 1u, C21 10u, C22 100n, C23 10u, C24 100n, U3-5, U5-1, U5-8
- [ ] **+3V3**: C3 1u, C4 10u, C7 100n, C8 100n, C9 100n, C10 100n, C11 4u7, C25 10u, C26 100n, C40 1u, C42 100n, DS1-11, DS1-6, DS1-9, FB2 600R@100MHz, J2-3, J6-2, J7-1, R17 1k, R20 2k2, R21 2k2, R22 10k, R23 10k, R24 10k, R25 10k, SW2-1, U2-5, U4-1, U4-19, U4-32, U4-48, U4-64, U5-20, U8-8
- [ ] **+5V**: C1 10u, C2 1u, C35 100n, F1 0.75A PTC, FB1 600R@100MHz, FB3 120R 2A, J7-2, U2-1, U2-3, U7-8
- [ ] **GND**: C1 10u, C2 1u, C3 1u, C4 10u, C5 1u, C6 1u, C7 100n, C8 100n, C9 100n, C10 100n, C11 4u7, C12 4u7, C13 1u, C14 100n, C15 12p, C16 12p, C17 100n, C19 2u2, C20 2u2, C21 10u, C22 100n, C23 10u, C24 100n, C25 10u, C26 100n, C27 2n2 C0G, C28 2n2 C0G, C30 1u, C31 10u, C32 100n, C33 220p, C34 220p, C35 100n, C38 2u2, C39 2u2, C40 1u, C41 100n, C42 100n, C43 100n, C44 100n, C45 100n, C46 100n, D1-1, DS1-1, DS1-10, DS1-12, DS1-13, DS1-15, DS1-16, DS1-17, DS1-21, DS1-22, DS1-23, DS1-24, DS1-25, DS1-29, DS1-30, DS1-8, J1-A1, J1-A12, J1-B1, J1-B12, J1-S1, J2-11, J2-5, J2-7, J3-S, J6-1, J7-3, J7-4, R1 5k1, R2 5k1, R3 10k, R4 10k, R9 10k, R14 470R, R15 100k, R18 4k7, R19 390k, RV1-1, RV2-1, RV3-1, RV4-1, SW1-2, SW3-2, SW4-2, SW5-2, SW6-2, TP3 GND, U1-2, U2-2, U3-2, U4-12, U4-18, U4-31, U4-47, U4-63, U5-10, U5-11, U5-12, U5-16, U5-19, U5-3, U5-9, U6-7, U7-5, U8-4, Y1-2, Y1-4
- [ ] **VBUS**: F1 0.75A PTC, J1-A4, J1-A9, J1-B4, J1-B9, U1-5
- [ ] **VDDA**: C13 1u, C14 100n, FB2 600R@100MHz, RV1-3, RV2-3, RV3-3, RV4-3, U4-13
