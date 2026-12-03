# Implementation Plan: Instrument Stereo Zone Grouping & Paired Parameter Editing

**Branch**: `004-instrument-stereo-zone-groups` | **Date**: 2026-12-03 | **Spec**: [specs/004-instrument-stereo-zone-groups/spec.md](spec.md)

**Input**: Feature specification from [specs/004-instrument-stereo-zone-groups/spec.md](spec.md)

## Summary

1. **Core Pure C++17 Stereo Pairing & Paired Zone Editing Helpers (`src/core/soundfontbinder.{h,cpp}`)**:
   - Extract/promote mutual stereo sample pair resolution (`resolveMutualStereoSamplePair`) so `core` and `ui` share one deterministic source of truth without duplicating logic.
   - Add `pairInstrumentZones(Soundfont * sf, int instIdx)` (matching L and R `elementInstSmpl` zones referencing a mutually linked stereo sample pair, prioritizing matching `keyRange` and `velRange`, then range overlap/partial match, then position order).
   - Add `setZonePairGenerator(...)` and `resetZonePairGenerator(...)` helpers for single-undo paired generator edits/resets while keeping channel-specific `Pan` untouched unless explicitly edited.
2. **Collapsible Stereo Zone Groups in `SoundfontTreePanel` (`src/ui/soundfont_tree.{h,cpp}`)**:
   - Group paired L/R zones inside each Instrument under a collapsible parent node (`<BaseName> (Stereo Zone, Keys ..., Vel ...)`) with base name first for keyboard type-ahead, expandable via `Right Arrow` into Left and Right child zone items.
   - Namespace stereo group keys distinctly (`stereo:smpl:...` vs `stereo:zone:...`) so sample groups and zone groups never collide in `_itemMap`, `_markedKeys`, or `_expandedKeys`.
   - Update `selectedIds()`, `findItemById()`, `findSurvivingNeighbor()`, `onElementBeingAdded()`, `onElementUpdated()`, and `Filter Tree` matching to handle both stereo sample groups and stereo zone groups uniformly.
3. **Paired Generator & Modulator Editing (`src/ui/generator_table.{h,cpp}`, `src/ui/soundfont_panel.cpp`)**:
   - Update `GeneratorTablePanel::loadElement(id, partnerId)` to accept an optional paired zone `EltID`, display clear paired header (`Editing Instrument: <Name> (Stereo Zone: <BaseName>, Zones #L & #R)`), show `Mixed (<L> / <R>)` when L and R differ (e.g., `Pan`: `-50.000 / 50.000`), and apply generator edits (`Enter`/`F2`), generator resets (`Del`), and modulator add/edit/remove atomically to both L and R in a single undoable step.
   - Add `onZoneChanged` callback from `GeneratorTablePanel` to `SoundfontTreePanel::refreshSamplePresentation` (or `refreshElementPresentation`) so updated `Keys`/`Vel` descriptions refresh immediately in the tree.
   - Update `SoundfontPanel::bindSelectedSampleToInstrument()` to select the created Stereo Zone Group node (`preferStereoGroup = true`), and extend `SoundfontPanel::duplicateSelectedElement()` to support duplicating single zones and Stereo Zone Groups (`Ctrl+D`) in one undo step.

## Technical Context

**Language/Version**: C++17 (`CMAKE_CXX_EXTENSIONS OFF`), CMake >= 3.20  
**Primary Dependencies**: wxWidgets 3.2.9 (`wxMSW`, `wxUSE_ACCESSIBILITY=ON`), pure C++17 `synth_core` & `core`, `doctest` (C++ tests), `pywinauto` + `pytest` (Windows UIA E2E)  
**Storage**: SoundFont files (`.sf2`, `.sf3`, `.sfz`, `.dls`) and INI config  
**Testing**: `ctest --preset win64-release --output-on-failure`, `build\tests\cpp\Release\a11y_sf_tests.exe`, `python -m pytest tests\a11y_e2e\test_ui_accessibility.py -v`  
**Target Platform**: Windows 10/11 x64 with NVDA / UIA  
**Project Type**: Native desktop application (`src/synth_core/`, `src/core/`, `src/audio/`, `src/ui/`, `tests/`)  
**Constraints**: Zero Qt dependencies; unidirectional dependencies `synth_core -> core -> audio_io -> ui`; all interactive controls expose UIA accessible names; element names at start of tree node labels for type-ahead; all UI strings in English; GPL-3.0 headers preserved.

## Constitution Check

* **I. Blind-First & NVDA-Native Accessibility**: PASS. Preserves native `wxTreeCtrl` and `wxListCtrl` navigation, places base name first on stereo zone group nodes, expands via `Right Arrow` to Left/Right children, announces paired generator updates and `Mixed` states clearly via UIA and polite live region.
* **II. Decoupled Qt-Free Core & Audio Synthesis**: PASS. Zone pairing and paired generator update helpers live in pure C++17 `src/core/soundfontbinder.{h,cpp}` with zero Qt or wxWidgets dependencies.
* **III. Lightweight Native Desktop Footprint**: PASS. Zero new libraries or DLLs.
* **IV. Test-First & Automated Accessibility Verification**: PASS. Red-Green-Refactor C++ unit/integration tests in `tests/cpp/test_batch_binding.cpp` and Windows UIA E2E test in `tests/a11y_e2e/test_ui_accessibility.py`.
* **V. Modularity, License Integrity & Project Logging**: PASS. Strict `synth_core -> core -> audio -> ui` layering; GPL-3.0 headers preserved; `GEMINI.md` updated on completion.

## Project Structure

### Documentation (this feature)

```text
specs/004-instrument-stereo-zone-groups/
├── spec.md
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── tasks.md
└── checklists/
    └── requirements.md
```

### Source Code Changes

```text
src/core/
├── soundfontbinder.h        # Stereo zone pairing structs/helpers & paired generator set/reset helpers
└── soundfontbinder.cpp      # Mutual stereo sample pair resolution, deterministic L/R zone pairing, paired edit/reset

src/ui/
├── soundfont_tree.h         # Stereo sample/zone group keys, _groupMapByMemberKey, helper generalization
├── soundfont_tree.cpp       # Reuse SoundfontBinder pairing; render collapsible Stereo Zone nodes; live update & Filter Tree
├── generator_table.h        # Optional _partnerZoneId, _hasPartnerZone, onElementEdited callback
├── generator_table.cpp      # Paired L+R generator/modulator display ("Mixed (...)"), atomic edit/reset/mod sync
└── soundfont_panel.cpp      # Pass partnerZoneId to GeneratorTablePanel, refresh tree on zone edit, stereo zone duplicate & bind focus

tests/
├── cpp/test_batch_binding.cpp        # Unit tests for stereo zone pairing (single, multi-layer, partial/unpaired) & paired gen edit/reset + Undo
└── a11y_e2e/test_ui_accessibility.py # UIA E2E test: bind stereo sample -> Stereo Zone Group node -> edit velRange/keyRange once -> verify both L/R children & Pan preserved
```

**Structure Decision**: Centralize stereo sample/zone pair detection and paired generator mutation in `SoundfontBinder` (`src/core/`) so both tree presentation (`SoundfontTreePanel`) and parameter editing (`GeneratorTablePanel`) remain consistent and unit-testable in headless C++ tests without duplicating pairing rules.
