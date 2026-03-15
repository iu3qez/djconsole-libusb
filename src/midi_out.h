#pragma once
#include <stdint.h>

void midi_out_list(void);
int  midi_out_init(void);
void midi_out_note_on(uint8_t channel, uint8_t note, uint8_t velocity);
void midi_out_note_off(uint8_t channel, uint8_t note);
void midi_out_cc(uint8_t channel, uint8_t cc_num, uint8_t value);
void midi_out_close(void);
