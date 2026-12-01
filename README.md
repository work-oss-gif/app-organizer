# Overdub Desktop

A Windows 11 recording app in the style of Digital Performer, made with JUCE.
It is the desktop version of the Overdub web app, and it can run **VST3 plugins**.

## What it does (version 0.1)

- Record your microphone (input 1) onto the armed track. Every take is also saved as a
  WAV file in `Documents\Overdub Desktop\Takes`.
- Tracks with record-arm, mute and solo. Selecting a track arms it.
- Mixer with a fader, pan and meter on every track, plus a master fader.
- **4 VST3 insert slots per track.** Click `+ insert` to add a plugin; click a used slot to open
  the plugin window, bypass it, replace it or remove it.
- Plugin scanner (`Plugins...`): finds VST3 plugins in `C:\Program Files\Common Files\VST3`.
- Metronome click, tempo, timeline zoom.
- Export the whole mix, through all plugins, to a 24-bit WAV.

## Keys

| Key | Action |
|---|---|
| Space | Play / Stop |
| R | Record |
| Enter / Home | Return to start |
| Up / Down | Select (and arm) the track above / below |
| Delete | Delete the selected clip |
| T | Add a track |
| = / - | Zoom the timeline in / out |

## Building

GitHub Actions builds `Overdub Desktop.exe` on every push to this branch
(see `.github/workflows/build-windows.yml`). To build it yourself:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

JUCE is downloaded automatically. JUCE is used under the AGPLv3 licence, so this project's
source stays open.
