# Hướng dẫn chi tiết: Tạo bộ SoundFont từ đầu đến cuối bằng a11y soundfont

Tài liệu này hướng dẫn từng bước để bạn tự tạo một bộ SoundFont hoàn chỉnh (`.sf2` hoặc `.sf3`) bằng **a11y soundfont** hoàn toàn qua bàn phím và trình đọc màn hình NVDA.

Tài liệu liên quan: [Tài liệu Bắt đầu nhanh (Quick Start)](QUICKSTART.md) | [Hướng dẫn Tiếng Anh (English Guide)](GUIDE_EN.md).

## Hiểu cấu trúc 3 tầng của SoundFont (SF2)

Mỗi tệp SoundFont hiển thị trong **SoundFont Structure Tree** theo 3 tầng từ gốc đến ngọn:

1. **Samples**: Các tệp âm thanh gốc dạng Mono hoặc cặp Stereo liên kết (`_L` / `_R`), lưu thông tin **Root Key** (nốt gốc), tần số lấy mẫu và điểm lặp (Loop).
2. **Instruments**: Tập hợp các **Zone** ghép Sample vào từng dải phím (`Key range`), dải lực đánh (`Velocity range`), kèm đường bao âm lượng (ADSR), bộ lọc (Filter), Pan, tinh chỉnh cao độ và chế độ lặp (`Loop playback`).
3. **Presets**: Chương trình nhạc cụ gắn mã **Bank** (`0` đến `128`) và **Preset** (`0` đến `127`), chứa một hoặc nhiều lớp (**Layer**) trỏ tới các Instrument. Các phần mềm làm nhạc (DAW) và bộ phát MIDI bên ngoài sẽ gọi trực tiếp **Preset**.

## Bố cục cửa sổ và phím điều hướng chính

Cửa sổ chính chia làm 3 vùng truy cập nhanh bằng bàn phím:

1. **SoundFont Structure Tree** (bên trái): Gồm ô tìm kiếm **Filter Tree**, nút **Clear**, và cây thư mục. Tên phần tử luôn đứng đầu dòng để bạn nhấn chữ cái đầu nhảy nhanh.
2. **Editor Detail Pane** (bên phải): Tự động đổi giao diện theo mục đang chọn trên cây: **SoundFont Information**, **Sample Editor Pane**, hoặc **Instrument and Preset Editor** (gồm 2 tab **Generators** và **Modulators**).
3. **Audition Bar** (bên dưới): Gồm ô tick **Live QWERTY Piano (F8)**, ô chọn **Octave** (`0` đến `8`), **Velocity** (`1` đến `127`), nút **Play Reference Note (F9)**, **Panic: Stop All Notes (F12)** và nút bật/tắt **Calibration Tone (A4)**.

Nhấn `F6` (tiến) hoặc `Shift+F6` (lùi) bất cứ lúc nào để chuyển tiêu điểm vòng quanh 3 vùng này.

## Bước 1: Cài đặt Âm thanh, MIDI và Quy ước tên nốt

1. Nhấn `Ctrl+,` hoặc mở **File -> Preferences & Audio/MIDI Settings...**.
2. Tại tab **Audio & MIDI**:
   - Chọn **Audio Host API** (khuyên dùng `WASAPI` trên Windows).
   - Chọn **Audio Output Device**, **Sample Rate (Hz)** (mặc định `48000`), và **Buffer Size (frames)** (`512` ổn định; `128` hoặc `256` để giảm độ trễ).
   - Chọn **MIDI Input Device** nếu bạn cắm đàn MIDI ngoài.
3. Nhấn `Ctrl+Tab` sang tab **Synth & Accessibility**:
   - Chỉnh **Master Gain (dB)**, **Reference Pitch A4 (Hz)** (`440.0`), **Reverb Level (%)** và **Chorus Level (%)**.
   - Chọn **Middle C Naming Convention** theo thói quen của bạn: `Yamaha (C3 = MIDI 60)`, `Scientific (C4 = MIDI 60)`, hoặc `FL Studio (C5 = MIDI 60)`.
   - Chỉnh **Default QWERTY Octave** và tùy chọn **Preload all samples into RAM when opening SoundFonts**.
