#include "midi.h"
void midi_parser_init(midi_parser_t *p) { p->status = 0; p->count = 0; p->need = 0; }
static uint8_t data_len(uint8_t st) {
  switch (st & 0xF0) { case 0xC0: case 0xD0: return 1; case 0xF0: return 0; default: return 2; }
}
bool midi_parse_byte(midi_parser_t *p, uint8_t b, midi_msg_t *out) {
  if (b >= 0xF8) return false;                       /* realtime: ignore */
  if (b & 0x80) {                                    /* status byte */
    if (b >= 0xF0) { p->status = 0; return false; }  /* sysex/common: drop, clears running status */
    p->status = b; p->count = 0; p->need = data_len(b); return false;
  }
  if (!p->status) return false;                      /* data without status */
  p->data[p->count++] = b;
  if (p->count < p->need) return false;
  p->count = 0;                                      /* keep running status */
  out->type = p->status & 0xF0; out->channel = p->status & 0x0F; out->d1 = p->data[0]; out->d2 = p->need > 1 ? p->data[1] : 0;
  if (out->type == MIDI_NOTE_ON && out->d2 == 0) out->type = MIDI_NOTE_OFF;   /* velocity 0 = note off */
  return true;
}
