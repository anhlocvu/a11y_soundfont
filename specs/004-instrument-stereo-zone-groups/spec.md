# Feature Specification: Instrument Stereo Zone Grouping & Paired Parameter Editing

**Feature Branch**: `004-instrument-stereo-zone-groups`

**Created**: 2026-12-03

**Status**: Completed

**Input**: User description: "Apply the same stereo L/R grouping pattern used in Samples to Instrument zones: group paired L/R zones inside an Instrument into a single collapsible group node (instead of listing separate +R and +L zones flatly) so editing key range, velocity range, and other generators or deleting/duplicating applies to both L and R zones together in one step, while still allowing expansion to inspect or edit individual L/R zones when needed."

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Collapsible Stereo Zone Groups in Instrument Tree (Priority: P1)

A blind music producer binds a stereo sample pair (or opens an SF2 containing an Instrument with paired L/R sample zones, such as `snare_L` and `snare_R`) and expands that Instrument in the `SoundFont Structure Tree`. Instead of navigating past two separate flat zone entries (`snare_L` and `snare_R`), the user sees a single collapsible parent group node (e.g., `snare (Stereo Zone, Keys C-1-G9, Vel 0-127)`), with the derived base name at the start for first-letter navigation. Pressing `Right Arrow` expands the group node to reveal the two individual child zone nodes (`Left` and `Right`). Unpaired mono zones or single-channel zones remain regular flat zone nodes.

**Why this priority**: Producers working with stereo drum/instrument libraries often have dozens of velocity and key layers; displaying separate R and L zones doubles tree navigation effort and makes range editing tedious and error-prone.

**Independent Test**: Bind a mutually linked stereo sample pair (`snare_L` + `snare_R`) to an Instrument; verify the Instrument displays 1 collapsible parent node starting with `snare` (`Stereo Zone, ...`) containing 2 expandable child nodes (`snare_L` and `snare_R`). Verify an unpaired single-channel or mono zone renders as a regular standalone zone node.

**Acceptance Scenarios**:

1. **Given** an Instrument contains a pair of zones referencing a mutually linked stereo sample pair (`leftSample`/`rightSample` or `linkedSample`), **When** the `SoundFont Structure Tree` is built, **Then** a single collapsible parent group node starting with the derived base name appears under that Instrument, and expanding it (`Right Arrow`) reveals the Left and Right zone child items in L-then-R order.
2. **Given** an Instrument contains multiple stereo layers referencing the same stereo sample pair (for example two velocity splits created by binding or duplicating), **When** the tree is built, **Then** each matching L+R pair (preferring matching `keyRange` and `velRange`) forms its own distinct stereo zone group node rather than colliding or dropping layers.
3. **Given** an Instrument contains a zone referencing a mono sample or only one side of a stereo sample pair without its partner zone in the same Instrument, **When** the tree is built, **Then** that zone renders as a standard flat zone node.
4. **Given** `Filter Tree` is active, **When** the query matches either the stereo zone group name/ranges or one of its child L/R zone labels, **Then** the group node remains visible, and if only a child matches, the group auto-expands.

---

### User Story 2 - Paired Generator & Modulator Editing on Stereo Zone Groups (Priority: P1)

When the user selects a stereo zone group parent node under an Instrument in the tree and moves to the Generator and Modulator Editor (`F6`), the editor loads in paired Stereo Zone mode (`L + R`). Editing `Key range`, `Velocity range`, `Attenuation`, tuning, envelopes, filters, or any other generator (or resetting a parameter with `Del`), or adding/editing/removing a modulator applies atomically to **both** the Left and Right zones in a single undoable step (`Ctrl+Z`), without disturbing channel-specific panning (`-50%` / `+50%`) unless the user explicitly edits `Pan`. The tree node's displayed key/velocity summary updates immediately after editing.

**Why this priority**: This directly solves the user's core pain point—having to edit `velRange` or `keyRange` on `+R`, then navigate to `+L` and repeat the exact same edit.

