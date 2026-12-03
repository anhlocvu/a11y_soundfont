# Research: Instrument Stereo Zone Grouping & Paired Parameter Editing

**Feature**: `004-instrument-stereo-zone-groups` | **Date**: 2026-12-03

## Decision 1: Deterministic L/R Zone Pairing Algorithm in `SoundfontBinder`

- **Decision**: Pair `elementInstSmpl` divisions within an Instrument by first resolving whether each zone's `champ_sampleID` belongs to a mutually linked stereo sample pair (`resolveMutualStereoSamplePair`), then matching each unused Left-sample zone with the highest-scoring unused Right-sample zone referencing the exact partner sample.
- **Scoring priority**:
  1. Identical `keyRange` AND identical `velRange` (effective values considering global zone fallback or raw division values) — score `+4`.
  2. Identical `keyRange` OR identical `velRange` — score `+2` / `+1`.
  3. Earliest sibling order tie-breaker so pairing is 100% deterministic across rebuilds.
- **Rationale**: Handles both standard single-layer stereo instruments and multi-velocity / multi-key instruments where the same stereo sample pair is bound or duplicated multiple times, while still pairing a pair whose ranges became partially desynchronized when no exact match exists.
- **Alternatives considered**:
  - Grouping solely by consecutive sibling order (`i` and `i+1`): rejected because manual zone edits, sorting, or partial deletions can separate L and R zones in the sibling list.
  - Grouping strictly only when `keyRange` and `velRange` match: rejected because users opening an SF2 where one channel was edited slightly differently still expect the pair to appear as a group (showing `Mixed`) so they can re-synchronize it.

## Decision 2: Disjoint Group Key Namespacing in `SoundfontTreePanel`

- **Decision**: Namespace stereo group keys as `"stereo:smpl:<sf2>:<lo>:<hi>"` for Samples and `"stereo:zone:<sf2>:<instIdx>:<loDiv>:<hiDiv>"` for Instrument zones, and replace `_groupMapBySampleKey` with `_groupMapByMemberKey` keyed by `makeKey(memberId)` (which already embeds `typeElement`, `indexSf2`, `indexElt`, `indexElt2`).
- **Rationale**: Prevents key collisions between sample indices `(0, 1)` and zone indices `(0, 1)` inside `_itemMap`, `_markedKeys`, and `_expandedKeys`.

## Decision 3: Preserving `champ_pan` on Paired Zone Edits Unless Explicitly Edited

- **Decision**: Editing `champ_keyRange`, `champ_velRange`, `champ_initialAttenuation`, tuning, envelopes, or any non-pan generator on a Stereo Zone Group applies the exact new value to both `_zoneId` and `_partnerZoneId` in a single `SoundfontManager::endEditing()` transaction, leaving each zone's `champ_pan` (`-500` / `+500`) untouched. When viewing the table, any generator where L and R differ renders as `Mixed (<L> / <R>)`; if the user explicitly opens and confirms `Pan` (or resets it with `Del`), the action explicitly updates/resets both zones.
- **Rationale**: Directly preserves SF2 stereo channel panning (`-50%` Left / `+50%` Right) while making multi-parameter range and envelope editing effortless.

## Decision 4: Immediate Tree Sync & Modulator Pairing

- **Decision**: Pass an `onElementEdited` callback from `SoundfontPanel` to `GeneratorTablePanel` calling `_treePanel->refreshSamplePresentation(id)` (renamed or overloaded for general elements via `onElementUpdated`) for both `_zoneId` and `_partnerZoneId` after any generator edit or reset. For modulators in `GeneratorTablePanel`, match partner modulators by `(srcOper, amtSrcOper, destOper)` when editing/deleting, and add/commit on both zones in one undo step.
- **Rationale**: Keeps the tree's `Keys ...` and `Vel ...` descriptions immediately synchronized for NVDA without forcing a full tree collapse/rebuild.
