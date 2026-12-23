# Super Matrix 0.4.0 - User Manual

Super Matrix is a 32-voice analog-style polysynth built on the Oberheim Matrix
voice. It plays Matrix-6 / 6R / 1000 patches and Matrix-12 / Xpander patches.
Every control is on one page, so there are no menus to dig through.

Formats: VST3 instrument and a standalone Windows app (ASIO or Windows Audio).

---

## 1. Installing

Run `SuperMatrix-0.4.0-Windows-Setup.exe`.

* **VST3**: the default folder is `C:\Program Files\Common Files\VST3`. If you
  choose "Install for me only", it goes to
  `%LOCALAPPDATA%\Programs\Common\VST3` and Setup needs no admin rights.
  Rescan plugins in your DAW afterwards.
* **Standalone app**: optional. It gets a Start menu entry and, if you tick it,
  a desktop shortcut.

Close your DAW before installing, so the plugin can be replaced.

## 2. Standalone app and ASIO

The first time it starts, the app:

1. opens the first **hardware ASIO driver** it finds, on outputs 1-2, at the
   driver's own buffer size. Virtual drivers such as ASIO4ALL, FlexASIO and
   ASIO Link are skipped. If no hardware driver opens, it uses Windows Audio.
2. turns on **every MIDI input**, so a connected keyboard plays straight away.

To change either of these, use **Options > Audio/MIDI Settings**. The
**Control Panel** button there opens your ASIO driver's own panel, where you
set the buffer size and latency. If the device cannot be opened (for example,
a DAW is holding the ASIO driver), the app tells you and opens the settings.

You can also play the on-screen keyboard with the mouse.

## 3. The panel

| Area | What it does |
|---|---|
| **Display** | Bank and patch number, patch name (`*` = edited), and where the patch came from. Point at any control to see its full name and value. Also shows an oscilloscope, 32 voice lights and the MIDI light. |
| **Keypad** | Type two digits to pick a patch in the current bank. BANK steps through the banks. `<` `>` step through patches. STORE saves your edits. LOAD imports files. |
| **Master / Voice** | Master volume, unison voice count and detune, octave, bend range, analog drift, CEM drive (filter input saturation), stereo spread, number of voices (6-32), and key mode (Reassign, Rotate, Unison, Reassign+Rob). |
| **DCO 1 / DCO 2** | FREQ (semitones), DETUNE, SAW>TRI (Matrix wave shape), PULSE W, VOLUME. Switches: WAVE, PULSE, NOISE, CLICK (phase reset on each note), KEYBD tracking, LAG (portamento), LEVER 1 (pitch bend), VIBRATO. |
| **Sync / FM** | Sync off, soft, medium or hard, and its direction ("1 TO 2" is the Matrix way, "2 TO 1" the Xpander way). FM amount and routing: DCO1>VCF, DCO2>VCF or DCO2>DCO1. |
| **VCF** | Frequency (1 unit = 1 semitone), resonance, and all 15 Xpander modes: LP 1-4, HP 1-3, BP 2/4, notch, phase, and four HP/notch/phase + LP combinations. The Matrix-6/1000 filter is **LP 4**. |
| **VCA / Lag** | VCA 1 and VCA 2 levels, lag rate, lag mode (linear speed, linear time or exponential) and legato. |
| **ENV 1-5** | Delay, attack, decay, sustain, release and amplitude, with a shape preview. TRIG is single or multi; RESET restarts from zero. MODE is Normal, DADR, Free Run or both. SOURCE lets an LFO or the vibrato trigger the envelope, and GATE makes that happen only while a key is held. ENV 1 is wired to the filter and ENV 2 to VCA 2 through the fixed paths. |
| **LFO 1-5, Vibrato** | Speed, amplitude and retrigger point. Waves: triangle, up saw, down saw, square, random, noise and sample & hold (S&H samples the selected source). Trigger: free, single, multi or external. LAG smooths the output. Vibrato is global, and the mod wheel adds to its depth. |
| **Ramps 1-4** | Rise from 0 to full after a trigger, over the time you set. |
| **Tracking generators 1-3** | Reshape any source through a 5-point curve. Drag the points. |
| **Matrix-6 fixed mods** | The 18 dedicated Matrix paths, for example LFO1>DCO1, ENV1>VCF and ENV2>VCA2. |
| **REF SYS** | Top of the right-hand column. Plays the whole output on an ultra-high-end hi-fi rig in a listening room (a house model, not any one product): ON, ROOM (early reflections, 7 to 27 ms), STAGE (width with a locked centre, Side x0.85 to x1.35; the bass stays narrow), WALL (boundary bass, 0 to +5 dB at 90 Hz) and MIX. Zero latency, no compression, no added distortion. It is not part of a patch: changing patches keeps it, and turning it does not mark the patch edited. Off by default. |
| **Modulation matrix** | 20 paths, each source > amount (-63..+63) > destination. Sources: ENV 1-5, LFO 1-5, VIB, RAMP 1-4, KEYBD, LAG, TRACK 1-3, GATE, velocity, release velocity, pressure, pedals 1-2, bend, mod wheel, lever 3, random. |

