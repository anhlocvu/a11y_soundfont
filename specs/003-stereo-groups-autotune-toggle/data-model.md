# Data Model: Stereo Sample Grouping, Auto-Tune Pitch & Toggleable Audition

**Feature**: `003-stereo-groups-autotune-toggle` | **Date**: 2026-12-03

## 1. Stereo Sample Pair Descriptor (Core Utility)

- **`SampleUtils::deriveStereoBaseName(leftName, rightName)`**:
  - Strips matching channel indicators (`left`/`l`/`right`/`r`, optional brackets `()`/`[]`/`{}`, separators `_`/`-`/`.`/space) to produce a clean common group name (e.g., `snare_L` + `snare_R` -> `snare`).
- **Mutual Pair Resolution (UI Tree & Binder)**:
  - Pair condition: Both `sA` and `sB` are valid, non-hidden `Smpl` items in the same `Soundfont`, `sA != sB`, both have non-mono `sfSampleType` (`leftSample`/`rightSample`/`linkedSample` or ROM equivalents), `sA.wSampleLink == sB.indexElt`, and `sB.wSampleLink == sA.indexElt`.
  - Canonical child order: Left channel first (`leftSample`/`RomLeftSample`), Right channel second (`rightSample`/`RomRightSample`); for symmetric `linkedSample`, lower index first.
  - Stable tree key for group node: `"stereo:" + sf2 + ":" + minIdx + ":" + maxIdx`.

## 2. Tree Node Payload (`SoundfontTreePanel::TreeItemPayload`)

| Field | Type | Meaning |
|---|---|---|
| `id` | `EltID` | Primary `EltID` (`leftId` for stereo group; item's own `EltID` otherwise) |
| `partnerId` | `EltID` | `rightId` when `isStereoGroup == true`, `elementUnknown` otherwise |
| `isStereoGroup` | `bool` | `true` for parent stereo group node under `Samples`, `false` for all other nodes |

- `selectedIds()` returns `{id, partnerId}` for a stereo group node (whether focused directly or multi-marked via `Space`/`Ctrl+A`), deduplicating if both children and group appear.

## 3. Sample Editor Stereo Group State (`SampleEditorPanel`)

| Field | Single Sample Mode | Stereo Group Mode |
|---|---|---|
| `_sampleId` | Target `elementSmpl` | Left channel `elementSmpl` |
| `_partnerSampleId` | `elementUnknown` | Right channel `elementSmpl` |
| `_isStereoGroup` | `false` | `true` |
| `Sample Name` | `smpl->name` | `deriveStereoBaseName(leftName, rightName)`; edits rename L/R to `<base>_L` / `<base>_R` when modified |
| `Channel Type` | Editable (`Mono`/`Left`/`Right`/`Linked`) | Disabled display `"Stereo Pair (Left + Right)"` |
| `Rate / Root / Cents / Loop` | Reads/writes `_sampleId` | Reads shared (or L with diff note); writes both L and R in 1 Undo step |
| `Audition Stereo` | `_synth->setStereo(false)` (single channel) | `_synth->setStereo(true)` (full L/R stereo playback) |

## 4. Audition Playback State (`SynthCore` / `Synth` / `MainFrame` / `SampleEditorPanel`)

- `SynthCore::hasActiveVoices(int channel)`: `true` iff any voice in `_voices` matches `channel` (or `-2` for any) AND `!v->isFinished() && !v->isInRelease() && !v->isFadingOut()`.
- `Synth::isAuditionPlaying()`: returns `_core.hasActiveVoices(-1)`.
- `SampleEditorPanel::_activeAuditionMode`: enum `{ None, Normal, LoopSeam }`.
- `MainFrame::_activeAuditionId`: `EltID` of the last element started via `F9` / tree activation, cleared on Stop/Panic/Finish.
