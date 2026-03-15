#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <windows.h>
#include "usb_dj.h"
#include "midi_out.h"
#include "mappings.h"
#include "dj_led.h"
#include "log.h"

int g_verbose = 1;

static volatile int g_quit = 0;

static void quit_handler(int sig) {
    (void)sig;
    g_quit = 1;
}

int main(int argc, char *argv[]) {
    int mode_led_test = 0;
    int mode_led_scan = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--list") == 0) {
            midi_out_list();
            return 0;
        }
        if (strcmp(argv[i], "-q") == 0 || strcmp(argv[i], "--quiet") == 0) {
            g_verbose = 0;
            FreeConsole();
        }
        if (strcmp(argv[i], "--debug-led") == 0)
            mode_led_test = 1;
        if (strcmp(argv[i], "--scan-led") == 0)
            mode_led_scan = 1;
    }

    if (mode_led_test || mode_led_scan) {
        if (usb_dj_init(NULL) != 0)
            return 1;
        dj_led_init();
        if (mode_led_scan)
            dj_led_scan();
        else
            dj_led_test();
        usb_dj_close();
        return 0;
    }

    if (midi_out_init() != 0)
        return 1;

    if (usb_dj_init(mappings_process_event) != 0) {
        midi_out_close();
        return 1;
    }

    signal(SIGINT, quit_handler);
    signal(SIGTERM, quit_handler);

    LOG("DJ Console MIDI bridge running. Press Ctrl+C to quit.\n");

    while (!g_quit) {
        if (usb_dj_poll() != 0)
            break;
    }

    LOG("\nShutting down...\n");
    usb_dj_close();
    midi_out_close();
    return 0;
}