4. Nhấn **OK** để lưu cấu hình.

## Bước 2: Tạo SoundFont mới và nhập thông tin chung

1. Khi mở ứng dụng đã có sẵn tab `Untitled SoundFont` (hoặc nhấn `Ctrl+N` / **File -> New SoundFont** để mở thêm tab mới).
2. Trên cây, chọn dòng gốc trên cùng (`SoundFont: Untitled SoundFont (...)`).
3. Nhấn `F6` để sang vùng **SoundFont Information**.
4. Nhập **SoundFont Title**, **Author / Engineer**, **Copyright**, **Product** và **Comments**.
5. Nhấn nút **Apply SoundFont Metadata**.

## Bước 3: Nhập tệp âm thanh gốc (Import Samples)

1. Nhấn `Ctrl+I` hoặc mở **Authoring -> Import Audio Samples...**.
2. Chọn một hoặc nhiều tệp `.wav`, `.flac` hoặc `.ogg` rồi xác nhận.
3. Quy tắc tự động khi nhập:
   - Tệp Mono tạo ra 1 Sample (tên tự cắt gọn tối đa 20 ký tự theo chuẩn SF2).
   - Tệp Stereo tự tách thành cặp `<tên>_L` (Left) và `<tên>_R` (Right) và liên kết sẵn kênh đôi với nhau.

## Bước 4: Phân tích âm học, đặt Root Key và tạo Loop không cần nhìn

Mở nhánh `Samples` trên cây, chọn một Sample và nhấn `F6` để sang **Sample Editor Pane**.

### 4.1 Phân tích âm học bằng chữ

1. Nhấn nút **Analyze Pitch & Levels**.
2. Di chuyển xuống ô đọc chỉ số **Non-Visual Acoustic Readout** để nghe NVDA đọc:
   - **Duration**, **Sample Rate**, **Frames**: độ dài và tần số mẫu.
   - **Peak Level (dBFS)**, **RMS Level (dBFS)**, **Steady Loudness (LUFS)**: độ lớn âm lượng.
   - **Detected Pitch**: tên nốt ước lượng, tần số Hz, độ lệch cent và độ tin cậy (%).
   - **Attack Time (ms)**, **Spectral Centroid (Hz)**, **HNR (dB)**: đặc tính âm sắc và độ sạch hài âm.
   - **Loop Status**: vùng lặp, độ tương quan pha (Correlation) và mức nổ mối nối (**Seam Click dB**).

### 4.2 Chỉnh cao độ gốc, cắt khoảng lặng và chuẩn hóa âm lượng

1. Nhập đúng cao độ thật vào ô **Root Key (e.g. C4 or 60)**. Nếu mục phân tích báo bị lệch vài cent (ví dụ `+12 cents`), hãy nhập bù ngược lại ở ô **Pitch Correction (cents)** (ví dụ `-12`).
2. Nhấn nút **Apply Changes**.
3. Sử dụng các nút xử lý nhanh khi cần:
   - **Trim Silence**: cắt khoảng lặng thừa ở đầu và đuôi sample.
   - **Normalize (-1 dBFS)**: đưa đỉnh âm lượng lên mức chuẩn.
   - Ngoài ra trong menu **Tools** có đầy đủ công cụ `[Sample]` như **Change volume**, **Balance stereo channels**, **Frequency filter**, **Transpose sample** và **Convert stereo to mono**.

### 4.3 Tạo vòng lặp (Loop) cho tiếng ngân dài

