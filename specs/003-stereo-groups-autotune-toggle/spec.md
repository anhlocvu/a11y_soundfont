# Feature Specification: Stereo Sample Grouping, Auto-Tune Pitch & Toggleable Audition

**Feature Branch**: `003-stereo-groups-autotune-toggle`

**Created**: 2026-12-03

**Status**: Completed

**Input**: User description: "1) Group stereo L/R sample pairs under a collapsible parent node in the Samples tree (e.g. `snare` expanding via Right arrow to L and R channels) so users can select the group and edit both channels immediately without editing each file individually; 2) Add an Auto-Tune Pitch button/tool alongside Auto-Loop to automatically detect and set root key and pitch correction (cents) like Polyphone; 3) Make sample audition buttons (`Audition Sample`, `Audition Loop Seam`) and `F9` (`Play Reference Note`) toggle playback so pressing them again stops active playback immediately."

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Stereo Sample Grouping & Instant Paired Editing (Priority: P1)

A blind music producer imports a stereo audio file (e.g. `snare.wav`) or opens an SF2 containing stereo-linked L/R samples. In the `SoundFont Structure Tree` under `Samples`, instead of seeing two separate flat entries (`snare_L` and `snare_R`), the user sees a single collapsible group node (`snare (Stereo Group, ...)`). Selecting the `snare` group node opens the Sample Editor in paired stereo mode, where viewing analysis, nudging loop points, applying properties, running Auto-Loop, Auto-Tune Pitch, Trim, or Normalize, binding to an Instrument, duplicating, or deleting immediately acts on both L and R channels together in one undoable step. Pressing `Right Arrow` on `snare` expands the group to reveal its two child channels (`snare_L` and `snare_R`) for individual inspection or per-channel editing when needed.

**Why this priority**: Stereo samples make up a large share of drum and instrument libraries; editing L and R metadata, loop points, pitch, and bindings one channel at a time doubles repetitive effort and risks L/R desynchronization.

**Independent Test**: Import a stereo WAV file `snare.wav`, verify a collapsible `snare (Stereo Group, ...)` node appears under `Samples` with two children (`Left` and `Right`), edit Root Key / Loop points / Apply on the parent group node, verify both underlying channels update in a single Undo step, and verify binding the group node to an Instrument creates both L and R zones with `-50%` / `+50%` panning.

**Acceptance Scenarios**:

1. **Given** a SoundFont contains a mutually linked stereo pair (`snare_L` as Left and `snare_R` as Right), **When** the `SoundFont Structure Tree` is built, **Then** a single parent group node starting with `snare` appears under `Samples`, and expanding it (`Right Arrow`) reveals the `snare_L` and `snare_R` child items.
2. **Given** the `snare` stereo group node is selected in the tree, **When** the user navigates to the Sample Editor and edits Root Key, Pitch Correction, Sample Rate, Loop Start/End, or triggers `Auto-Loop`, `Auto-Tune Pitch`, `Trim Silence`, or `Normalize`, **Then** both Left and Right samples are updated together in one undoable edit and auditioning plays the pair in stereo.
3. **Given** the `snare` stereo group node is selected (or marked with `Space`) in the tree, **When** the user runs `Bind Sample to Instrument...`, `Duplicate Selected`, `Tools`, or `Delete Selected`, **Then** the operation acts on both L and R channels together cleanly (binding sets `-50%` / `+50%` pan; deleting removes both channels in one undo step and restores focus to a surviving neighbor).
4. **Given** the user expands `snare` and selects child `snare_L` or `snare_R`, **When** they open the Sample Editor, **Then** that single channel is loaded for individual inspection/editing and single-channel auditioning.

---

### User Story 2 - Auto-Detect & Tune Root Key and Pitch Correction (Priority: P1)

In the Sample Editor (alongside `Auto-Loop`) and in the `Tools` menu, the user activates `Auto-Tune Pitch` (`Auto-Tune Root Key and Pitch`) on a mono sample, a stereo group, or multiple marked samples. The application detects the sample's fundamental pitch and cent offset, updates both `Root Key` (`champ_byOriginalPitch`) and `Pitch Correction (cents)` (`champ_chPitchCorrection`)—keeping L and R identical for stereo pairs by selecting the higher-confidence channel estimate—commits a single undoable transaction, refreshes the editor fields, and announces the detected note and cents offset through NVDA.

