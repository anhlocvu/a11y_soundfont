# Implementation Plan: Stereo Sample Grouping, Auto-Tune Pitch & Toggleable Audition

**Branch**: `003-stereo-groups-autotune-toggle` | **Date**: 2026-12-03 | **Spec**: [specs/003-stereo-groups-autotune-toggle/spec.md](spec.md)

**Input**: Feature specification from [specs/003-stereo-groups-autotune-toggle/spec.md](spec.md)

## Summary

1. **Stereo Sample Grouping & Paired Editing**: Group mutually linked L/R stereo sample pairs under a single collapsible node in `SoundfontTreePanel` (derived base name first for type-ahead, expandable with `Right Arrow` to reveal Left and Right children), load the pair in `SampleEditorPanel` when the group node is selected for instant simultaneous editing/auditioning/tools/binding/duplicating/deleting, and bind stereo pairs with `-500` / `+500` pan in `SoundfontBinder`.
2. **Auto-Tune Pitch Tool & UI Button**: Implement `Tools::ToolAutoTune` (`id = "auto_tune"`) in `src/core/tools/sampletools.{h,cpp}` using `SoundAnalyzer::computePeaks()` (picking the higher-confidence channel for stereo pairs) and add an accessible `Auto-Tune &Pitch` button next to `Auto-Loop` in `SampleEditorPanel`.
3. **Toggleable Sample & Reference Audition**: Add `SynthCore::hasActiveVoices(int channel)` and `Synth::isAuditionPlaying()` ignoring releasing/fading-out/finished voices, and update `SampleEditorPanel` (`Audition Sample`, `Audition Loop Seam`), `MainFrame::onPlayReferenceNote` (`F9` / `AuditionBar`), and tree activation (`Enter`) to toggle active playback off immediately with synchronized UIA button labels and live-region announcements.

## Technical Context

**Language/Version**: C++17 (`CMAKE_CXX_EXTENSIONS OFF`), CMake >= 3.20  
**Primary Dependencies**: wxWidgets 3.2.9 (`wxMSW`, `wxUSE_ACCESSIBILITY=ON`), pure C++17 `synth_core` & `core`, `doctest` (C++ tests), `pywinauto` + `pytest` (Windows UIA E2E)  
**Storage**: SoundFont files (`.sf2`, `.sf3`, `.sfz`, `.dls`) and INI config  
**Testing**: `ctest --preset win64-release --output-on-failure`, `build\tests\cpp\Release\a11y_sf_tests.exe`, `python -m pytest tests\a11y_e2e\test_ui_accessibility.py -v`  
**Target Platform**: Windows 10/11 x64 with NVDA / UIA  
**Project Type**: Native desktop application (`src/synth_core/`, `src/core/`, `src/audio/`, `src/ui/`, `tests/`)  
**Constraints**: Zero Qt dependencies; unidirectional dependencies `synth_core -> core -> audio_io -> ui`; all interactive controls must expose UIA accessible names; element names must stay at the start of tree node labels for type-ahead; all UI strings in English; GPL-3.0 headers preserved.

## Constitution Check

* **I. Blind-First & NVDA-Native Accessibility**: PASS. Preserves native `wxTreeCtrl` keyboard navigation (`Right Arrow` expands stereo group to Left/Right children; base name at start preserves first-letter search), adds labeled `Auto-Tune &Pitch` button and dynamic `Audition` / `Stop` accessible labels with polite live-region announcements.
* **II. Decoupled Qt-Free Core & Audio Synthesis**: PASS. `ToolAutoTune`, `SampleUtils::deriveStereoBaseName`, `SoundfontBinder` stereo pan, and `SynthCore::hasActiveVoices` are pure C++17 with zero Qt or wxWidgets dependencies.
* **III. Lightweight Native Desktop Footprint**: PASS. Zero new external dependencies or DLLs.
* **IV. Test-First & Automated Accessibility Verification**: PASS. Red-Green-Refactor C++ tests (`test_tools.cpp`, `test_batch_binding.cpp`, `test_audition.cpp`) and Windows UIA E2E tests (`test_ui_accessibility.py`) planned before implementation and verified after final edit.
* **V. Modularity, License Integrity & Project Logging**: PASS. Dependencies strictly `synth_core -> core -> audio -> ui`; GPL-3.0 headers intact; `GEMINI.md` updated upon completion.

## Project Structure

### Documentation (this feature)

```text
specs/003-stereo-groups-autotune-toggle/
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
src/synth_core/
├── synthcore.h              # Add hasActiveVoices(int channel = -2)
└── synthcore.cpp

src/audio/
├── synth.h                  # Add isAuditionPlaying()
└── synth.cpp

src/core/
├── sample/sampleutils.h     # Expose deriveStereoBaseName()
├── sample/sampleutils.cpp
├── soundfontbinder.cpp      # Set -500/+500 pan when binding leftSample/rightSample
└── tools/
    ├── sampletools.h        # Add ToolAutoTune ("auto_tune")
    └── sampletools.cpp      # Reuse SampleUtils::deriveStereoBaseName, implement ToolAutoTune

src/ui/
├── soundfont_tree.h         # Stereo group payload, pair grouping, selectedStereoPartner()
├── soundfont_tree.cpp
├── sample_editor.h          # Stereo pair editing mode, Auto-Tune button, toggleable audition labels
├── sample_editor.cpp
├── soundfont_panel.cpp      # Wire stereo group selection, stereo duplicate, stereo import focus
├── audition_bar.h           # Dynamic Play/Stop Reference Note button label/name
├── audition_bar.cpp
├── main_frame.h             # Track _activeAuditionId & sync Play/Stop UI on finish/panic
└── main_frame.cpp

tests/
├── cpp/test_audition.cpp
├── cpp/test_batch_binding.cpp
├── cpp/test_tools.cpp
└── a11y_e2e/test_ui_accessibility.py
```

**Structure Decision**: Keep all stereo-pairing, auto-tune DSP, and active-voice checks in `synth_core` / `core` / `audio` so they remain 100% unit-testable without GUI, while `SoundfontTreePanel`, `SampleEditorPanel`, `SoundfontPanel`, `AuditionBar`, and `MainFrame` coordinate accessible tree grouping, paired UI editing, and synchronized Play/Stop toggling.
