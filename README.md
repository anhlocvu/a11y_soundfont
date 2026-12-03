# a11y soundfont

Accessible native Windows SoundFont editor (`.sf2`, `.sf3`, `.sfz`, `.dls`, `.sfArk`, `.organ`) built in pure C++17 and wxWidgets with `wxUSE_ACCESSIBILITY=1` for the NVDA (NonVisual Desktop Access) screen reader and Windows UI Automation, reusing Polyphone's Qt-free synthesis and SoundFont core.

## User Documentation

User guides are located in `docs/` and automatically copied alongside the built executable:

- [Quick Start Guide](docs/QUICKSTART.md)
- [Complete Guide (English)](docs/GUIDE_EN.md)
- [Complete Guide (Vietnamese)](docs/GUIDE_VI.md)

## Prerequisites and Libraries

- **OS**: Windows 10 / 11 x64
- **Compiler & Build System**: Visual Studio 2022 (MSVC x64, C++17), CMake 3.20 or newer
- **GUI Framework**: wxWidgets 3.2.9 (`wxMSW`, static x64 build with `wxUSE_ACCESSIBILITY=1`, components `core`, `base`, `adv`), installed by default at `C:\wxWidgets`
- **Audio & Compression Libraries** (configured via `CMAKE_PREFIX_PATH`, default `C:\deps`):
  - `zlib` (static `zs` / `zlibstatic`)
  - `Ogg`
  - `Vorbis` (`vorbis`, `vorbisenc`)
  - `FLAC`
  - `Opus`
  - `SndFile` (`libsndfile`)
- **Bundled Third-Party Dependencies**:
  - `RtAudio` and `RtMidi` (`third_party/`)
  - `doctest` (`tests/cpp/third_party/`)
- **End-to-End (E2E) Accessibility Testing (optional)**: Python 3.11+ with `pytest` and `pywinauto`

## Build and Test Instructions

### Configure and Build (Windows x64 Release)

```powershell
cmake --preset win64-vs2022
cmake --build --preset win64-release --parallel
```

Build outputs are placed in `build\Release\`, including `a11y_soundfont.exe` and the bundled `docs\` folder (`build\Release\docs\`).

### Build Core & Tests Only (No UI)

```powershell
cmake -B build -DCMAKE_PREFIX_PATH="C:/deps" -DA11Y_SF_BUILD_UI=OFF
cmake --build build --config Release --parallel
```

### Run C++ Unit and Integration Tests

```powershell
ctest --preset win64-release --output-on-failure
.\build\tests\cpp\Release\a11y_sf_tests.exe
```

### Run Windows UIA End-to-End Accessibility Tests

```powershell
python -m pytest tests\a11y_e2e\test_ui_accessibility.py -v
```

## License

Licensed under the **GNU General Public License v3.0 (GPL-3.0)**. See [LICENSE](LICENSE) for details.
