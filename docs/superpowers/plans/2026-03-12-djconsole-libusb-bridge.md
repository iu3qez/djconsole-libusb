# DJ Console libusb MIDI Bridge — Implementation Plan

> **For agentic workers:** REQUIRED: Use superpowers:subagent-driven-development (if subagents available) or superpowers:executing-plans to implement this plan. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a userspace USB-to-MIDI bridge that reads a Hercules DJ Console MP3 e2 via libusb and outputs MIDI to a Windows virtual port (loopMIDI) via winmm.

**Architecture:** Single-threaded CLI exe. Synchronous loop: `libusb_bulk_transfer` (20ms timeout) reads 38-byte state, diffs against previous, fires callbacks that call `midiOutShortMsg`. Three modules (`usb_dj`, `mappings`, `midi_out`) glued together by `main.c`.

**Tech Stack:** C (no C++), CMake, mingw-w64 cross-compiler (WSL2), libusb 1.0 (prebuilt MinGW), winmm (Windows system lib).

**Testing note:** This project cross-compiles for Windows from WSL2 and depends on hardware (USB controller) and Windows APIs (winmm). Automated unit tests are not practical. Verification is: (1) successful cross-compilation, (2) manual testing on Windows with actual hardware. Each task verifies compilation succeeds before committing.

**Spec:** `docs/superpowers/specs/2026-03-12-djconsole-libusb-bridge-design.md`

---

## File Map

| File | Responsibility |
|------|---------------|
| `CMakeLists.txt` | Build config, links libusb + winmm |
| `cmake/mingw-w64.cmake` | Cross-compile toolchain file |
| `src/usb_dj.h` | USB module types and API (`control_type_t`, `usb_dj_callback_t`, init/poll/close) |
| `src/usb_dj.c` | libusb communication: device open, init sequence, bulk polling, state diff |
| `src/midi_out.h` | MIDI output API (init, note_on, note_off, cc, close) |
| `src/midi_out.c` | winmm wrapper: open first port, send MIDI short messages |
| `src/mappings.h` | Mapping API (`mappings_process_event`) |
| `src/mappings.c` | 59-control table + event-to-MIDI conversion (buttons→notes, dials→CC, encoders→CC relative) |
| `src/main.c` | Entry point, signal handler, main loop |

---

## Chunk 1: Build System + Dependency Setup

### Task 1: Download libusb prebuilt MinGW release

**Files:**
- Create: `libs/libusb/` (directory with prebuilt headers + libs)

- [ ] **Step 1: Download and extract libusb MinGW prebuilt**

```bash
mkdir -p libs/libusb
cd libs/libusb
# Download latest libusb release for MinGW
wget https://github.com/libusb/libusb/releases/download/v1.0.27/libusb-1.0.27.7z
# If 7z not available: sudo apt install p7zip-full
7z x libusb-1.0.27.7z
# The archive contains:
#   include/libusb-1.0/libusb.h
#   MinGW64/static/libusb-1.0.a
#   MinGW64/dll/libusb-1.0.dll
#   MinGW64/dll/libusb-1.0.dll.a
```

- [ ] **Step 2: Verify files are in place**

```bash
ls libs/libusb/include/libusb-1.0/libusb.h
ls libs/libusb/MinGW64/static/libusb-1.0.a
```

Expected: both files exist.

- [ ] **Step 3: Commit**

```bash
git add libs/libusb/
git commit -m "add: libusb 1.0.27 prebuilt MinGW64 headers and static lib"
```

### Task 2: Create CMake toolchain file

**Files:**
- Create: `cmake/mingw-w64.cmake`

- [ ] **Step 1: Write the toolchain file**

```cmake
# cmake/mingw-w64.cmake — Cross-compile from WSL2 to Windows with mingw-w64

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)

set(CMAKE_FIND_ROOT_PATH /usr/x86_64-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
```

- [ ] **Step 2: Commit**

```bash
git add cmake/mingw-w64.cmake
git commit -m "add: mingw-w64 CMake toolchain file for WSL2 cross-compilation"
```

### Task 3: Create CMakeLists.txt

**Files:**
- Create: `CMakeLists.txt`

- [ ] **Step 1: Write CMakeLists.txt**

