# Hướng dẫn chi tiết: Tạo bộ SoundFont từ đầu đến cuối bằng a11y soundfont

Tài liệu này hướng dẫn từng bước để bạn tự tạo một bộ SoundFont hoàn chỉnh (`.sf2` hoặc `.sf3`) bằng **a11y soundfont** hoàn toàn qua bàn phím và trình đọc màn hình NVDA.

Tài liệu liên quan: [Tài liệu Bắt đầu nhanh (Quick Start)](QUICKSTART.md) | [Hướng dẫn Tiếng Anh](GUIDE_EN.md).

## Định dạng tệp hỗ trợ

- **Mở hoặc Nhập (Open / Import)**: `.sf2`, `.sf3`, `.sfz`, `.dls`, `.sfArk`, GrandOrgue `.organ` và tệp âm thanh (`.wav`, `.flac`, `.ogg`).
- **Lưu hoặc Xuất (Save / Export)**: `.sf2` (không nén), `.sf3` (nén Ogg Vorbis), `.sfz`, `.dls` và `.csv`.

## Hiểu cấu trúc 3 tầng của SoundFont (SF2)

Mỗi tệp SoundFont hiển thị trong **SoundFont Structure Tree** theo 3 tầng từ gốc đến ngọn:

1. **Samples**: Các tệp âm thanh gốc dạng Mono hoặc cặp Stereo liên kết (`_L` / `_R`), lưu thông tin **Root Key** (nốt gốc), tần số lấy mẫu, độ lệch cent và điểm lặp (Loop). Cặp stereo liên kết hai chiều tự động gom dưới một nút cha **Stereo Group**.
2. **Instruments**: Tập hợp các **Zone** ghép Sample vào từng dải phím (`Key range`), dải lực đánh (`Velocity range`), kèm đường bao âm lượng (ADSR), bộ lọc (Filter), Pan, tinh chỉnh cao độ và chế độ lặp (`Loop playback`). Các cặp zone L/R của sample stereo trong Instrument tự động gom dưới một nút cha **Stereo Zone**.
3. **Presets**: Chương trình nhạc cụ gắn mã **Bank** (`0` đến `128`) và **Preset** (`0` đến `127`), chứa một hoặc nhiều lớp (**Layer**) trỏ tới các Instrument. Các phần mềm làm nhạc (DAW) và bộ phát MIDI bên ngoài sẽ gọi trực tiếp **Preset**.

## Bố cục cửa sổ và phím điều hướng chính

Cửa sổ chính chia làm 3 vùng truy cập nhanh bằng bàn phím:

1. **SoundFont Structure Tree** (bên trái): Gồm ô tìm kiếm **Filter Tree**, nút **Clear**, và cây thư mục. Tên phần tử luôn đứng đầu dòng để bạn nhấn chữ cái đầu nhảy nhanh. Nhấn `Enter` trên Sample, Instrument, Preset hoặc Zone để bật hoặc tắt nghe thử ngay.
2. **Editor Detail Pane** (bên phải): Tự động đổi giao diện theo mục đang chọn trên cây: **SoundFont Information**, **Sample Editor Pane**, hoặc **Instrument and Preset Editor** (gồm 2 tab **Generators** và **Modulators**).
3. **Audition Bar** (bên dưới): Gồm ô tick **Live QWERTY Piano (F8)**, ô chọn **Octave** (`0` đến `8`) và **Velocity** (`1` đến `127`). Thanh này còn có nút bật/tắt **Play Reference Note (F9)**, **Panic: Stop All Notes (F12)** và **Calibration Tone (A4)** (phát sóng chuẩn A4 để kiểm tra âm thanh và cao độ).

