# Feature Specification: Tree Multi-Selection, Batch Authoring & Bilingual Guides

**Feature Branch**: `002-tree-multiselect-and-docs`

**Created**: 2026-12-03

**Status**: Approved

**Input**: User selected Method 2 (multi-selection directly in the SoundFont tree with `Space` / keyboard range shortcuts so batch binding and Tools work on multiple selected items) and requested a `docs/` directory containing a Quick Start guide, an English guide, and a Vietnamese guide for creating a SoundFont from scratch.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Keyboard & NVDA Multi-Selection in SoundFont Tree (Priority: P1)

A blind music producer using NVDA navigates the `SoundFont Structure Tree` with `Up`/`Down` arrows (auditioning items with `F8`/`F9` as usual), presses `Space` to mark/unmark individual Samples, Instruments, Zones, Presets, or Layers without losing previous marks when moving the cursor, uses `Shift+Up`/`Shift+Down` for contiguous range marking, `Ctrl+A` to mark all visible items in the current group, and `Escape` to clear all marks. Every marked node keeps its element name at the start (preserving first-letter navigation), appends `, [Selected]` at the end, and announces the mark/count update through the UIA live region.

**Why this priority**: Marking multiple samples or instruments directly in the tree eliminates repetitive one-by-one navigation when assembling multi-sample instruments or layered presets.

**Independent Test**: Open a SoundFont with multiple samples, focus the tree, press `Space` on Sample 1, press `Down`, press `Space` on Sample 2, verify both remain marked and NVDA live status reports `"2 selected"`, test `Ctrl+A` and `Escape`, and verify UIA tree item names expose `, [Selected]`.

**Acceptance Scenarios**:

1. **Given** focus is on a Sample in the tree, **When** the user presses `Space`, **Then** that Sample is marked, its label ends with `, [Selected]`, and the live region announces selection count without moving focus.
2. **Given** Sample 1 is marked, **When** the user presses `Down Arrow` to Sample 2 and presses `Space`, **Then** both Sample 1 and Sample 2 remain marked (`2 selected`) while focus sits on Sample 2.
3. **Given** focus is on a Sample inside `Samples`, **When** the user presses `Ctrl+A`, **Then** all currently visible Samples (respecting any active `Filter Tree` query) are marked and announced.
4. **Given** multiple items are marked, **When** the user presses `Escape`, **Then** all marks are cleared and the live region announces `"Cleared selection."`.

---

### User Story 2 - Batch Bind, Batch Tools, and Batch Delete (Priority: P1)

With multiple Samples marked in the tree, the user runs `Authoring -> Bind Sample to Instrument...` once to bind all marked Samples into a target Instrument (creating a new Instrument if none exists) in a single undoable step. Similarly, with multiple Instruments marked, the user runs `Authoring -> Bind Instrument to Preset...` once to add all marked Instruments as layers of a target Preset. Marking multiple items also feeds `Tools` batch operations (such as `Auto loop`, `Trim silence`, `Change volume`, `Link stereo samples`, `Auto key distribution`, `Change attenuation`) and `Delete Selected`.

**Why this priority**: Multi-selection only saves real production time when Authoring commands, Tools, and Delete operate on the entire marked selection in one action and one Undo step.

**Independent Test**: Unit-test batch binding of 3 samples to an instrument and 2 instruments to a preset with single-step `Undo`/`Redo`; verify via UIA E2E that marking 2 samples in the tree and invoking `Bind Sample to Instrument...` creates 2 zones under the chosen Instrument.

**Acceptance Scenarios**:

1. **Given** 3 Samples are marked in the tree, **When** the user invokes `Authoring -> Bind Sample to Instrument...` and chooses an Instrument, **Then** 3 zones are created in that Instrument, a single `Ctrl+Z` undoes all 3 bindings, and the live region announces the count bound.
2. **Given** 2 Instruments are marked in the tree, **When** the user invokes `Authoring -> Bind Instrument to Preset...` and chooses a Preset, **Then** 2 layers are added to that Preset in one undoable edit.
3. **Given** 2 Samples are marked in the tree, **When** the user runs `[Sample] Link stereo samples` or `[Sample] Auto loop` from `Tools`, **Then** the tool receives both marked Sample IDs and processes them together.
4. **Given** mixed element types are marked (e.g., 1 Sample and 1 Instrument), **When** the user invokes `Bind Sample to Instrument...`, **Then** the app announces a clear error instructing the user to select only Samples (or press `Escape` to clear selection) without modifying the SoundFont.

---

### User Story 3 - Accessible Start-to-Finish Documentation (`docs/`) (Priority: P2)

