# Quickstart: Building & Testing a11y soundfont

## Prerequisites (Windows x64)

1. **Visual Studio 2022** with *Desktop development with C++* (MSVC x64 + Windows 10/11 SDK)
2. **CMake >= 3.20** and **Ninja** (or VS 2022 MSBuild generator)
3. **wxWidgets 3.2.9** installed at `C:\wxWidgets` (built with `-DwxUSE_ACCESSIBILITY=ON -DwxBUILD_SHARED=OFF`)
4. **Audio Codecs** installed at `C:\deps` (`zlib`, `ogg`, `vorbis`, `FLAC`, `sndfile`)
5. **NVDA** (for real screen reader verification) + **Python 3.11** with `pywinauto` & `pytest` (for automated UIA E2E checks)

## Configure & Build (once Phase 1–2 code is implemented)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH="C:/wxWidgets;C:/deps"
cmake --build build --config Release --parallel
```

## Run Tests

1. **C++ Unit & Integration Tests (CTest)**:
   ```powershell
   ctest --test-dir build -C Release --output-on-failure
   ```
2. **Automated Windows UIA Accessibility E2E Tests**:
   ```powershell
   pytest tests\a11y_e2e -v
   ```
3. **Manual NVDA Verification**:
   - Launch NVDA (`Ctrl+Alt+N`), open `NVDA menu > Tools > Speech Viewer`.
   - Verify every dialog, tree node, sample field, generator row, and shortcut against `tests/a11y_e2e/nvda_checklist.md`.
