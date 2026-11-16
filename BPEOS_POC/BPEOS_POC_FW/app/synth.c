/* synth.c - BPEOS engine: sine/square/saw/triangle plus WAVE_ARP, per-voice linear ADSR,
 * oldest-voice stealing, pitch bend (+/-2 semitones), one-pole low-pass (TODO: resonant SVF, APP-05).
 * Float phase accumulator. Sine comes from a 256-point table with linear interpolation, built once
 * in synth_init (sinf per sample per voice was the biggest CPU cost). Square/saw are not band-limited.
 * WAVE_ARP is a square wave. While the key is held it loops four notes from that key:
 * root, major third, fifth, octave. The last quarter of each step is silent. */
#include "synth.h"
#include "app_config.h"
#include <math.h>
typedef struct {
  uint8_t note; env_stage_t st; float phase, inc, amp, level; uint32_t age;
  uint8_t arp_step; uint32_t arp_left;
} voice_t;
static voice_t v[MAX_VOICES];
static synth_params_t P = { WAVE_SINE, 1.0f, 0.0f, DEFAULT_VOLUME };
static float fs_ = 48000.0f, lp;
static float a_step, d_step, s_lvl, r_step;
static uint32_t clock_;
static float bend = 1.0f;                 /* pitch-bend frequency ratio */
static uint32_t arp_len = 1;
#define SINE_N 256u
#define ARP_STEPS 4u
/* 2^(4/12), 2^(7/12), 2^(12/12): major third, fifth, octave. */
static const float arp_ratio[ARP_STEPS] = { 1.0f, 1.25992105f, 1.49830708f, 2.0f };
static float sine_tab[SINE_N + 1];        /* +1 guard point so interpolation never wraps */

static float step_for(float ms) { return ms <= 0.0f ? 1.0f : 1000.0f / (ms * fs_); }   /* per-sample delta, full scale */
void synth_set_env(const synth_env_t *e) {
  a_step = step_for(e->attack_ms); d_step = step_for(e->decay_ms);
  s_lvl = e->sustain < 0.0f ? 0.0f : e->sustain > 1.0f ? 1.0f : e->sustain;
  r_step = step_for(e->release_ms);
}
void synth_init(float fs) {
  fs_ = fs; lp = 0.0f; clock_ = 0; bend = 1.0f;
  arp_len = ((uint32_t)fs_ * ARP_STEP_MS) / 1000u;
  if (arp_len < ARP_STEPS) arp_len = ARP_STEPS;
  for (unsigned i = 0; i <= SINE_N; i++) sine_tab[i] = sinf(6.2831853f * (float)i / (float)SINE_N);
  for (unsigned i = 0; i < MAX_VOICES; i++) v[i] = (voice_t){ 0 };
  const synth_env_t e = { 5.0f, 100.0f, 0.7f, 200.0f };
  synth_set_env(&e);
}
static float note_hz(uint8_t n) { return 440.0f * powf(2.0f, ((float)n - 69.0f) / 12.0f); }

/* Voice choice: same note already sounding -> retrigger it; else a free voice; else steal the
 * oldest (smallest age). The stolen voice keeps its current level and re-enters attack, which
 * avoids a hard click. */
void synth_note_on(uint8_t note, uint8_t vel) {
  note &= 0x7Fu;
  voice_t *best = 0;
  for (unsigned i = 0; i < MAX_VOICES && !best; i++) if (v[i].st != ENV_OFF && v[i].note == note) best = &v[i];
  for (unsigned i = 0; i < MAX_VOICES && !best; i++) if (v[i].st == ENV_OFF) best = &v[i];
  if (!best) { best = &v[0]; for (unsigned i = 1; i < MAX_VOICES; i++) if (v[i].age < best->age) best = &v[i]; }
  if (best->st == ENV_OFF) { best->phase = 0.0f; best->level = 0.0f; }
  best->note = note; best->inc = note_hz(note) / fs_; best->amp = (float)vel / 127.0f;
  best->arp_step = 0; best->arp_left = arp_len;
  best->st = ENV_ATTACK; best->age = ++clock_;
}
void synth_note_off(uint8_t note) {
  for (unsigned i = 0; i < MAX_VOICES; i++)
    if (v[i].note == note && v[i].st != ENV_OFF && v[i].st != ENV_RELEASE) v[i].st = ENV_RELEASE;
}
void synth_set_params(const synth_params_t *p) { P = *p; }
void synth_pitch_bend(uint16_t value14) {                /* 0..16383, centre 8192 = no bend */
  float semis = 2.0f * ((float)value14 - 8192.0f) / 8192.0f;
  bend = powf(2.0f, semis / 12.0f);
}
void synth_all_off(void) { for (unsigned i = 0; i < MAX_VOICES; i++) v[i].st = ENV_OFF; }
static float sine(float ph) {                            /* ph in [0, 1) */
  float x = ph * (float)SINE_N;
  unsigned i = (unsigned)x;
  float f = x - (float)i;
  return sine_tab[i] + f * (sine_tab[i + 1] - sine_tab[i]);
}

