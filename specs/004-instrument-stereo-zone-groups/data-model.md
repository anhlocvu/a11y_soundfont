# Data Model: Instrument Stereo Zone Grouping & Paired Parameter Editing

**Feature**: `004-instrument-stereo-zone-groups` | **Date**: 2026-12-03

## Entities & Core Structures

### `StereoZonePair` (in `src/core/soundfontbinder.h`)
Represents a resolved tree grouping of two `elementInstSmpl` zones inside the same `InstPrst` (`elementInst`):
- `leftZoneId` (`EltID`): `elementInstSmpl` pointing to the Left (or lower-index Linked) `Smpl`.
- `rightZoneId` (`EltID`): `elementInstSmpl` pointing to the Right (or higher-index Linked) `Smpl`.
- `leftSampleId` (`EltID`): `elementSmpl` referenced by `leftZoneId`.
- `rightSampleId` (`EltID`): `elementSmpl` referenced by `rightZoneId`.
- `baseName` (`std::string`): Derived common name via `SampleUtils::deriveStereoBaseName(leftSmplName, rightSmplName)` (fallback to `leftSmplName`).

### `InstrumentZoneLayout` (or `pairInstrumentZones` result)
- `pairs` (`std::vector<StereoZonePair>`): Ordered list of paired stereo zones.
- `standaloneZones` (`std::vector<EltID>`): Unpaired mono or orphan single-channel zones.
- Or an ordered sequence of `InstrumentZoneEntry { bool isStereoPair; EltID primaryZoneId; EltID partnerZoneId; std::string baseName; }` preserving original tree ordering of the primary zone so sorting/order in Instrument remains natural.

### `SoundfontTreePanel::TreeItemPayload`
Reuses existing fields:
- `id`: `leftZoneId` (for stereo zone group) or standalone `EltID`.
- `partnerId`: `rightZoneId` (when `isStereoGroup == true` for `elementInstSmpl`) or `rightSmplId` (when `isStereoGroup == true` for `elementSmpl`).
- `isStereoGroup`: `true` for both Stereo Sample Group nodes and Stereo Zone Group nodes.

### `GeneratorTablePanel` Paired State
- `_zoneId` (`EltID`): Primary zone (`elementInstSmpl` or `elementPrstInst`).
- `_partnerZoneId` (`EltID`): Optional paired zone (`elementInstSmpl` when Stereo Zone Group is selected, otherwise `elementUnknown`).
- `_hasPartnerZone` (`bool`): `true` when `_hasZone` and `_partnerZoneId` is valid and distinct from `_zoneId`.
- `_onElementEdited` (`std::function<void(const EltID &)>`): Notifies `SoundfontTreePanel` to update displayed zone/group descriptions after generator changes.
