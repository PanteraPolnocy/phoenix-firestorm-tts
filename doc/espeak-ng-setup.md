# eSpeak NG Setup Guide for Firestorm TTS

This guide explains how to install eSpeak NG for use with Firestorm's Text-to-Speech feature.

## Overview

Firestorm's TTS feature uses **runtime dynamic loading** to interface with eSpeak NG. This means:

- **No compile-time linking** - The viewer builds without eSpeak NG
- **No GPL contamination** - eSpeak NG (GPL) remains separate from Firestorm (LGPL)
- **System library** - Uses the eSpeak NG already installed on your system

## Installation

### Windows

1. Download eSpeak NG from: https://github.com/espeak-ng/espeak-ng/releases
2. Run the installer (e.g., `espeak-ng-X.XX-x64.msi`)
3. The library will be installed to `C:\Program Files\eSpeak NG\`

Or using Chocolatey:
```powershell
choco install espeak-ng
```

### Linux

**Debian/Ubuntu:**
```bash
sudo apt-get install espeak-ng libespeak-ng1
```

**Fedora:**
```bash
sudo dnf install espeak-ng
```

**Arch Linux:**
```bash
sudo pacman -S espeak-ng
```

### macOS

Using Homebrew:
```bash
brew install espeak-ng
```

Or MacPorts:
```bash
sudo port install espeak-ng
```

## Library Paths

Firestorm automatically searches for eSpeak NG in these locations:

### Windows
- `espeak-ng.dll` (system PATH)
- `C:\Program Files\eSpeak NG\libespeak-ng.dll`
- `C:\Program Files (x86)\eSpeak NG\libespeak-ng.dll`

### Linux
- `libespeak-ng.so.1` (system library path)
- `/usr/lib/libespeak-ng.so.1`
- `/usr/lib/x86_64-linux-gnu/libespeak-ng.so.1`
- `/usr/lib64/libespeak-ng.so.1`
- `/usr/local/lib/libespeak-ng.so.1`

### macOS
- `libespeak-ng.dylib` (system library path)
- `/usr/local/lib/libespeak-ng.dylib`
- `/opt/homebrew/lib/libespeak-ng.dylib`
- `/usr/lib/libespeak-ng.dylib`

## Custom Library Path

If eSpeak NG is installed in a non-standard location, you can specify the path in Firestorm preferences (when the UI is implemented) or by calling:

```cpp
FSTTS::instance().setLibraryPath("/custom/path/to/libespeak-ng.so");
FSTTS::instance().init();
```

## Verifying Installation

After installing eSpeak NG, you can verify it works from the command line:

```bash
# Test text-to-speech
espeak-ng "Hello, this is a test"

# List available voices
espeak-ng --voices
```

## Troubleshooting

### "TTS not available" / "Could not find eSpeak NG library"

- Make sure eSpeak NG is installed on your system
- On Linux, ensure `libespeak-ng.so.1` is in a standard library path
- On Windows, try adding the eSpeak NG installation directory to your PATH

### "eSpeak NG library loaded but initialization failed"

- The espeak-ng-data directory might be missing
- Reinstall eSpeak NG with the full data package
- On Linux, ensure `espeak-ng-data` package is installed

### No sound in voice chat

- Make sure you're in a voice-enabled region
- Check that voice is enabled and working (you can hear others)
- The TTS audio replaces your microphone input when speaking

## Technical Details

### How it works

1. When you open the TTS floater or call `FSTTS::init()`, Firestorm tries to load the eSpeak NG shared library
2. If found, it loads the required function pointers dynamically
3. Text is synthesized to PCM audio using eSpeak's callback API
4. Audio is resampled to 48kHz if needed (WebRTC requires 48kHz)
5. Audio is injected into the WebRTC voice pipeline, replacing microphone input

### Supported eSpeak NG versions

Firestorm's TTS has been tested with eSpeak NG 1.50 and 1.51. Older versions may work but are not officially supported.

### License

eSpeak NG is licensed under the GNU General Public License v3 (GPL-3.0). By using runtime dynamic loading and not bundling eSpeak NG with Firestorm, we maintain license separation between the GPL eSpeak NG and the LGPL Firestorm viewer.

Users who want TTS functionality must install eSpeak NG separately on their system.