A user opens the `docs/` folder to read a concise Quick Start guide (`docs/QUICKSTART.md`) or follow a complete step-by-step SoundFont authoring manual in English (`docs/GUIDE_EN.md`) or Vietnamese (`docs/GUIDE_VI.md`). All three documents follow WCAG/screen-reader Markdown best practices (proper heading hierarchy, descriptive links, accessible tables, no decorative emoji clutter, exact menu/button names and shortcuts matching the application).

**Why this priority**: Comprehensive, screen-reader-friendly guides in both English and Vietnamese let blind and sighted producers adopt every workflow—including the new tree multi-selection—without guesswork.

**Independent Test**: Verify `docs/QUICKSTART.md`, `docs/GUIDE_EN.md`, and `docs/GUIDE_VI.md` exist, cover the full end-to-end SoundFont workflow accurately against current menus/shortcuts, and pass Markdown accessibility checks.

**Acceptance Scenarios**:

1. **Given** a new user opens `docs/QUICKSTART.md`, **When** they read it with NVDA, **Then** they get core shortcuts, the 7-step workflow summary, and clear links to `GUIDE_EN.md` and `GUIDE_VI.md`.
2. **Given** an English or Vietnamese user follows `docs/GUIDE_EN.md` or `docs/GUIDE_VI.md`, **When** they follow steps from Audio/MIDI preferences through Sample import/analysis/looping, multi-select (`Space`/`Shift+Arrows`/`Ctrl+A`), Instrument mapping, Preset creation, and `.sf2`/`.sf3` export, **Then** every menu path, button name, and shortcut matches the running application.

### Edge Cases

- Pressing `Space` in `Filter Tree` text input or any editor field MUST type a space normally and never toggle tree marks.
- Pressing `Space` on a non-bindable structural header (`SoundFont` root, `Samples`, `Instruments`, `Presets`) MUST NOT corrupt selection state (announces that category headers cannot be marked, or toggles cleanly only on `Samples`/`Instruments`/`Presets`? -> specifically, only element nodes `Sample`, `Instrument`, `Zone`, `Preset`, `Layer` are markable; pressing `Space` on category headers announces `"Cannot mark category header."` or expands/collapses normally).
- When `Filter Tree` hides a previously marked node, or an element is deleted/undone, `_markedKeys` MUST be pruned against valid existing `EltID`s and visible items when executing actions.
- If no items are marked (`_markedKeys` empty), `selectedIds()` MUST fall back to the currently focused single item (`selectedId()`).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: `SoundfontTreePanel` MUST support multi-marking of element items via `Space` (toggle mark without clearing existing marks on arrow movement), `Shift+Up`/`Shift+Down` (range mark within same parent/type), `Ctrl+A` (mark all visible siblings in current group), and `Escape` (clear all marks).
- **FR-002**: Marked tree items MUST keep their element name at the beginning of the label (preserving first-letter navigation) and append `, [Selected]` at the end, accompanied by concise live-region announcements.
- **FR-003**: `SoundfontPanel::selectedIds()` MUST return all currently marked valid `EltID`s in tree order, or `{ selectedId() }` when nothing is marked.
- **FR-004**: Core batch binding (`SoundfontBinder` in `src/core/`) MUST bind multiple Samples to an Instrument and multiple Instruments to a Preset cleanly, avoiding duplicate bindings if desired or creating zones predictably in one undoable transaction (`endEditing`).
- **FR-005**: `SoundfontPanel::bindSelectedSampleToInstrument`, `bindSelectedInstrumentToPreset`, `runToolById`, and `deleteSelectedElement` MUST operate on `selectedIds()` and report clear English accessible status messages.
- **FR-006**: `docs/` MUST contain `QUICKSTART.md`, `GUIDE_EN.md`, and `GUIDE_VI.md` authored to Markdown accessibility standards and matching the implemented UI.

### Key Entities

- **Tree Mark Set (`_markedKeys`)**: Persistent set of stable element keys (`type:sf2:elt:elt2`) decoupled from `wxTreeItemId` pointers so marks survive tree rebuilds and filter refreshes.
- **Batch Binder (`SoundfontBinder`)**: Pure C++17 core helper executing multi-sample-to-instrument and multi-instrument-to-preset binding with validation and atomic undo commit.

## Success Criteria *(mandatory)*

- **SC-001**: Users can mark 10+ samples via `Space`, `Shift+Down`, or `Ctrl+A` and bind them all to an Instrument in a single operation (and undo in a single `Ctrl+Z`).
- **SC-002**: All C++ unit/integration tests (`a11y_sf_tests.exe`) and Windows UIA E2E tests (`pytest tests/a11y_e2e/test_ui_accessibility.py`) pass after final edits with zero unnamed interactive controls.
- **SC-003**: `docs/QUICKSTART.md`, `docs/GUIDE_EN.md`, and `docs/GUIDE_VI.md` pass structural and WCAG Markdown checks with zero broken anchors, zero skipped heading levels, and 100% accurate shortcut/UI references.