```cmake
cmake_minimum_required(VERSION 3.16)
project(djconsole C)

set(LIBUSB_DIR ${CMAKE_SOURCE_DIR}/libs/libusb)

add_executable(djconsole
    src/main.c
    src/usb_dj.c
    src/midi_out.c
    src/mappings.c
)

target_include_directories(djconsole PRIVATE
    src
    ${LIBUSB_DIR}/include/libusb-1.0
)

target_compile_options(djconsole PRIVATE -Wall -Wextra -Wpedantic)

target_link_libraries(djconsole
    ${LIBUSB_DIR}/MinGW64/static/libusb-1.0.a
    winmm
    setupapi
)
```

- [ ] **Step 2: Create stub source files so CMake can configure**

Create minimal stubs for all .c files (empty `main`, empty functions) so the build system can be verified end-to-end before implementing real logic.

`src/usb_dj.h`:
```c
#pragma once
#include <stdint.h>

typedef enum {
    CTRL_BUTTON,
    CTRL_SLIDER,
    CTRL_ENCODER,
} control_type_t;

typedef void (*usb_dj_callback_t)(uint8_t control_id, control_type_t type,
                                   uint8_t old_value, uint8_t new_value);

int  usb_dj_init(usb_dj_callback_t cb);
int  usb_dj_poll(void);
void usb_dj_close(void);
```

`src/usb_dj.c`:
```c
#include "usb_dj.h"
int  usb_dj_init(usb_dj_callback_t cb) { (void)cb; return -1; }
int  usb_dj_poll(void) { return 0; }
void usb_dj_close(void) {}
```

`src/midi_out.h`:
```c
#pragma once
#include <stdint.h>

int  midi_out_init(void);
void midi_out_note_on(uint8_t channel, uint8_t note, uint8_t velocity);
void midi_out_note_off(uint8_t channel, uint8_t note);
void midi_out_cc(uint8_t channel, uint8_t cc_num, uint8_t value);
void midi_out_close(void);
```

`src/midi_out.c`:
```c
#include "midi_out.h"
int  midi_out_init(void) { return -1; }
void midi_out_note_on(uint8_t channel, uint8_t note, uint8_t velocity) { (void)channel; (void)note; (void)velocity; }
void midi_out_note_off(uint8_t channel, uint8_t note) { (void)channel; (void)note; }
void midi_out_cc(uint8_t channel, uint8_t cc_num, uint8_t value) { (void)channel; (void)cc_num; (void)value; }
void midi_out_close(void) {}
```

`src/mappings.h`:
```c
#pragma once
#include "usb_dj.h"

void mappings_process_event(uint8_t control_id, control_type_t type,
                            uint8_t old_value, uint8_t new_value);
```

`src/mappings.c`:
```c
#include "mappings.h"
void mappings_process_event(uint8_t control_id, control_type_t type,
                            uint8_t old_value, uint8_t new_value) {
    (void)control_id; (void)type; (void)old_value; (void)new_value;
}
```

`src/main.c`:
```c
#include <stdio.h>
#include "usb_dj.h"
#include "midi_out.h"
#include "mappings.h"

int main(void) {
    printf("djconsole stub\n");
    return 0;
}
```

- [ ] **Step 3: Verify cross-compilation works**

```bash
mkdir -p build && cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=../cmake/mingw-w64.cmake
make
```

Expected: `djconsole.exe` is produced with no errors.

```bash
file build/djconsole.exe
```

Expected: `PE32+ executable (console) x86-64, for MS Windows`

- [ ] **Step 4: Commit**

```bash
git add CMakeLists.txt src/
git commit -m "add: CMake build system with stub source files, cross-compiles to Windows"
```

---

## Chunk 2: MIDI Output Module

### Task 4: Implement midi_out.c

**Files:**
- Modify: `src/midi_out.c`

Reference: `docs/midi_output.c` (ESP32 TinyUSB version)

- [ ] **Step 1: Write the full midi_out.c implementation**

```c
#include "midi_out.h"
#include <stdio.h>
#include <windows.h>
#include <mmsystem.h>

static HMIDIOUT s_midi_handle = NULL;

int midi_out_init(void) {
    UINT num_devs = midiOutGetNumDevs();
    if (num_devs == 0) {
        fprintf(stderr, "No MIDI output devices found\n");
        return -1;
    }

    MIDIOUTCAPS caps;
    midiOutGetDevCaps(0, &caps, sizeof(caps));
    printf("MIDI: opening port 0: %s\n", caps.szPname);

    MMRESULT res = midiOutOpen(&s_midi_handle, 0, 0, 0, CALLBACK_NULL);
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
```

