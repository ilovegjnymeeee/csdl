# Tiến độ BTL EE4253 — Đề 08: TKB cá nhân & Cảnh báo trùng lịch

Theo mẫu `EE4253-PROJECT-PROGRESS` (v1.1.0).

| Mốc | Trạng thái | Bằng chứng | Ghi chú |
|---|---|---|---|
| M0 | Hoàn thành khung | `README.md` | Nhóm tự điền tên thành viên & phân công trước khi nộp |
| M1 | Đã soạn | `docs/requirements.md` | Actor, use case, bảng core/mở rộng, I/O từng chức năng |
| M2 | Đã soạn | `sql/06_test.sql` | Truy vấn JOIN, GROUP BY, LEFT JOIN, CTE đệ quy |
| M3 | Đã soạn | `docs/schema.md`, `sql/01–05` | Giữ nguyên `02_DDL.sql` & `03_largeRelationsInsertFile.sql`; 3 bảng mở rộng |
| M4 | Đã soạn | `docs/index_review.md`, `sql/04_extra_schema.sql` | 7 index + `EXPLAIN` + Windowing/Ranking |
| M5 | Đã soạn | `docs/transaction.md`, `src/plan.c` | Transaction 5 bước có `FOR UPDATE`, `COMMIT`/`ROLLBACK` |
| M6 | Đã soạn | `docs/schema.md` | Phân tích PK/FK/CHECK/FD/BCNF & bất thường dữ liệu nguồn |
| M7 | Đã soạn | `src/db.c`, `build.ps1`, `Makefile` | C11 + MySQL 8.4 C API + Prepared Statement |
| M8 | Đã soạn | `src/*.c`, `docs/tests.md` | Full CRUD `schedule_plan` & `course_schedule_note` |
| M9 | Đang kiểm thử | `sql/90_reset.sql`, `README.md` | Chờ chạy xác nhận thực tế SQL + app với `db.cnf` cục bộ |
| Final | Chờ bảo vệ | - | Chuẩn bị slide & chụp ảnh màn hình chạy thử |
