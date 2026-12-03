# Tasks: Stereo Sample Grouping, Auto-Tune Pitch & Toggleable Audition

**Input**: Design documents from `specs/003-stereo-groups-autotune-toggle/`  
**Prerequisites**: `spec.md`, `plan.md`, `research.md`, `data-model.md`, `quickstart.md`

## Phase 1: Core & Synth Tests First (TDD Red)

- [x] T001 [P] Add `Synth::isAuditionPlaying()` lifecycle tests (idle, playing, immediate after `stop(true, true)`, natural unlooped finish) in `tests/cpp/test_audition.cpp`
- [x] T002 [P] Add `ToolAutoTune` unit tests (440 Hz, 445 Hz, stereo pair L/R synchronization, unpitched noise rejection) and `SampleUtils::deriveStereoBaseName` tests in `tests/cpp/test_tools.cpp`
- [x] T003 [P] Add stereo L/R batch binding pan (`-500`/`+500`) unit test in `tests/cpp/test_batch_binding.cpp`

## Phase 2: Core, Synth & Audio Implementation (TDD Green)

- [x] T004 [US3] Implement `SynthCore::hasActiveVoices(int channel)` (excluding finished/releasing/fading voices) in `src/synth_core/synthcore.{h,cpp}` and `Synth::isAuditionPlaying()` in `src/audio/synth.{h,cpp}`
- [x] T005 [US1] Extract `SampleUtils::deriveStereoBaseName()` in `src/core/sample/sampleutils.{h,cpp}` and reuse in `src/core/tools/sampletools.cpp`
- [x] T006 [US2] Implement and register `Tools::ToolAutoTune` (`id = "auto_tune"`) in `src/core/tools/sampletools.{h,cpp}`
- [x] T007 [US1] Set `-500` / `+500` pan for `leftSample` / `rightSample` zones in `src/core/soundfontbinder.cpp`
- [x] T008 Build and run `a11y_sf_tests.exe` to verify all Core/Synth unit tests pass

## Phase 3: Accessible UI — Tree Grouping, Sample Editor & Toggleable Audition

- [x] T009 [US1] Implement collapsible stereo group nodes in `src/ui/soundfont_tree.{h,cpp}` (mutual pair detection, base name first, Left/Right children, `Filter Tree` support, `Space`/`Ctrl+A`/`Shift+Arrow` marking, `selectedStereoPartner()`, `findSurvivingNeighbor`)
- [x] T010 [US1] [US2] [US3] Upgrade `src/ui/sample_editor.{h,cpp}`: paired stereo loading/editing (`applyEdits`, `nudgeLoopStart/End`, `runQuickTool`, stereo `SoundAnalyzer`), add `Auto-Tune &Pitch` button, and make `Audition Sample` / `Audition Loop Seam` toggleable with live labels and stereo playback
- [x] T011 [US1] [US3] Update `src/ui/soundfont_panel.cpp` to pass stereo pair selection to `SampleEditorPanel`, select the stereo group node after stereo import, duplicate stereo pairs together on `Ctrl+D`, and toggle/announce tree `Enter` audition cleanly
- [x] T012 [US3] Update `src/ui/audition_bar.{h,cpp}` and `src/ui/main_frame.{h,cpp}` so `F9` / `Play Reference Note` toggles playback on the active item (or switches when moving to a new item), synchronizes button labels on natural sample end (`setSampleFinishedCallback`) and `F12` Panic, and preserves safe shutdown

## Phase 4: Verification, Review & Logging

- [x] T013 Add UIA E2E test covering stereo sample import/group tree expansion/paired editing, `Auto-Tune Pitch`, and `F9` / `Audition` toggling in `tests/a11y_e2e/test_ui_accessibility.py`
- [x] T014 Build `win64-release`, run `ctest`, `a11y_sf_tests.exe`, and `pytest tests/a11y_e2e/test_ui_accessibility.py -v`
- [x] T015 Run code review (`code-reviewer`) and desktop accessibility review (`desktop-a11y-specialist`) and fix any issues found
- [x] T016 Update `tests/a11y_e2e/nvda_checklist.md`, `docs/` (if needed), and log session details in `GEMINI.md`
