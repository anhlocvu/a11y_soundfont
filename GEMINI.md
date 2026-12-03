## quy tắc làm việc bắt buộc

luôn kích hoạt tất cả các skill trợ năng để người dùng ra yêu cầu là làm luôn mà không phải yêu cầu kích hoạt skill


## Nhật ký phát triển — 2026-12-03

### Mục tiêu đã hoàn thành
Khởi tạo và hoàn thiện ứng dụng **a11y soundfont** (phiên bản độc lập C++17 + CMake + wxWidgets 3.2.9 tĩnh x64 với `wxUSE_ACCESSIBILITY=1`), tái sử dụng lõi xử lý SoundFont của Polyphone không phụ thuộc Qt hay OpenSSL, thiết kế giao diện tiếng Anh tối ưu hoàn toàn cho **NVDA / Win32 UIA / High Contrast**.

### Kiến trúc & Thành phần đã xây dựng
1. **Hệ thống Core & Audio thuần C++17 (Zero Qt)**:
   - `src/synth_core/`: Động cơ tổng hợp âm thanh thực (`SynthCore`, `VoiceList` với `_threadCount` atomic và `clearAll()`, `MidiProcessor` atomic lock-free cho audio callback).
   - `src/core/`: Mô hình SoundFont (`SoundfontManager` tách riêng `_listenerMutex` và giải phóng `_mutex` trước khi gửi thông báo listener), bộ đọc/ghi định dạng (`.sf2`, `.sf3`, `.sfz`, `.dls`, `.organ`, `.csv`), phân tích âm học không cần nhìn (`soundanalyzer.h`), và các công cụ hàng loạt (`src/core/tools/`).
   - `src/app/`: `KeyNameManager` (mặc định ASCII `#`/`b`, hỗ trợ quy ước `C3`/`C4`/`C5`) và `ConfManager` (INI `%APPDATA%\a11y_soundfont\config.ini`, hỗ trợ `beginBatch()`/`endBatch()`, thông báo `SECTION_MIDI`).
   - `src/audio/`: `Synth` (`processKey`, `processProgramChanged`, `stopImmediate()` đồng bộ dưới `_renderMutex`), `AudioDevice` (WASAPI / DirectSound, hỗ trợ cả thiết bị mono lẫn stereo không tràn bộ đệm), `AudioDeviceWatcher` (chia sẻ `SharedState` an toàn khỏi UAF COM), `MidiDevice` (`_processorMutex`), `FilePlayer`, `Recorder` (SPSC ring buffer `kRingCapacity = 262144` không cấp phát heap trên audio thread), `MidiRecorder`.
2. **Giao diện wxWidgets Trợ năng NVDA / UIA (`src/ui/`)**:
   - `a11y_helpers.{h,cpp}`: `NamedWindowAccessible` (gán tên trợ năng cho control lẫn ô nhập con bên trong `wxSpinCtrl`/`wxSpinCtrlDouble`), `LiveStatusAccessible` + UIA `LiveSetting=Polite` (`EVENT_OBJECT_LIVEREGIONCHANGED`), `applySystemTheme` + `installSysColourHandler` (`wxEVT_SYS_COLOUR_CHANGED`), `restoreListFocus`, `findNeighborBeforeDelete`, `truncateUtf8`, `showAccessibleTextReport`.
   - `app.cpp`, `main_frame.{h,cpp}`, `main_frame_menus.cpp`: Thứ tự hủy an toàn trước khi kill singleton, bắt `wxEVT_KEY_UP` toàn cục qua `A11ySoundfontApp::FilterEvent` cho đàn QWERTY F8, tách phím `Del` khỏi menu toàn cục để không đè ô text/bảng, phím tắt `F6`/`Shift+F6` và `Ctrl+Tab`/`Ctrl+Shift+Tab`.
   - `soundfont_tree.{h,cpp}`: Cây cấu trúc đặt tên phần tử lên đầu (hỗ trợ gõ chữ cái đầu), thông báo bộ lọc, khôi phục tiêu điểm sang mục kế cận khi xóa và giữ nguyên vùng chọn qua `_rebuildGeneration`.
   - `sample_editor.{h,cpp}`, `generator_table.{h,cpp}`, `soundfont_panel.{h,cpp}`, `audition_bar.{h,cpp}`, `tool_dialog.cpp`, `settings_dialog.{h,cpp}`: Trình chỉnh sửa Sample (đọc chỉ số âm học Peak/RMS/LUFS/Pitch/Loop seam), bảng Generator/Modulator mở hộp thoại F2/Enter và trả tiêu điểm về đúng dòng, thanh Audition `wxWrapSizer`, hộp thoại Tool & Cài đặt đầy đủ tên UIA.
