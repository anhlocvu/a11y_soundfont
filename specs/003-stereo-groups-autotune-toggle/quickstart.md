# Quickstart Validation Guide: Stereo Groups, Auto-Tune & Toggleable Audition

**Feature**: `003-stereo-groups-autotune-toggle`

## Prerequisites

- Release build up to date:
  ```powershell
  cmake --build --preset win64-release --parallel
  ```
- Test binaries & Python UIA environment:
  - `.\build\tests\cpp\Release\a11y_sf_tests.exe`
  - `python -m pytest tests\a11y_e2e\test_ui_accessibility.py -v`

## Automated Verification Scenarios

1. **C++ Unit & Integration Tests** (`tests/cpp/test_tools.cpp`, `test_batch_binding.cpp`, `test_audition.cpp`):
   - Stereo base name derivation (`snare_L` + `snare_R` -> `snare`), stereo pair binding with `-500`/`+500` pan, and single-Undo group updates.
   - `auto_tune` tool on 440 Hz and 445 Hz samples (verifying `A4 (69)`, `0 cents` / `-20 cents`), stereo pair synchronization, and unpitched noise rejection.
   - `Synth::isAuditionPlaying()` lifecycle: `false` initially -> `true` after `play()` -> `false` immediately after `stop(true, true)` -> `false` after natural unlooped finish.
2. **Windows UIA E2E Tests** (`tests/a11y_e2e/test_ui_accessibility.py`):
   - Generate a temporary stereo `.wav` (`snare.wav`), import via `Ctrl+I`, verify `Samples (2)` contains 1 collapsible `snare (Stereo Group, ...)` node, expand (`Right Arrow`) to verify Left and Right child nodes, select group node, press `F6` to edit Root Key + click `Auto-Tune Pitch` + `Apply Changes`, and verify both channels updated via tree child labels.
   - Verify all new buttons (`Auto-Tune Pitch`, toggled `Audition` / `Play Reference Note` states) expose non-empty UIA `Name`s and keyboard focus order.

## Manual NVDA Smoke Check

1. Import a stereo `.wav` (e.g. `snare.wav`): NVDA announces `snare (Stereo Group, ...)` in the tree.
2. Press `Right Arrow`: expands to `snare_L (Sample, Left, ...)` and `snare_R (Sample, Right, ...)`.
3. Focus `snare` group, press `F6`, press `Audition Sample` (or `F9`): hear stereo playback; press again: playback stops immediately and NVDA announces `"Audition stopped."` / `"Playback stopped."`.
4. Press `Auto-Tune Pitch`: NVDA announces detected root key and cents correction, and both L & R channels reflect the tuned values.