- Với tiếng gõ ngắn không ngân (Trống, Percussion, Pluck ngắn), giữ **Loop Start (frames)** và **Loop End (frames)** bằng `0` (Unlooped).
- Với tiếng cần giữ phím ngân dài (Piano, Strings, Organ, Kèn, Pad):
  1. Nhấn **Auto-Loop** để phần mềm tự tìm đoạn lặp khớp sóng.
  2. Nhấn **Audition Loop Seam** để nghe trực tiếp ngay qua mối nối vòng lặp.
  3. Nếu nghe thấy tiếng "tách/cạch", bấm lại **Analyze Pitch & Levels** để kiểm tra `Correlation` và `Seam Click`, rồi dùng 4 nút **Loop Start -1**, **Loop Start +1**, **Loop End -1**, **Loop End +1** để nhích từng frame và nghe lại cho đến khi mượt.
  4. Với âm thanh khó lặp, có thể chạy thêm **Tools -> [Sample] Loop crossfade** để hòa trộn chéo trước điểm cuối loop.

## Bước 5: Chọn nhiều Sample trên cây và tạo Instrument

### 5.1 Phím tắt chọn nhiều mục trong SoundFont Structure Tree

Khi đứng trong cây, bạn vẫn di chuyển mũi tên `Up`/`Down` và nghe thử `F8`/`F9` bình thường, đồng thời có thể đánh dấu nhiều mục để thao tác hàng loạt:

| Phím trên Cây | Tác dụng |
|---|---|
| `Space` | Đánh dấu hoặc bỏ đánh dấu mục đang trỏ (gắn `, [Selected]` ở cuối nhãn và đọc tổng số đang chọn); di chuyển bằng `Up`/`Down` không làm mất các mục đã đánh dấu |
| `Shift+Up` / `Shift+Down` | Đánh dấu một dải liên tiếp các mục cùng nhóm |
| `Ctrl+A` | Đánh dấu toàn bộ các mục đang hiển thị trong nhóm hiện tại |
| `Escape` | Bỏ đánh dấu toàn bộ mục đang chọn nhiều |

Mẹo: Bạn có thể gõ từ khóa vào ô **Filter Tree** (ví dụ `Piano`), nhấn `Tab` 2 lần qua nút **Clear** để quay lại **SoundFont Structure Tree**, rồi nhấn `Ctrl+A` để chỉ chọn tất cả các sample khớp từ khóa đó.

### 5.2 Tạo Instrument và gắn hàng loạt Sample

1. Nhấn `Ctrl+Shift+I` (**Authoring -> New Instrument**), nhập tên Instrument (tối đa 20 ký tự cho SF2) và nhấn Enter.
2. Quay lại cây (`F6` nếu cần), vào `Samples` và dùng `Space`, `Shift+Down` hoặc `Ctrl+A` đánh dấu toàn bộ Sample thuộc Instrument đó.
3. Mở **Authoring -> Bind Sample to Instrument...**, chọn Instrument đích rồi nhấn Enter. Toàn bộ Sample đã chọn được gắn thành các Zone chỉ trong một bước Undo.
4. Nếu bạn có nhiều sample ở các cao độ khác nhau, hãy bỏ đánh dấu cũ (`Escape`), chọn vào **Instrument** trên cây rồi chạy **Tools -> [Instrument] Auto key distribution** để tự chia `Key range` nối tiếp nhau từ phím 0 đến 127 theo `Root key`.

## Bước 6: Tinh chỉnh Generators, ADSR, Modulators và nghe thử

Chọn **Instrument** (để chỉnh mặc định chung cho **Global Zone**) hoặc chọn từng **Zone** con trên cây, rồi nhấn `F6` sang **Instrument and Preset Editor**:

- Để đổi tên Instrument, sửa ô **Element Name** và nhấn **Update Header**.
- Nhảy xuống **SF2 Generators Table**. Dùng `Up`/`Down` chọn tham số, nhấn `Enter` hoặc `F2` để mở hộp thoại nhập giá trị, nhấn `Delete` để xóa về mặc định `(unset)`. Sau khi đóng hộp thoại, tiêu điểm tự trả về đúng dòng cũ.