3. **Thư mục `polyphone/` & Bảo trì mã nguồn**:
   - Đã loại bỏ hoàn toàn tham chiếu Qt và thêm `polyphone/` vào `.gitignore` để lưu tham khảo mà không lẫn vào mã nguồn/build của `a11y soundfont`.

### Lệnh Build & Kết quả Kiểm thử (đã xác minh sau lần sửa cuối)
- **Biên dịch Release**: `cmake --build --preset win64-release --parallel` -> Thành công (`build\Release\a11y_soundfont.exe`: `8,267,264` bytes, `31` PE imports chỉ gồm DLL hệ thống Windows và MSVC CRT).
- **CTest & Kiểm thử đơn vị/tích hợp C++**:
  - `ctest --preset win64-release --output-on-failure` -> `1/1` Passed (`0.51s`).
  - `.\build\tests\cpp\Release\a11y_sf_tests.exe` -> `23 / 23` test cases passed, `8940 / 8940` assertions passed (`Status: SUCCESS!`).
- **Kiểm thử UIA E2E (`pywinauto` + `pytest`)**:
  - `python -m pytest tests\a11y_e2e\test_ui_accessibility.py -v` -> `4 / 4` passed (`42.79s`):
    - `test_executable_has_zero_qt_or_unbundled_dlls`
    - `test_all_interactive_controls_have_accessible_names_and_f6_cycles`
    - `test_settings_dialog_keyboard_accessibility_and_escape`
    - `test_create_instrument_and_f2_generator_edit_restores_focus`
- **Danh sách kiểm tra thủ công NVDA**: [nvda_checklist.md](tests/a11y_e2e/nvda_checklist.md).


## Nhật ký phát triển — 2026-12-03 (Chức năng chọn nhiều trên Cây & Bộ tài liệu hướng dẫn)

### Mục tiêu đã hoàn thành
1. **Đặc tả Spec Kit (`specs/002-tree-multiselect-and-docs/`)**:
   - Đã lập `spec.md`, `plan.md`, `tasks.md` và cập nhật `.specify/feature.json`.
2. **Lõi ghép/xóa hàng loạt thuần C++17 (`src/core/soundfontbinder.{h,cpp}`)**:
   - `SoundfontBinder::bindSamplesToInstrument`, `bindInstrumentsToPreset`, `deleteElements` (gắn/xóa nhiều phần tử trong 1 bước Undo duy nhất, chống chỉ số âm, xóa theo thứ tự phụ thuộc Zone/Layer -> Preset -> Instrument -> Sample).
3. **Chọn nhiều mục trực tiếp trên Cây (`src/ui/soundfont_tree.{h,cpp}`, `src/ui/soundfont_panel.{h,cpp}`, `src/ui/main_frame_menus.cpp`)**:
   - Hỗ trợ `Space` (bật/tắt đánh dấu không mất lựa chọn cũ khi dùng phím mũi tên), `Shift+Up`/`Shift+Down` (chọn dải liên tiếp giữ nguyên các mục đã đánh dấu trước đó), `Ctrl+A` (chọn toàn bộ mục hiển thị cùng nhóm), `Escape` (xóa chọn).
   - Giữ tên phần tử ở đầu dòng cho gõ chữ tìm nhanh, thêm `, [Selected]` ở cuối nhãn, thông báo số mục đang hiển thị qua Live Region, khôi phục tiêu điểm về mục còn sống kế cận khi xóa hàng loạt (`findSurvivingNeighbor`), và thêm `_synth->stopImmediate()` trước `Tools` (`runToolById`).
   - Cập nhật hướng dẫn phím tắt `F1` và `tests/a11y_e2e/nvda_checklist.md`.
