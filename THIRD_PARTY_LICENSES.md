# Third-party software

## JUCE

https://juce.com (version 9.0.1). Used under the GNU Affero General Public
License v3; see `LICENSE.txt`. Super Matrix uses these parts of it:

- **JUCE's VST3 client**, which includes the Steinberg VST3 SDK (MIT
  license). VST is a trademark of Steinberg Media Technologies GmbH.
- **The ASIO interface headers JUCE ships** (GPLv3): the standalone app's ASIO
  support. ASIO is a trademark of Steinberg Media Technologies GmbH.

## Patch formats (layout facts only, no code copied)

- **Matrix-6 / 6R / 1000** single patches and banks: byte order and field
  packing follow the Matrix-6 MIDI specification (ROM 2.13) as implemented in
  Edisyn's Matrix-1000 editor by Sean Luke (Apache License 2.0,
  https://github.com/eclab/edisyn). Only the layout was used.
- **Matrix-12 / Xpander** single patches: the layout comes from Greg Baumont's
  `XpanderSysEx.h` specification (GPL) and was checked against a known dump.
  Only layout facts were used; no code was copied.

## Algorithms (written from published descriptions)

- The pole-mixing filter modes follow the published Xpander / Matrix-12
  filter descriptions. The reference system's filters are Robert
  Bristow-Johnson's *Audio EQ Cookbook* biquads.

## Factory patches

The 21 factory patches are original programs made on Super Matrix's own
engine. No Oberheim factory patches are included.

## Trademarks

Oberheim, Matrix-6, Matrix-1000, Matrix-12 and Xpander are trademarks of their
owners; CEM3396 is a Curtis Electromusic part number. Super Matrix is not
affiliated with, endorsed by or licensed from them. The names are used only to
describe the patch formats it reads and the style of its sound.
