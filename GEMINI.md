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