### Các tham số quan trọng nhất

| Tham số | Ý nghĩa và cách đặt thường dùng |
|---|---|
| `Loop playback` | **Bắt buộc đặt là `1` (Continuous Loop) hoặc `3` (Loop & Continue)** cho sample có loop; mặc định `0` chỉ phát một lần |
| `Key range` | Dải phím phát ra tiếng, nhập dạng `C2-C5` hoặc `36-72` |
| `Velocity range` | Dải lực đánh MIDI (`0-127`), dùng khi chia lớp nhẹ/mạnh |
| `Pan [-50;50]` | Vị trí trái/phải ở cấp Instrument; với sample stereo đặt Zone `_L` là `-50` và Zone `_R` là `50` |
| `Vol env attack (s)` | Độ trễ vào tiếng (`0.001` cho tiếng gõ/piano nảy, `0.2` đến `1.5` cho strings/pad êm) |
| `Vol env decay (s)` / `Vol env sustain (dB)` | Thời gian giảm về mức ngân và độ suy hao khi giữ phím |
| `Vol env release (s)` | Độ ngân sau khi nhả phím (nên đặt `0.3` đến `1.5` để tránh tiếng bị cắt cụt) |
| `Filter cutoff (Hz)` / `Filter resonance (dB)` | Lọc thông thấp làm ấm tiếng và tăng cộng hưởng |
| `Exclusive class` | Đặt cùng một số dương (ví dụ `1`) cho các tiếng trống tự ngắt nhau như Hi-Hat đóng và mở |
| `Attenuation (dB)` | Giảm âm lượng cho Zone hoặc Instrument quá to |

### Modulators và Nghe thử trực tiếp

- Nhấn `Ctrl+PageDown` để chuyển sang tab **Modulators**, nơi bạn có thể bấm **Add Modulator**, **Edit Modulator** (`Enter`/`F2`) hoặc **Remove Modulator** (`Delete`).
- Nhấn `F8` để bật/tắt **Live QWERTY Piano** (phím trắng `Z..M` và `Q..P`; phím đen `S,D,G,H,J` và `2,3,5,6,7,9,0`), hoặc nhấn `F9` nghe nốt tham chiếu. Nếu bị treo nốt, nhấn `F12` để tắt ngay toàn bộ âm thanh.

## Bước 7: Tạo Preset, gắn Instrument và Xuất tệp

1. Nhấn `Ctrl+Shift+P` (**Authoring -> New Preset**) và đặt tên Preset. Phần mềm tự động cấp cặp `Bank:Preset` trống tiếp theo.
2. Trên cây, đánh dấu một hoặc nhiều Instrument (`Space`, `Shift+Down` hoặc `Ctrl+A`) rồi mở **Authoring -> Bind Instrument to Preset...** để gắn vào Preset đích.
3. Nếu cần đổi số Bank hoặc Preset (ví dụ đặt Bank `128` cho bộ trống General MIDI), hãy chọn **Preset** trên cây, nhấn `F6`, sửa ô **Bank** (`0` đến `128`) và **Preset** (`0` đến `127`), rồi nhấn **Update Header**.
4. Chọn lại dòng gốc `SoundFont` trên cùng của cây và chạy các công cụ bảo trì nếu muốn:
   - **Tools -> [SoundFont] Remove unused elements**: xóa các Instrument và Sample thừa không được Preset nào tham chiếu.
   - **Tools -> [SoundFont] List presets**: xem bảng liệt kê toàn bộ Bank và Preset đã sắp xếp.
5. Nhấn `Ctrl+S` (**File -> Save SoundFont**) hoặc `Ctrl+Shift+S` (**File -> Save As / Export...**) để lưu ra `.sf2` (chuẩn không nén) hoặc `.sf3` (nén Ogg Vorbis nhẹ hơn), ngoài ra hỗ trợ xuất `.sfz`, `.dls` và `.csv`.
