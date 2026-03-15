#include <stdio.h>
#include <string.h>
#include <signal.h>
#include "usb_dj.h"
#include "midi_out.h"
#include "mappings.h"

static volatile int g_quit = 0;

static void quit_handler(int sig) {
    (void)sig;
    g_quit = 1;
}

int main(int argc, char *argv[]) {
    if (argc > 1 && strcmp(argv[1], "--list") == 0) {
        midi_out_list();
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

    printf("DJ Console MIDI bridge running. Press Ctrl+C to quit.\n");

    while (!g_quit) {
        if (usb_dj_poll() != 0)
            break;
    }

    printf("\nShutting down...\n");
    usb_dj_close();
    midi_out_close();
    return 0;
}
