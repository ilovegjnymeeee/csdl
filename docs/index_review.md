# Phân tích Index & Kế hoạch thực thi (M4)

## 1. Danh sách chỉ mục được tạo (`sql/04_extra_schema.sql`)

| Bảng | Tên Index | Cột | Mục đích |
|---|---|---|---|
| `section` | `idx_section_sy_slot` | `(year, semester, time_slot_id)` | Tăng tốc tìm lớp mở & lọc trùng theo kỳ/năm/khung giờ |
| `section` | `idx_section_room_sy` | `(building, room_number, year, semester)` | Tăng tốc kiểm tra trùng lịch phòng học |
| `takes` | `idx_takes_id_sy` | `(ID, year, semester)` | Tăng tốc xem TKB cá nhân & phát hiện trùng lịch SV (30.000 dòng) |
| `takes` | `idx_takes_section` | `(course_id, sec_id, semester, year)` | Tăng tốc đếm sĩ số theo section (`v_section_enrollment`) |
| `teaches` | `idx_teaches_id_sy` | `(ID, year, semester)` | Tăng tốc xem lịch giảng dạy & phát hiện trùng lịch GV |
| `schedule_plan` | `idx_plan_student_sy` | `(student_id, year, semester, status)` | Tăng tốc lọc & khóa kế hoạch TKB của SV trong Transaction |
| `schedule_plan_log` | `idx_plan_log_student_time` | `(student_id, logged_at)` | Tăng tốc xem lịch sử thao tác mới nhất của SV |

## 2. Truy vấn kiểm tra bằng `EXPLAIN` (menu `28` hoặc `sql/06_test.sql`)

```sql
EXPLAIN SELECT * FROM takes WHERE ID = '123' AND year = 2009 AND semester = 'Fall';
EXPLAIN SELECT * FROM section WHERE year = 2009 AND semester = 'Fall' AND time_slot_id = 'C';
SHOW INDEXES FROM schedule_plan;
```

**Lưu ý theo bài giảng (Slide 10 — Indexing):**
- Tránh bọc cột có index trong hàm (ví dụ `WHERE TRIM(ID) = '123'`) vì MySQL sẽ không dùng được B-Tree index.
- Thứ tự cột trong composite index tuân theo *leftmost prefix rule* (`(year, semester, time_slot_id)` hỗ trợ lọc theo `year`, `(year, semester)`, hoặc cả 3 cột).
- Index giúp tăng tốc đọc (`SELECT`/`JOIN`) trên bảng lớn như `takes` (30.000 dòng) nhưng tốn thêm dung lượng lưu trữ và làm chậm nhẹ thao tác ghi (`INSERT`/`UPDATE`/`DELETE`).
