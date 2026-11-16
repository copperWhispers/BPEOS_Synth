/* Host tests: ADSR stage timing and oldest-voice stealing. fs = 1000 Hz so 1 ms = 1 sample. */
#include <stdio.h>
#include <math.h>
#include "synth.h"
#include "app_config.h"
static int fails, runs;
#define CHECK(c) do { runs++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
static int16_t buf[2 * 64];
static void run(unsigned n) { while (n) { unsigned k = n > 64 ? 64 : n; synth_render(buf, k); n -= k; } }
static synth_voice_info_t info(unsigned i) { synth_voice_info_t o; synth_voice_info(i, &o); return o; }
static int find(uint8_t note) { for (unsigned i = 0; i < MAX_VOICES; i++) { synth_voice_info_t o = info(i); if (o.stage != ENV_OFF && o.note == note) return (int)i; } return -1; }

static void test_env(void) {
  synth_init(1000.0f);
  const synth_env_t e = { 10.0f, 20.0f, 0.5f, 40.0f };   /* 10 / 20 / 0.5 / 40 samples */
  synth_set_env(&e);
  synth_note_on(60, 127);
  int i = find(60);
  CHECK(i >= 0 && info((unsigned)i).stage == ENV_ATTACK && info((unsigned)i).level == 0.0f);
  run(5);  CHECK(info((unsigned)i).stage == ENV_ATTACK && fabsf(info((unsigned)i).level - 0.5f) < 1e-3f);
  run(5);  CHECK(info((unsigned)i).stage == ENV_DECAY && info((unsigned)i).level == 1.0f);   /* peak after 10 */
  run(5);  CHECK(info((unsigned)i).stage == ENV_DECAY && fabsf(info((unsigned)i).level - 0.75f) < 1e-3f);
  run(6);  CHECK(info((unsigned)i).stage == ENV_SUSTAIN && info((unsigned)i).level == 0.5f);
  run(500); CHECK(info((unsigned)i).stage == ENV_SUSTAIN && info((unsigned)i).level == 0.5f);  /* holds */
  synth_note_off(60);
  CHECK(info((unsigned)i).stage == ENV_RELEASE);
  run(10); CHECK(fabsf(info((unsigned)i).level - 0.25f) < 1e-3f);   /* 0.5 - 10/40 */
  run(11); CHECK(info((unsigned)i).stage == ENV_OFF && synth_active_voices() == 0);
  /* note_off during attack goes straight to release */
  synth_note_on(61, 100); run(3); synth_note_off(61);
  CHECK(info((unsigned)find(61)).stage == ENV_RELEASE);
  /* zero-length stages complete in one sample */
  const synth_env_t z = { 0.0f, 0.0f, 1.0f, 0.0f }; synth_set_env(&z);
  synth_init(1000.0f); synth_set_env(&z); synth_note_on(62, 127); run(2);
  CHECK(info((unsigned)find(62)).stage == ENV_SUSTAIN && info((unsigned)find(62)).level == 1.0f);
}

static void test_steal(void) {
  synth_init(1000.0f);
  for (uint8_t n = 0; n < MAX_VOICES; n++) synth_note_on((uint8_t)(40 + n), 100);
  CHECK(synth_active_voices() == MAX_VOICES);
  int oldest = find(40);
  synth_note_on(90, 100);                          /* full: steals note 40 (oldest) */
  CHECK(find(40) < 0 && find(90) == oldest && synth_active_voices() == MAX_VOICES);
  synth_note_on(91, 100);                          /* next oldest is 41 */
  CHECK(find(41) < 0 && find(91) >= 0);
  synth_note_on(42, 100);                          /* retrigger an existing note: no steal */
  CHECK(find(43) >= 0 && find(42) >= 0 && synth_active_voices() == MAX_VOICES);
  synth_note_on(92, 100);                          /* 42 was refreshed, so 43 is now oldest */
  CHECK(find(43) < 0 && find(42) >= 0);
  /* a free voice is preferred over stealing */
  synth_init(1000.0f);
  const synth_env_t fast = { 0.0f, 0.0f, 1.0f, 0.0f }; synth_set_env(&fast);
  for (uint8_t n = 0; n < MAX_VOICES; n++) synth_note_on((uint8_t)(40 + n), 100);
  synth_note_off(45); run(2);                      /* voice frees immediately */
  CHECK(synth_active_voices() == MAX_VOICES - 1);
  synth_note_on(99, 100);
  CHECK(find(40) >= 0 && find(99) >= 0);
  /* output stays bounded with all voices at full scale for every waveform */
  for (int w = 0; w < WAVE_COUNT; w++) {
    synth_params_t p = { (wave_t)w, 1.0f, 0.0f, 1.0f }; synth_set_params(&p);
    synth_render(buf, 64);
    int ok = 1, nz = 0; for (int k = 0; k < 128; k++) { ok &= buf[k] != -32768; nz |= buf[k] != 0; }
    CHECK(ok && nz);
  }
}

/* Sign changes over one arpeggio step. Zeros (the gap between notes) are ignored. */
static int sign_changes(unsigned frames) {
  int changes = 0, prev = 0, started = 0;
  while (frames) {
    unsigned k = frames > 64 ? 64 : frames;
    synth_render(buf, k);
    for (unsigned i = 0; i < k; i++) {
      int s = buf[2 * i];
      if (s == 0) continue;
      if (started && ((prev < 0 && s > 0) || (prev > 0 && s < 0))) changes++;
      prev = s; started = 1;
    }
    frames -= k;
  }
  return changes;
}

/* WAVE_ARP: square wave, four rising notes from the held key, then back to the root.
 * Releasing the key does not restart the pattern. A plain square stays on one pitch. */
static void test_arp(void) {
  const float fs = 4000.0f;
  const unsigned step = ((unsigned)fs * ARP_STEP_MS) / 1000u;
  const synth_env_t e = { 0.0f, 0.0f, 1.0f, 500.0f };
  synth_params_t p = { WAVE_ARP, 1.0f, 0.0f, 1.0f };
  synth_init(fs);
  synth_set_env(&e);
  synth_set_params(&p);
  CHECK(synth_wave_name(WAVE_ARP)[0] == 'A' && synth_wave_name(WAVE_ARP)[1] == 'r');
  synth_note_on(60, 127);
  int z[4];
  for (int i = 0; i < 4; i++) z[i] = sign_changes(step);
  CHECK(z[0] > 20);
  CHECK(z[1] > z[0] && z[2] > z[1] && z[3] > z[2]);
  CHECK(z[3] > (z[0] * 17) / 10 && z[3] < (z[0] * 23) / 10);   /* 4th note is the octave */
  int back = sign_changes(step);
  int diff = back > z[0] ? back - z[0] : z[0] - back;
  CHECK(diff * 10 < z[0]);                                     /* loops to the root */
  synth_note_off(60);
  run(step);
  int held = find(60);
  CHECK(held >= 0 && info((unsigned)held).stage == ENV_RELEASE);
  synth_init(fs);
  synth_set_env(&e);
  p.wave = WAVE_SQUARE;
  synth_set_params(&p);
  synth_note_on(60, 127);
  int a = sign_changes(step), b = sign_changes(step);
  CHECK(a > 20 && (a > b ? a - b : b - a) * 10 < a);
}

int main(void) {
  test_env(); test_steal(); test_arp();
  printf("%d/%d synth tests passed\n", runs - fails, runs);
  return fails != 0;
}
