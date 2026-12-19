# Kịch bản kiểm thử (M8 / M9)

Chạy chương trình: `.\build\tkb_cli.exe db.cnf` (sau khi đã khôi phục CSDL từ `sql/01` → `sql/05`).

| # | Trường hợp kiểm thử | Menu | Đầu vào | Kết quả mong đợi |
|---|---|---|---|---|
| 1 | Đối chiếu dữ liệu gốc | `1` | `123` | `Wingb`, `Civil Eng.`, **13** bản ghi `takes` |
| 2 | SV tồn tại khác | `1` | `46260` | Hiển thị đúng tên và các lớp của SV `46260` |
| 3 | SV không tồn tại | `1` | `99999` | `(Khong co ban ghi nao.)`, không lỗi/crash |
| 4 | Nhập sai định dạng ID | `1` | `abc` / `123456` | `[LOI] Ma sinh vien khong hop le (chi gom 1-5 chu so).` |
| 5 | SQL Injection attempt | `1` | `' OR 1=1 --` | Bị chặn bởi validator và toàn bộ truy vấn dùng Prepared Statement |
| 6 | Menu ngoài phạm vi | - | `99` / `xyz` | Báo lựa chọn không hợp lệ, quay lại menu |
| 7 | TKB hợp nhất & lưới tuần | `2`, `3` | `123`, `Fall`, `2009` | Hiện `takes` (`486-1`, slot `K` chưa định nghĩa) + `plan` (`105-1` C, `304-1` H, `242-1` C) + đánh dấu `!` xung đột sáng Thứ 4 |
| 8 | Phát hiện `C ↔ H` | `7` | - | Trả về cặp `C`–`H` ngày `W` (`11:00-11:50` vs `10:00-12:30`) |
| 9 | Trùng lịch có sẵn trong `takes` | `12` | - | `SAME_SLOT`: 407 SV-kỳ (có thể nhiều cặp/SV), `TIME_OVERLAP`: 83 SV-kỳ (`C↔H`) |
| 10 | Trùng lịch giảng viên | `11` | - | Phát hiện GV `99052` kỳ `Spring 2008` (`237-1` & `158-2` đều slot `D`) |
| 11 | Thêm lớp đã có trong `takes` | `14` | `123`, `486`, `1`, `Fall`, `2009` | Trigger `trg_schedule_plan_bi` chặn với thông báo lỗi rõ ràng |
| 12 | Thêm lớp bị trùng khóa PK | `14` | `123`, `105`, `1`, `Fall`, `2009` | Lỗi MySQL 1062 (`Duplicate entry`), không crash |
| 13 | Thêm lớp không tồn tại (FK) | `14` | `123`, `999`, `1`, `Fall`, `2009` | Lỗi MySQL 1452 (vi phạm khóa ngoại FK) |
| 14 | Transaction ROLLBACK | `17` | `123`, `Fall`, `2009` | `[ROLLBACK]` do trùng lịch/chồng giờ (`105-1` C, `304-1` H, `242-1` C) |
| 15 | Transaction COMMIT | `17` | `123`, `Spring`, `2010` | `[COMMIT THANH CONG]`, `679-1` chuyển sang `takes` và `CONFIRMED` |
| 16 | Trigger log | `19` | `123` | Hiển thị `ADD`, `CONFLICT_DETECTED`, `CONFIRM`, `REMOVE` |
| 17 | CRUD ghi chú | `20` | SV `123`, môn `105` | Thêm → Xem → Sửa → Xóa hoạt động đầy đủ |
| 18 | Recursive CTE chống cycle | `21`, `23` | Môn `591` / toàn bảng | Trả về tiên quyết đa bậc & liệt kê chu trình `852↔133`, `864↔634` mà không lỗi `3636` |
| 19 | Windowing report | `26` | `2008` – `2010` | Top 3 lớp đông SV nhất mỗi kỳ kèm `DENSE_RANK()` và `SUM() OVER` |
| 20 | Thiếu file `db.cnf` | CLI | `.\build\tkb_cli.exe missing.cnf` | Báo không tìm thấy file cấu hình và thoát an toàn (exit code `1`) |
