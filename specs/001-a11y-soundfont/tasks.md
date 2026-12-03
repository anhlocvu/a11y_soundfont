# Tasks: a11y soundfont

**Input**: Design documents from `/specs/001-a11y-soundfont/`
**Prerequisites**: [plan.md](file:///C:/Users/LCBoy/Desktop/data/github%20repository/a11y_soundfont/specs/001-a11y-soundfont/plan.md), [spec.md](file:///C:/Users/LCBoy/Desktop/data/github%20repository/a11y_soundfont/specs/001-a11y-soundfont/spec.md), [research.md](file:///C:/Users/LCBoy/Desktop/data/github%20repository/a11y_soundfont/specs/001-a11y-soundfont/research.md), [data-model.md](file:///C:/Users/LCBoy/Desktop/data/github%20repository/a11y_soundfont/specs/001-a11y-soundfont/data-model.md)

**Tests**: TDD is mandatory per Constitution Principle IV (C++ unit/integration tests written first, plus automated `pywinauto` UIA E2E tests and NVDA Speech Viewer checks).

## Format: `[ID] [P?] [Story] Description`

## Phase 1: Setup & Repository Reorganization

**Purpose**: Reorganize Polyphone source tree, strip Qt UI, set up root CMake + codec dependencies (`D:\deps`) + wxWidgets (`D:\wxWidgets`).

- [ ] T001 Verify `C:\wxWidgets` (wxWidgets 3.2.9 with `wxUSE_ACCESSIBILITY=ON`) and build static audio codecs (`zlib`, `libogg`, `libvorbis`, `FLAC`, `libsndfile`) into `C:\deps` (or build-cached)
- [ ] T002 Create root `CMakeLists.txt` and `CMakePresets.json` targeting C++17, `C:\wxWidgets`, `C:\deps`, and CTest
- [ ] T003 [P] Move `polyphone/sources/lib/_option_rtaudio`, `_option_rtmidi`, `_option_sfarklib` into `third_party/`
- [ ] T004 [P] Copy `polyphone/sources/synth_core` into `src/synth_core/` and verify standalone `polyphone_synth_core` CMake build & stress test in `tests/cpp/`
- [ ] T005 Remove Polyphone Qt GUI directories (`mainwindow`, `dialogs`, `clavier`, `directory`, `extensions`, `repository`, `mcp`, `midi_player`, `player`, `web_player`, `editor` Qt widgets, `.ui`, `.qrc`) after extracting `core` and pure tool logic

---

## Phase 2: Foundational (Qt-Free `src/core/` & `src/audio/` Migration)

**Purpose**: Replace all Qt dependencies in `core` and `sound_engine` with pure C++17 STL before UI development begins.

**⚠️ CRITICAL**: No UI user story implementation can begin until `src/core/` and `src/audio/` compile and pass unit tests with zero Qt.

### Tests for Foundational Core ⚠️

- [ ] T006 [P] Write C++ unit tests for `EltID`, `IdList`, `Attribute`, `BinaryReader`/`BinaryWriter`, and `Utils` in `tests/cpp/test_core_types.cpp`
- [ ] T007 [P] Write C++ integration tests for SF2/SF3 load, edit, Undo/Redo (`ActionManager`), and save round-trip in `tests/cpp/test_sf2_roundtrip.cpp`
- [ ] T008 [P] Write C++ unit tests for `SampleUtils`, `SampleWriterWav`, and `SoundAnalyzer` in `tests/cpp/test_sample_dsp.cpp`

### Implementation for Foundational Core & Audio

- [ ] T009 Migrate `src/core/types/` (`basetypes.h`, `eltid.*`, `idlist.*`, `attribute.*`, `serializabletypes.*`, `indexedelementlist.h`) from `QtCore`/`QDataStream` to C++17 STL + `BinaryIO`
- [ ] T010 Migrate `src/core/utils.*` and `src/core/coresettings.*` to C++17 STL (`std::string`, `std::filesystem`, UTF-8/natural collation, drop `openssl`/`QMimeData`)
- [ ] T011 Migrate `src/core/model/` (`soundfont.*`, `soundfonts.*`, `smpl.*`, `instprst.*`, `division.*`, `modulator.h`, `treeitem*`) and replace `QAbstractItemModel` (`TreeModel`) with `SoundfontTreeObserver`
- [ ] T012 Migrate `src/core/action*`, `src/core/duplicator.*`, `src/core/solomanager.*`, and `src/core/soundfontmanager.*` from `QObject`/`QRecursiveMutex` to `std::recursive_mutex` + typed callbacks
- [ ] T013 [P] Migrate `src/core/sample/` (`sound.*`, `samplereader*`, `samplewriterwav.*`, `sampleutils.*`, `sampletrimming.*`, `soundanalyzer.*` dropping `QImage`/`QPainter`)
- [ ] T014 [P] Migrate `src/core/input/` (`sf`, `sfz`, `dls`, `sfark`, `grandorgue`) and `src/core/output/` (`sf`, `sfz`, `dls`, `csv`) replacing `QtConcurrent`/`QFutureWatcher` with `std::thread` task runner
- [ ] T015 Migrate `src/audio/` (`soundengine.*`, `offlinerenderer.*`, `synth.*`, `audiodevice.*`, `mididevice.*`, `midirecorder.*`, `recorder.*`) from `QThread`/`QMutex`/`QTimer` to C++17 threads + `RtAudio`/`RtMidi`
- [ ] T016 Implement `src/app/` (`confmanager.*` INI/JSON, `keynamemanager.*`, `soundfont_controller.*`)

**Checkpoint**: `src/core/`, `src/synth_core/`, and `src/audio/` build with zero Qt and all C++ unit/integration tests pass.

---

## Phase 3: User Story 1 & 2 — Accessible Workspace, Tree Navigation & Live Audition (Priority: P1) 🎯 MVP

**Goal**: Blind user can open/create/save SF2 files, navigate the SoundFont tree with NVDA, switch tabs, and audition notes live via QWERTY/MIDI.

**Independent Test**: Open `.sf2` via `Ctrl+O`, traverse Samples/Instruments/Presets/Zones with arrow keys, play notes via QWERTY & MIDI, press Panic, save `.sf2`; verify all controls with `pywinauto` UIA + NVDA.

### Tests for US1 & US2 ⚠️

- [ ] T017 [P] [US1] Add `pywinauto` UIA E2E test verifying `MainFrame`, `wxMenuBar`, `wxNotebook`, `wxTreeCtrl` labels, `F6` pane cycling, and deletion focus return in `tests/a11y_e2e/test_navigation.py`
- [ ] T018 [P] [US2] Add C++ audio audition integration test (`SoundfontController` + `SynthCore` note-on/note-off/panic) in `tests/cpp/test_audition.cpp`

### Implementation for US1 & US2

- [ ] T019 [P] [US1] Implement `src/ui/a11y_helpers.h/.cpp` (`wxAccessible` helpers, `NotifyWinEvent` live announcer, `wxStaticText`-before-control sizer builder, High Contrast color helper)
- [ ] T020 [US1] Implement `src/ui/main_frame.h/.cpp` (`wxMenuBar`, `wxAcceleratorTable`, `wxNotebook` tabs, `wxStatusBar`, File Open/New/Save/SaveAs/Close, `F6` pane cycling)
- [ ] T021 [US1] Implement `src/ui/soundfont_tree.h/.cpp` (`wxTreeCtrl` bound to `SoundfontTreeObserver`, NVDA-descriptive item labels, search filter with `wxStaticText`, neighbor focus restoration on delete)
- [ ] T022 [US2] Implement QWERTY audition bar & global octave/velocity/panic shortcuts in `src/ui/audition_bar.h/.cpp` and `src/app/qwerty_mapper.h/.cpp`
- [ ] T023 [US2] Implement `src/ui/settings_dialog.h/.cpp` (accessible Audio/MIDI device selectors, buffer size, QWERTY key mapping)

**Checkpoint**: MVP usable end-to-end with NVDA for browsing, auditioning, and saving SoundFonts.

---

## Phase 4: User Story 3 & 4 — Accessible Sample Editor, Generator Table & Modulators (Priority: P2)

**Goal**: Full keyboard + NVDA editing of sample loop points, root key, acoustic analysis readouts, instrument/preset zones, ~50 generators, and modulators.

**Independent Test**: Import `.wav`, edit Root Key / Loop Start / Loop End, audition loop seam, bind sample to instrument, edit Key Range & ADSR in `wxListCtrl` via `F2`/`Enter`, verify UIA & NVDA announcements.

### Tests for US3 & US4 ⚠️

- [ ] T024 [P] [US3] Add `pywinauto` UIA test for Sample Editor labeled inputs, non-visual analysis fields, and focus order in `tests/a11y_e2e/test_sample_editor.py`
- [ ] T025 [P] [US4] Add `pywinauto` UIA test for `wxListCtrl` generator table row navigation, `F2`/`Enter` parameter dialog edit, and focus restoration in `tests/a11y_e2e/test_generator_table.py`

### Implementation for US3 & US4

- [ ] T026 [US3] Implement `src/ui/sample_editor.h/.cpp` (labeled numeric/spin inputs for Root Key, Fine Tune, Loop Start/End, Sample Type, acoustic analysis readout via `SoundAnalyzer`, keyboard nudge & loop-seam audition)
- [ ] T027 [US4] Implement `src/ui/generator_table.h/.cpp` (`wxListCtrl` Report mode for Global + Zone columns, `Enter`/`F2` accessible parameter editor dialog with unit/range validation and focus return)
- [ ] T028 [US4] Implement `src/ui/modulator_editor.h/.cpp` (accessible modulator list + add/edit/delete dialog with neighbor focus selection)
- [ ] T029 [US4] Add accessible keyboard workflows for binding Samples->Instrument and Instruments->Preset (menu/shortcut + selection dialog)

**Checkpoint**: Complete accessible SoundFont creation & editing workflow works without mouse.

---

## Phase 5: User Story 5 & Polish — Batch Tools, Export & Verification (Priority: P3)

**Goal**: Port Polyphone batch tools, Undo/Redo announcements, multi-format export, and complete QA gates.

- [ ] T030 Extract pure C++ batch tool logic (`AutoLoop`, `Trim`, `ChangeVolume`, `AutoDistribution`, `CleanUnused`, `CleanDuplicates`, `MissingSamples`, `Transpose`, `Release`, `Chords`, etc.) into `src/core/tools/` with `ToolParameter` descriptors
- [ ] T031 Implement `src/ui/tool_dialog.h/.cpp` (dynamically builds accessible `wxDialog` with `wxStaticText` labels from `ToolParameter`, progress & NVDA completion announcement)
- [ ] T032 Wire `Ctrl+Z` / `Ctrl+Y` Undo/Redo with NVDA speech/status feedback and accessible `.sf2`/`.sf3`/`.sfz`/`.dls`/`.wav` export dialogs
- [ ] T033 Create NVDA Speech Viewer test checklist in `tests/a11y_e2e/nvda_checklist.md` and run full CTest + `pywinauto` UIA suite
- [ ] T034 Run `code-reviewer` and `desktop-a11y-specialist` reviews, fix any CRITICAL/HIGH findings, and log final results in `GEMINI.md`

---

## Dependencies & Execution Order

- **Phase 1** (wxWidgets + deps + repo structure) -> blocks **Phase 2**
- **Phase 2** (Qt-free `core` + `audio` + C++ tests) -> blocks **Phase 3**
- **Phase 3** (MVP Shell, Tree, Audition) -> blocks **Phase 4** and **Phase 5**
- **Phase 4** (Sample Editor & Generator Table) and **Phase 5** (Batch Tools & Export) can proceed incrementally after Phase 3.
