# Feature Specification: a11y soundfont (Accessible SoundFont Editor for NVDA)

**Feature Branch**: `001-a11y-soundfont`

**Created**: 2026-12-03

**Status**: Draft

**Input**: Build **a11y soundfont** in C++17 + CMake using **wxWidgets (wxMSW)** for a native, lightweight, NVDA-accessible desktop UI, reusing Polyphone's engine (`synth_core` + refactored Qt-free `core` and `sound_engine`), removing all Polyphone Qt UI code and Qt dependencies, and reorganizing the repository cleanly.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Accessible Workspace, File Management & SoundFont Tree Navigation (Priority: P1)

A blind music producer launches **a11y soundfont** with NVDA running, creates a new SoundFont or opens an existing `.sf2`/`.sf3`/`.sfz`/`.dls` file via standard File menu (`Ctrl+N`, `Ctrl+O`, `Ctrl+S`, `Ctrl+Shift+S`), and navigates the hierarchical SoundFont structure (SoundFont Root -> Samples, Instruments, Presets, and their linked Zones) using standard tree keyboard navigation (`Up`/`Down`/`Left`/`Right`, `Home`/`End`, first-letter search, `F6` pane switching). Every tree node announces its role, element name, bank/preset numbers or root key, and zone count clearly in NVDA.

**Why this priority**: Without accessible file I/O and tree navigation, a screen reader user cannot inspect, organize, or even locate any sample, instrument, or preset in a SoundFont.

**Independent Test**: Launch the app with NVDA (or UIA test harness), open a multi-preset `.sf2` file via `Ctrl+O`, navigate between Samples, Instruments, Presets, and child Zones with arrow keys, switch between open SoundFont tabs (`Ctrl+Tab`), create a new SoundFont, and save it back to `.sf2`—all with zero mouse clicks and accurate NVDA announcements.

**Acceptance Scenarios**:

1. **Given** the application starts with NVDA active, **When** the user presses `Ctrl+O` and selects a valid `.sf2` file, **Then** a new tab opens, focus moves to the SoundFont tree, and NVDA announces the loaded SoundFont name and item counts.
2. **Given** focus is on the SoundFont tree, **When** the user expands `Samples`, `Instruments`, or `Presets` with `Right Arrow` and moves through items with `Down Arrow`, **Then** NVDA announces each item's name, category, and key metadata (e.g., preset bank:program, sample rate/root key, or zone key/velocity range).
3. **Given** multiple SoundFont files are open in tabs, **When** the user presses `Ctrl+Tab` or `Ctrl+Shift+Tab`, **Then** focus switches to the next/previous SoundFont tab and updates the active tree and audio synth context.

---

### User Story 2 - Live Keyboard & MIDI Auditioning (Priority: P1)

While browsing or editing any Sample, Instrument, or Preset in the tree, the user can immediately hear how it sounds by playing notes on the computer QWERTY keyboard (with octave shift shortcuts like `Ctrl+1..8` or `Z/X`) or an external MIDI controller, plus stop stuck notes (`Panic` / `Esc` or shortcut), without opening a separate mouse-only piano widget.

**Why this priority**: For a blind sound designer, immediate auditory feedback is the primary way to judge pitch, loop smoothness, timbre, key splits, and velocity layers.

**Independent Test**: Select a Sample, Instrument, and Preset in the tree, trigger notes via keyboard shortcuts and MIDI input, change octave, adjust volume/reverb/chorus via labeled controls, and verify low-latency audio output via `synth_core` + `RtAudio`/`RtMidi` with zero UI freeze.

**Acceptance Scenarios**:

1. **Given** an Instrument or Sample is selected in the tree, **When** the user enables keyboard audition mode (or holds mapped piano keys), **Then** `synth_core` plays the exact selected element in real time with accurate pitch, loop, and envelope.
2. **Given** the user adjusts QWERTY octave or velocity via shortcut, **When** the value changes, **Then** NVDA announces the new octave/velocity range via status/live announcement and subsequent notes use the updated values.
3. **Given** a note is sustaining or looping, **When** the user triggers MIDI Panic, **Then** all active voices stop immediately and NVDA announces "All notes off".

---

### User Story 3 - Accessible Sample Import, Loop/Root-Key Editing & Non-Visual Audio Readout (Priority: P2)