- [ ] **Step 2: Verify compilation**

```bash
cd build && cmake .. -DCMAKE_TOOLCHAIN_FILE=../cmake/mingw-w64.cmake && make
```

Expected: compiles with no errors.

- [ ] **Step 3: Commit**

```bash
git add src/midi_out.c
git commit -m "feat: implement midi_out module (winmm wrapper)"
```

---

## Chunk 3: Mappings Module

### Task 5: Implement mappings.c

**Files:**
- Modify: `src/mappings.h`
- Modify: `src/mappings.c`

Reference: `docs/usb_dj_host.c` (control table), `docs/event_engine.c` (MIDI conversion logic)

- [ ] **Step 1: Update mappings.h with control_mapping_t struct**

```c
#pragma once
#include "usb_dj.h"
#include <stdint.h>

typedef struct {
    const char *name;
    uint8_t byte_offset;
    uint8_t byte_mask;
    control_type_t type;
} control_mapping_t;

#define NUM_CONTROLS 59

extern const control_mapping_t g_control_table[NUM_CONTROLS];

void mappings_process_event(uint8_t control_id, control_type_t type,
                            uint8_t old_value, uint8_t new_value);
```

- [ ] **Step 2: Write mappings.c with full control table and MIDI conversion**

```c
#include "mappings.h"
#include "midi_out.h"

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
```

- [ ] **Step 3: Verify compilation**

```bash
cd build && make
```

Expected: compiles with no errors.

- [ ] **Step 4: Commit**

```bash
git add src/mappings.h src/mappings.c
git commit -m "feat: implement mappings module (59 controls + MIDI conversion)"
```

---

## Chunk 4: USB Module

### Task 6: Implement usb_dj.c

**Files:**
- Modify: `src/usb_dj.c`

Reference: `docs/usb_dj_host.c` (init sequence, endpoint discovery, state diff)

- [ ] **Step 1: Write the full usb_dj.c implementation**

