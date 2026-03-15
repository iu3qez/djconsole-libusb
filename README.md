# DJConsole MIDI Bridge

Userspace MIDI bridge for the **Hercules DJ Console MP3 e2** on Windows.

Reads the controller's USB HID data via libusb, translates buttons/faders/jog wheels into standard MIDI messages, and exposes them through a virtual MIDI port using the [teVirtualMIDI](https://www.tobias-erichsen.de/software/virtualmidi.html) driver.

## Why

The original Guillemot/Hercules drivers are abandoned, buggy, and incompatible with modern Windows. This project bypasses them entirely: it talks to the hardware directly via libusb and creates a virtual MIDI port that any DAW or MIDI software can use. No proprietary drivers needed.

If you have one of these controllers gathering dust, this gives it a second life as a generic MIDI controller.

## Requirements

- Windows 10/11
- [loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html) installed (includes the teVirtualMIDI driver)
- [WinUSB driver](https://zadig.akeo.ie/) assigned to the DJ Console via Zadig

## Build

Cross-compiled from WSL2 with mingw-w64:

```bash
sudo apt install mingw-w64 cmake
cd build
cmake ..
cmake --build .
```

Produces `djconsole.exe`.

## Usage

```
djconsole.exe              # run the bridge (verbose)
djconsole.exe -q           # run the bridge (quiet, for background use)
djconsole.exe --quiet      # same as -q
djconsole.exe --list       # show teVirtualMIDI driver version
```

When running, the bridge creates a virtual MIDI port called **"DJConsole MIDI"** visible to any DAW or MIDI application.

## Run at login

To start the bridge automatically at Windows login:

```powershell
schtasks /create /tn "DJConsole MIDI Bridge" /tr "C:\path\to\djconsole.exe -q" /sc onlogon /rl limited
```

To remove:

```powershell
schtasks /delete /tn "DJConsole MIDI Bridge" /f
```

## MIDI mapping

| Control | MIDI | Channel |
|---------|------|---------|
| Buttons | Note On/Off (velocity 127/0) | 0 |
| Faders/knobs | CC (0-127) | 0 |
| Jog wheels | CC relative (1 = CW, 127 = CCW) | 0 |

Each control is assigned a unique CC/note number based on its index in the mapping table (see `src/mappings.c`).

## Architecture

```
DJ Console USB HID  -->  libusb  -->  mappings  -->  teVirtualMIDI  -->  DAW
     hardware            direct       translate       virtual port       any app
                         USB I/O      to MIDI         "DJConsole MIDI"
```

Pure C, no dependencies beyond libusb and teVirtualMIDI SDK.