Nhấn `F6` (tiến) hoặc `Shift+F6` (lùi) bất cứ lúc nào để chuyển tiêu điểm vòng quanh 3 vùng này. Nhấn `Ctrl+Tab` hoặc `Ctrl+Shift+Tab` để chuyển giữa các tab SoundFont đang mở, `Ctrl+Z` / `Ctrl+Y` để Hoàn tác / Làm lại. Ở chế độ High Contrast của Windows, màu sắc giao diện tự động đồng bộ theo hệ thống.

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

1. Khi mở ứng dụng đã có sẵn tab `Untitled SoundFont` (nhấn `Ctrl+N` / **File -> New SoundFont** để mở thêm tab mới, hoặc `Ctrl+O` / **File -> Open SoundFont...** để mở tệp có sẵn).
2. Trên cây, chọn dòng gốc trên cùng (`SoundFont: Untitled SoundFont (...)`).
3. Nhấn `F6` để sang vùng **SoundFont Information**.
4. Nhập **SoundFont Title**, **Author / Engineer**, **Copyright**, **Product** và **Comments**.
5. Nhấn nút **Apply SoundFont Metadata**.

## Bước 3: Nhập tệp âm thanh gốc và Nhóm Sample Stereo

1. Nhấn `Ctrl+I` hoặc mở **Authoring -> Import Audio Samples...**.
2. Chọn một hoặc nhiều tệp `.wav`, `.flac` hoặc `.ogg` rồi xác nhận.
3. Quy tắc tự động khi nhập:
   - Tệp Mono tạo ra 1 Sample (tên tự cắt gọn tối đa 20 ký tự theo chuẩn SF2).
   - Tệp Stereo tự tách thành cặp `<tên>_L` (Left) và `<tên>_R` (Right) liên kết đôi với nhau, đồng thời gom thành **1 nút cha `<tên> (Stereo Group, ...)`** dưới nhánh `Samples` và đặt tiêu điểm ngay vào nhóm đó.
   - Nhấn `Mũi tên phải` (`Right Arrow`) trên nút **Stereo Group** để mở rộng ra 2 mục con `Left` và `Right` khi muốn kiểm tra riêng từng kênh.
   - Khi đứng ở nút cha **Stereo Group**, việc sửa thông số, nhích điểm loop, chạy **Auto-Loop**, **Auto-Tune Pitch**, **Trim Silence** hay **Normalize** đều tác động lên cả L và R. Các thao tác nhân bản (`Ctrl+D`), gắn vào Instrument hoặc xóa (`Delete`) cũng áp dụng cho cả hai kênh trong 1 bước Undo.

## Bước 4: Phân tích âm học, Auto-Tune Pitch và tạo Loop không cần nhìn

Mở nhánh `Samples` trên cây, chọn một Sample đơn hoặc nút cha **Stereo Group** rồi nhấn `F6` để sang **Sample Editor Pane**.

### 4.1 Phân tích âm học bằng chữ

1. Nhấn nút **Analyze Pitch & Levels**.
2. Di chuyển xuống ô đọc chỉ số **Non-Visual Acoustic Readout** để nghe NVDA đọc (tự động phân tích cả 2 kênh khi đang chọn Stereo Group):
   - **Duration**, **Sample Rate**, **Frames**: độ dài và tần số mẫu.
   - **Peak Level (dBFS)**, **RMS Level (dBFS)**, **Steady Loudness (LUFS)**: độ lớn âm lượng.
   - **Detected Pitch**: tên nốt ước lượng, tần số Hz, độ lệch cent và độ tin cậy (%).
   - **Attack Time (ms)**, **Spectral Centroid (Hz)**, **HNR (dB)**: đặc tính âm sắc và độ sạch hài âm.
   - **Loop Status**: vùng lặp, độ tương quan pha (Correlation) và mức nổ mối nối (**Seam Click dB**).

### 4.2 Auto-Tune Pitch, cao độ gốc, cắt khoảng lặng và chuẩn hóa âm lượng

