# Implementation Plan: Complete Feature Documentation & Build Output Docs Bundling

**Branch**: `005-docs-sync-and-build-bundle` | **Date**: 2026-12-03 | **Spec**: [specs/005-docs-sync-and-build-bundle/spec.md](spec.md)

**Input**: Feature specification from [specs/005-docs-sync-and-build-bundle/spec.md](spec.md)

## Summary

1. **Comprehensive Documentation Sync (`docs/QUICKSTART.md`, `docs/GUIDE_EN.md`, `docs/GUIDE_VI.md`) & Developer `README.md`**:
   - Update `README.md` as a standard GitHub developer README: brief project description, prerequisites/libraries (`MSVC` / `CMake >= 3.20`, `wxWidgets 3.2.9` with `wxUSE_ACCESSIBILITY=1`, `zlib`, `Ogg`, `Vorbis`, `FLAC`, `Opus`, `libsndfile`, bundled `RtAudio`/`RtMidi`, `doctest`, `pytest` + `pywinauto`), CMake preset build & test commands, GPL-3.0 license note, and links to `docs/`.
   - Document all missing user-facing features inside `docs/` (`QUICKSTART.md`, `GUIDE_EN.md`, `GUIDE_VI.md`):
     - Collapsible **Stereo Sample Group** (`Stereo Group`, `Right Arrow` to expand L/R, paired editing/nudge/tools/analysis/stereo audition, `Ctrl+D` duplicate, auto `-50`/`+50` Pan on bind).
     - **Auto-Tune Pitch** (`Auto-Tune &Pitch` button in Sample Editor & `[Sample] Auto-tune pitch` tool).
     - **Toggleable Audition** (`Audition Sample` / `Stop Sample Audition`, `Audition Loop Seam` / `Stop Loop Seam Audition`, `F9` / `Stop Reference Note (F9)`, `Enter` on tree items, `Calibration Tone (A4)`).
     - Collapsible **Instrument Stereo Zone Group** (`Stereo Zone`, paired L+R editing for `Key range`, `Velocity range`, and all generators in 1 Undo step, `Mixed (L: ..., R: ...)` display & blank-input protection on Mixed parameters like `Pan`, synchronized Modulators with `[L+R]`/`[L only]`/`[R only]`/`[L+R Mixed]` status, `Ctrl+D` zone/group duplication).
     - Complete **Keyboard Shortcuts** (`Ctrl+D`, `Ctrl+N/O/S/Shift+S/W/Z/Y/I/Shift+I/Shift+P`, `Enter`, etc.), **Supported Formats** (`.sf2`, `.sf3`, `.sfz`, `.dls`, `.sfArk`, `.organ`, `.wav`/`.flac`/`.ogg`, `.csv`), and **Complete 19-Tool Reference** (`[Sample]`, `[Instrument]`, `[SoundFont]`).
   - Run `markdown-a11y-assistant` / `markdown-scanner` audit on all updated Markdown files for WCAG compliance.
2. **CMake Automatic `docs/` Bundling (`CMakeLists.txt`)**:
   - Inside `if(A11Y_SF_BUILD_UI)`, configure both a `POST_BUILD` step on `a11y_soundfont` and an `ALL` custom target (`a11y_soundfont_docs` depending on `a11y_soundfont`) that cleans and copies `${CMAKE_CURRENT_SOURCE_DIR}/docs` to `$<TARGET_FILE_DIR:a11y_soundfont>/docs` on every build (and add `install(DIRECTORY docs DESTINATION .)` for CMake install consistency).
   - Verify with `cmake --build --preset win64-release --parallel` and an automated check confirming `build/Release/docs/` mirrors `docs/`, plus existing C++ and UIA E2E tests.

## Technical Context

**Language/Version**: CMake >= 3.20, Markdown (GitHub-Flavored, WCAG-compliant)  
**Primary Dependencies**: Existing CMake build (`win64-release` preset)  
**Testing**: `cmake --build --preset win64-release --parallel`, `ctest --preset win64-release --output-on-failure`, `a11y_sf_tests.exe`, `python -m pytest tests\a11y_e2e\test_ui_accessibility.py -v`, Markdown accessibility review (`markdown-a11y-assistant`)  
**Target Platform**: Windows 10/11 x64  
**Constraints**: Zero Qt dependencies; all UI references must match exact English strings in `src/ui/` and `src/core/tools/`.

## Constitution Check

* **I. Blind-First & NVDA-Native Accessibility**: PASS. Documentation covers full keyboard/NVDA workflows and is audited with `markdown-a11y-assistant`.
* **II. Decoupled Qt-Free Core & Audio Synthesis**: PASS. Build-only CMake & Markdown updates.
* **III. Lightweight Native Desktop Footprint**: PASS. Copies lightweight `.md` guides beside the executable.
* **IV. Test-First & Automated Accessibility Verification**: PASS. Build output verification + existing C++/E2E suites + Markdown accessibility audit.
* **V. Modularity, License Integrity & Project Logging**: PASS. `GEMINI.md` updated on completion.

## Project Structure

```text
specs/005-docs-sync-and-build-bundle/
├── spec.md
├── plan.md
├── tasks.md
└── checklists/
    └── requirements.md

README.md                    # GitHub developer README: prerequisites, required libraries, build/test commands, license, links to docs/
docs/
├── QUICKSTART.md            # Updated core shortcuts (incl. Ctrl+D, Enter, file ops) & 7-step stereo-aware workflow
├── GUIDE_EN.md              # Full English guide covering Stereo Sample Group, Auto-Tune Pitch, Toggleable Audition, Stereo Zone Group, Modulators, Calibration Tone, and all 19 Tools
└── GUIDE_VI.md              # Full Vietnamese guide matching GUIDE_EN.md feature-for-feature
CMakeLists.txt               # Automatically mirror docs/ to $<TARGET_FILE_DIR:a11y_soundfont>/docs on every build
```