4. **Bộ tài liệu hướng dẫn trợ năng (`docs/`)**:
   - `docs/QUICKSTART.md`, `docs/GUIDE_EN.md`, `docs/GUIDE_VI.md` (đã rà soát cấu trúc heading, bảng biểu, liên kết nội bộ và đối chiếu khớp với chuỗi giao diện).

### Lệnh Build & Kết quả Kiểm thử (đã xác minh sau lần sửa cuối)
- **Biên dịch Release**: `cmake --build --preset win64-release --parallel` -> Thành công (`build\Release\a11y_soundfont.exe`).
- **CTest & C++ Unit/Integration Tests**:
  - `ctest --preset win64-release --output-on-failure` -> `1/1` Passed (`0.55s`).
  - `.\build\tests\cpp\Release\a11y_sf_tests.exe` -> `27 / 27` test cases passed, `8975 / 8975` assertions passed (`Status: SUCCESS!`).
- **Kiểm thử UIA E2E (`pywinauto` + `pytest`)**:
  - `python -m pytest tests\a11y_e2e\test_ui_accessibility.py -v` -> `5 / 5` passed (`99.99s`), gồm cả `test_tree_multiselect_space_ctrl_a_escape_and_batch_bind` (`Space`, `Shift+Down`, `Escape`, `Ctrl+A`, và `Bind Instrument to Preset...` hàng loạt).


## Nhật ký phát triển — 2026-12-03 (Nhóm Sample Stereo, Auto-Tune Pitch & Toggle Nghe Thử)

### Mục tiêu đã hoàn thành
1. **Đặc tả Spec Kit (`specs/003-stereo-groups-autotune-toggle/`)**:
   - Đã lập và hoàn thiện `spec.md`, `plan.md`, `research.md`, `data-model.md`, `quickstart.md`, `tasks.md` và cập nhật `.specify/feature.json`.
2. **Nhóm Sample Stereo dạng cây cha-con & Chỉnh sửa tức thì (`src/core/sample/sampleutils.{h,cpp}`, `src/core/soundfontbinder.cpp`, `src/ui/soundfont_tree.{h,cpp}`, `src/ui/sample_editor.{h,cpp}`, `src/ui/soundfont_panel.cpp`)**:
   - Tách helper `SampleUtils::deriveStereoBaseName` dùng chung cho `ToolMonoConversion`, `SoundfontTreePanel`, và `SampleEditorPanel`.
   - `SoundfontTreePanel` tự động gom cặp L/R liên kết hai chiều thành 1 nút nhóm cha (tên chung ở đầu dòng, mở rộng bằng mũi tên phải ra 2 mục con Left/Right); hỗ trợ lọc cây, `Space`/`Shift+Arrow`/`Ctrl+A`, nhân bản stereo (`Ctrl+D`), xóa cặp (`Del`), và gán Pan `-500`/`+500` khi bind cặp stereo vào Instrument (`SoundfontBinder::bindSamplesToInstrument`).
   - Chọn nút nhóm cha đưa `SampleEditorPanel` vào chế độ chỉnh sửa cặp L+R đồng thời trong 1 bước Undo (tên gốc, sample rate, root key, cents, loop start/end, nudge loop, Auto-Loop, Auto-Tune Pitch, Trim, Normalize, phân tích 2 kênh bằng `SoundAnalyzer::setSecondChannel`, và nghe thử stereo thực).
3. **Auto-Tune Root Key & Pitch Correction (`src/core/tools/sampletools.{h,cpp}`, `src/ui/sample_editor.{h,cpp}`)**:
   - Triển khai `Tools::ToolAutoTune` (`id = "auto_tune"`) dùng `SoundAnalyzer::computePeaks` (tự động chọn kênh có độ tin cậy cao hơn cho cặp stereo và đồng bộ L/R), đăng ký vào `ToolRegistry` và thêm nút `Auto-Tune &Pitch` (`"Auto-Tune Root Key and Pitch"`) cạnh `Auto-Loop` trong `SampleEditorPanel`.