1. Nhấn **Auto-Tune Pitch** (`Auto-Tune Root Key and Pitch`) để phần mềm tự động nhận diện cao độ và điền cả **Root Key** lẫn **Pitch Correction (cents)** (tự đồng bộ cả L và R cho Stereo Group).
2. Bạn cũng có thể tự nhập hoặc chỉnh tay **Sample Name**, **Sample Rate (Hz)**, **Root Key (e.g. C4 or 60)**, **Pitch Correction (cents)** rồi nhấn **Apply Changes**.
3. Sử dụng các nút xử lý nhanh khi cần:
   - **Trim Silence**: cắt khoảng lặng thừa ở đầu và đuôi sample.
   - **Normalize (-1 dBFS)**: đưa đỉnh âm lượng lên mức chuẩn.
   - Ngoài ra trong menu **Tools** có đầy đủ công cụ `[Sample]` như **Change volume**, **Balance stereo channels**, **Frequency filter**, **Transpose sample**, **Convert stereo to mono**, **Link stereo samples** và **Unlink stereo samples**.

### 4.3 Tạo vòng lặp (Loop) và Nghe thử bật/tắt tức thì

- Với tiếng gõ ngắn không ngân (Trống, Percussion, Pluck ngắn), giữ **Loop Start (frames)** và **Loop End (frames)** bằng `0` (Unlooped).
- Với tiếng cần giữ phím ngân dài (Piano, Strings, Organ, Kèn, Pad):
  1. Nhấn **Auto-Loop** để phần mềm tự tìm đoạn lặp khớp sóng.
  2. Nhấn **Audition Sample** hoặc **Audition Loop Seam** để nghe thử (tự phát stereo khi đang chọn Stereo Group). Khi đang phát, nhãn nút đổi thành **Stop Sample Audition** hoặc **Stop Loop Seam Audition**; bấm lại nút đó (hoặc bấm `F9` / `F12`) để dừng phát ngay lập tức.
  3. Nếu nghe thấy tiếng "tách/cạch", bấm lại **Analyze Pitch & Levels** để kiểm tra `Correlation` và `Seam Click`. Sau đó, dùng 4 nút **Loop Start -1**, **Loop Start +1**, **Loop End -1**, **Loop End +1** để nhích từng frame và nghe lại cho đến khi mượt.
  4. Với âm thanh khó lặp, có thể chạy thêm **Tools -> [Sample] Loop crossfade** để hòa trộn chéo trước điểm cuối loop.

## Bước 5: Chọn nhiều trên cây, tạo Instrument và Nhóm Stereo Zone

### 5.1 Phím tắt chọn nhiều mục trong SoundFont Structure Tree

Khi đứng trong cây, bạn vẫn di chuyển mũi tên `Up`/`Down` và nghe thử `F8`/`F9`/`Enter` bình thường, đồng thời có thể đánh dấu nhiều mục để thao tác hàng loạt:

| Phím trên Cây | Tác dụng |
|---|---|
| `Space` | Đánh dấu hoặc bỏ đánh dấu mục đang trỏ (gắn `, [Selected]` ở cuối nhãn và đọc tổng số đang chọn); di chuyển bằng `Up`/`Down` không làm mất các mục đã đánh dấu |
| `Shift+Up` / `Shift+Down` | Đánh dấu một dải liên tiếp các mục cùng nhóm |
| `Ctrl+A` | Đánh dấu toàn bộ các mục đang hiển thị trong nhóm hiện tại |
| `Escape` | Bỏ đánh dấu toàn bộ mục đang chọn nhiều |

Mẹo: Bạn có thể gõ từ khóa vào ô **Filter Tree** (ví dụ `Piano`), nhấn `Tab` 2 lần qua nút **Clear** để quay lại **SoundFont Structure Tree**, rồi nhấn `Ctrl+A` để chỉ chọn tất cả các mục khớp từ khóa đó. Khi xóa (`Delete`), tiêu điểm tự động chuyển sang mục kế cận còn lại.

