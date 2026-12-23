# Super Matrix

[![CI](https://github.com/NutsoSix/super-matrix/actions/workflows/ci.yml/badge.svg)](https://github.com/NutsoSix/super-matrix/actions/workflows/ci.yml)

<img src="docs/icon.png" width="96" align="right" alt="">

A 32-voice polysynth for Windows (VST3 and a standalone app with ASIO) in the
style of the Oberheim Matrix-6 / Matrix-1000 and Matrix-12 / Xpander, with
everything on one page: no menu diving. It loads Matrix-6 / 6R / 1000 and
Matrix-12 / Xpander patches and banks from `.syx` and `.mid` files. It is an
original instrument, not affiliated with Oberheim.

![Super Matrix](docs/screenshot.png)

## New in 0.4.0: fine velocity and per-note expression

- **Fine velocity:** the VST3 now uses the full velocity the DAW sends instead of
  rounding it to 128 steps. You hear a difference only if your DAW or controller
  sends more than MIDI 1.0 does. The standalone app understands high resolution
  velocity from MIDI 1.0 keyboards (CC 88).
- **PER-NOTE** (new button, off by default): each note gets its own pitch,
  pressure and timbre, from VST3 note expression, from MPE controllers (channels
  2-16, bend range 48 semitones or what the controller sets) and from polyphonic
  aftertouch. Timbre plays LEVER 3 in the modulation matrix. It is saved with the
  session, not with a patch.
- The display shows what arrives: VEL 7-BIT or VEL FINE, and PER-NOTE.
- With PER-NOTE off and ordinary MIDI, the sound is identical to 0.3.3.

## New in 0.3.3: file windows open in front

- **Fixed:** file windows (load SysEx / MIDI, save a bank) now belong to the window they were
  opened from and come to the front. Before, one could open behind the DAW,
  and the plugin then looked frozen.
- A second click on the button shows the open file window again.
- The sound and saved sessions are unchanged.

## Download

Get **SuperMatrix-0.4.0-Windows-Setup.exe** from the
[latest release](https://github.com/NutsoSix/super-matrix/releases/latest).
It installs the VST3 instrument, the standalone app and the manual. The
portable zip and the full source are on the same page, each with a `.sha256`
checksum. Requirements: Windows 10/11 x64.

## What it does

- **2 DCOs** (saw-to-triangle morph, pulse, noise, sync, click) and the
  **15-mode pole-mixing VCF** of the Xpander; the Matrix-6/1000 filter is LP 4.
- **5 envelopes, 5 LFOs and vibrato, 4 ramps, 3 tracking generators**, the 18
  Matrix-6 fixed modulation paths and a **20-slot modulation matrix**.
- 6 to 32 voices, unison, analog drift, filter drive and stereo spread.
- **Librarian**: 21 original factory patches, a USER bank, and any number of
  imported Matrix and Xpander banks, saved with your project.
- **REF SYS** (new in 0.3.0): the whole output on a reference hi-fi system in a
  listening room, a house model of an ultra-high-end rig (ROOM, STAGE, WALL,
  MIX; zero latency, off by default). It is not part of a patch, so changing
  patches keeps it.

The full manual is in
[plugins/SuperMatrix/Documentation/USER_MANUAL.md](plugins/SuperMatrix/Documentation/USER_MANUAL.md).

## Build from source

See [BUILD.md](BUILD.md): Visual Studio 2022, CMake and JUCE 9.0.1. GitHub
Actions builds it and runs the tests on every push.

## License

GNU AGPLv3, see [LICENSE](LICENSE). JUCE is used under its AGPLv3 option.
Third-party notices are in [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

Oberheim, Matrix-6, Matrix-1000, Matrix-12 and Xpander are trademarks of their
owners. Super Matrix is not affiliated with, endorsed by or licensed from them;
it reads their patch formats for interoperability.