```c
#include "usb_dj.h"
#include "mappings.h"
#include <libusb.h>
#include <stdio.h>
#include <string.h>

#define HERCULES_VID    0x06F8
#define HERCULES_PID    0xB105
#define DJ_STATE_SIZE   38
#define POLL_TIMEOUT_MS 20
#define FALLBACK_EP     0x82

/* Init sequence from usb_dj_host.c */
static const struct {
    uint8_t  bm_request_type;
    uint8_t  b_request;
    uint16_t w_value;
    uint16_t w_index;
    uint16_t w_length;
} s_init_sequence[] = {
    { 0xC0, 0x2C, 0x0000, 0x0000, 2 },
    { 0xC0, 0x29, 0x0300, 0x0000, 2 },
    { 0xC0, 0x29, 0x0400, 0x0000, 2 },
    { 0xC0, 0x29, 0x0500, 0x0000, 2 },
    { 0xC0, 0x29, 0x0600, 0x0000, 2 },
    { 0xC0, 0x2C, 0x0000, 0x0000, 2 },
    { 0xC0, 0x2C, 0x0000, 0x0000, 2 },
    { 0xC0, 0x29, 0x0300, 0x0000, 2 },
    { 0xC0, 0x29, 0x0400, 0x0000, 2 },
    { 0xC0, 0x29, 0x0500, 0x0000, 2 },
    { 0xC0, 0x29, 0x0600, 0x0000, 2 },
    { 0xC0, 0x29, 0x0200, 0x0000, 2 },
    { 0x02, 0x01, 0x0000, 0x0082, 0 },
    { 0x40, 0x27, 0x0000, 0x0000, 0 },
};

#define INIT_SEQ_LEN (sizeof(s_init_sequence) / sizeof(s_init_sequence[0]))

static libusb_context       *s_ctx    = NULL;
static libusb_device_handle *s_dev    = NULL;
static uint8_t               s_ep_in  = FALLBACK_EP;
static usb_dj_callback_t     s_cb     = NULL;

static uint8_t s_state[DJ_STATE_SIZE];
static uint8_t s_old_state[DJ_STATE_SIZE];
static int     s_first_read = 1;

/* Find bulk/interrupt IN endpoint from config descriptor */
static int find_bulk_in_ep(void) {
    struct libusb_config_descriptor *config = NULL;
    libusb_device *dev = libusb_get_device(s_dev);

    if (libusb_get_active_config_descriptor(dev, &config) != 0)
        return -1;

    for (int i = 0; i < config->bNumInterfaces; i++) {
        const struct libusb_interface *iface = &config->interface[i];
        for (int j = 0; j < iface->num_altsetting; j++) {
            const struct libusb_interface_descriptor *alt = &iface->altsetting[j];
            for (int k = 0; k < alt->bNumEndpoints; k++) {
                const struct libusb_endpoint_descriptor *ep = &alt->endpoint[k];
                uint8_t dir  = ep->bEndpointAddress & 0x80;
                uint8_t type = ep->bmAttributes & 0x03;
                if (dir == LIBUSB_ENDPOINT_IN &&
                    (type == LIBUSB_TRANSFER_TYPE_BULK ||
                     type == LIBUSB_TRANSFER_TYPE_INTERRUPT)) {
                    s_ep_in = ep->bEndpointAddress;
                    printf("USB: found EP 0x%02X (%s, MPS=%d)\n",
                           s_ep_in,
                           type == LIBUSB_TRANSFER_TYPE_BULK ? "Bulk" : "Interrupt",
                           ep->wMaxPacketSize);
                    libusb_free_config_descriptor(config);
                    return 0;
                }
            }
        }
    }

    libusb_free_config_descriptor(config);
    printf("USB: no IN endpoint found, using fallback 0x%02X\n", FALLBACK_EP);
    s_ep_in = FALLBACK_EP;
    return 0;
}

/* Run the vendor-specific init sequence */
static int run_init_sequence(void) {
    uint8_t buf[2];

    printf("USB: running init sequence (%d commands)...\n", (int)INIT_SEQ_LEN);

    for (int i = 0; i < (int)INIT_SEQ_LEN; i++) {
        int ret = libusb_control_transfer(
            s_dev,
            s_init_sequence[i].bm_request_type,
            s_init_sequence[i].b_request,
            s_init_sequence[i].w_value,
            s_init_sequence[i].w_index,
            s_init_sequence[i].w_length > 0 ? buf : NULL,
            s_init_sequence[i].w_length,
            2000);

        if (ret < 0) {
            fprintf(stderr, "USB: init cmd %d/%d failed: %s\n",
                    i + 1, (int)INIT_SEQ_LEN, libusb_error_name(ret));
            return -1;
        }

        if ((s_init_sequence[i].bm_request_type & 0x80) &&
            s_init_sequence[i].w_length > 0) {
            printf("USB: init %d/%d response: %02X %02X\n",
                   i + 1, (int)INIT_SEQ_LEN, buf[0], buf[1]);
        }
    }

    printf("USB: init sequence complete\n");
    return 0;
}

int usb_dj_init(usb_dj_callback_t cb) {
    s_cb = cb;

    int ret = libusb_init(&s_ctx);
    if (ret != 0) {
        fprintf(stderr, "USB: libusb_init failed: %s\n", libusb_error_name(ret));
        return -1;
    }

    s_dev = libusb_open_device_with_vid_pid(s_ctx, HERCULES_VID, HERCULES_PID);
    if (!s_dev) {
        fprintf(stderr, "USB: device %04X:%04X not found\n", HERCULES_VID, HERCULES_PID);
        libusb_exit(s_ctx);
        s_ctx = NULL;
        return -1;
    }

    printf("USB: found Hercules DJ Console MP3 e2\n");

    /* Detach kernel driver (ignore NOT_SUPPORTED on Windows) */
    ret = libusb_detach_kernel_driver(s_dev, 0);
    if (ret != 0 && ret != LIBUSB_ERROR_NOT_SUPPORTED && ret != LIBUSB_ERROR_NOT_FOUND)
        fprintf(stderr, "USB: detach_kernel_driver: %s\n", libusb_error_name(ret));

    ret = libusb_set_configuration(s_dev, 1);
    if (ret != 0 && ret != LIBUSB_ERROR_BUSY) {
        fprintf(stderr, "USB: set_configuration failed: %s\n", libusb_error_name(ret));
        goto fail;
    }

    ret = libusb_claim_interface(s_dev, 0);
    if (ret != 0) {
        fprintf(stderr, "USB: claim_interface failed: %s\n", libusb_error_name(ret));
        goto fail;
    }

    if (find_bulk_in_ep() != 0)
        goto fail;

    if (run_init_sequence() != 0)
        goto fail;

    memset(s_state, 0, DJ_STATE_SIZE);
    memset(s_old_state, 0, DJ_STATE_SIZE);
    s_first_read = 1;

    printf("USB: ready (%d controls mapped)\n", NUM_CONTROLS);
    return 0;

fail:
    libusb_close(s_dev);
    s_dev = NULL;
    libusb_exit(s_ctx);
    s_ctx = NULL;
    return -1;
}

int usb_dj_poll(void) {
    uint8_t buf[64];
    int transferred = 0;

    int ret = libusb_bulk_transfer(s_dev, s_ep_in, buf, sizeof(buf),
                                   &transferred, POLL_TIMEOUT_MS);

    if (ret == LIBUSB_ERROR_TIMEOUT)
        return 0;   /* normal, no data ready */

    if (ret != 0) {
        fprintf(stderr, "USB: bulk read error: %s\n", libusb_error_name(ret));
        return -1;
    }

    if (transferred < DJ_STATE_SIZE)
        return 0;

    memcpy(s_state, buf, DJ_STATE_SIZE);

    /* Skip diff on first read (just capture baseline) */
    if (s_first_read) {
        memcpy(s_old_state, s_state, DJ_STATE_SIZE);
        s_first_read = 0;
        return 0;
    }

    /* Diff state and fire callbacks */
    if (s_cb) {
        for (int i = 0; i < NUM_CONTROLS; i++) {
            const control_mapping_t *m = &g_control_table[i];

            uint8_t old_val = s_old_state[m->byte_offset] & m->byte_mask;
            uint8_t new_val = s_state[m->byte_offset] & m->byte_mask;

            if (m->type == CTRL_BUTTON) {
                old_val = old_val ? 1 : 0;
                new_val = new_val ? 1 : 0;
            }

            if (new_val != old_val) {
                s_cb(i, m->type, old_val, new_val);
            }
        }
    }

    memcpy(s_old_state, s_state, DJ_STATE_SIZE);
    return 0;
}

void usb_dj_close(void) {
    if (s_dev) {
        libusb_release_interface(s_dev, 0);
        libusb_close(s_dev);
        s_dev = NULL;
    }
    if (s_ctx) {
        libusb_exit(s_ctx);
        s_ctx = NULL;
    }
}
```