### 5.2 Tạo Instrument, gắn Sample và Nhóm Stereo Zone

1. Nhấn `Ctrl+Shift+I` (**Authoring -> New Instrument**), nhập tên Instrument (tối đa 20 ký tự cho SF2) và nhấn Enter.
2. Quay lại cây (`F6` nếu cần), vào `Samples` và dùng `Space`, `Shift+Down` hoặc `Ctrl+A` đánh dấu các Sample hoặc **Stereo Group** thuộc Instrument đó.
3. Mở **Authoring -> Bind Sample to Instrument...**, chọn Instrument đích rồi nhấn Enter. Toàn bộ Sample đã chọn được gắn thành các Zone chỉ trong một bước Undo:
   - Sample Mono tạo thành Zone phẳng bình thường.
   - Cặp sample stereo tự động đặt Pan `-50%` (Left) và `+50%` (Right) và tự gom thành **1 nút cha `<tên> (Stereo Zone, Keys ..., Vel ...)`** bên trong Instrument (tiêu điểm tự nhảy thẳng vào nút Stereo Zone vừa tạo).
   - Nhấn `Mũi tên phải` (`Right Arrow`) trên nút **Stereo Zone** bất cứ lúc nào để mở rộng ra 2 zone con `Left` và `Right` nếu cần kiểm tra/chỉnh từng bên.
   - Nhấn `Ctrl+D` (`Edit -> Duplicate Selected`) trên **Stereo Zone** (hoặc Zone đơn, Sample, Stereo Sample Group, Instrument, Preset) để nhân bản nhanh trong 1 bước Undo (rất tiện khi tạo nhiều lớp Velocity cho cùng một cặp stereo).
4. Nếu bạn có nhiều sample ở các cao độ khác nhau, hãy nhấn `Escape` để bỏ đánh dấu cũ. Sau đó chọn vào **Instrument** trên cây rồi chạy **Tools -> [Instrument] Auto key distribution** để tự chia `Key range` từ phím 0 đến 127 theo `Root key`.

## Bước 6: Tinh chỉnh Generators đồng bộ, ADSR, Modulators và nghe thử

Trên cây, hãy chọn **Instrument** (chỉnh **Global Zone**), nút cha **Stereo Zone** (chỉnh đồng bộ L và R) hoặc một **Zone** con đơn lẻ. Tiếp theo nhấn `F6` để chuyển sang **Instrument and Preset Editor**:

- Để đổi tên Instrument, sửa ô **Element Name** và nhấn **Update Header**.
- Nhảy xuống **SF2 Generators Table**. Dùng `Up`/`Down` chọn tham số, nhấn `Enter` hoặc `F2` để mở hộp thoại nhập giá trị, nhấn `Delete` để xóa về mặc định `(unset)`. Sau khi đóng hộp thoại, tiêu điểm tự trả về đúng dòng cũ.

### Cơ chế chỉnh sửa đồng bộ trên nút cha Stereo Zone

- Khi chọn **Stereo Zone**, các tham số giống nhau giữa L và R hiển thị bình thường (như `Key range`, `Velocity range`). Chỉ cần sửa hoặc reset 1 lần sẽ cập nhật **cả 2 zone L và R trong 1 bước Undo (`Ctrl+Z`)** và cập nhật ngay nhãn trên cây.
- Các tham số có giá trị khác nhau giữa L và R (như `Pan`) hiển thị rõ là `Mixed (L: -50.000, R: 50.000)`. Khi bạn sửa `Key range`, `Velocity range`, ADSR hoặc Filter, giá trị `Pan` `-50` / `+50` vẫn được giữ nguyên. Nếu bạn mở một dòng đang `Mixed` rồi nhấn `OK` mà để trống ô nhập, phần mềm giữ nguyên giá trị `Mixed` để tránh xóa nhầm Pan. Nếu thực sự muốn reset cả hai bên, hãy nhấn `Delete` trực tiếp trên bảng.