**Controls:**

* **Knobs**: drag up or down. Double-click returns the default.
* **Selectors**: click the left third for the previous choice and anywhere else
  for the next. Right-click (or Ctrl-click) shows the full list. The mouse wheel
  steps through the choices.
* **Amount bars**: drag sideways. Double-click sets zero.

MIDI controllers: CC1 is the mod wheel, CC2 lever 3, CC4 pedal 1, CC11 pedal 2,
CC64 sustain. Channel and poly aftertouch both drive Pressure. Program change
selects a patch in the current bank.

### Fine velocity and PER-NOTE

Velocity is used as finely as your DAW sends it. The display shows **VEL FINE**
once a velocity between two MIDI 1.0 steps has arrived, otherwise **VEL 7-BIT**.

**PER-NOTE** (next to KEY MODE) lets each note have its own pitch, pressure and
timbre. Turn it on for MPE controllers and for VST3 note expression:

- MPE: channel 1 plays the whole synth, channels 2-16 play one note each. The
  bend range is 48 semitones unless the controller sets another.
- Polyphonic aftertouch reaches only its own note.
- Timbre (MPE CC74, or the Timbre expression) is **LEVER 3** in the modulation
  matrix; route it to anything there.

It starts off, is saved with your session, and does not belong to a patch. With
PER-NOTE off, bends and pressure act on all notes, as in earlier versions.

## 4. Loading Oberheim patches

Click **LOAD SYX / MID**, or drop files onto the window.

* **Matrix-6 / 6R / 1000**: single patches (`F0 10 06 01 ...`), edit-buffer
  dumps (`F0 10 06 0D ...`) and 100-patch bank dumps, in `.syx` files or as
  SysEx inside `.mid` files.
* **Matrix-12 / Xpander**: single-patch dumps (`F0 10 02 01 00 ...`) and
  "all data" dumps, which are a series of singles.
* Other messages in the same file are skipped. Large files are split into
  banks of 100 patches.

Imported patches are converted to the Super Matrix engine:

* **Matrix patches** use LP 4, the 18 fixed paths and matrix slots 1-10.
  MIX becomes the two DCO volumes (0 = DCO 2 only, 63 = DCO 1 only).
* **Xpander patches** set the 15-mode filter, 5 envelopes, 5 LFOs, 4 ramps,
  3 trackers and all 20 paths, with the fixed paths at zero.

The librarian tags each patch **M6** (Matrix), **XP** (Xpander) or **SM** (Super
Matrix factory).

Imported banks and your USER bank are saved with your DAW project. **SAVE BANK**
writes a bank to a `.smxbank` file, which you can load again on any computer.

Notes:

* The Matrix-1000's 800 ROM patches (banks 2-9) are not included. Load them from
  your own dumps.
* DCO frequency 0 is played at the key's pitch. If a whole bank sounds an octave
  off, use the OCTAVE knob.

## 5. Storing

**STORE** writes the current sound into the current slot. When you are in the
factory bank, it goes into the same slot of the **USER** bank instead.
**RENAME** changes the patch name, **INIT PATCH** loads a basic starting sound,
and **REMOVE BANK** removes an imported bank.
