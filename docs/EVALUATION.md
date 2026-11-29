# Đánh giá thuật toán bằng dữ liệu công khai

Chưa cần tự thu và gắn nhãn dữ liệu để có số liệu ban đầu: bộ **Wallhack1.8k** (ESP32, CSI thô I/Q, 100 gói/giây, có nhãn)
được phát lại qua **chính mã firmware** (`csi_core.h` + `csi_math.h`, biên dịch trên máy tính bằng `tests/stubs/`).

```bash
./scripts/eval_dataset.sh      # tải ~135 MB vào data/ (không đưa vào repo), biên dịch, chạy, in bảng bên dưới
```

## Dữ liệu
- Strohmayer & Kampel, *Wallhack1.8k*, [Zenodo 13950918](https://zenodo.org/records/13950918). ESP32, 100 gói/giây, định dạng
  `CSI_DATA` giống luồng thô của firmware này (cặp `[I, R]` int8).
- 4 kịch bản: **LOS** (hành lang 18 m) và **NLOS** (5 phòng liền nhau, ngăn bởi 4 tường gạch dày 25 cm), mỗi kịch bản có 2 hệ ăng-ten (BQ, PIFA).
- Nhãn theo **từng file**: `b1` = không có người (~10 phút), `w1-5` = đi bộ, `ww1-5` = đi bộ + vẫy tay (~2 phút mỗi file).
- Giấy phép: trang Zenodo ghi CC-BY 4.0 nhưng phần mô tả yêu cầu *chỉ dùng nghiên cứu phi thương mại* và trích dẫn bài báo của tác giả. Vì vậy
  dữ liệu **không** được chép vào repo; script chỉ tải về `data/` (đã gitignore).

## Quy trình đo
1. `b1.csv`: hiệu chỉnh 5 giây như trên board → sàn nhiễu; phần còn lại cho tỉ lệ báo nhầm.
2. Mỗi file đi bộ: đường nền mới, **cùng sàn** của `b1`, bỏ 10 giây đầu.
3. "Thời gian báo" tính theo `detected` của firmware (có trễ và giữ 0,8 s). AUC đo độ tách giữa tỉ lệ `ratio` của phòng trống và lúc đi bộ (0,5 = không tách, 1 = tách hoàn toàn).

## Kết quả (cấu hình firmware hiện tại: ngưỡng 1,8×, nhả 1,45×)
| Scenario | Empty: floor | Empty: false-alarm time | Empty: false events/h | Walking: detected time | Walking+arm-wave: detected time | AUC walking | AUC walking+arm |
|---|---|---|---|---|---|---|---|
| LOS BQ | 0.2054 | 0.0 % | 0 | 46.4 % | 45.8 % | 0.898 | 0.812 |
| LOS PIFA | 0.1054 | 0.0 % | 0 | 36.2 % | 41.1 % | 0.940 | 0.950 |
| NLOS BQ | 0.1829 | 0.0 % | 0 | 0.3 % | 3.0 % | 0.657 | 0.688 |
| NLOS PIFA | 0.1158 | 6.0 % | 202 | 27.7 % | 28.1 % | 0.763 | 0.762 |

Threshold sweep on the smoothed ratio (no hysteresis/hold): false-alarm % of empty samples / walking samples above it

| Scenario | 1.3 | 1.4 | 1.5 | 1.6 | 1.8 (firmware) |
|---|---|---|---|---|---|
| LOS BQ | 0.8 / 50.4 | 0.1 / 40.3 | 0.0 / 32.2 | 0.0 / 26.0 | 0.0 / 17.1 |
| LOS PIFA | 5.4 / 73.0 | 1.1 / 54.8 | 0.2 / 37.9 | 0.0 / 25.3 | 0.0 / 12.0 |
| NLOS BQ | 0.5 / 5.2 | 0.2 / 2.9 | 0.0 / 1.5 | 0.0 / 0.9 | 0.0 / 0.4 |
| NLOS PIFA | 14.9 / 47.1 | 8.7 / 35.0 | 4.6 / 25.5 | 2.3 / 17.5 | 0.5 / 7.3 |

## Đọc kết quả thế nào
- **Phòng trống gần như không báo nhầm** (0 % ở 3/4 kịch bản; NLOS PIFA ~6 %).
- **Ngưỡng 1,8× bỏ sót nhiều** khi người ở xa: LOS báo được ~36-46 % thời gian đi bộ, NLOS BQ (qua 4 tường) gần như không thấy.
- AUC 0,90-0,95 ở LOS cho thấy tín hiệu **có phân tách**; hạ ngưỡng xuống 1,4-1,5× tăng độ nhạy đáng kể với báo nhầm ≤ 1 % ở LOS BQ,
  nhưng ở PIFA và NLOS báo nhầm tăng nhanh. Không có một ngưỡng chung cho mọi kịch bản.

## Giới hạn của phép đo này (nói thẳng)
- Đây là **kịch bản tầm xa** (phát và thu cách nhau cả hành lang, người đi giữa), khó hơn nhiều so với board đặt trên bàn. Con số không phải độ chính xác của sản phẩm.
- Nhãn theo file: lúc người đi xa, quay đầu hoặc ở sát đầu hành lang vẫn tính là "có chuyển động", nên "thời gian báo" thấp hơn một phần là do nhãn thô.
- Phần cứng, ăng-ten và vị trí khác board của dự án. **Không đổi ngưỡng trong firmware dựa trên bảng này.**
- Công dụng đúng: (1) kiểm thử hồi quy khi sửa thuật toán, (2) so các đặc trưng mới (phương sai, tương quan) trước khi thử trên board, (3) minh hoạ trong báo cáo.
  Số đo cuối cùng vẫn phải từ board của bạn (xem `docs/TESTING.md`).