### Các tham số quan trọng nhất

Bảng dưới đây liệt kê các tham số SF2 quan trọng cùng ý nghĩa và cách đặt thường dùng.

| Tham số | Ý nghĩa và cách đặt thường dùng |
|---|---|
| `Loop playback` | **Bắt buộc đặt là `1` (Continuous Loop) hoặc `3` (Loop & Continue)** cho sample có loop; mặc định `0` chỉ phát một lần |
| `Key range` | Dải phím phát ra tiếng, nhập dạng `C2-C5` hoặc `36-72` |
| `Velocity range` | Dải lực đánh MIDI (`0-127`), dùng khi chia lớp nhẹ/mạnh |
| `Pan [-50;50]` | Vị trí trái/phải ở cấp Instrument (`-50` cho Left, `50` cho Right) |
| `Vol env attack (s)` | Độ trễ vào tiếng (`0.001` cho tiếng gõ/piano nảy, `0.2` đến `1.5` cho strings/pad êm) |
| `Vol env decay (s)` / `Vol env sustain (dB)` | Thời gian giảm về mức ngân và độ suy hao khi giữ phím |
| `Vol env release (s)` | Độ ngân sau khi nhả phím (nên đặt `0.3` đến `1.5` để tránh tiếng bị cắt cụt) |
| `Filter cutoff (Hz)` / `Filter resonance (dB)` | Lọc thông thấp làm ấm tiếng và tăng cộng hưởng |
| `Exclusive class` | Đặt cùng một số dương (ví dụ `1`) cho các tiếng trống tự ngắt nhau như Hi-Hat đóng và mở |
| `Attenuation (dB)` | Giảm âm lượng cho Zone hoặc Instrument quá to |

### Modulators và Nghe thử trực tiếp

- Nhấn `Ctrl+PageDown` để chuyển sang tab **Modulators**, nơi bạn có thể bấm **Add Modulator**, **Edit Modulator** (`Enter`/`F2`) hoặc **Remove Modulator** (`Delete`). Khi đang chọn **Stereo Zone**, bảng Modulators hiển thị rõ trạng thái `[L+R]`, `[L only]`, `[R only]` hoặc `[L+R Mixed]` và đồng bộ thay đổi sang cả 2 bên trong 1 bước Undo.
- Nhấn `F8` để bật/tắt **Live QWERTY Piano** (phím trắng `Z..M` và `Q..P`; phím đen `S,D,G,H,J` và `2,3,5,6,7,9,0`), hoặc nhấn `F9` (hay `Enter` trong cây) để bật/tắt nốt tham chiếu. Nếu bị treo nốt, nhấn `F12` để tắt ngay toàn bộ âm thanh, hoặc bật **Calibration Tone (A4)** trên Audition Bar để kiểm tra cao độ chuẩn A4.

## Bước 7: Tạo Preset, gắn Instrument và Xuất tệp

1. Nhấn `Ctrl+Shift+P` (**Authoring -> New Preset**) và đặt tên Preset. Phần mềm tự động cấp cặp `Bank:Preset` trống tiếp theo.
2. Trên cây, đánh dấu một hoặc nhiều Instrument (`Space`, `Shift+Down` hoặc `Ctrl+A`) rồi mở **Authoring -> Bind Instrument to Preset...** để gắn vào Preset đích.
3. Nếu cần đổi số Bank hoặc Preset (ví dụ đặt Bank `128` cho bộ trống General MIDI), hãy chọn **Preset** trên cây và nhấn `F6`. Sau đó sửa ô **Bank** (`0` đến `128`), **Preset** (`0` đến `127`), rồi nhấn **Update Header**.
4. Chọn lại dòng gốc `SoundFont` trên cùng của cây và chạy các công cụ bảo trì trong menu **Tools** nếu muốn (như **Remove unused elements** hoặc **List presets**).
5. Nhấn `Ctrl+S` (**File -> Save SoundFont**) hoặc `Ctrl+Shift+S` (**File -> Save As / Export...**) để lưu ra `.sf2` hoặc `.sf3`, ngoài ra hỗ trợ xuất `.sfz`, `.dls` và `.csv`.