**Independent Test**: Select a stereo zone group node in the tree, open `Key range` (`Enter`/`F2`) and set `C2-C4`, then open `Velocity range` and set `64-127`; verify both underlying L and R zones update to `C2-C4` and `64-127` while retaining their `-50%` / `+50%` `Pan`, verify the tree label updates immediately, and verify a single `Ctrl+Z` reverts both zones together.

**Acceptance Scenarios**:

1. **Given** a stereo zone group node is selected in the tree, **When** the user edits `Key range` or `Velocity range` (or any shared generator) in the Generators table, **Then** both L and R zones receive the new value in one undoable edit, existing differing `Pan` values (`-50%` / `+50%`) are preserved untouched, and the tree label reflects the updated ranges immediately.
2. **Given** a stereo zone group has differing L and R values for a generator (such as `Pan`: `-50.000` vs `50.000`, or a previously desynchronized `Key range`), **When** the Generators table renders, **Then** that row clearly displays `Mixed (<L> / <R>)` in the Zone Value column, and editing/resetting that row synchronizes both zones or resets both in one undo step.
3. **Given** the user expands the stereo zone group and selects child `snare_L` or `snare_R`, **When** they move to the Generators/Modulators editor, **Then** only that single zone is loaded and edited without affecting its partner.
4. **Given** a stereo zone group is selected, **When** the user adds, edits, or removes a modulator in the Modulators tab, **Then** the corresponding modulator change is applied to both L and R zones in a single undoable edit.

---

### User Story 3 - Multi-Select, Delete, Duplicate & Binding Focus Continuity (Priority: P2)

Tree multi-selection (`Space`, `Shift+Up/Down`, `Ctrl+A`), batch deletion (`Del`), duplication (`Ctrl+D`), and binding stereo samples to an Instrument treat stereo zone groups as atomic paired units, matching the Sample Stereo Group workflow.

**Why this priority**: Ensures consistent keyboard muscle memory across Samples and Instruments so users never accidentally delete or duplicate only half of a stereo zone pair.

**Independent Test**: Bind a stereo sample pair to an Instrument and verify focus lands on the newly created stereo zone group node; mark it or select it and press `Ctrl+D` to verify a second stereo zone group (both L and R zones) is created in 1 undo step; press `Del` on a stereo zone group to verify both zones are removed in 1 undo step and focus moves to a surviving neighbor.

**Acceptance Scenarios**:

1. **Given** the user binds a stereo sample group to an Instrument, **When** binding finishes, **Then** the tree selects the newly created Stereo Zone Group parent node under that Instrument.
2. **Given** a Stereo Zone Group node is focused or marked with `Space`/`Shift+Arrow`/`Ctrl+A`, **When** the user presses `Del` (`Delete Selected`), **Then** both L and R zones are deleted in one undoable step and focus moves cleanly to a surviving neighbor.
3. **Given** a Stereo Zone Group node is selected, **When** the user presses `Ctrl+D` (`Duplicate Selected`), **Then** both L and R zones are duplicated together in one undoable step inside the same Instrument and focus selects the new Stereo Zone Group node.

---

### Edge Cases

