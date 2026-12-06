<div align="center">

![MIDI++ Logo](https://github.com/user-attachments/assets/07ee6238-43bc-4080-8514-84848d499851 "MIDI++ Logo")

# MIDI++

**English** · [简体中文](docs/i18n/README.zh-Hans.md) · [हिन्दी](docs/i18n/README.hi.md) · [Español](docs/i18n/README.es.md) · [العربية](docs/i18n/README.ar.md) · [Français](docs/i18n/README.fr.md) · [বাংলা](docs/i18n/README.bn.md) · [Português](docs/i18n/README.pt.md) · [Bahasa Indonesia](docs/i18n/README.id.md) · [اردو](docs/i18n/README.ur.md) · [Русский](docs/i18n/README.ru.md)

[![Stars](https://img.shields.io/github/stars/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/stargazers)
[![Issues](https://img.shields.io/github/issues/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/issues)
[![Fork release](https://img.shields.io/github/v/release/ITSTEPNOV/MIDIPlusPlus?style=for-the-badge&logo=github&label=Fork%20release&color=brightgreen)](https://github.com/ITSTEPNOV/MIDIPlusPlus/releases/latest)
[![Users Love Us](https://img.shields.io/badge/SourceForge-Users%20Love%20Us-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)
[![Rising Star](https://img.shields.io/badge/SourceForge-Rising%20Star-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)

**MIDI++** plays MIDI files, or a MIDI keyboard, into Roblox pianos and any app that reads the keyboard.

**[Download the fork for Windows x64](https://github.com/ITSTEPNOV/MIDIPlusPlus/releases/latest)**

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/fork-window-dark.png">
  <img src="docs/fork-window-light.png" alt="MIDI++ fork with the MIDI library, audio preview controls, separate instrument rows and muted percussion" width="860">
</picture>
</div>

Original MIDI++ by Zeph (Zephkek). Fork by ITSTEPNOV. [Original MIDI++ project](https://github.com/Zephkek/MIDIPlusPlus)

## What this fork adds

- **Instrument rows and percussion mute.** Mixed MIDI tracks split by channel and by instrument changes (`Program Change`). Each part has its own mute and solo controls. General MIDI percussion on channel 10 starts muted. Parts that share a channel and instrument throughout remain together.
- **Audio preview.** Listen inside MIDI++ before sending notes to a game. Preview has its own volume control.
- **Folder playlists and compact library.** Import a folder as a playlist named after it, browse nested folders and search in the resizable compact view.
- **Performance presets.** Choose Original, Beginner, Intermediate, Maestro, Superman or Manual. Chord staggering varies when each key is pressed and how long it is held.
- **Playable cues.** Try the opening chord note by note and then together, replay a note or chord while paused, or play the ending and fade-out separately.
- **Interface and note sequences.** Switch among 11 languages, collapse the keyboard or log, and load `.notes.json` files from a model or script.

## Features from the original project
* **Every note lands:** held keys are released before they are pressed again, and notes that share a key (`t` and `T`) both play, even in one chord, and the longer one stays held.
* **Low latency:** a real-time playback thread with a high resolution timer, one SendInput per chord, new notes first.
* **Kernel streaming MIDI input** through KSMidi, with WinMM as a fallback.
* **Black MIDI:** 5 million notes load in about half a second and play on time.
* **Game window only:** switch to another app and every key is released and playback pauses. Clicking MIDI++ keeps the song going.
* **Outputs:** Keys (US positions, for Roblox), Typed (your keyboard layout) and MidiConnect.
* **Tempo, key, velocity curves, legit mode, mute and solo per track, light and dark theme.**
* **Auto-transpose:** finds the song's key and moves the game piano so more notes land on plain keys, while the song keeps its pitch. Turn it on with `AUTO_TRANSPOSE.ENABLED` in `config.json`.

## Quick Start
1. Download the Windows x64 ZIP from the [latest fork release](https://github.com/ITSTEPNOV/MIDIPlusPlus/releases/latest), unzip it and run `MIDI++.exe`.
2. Put `.mid` files in the `midi` folder and pick a song.
3. Click into the game and press **F1** (or press **Play**).

Hotkeys: **F1** play/pause, **F2** back 10 s, **F3** forward 10 s, **F4** stop and release every key. If the game runs as administrator, run MIDI++ as administrator too.

## Performance presets
Click **Style…**, choose **Original**, **Beginner**, **Intermediate**, **Maestro**, **Superman** or **Manual**, then select **Apply**. Preview and game playback use the same processed MIDI. **Stagger chords** is on by default in every preset, including Original and Manual. Switch it off in Original to preserve the source timing exactly. Superman preserves all pitches, velocities and the score's tempo. Beginner adds brief hesitations, and its optional skips affect inner chord notes and fast repetitions. Manual retains the timing, skip and pause controls. The song reloads and keeps its place. Live MIDI input is unchanged.

## Configuration
`config.json` sits next to `MIDI++.exe`. `KEY_MAPPINGS` accepts any US keyboard character (punctuation included), combos like `ctrl+q` and named keys like `VK_SPACE`. `MIDI_SETTINGS.LIVE_WAIT_MODE` can be `BLOCK` (default), `SPIN_THEN_BLOCK` or `SPIN`. A value that cannot be read falls back to its default and is reported in the log.

## Play notes from a model

Save the model's output as `name.notes.json` under the `midi` folder and click **Refresh**. Select the track and click **Preview audio** to listen, or click **Load** and then **Play** to send the notes to the game. MIDI++ receives the note events directly and uses the selected performance preset for both outputs.

```json
{
  "version": 1,
  "bpm": 120,
  "notes": [
    { "start_ms": 0, "duration_ms": 300, "note": 62, "velocity": 90 },
    { "start_ms": 0, "duration_ms": 280, "note": 65, "velocity": 78 },
    { "start_ms": 350, "duration_ms": 240, "note": 69, "velocity": 84 }
  ]
}
```

Use integer times in milliseconds and MIDI pitch numbers from 0 to 127. For an 88-key piano, use 21 to 108. Velocity ranges from 1 to 127. Give notes the same start time to form a chord. Avoid overlapping notes of the same pitch when targeting a single piano key. The optional `bpm` field defaults to 120 and gives the performance preset a tempo reference.

Try [Midnight Lantern](docs/examples/Midnight%20Lantern.notes.json), an original eight-bar example.

## Demos
[Zero latency](https://github.com/user-attachments/assets/3b567203-da44-4a30-969d-6831ef1c6067) | [Remappable keys](https://github.com/user-attachments/assets/f5f9809a-259f-46b8-8ee2-dbd527d0baef)

## Building
Windows 10/11, Visual Studio 2022 or newer with the C++ desktop workload. Open `MIDI++.sln`, pick `Release x64` and build; the exe lands in `x64/Release`. With Visual Studio 2026 accept the retarget prompt, or build with `msbuild MIDI++.sln -p:Configuration=Release -p:Platform=x64 -p:PlatformToolset=v145`.

## Roadmap

- **Audio-to-MIDI import.** Evaluate [NeuralNote](https://github.com/DamRsn/NeuralNote) by transcribing a recording rendered from a known MIDI file, then compare instrument parts, note timing and drum hits. Start by opening the exported MIDI in Preview. If the results are suitable, evaluate [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp) as an optional local engine. MuScriptor model weights are licensed CC BY-NC 4.0.

## Acknowledgements
Special thanks to **Gene** and the MIDI++ community for invaluable feedback and support. Live input uses [KSMidi](https://github.com/Zephkek/KSMidi) (MIT).

## License
GPL-3.0, see [LICENSE](LICENSE).
