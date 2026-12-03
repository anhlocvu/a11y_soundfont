# Implementation Plan: a11y soundfont

**Branch**: `001-a11y-soundfont` | **Date**: 2026-12-03 | **Spec**: [spec.md](file:///C:/Users/LCBoy/Desktop/data/github%20repository/a11y_soundfont/specs/001-a11y-soundfont/spec.md)

**Input**: Feature specification from `/specs/001-a11y-soundfont/spec.md`

## Summary

Build **a11y soundfont**, a lightweight, NVDA-first SoundFont editor in C++17 + CMake using **wxWidgets 3.2.9 (`wxMSW`, `wxUSE_ACCESSIBILITY=ON`)**. We reuse Polyphone's Qt-free `synth_core`, migrate Polyphone's `core` (SF2/SF3/SFZ/DLS/sfArk/WAV parser, model, sample DSP/analysis, undo/redo, batch tools) and `sound_engine` from Qt to pure C++17 STL, delete Polyphone's Qt GUI layers, reorganize the repository cleanly, and implement a keyboard-first, screen-reader-verified wxWidgets UI backed by automated C++ unit tests and `pywinauto` UIA E2E tests.

## Technical Context

**Language/Version**: C++17 (`CMAKE_CXX_EXTENSIONS OFF`), Python 3.11 (for UIA E2E test suite)
**Primary Dependencies**:
- GUI: wxWidgets 3.2.9 (`wxMSW`, static, `wxUSE_ACCESSIBILITY=ON`, installed at `C:\wxWidgets`)
- Audio/MIDI: Bundled `RtAudio` + `RtMidi` (WASAPI/DirectSound/ASIO/WinMM)
- Codecs: `zlib`, `libogg`, `libvorbis` (`vorbis`, `vorbisfile`, `vorbisenc`), `FLAC`, `libsndfile` (static CMake deps at `C:\deps`)
- Decompression: Bundled `sfArkLib`
**Storage**: Local files (`.sf2`, `.sf3`, `.sfz`, `.dls`, `.sfArk`, `.wav`, `.flac`, `.ogg`, `.mp3`, `.csv`, JSON/INI user preferences)
**Testing**: CTest + lightweight C++ test framework (Catch2/doctest) for `core` & `synth_core`; `pytest` + `pywinauto` (UIA backend) + NVDA Speech Viewer for UI & accessibility E2E
**Target Platform**: Windows 10/11 x64 (primary, NVDA screen reader)
**Project Type**: Native desktop application (C++17 + CMake)
**Performance Goals**: < 15 ms audio callback latency via `RtAudio`/`SynthCore`; instant (< 50 ms) tree/table focus and NVDA speech updates; fast SF2 loading
**Constraints**: Zero Qt dependencies; keep `C:` disk usage minimal (`C:\wxWidgets` = 216.1 MB static install, avoid USB drive `D:` for small-file builds); all controls keyboard-reachable with explicit `wxStaticText` labels and native Win32 accessibility
**Scale/Scope**: Full SoundFont 2.01/2.04/3.0 authoring (Samples, Instruments, Presets, ~50 Generators, Modulators, QWERTY/MIDI audition, ~30 batch tools)

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

1. **Blind-First & NVDA-Native Accessibility**: PASS — Native `wxTreeCtrl`, `wxListCtrl` (Report mode, avoiding `wxGrid`), `wxNotebook`, `wxMenuBar`, `wxAcceleratorTable`, `wxStaticText` label association, `wxAccessible` overrides, `wxSystemSettings::GetColour()`, focus restoration rules.
2. **Decoupled Qt-Free Core**: PASS — `synth_core` stays Qt-free; `core` and `sound_engine` migrated completely to C++17 STL; all Polyphone Qt UI (`mainwindow`, `dialogs`, `clavier`, `editor` widgets, `repository`, `.ui`, `.qrc`) removed.
3. **Lightweight Footprint**: PASS — wxWidgets 3.2.9 static build on `C:\wxWidgets`, static codec libs on `C:\deps` (or build-cached), no Qt/OpenSSL/WebEngine.
4. **Test-First & A11y Verification**: PASS — Unit/integration tests for `core` + `synth_core` first, followed by `pywinauto` UIA E2E tests and NVDA Speech Viewer manual checklist.
5. **Modularity & GPL-3.0 Integrity**: PASS — Strict dependency graph `synth_core -> core -> audio -> app -> ui`; Polyphone GPL-3.0 headers preserved; `GEMINI.md` updated at milestones.

## Project Structure

### Documentation (this feature)

```text
specs/001-a11y-soundfont/
├── plan.md              # This file
├── research.md          # Phase 0 architecture & Qt-migration research
├── data-model.md        # Phase 1 domain entities
└── tasks.md             # Phase 2 tasks (generated via /speckit-tasks after plan approval)
```

### Source Code (repository root after reorganization)

```text
a11y_soundfont/
├── CMakeLists.txt
├── CMakePresets.json
├── LICENSE
├── README.md
├── GEMINI.md
├── third_party/
│   ├── rtaudio/                 # From polyphone/sources/lib/_option_rtaudio
│   ├── rtmidi/                  # From polyphone/sources/lib/_option_rtmidi
│   └── sfarklib/                # From polyphone/sources/lib/_option_sfarklib
├── src/
│   ├── synth_core/              # Pure C++17 synth engine (from polyphone/sources/synth_core)
│   ├── core/                    # Pure C++17 SoundFont model/IO/DSP (migrated from polyphone/sources/core)
│   │   ├── types/               # EltID, IdList, Attribute, ModulatorData, BinaryIO
│   │   ├── model/               # Soundfonts, Soundfont, Smpl, InstPrst, Division, Modulator, TreeNode
│   │   ├── input/               # SF2/SF3, SFZ, DLS, sfArk, GrandOrgue parsers
│   │   ├── output/              # SF2/SF3, SFZ, DLS, CSV writers
│   │   ├── sample/              # Sound, SampleReader*, SampleWriterWav, SampleUtils, SoundAnalyzer
│   │   └── tools/               # Pure C++ batch tools logic + declarative ToolParameter descriptors
│   ├── audio/                   # Qt-free SoundEngine, OfflineRenderer, AudioDevice, MidiDevice, Synth
│   ├── app/                     # AppController, ConfManager (INI/JSON), KeyNameManager, QwertyKeyboardMapper
│   └── ui/                      # Accessible wxWidgets GUI
│       ├── main_frame.*         # MenuBar, Accelerators, Tabs (wxNotebook), StatusBar, F6 pane cycling
│       ├── soundfont_panel.*    # Split pane: SoundfontTreeCtrl + detail editor + audition bar
│       ├── soundfont_tree.*     # wxTreeCtrl + wxAccessible + metadata announcements + deletion focus rule
│       ├── sample_editor.*      # Labeled numeric/spin fields, analysis readout, loop nudge & preview
│       ├── generator_table.*    # wxListCtrl (Report) + accessible F2/Enter generator/modulator editor
│       ├── tool_dialog.*        # Dynamic accessible wxDialog built from ToolParameter descriptors
│       ├── settings_dialog.*    # Audio/MIDI device, buffer size, QWERTY octave/key map settings
│       └── a11y_helpers.*       # NotifyWinEvent / Live announcement & wxAccessible base helpers
└── tests/
    ├── cpp/                     # CTest unit/integration suite (core IO, undo/redo, DSP, tools, synth_core)
    └── a11y_e2e/                # pytest + pywinauto UIA tests + NVDA Speech Viewer test script
```

**Structure Decision**: Replace the monolithic `polyphone/sources/` Qt editor structure with a clean 5-layer C++17 CMake architecture (`third_party` -> `synth_core` -> `core` -> `audio` -> `app` -> `ui`), isolating all platform UI inside `src/ui/` and keeping `src/core/` and `src/synth_core/` 100% headless and unit-testable.

## Staged Implementation Roadmap

1. **Phase 1 — Build Infrastructure & Repo Reorganization**:
   - Set up root `CMakeLists.txt`, `third_party/` (`RtAudio`, `RtMidi`, `sfArkLib`), static audio codecs (`zlib`, `ogg`, `vorbis`, `flac`, `libsndfile`) in `C:\deps`, and move `synth_core` cleanly into `src/synth_core/` with passing CTest smoke build.
   - Remove Polyphone Qt UI directories (`mainwindow`, `dialogs`, `clavier`, `directory`, `extensions`, `repository`, `mcp`, `midi_player`, `player`, `web_player`, `editor` Qt widgets) once `core` & `tools` extraction is complete.
2. **Phase 2 — Qt-Free `src/core/` & `src/audio/` Migration (TDD)**:
   - Write C++ unit tests first for SF2/SF3 load, save round-trip, Undo/Redo, sample edit, and `SoundAnalyzer`.
   - Port `core/types/`, `core/model/`, `core/sample/`, `core/input/`, `core/output/`, `ActionManager`, `SoundfontManager`, and `audio/` (`SoundEngine`, `AudioDevice`, `MidiDevice`) from Qt to C++17 STL (`std::string`, `std::vector`, `std::map`, `std::filesystem`, `std::thread`, `std::mutex`, observer callbacks).
3. **Phase 3 — Accessible wxWidgets Shell, Tree & Audition (MVP — US1 & US2)**:
   - Implement `MainFrame` (`wxMenuBar`, `wxAcceleratorTable`, `wxNotebook`, `wxStatusBar`, `F6` pane cycle), `SoundfontTreeCtrl` (`wxTreeCtrl` with descriptive node strings & deletion focus restoration), and live QWERTY/MIDI audio audition + Panic shortcut.
   - Verify with `pywinauto` UIA tests + NVDA.
4. **Phase 4 — Sample Editor, Generator Table & Modulators (US3 & US4)**:
   - Implement `SampleEditorPanel` (labeled numeric controls, analysis readout, loop nudge/audition, Trim/Auto-Loop/Normalize) and `GeneratorTablePanel` (`wxListCtrl` Report mode + `F2`/`Enter` accessible editor + Modulator CRUD).
   - Verify all controls have UIA `Name`, keyboard traversal, and clean NVDA announcements.
5. **Phase 5 — Batch Tools, Export & Full Verification (US5)**:
   - Port Polyphone batch tools logic to `src/core/tools/` + dynamic accessible `ToolDialog`, add `.sf3`/`.sfz`/`.dls`/`.wav` export dialogs, run full C++ test suite + `pywinauto` UIA E2E + NVDA Speech Viewer audit + `code-reviewer`, and log work in `GEMINI.md`.

## Complexity Tracking

| Violation | Why Needed | Simpler Alternative Rejected Because |
|---|---|---|
| Migrating 43 Qt-coupled files in `core/` to C++17 STL | User explicitly requested removing Qt due to disk space and lightweight requirements | Keeping `QtCore`/`QtGui` requires 1.5–3 GB Qt SDK and conflicts with zero-Qt goal |
| Custom `wxListCtrl` + `F2`/`Enter` editor instead of `wxGrid` | `wxGrid` is custom-drawn on Windows and breaks NVDA header/cell reading | Using `wxGrid` fails Blind-First NVDA Accessibility Principle I |
