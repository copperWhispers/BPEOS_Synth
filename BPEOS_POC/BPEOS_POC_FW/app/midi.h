/* Streaming MIDI 1.0 parser (running status, realtime bytes ignored). Pure C, host-testable. */
#ifndef MIDI_H
#define MIDI_H
#include <stdint.h>
#include <stdbool.h>
typedef enum { MIDI_NONE = 0, MIDI_NOTE_OFF = 0x80, MIDI_NOTE_ON = 0x90, MIDI_CC = 0xB0, MIDI_PITCHBEND = 0xE0, MIDI_PROGRAM = 0xC0 } midi_type_t;
typedef struct { uint8_t type, channel, d1, d2; } midi_msg_t;
typedef struct { uint8_t status, data[2], count, need; } midi_parser_t;
void midi_parser_init(midi_parser_t *p);
bool midi_parse_byte(midi_parser_t *p, uint8_t b, midi_msg_t *out);   /* true when a full message is ready */
#endif