- What happens if an Instrument contains two stereo pairs using the *same* L/R stereo samples (e.g., Layer 1 `Vel 1-63` and Layer 2 `Vel 64-127`)? Pairing MUST match each unused L zone with the best matching unused R zone (preferring identical `keyRange` and `velRange`, falling back to identical `keyRange` or `velRange`, then positional order) so each pair gets a unique tree key (`stereo:zone:<sf2>:<instIdx>:<loDiv>:<hiDiv>`).
- What happens if a stereo zone group's L and R zones have differing `keyRange`, `velRange`, or generator values before grouping? The parent group label indicates the difference (e.g., `Keys Mixed` or `Vel Mixed`), the Generators table displays `Mixed (<L> / <R>)`, and applying an edit on the group synchronizes both channels.
- What happens if one zone of a stereo zone group is deleted directly (after expanding the group and pressing `Del` on child L or R)? The remaining zone automatically ungroups back to a regular standalone zone node upon tree rebuild.
- What happens if the user edits `Pan` (`champ_pan`) directly while a stereo zone group is selected? Entering a value explicitly sets `champ_pan` on both L and R (and resetting `Del` clears `champ_pan` on both), while editing *other* generators never alters `champ_pan`.
- What happens when `Global Zone` values exist on the Instrument while a stereo zone group is selected? The `Global Value` column continues to display Instrument global values, while `Zone Value` shows the paired stereo zone state (`<val>` if equal, `Mixed (...)` if differing).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Pure C++17 pairing helpers MUST detect valid mutually linked stereo sample pairs (`leftSample`/`rightSample` or `linkedSample`) and group matching L/R `elementInstSmpl` zones within an `InstPrst` deterministically (preferring matching `keyRange` and `velRange`).
- **FR-002**: `SoundfontTreePanel` MUST render each paired L/R zone group under an Instrument as a single collapsible parent node (derived base name first, followed by stereo zone summary and key/velocity ranges, plus `, [Selected]` when marked) expandable via `Right Arrow` into Left and Right child zone items.
- **FR-003**: Stereo zone group keys in `SoundfontTreePanel` MUST be namespaced distinctly from stereo sample group keys (`stereo:zone:...` vs `stereo:smpl:...`) so markings, expansion states, and lookups never collide.
- **FR-004**: Selecting a stereo zone group node in `SoundfontTreePanel` MUST pass both zone `EltID`s to `GeneratorTablePanel` so viewing, editing (`Enter`/`F2`), resetting (`Del`), and modulator add/edit/remove operate on both L and R zones in a single undoable transaction, displaying `Mixed (<L> / <R>)` whenever L and R values differ.
- **FR-005**: Updating generators (such as `keyRange` or `velRange`) in `GeneratorTablePanel` MUST notify `SoundfontTreePanel` to refresh the displayed tree node descriptions immediately for both the stereo zone group parent and its child L/R nodes.
- **FR-006**: `selectedIds()`, `findSurvivingNeighbor()`, `bindSelectedSampleToInstrument()`, and `duplicateSelectedElement()` MUST treat stereo zone groups as paired L+R operations in single undoable steps.

### Key Entities

- **Stereo Zone Group**: Logical grouping of two `elementInstSmpl` divisions inside the same Instrument whose referenced `Smpl` items form a valid mutually linked stereo pair (`leftSample`/`rightSample` or `linkedSample`), identified by `stereo:zone:<sf2>:<instIdx>:<loDiv>:<hiDiv>`.
- **Paired Zone Editor Target**: Optional secondary `EltID` (`_partnerZoneId`) in `GeneratorTablePanel` representing the paired Right/Left zone edited atomically alongside `_zoneId`.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Binding a stereo sample pair to an Instrument produces 1 collapsible Stereo Zone Group node under that Instrument (with 2 expandable L/R children) and automatically focuses the group node.
- **SC-002**: Editing `Key range` or `Velocity range` once on a Stereo Zone Group updates both L and R zones in 1 Undo step (`Ctrl+Z`), preserves `-50%` / `+50%` `Pan`, and updates the tree summary immediately.
- **SC-003**: Deleting or duplicating a Stereo Zone Group removes or duplicates both L and R zones in 1 Undo step and preserves clean keyboard focus.
- **SC-004**: All C++ unit/integration tests (`a11y_sf_tests.exe`) and Windows UIA E2E tests (`pytest tests/a11y_e2e/test_ui_accessibility.py`) pass with zero Qt dependencies and full UIA accessible names.

## Assumptions

- Grouping applies to Instrument zones (`elementInstSmpl`), which directly hold stereo sample pairs (`champ_sampleID` -> `Smpl` with L/R linkage); Preset layers (`elementPrstInst`) reference Instruments rather than L/R channels directly, so Preset layers remain unchanged.
- All user-facing UI strings, tree labels, dialog titles, and NVDA live announcements remain in English per project constitution.
