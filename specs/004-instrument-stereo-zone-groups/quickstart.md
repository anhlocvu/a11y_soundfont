# Quickstart Validation Guide: Instrument Stereo Zone Grouping & Paired Parameter Editing

**Feature**: `004-instrument-stereo-zone-groups` | **Date**: 2026-12-03

## Prerequisites

1. Build Release binary and C++ tests:
   ```powershell
   cmake --build --preset win64-release --parallel
   ```
2. Verify C++ unit & integration suite:
   ```powershell
   ctest --preset win64-release --output-on-failure
   .\build\tests\cpp\Release\a11y_sf_tests.exe
   ```
3. Verify Windows UIA automated accessibility suite:
   ```powershell
   python -m pytest tests\a11y_e2e\test_ui_accessibility.py -v
   ```

## Manual NVDA Verification Flow

1. Import a stereo `.wav` file (`Ctrl+I`, e.g. `snare.wav`) and create a new Instrument (`Ctrl+Shift+I`).
2. Select the `snare (Stereo Group, ...)` sample node and run `Authoring -> Bind Sample to Instrument...`.
3. Verify focus jumps into the Instrument on a single collapsed `snare (Stereo Zone, Keys C-1-G9, Vel 0-127)` node.
4. Press `Right Arrow` to expand `snare` and verify NVDA reads `snare_L` (Left) and `snare_R` (Right) child zones; press `Left Arrow` to collapse back to `snare`.
5. Press `F6` to focus the Instrument Editor, navigate to the `SF2 Generators Table`, open `Key range` (`Enter` or `F2`), set `C2-C4`, then open `Velocity range`, set `64-127`.
6. Press `Shift+F6` back to the tree: verify `snare (Stereo Zone, Keys C2-C4, Vel 64-127)` updated immediately, expand to confirm both `snare_L` and `snare_R` have `Keys C2-C4, Vel 64-127`, and check `Pan` remains `-50.000 / 50.000` (`Mixed`).
7. Press `Ctrl+Z` once to verify Undo reverts both zones, `Ctrl+D` on `snare` to duplicate the stereo pair, and `Del` to remove both zones in one step.