**Why this priority**: Blind producers already have `Auto-Loop` and acoustic pitch readout, but previously had to manually read the readout and re-type root key and cents into separate fields.

**Independent Test**: Run `auto_tune` on a 440 Hz sine sample (initially tagged as C4 / 0 cents) and a 445 Hz sine sample; verify Root Key updates to A4 (`69`) with `0` cents for 440 Hz and `-20` cents for 445 Hz, verify both L/R channels of a stereo pair receive matching values, and verify unpitched noise leaves metadata unchanged with a clear non-destructive message.

**Acceptance Scenarios**:

1. **Given** a tonal sample (mono or stereo group) is loaded in the Sample Editor, **When** the user activates `Auto-Tune Pitch`, **Then** `Root Key` and `Pitch Correction (cents)` update automatically, changes are committed for Undo (`Ctrl+Z`), and the live region announces the tuned key and cents.
2. **Given** multiple samples are marked in the tree, **When** the user runs `[Sample] Auto-tune pitch` from the `Tools` menu, **Then** all marked pitched samples (and their stereo partners) are tuned in one undoable batch step.
3. **Given** an unpitched percussive/noise sample with no clear fundamental pitch, **When** `Auto-Tune Pitch` runs, **Then** existing pitch metadata is preserved unchanged and the status announces that no clear pitch was detected.

---

### User Story 3 - Toggleable Sample & Reference Note Audition (Priority: P1)

When the user starts previewing a sample or element via `Audition Sample`, `Audition Loop Seam`, `Play Reference Note (F9)`, or `Enter` on a tree item, pressing the same audition button or `F9` a second time immediately stops playback instead of restarting or continuing endlessly. Button labels and accessible names reflect the live playing state (`Stop Audition` / `Stop Loop Seam` / `Stop Reference Note (F9)`), and reset automatically when playback ends naturally or via `F12` Panic or QWERTY keys.

**Why this priority**: Looped or long samples previously played indefinitely with no way to stop them from the same button or `F9` shortcut, forcing users to toggle QWERTY piano or hunt for `F12`.

**Independent Test**: Trigger `Synth::play` on channel `-1` with a looped sample, verify `Synth::isAuditionPlaying()` returns `true`, trigger `stop(true, true)` and verify `isAuditionPlaying()` returns `false` immediately; verify UI buttons and `F9` toggle Start -> Stop -> Start cleanly in both `SampleEditorPanel` and `MainFrame`.

**Acceptance Scenarios**:

1. **Given** a looped sample is playing via `Audition Sample` or `Audition Loop Seam`, **When** the user presses the active button again (or presses `F9`), **Then** playback stops immediately, button labels revert to idle state, and the live region announces `"Audition stopped."` (or `"Playback stopped."`).
2. **Given** a reference note is playing on an item via `F9` (or `AuditionBar`), **When** the user presses `F9` again while on the same item, **Then** playback stops immediately without needing `F12` or QWERTY piano.
3. **Given** a reference note is playing on Item A, **When** the user navigates to a different Item B in the tree and presses `F9`, **Then** Item A stops and Item B starts playing immediately.
4. **Given** an unlooped short sample finishes playing naturally, **When** the audio engine notifies completion, **Then** button labels automatically return to their idle `"Audition..."` / `"Play Reference Note (F9)"` state.

---

### Edge Cases

