#include "midi_out.h"
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>

static HMIDIOUT s_midi_handle = NULL;

/* Skip the default Microsoft GS Wavetable Synth — find a real port */
static UINT find_best_port(UINT num_devs) {
    MIDIOUTCAPS caps;

    /* First pass: prefer any non-Microsoft-GS port */
    for (UINT i = 0; i < num_devs; i++) {
        if (midiOutGetDevCaps(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            if (strstr(caps.szPname, "Microsoft GS") == NULL) {
                return i;
            }
        }
    }

    /* Fallback: use port 0 */
    return 0;
}

void midi_out_list(void) {
    UINT num_devs = midiOutGetNumDevs();
    printf("MIDI output ports: %u\n", num_devs);
    MIDIOUTCAPS caps;
    for (UINT i = 0; i < num_devs; i++) {
        if (midiOutGetDevCaps(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            printf("  %u: %s\n", i, caps.szPname);
        }
    }
}

int midi_out_init(void) {
    UINT num_devs = midiOutGetNumDevs();
    if (num_devs == 0) {
        fprintf(stderr, "No MIDI output devices found\n");
        return -1;
    }

    /* List all ports */
    MIDIOUTCAPS caps;
    for (UINT i = 0; i < num_devs; i++) {
        if (midiOutGetDevCaps(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            printf("MIDI: port %u: %s\n", i, caps.szPname);
        }
    }

    UINT port = find_best_port(num_devs);
    midiOutGetDevCaps(port, &caps, sizeof(caps));
    printf("MIDI: opening port %u: %s\n", port, caps.szPname);

    MMRESULT res = midiOutOpen(&s_midi_handle, port, 0, 0, CALLBACK_NULL);
    if (res != MMSYSERR_NOERROR) {
        fprintf(stderr, "MIDI: midiOutOpen failed: %u\n", res);
        return -1;
    }

    return 0;
}

static void send_msg(uint8_t status, uint8_t data1, uint8_t data2) {
    if (!s_midi_handle) return;
    DWORD msg = status | ((DWORD)data1 << 8) | ((DWORD)data2 << 16);
    midiOutShortMsg(s_midi_handle, msg);
}

void midi_out_note_on(uint8_t channel, uint8_t note, uint8_t velocity) {
    send_msg(0x90 | (channel & 0x0F), note & 0x7F, velocity & 0x7F);
}

void midi_out_note_off(uint8_t channel, uint8_t note) {
    send_msg(0x80 | (channel & 0x0F), note & 0x7F, 0);
}

void midi_out_cc(uint8_t channel, uint8_t cc_num, uint8_t value) {
    send_msg(0xB0 | (channel & 0x0F), cc_num & 0x7F, value & 0x7F);
}

void midi_out_close(void) {
    if (s_midi_handle) {
        midiOutClose(s_midi_handle);
        s_midi_handle = NULL;
    }
}
