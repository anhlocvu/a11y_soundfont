# Phase 0 Research: a11y soundfont Architecture & Migration

## 1. GUI Toolkit Selection (Windows + NVDA + Low Disk Footprint)

- **Decision**: **wxWidgets 3.2.9 (`wxMSW`)**, built with `-DwxUSE_ACCESSIBILITY=ON` and `-DwxBUILD_SHARED=OFF` (static libs installed to `C:\wxWidgets`).
- **Rationale**:
  - Same API model and mental model as `wxPython` (`wxFrame`, `wxPanel`, `wxSizer`, `wxTreeCtrl`, `wxListCtrl`, `wxNotebook`, `wxMenuBar`, `wxAcceleratorTable`, `Bind`).
  - Uses native Win32 Common Controls (`SysTreeView32`, `SysListView32`, `SysTabControl32`, `msctls_trackbar32`, `HMENU`), giving NVDA reliable MSAA + OS UIA-bridge semantics out of the box.
  - Footprint (~300–500 MB source+build, ~4–12 MB binary, ~15–30 MB idle RAM) is dramatically smaller than Qt 5/6 (~1.5–3 GB minimal install, ~40–80 MB runtime DLLs).
- **Accessibility Safeguards**:
  - Never use `wxGrid` or `wxDataViewCtrl` for SF2 parameter tables (both are custom-drawn on MSW and problematic for NVDA cell/header reading). Use `wxListCtrl` (`wxLC_REPORT | wxLC_SINGLE_SEL`) paired with an accessible parameter editor dialog (`Enter`/`F2`) and direct keyboard increment/decrement shortcuts.
  - Always place a `wxStaticText` label immediately before each control in the sizer (do not rely on `SetName()` alone on wrapped Win32 controls).
  - Use `wxSystemSettings::GetColour()` exclusively for colors; support High Contrast and Per-Monitor DPI scaling.
  - Implement `wxAccessible` overrides and/or `NotifyWinEvent` (`EVENT_OBJECT_NAMECHANGE` / live announcement wrapper or `wxStatusBar`) for dynamic updates (e.g., octave change, loop seam audition, tool completion).

## 2. Polyphone Codebase Audit & Qt Removal Strategy

Direct inspection of `polyphone/sources/` revealed a clean separation boundary already started by Polyphone:
- **`synth_core/`**: 100% pure C++17, zero Qt headers (`polyphone/sources/synth_core/CMakeLists.txt`). Only depends on `Vorbis::vorbisfile` and `SndFile::sndfile`. Can be moved into `src/synth_core/` virtually unchanged.
- **`core/`**: 174 files total, 43 files directly `#include <Q...>`:
  - Containers & Strings: `QString`, `QStringList`, `QByteArray`, `QList`, `QVector`, `QMap`, `QHash`, `QPair`, `QVarLengthArray` -> replace with `std::string` (UTF-8) / `std::u16string` or `std::filesystem::path`, `std::vector`, `std::map`, `std::unordered_map`, `std::pair`.
  - File I/O & Streams: `QFile`, `QFileInfo`, `QDir`, `QDataStream`, `QTextStream` -> replace with `std::filesystem`, `std::ifstream`/`std::ofstream`, and a lightweight little-endian binary reader/writer (`BinaryReader`/`BinaryWriter` for RIFF/SF2/DLS).
  - Concurrency & Events: `QObject` signals/slots, `QMutex`/`QRecursiveMutex`, `QAtomicInt`, `QtConcurrent` / `QFutureWatcher` -> replace with `std::mutex`/`std::recursive_mutex`, `std::atomic`, `std::thread`/thread-pool task runner, and typed `std::function` / observer callbacks.
  - Model Bridge: `TreeModel` (`QAbstractItemModel`) -> replace with framework-agnostic `SoundfontTreeObserver` / `TreeNode` snapshot API consumed by `wxTreeCtrl` in `src/ui/`.
  - Niche Qt Dependencies to Drop/Replace:
    - `Utils::rsaEncrypt` (`openssl/pem.h`) -> only used for Polyphone online repository; omit with `repository/`.
    - `SoundAnalyzer::getSpectrogram` / `getLoopSeamImage` (`QImage`/`QPainter`) -> visual-only; remove `QImage`/`QPainter` methods while retaining all numeric acoustic descriptors (`getPitch`, `getLevels`, `getLoop`, `getHarmonics`, `getEnvelope`, etc.) as pure C++ structs (`nlohmann::json` optional or plain C++ structs instead of `QJsonObject`).
    - `Utils::getDroppedPaths` (`QMimeData`/`QUrl`) -> move file drop handling to wxWidgets `wxFileDropTarget`.
- **`sound_engine/`**: Uses `QObject`, `QThread`, `QMutex`, `QAtomicInt`, `QFile` (`offlinerenderer`). Migrate to `std::thread`, `std::mutex`, `std::atomic`, `std::condition_variable`, and `std::filesystem`.
- **`context/`**: Split cleanly: keep `AudioDevice` (`RtAudio`), `MidiDevice` (`RtMidi`), `ConfManager` (lightweight INI/JSON config), `KeyNameManager` in `src/audio/` & `src/app/` without Qt; drop `ThemeManager` (`QColor`/Qt stylesheets) and Qt `TranslationManager` (use standard gettext / wxLocale / simple JSON string table if needed).
- **`editor/tools/`**: Separate pure C++ DSP/model manipulation logic (AutoLoop, Trim, Normalize, Balance, Transpose, AutoDistribution, CleanUnused, CleanDuplicates, MissingSamples, Chords, Release, Modulators, etc.) from Qt `.ui`/`_gui.cpp` widgets into `src/core/tools/` driven by declarative parameter descriptors (`ToolParamDescriptor`), so the wxWidgets UI auto-generates accessible parameter dialogs!

## 3. Windows Codec & Audio Dependencies (Minimal Footprint)

- **Audio I/O & MIDI**: Already bundled in `polyphone/sources/lib/_option_rtaudio` and `_option_rtmidi` (WASAPI, DirectSound, ASIO, WinMM).
- **sfArk decompression**: Already bundled in `polyphone/sources/lib/_option_sfarklib`.
- **Codecs**: `zlib`, `libogg`, `libvorbis` (`vorbis`, `vorbisfile`, `vorbisenc`), `FLAC`, `libsndfile`.
  - Built as static CMake libraries in a reusable cache prefix (`C:\deps`) or via CMake `FetchContent` so no multi-GB `vcpkg` tree is required.
  - Note: On this machine `D:\` is a USB flash drive; keeping build/install prefixes (`C:\wxWidgets`, `C:\deps`) on `C:\` (NVMe SSD) and cleaning intermediate build files keeps disk usage minimal (~200 MB total) and compile times fast.