- What happens if a sample has a broken or one-way `wSampleLink` (e.g. Left points to a missing/hidden index, or partner doesn't point back, or `sfSampleType` is `monoSample`)? It MUST NOT form a broken stereo group; it renders as a regular standalone sample item under `Samples`.
- What happens if L and R channels of a stereo pair have differing sample rates, root keys, cents, or loop points? The stereo group node label indicates the difference (e.g. `Mixed`), and the Sample Editor readout informs the user while allowing unified Apply to synchronize them.
- What happens when `Filter Tree` is active? If a query matches either the group name (`snare`) or either child (`snare_L` / `snare_R`), the group remains visible; if a child matches while the group name does not, the group auto-expands.
- What happens if `Auto-Tune Pitch` is triggered while a sample is auditioning? Active voices are halted safely via `stopImmediate()` before modifying SoundFont data.
- What happens if `Audition Sample` / `F9` is pressed rapidly multiple times (Play -> Stop -> Play while fade-out is still decaying)? `isAuditionPlaying()` MUST ignore voices already in release/fade-out (`isInRelease()` / `isFadingOut()` / `isFinished()`) so toggling back to Play works on the very next press.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: `SoundfontTreePanel` MUST group valid, mutually linked stereo/linked sample pairs under a single collapsible parent node under `Samples`, placing the derived base name first for type-ahead navigation and exposing the two channel items (`Left` and `Right`) as children.
- **FR-002**: Selecting a stereo group node in `SoundfontTreePanel` MUST load both channels together into `SampleEditorPanel` for immediate paired inspection, analysis, editing, loop nudging, quick DSP actions, and stereo auditioning; expanding and selecting a child channel MUST load only that channel.
- **FR-003**: `selectedIds()` on a focused or marked stereo group node MUST return both L and R `EltID`s so `Bind Sample to Instrument...` (setting `-50%` / `+50%` pan for L/R), `Duplicate Selected`, `Tools`, and `Delete Selected` operate on the pair atomically.
- **FR-004**: `ToolAutoTune` (`id = "auto_tune"`) MUST be implemented in `src/core/tools/` using `SoundAnalyzer` pitch detection, updating `champ_byOriginalPitch` and `champ_chPitchCorrection` (selecting the higher-confidence channel for stereo pairs) in a single undoable edit, and exposed via both `Tools` menu and an `Auto-Tune &Pitch` button in `SampleEditorPanel`.
- **FR-005**: `SynthCore` and `Synth` MUST expose active non-releasing audition voice detection (`hasActiveVoices` / `isAuditionPlaying`), and `SampleEditorPanel` (`Audition Sample`, `Audition Loop Seam`), `MainFrame::onPlayReferenceNote` (`F9` / `AuditionBar`), and tree item activation MUST toggle active audition off when triggered again for active playback, updating button labels/accessible names cleanly on start, manual stop, and natural sample end.

### Key Entities

- **Stereo Sample Group**: Logical UI/tree grouping of two mutually linked `Smpl` entities (`leftSample`/`rightSample` or `linkedSample`), identified by derived common base name and stable pair key (`stereo:sf2:minIdx:maxIdx`).
- **Auto-Tune Pitch Tool (`ToolAutoTune`)**: Core batch tool estimating fundamental frequency and cent deviation to set `champ_byOriginalPitch` and `champ_chPitchCorrection`.
- **Audition Playback State**: Live non-releasing voice state on channel `-1` paired with `_activeAuditionId` so UI controls and `F9` toggle deterministically between Play and Stop.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Importing a stereo `.wav` creates 1 top-level stereo group node under `Samples` (with 2 expandable child nodes), and applying edits on the group updates both channels in 1 Undo step (`Ctrl+Z`).
- **SC-002**: `Auto-Tune Pitch` accurately tunes a 440 Hz test sample to `A4 (69), 0 cents` and a 445 Hz test sample to `A4 (69), -20 cents` (±1 cent), synchronizing stereo pairs.
- **SC-003**: Pressing `Audition Sample`, `Audition Loop Seam`, or `F9` twice stops looped playback within a single press without requiring `F12` or QWERTY piano.
- **SC-004**: All C++ unit/integration tests (`a11y_sf_tests.exe`) and Windows UIA E2E tests (`pytest tests/a11y_e2e/test_ui_accessibility.py`) pass with zero Qt dependencies and full UIA accessible names on all new/updated controls.

## Assumptions

- Derived stereo group base name reuses the existing suffix-stripping rules (`_L`/`_R`, `L`/`R`, `(L)`/`(R)`, `Left`/`Right`) already proven in `sampletools.cpp`.
- Children under a stereo group node are ordered Left first, Right second (matching standard audio convention and SF2 channel pairing) with clear `, Left,` / `, Right,` labels for NVDA.
- All user-facing UI strings, accessible names, and announcements remain in English per project constitution.