4. **Nghe thử bật/tắt tức thì (Toggle Play/Stop) & Đồng bộ UI lock-free (`src/synth_core/{voice.h,voicelist.{h,cpp},synthcore.{h,cpp}}`, `src/audio/synth.{h,cpp}`, `src/ui/{audition_bar.{h,cpp},main_frame.{h,cpp},sample_editor.{h,cpp},soundfont_panel.cpp}`)**:
   - Theo dõi trạng thái voice audition bằng cờ `std::atomic` lock-free (`_hasActiveAudition`, `_auditionEpoch`, `_auditionStateEpoch`) đồng bộ trên luồng audio sau `VoiceList::prepareComputation()`, không cấp phát heap hay khóa mutex từ luồng audio, và dùng `wxTimer` + thứ tự dừng audio/synth trước `DestroyChildren()` trong `MainFrame`.
   - Sửa chiều cao `AuditionBar` (`wxWrapSizer` + `MinSize` và `wxEVT_SIZE` dùng `wxWeakRef`) để các nút luôn hiển thị đầy đủ trên màn hình và trong cây UIA.
   - Cho phép bấm lại `Audition Sample`, `Audition Loop Seam`, `F9` / `Play Reference Note (F9)`, hoặc `Enter` trên cây để dừng phát ngay lập tức, đồng bộ nhãn nút và thông báo Live Region.

### Lệnh Build & Kết quả Kiểm thử (đã xác minh sau lần sửa cuối)
- **Biên dịch Release**: `cmake --build --preset win64-release --parallel` -> Thành công (`build\Release\a11y_soundfont.exe`).
- **CTest & C++ Unit/Integration Tests**:
  - `ctest --preset win64-release --output-on-failure` -> `1/1` Passed (`0.64s`).
  - `.\build\tests\cpp\Release\a11y_sf_tests.exe` -> `30 / 30` test cases passed, `9021 / 9021` assertions passed (`Status: SUCCESS!`).
- **Kiểm thử UIA E2E (`pywinauto` + `pytest`)**:
  - `python -m pytest tests\a11y_e2e\test_ui_accessibility.py -v` -> `6 / 6` passed (`134.24s`), gồm cả `test_stereo_sample_group_autotune_and_toggle_audition` kiểm tra import WAV stereo -> nút nhóm cha + con L/R -> `Auto-Loop` + `Auto-Tune Root Key and Pitch` -> toggle `Audition Sample` / `Stop Sample Audition` và `Play Reference Note (F9)` / `Stop Reference Note (F9)`.


## Nhật ký phát triển — 2026-12-03 (Gom nhóm Stereo Zone trong Instrument & Chỉnh sửa cặp đồng bộ)

### Mục tiêu đã hoàn thành
1. **Đặc tả Spec Kit (`specs/004-instrument-stereo-zone-groups/`)**:
   - Đã lập và hoàn thiện `spec.md`, `plan.md`, `research.md`, `data-model.md`, `quickstart.md`, `tasks.md` và cập nhật `.specify/feature.json`.
2. **Lõi ghép cặp Stereo Zone thuần C++17 (`src/core/soundfontbinder.{h,cpp}`, `src/core/tools/divisiontools.cpp`)**:
   - Tách `SoundfontBinder::resolveMutualStereoSamplePair` dùng chung, triển khai `SoundfontBinder::groupInstrumentZones` (ghép cặp L/R qua 3 lượt ưu tiên: khớp cả `keyRange`+`velRange`, khớp 1 phần range, và ghép theo vị trí cho trường hợp nhiều layer dùng cùng 1 cặp sample stereo hoặc R đứng trước L), `findStereoPartnerZone`, `setZonePairGenerator` và `resetZonePairGenerator` (có kiểm tra chỉ số hợp lệ `>= 0`).
   - Khắc phục lỗi chạy đúp trong `divisiontools.cpp` (`ToolAutoDistribution`, `ToolCelesteTuning`, `ToolChangeAttenuation`, `ToolTransposeInstrument`, `ToolDuplicateByKey`) bằng cách gom `ids.getSelectedIds(elementInst/elementPrst)` trước khi lặp, tránh áp dụng 2 lần khi đang chọn Stereo Zone Group (`[zoneL, zoneR]`).
