/* Host tests for the MIDI parser (APP-01). Build/run: make test */
#include <stdio.h>
#include "midi.h"
static int runs, fails;
#define CHECK(c) do { runs++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

/* Feed bytes, collect up to 8 messages. */
static int feed(const unsigned char *s, unsigned n, midi_msg_t *out) {
  midi_parser_t p; midi_msg_t m; int k = 0;
  midi_parser_init(&p);
  for (unsigned i = 0; i < n; i++) if (midi_parse_byte(&p, s[i], &m) && k < 8) out[k++] = m;
  return k;
}

int main(void) {
  midi_msg_t m[8]; int k;
  const unsigned char a[] = { 0x90, 60, 100, 64, 90, 0xF8, 60, 0, 0xB1, 7, 127 };
  k = feed(a, sizeof a, m);
  CHECK(k == 4);
  CHECK(m[0].type == MIDI_NOTE_ON && m[0].d1 == 60 && m[0].d2 == 100);
  CHECK(m[1].type == MIDI_NOTE_ON && m[1].d1 == 64);                    /* running status */
  CHECK(m[2].type == MIDI_NOTE_OFF && m[2].d1 == 60);                   /* vel 0 = off, F8 skipped */
  CHECK(m[3].type == MIDI_CC && m[3].channel == 1 && m[3].d1 == 7 && m[3].d2 == 127);

  const unsigned char b[] = { 0x92, 0xFE, 61, 0xF8, 80 };               /* realtime bytes mid-message */
  k = feed(b, sizeof b, m);
  CHECK(k == 1 && m[0].type == MIDI_NOTE_ON && m[0].channel == 2 && m[0].d1 == 61 && m[0].d2 == 80);

  const unsigned char c[] = { 0xC0, 5, 9 };                              /* program change, running status */
  k = feed(c, sizeof c, m);
  CHECK(k == 2 && m[0].type == MIDI_PROGRAM && m[0].d1 == 5 && m[1].d1 == 9);

  const unsigned char d[] = { 0xE0, 0x00, 0x40 };                        /* pitch bend centre = 8192 */
  k = feed(d, sizeof d, m);
  CHECK(k == 1 && m[0].type == MIDI_PITCHBEND && ((m[0].d2 << 7) | m[0].d1) == 8192);

  const unsigned char e[] = { 0x90, 60, 0xF0, 1, 2, 3, 0xF7, 62, 70 };   /* sysex cancels running status */
  k = feed(e, sizeof e, m);
  CHECK(k == 0);

  printf("%d/%d MIDI parser tests passed\n", runs - fails, runs);
  return fails != 0;
}
