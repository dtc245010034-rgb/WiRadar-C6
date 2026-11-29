# Thiết kế: sửa hiệu chỉnh khởi động của radar (phương án A2)

Trạng thái: **chờ duyệt** (chưa có code nào được sửa).

## Ý định và lý do
Phát lại bộ dữ liệu công khai Wallhack1.8k qua mã firmware thật (`docs/EVALUATION.md`) cho thấy:
- Đường nền khởi tạo từ **một gói nhiễu** rồi mới hội tụ (3-10 s), đúng lúc firmware đo sàn nhiễu trong 5 s hiệu chỉnh.
  Sàn đo ra gấp tới 2,7 lần mức ổn định (NLOS BQ), nên ngưỡng 1,8× bỏ sót gần hết chuyển động.
- Cơ chế "sàn trôi chậm" thêm ở Đợt 2 làm giảm độ nhạy và tăng báo nhầm (NLOS PIFA 0,3 % lên 6 % thời gian).
- Đặc trưng hiện tại (độ lệch so với đường nền) đã tốt: AUC 0,89-0,998. Đặc trưng khác (phương sai, tương quan) kém hơn.

## Mục tiêu
1. Đường nền khởi tạo bằng **trung bình dần** của các gói đầu (tốc độ cập nhật = max(0,003, 1/(n+1))).
2. **Bỏ** cơ chế sàn trôi (`csi_adapt_floor`, `calFloor`, `quietSince`, `lastAdapt`).
3. Chờ **3 giây** cho đường nền hội tụ rồi mới đo sàn nhiễu 5 giây (khởi động 8 s thay vì 5 s; bộ đếm "Calibrating" tính đủ 8 s).
4. Cập nhật test (`tests/test_csi_math.cpp`), chạy lại `scripts/eval_dataset.sh`, cập nhật `docs/EVALUATION.md` và `docs/ARCHITECTURE.md`.

## Tiêu chí chấp nhận
- CI xanh (hai sketch biên dịch, test toán, công cụ phát lại biên dịch).
- Trên bộ dữ liệu, không kịch bản nào có thời gian báo thấp hơn bản hiện tại; kịch bản LOS BQ không có báo nhầm trong phòng trống; NLOS BQ vượt 20 % thời gian báo.
- Định dạng dòng `STATE`, API web và giao diện không đổi.

## Không làm (non-goals)
Nhịp thở, đếm người, khoảng cách, cử chỉ, BLE, Zigbee; đổi ngưỡng 1,8× / 1,45×; ngưỡng theo MAD (phương án B).

## Điều tránh (anti-goals)
Làm kém kịch bản tốt (LOS) để cải thiện kịch bản xấu; đổi giao thức serial làm hỏng `radar_viewer.py`; tăng tải CPU trong callback CSI.

## Ràng buộc
Không có board để thử: chỉ kiểm bằng CI và dữ liệu công khai (tầm xa, phần cứng khác). Cần đo lại trên board của dự án (`docs/TESTING.md`).

## Các phương án đã xét
| | Nội dung | Kết quả trên dữ liệu | Quyết định |
|---|---|---|---|
| A1 | Nền trung bình dần + bỏ sàn trôi | thời gian báo 50 / 12 / 26 / 13 % | Chưa chọn |
| **A2** | **A1 + chờ 3 s trước khi đo sàn** | **61 / 13 / 37 / 28 %** | **Người dùng chọn** |
| B | A2 + ngưỡng median + k·MAD | LOS tốt hơn, NLOS kém hơn | Loại (kết quả lẫn lộn) |

## Các quyết định của tôi (người dùng chưa xác nhận)
- Kịch bản mục tiêu giả định: **một phòng, board trong tầm nhìn thẳng**.
- Thời gian chờ 3 s lấy từ thử nghiệm (3 s tốt hơn 0 s; chưa thử các giá trị khác).
- Tốc độ cập nhật nền ổn định giữ 0,003/gói như cũ.

## Để người xây quyết định
Cách cài `1/(n+1)` bằng số nguyên (chia số nguyên ở những gói đầu, rồi chuyển sang dịch bit); tên hằng số `WARMUP_SECONDS`.
