#include "midi_out.h"
#include <stdio.h>
#include <windows.h>
#include "teVirtualMIDI.h"
#include "log.h"

#define PORT_NAME  L"DJConsole MIDI"

static LPVM_MIDI_PORT s_port = NULL;

void midi_out_list(void) {
    LPCWSTR ver = virtualMIDIGetVersion(NULL, NULL, NULL, NULL);
    LPCWSTR drv = virtualMIDIGetDriverVersion(NULL, NULL, NULL, NULL);
    LOG("teVirtualMIDI dll: %ls\n", ver ? ver : L"(n/a)");
    LOG("teVirtualMIDI drv: %ls\n", drv ? drv : L"(n/a)");
}

int midi_out_init(void) {
    LPCWSTR ver = virtualMIDIGetVersion(NULL, NULL, NULL, NULL);
    if (ver)
        LOG("MIDI: teVirtualMIDI %ls\n", ver);

    s_port = virtualMIDICreatePortEx2(PORT_NAME, NULL, 0, 0,
                                       TE_VM_FLAGS_PARSE_TX |
                                       TE_VM_FLAGS_INSTANTIATE_BOTH);
    if (!s_port) {
        fprintf(stderr, "MIDI: virtualMIDICreatePortEx2 failed: %lu\n",
                GetLastError());
        return -1;
    }

    LOG("MIDI: virtual port \"DJConsole MIDI\" created\n");
    return 0;
}

static void send_msg(uint8_t status, uint8_t data1, uint8_t data2) {
    if (!s_port) return;
    BYTE buf[3] = { status, data1, data2 };
    virtualMIDISendData(s_port, buf, 3);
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
    if (s_port) {
        virtualMIDIClosePort(s_port);
        s_port = NULL;
        LOG("MIDI: virtual port closed\n");
    }
}
