#include "midi_out.h"
int  midi_out_init(void) { return -1; }
void midi_out_note_on(uint8_t channel, uint8_t note, uint8_t velocity) { (void)channel; (void)note; (void)velocity; }
void midi_out_note_off(uint8_t channel, uint8_t note) { (void)channel; (void)note; }
void midi_out_cc(uint8_t channel, uint8_t cc_num, uint8_t value) { (void)channel; (void)cc_num; (void)value; }
void midi_out_close(void) {}
