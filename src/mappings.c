#include "mappings.h"
#include "midi_out.h"
#include <stdio.h>
#include "log.h"

#define MIDI_CHANNEL 0

const control_mapping_t g_control_table[NUM_CONTROLS] = {
    /* Buttons - Deck A */
    { "PitchReset_A",     4, 0x80, CTRL_BUTTON },
    { "PitchBendMinus_A", 0, 0x02, CTRL_BUTTON },
    { "PitchBendPlus_A",  0, 0x04, CTRL_BUTTON },
    { "Sync_A",           4, 0x20, CTRL_BUTTON },
    { "Shift_A",          0, 0x01, CTRL_BUTTON },
    { "Shifted_A",        3, 0x10, CTRL_BUTTON },
    { "N1_A",             4, 0x40, CTRL_BUTTON },
    { "N2_A",             0, 0x10, CTRL_BUTTON },
    { "N3_A",             0, 0x20, CTRL_BUTTON },
    { "N4_A",             0, 0x40, CTRL_BUTTON },
    { "N5_A",             5, 0x01, CTRL_BUTTON },
    { "N6_A",             5, 0x02, CTRL_BUTTON },
    { "N7_A",             5, 0x04, CTRL_BUTTON },
    { "N8_A",             5, 0x08, CTRL_BUTTON },
    { "RWD_A",            0, 0x08, CTRL_BUTTON },
    { "FWD_A",            0, 0x80, CTRL_BUTTON },
    { "CUE_A",            1, 0x02, CTRL_BUTTON },
    { "Play_A",           1, 0x04, CTRL_BUTTON },
    { "Listen_A",         1, 0x01, CTRL_BUTTON },
    { "Load_A",           1, 0x08, CTRL_BUTTON },

    /* Buttons - Deck B */
    { "PitchReset_B",     4, 0x02, CTRL_BUTTON },
    { "PitchBendMinus_B", 3, 0x02, CTRL_BUTTON },
    { "PitchBendPlus_B",  3, 0x04, CTRL_BUTTON },
    { "Sync_B",           4, 0x08, CTRL_BUTTON },
    { "Shift_B",          3, 0x01, CTRL_BUTTON },
    { "Shifted_B",        3, 0x20, CTRL_BUTTON },
    { "N1_B",             4, 0x04, CTRL_BUTTON },
    { "N2_B",             2, 0x10, CTRL_BUTTON },
    { "N3_B",             2, 0x20, CTRL_BUTTON },
    { "N4_B",             2, 0x40, CTRL_BUTTON },
    { "N5_B",             5, 0x10, CTRL_BUTTON },
    { "N6_B",             5, 0x20, CTRL_BUTTON },
    { "N7_B",             5, 0x40, CTRL_BUTTON },
    { "N8_B",             5, 0x80, CTRL_BUTTON },
    { "RWD_B",            3, 0x08, CTRL_BUTTON },
    { "FWD_B",            2, 0x80, CTRL_BUTTON },
    { "CUE_B",            2, 0x02, CTRL_BUTTON },
    { "Play_B",           2, 0x04, CTRL_BUTTON },
    { "Listen_B",         2, 0x01, CTRL_BUTTON },
    { "Load_B",           2, 0x08, CTRL_BUTTON },

    /* Global buttons */
    { "Vinyl",            4, 0x10, CTRL_BUTTON },
    { "Magic",            4, 0x01, CTRL_BUTTON },
    { "Up",               1, 0x10, CTRL_BUTTON },
    { "Down",             1, 0x80, CTRL_BUTTON },
    { "Folders",          1, 0x20, CTRL_BUTTON },
    { "Files",            1, 0x40, CTRL_BUTTON },

    /* Dials and sliders (0x00 to 0xFF) */
    { "Treble_A",         7,  0xFF, CTRL_SLIDER },
    { "Medium_A",         8,  0xFF, CTRL_SLIDER },
    { "Bass_A",           9,  0xFF, CTRL_SLIDER },
    { "Vol_A",            6,  0xFF, CTRL_SLIDER },
    { "Treble_B",         12, 0xFF, CTRL_SLIDER },
    { "Medium_B",         13, 0xFF, CTRL_SLIDER },
    { "Bass_B",           14, 0xFF, CTRL_SLIDER },
    { "Vol_B",            11, 0xFF, CTRL_SLIDER },
    { "XFader",           10, 0xFF, CTRL_SLIDER },

    /* Jog wheels / rotary encoders (0x00 to 0xFF wrap-around) */
    { "Jog_A",            15, 0xFF, CTRL_ENCODER },
    { "Pitch_A",          17, 0xFF, CTRL_ENCODER },
    { "Jog_B",            16, 0xFF, CTRL_ENCODER },
    { "Pitch_B",          18, 0xFF, CTRL_ENCODER },
};

void mappings_process_event(uint8_t control_id, control_type_t type,
                            uint8_t old_value, uint8_t new_value) {
    if (control_id >= NUM_CONTROLS) return;

    LOG("%s: %d -> %d\n", g_control_table[control_id].name, old_value, new_value);

    switch (type) {
    case CTRL_BUTTON:
        if (new_value)
            midi_out_note_on(MIDI_CHANNEL, control_id, 127);
        else
            midi_out_note_off(MIDI_CHANNEL, control_id);
        break;

    case CTRL_SLIDER:
        midi_out_cc(MIDI_CHANNEL, control_id, new_value / 2);
        break;

    case CTRL_ENCODER: {
        int diff = (int)new_value - (int)old_value;
        if (diff > 127)  diff -= 256;
        if (diff < -128) diff += 256;
        if (diff == 0) break;
        midi_out_cc(MIDI_CHANNEL, control_id, (diff > 0) ? 1 : 127);
        break;
    }
    }
}
