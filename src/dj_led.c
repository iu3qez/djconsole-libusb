#include "dj_led.h"
#include "usb_dj.h"
#include "log.h"
#include <stdio.h>
#include <conio.h>
#include <windows.h>

static const struct {
    uint8_t     note;
    const char *name;
} s_led_map[] = {
    /* Deck A */
    {  1, "K1_A (Loop In)"  },
    {  2, "K2_A (Loop Out)" },
    {  5, "K5_A (Hotcue 1)" },
    {  6, "K6_A (Hotcue 2)" },
    {  7, "K7_A (Hotcue 3)" },
    {  8, "K8_A (Hotcue 4)" },
    { 10, "PitchDown_A"     },
    { 11, "PitchUp_A"       },
    { 14, "Cue_A"           },
    { 15, "Play_A"          },
    { 16, "Listen_A"        },
    { 18, "Sync_A"          },
    { 19, "SyncFixed_A"     },
    /* Deck B */
    { 21, "K1_B (Loop In)"  },
    { 22, "K2_B (Loop Out)" },
    { 23, "K3_B (Pad 3)"    },
    { 24, "K4_B (Pad 4)"    },
    { 25, "K5_B (Hotcue 1)" },
    { 26, "K6_B (Hotcue 2)" },
    { 27, "K7_B (Hotcue 3)" },
    { 28, "K8_B (Hotcue 4)" },
    { 30, "PitchDown_B"     },
    { 31, "PitchUp_B"       },
    { 34, "Cue_B"           },
    { 35, "Play_B"          },
    { 36, "Listen_B"        },
    { 38, "Sync_B"          },
    { 39, "SyncFixed_B"     },
    /* Global */
    { 43, "Folder_B"        },
    { 44, "Folder_A"        },
    { 45, "Scratch"         },
    { 46, "Automix"         },
};

#define LED_COUNT (sizeof(s_led_map) / sizeof(s_led_map[0]))

static void send_note(uint8_t note, uint8_t velocity) {
    uint8_t pkt[3] = { 0x90, note, velocity };
    if (usb_dj_send(pkt, 3) != 0)
        fprintf(stderr, "LED: send failed note=%d vel=0x%02X\n", note, velocity);
}

void dj_led_init(void) {
    uint8_t reset_cmd[] = { 0xB0, 0x7F, 0x7F };
    usb_dj_send(reset_cmd, 3);
    Sleep(20);
    dj_led_all_off();
    LOG("LED: initialized (%d LEDs)\n", (int)LED_COUNT);
}

void dj_led_set(uint8_t note, int on) {
    if (note > LED_NOTE_MAX) return;
    send_note(note, on ? 0x7F : 0x00);
}

void dj_led_all_off(void) {
    for (int i = 0; i < (int)LED_COUNT; i++) {
        send_note(s_led_map[i].note, 0x00);
        send_note(s_led_map[i].note + LED_BLINK_OFFSET, 0x00);
    }
}

void dj_led_test(void) {
    printf("LED test: sweeping %d LEDs on...\n", (int)LED_COUNT);

    for (int i = 0; i < (int)LED_COUNT; i++) {
        printf("  [%2d] note=%2d  %-20s  ON\n",
               i, s_led_map[i].note, s_led_map[i].name);
        send_note(s_led_map[i].note, 0x7F);
        Sleep(50);
    }

    printf("LED test: all on, waiting 1s...\n");
    Sleep(1000);

    printf("LED test: sweeping off...\n");
    for (int i = 0; i < (int)LED_COUNT; i++) {
        send_note(s_led_map[i].note, 0x00);
        Sleep(50);
    }

    printf("LED test: done.\n");
}

void dj_led_scan(void) {
    printf("LED scan: UP/DOWN arrows to navigate, Q to quit.\n\n");

    int note = 0;
    int prev = -1;

    for (;;) {
        if (prev >= 0)
            send_note((uint8_t)prev, 0x00);

        send_note((uint8_t)note, 0x7F);
        printf("\r  note=%3d  ON  -- which LED?       ", note);
        fflush(stdout);
        prev = note;

        /* Wait for keypress */
        int ch = _getch();
        if (ch == 'q' || ch == 'Q')
            break;
        if (ch == 0 || ch == 0xE0) {
            ch = _getch();
            if (ch == 72 && note < 127)      /* Up arrow */
                note++;
            else if (ch == 80 && note > 0)   /* Down arrow */
                note--;
        }
    }

    send_note((uint8_t)prev, 0x00);
    printf("\nLED scan: done.\n");
}