A blind user imports WAV/FLAC/OGG/MP3 audio files into a SoundFont (`Ctrl+I` or Menu -> Sample -> Import), inspects sample properties (sample rate, bit depth, duration, peak dBFS, detected pitch/cents, mono/stereo link) in labeled read-only fields, edits **Root Key**, **Pitch Correction (cents)**, **Sample Type**, **Loop Start**, and **Loop End** using accessible text/spin inputs and keyboard nudge shortcuts (e.g., `+/-` samples or zero-crossing jumps), and runs **Trim**, **Normalize**, or **Auto-Loop** with instant audio auditioning of the loop seam.

**Why this priority**: Creating custom SoundFonts starts with preparing raw audio samples. Visual waveform editors in Polyphone are completely unusable with NVDA; replacing them with labeled numeric controls, non-visual acoustic analysis readouts, and instant loop auditioning solves the core accessibility barrier.

**Independent Test**: Import a `.wav` file, inspect detected pitch and peak via NVDA, set Root Key and Loop Start/End by keyboard, run Trim and Auto-Loop, audition the looped sample, and export/save to `.sf2` verifying sample metadata and loop points persist accurately.

**Acceptance Scenarios**:

1. **Given** the user selects `Import Samples...`, **When** one or more `.wav`/`.flac`/`.ogg`/`.mp3` files are chosen, **Then** samples are added to the SoundFont tree (splitting stereo into linked L/R samples per SF2 spec), focus lands on the first imported sample, and NVDA announces the import summary.
2. **Given** a sample is selected in the Sample Editor pane, **When** the user tabs through controls, **Then** every field (Name, Sample Rate, Length, Duration, Root Key, Fine Tune, Loop Start, Loop End, Link) has a `wxStaticText` label immediately preceding it so NVDA reads label + value + unit cleanly.
3. **Given** the user edits Loop Start or Loop End or triggers "Audition Loop Seam", **When** playback runs, **Then** the user hears the audio around the loop transition immediately without needing to read a visual waveform.

---

### User Story 4 - Accessible Instrument & Preset Mapping and Parameter Table (Priority: P2)

A blind user creates an Instrument (`Ctrl+Shift+I`) or Preset (`Ctrl+Shift+P`), binds Samples into an Instrument or Instruments into a Preset, and navigates/edits all SF2 Generator parameters (Key Range, Velocity Range, Attenuation, Pan, Coarse/Fine Tune, Volume & Modulation ADSR Envelopes, Low-Pass Filter Cutoff/Resonance, Chorus/Reverb Send, Sample Mode) and Modulators in an accessible tabular view (`wxListCtrl` Report mode) with Global and per-Zone columns. Pressing `Enter` or `F2` opens an accessible parameter editor or inline control with unit hints and validation, returning focus to the exact row/cell afterward.

**Why this priority**: Mapping zones and shaping envelopes/filters is the heart of SoundFont authoring, and Polyphone's custom Qt table/graphical range widgets are notoriously hard for screen readers.

**Independent Test**: Create an Instrument, bind 2 samples, set distinct Key Ranges (`0-59`, `60-127`) and ADSR attack/release values via keyboard in the parameter table, bind the Instrument to a Preset, save as `.sf2`, and verify with `synth_core` and UIA inspection that all generators are saved and announced properly.

**Acceptance Scenarios**:

1. **Given** an Instrument or Preset is selected, **When** focus moves to the Generator Parameter list (`wxListCtrl` Report mode), **Then** NVDA announces the parameter name, global value, and selected zone value(s) row by row.
2. **Given** a parameter row (e.g., `Key range` or `Vol env attack (s)`) is focused, **When** the user presses `Enter` or `F2`, **Then** an accessible input dialog/editor opens with clear label, current value, valid range hint, and upon `Enter` saves via `SoundfontManager` (with Undo support) and restores focus to that same parameter row.
3. **Given** the user edits modulators for a zone or SoundFont default modulators, **When** adding/editing/deleting a modulator, **Then** NVDA reads source, destination, amount, and transform cleanly and updates focus to the neighboring item on deletion.

---

### User Story 5 - Polyphone Core Batch Tools, Undo/Redo & Multi-Format Export (Priority: P3)

