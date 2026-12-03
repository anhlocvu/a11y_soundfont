# Feature Specification: Complete Feature Documentation & Build Output Docs Bundling

**Feature Branch**: `005-docs-sync-and-build-bundle`

**Created**: 2026-12-03

**Status**: Completed

**Input**: User description: "Add all missing implemented application features into the documentation, and configure the build so that building the app automatically includes the documentation folder alongside the built application."

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Complete, Up-to-Date User Documentation (Priority: P1)

A blind producer or contributor opens `README.md` or the `docs/` guides (`QUICKSTART.md`, `GUIDE_EN.md`, `GUIDE_VI.md`) to learn every capability available in **a11y soundfont**. All implemented features—including Stereo Sample Grouping, Auto-Tune Pitch, Toggleable Audition, Instrument Stereo Zone Grouping & Paired Generator/Modulator Editing, `Ctrl+D` duplication, full keyboard shortcuts, supported import/export formats (`.sf2`, `.sf3`, `.sfz`, `.dls`, `.sfArk`, `.organ`, `.wav`/`.flac`/`.ogg`, `.csv`), Audition Bar controls (`Calibration Tone A4`), and the complete 19-tool `Tools` reference—are clearly documented in plain, screen-reader-friendly Markdown.

**Why this priority**: Recent milestones (`003` and `004`) and earlier core tools added major accessibility and stereo-editing workflows that are currently missing or only partially mentioned in `docs/` and `README.md`.

**Independent Test**: Inspect `README.md`, `docs/QUICKSTART.md`, `docs/GUIDE_EN.md`, and `docs/GUIDE_VI.md` against the implemented menus, `ToolRegistry` (19 tools), Sample Editor, Generator/Modulator Editor, Audition Bar, and Settings dialog; run a Markdown accessibility audit (`markdown-a11y-assistant`) verifying heading hierarchy, descriptive links, accessible tables, and zero broken internal links.

**Acceptance Scenarios**:

1. **Given** a user reads `docs/GUIDE_EN.md` or `docs/GUIDE_VI.md`, **When** they look up stereo workflows, **Then** both Sample Stereo Grouping (`Stereo Group`) and Instrument Stereo Zone Grouping (`Stereo Zone` with paired L+R Generator/Modulator editing and `Mixed (L: ..., R: ...)` Pan protection) are documented with keyboard steps.
2. **Given** a user reads `docs/QUICKSTART.md`, `docs/GUIDE_EN.md`, or `docs/GUIDE_VI.md`, **When** they check available tools and shortcuts, **Then** `Auto-Tune Pitch`, toggleable audition (`Audition Sample`, `Audition Loop Seam`, `F9`, `Enter`), `Ctrl+D`, `Calibration Tone (A4)`, all 19 `Tools` menu entries (`[Sample]`, `[Instrument]`, `[SoundFont]`), and all supported file formats are documented accurately.
3. **Given** a user opens `README.md` at the repository root, **When** they scan the project landing page, **Then** they see repository prerequisites, required libraries/dependencies, CMake build & test instructions, license note, and links to user guides inside `docs/` (`QUICKSTART.md`, `GUIDE_EN.md`, `GUIDE_VI.md`).

---

### User Story 2 - Automatic `docs/` Bundling in Build Output (Priority: P1)

When building the application via CMake (`cmake --build --preset win64-release` or any build target), the `docs/` folder containing `QUICKSTART.md`, `GUIDE_EN.md`, and `GUIDE_VI.md` is automatically copied next to the built `a11y_soundfont.exe` (e.g., `build/Release/docs/`), and stays synchronized even when only Markdown files inside `docs/` are edited between incremental builds.

**Why this priority**: Distributing or running the built executable directly from the build folder requires offline user guides right beside the binary without manual copying.

**Independent Test**: Run `cmake --build --preset win64-release --parallel` (including after modifying a file in `docs/` without touching C++ sources) and verify `build/Release/docs/QUICKSTART.md`, `build/Release/docs/GUIDE_EN.md`, and `build/Release/docs/GUIDE_VI.md` exist and match `docs/` byte-for-byte.

**Acceptance Scenarios**:

1. **Given** a clean or incremental CMake build of `a11y_soundfont`, **When** the build completes, **Then** `<build_output_dir>/docs/` exists beside `a11y_soundfont.exe` with all files from `docs/`.
2. **Given** `a11y_soundfont.exe` is already built and a file in `docs/` is updated or removed, **When** `cmake --build` runs again, **Then** `<build_output_dir>/docs/` refreshes to match `docs/` cleanly without stale deleted files.

---

### Edge Cases

- What happens if a build is configured with `-DA11Y_SF_BUILD_UI=OFF` (headless core/tests only)? The docs-bundling CMake rules targeting `a11y_soundfont` MUST reside cleanly inside `if(A11Y_SF_BUILD_UI)` so headless builds never fail referencing a non-existent UI target.
- What happens if a user deletes or renames a file in `docs/`? Removing the target `docs/` directory before copying ensures no stale Markdown files remain in the build output.
- What happens if Markdown docs contain raw Unicode symbols, em-dashes, skipped heading levels, or generic link text like "click here"? All docs MUST pass `markdown-a11y-assistant` WCAG accessibility standards.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: `docs/QUICKSTART.md`, `docs/GUIDE_EN.md`, and `docs/GUIDE_VI.md` MUST document all implemented user-facing features of **a11y soundfont**, including Stereo Sample Grouping, Instrument Stereo Zone Grouping & paired L+R editing, Auto-Tune Pitch, Toggleable Audition (`Audition Sample`, `Audition Loop Seam`, `F9`, `Enter`), `Calibration Tone (A4)`, `Ctrl+D` duplication, all keyboard shortcuts, supported input/output formats, and all 19 `Tools` menu tools; `README.md` MUST provide a clean GitHub repository overview covering prerequisites, required libraries, build/test instructions, license, and links to `docs/`.
- **FR-002**: All Markdown documentation MUST conform to WCAG accessibility best practices (logical heading order, descriptive link text, structured tables, no raw emojis or inaccessible ASCII art, valid relative links).
- **FR-003**: `CMakeLists.txt` MUST automatically bundle the `docs/` directory alongside the built `a11y_soundfont` executable (`$<TARGET_FILE_DIR:a11y_soundfont>/docs`) during both full builds (`POST_BUILD`) and incremental documentation-only rebuilds (`ALL` custom target), guarded inside `if(A11Y_SF_BUILD_UI)`.

### Key Entities

- **Documentation Bundle (`docs/`)**: Offline user-facing Markdown guides (`QUICKSTART.md`, `GUIDE_EN.md`, `GUIDE_VI.md`) kept in sync with application features and mirrored beside the built executable.
- **Build Bundle Target (`a11y_soundfont_docs`)**: CMake build target ensuring `<output_dir>/docs/` mirrors `docs/` on every build.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 100% of implemented menus, shortcuts, Audition Bar controls, Stereo Sample/Zone workflows, and all 19 `Tools` entries are accurately documented in `docs/`, while `README.md` provides complete, accurate build and dependency instructions for GitHub developers.
- **SC-002**: Running `cmake --build --preset win64-release --parallel` produces `build/Release/docs/QUICKSTART.md`, `build/Release/docs/GUIDE_EN.md`, and `build/Release/docs/GUIDE_VI.md` matching `docs/`, including on incremental builds after editing only `docs/`.
- **SC-003**: All Markdown files pass `markdown-a11y-assistant` accessibility scanning with zero critical/serious issues, and existing C++ (`ctest`, `a11y_sf_tests.exe`) and UIA E2E (`pytest`) suites remain 100% green.
