/* Polyphonic synth engine: sine/square/saw/triangle plus a square-wave arpeggiator,
 * per-voice linear ADSR, oldest-voice stealing, one-pole filter (cutoff from pots or CC 74).
 * Portable C (host-testable). */
#ifndef SYNTH_H
#define SYNTH_H
#include <stdint.h>
typedef enum { WAVE_SINE = 0, WAVE_SQUARE, WAVE_SAW, WAVE_TRIANGLE, WAVE_ARP, WAVE_COUNT } wave_t;
typedef struct { wave_t wave; float cutoff; float resonance; float volume; } synth_params_t;
void synth_init(float fs);
void synth_note_on(uint8_t note, uint8_t vel);
void synth_note_off(uint8_t note);
void synth_set_params(const synth_params_t *p);
void synth_pitch_bend(uint16_t value14);               /* 14-bit MIDI pitch bend, +/-2 semitones */
void synth_all_off(void);                              /* CC 120 / 123 */
void synth_render(int16_t *stereo, uint32_t frames);   /* called by AudioTask only */
/* Linear ADSR (merged from team/firmwore/synth): times in ms, sustain 0..1. Default 5/100/0.7/200.
 * Call from AudioTask (or before audio starts): it is not locked against synth_render. */
typedef struct { float attack_ms, decay_ms, sustain, release_ms; } synth_env_t;
void synth_set_env(const synth_env_t *e);
/* Introspection for host tests / logger. */
typedef enum { ENV_OFF = 0, ENV_ATTACK, ENV_DECAY, ENV_SUSTAIN, ENV_RELEASE } env_stage_t;
typedef struct { uint8_t note; env_stage_t stage; float level; uint32_t age; } synth_voice_info_t;
void synth_voice_info(unsigned i, synth_voice_info_t *out);   /* i < MAX_VOICES */
unsigned synth_active_voices(void);
const char *synth_wave_name(wave_t w);
#endif
