# DJ Console libusb MIDI Bridge — Design

## Overview

A userspace USB-to-MIDI bridge for the **Hercules DJ Console MP3 e2** (VID `0x06F8`, PID `0xB105`). Reads the controller via libusb, translates controls to MIDI messages, and outputs them to the first available Windows MIDI port (e.g., loopMIDI) via the winmm API.

Single CLI executable. C pure. No C++.

## Architecture

```
  Hercules DJ Console MP3 e2
           |
     [libusb bulk IN]
           |
       usb_dj.c        — USB init sequence, bulk polling, state diff
           |
      callback(control_id, type, old_value, new_value)
           |
      mappings.c        — hardcoded control table + event-to-MIDI conversion
           |
      midi_out.c        — winmm midiOutShortMsg
           |
     [loopMIDI virtual port]
```

## Toolchain and Dependencies

**Environment:** WSL2 with mingw-w64 cross-compiler.

**Setup:**
```
sudo apt install mingw-w64 cmake pkg-config
```

**Dependencies:**
- **libusb 1.0** — prebuilt MinGW release downloaded and referenced via CMake toolchain file
- **winmm** — Windows system library, linked directly

**USB driver prerequisite:** User must install WinUSB or libusb-win32 on the Hercules device via Zadig.

**CMake cross-compilation:** A toolchain file (`mingw-w64.cmake`) sets the compiler to `x86_64-w64-mingw32-gcc` and points to the libusb prebuilt headers/libs.

## File Structure

```
djconsole_libusb/
├── CMakeLists.txt
├── cmake/
│   └── mingw-w64.cmake       # Cross-compile toolchain file
├── src/
│   ├── main.c                # Entry point, signal handler, main loop
│   ├── usb_dj.c              # USB communication
│   ├── usb_dj.h
│   ├── midi_out.c            # MIDI output via winmm
│   ├── midi_out.h
│   ├── mappings.c            # Control table + MIDI mapping logic
│   └── mappings.h
├── libs/
│   └── libusb/               # Prebuilt libusb MinGW headers + .a/.dll
├── docs/                     # Reference ESP32 implementations
```

## Module: usb_dj

**Responsibility:** USB communication with the Hercules controller.

### API

```c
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

**Note:** The callback does not pass the control name string (unlike the ESP32 reference's `dj_control_callback_t`). This is intentional — the hardcoded mapping in `mappings.c` uses `control_id` (array index) to look up mappings, so the name is not needed at runtime.

### Control mapping struct

The control table uses the same structure as `usb_dj_host.c`:

```c
typedef struct {
    const char *name;       // for debug logging only
    uint8_t byte_offset;    // offset into the 38-byte state
    uint8_t byte_mask;      // bitmask (0xFF for dials/encoders, specific bits for buttons)
    control_type_t type;
} control_mapping_t;
```

### Init flow

1. `libusb_init()`
2. `libusb_open_device_with_vid_pid(0x06F8, 0xB105)` — if not found, return error
3. `libusb_detach_kernel_driver()` — call it, but ignore `LIBUSB_ERROR_NOT_SUPPORTED` (expected on Windows)
4. `libusb_set_configuration(handle, 1)`
5. `libusb_claim_interface(handle, 0)` — interface 0
6. Execute 14 vendor-specific control transfers (ported from `usb_dj_host.c:s_init_sequence`). The 12 IN transfers (`0xC0`, wLength=2) require a 2-byte receive buffer; the response data is logged for debugging but otherwise discarded.
7. Find the bulk IN endpoint by reading the config descriptor (same logic as `find_bulk_in_ep`). Known endpoint for this device is `0x82` — used as fallback if descriptor parsing fails.

### Poll flow

1. `libusb_bulk_transfer()` with 20ms timeout
2. `LIBUSB_ERROR_TIMEOUT` with 0 bytes transferred is normal (no data ready) — continue polling
3. Other libusb errors → log and continue (device may have disconnected)
4. If 38+ bytes received, diff against previous state
5. For each changed control, invoke callback with control_id, type, old and new values
6. Diff logic identical to `usb_dj_host.c:process_state_update`:
   - Buttons: mask and normalize to 0/1
   - Dials/encoders: compare raw byte values

## Module: midi_out

**Responsibility:** MIDI output via Windows winmm API.

### API

```c
int  midi_out_init(void);
void midi_out_note_on(uint8_t channel, uint8_t note, uint8_t velocity);
void midi_out_note_off(uint8_t channel, uint8_t note);
void midi_out_cc(uint8_t channel, uint8_t cc_num, uint8_t value);
void midi_out_close(void);
```

### Implementation

- `midiOutGetNumDevs()` — if 0, return error (no MIDI ports available)
- `midiOutOpen(&handle, 0, ...)` — open first available port (index 0)
- `midiOutShortMsg(handle, msg)` — msg packed as DWORD: `status | (data1 << 8) | (data2 << 16)`
- `midiOutClose(handle)` on cleanup

## Module: mappings

**Responsibility:** Control table and event-to-MIDI conversion.

### Control table

59 controls ported from `usb_dj_host.c:s_mappings`:
- Buttons (id 0-45): Deck A, Deck B, global buttons
- Dials/sliders (id 46-54): Treble, Medium, Bass, Vol, XFader
- Encoders (id 55-58): Jog_A, Pitch_A, Jog_B, Pitch_B

### MIDI mapping (hardcoded defaults from event_engine.c)

- **Buttons (id 0-45):** Note On/Off, note number = control_id, velocity 127, channel 0 (= MIDI channel 1 in user-facing terms). Velocity 127 follows `event_engine.c`; the Teensy `sample.ino` used 100 but 127 is more standard.
- **Dials/sliders (id 46-54):** CC, cc_number = control_id, value = `raw / 2` (integer division, producing 0-127 from 0-255), channel 0
- **Encoders (id 55-58) — CRITICAL:** CC relative with delta wrap-around.
  ```
  diff = new_value - old_value
  if (diff > 127)  diff -= 256
  if (diff < -128) diff += 256
  if (diff == 0) skip
  cc_value = (diff > 0) ? 1 : 127
  ```
  This is identical to `event_engine.c:73-79`. Ensures smooth, lag-free encoder response.

### API

```c
void mappings_process_event(uint8_t control_id, control_type_t type,
                            uint8_t old_value, uint8_t new_value);
```

This function is the `usb_dj_callback_t` passed to `usb_dj_init`. It looks up the hardcoded mapping and calls the appropriate `midi_out_*` function.

## Main Loop

```c
int main(void) {
    if (midi_out_init() != 0) return 1;   // first port or exit
    if (usb_dj_init(mappings_process_event) != 0) {
        midi_out_close();
        return 1;
    }

    signal(SIGINT, quit_handler);         // sets quit flag

    while (!g_quit) {
        usb_dj_poll();                    // 20ms timeout bulk read + diff + callbacks
    }

    usb_dj_close();
    midi_out_close();
    return 0;
}
```

## Latency Analysis

- Bulk transfer timeout: 20ms
- `midiOutShortMsg`: ~0ms (kernel-buffered)
- **Worst-case end-to-end latency: ~20ms**, well within the 100ms requirement
- Encoder delta wrap-around computation is O(1), adds no measurable latency

## Future Considerations (not in scope)

- MIDI input from loopMIDI back to DJ Console (LED feedback)
- Configurable mappings from file
- Cross-platform support (Linux/Mac)
