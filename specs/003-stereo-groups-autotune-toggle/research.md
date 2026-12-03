# Phase 0 Research: Stereo Sample Grouping, Auto-Tune Pitch & Toggleable Audition

**Feature**: `003-stereo-groups-autotune-toggle` | **Date**: 2026-12-03

## 1. Stereo Sample Grouping & Paired Editing

- **Decision**: Group mutually linked SF2 stereo/linked samples (`leftSample`/`rightSample` or `linkedSample` with reciprocal `champ_wSampleLink`) purely at the UI tree presentation & selection layer (`SoundfontTreePanel` + `SampleEditorPanel`) while extracting shared base-name/pair-detection helpers into `src/core/sample/sampleutils.{h,cpp}` and `src/core/soundfontbinder.cpp`.
- **Rationale**:
  - SF2 specification requires two separate `shdr` sample headers (`leftSample` + `rightSample`) linked via `wSampleLink`. Keeping the SF2 data model intact preserves 100% `.sf2`/`.sf3`/`.sfz`/`.dls` roundtrip compatibility.
  - `deriveMonoName()` already exists in `src/core/tools/sampletools.cpp`; moving/exposing it as `SampleUtils::deriveStereoBaseName()` eliminates duplication across `ToolMonoConversion`, `SoundfontTreePanel`, and `SampleEditorPanel`.
  - Adding `bool isStereoGroup` + `EltID partnerId` to `TreeItemPayload` lets `SoundfontTreePanel` distinguish between selecting the parent group node (paired editing + stereo audition) and selecting an expanded child node (`Left` or `Right` single-channel editing).
- **Alternatives Considered**:
  - Adding a new `ElementType::elementSmplGroup` to `eltid.h`: Rejected because every switch statement across `SoundfontManager`, `Synth`, `Duplicator`, `Input`, and `Output` expects canonical SF2 `ElementType` values.

## 2. Auto-Tune Pitch (`ToolAutoTune` + UI Button)

- **Decision**: Implement `Tools::ToolAutoTune` (`id = "auto_tune"`) in `src/core/tools/sampletools.{h,cpp}` using `SoundAnalyzer::computePeaks(...)`, matching Polyphone's `PageSmpl::on_pushAutoTune_clicked()` algorithm: analyze the loop region (if looped) or steady 0.5 s region, obtain `closestKey`, `keyCorrection` (cents, negated convention via `SampleUtils::toKeyAndCorrection`), and `reliance` confidence; for stereo pairs, pick the higher-confidence channel's estimate and apply identically to both L and R.
- **Rationale**:
  - `SoundAnalyzer::computePeaks` and `SampleUtils::toKeyAndCorrection` are already compiled and verified in `src/core/sample/`.
  - Registering `ToolAutoTune` in `ToolRegistry` provides both a one-click `Auto-Tune &Pitch` button in `SampleEditorPanel` and batch `[Sample] Auto-tune pitch` support in the `Tools` menu with full `Undo`/`Redo` integration.
- **Alternatives Considered**:
  - Computing pitch directly inside `sample_editor.cpp`: Rejected because placing logic in `sampletools.cpp` keeps `core` decoupled from UI, enables batch tree processing, and allows pure C++ unit testing in `test_tools.cpp`.

## 3. Toggleable Sample & Reference Note Audition

- **Decision**: Add `bool SynthCore::hasActiveVoices(int channel = -2)` checking `!v->isFinished() && !v->isInRelease() && !v->isFadingOut()`, expose `bool Synth::isAuditionPlaying() const` (for channel `-1`), and track `_activeAuditionId` + `_activeAuditionSource` in `MainFrame` / `SampleEditorPanel` alongside `Synth::setSampleFinishedCallback` marshaled safely via `CallAfter`.
- **Rationale**:
  - `SynthCore::stop(true, true)` calls `Voice::release(true)`, which sets `_releaseRequest` atomically even while a voice fades out for a few milliseconds. Checking `!v->isFinished() && !v->isInRelease() && !v->isFadingOut()` guarantees `isAuditionPlaying()` becomes `false` immediately upon Stop, allowing instant Play -> Stop -> Play toggling.
  - Tracking `_activeAuditionId` lets `F9` distinguish between pressing `F9` again on the same element (Stop) vs arrowing to a new element and pressing `F9` (switch playback to the new element), while `Audition Sample` / `Audition Loop Seam` buttons always stop active playback cleanly when pressed again.
- **Alternatives Considered**:
  - Maintaining only a boolean flag in UI panels: Rejected because short unlooped samples end on the audio thread (`Voice::finish()`) and `F12` Panic or QWERTY keys can stop voices independently, causing UI-only booleans to drift out of sync.
