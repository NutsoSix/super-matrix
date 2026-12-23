# Changelog

## 0.3.3 (2026-12-22)

- **Fixed:** file windows (load SysEx / MIDI, save a bank) now belong to the window they were
  opened from and come to the front. Before, one could open behind the DAW,
  and the plugin then looked frozen.
- A second click on the button shows the open file window again.
- The sound and saved sessions are unchanged.

## 0.3.2 (2026-12-22)

- **Publisher is now NutsoSix** (was Noizefield) in the plugin, the installer
  and its images. Plugin IDs are unchanged, so sets and automation keep
  working, and an upgrade installs over 0.3.1 in place. No sound changes.

## 0.3.1 (2026-12-21)

- **License: GNU AGPLv3.** Super Matrix is now free software. The installer
  shows the license, and `LICENSE.txt` and `THIRD_PARTY_LICENSES.md` are
  installed with the manual. The full source is public:
  https://github.com/NutsoSix/super-matrix
- **Fixed:** the panel logo read "SUPERMATRI"; the whole name fits again.

## 0.3.0 (2026-12-21)

- **REF SYS**: a new panel (top of the right-hand column) that plays the whole
  output on a reference hi-fi system in a listening room. It is a house model
  of an ultra-high-end rig, not a measurement of any product: towers with deep
  extension (18 Hz), +0.6 dB at 180 Hz, -1 dB at 2.8 kHz and +1.5 dB of air
  from 11 kHz, driven by ultra-linear amps (no compression, no added
  distortion).
  - **ON**, **ROOM** (early reflections, 7 to 27 ms), **STAGE** (width with a
    locked centre, Side x0.85 to x1.35), **WALL** (0 to +5 dB at 90 Hz) and
    **MIX**. Zero latency.
  - It is not part of a patch: patches, banks and SysEx leave it alone, and
    turning it does not mark the patch edited. Off by default.
  - The same model as Aether NAM 0.15.0's Cab stage and the REF SYS in
    SECTOR-9, SECTOR 3060, MPC 3060 and Chartbreaker 13.
- The LIBRARIAN is 126 px shorter to make room.

## 0.2.1 (2026-12-13)

- Imported patches past number 20 play: the host program list is fixed at 100.
- VCF keyboard tracking starts at note 24, as the factory banks imply.
- Matrix "ping" patches (DCOs off, full resonance) self-oscillate.
- The extra patch 100 at the end of Matrix-6 dumps is skipped.

## 0.2.0 (2026-12-12)

- Rewritten as a Matrix-6/1000 + Matrix-12/Xpander superset: 2 DCOs, the
  15-mode pole-mixing VCF, 5 envelopes, 5 LFOs, vibrato, 4 ramps, 3 tracking
  generators, the 18 Matrix fixed paths and a 20-slot modulation matrix.
- One-page panel with no menu diving, a librarian, and .syx / .mid import of
  Matrix and Xpander patches and banks.
- Standalone app with ASIO first.
