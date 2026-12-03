# Implementation Plan: Tree Multi-Selection, Batch Authoring & Bilingual Guides

**Branch**: `002-tree-multiselect-and-docs` | **Date**: 2026-12-03 | **Spec**: [specs/002-tree-multiselect-and-docs/spec.md](spec.md)

**Input**: Feature specification from `specs/002-tree-multiselect-and-docs/spec.md`

## Summary

Add keyboard-first, NVDA-native multi-selection (`Space`, `Shift+Up/Down`, `Ctrl+A`, `Escape`) directly inside `SoundfontTreePanel`, back batch Sample-to-Instrument and Instrument-to-Preset binding with a pure C++17 `SoundfontBinder` helper (single Undo step) tested via `doctest` and `pywinauto` UIA E2E, wire batch `Tools` and `Delete Selected` to `selectedIds()`, and create accessible user documentation in `docs/` (`QUICKSTART.md`, `GUIDE_EN.md`, `GUIDE_VI.md`).

## Technical Context

**Language/Version**: C++17 (`CMAKE_CXX_EXTENSIONS OFF`), CMake >= 3.20
**Primary Dependencies**: wxWidgets 3.2.9 (`wxMSW`, `wxUSE_ACCESSIBILITY=ON`), Polyphone-derived pure C++17 `core` & `synth_core`, `doctest` (C++ tests), `pywinauto` + `pytest` (Windows UIA E2E)
**Storage**: SoundFont files (`.sf2`, `.sf3`, `.sfz`, `.dls`) and INI config
**Testing**: `ctest --preset win64-release`, `a11y_sf_tests.exe`, `python -m pytest tests/a11y_e2e/test_ui_accessibility.py -v`
**Target Platform**: Windows 10/11 x64 with NVDA / UIA
**Project Type**: Native desktop application (`src/core/`, `src/app/`, `src/audio/`, `src/ui/`, `docs/`)
**Constraints**: Zero Qt dependencies; all UI controls must expose UIA accessible names; element names must remain at the start of tree item labels for first-letter navigation; no code/UI decoupling violations (`core` must not include `wxWidgets`).

## Constitution Check

* **I. Blind-First & NVDA-Native Accessibility**: PASS. Keeps `wxTR_SINGLE` native focus/selection tracking so `Up`/`Down` and `F8`/`F9` auditioning work normally while `Space`/`Shift+Arrows`/`Ctrl+A`/`Escape` manage multi-marks with `, [Selected]` suffix (preserving first-letter navigation) and polite UIA live-region announcements.
* **II. Decoupled Qt-Free Core & Audio Synthesis**: PASS. Pure C++17 `SoundfontBinder` lives in `src/core/` with zero Qt or wxWidgets dependencies.
* **III. Lightweight Native Desktop Footprint**: PASS. No new external libraries or DLLs introduced.
* **IV. Test-First & Automated Accessibility Verification**: PASS. Red-Green-Refactor C++ tests (`test_tools.cpp` / `test_batch_binding.cpp`) and UIA E2E tests (`test_ui_accessibility.py`) written before implementation and verified after final edit.
* **V. Modularity, License Integrity & Project Logging**: PASS. `core` -> `ui` unidirectional dependency preserved; GPL-3.0 headers preserved; session log recorded in `GEMINI.md`.

## Project Structure

### Documentation (this feature)

```text
specs/002-tree-multiselect-and-docs/
├── spec.md
├── plan.md
└── tasks.md

docs/
├── QUICKSTART.md
├── GUIDE_EN.md
└── GUIDE_VI.md
```

### Source Code Changes

```text
src/core/
├── soundfontbinder.h    # Pure C++17 batch bind/delete helpers (single Undo transaction)
└── soundfontbinder.cpp

src/ui/
├── soundfont_tree.h     # Multi-mark state (_markedKeys), Space/Shift+Arrow/Ctrl+A/Esc, selectedIds()
├── soundfont_tree.cpp
└── soundfont_panel.cpp  # Batch bind, batch runToolById, batch deleteSelectedElement

tests/
├── cpp/test_batch_binding.cpp
└── a11y_e2e/test_ui_accessibility.py
```

**Structure Decision**: Extract pure C++17 batch binding logic into `src/core/soundfontbinder.{h,cpp}` so all binding/undo invariants are unit-tested without GUI dependencies, while `SoundfontTreePanel` and `SoundfontPanel` handle keyboard multi-marking, UIA announcements, and dialog orchestration.
