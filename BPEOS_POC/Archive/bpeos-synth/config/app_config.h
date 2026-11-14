/* app_config.h - application settings that are not board-specific (host tests include this too). */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#define AUDIO_FS      48000u   /* Hz, set by the PLLI2S/I2SPR values in drivers/i2s_audio.c */
#define AUDIO_BLOCK   64u      /* frames per half-buffer: 1.33 ms deadline at 48 kHz */
#define MAX_VOICES    8u       /* APP-03 Core target; raise after measuring CPU load (RT-03) */

/* 1 = play A4 (440 Hz) for 1 s at boot, so the I2S/DAC path is proven before MIDI is wired. */
#define BOOT_TEST_TONE 1

/* 1 = print every MIDI message on the console (R1 / APP-01 verification). */
#define LOG_MIDI 1

/* MIDI CC map (channel-agnostic, omni) */
#define CC_VOLUME     7u
#define CC_RESONANCE 71u
#define CC_CUTOFF    74u
#define CC_ALL_SOUND_OFF 120u
#define CC_ALL_NOTES_OFF 123u
#endif