A user runs Polyphone's automated SoundFont tools (e.g., Auto-distribution across keyboard, Clean unused elements, Clean duplicate samples, Change volume/attenuation, Transpose, Release envelope, Global settings, Missing sample synthesis) through accessible keyboard-navigable tool dialogs with live progress and completion announcements, uses unlimited `Ctrl+Z` / `Ctrl+Y` Undo/Redo, and exports SoundFonts to `.sf2`, `.sf3` (Ogg Vorbis compressed), `.sfz`, `.dls`, or `.wav` samples.

**Why this priority**: Polyphone's 30+ batch tools save hours of repetitive mapping work; making them accessible gives blind producers full parity with sighted Polyphone users.

**Independent Test**: Trigger Clean Unused Elements, Auto-Distribution, and Export to `.sf3`/`.wav`, undo/redo an edit via `Ctrl+Z`/`Ctrl+Y`, and verify Undo/Redo state, output files, and NVDA completion notifications.

**Acceptance Scenarios**:

1. **Given** an Instrument has multiple samples with root keys set, **When** the user invokes `Tools -> Auto-distribution`, **Then** key ranges are computed across the keyboard, Undo history records the batch action, and NVDA announces completion.
2. **Given** edits were made, **When** the user presses `Ctrl+Z` or `Ctrl+Y`, **Then** the tree and parameter values update deterministically and NVDA announces what was undone/redone.
3. **Given** a user exports to `.sf3` or `.sfz`, **When** export finishes, **Then** valid output files are created on disk and NVDA announces success or a clear accessible error message.

---

### Edge Cases

- **Corrupted or unsupported SoundFont/audio files**: Parser returns structured error message shown in an accessible modal dialog and spoken/read clearly; no silent failure or crash.
- **SF2 format limits exceeded**: Saving an `.sf2` with >65,535 generators/modulators or overly long names (>20 chars for SF2 sample/inst/prst names) warns the user clearly before truncating or failing.
- **Deleting tree items or zones**: Focus MUST move deterministically to the next (or previous, or parent if empty) sibling in `wxTreeCtrl`/`wxListCtrl` so NVDA never loses focus to an unnamed background pane.
- **Audio/MIDI device unavailable or unplugged**: Application continues working in silent/edit mode without crashing, informs the user via accessible status bar/settings dialog, and recovers when devices reconnect.
- **High Contrast & System Font Scaling**: Application uses `wxSystemSettings::GetColour()` and sizer-based layouts so text/controls remain legible at 125%–200% DPI and Windows High Contrast themes.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: System MUST reorganize the repository cleanly into a standalone C++17 + CMake project (`a11y_soundfont`), separating `synth_core`, Qt-free `core`, `audio_io` (RtAudio/RtMidi + sound engine), and `ui` (wxWidgets), while removing Polyphone's Qt UI code (`mainwindow`, `dialogs`, `editor` Qt widgets, `clavier`, `repository`, `.ui`, `.qrc`).
- **FR-002**: System MUST migrate all retained `core` and `sound_engine` modules from Qt (`QtCore`, `QtGui`, `QtConcurrent`) to pure C++17 STL (`std::string`, `std::vector`, `std::map`, `std::filesystem`, `std::thread`, `std::mutex`, lightweight observer/callback interfaces) with zero Qt build or runtime dependencies.
- **FR-003**: System MUST provide full `.sf2` (2.01 / 2.04, 16-bit & 24-bit), `.sf3` (Vorbis), `.sfz`, `.dls`, `.sfArk` (read), and `.wav`/`.flac`/`.ogg`/`.mp3` sample import/export capabilities backed by Polyphone's `core`.
- **FR-004**: System MUST implement the desktop GUI in **wxWidgets (wxMSW)** compiled with `wxUSE_ACCESSIBILITY=1`, using native Win32 controls (`wxTreeCtrl`, `wxListCtrl` Report mode, `wxNotebook`, `wxMenuBar`, `wxAcceleratorTable`, `wxStatusBar`).
- **FR-005**: Every interactive input control MUST be preceded in its sizer by an explicit `wxStaticText` label (never relying solely on `SetName()`), maintain logical Tab order, and restore focus accurately after closing dialogs or deleting items.
- **FR-006**: System MUST provide complete keyboard-only navigation (`F6` pane switching, `Ctrl+Tab` document tabs, `Enter`/`F2` parameter editing, global accelerators for New/Open/Save/Import/Undo/Redo/Tools/Audition/Panic).
- **FR-007**: System MUST provide live audio auditioning via `synth_core` + `RtAudio` and MIDI input via `RtMidi`, including a keyboard-accessible QWERTY audition mode and note/octave/velocity controls.
- **FR-008**: System MUST expose non-visual sample analysis readouts (detected fundamental pitch/root key, fine-tune cents, peak/RMS dBFS, duration, loop correlation) in accessible read-only fields and status announcements.
- **FR-009**: System MUST expose SF2 generator editing via an accessible `wxListCtrl` + keyboard editor workflow rather than custom-drawn `wxGrid`, announcing parameter name, unit, global value, and zone value.
- **FR-010**: System MUST implement custom `wxAccessible` providers and/or live status announcements (`NotifyWinEvent` / status bar updates) where native controls need richer NVDA context.
- **FR-011**: System MUST include automated C++ unit/integration tests for `core` and `synth_core` plus automated Windows UIA E2E tests (`pywinauto` + `pytest`).
- **FR-012**: All user-facing UI text (menus, control labels, dialogs, status announcements, NVDA accessible names, and error messages) MUST be written in clear, idiomatic **English**.