3. **Nhóm Stereo Zone dạng cây cha-con & Chỉnh sửa Generator/Modulator đồng bộ (`src/ui/soundfont_tree.{h,cpp}`, `src/ui/generator_table.{h,cpp}`, `src/ui/soundfont_panel.cpp`, `src/ui/a11y_helpers.cpp`)**:
   - `SoundfontTreePanel` phân tách namespace key (`stereo:smpl:...` và `stereo:zone:...`), gom các cặp zone L/R trong Instrument thành nút nhóm cha `<BaseName> (Stereo Zone, Keys ..., Vel ...)` (mở rộng bằng `Right Arrow` ra 2 con `Left` và `Right`), hỗ trợ `Filter Tree`, `Space`/`Shift+Arrow`/`Ctrl+A`, `Ctrl+D` nhân bản cặp, `Del` xóa cặp, làm mới subtree khi sửa Global Zone, và `schedulePairVerify` qua `CallAfter` để không rebuild cây giả giữa giao dịch cặp L/R.
   - `GeneratorTablePanel` nhận cặp `(id, partnerId)`, hiển thị `Mixed (L: ..., R: ...)` cho các giá trị khác nhau (như `Pan: -50.000 / 50.000`), áp dụng chỉnh sửa (`Enter`/`F2`) và reset (`Del`) đồng thời cho cả L và R trong 1 bước Undo (`Ctrl+Z`) mà không đụng tới Pan khi sửa `Key range`/`Velocity range`, bảo vệ giá trị `Mixed` khỏi bị xóa nhầm khi bỏ trống ô nhập, đồng bộ Modulator với nhãn `[L+R]`/`[L only]`/`[R only]`/`[L+R Mixed]` + chọn sẵn dòng khi load, và gọi callback cập nhật nhãn cây ngay lập tức.
   - `SoundfontPanel::bindSelectedSampleToInstrument` tự chọn nút Stereo Zone Group vừa tạo; `duplicateSelectedElement` hỗ trợ nhân bản cả Stereo Zone Group lẫn zone đơn.
   - `A11y::setAccessibleName` dùng `IAccPropServices::SetHwndPropStr` (`PROPID_ACC_NAME`) cho `wxTextCtrl` (và ô nhập con bên trong `wxSpinCtrl`/`wxSpinCtrlDouble`), giữ nguyên UIA `ValuePattern`/`TextPattern` Win32 Edit thuần.

### Lệnh Build & Kết quả Kiểm thử (đã xác minh sau lần sửa cuối)
- **Biên dịch Release**: `cmake --build --preset win64-release --parallel` -> Thành công (`build\Release\a11y_soundfont.exe`).
- **CTest & C++ Unit/Integration Tests**:
  - `ctest --preset win64-release --output-on-failure` -> `1/1` Passed (`0.72s`).
  - `.\build\tests\cpp\Release\a11y_sf_tests.exe` -> `32 / 32` test cases passed, `9074 / 9074` assertions passed (`Status: SUCCESS!`).
- **Kiểm thử UIA E2E (`pywinauto` + `pytest`)**:
  - `python -m pytest tests\a11y_e2e\test_ui_accessibility.py -v` -> `7 / 7` passed (`194.24s`), gồm cả `test_instrument_stereo_zone_group_and_paired_editing` kiểm tra bind stereo sample -> nút nhóm `Stereo Zone` -> mở rộng con L/R -> sửa `Velocity range` & `Key range` 1 lần cập nhật cả 2 con mà giữ nguyên `Pan` `Mixed (L: -50.000, R: 50.000)` -> `Duplicate Selected`, `Undo`, và `Delete Selected`.