- [ ] **Step 2: Verify compilation**

```bash
cd build && make
```

Expected: compiles with no errors.

- [ ] **Step 3: Commit**

```bash
git add src/usb_dj.c
git commit -m "feat: implement usb_dj module (libusb init, polling, state diff)"
```

---

## Chunk 5: Main Entry Point

### Task 7: Implement main.c

**Files:**
- Modify: `src/main.c`

- [ ] **Step 1: Write the full main.c**

```c
#include <stdio.h>
#include <signal.h>
#include "usb_dj.h"
#include "midi_out.h"
#include "mappings.h"

static volatile int g_quit = 0;

static void quit_handler(int sig) {
    (void)sig;
    g_quit = 1;
}

int main(void) {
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
```

- [ ] **Step 2: Verify final compilation**

```bash
cd build && make
file djconsole.exe
```

Expected: `PE32+ executable (console) x86-64, for MS Windows`

- [ ] **Step 3: Commit**

```bash
git add src/main.c
git commit -m "feat: implement main entry point with signal handling and main loop"
```

---

## Chunk 6: Final Verification

### Task 8: Clean build from scratch

- [ ] **Step 1: Full clean rebuild**

```bash
rm -rf build
mkdir build && cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=../cmake/mingw-w64.cmake
make
file djconsole.exe
```

Expected: builds cleanly, produces `PE32+ executable (console) x86-64, for MS Windows`.

- [ ] **Step 2: Check for compiler warnings**

```bash
cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=../cmake/mingw-w64.cmake -DCMAKE_C_FLAGS="-Wall -Wextra -Wpedantic"
make 2>&1
```

Expected: no warnings.

- [ ] **Step 3: Verify exe dependencies**

```bash
x86_64-w64-mingw32-objdump -p build/djconsole.exe | grep "DLL Name"
```

Expected: `KERNEL32.dll`, `msvcrt.dll`, `WINMM.dll` (and possibly `libusb-1.0.dll` if not statically linked). No unexpected dependencies.

- [ ] **Step 4: Final commit with any warning fixes**

If any warnings were found and fixed:
```bash
git add -u
git commit -m "fix: resolve compiler warnings"
```
