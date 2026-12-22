# Building Super Matrix 0.3.1 from source

This is the complete source of the Super Matrix 0.3.1 release (Setup.exe and
portable zip), under the GNU AGPLv3 (see `LICENSE`).

## What you need (Windows)

- Visual Studio 2022 or Build Tools 2022 (C++ desktop workload), CMake 3.22+
- **JUCE 9.0.1** in `_tools/JUCE`:
  `git clone --branch 9.0.1 --depth 1 https://github.com/juce-framework/JUCE _tools/JUCE`
  (or pass `-DSUPERMATRIX_JUCE_DIR=<path>`)

## Build

```powershell
cmake -S . -B build
cmake --build build --config Release --target SuperMatrix_VST3 -- /m
cmake --build build --config Release --target SuperMatrix_Standalone -- /m
```

Build one target at a time. The output goes to
`build/plugins/SuperMatrix/SuperMatrix_artefacts/Release/`.

## Tests

Configure with `-DSUPERMATRIX_BUILD_TESTS=ON` and build `SuperMatrixTests`.
The tests cover the parameter table, Matrix and Xpander SysEx import, file and
bank loading, every factory patch, the filter and key modes, a 32-voice load and
the reference system. The executable also has these options:

- `--snapshot ui.png` renders the panel.
- `--probe <file.syx|file.mid>...` imports real patch dumps, plays every patch
  and lists the silent ones.

## Other files

- Icons and installer art: `plugins/SuperMatrix/Assets/src/make_assets.py`
  (needs Microsoft Edge).
- Installer: `plugins/SuperMatrix/Installer/SuperMatrix.iss` (Inno Setup 6).
  It expects `release/SuperMatrix-v0.3.1/` three folders above the `.iss`,
  holding `VST3/`, `Standalone/` and `USER_MANUAL.md`.
