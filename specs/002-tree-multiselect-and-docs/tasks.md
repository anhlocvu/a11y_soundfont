# Tasks: Tree Multi-Selection, Batch Authoring & Bilingual Guides

**Input**: Design documents from `specs/002-tree-multiselect-and-docs/`
**Prerequisites**: `spec.md`, `plan.md`

## Phase 1: TDD Red — Failing Tests First

- [x] T001 Write failing C++ unit/integration tests for `SoundfontBinder` (multi-sample bind to instrument, multi-instrument bind to preset, single-step Undo, invalid/mixed IDs) in `tests/cpp/test_batch_binding.cpp` and register in `tests/cpp/CMakeLists.txt`.
- [x] T002 Add UIA E2E test covering `Space` multi-mark, `Shift+Down`, `Ctrl+A`, `Escape`, and batch `Bind Sample to Instrument...` in `tests/a11y_e2e/test_ui_accessibility.py`.

## Phase 2: Core Batch Binder (Pure C++17)

- [x] T003 Implement `SoundfontBinder` in `src/core/soundfontbinder.h` and `src/core/soundfontbinder.cpp` and add to `CMakeLists.txt`.
- [x] T004 Verify `a11y_sf_tests` compiles and passes T001 tests (GREEN).

## Phase 3: Accessible Tree Multi-Selection & Panel Wiring

- [x] T005 Implement `_markedKeys`, `Space`, `Shift+Up/Down`, `Ctrl+A`, `Escape`, `, [Selected]` suffix, bold highlight, live announcements, and `selectedIds()` in `src/ui/soundfont_tree.h` and `src/ui/soundfont_tree.cpp`.
- [x] T006 Update `SoundfontPanel` (`selectedIds()`, `bindSelectedSampleToInstrument`, `bindSelectedInstrumentToPreset`, `runToolById`, `deleteSelectedElement`) in `src/ui/soundfont_panel.h` and `src/ui/soundfont_panel.cpp`.
- [x] T007 Update `MainFrame::onShowShortcutsHelp` (`F1` guide) in `src/ui/main_frame_menus.cpp` with `Space`, `Shift+Up/Down`, `Ctrl+A`, and `Esc` tree multi-selection shortcuts.

## Phase 4: Accessible User Documentation (`docs/`)

- [x] T008 [P] Create `docs/QUICKSTART.md` (accessible Quick Start guide linking EN & VI manuals).
- [x] T009 [P] Create `docs/GUIDE_EN.md` (complete English SoundFont creation manual).
- [x] T010 [P] Create `docs/GUIDE_VI.md` (complete Vietnamese SoundFont creation manual).

## Phase 5: Verification, Reviews & Logging

- [x] T011 Run `code-reviewer`, desktop accessibility check, and Markdown accessibility audit on `docs/`, and fix HIGH/MEDIUM findings.
- [x] T012 Finish linking `build/Release/a11y_soundfont.exe` and run `pytest tests/a11y_e2e/test_ui_accessibility.py -v` after closing running instance PID 13420.
- [x] T013 Update `GEMINI.md` with session log.
