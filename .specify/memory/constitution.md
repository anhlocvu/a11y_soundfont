<!-- Sync Impact Report: Initial constitution (0.0.0 -> 1.0.0); defined 5 core principles (Blind-First NVDA Accessibility, Qt-Free C++17 Core, Lightweight wxWidgets UI, Test-First + UIA/NVDA Verification, Modularity & GPL-3.0 Compliance) and Spec Kit + ECC governance. -->
# a11y soundfont Constitution

## Core Principles

### I. Blind-First & NVDA-Native Accessibility (NON-NEGOTIABLE)
Every workflow in **a11y soundfont** (browsing banks, editing samples and loop points, mapping key/velocity ranges, adjusting ~50+ SF2 generators and modulators, previewing notes via MIDI/QWERTY, and running batch tools) MUST be 100% operable by keyboard alone and verified with **NVDA** on Windows.
- Compile wxWidgets with `wxUSE_ACCESSIBILITY=ON` and use native Win32-backed controls (`wxTreeCtrl`, `wxListCtrl` in Report mode, `wxNotebook`, `wxMenuBar`, `wxAcceleratorTable`).
- Avoid custom-drawn grids (`wxGrid`, `wxDataViewCtrl`) that break NVDA cell/header announcements; pair `wxListCtrl` with accessible inline/dialog editors (`F2`/`Enter`) and keyboard nudging shortcuts.
- Always place a `wxStaticText` label immediately before each input control in sizers (never rely on `SetName()` alone) and implement `wxAccessible` overrides where custom controls or live status updates are needed.
- Enforce logical Tab order, modal focus trapping, focus return after closing dialogs, neighbor focus selection after deleting items, and system palette colors (`wxSystemSettings::GetColour()`) for High Contrast support.

### II. Decoupled Qt-Free Core & Audio Synthesis
The application MUST completely eliminate Qt (`QtCore`, `QtGui`, `QtWidgets`, `QtConcurrent`, `moc`/`uic`/`rcc`) from both source code and build dependencies.
- Reuse Polyphone's Qt-free `synth_core` (pure C++17) for real-time SoundFont synthesis (`.sf2`, `.sf3`, `.sfz`, `.dls`).
- Migrate Polyphone's `core` (`model`, `input`, `output`, `sample`, `types`, `actionmanager`, `duplicator`, `solomanager`) and `sound_engine` from Qt types (`QString`, `QList`, `QVector`, `QMap`, `QFile`, `QObject` signals, `QThread`/`QMutex`, `QtConcurrent`) to pure **C++17 standard library** (`std::string`, `std::vector`, `std::map`, `std::filesystem`, `std::thread`, `std::mutex`, lightweight callbacks/observers).
- Strip all Qt widget/UI files (`mainwindow`, `dialogs`, `editor` GUI widgets, `clavier` visual widgets, `repository` web UI, `.ui`, `.qrc`) so the codebase contains only clean engine/core modules and the new accessible UI.

### III. Lightweight Native Desktop Footprint (wxWidgets + CMake)
All builds MUST use **C++17 + CMake** targeting **wxWidgets (wxMSW)** without heavy runtime frameworks.
- Keep disk, binary, and RAM overhead minimal (targeting small static/native Windows builds on `C:\wxWidgets` rather than multi-GB frameworks).
- Bundle or link only essential audio/codec dependencies (`RtAudio`, `RtMidi`, `zlib`, `libogg`, `libvorbis`, `libFLAC`, `libsndfile`), omitting unused network/Qt/OpenSSL repository bloat by default.

### IV. Test-First & Automated Accessibility Verification (NON-NEGOTIABLE)
Follow a strict **Red-Green-Refactor** TDD cycle and multi-layer verification:
- Write unit and integration tests for `core` (SF2/SF3/WAV load, save, edit, undo/redo, sample trimming/looping, generator validation) and `synth_core` (rendering, threading) before refactoring or adding features.
- Include automated Windows **UI Automation (UIA)** end-to-end checks (`pywinauto` + `pytest`) verifying window/control existence, keyboard Tab order, `Name`/`ControlType`/`State`, and focus management.
- Document expected NVDA announcements and manually verify critical flows with NVDA Speech Viewer.

### V. Modularity, License Integrity & Project Logging
- Maintain strict unidirectional dependencies: `synth_core` -> `core` -> `audio_io` -> `ui` (no UI includes inside `core` or `synth_core`).
- Preserve Polyphone's **GPL-3.0** copyright headers and `LICENSE` compliance on all reused and adapted core source files.
- After completing any programming milestone, record a detailed session log in `GEMINI.md` at the repository root.

## Technical & Environment Constraints

- **Language & Build**: C++17 (`CMAKE_CXX_EXTENSIONS OFF`), CMake >= 3.20, Visual Studio 2022 (MSVC x64) / Ninja.
- **GUI Toolkit**: wxWidgets 3.2.9 (`wxMSW`, `wxUSE_ACCESSIBILITY=ON`), installed at `C:\wxWidgets`.
- **Audio & MIDI**: Polyphone's bundled `RtAudio` (WASAPI/DirectSound/ASIO) and `RtMidi`, plus `libsndfile`, `libvorbis`, `libogg`, `libFLAC`, `zlib`.
- **Target Platform & Language**: Windows 10/11 x64 primary (screen reader: NVDA; secondary: Narrator/JAWS via standard MSAA/UIA). All user-facing application strings (menus, labels, dialogs, NVDA announcements, status messages, error texts) MUST be in **English**.

## Development Workflow & Quality Gates

1. **Specify & Plan (Spec Kit)**: Author and approve `spec.md`, `plan.md`, and `tasks.md` in `specs/` before modifying or deleting project source code.
2. **TDD & Incremental Execution (ECC)**: Break work into small verified phases; write failing tests first, implement minimal clean C++17 code, verify green tests.
3. **Code & Accessibility Review**: Run code quality checks (`code-reviewer`), security/memory safety checks, and desktop accessibility checks (`desktop-a11y-specialist`, `desktop-a11y-testing-coach`).
4. **Build & E2E Gate**: All C++ tests and UIA E2E checks must pass before marking a milestone complete.

## Governance

This Constitution supersedes ad-hoc implementation choices. Amendments require updating this file with a semantic version bump (`MAJOR.MINOR.PATCH`) and recording rationale. Every implementation plan (`plan.md`) must include a Constitution Check verifying zero Qt leakage, strict module boundaries, and NVDA-first UI design.

**Version**: 1.0.0 | **Ratified**: 2026-12-03 | **Last Amended**: 2026-12-03