## Nhật ký phát triển — 2026-12-03 (Đồng bộ toàn bộ tài liệu tính năng & Đóng gói `docs/` khi build)

### Mục tiêu đã hoàn thành
1. **Đặc tả Spec Kit (`specs/005-docs-sync-and-build-bundle/`)**:
   - Đã lập và hoàn thiện `spec.md`, `plan.md`, `tasks.md`, `checklists/requirements.md` và cập nhật `.specify/feature.json`.
2. **Cập nhật đầy đủ bộ tài liệu người dùng (`docs/`) & README GitHub (`README.md`)**:
   - `docs/QUICKSTART.md`, `docs/GUIDE_EN.md`, `docs/GUIDE_VI.md`: Bổ sung đầy đủ toàn bộ tính năng đang có trong ứng dụng nhưng còn thiếu trước đó: nhóm Sample Stereo cha-con (`Stereo Group`), nút và công cụ `Auto-Tune Pitch`, bật/tắt nghe thử tức thì (`Audition Sample`, `Audition Loop Seam`, `F9`, `Enter`), `Calibration Tone (A4)`, nhóm `Stereo Zone` trong Instrument và sửa đồng bộ Generator/Modulator (`Mixed (L: ..., R: ...)` & bảo vệ không xóa nhầm khi để trống ô nhập), nhân bản `Ctrl+D`, toàn bộ phím tắt, định dạng tệp mở/nhập/lưu/xuất, và bảng tham chiếu đầy đủ 19 công cụ trong menu `Tools`.
   - `README.md`: Chuẩn hóa thành trang README GitHub dành cho nhà phát triển (mô tả dự án, yêu cầu hệ thống/thư viện `wxWidgets 3.2.9`, `zlib`, `Ogg`, `Vorbis`, `FLAC`, `Opus`, `libsndfile`, `RtAudio`, `RtMidi`, `doctest`, `pytest` + `pywinauto`, các lệnh cấu hình/build/test bằng CMake Preset, giấy phép GPL-3.0, và liên kết sang `docs/`).
   - Đã chạy kiểm tra trợ năng Markdown (`markdown-scanner` / `markdown-a11y-assistant`) cho cả 4 tệp và khắc phục toàn bộ các điểm góp ý (thêm câu mô tả trước mỗi bảng, tách câu dài, giải thích các thuật ngữ/viết tắt như `NVDA`, `E2E`, `ADSR`, `DAWs`, `dBFS`, `RMS`, `LUFS`, `HNR`).
3. **Đóng gói tự động thư mục `docs/` khi build (`CMakeLists.txt`)**:
   - Bên trong `if(A11Y_SF_BUILD_UI)`, thêm lệnh `POST_BUILD` trên `a11y_soundfont`, target `a11y_soundfont_docs` (`ALL`, phụ thuộc `a11y_soundfont`), và `install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/docs" DESTINATION .)` để xóa bản cũ và sao chép sạch thư mục `docs/` sang `$<TARGET_FILE_DIR:a11y_soundfont>/docs` (`build\Release\docs\`) ở mọi lần build, kể cả khi chỉ chỉnh sửa tệp Markdown trong `docs/`.

### Lệnh Build & Kết quả Kiểm thử (đã xác minh sau lần sửa cuối)
- **Biên dịch Release & Đồng bộ `docs/`**: `cmake --build --preset win64-release --parallel` -> Thành công; xác minh `build\Release\docs\` chứa đủ `QUICKSTART.md` (`5384` bytes), `GUIDE_EN.md` (`17196` bytes), `GUIDE_VI.md` (`20071` bytes), kể cả trong lần build tăng dần sau khi xóa thử tệp trong `build\Release\docs\` (hash SHA khớp `100%` với `docs\`).
- **CTest & C++ Unit/Integration Tests**:
  - `ctest --preset win64-release --output-on-failure` -> `1/1` Passed (`0.67s`).
  - `.\build\tests\cpp\Release\a11y_sf_tests.exe` -> `32 / 32` test cases passed, `9074 / 9074` assertions passed (`Status: SUCCESS!`).



