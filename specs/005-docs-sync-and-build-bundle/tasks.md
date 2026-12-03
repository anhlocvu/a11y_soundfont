# Tasks: Complete Feature Documentation & Build Output Docs Bundling

**Input**: Design documents from `specs/005-docs-sync-and-build-bundle/`  
**Prerequisites**: `spec.md`, `plan.md`

## Phase 1: Documentation Updates

- [x] T001 Update `docs/QUICKSTART.md` with Stereo Sample/Zone Group workflow notes, `Auto-Tune Pitch`, toggleable audition (`F9` / `Audition Sample` / `Enter`), `Ctrl+D`, and full shortcut table
- [x] T002 Update `docs/GUIDE_EN.md` with complete coverage of Stereo Sample Grouping, `Auto-Tune Pitch`, Toggleable Audition & `Calibration Tone (A4)`, Instrument Stereo Zone Grouping & paired Generator/Modulator editing (`Mixed` protection), `Ctrl+D`, supported formats, and all 19 `Tools` menu tools
- [x] T003 Update `docs/GUIDE_VI.md` with matching complete Vietnamese documentation covering all implemented features, shortcuts, formats, and 19 `Tools`
- [x] T004 Update `README.md` as a GitHub developer README covering prerequisites, required libraries/dependencies, CMake build & test instructions, GPL-3.0 license note, and links to `docs/` (`QUICKSTART.md`, `GUIDE_EN.md`, `GUIDE_VI.md`)

## Phase 2: Build Bundling & Verification

- [x] T005 Update `CMakeLists.txt` inside `if(A11Y_SF_BUILD_UI)` to bundle `docs/` into `$<TARGET_FILE_DIR:a11y_soundfont>/docs` on every build (both `POST_BUILD` and `a11y_soundfont_docs` target) and `install(DIRECTORY ...)`
- [x] T006 Run `markdown-a11y-assistant` (`markdown-scanner`) audit on `README.md`, `docs/QUICKSTART.md`, `docs/GUIDE_EN.md`, `docs/GUIDE_VI.md` and resolve any accessibility findings
- [x] T007 Build `win64-release` (`cmake --build --preset win64-release --parallel`), verify `build/Release/docs/` mirrors `docs/` (including incremental build check), and run `ctest --preset win64-release --output-on-failure` and `a11y_sf_tests.exe`
- [x] T008 Log session completion in `GEMINI.md`