### Key Entities

- **SoundfontDocument**: Represents an open SoundFont bank (`SF2`/`SF3`/imported `SFZ`/`DLS`), holding metadata (`INAM`, `ISNG`, `IENG`, `ICOP`, `ICMT`, `IFIL`), dirty/saved state, Undo/Redo history, and element collections.
- **Sample (`Smpl` / `Sound`)**: Audio waveform resource with sample rate, bit depth (16/24-bit), channel link (mono/left/right), loop start/end points, root key, and pitch correction.
- **Instrument (`Inst`) & Instrument Zone (`InstSmpl`)**: Maps one or more Samples across key/velocity ranges with up to ~50 SF2 generator attributes and modulators, plus an optional global zone.
- **Preset (`Prst`) & Preset Zone (`PrstInst`)**: Maps Bank/Program numbers and Instruments across key/velocity ranges with relative generator offsets and modulators.
- **Modulator (`ModulatorData`)**: Real-time MIDI/internal modulation routing (source, amount, destination, secondary source, transform).
- **AudioMidiSession**: Manages `SynthCore` synthesis engine, `RtAudio` output stream, `RtMidi` input device, and QWERTY audition state.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 100% of core SoundFont authoring workflows (open/create, import WAV, edit sample loop/root key, create instrument & preset, map zones & generators, audition audio, save `.sf2`) can be completed using keyboard + NVDA alone with zero mouse input.
- **SC-002**: Automated UIA test suite (`pywinauto`) passes 100% of checks for window hierarchy, `Name` non-emptiness on all interactive controls, logical Tab traversal, and dialog focus return.
- **SC-003**: Zero Qt libraries (`Qt5*.dll`, `Qt6*.dll`) or Qt headers are present in the final build or repository dependencies.
- **SC-004**: C++ unit/integration test suite verifies lossless SF2 round-trip (load -> edit -> undo/redo -> save -> reload) and `synth_core` rendering with >= 80% coverage on newly written adapter/UI-bridge logic.
- **SC-005**: Final Release Windows build (`a11y_soundfont.exe` + runtime codecs) maintains a lightweight footprint (significantly smaller than Qt's ~40–80+ MB runtime DLL deployment) and low idle RAM (< 40 MB).

## Assumptions

- Primary target operating system is Windows 10/11 (x64) with NVDA as the primary screen reader (secondary validation via Windows Narrator / Accessibility Insights UIA).
- Polyphone's GPL-3.0 license applies to all derived `core` and `synth_core` code; original Polyphone copyright notices are preserved.
- Polyphone's online community SoundFont repository (`repository/`), MCP server (`mcp/`), and DAW plugin (`plugin/`) are excluded from v1 of `a11y soundfont` to keep the codebase focused, offline-capable, and dependency-light (no OpenSSL/QtNetwork required).
