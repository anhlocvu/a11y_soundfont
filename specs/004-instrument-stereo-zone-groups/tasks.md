# Tasks: Instrument Stereo Zone Grouping & Paired Parameter Editing

**Input**: Design documents from `specs/004-instrument-stereo-zone-groups/`  
**Prerequisites**: `spec.md`, `plan.md`, `research.md`, `data-model.md`, `quickstart.md`

## Phase 1: Core Tests First (TDD Red)

- [x] T001 [P] Add unit tests in `tests/cpp/test_batch_binding.cpp` for `SoundfontBinder::resolveMutualStereoSamplePair`, `SoundfontBinder::pairInstrumentZones` (single L/R pair, multi-layer duplicate pairs with distinct vel/key ranges, single unpaired channel, mono zones), and `setZonePairGenerator` / `resetZonePairGenerator` (single Undo step & Pan preservation)

## Phase 2: Core Pure C++17 Implementation (TDD Green)

- [x] T002 [US1] Implement `resolveMutualStereoSamplePair`, `pairInstrumentZones`, `setZonePairGenerator`, and `resetZonePairGenerator` in `src/core/soundfontbinder.{h,cpp}` reusing `SampleUtils::deriveStereoBaseName`
- [x] T003 Build and run `a11y_sf_tests.exe` to verify all Core tests pass

## Phase 3: Accessible UI — Tree Grouping, Generator Table & Panel Integration

- [x] T004 [US1] [US3] Update `src/ui/soundfont_tree.{h,cpp}`: reuse `SoundfontBinder::resolveMutualStereoSamplePair` and `pairInstrumentZones`, namespace stereo keys (`stereo:smpl:...` and `stereo:zone:...`), render collapsible `Stereo Zone` parent + Left/Right children under Instruments, support `Filter Tree`, `Space`/`Shift+Arrow`/`Ctrl+A`, `selectedIds()`, `findItemById()`, `findSurvivingNeighbor()`, `onElementBeingAdded()`, and `onElementUpdated()`
- [x] T005 [US2] Update `src/ui/generator_table.{h,cpp}`: add optional `partnerId` to `loadElement()`, display `Mixed (L: ..., R: ...)` when L and R differ, apply generator edits/resets and modulator add/edit/remove to both L and R zones in 1 Undo step, and emit `onElementEdited` callback
- [x] T006 [US1] [US2] [US3] Update `src/ui/soundfont_panel.cpp` to pass `selectedStereoPartner()` to `GeneratorTablePanel::loadElement()`, wire `onElementEdited` to refresh tree labels, select newly created Stereo Zone Group on `bindSelectedSampleToInstrument()`, and support duplicating single zones and Stereo Zone Groups (`Ctrl+D`) in 1 Undo step

## Phase 4: Verification, Review & Logging

- [x] T007 Add Windows UIA E2E test in `tests/a11y_e2e/test_ui_accessibility.py` verifying stereo sample bind -> collapsible Stereo Zone Group node -> single edit of `Key range` / `Velocity range` updates both L/R children while keeping `Pan` `Mixed (L: -50.000, R: 50.000)` -> `Ctrl+D` / `Del` / `Ctrl+Z`
- [x] T008 Build `win64-release`, run `ctest --preset win64-release --output-on-failure`, `a11y_sf_tests.exe`, and `python -m pytest tests\a11y_e2e\test_ui_accessibility.py -v`
- [x] T009 Run `code-reviewer` and `desktop-a11y-specialist` reviews and fix any issues found
- [x] T010 Update `tests/a11y_e2e/nvda_checklist.md`, `docs/` if needed, and log session details in `GEMINI.md`