static float osc(float ph) {
  switch (P.wave) {
    case WAVE_SQUARE:
    case WAVE_ARP: return ph < 0.5f ? 1.0f : -1.0f;
    case WAVE_SAW: return 2.0f * ph - 1.0f;
    case WAVE_TRIANGLE: return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    default: return sine(ph);
  }
}
static float env(voice_t *p) {
  switch (p->st) {
    case ENV_ATTACK: if ((p->level += a_step) >= 1.0f) { p->level = 1.0f; p->st = ENV_DECAY; } break;
    case ENV_DECAY: if ((p->level -= d_step) <= s_lvl) { p->level = s_lvl; p->st = ENV_SUSTAIN; } break;
    case ENV_RELEASE: if ((p->level -= r_step) <= 0.0f) { p->level = 0.0f; p->st = ENV_OFF; } break;
    default: break;
  }
  return p->level;
}
void synth_render(int16_t *out, uint32_t frames) {
  for (uint32_t n = 0; n < frames; n++) {
    float s = 0;
    for (unsigned i = 0; i < MAX_VOICES; i++) {
      voice_t *p = &v[i];
      if (p->st == ENV_OFF) continue;
      float mul = 1.0f, gate = 1.0f;
      if (P.wave == WAVE_ARP) {
        if (p->st != ENV_RELEASE) {
          if (p->arp_left == 0) {                         /* next note of the held-key pattern */
            p->arp_step = (uint8_t)((p->arp_step + 1u) & (ARP_STEPS - 1u));
            p->arp_left = arp_len;
            p->phase = 0.0f; p->level = 0.0f; p->st = ENV_ATTACK;
          }
          if (p->arp_left <= arp_len / 4u) gate = 0.0f;   /* gap so the four notes separate */
          p->arp_left--;
        }
        mul = arp_ratio[p->arp_step & (ARP_STEPS - 1u)];
      }
      s += p->amp * env(p) * osc(p->phase) * gate;
      p->phase += p->inc * mul * bend; if (p->phase >= 1.0f) p->phase -= (float)(int)p->phase;   /* wrap to [0,1) even if inc > 1 */
    }
    lp += P.cutoff * (s - lp);                        /* one-pole LP placeholder; TODO SVF with resonance */
    float y = lp * P.volume * MIX_GAIN;
    if (y > 1.0f) y = 1.0f;                           /* cubic soft clip 1.5y - 0.5y^3: smooth into +/-1 */
    else if (y < -1.0f) y = -1.0f;
    else y = 1.5f * y - 0.5f * y * y * y;
    out[2 * n] = out[2 * n + 1] = (int16_t)(y * 32767.0f);
  }
}
void synth_voice_info(unsigned i, synth_voice_info_t *o) {
  if (i >= MAX_VOICES) { *o = (synth_voice_info_t){ 0, ENV_OFF, 0.0f, 0 }; return; }
  *o = (synth_voice_info_t){ v[i].note, v[i].st, v[i].level, v[i].age };
}
unsigned synth_active_voices(void) { unsigned n = 0; for (unsigned i = 0; i < MAX_VOICES; i++) n += v[i].st != ENV_OFF; return n; }
const char *synth_wave_name(wave_t w) {
  static const char *n[] = {"Sine", "Square", "Saw", "Triangle", "Arp"};
  _Static_assert(sizeof n / sizeof *n == WAVE_COUNT, "one name per waveform");
  return (unsigned)w < WAVE_COUNT ? n[w] : "?";
}
