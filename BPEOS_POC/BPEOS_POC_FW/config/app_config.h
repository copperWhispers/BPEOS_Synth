/* app_config.h - application settings that are not board-specific (host tests include this too). */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#define AUDIO_FS      48000u   /* Hz, set by the PLLI2S/I2SPR values in drivers/i2s_audio.c */
#define AUDIO_BLOCK   64u      /* frames per half-buffer: 1.33 ms deadline at 48 kHz */
#define MAX_VOICES    8u       /* APP-03 Core target; raise after measuring CPU load (RT-03) */
#define MIX_GAIN      0.35f    /* voice-sum gain before the soft clipper (~3 voices to full scale) */
#define DEFAULT_VOLUME 0.8f    /* master volume until CC7 changes it */
#define ARP_STEP_MS   200u     /* each note of the 4-note arpeggio (root, +4, +7, +12) */

/* Bring-up test tone, A4 = 440 Hz:
 *   0 = off
 *   1 = 1 s at boot
 *   2 = held from boot until the first MIDI note arrives (use this to debug the audio path) */
#define TEST_TONE_MODE 2

/* 1 = print every MIDI message on the console (APP-01 verification). */
#define LOG_MIDI 1

/* MIDI CC map (channel-agnostic, omni) */
#define CC_VOLUME     7u
#define CC_RESONANCE 71u
#define CC_CUTOFF    74u
#define CC_ALL_SOUND_OFF 120u
#define CC_ALL_NOTES_OFF 123u
#endif