## Danh sách đầy đủ 19 công cụ trong menu Tools

Tất cả công cụ dưới đây nằm trong menu **Tools** và tự động hỗ trợ các mục đang đánh dấu nhiều hoặc đang chọn Stereo Group / Stereo Zone:

### Nhóm công cụ Sample (`[Sample]`)

Bảng dưới đây liệt kê tên và chức năng của từng công cụ trong nhóm `[Sample]`.

| Tên công cụ | Chức năng |
|---|---|
| `Auto loop` | Tự động tìm điểm bắt đầu và kết thúc vòng lặp mượt nhất |
| `Auto-tune pitch` | Tự động đo cao độ và đặt lại `Root Key` cùng `Pitch Correction (cents)` |
| `Trim silence` | Cắt khoảng lặng ở đầu và phần âm thanh thừa sau điểm cuối/loop |
| `Change volume` | Tăng/giảm gain theo dB, nhân hệ số, hoặc chuẩn hóa đỉnh âm lượng (Normalize) |
| `Loop crossfade` | Hòa trộn chéo vùng sóng trước điểm cuối loop để giảm tiếng nổ mối nối |
| `Transpose sample` | Dịch cao độ trực tiếp bằng resampling và cập nhật cao độ gốc cùng điểm loop |
| `Balance stereo channels` | Cân bằng âm lượng RMS giữa hai kênh Left và Right của cặp stereo |
| `Frequency filter` | Lọc thông cao (High-pass) hoặc thông thấp (Low-pass) |
| `Convert stereo to mono` | Trộn cặp stereo thành mono hoặc tách giữ 1 kênh và tự gộp zone trong Instrument |
| `Link stereo samples` | Ghép các sample L/R rời thành cặp stereo liên kết theo tên |
| `Unlink stereo samples` | Tách các sample stereo liên kết thành từng sample mono độc lập |

### Nhóm công cụ Instrument và Preset (`[Instrument]`)

Bảng dưới đây liệt kê tên, phạm vi chọn và chức năng của các công cụ trong nhóm `[Instrument]`.

| Tên công cụ | Phạm vi chọn | Chức năng |
|---|---|---|
| `Auto key distribution` | Instrument / Zone | Tự chia dải `Key range` cho các zone theo `Root key` |
| `Celeste tuning` | Instrument / Zone | Tinh chỉnh độ lệch pha (beats/s) tạo hiệu ứng celeste/chorus |
| `Change attenuation` | Instrument / Preset | Tăng/giảm mức suy hao âm lượng (dB) trên Instrument hoặc Preset |
| `Transpose instrument` | Instrument / Zone | Dịch cao độ gốc, fine/coarse tune và tùy chọn dịch cả `Key range` |
| `Duplicate divisions per key` | Instrument / Preset | Tách các zone/layer nhiều phím thành từng phím đơn lẻ giữ nguyên thông số |

### Nhóm công cụ bảo trì SoundFont (`[SoundFont]`)

Bảng dưới đây liệt kê tên, phạm vi chọn và chức năng của các công cụ bảo trì trong nhóm `[SoundFont]`.

| Tên công cụ | Phạm vi chọn | Chức năng |
|---|---|---|
| `Remove unused elements` | Dòng gốc SoundFont | Xóa các Instrument và Sample không còn được tham chiếu |
| `Remove modulators` | SoundFont, Instrument hoặc Preset | Xóa toàn bộ modulator tùy chỉnh trong phạm vi đang chọn |
| `List presets` | Dòng gốc SoundFont | Xuất danh sách Bank và Preset đã sắp xếp (văn bản hoặc CSV) |
