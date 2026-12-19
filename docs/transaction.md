# Thiết kế Transaction nhiều bước & Kịch bản ROLLBACK (M5)

## 1. Nghiệp vụ
**Xác nhận kế hoạch TKB cá nhân (`schedule_plan`) vào bảng đăng ký chính thức (`takes`)** trong cùng một `(student_id, semester, year)`.

Tất cả các bước phải thành công cùng nhau (Atomicity), đảm bảo dữ liệu nhất quán (Consistency) — không để xảy ra tình trạng đã `INSERT` vào `takes` nhưng chưa `UPDATE` trạng thái `schedule_plan` hoặc đăng ký bị trùng lịch/thiếu tiên quyết.

## 2. Cài đặt tại cả SQL & C
- Trong SQL: Stored Procedure `sp_confirm_plan_transaction` (`sql/04_extra_schema.sql`).
- Trong C: hàm `pl_confirm_transaction` (`src/plan.c`, menu `17`) sử dụng trực tiếp:
  1. `mysql_autocommit(db, 0)` (bắt đầu transaction).
  2. `SELECT COUNT(*) FROM schedule_plan ... WHERE status IN ('PLANNED','CONFLICT') FOR UPDATE` (khóa dòng, tránh ghi đè đồng thời). Nếu `= 0` → `ROLLBACK`.
  3. `SELECT fn_count_student_conflicts(id, sem, year)`. Nếu `> 0` → `ROLLBACK` (phát hiện cả trùng cùng slot lẫn chồng giờ `C ↔ H`).
  4. `SELECT SUM(fn_missing_prereq_count(id, course_id)) ...`. Nếu `> 0` → `ROLLBACK`.
  5. `INSERT INTO takes (ID, course_id, sec_id, semester, year, grade) SELECT ... WHERE status = 'PLANNED'`. Lỗi SQL → `ROLLBACK`.
  6. `UPDATE schedule_plan SET status = 'CONFIRMED' ... WHERE status = 'PLANNED'` (Trigger `trg_schedule_plan_au` tự động ghi log `CONFIRM` trong cùng transaction). Lỗi SQL → `ROLLBACK`.
  7. `mysql_commit(db)` và khôi phục `mysql_autocommit(db, 1)`.

## 3. Kịch bản kiểm thử COMMIT & ROLLBACK

| Kịch bản | Input | Kỳ vọng |
|---|---|---|
| **ROLLBACK do trùng lịch & thiếu tiên quyết** | SV `123`, `Fall`, `2009` | Bước 2 phát hiện xung đột (`105-1` slot `C`, `304-1` slot `H`, `242-1` slot `C`) → `ROLLBACK`, `takes` không bị thêm dòng nào |
| **ROLLBACK do không có dữ liệu** | SV `123`, `Summer`, `2005` | Bước 1 thấy 0 mục `PLANNED/CONFLICT` → `ROLLBACK`, báo rõ lý do |
| **COMMIT thành công** | SV `123`, `Spring`, `2010` | `679-1` (slot `D`) không trùng `493-1` (slot `H`), không thiếu tiên quyết → `INSERT` vào `takes`, `UPDATE` thành `CONFIRMED`, ghi log `CONFIRM`, `COMMIT` |
| **ROLLBACK do lỗi khóa trùng** | Thêm lại `679-1` sau khi đã `CONFIRMED` | Trigger `trg_schedule_plan_bi` chặn ngay với `SIGNAL SQLSTATE '45000'` |
