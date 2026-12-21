# BTL EE4253 — Sắp xếp Thời khóa biểu & Xử lý Trùng lịch

Dự án C11 + MySQL 8.4 (nền `university_large`), tập trung **đúng 2 bài toán: sắp xếp thời khóa biểu (TKB) cá nhân và phát hiện/chặn trùng lịch**, chia gọn thành **8 nhiệm vụ truy vấn (`Q01`–`Q08`)**.

Tra cứu cú pháp SQL & MySQL C API: [CHEATSHEET.md](CHEATSHEET.md).  
Khung thuật toán gợi ý từng nhiệm vụ `Q01`–`Q08`: [ALGORITHM.md](ALGORITHM.md).

---

## 1. Cây thư mục source (đã tạo sẵn file rỗng)

```text
csdl/
├─ README.md                            # Tài liệu này
├─ CHEATSHEET.md                        # Cú pháp nhanh cho 8 nhiệm vụ TKB & trùng lịch
├─ db.cnf                               # Cấu hình cục bộ (KHÔNG nộp / KHÔNG commit)
├─ sql/
│  ├─ 01_create_database.sql            # USE university_large (hoặc tạo nếu chưa có)
│  ├─ 02_DDL.sql                        # Copy nguyên văn DDL.sql từ university.zip
│  ├─ 03_largeRelationsInsertFile.sql   # Copy nguyên văn largeRelationsInsertFile.sql
│  ├─ 04_extra_schema.sql               # Tạo bảng schedule_plan (+ index nếu cần)
│  ├─ 05_extra_data.sql                 # Seed dữ liệu test (ID thật, có ca trùng C↔H)
│  └─ 06_test.sql                       # Truy vấn test SV 123/13 takes + Q01..Q08
├─ include/
│  ├─ db.h                              # Kết nối db.cnf, validate input, helper lỗi
│  ├─ timetable.h                       # Khai báo Q01, Q02, Q03
│  ├─ conflict.h                        # Khai báo Q04, Q05
│  └─ plan.h                            # Khai báo Q06, Q07, Q08
├─ src/
│  ├─ main.c                            # Menu console & điều phối gọi hàm
│  ├─ db.c                              # Cài đặt kết nối db.cnf & input/validate
│  ├─ timetable.c                       # Cài đặt Q01, Q02, Q03
│  ├─ conflict.c                        # Cài đặt Q04, Q05
│  └─ plan.c                            # Cài đặt Q06, Q07, Q08
└─ evidence/
   ├─ team/                             # Minh chứng chung của nhóm
   └─ members/                          # Minh chứng từng MSSV (tạo thêm thư mục con)
```

> Khi đóng gói nộp bài (`EE4253_BTL_NhomXX.zip`), copy bổ sung các tệp hành chính từ `student_release/04_Submission_Kit/` và `02_Sample_Code/` (`README.txt`, `REPORT.docx`, `slides.pptx` ≤ 4 slide, `team.json`, `member_work.csv`, `test_matrix.csv`, `db.cnf.example`, `Build-Windows.ps1`, `Run-Windows.ps1`), **xóa `db.cnf` và `build/`**, rồi chạy `Validate-Submission.ps1`.

---

## 2. 8 nhiệm vụ truy vấn (`Q01`–`Q08`)

**Bảng sử dụng:**
- **Core (không sửa):** `student`, `course`, `section`, `time_slot`, `takes`.
- **Mở rộng (`sql/04_extra_schema.sql`):** `schedule_plan(student_id, course_id, sec_id, semester, year, status, note)` — PK 5 cột, FK về `student` và `section`.

| Mã | Phụ trách | Nhiệm vụ truy vấn | SQL chính | Hàm C gợi ý | File | Ca thử (`Txx`) |
|---|---|---|---|---|---|---|
| **Q01** | **TV1** | **Tìm lớp học phần mở** theo học kỳ/năm (+ lọc mã môn/tên môn) để chọn xếp TKB | `SELECT` + `JOIN course` + `LEFT JOIN time_slot` | `tt_search_sections()` | `src/timetable.c` | `T01`, `T02` |
| **Q02** | **TV1** | **Xem TKB cá nhân** (`takes` + `schedule_plan`) sắp xếp theo thứ & giờ học | `UNION ALL` + `JOIN` + `ORDER BY FIELD(day,...), start_hr, start_min` | `tt_show_student_timetable()` | `src/timetable.c` | `T03`, `T04` |
| **Q03** | **TV2** | **Sắp xếp & hiển thị lưới TKB tuần** (Thứ 2 → Thứ 6 theo khung giờ, đánh dấu buổi trùng) | Tái dùng truy vấn Q02, gom vào mảng lưới `grid[gio][thu]` trong C | `tt_show_weekly_grid()` | `src/timetable.c` | `T05`, `T06` |
| **Q04** | **TV2** | **Kiểm tra trùng lịch trước khi thêm 1 lớp mới** cho sinh viên (cùng `time_slot_id` hoặc chồng giờ `C↔H`) | `JOIN time_slot` với điều kiện `t1.day = t2.day AND s1 < e2 AND s2 < e1` | `cf_check_new_section()` | `src/conflict.c` | `T07`, `T08` |
| **Q05** | **TV3** | **Liệt kê mọi cặp lớp bị trùng lịch** trong kỳ của sinh viên (gồm cả `takes` và `schedule_plan`) | Self-join tập lớp `(takes ∪ schedule_plan)` với điều kiện khử cặp lặp | `cf_list_student_conflicts()` | `src/conflict.c` | `T09`, `T10` |
| **Q06** | **TV3** | **CRUD kế hoạch TKB (`schedule_plan`)**: thêm / đổi trạng thái hoặc ghi chú / bỏ lớp | `INSERT`, `UPDATE`, `DELETE` bằng Prepared Statement | `pl_add()`, `pl_update()`, `pl_remove()` | `src/plan.c` | `T11`, `T12` |
| **Q07** | **TV4** | **Đối chiếu kế hoạch với `takes` & thống kê tải học theo ngày** | `LEFT JOIN`/`UNION` + `GROUP BY day` (`COUNT`, `SUM(credits)`) | `pl_compare_with_takes()`, `pl_stats_by_day()` | `src/plan.c` | `T13`, `T14` |
| **Q08** | **TV4** | **Xác nhận xếp TKB vào `takes` (Transaction)** — chặn tuyệt đối nếu còn trùng lịch | `START TRANSACTION` → `FOR UPDATE` → check Q05 = 0 → `INSERT takes` → `UPDATE schedule_plan` → `COMMIT` / `ROLLBACK` | `pl_confirm_schedule()` | `src/plan.c` | `T15`, `T16` |

### Phân công chi tiết cho nhóm 4 thành viên (Đề 08)

Mỗi thành viên sở hữu **2 truy vấn chính** (SQL + hàm C + ca kiểm thử + minh chứng trong `evidence/members/<MSSV>/` + khai báo trong `member_work.csv`) và 1 phần đầu mối chung (cả nhóm đều phải hiểu luồng chung khi vấn đáp):

| Thành viên | 2 truy vấn chính | Đầu mối phần việc chung | Minh chứng (`evidence/members/<MSSV>/`) |
|---|---|---|---|
| **TV1** | `Q01` + `Q02` | Hạ tầng C (`db.h/c`, `main.c`) & Schema (`01_create_database.sql`, `04_extra_schema.sql`) | `Q01_T01`, `Q01_T02`, `Q02_T03`, `Q02_T04` |
| **TV2** | `Q03` + `Q04` | Dữ liệu test (`05_extra_data.sql`), script build/run & tổng hợp `test_matrix.csv` | `Q03_T05`, `Q03_T06`, `Q04_T07`, `Q04_T08` |
| **TV3** | `Q05` + `Q06` | Tổng hợp `06_test.sql` & biên tập `REPORT.docx` | `Q05_T09`, `Q05_T10`, `Q06_T11`, `Q06_T12` |
| **TV4** | `Q07` + `Q08` | Hồ sơ nộp (`README.txt`, `team.json`, `member_work.csv`, `slides.pptx` ≤ 4 slide) & chạy `Validate-Submission.ps1` | `Q07_T13`, `Q07_T14`, `Q08_T15` (`ROLLBACK`), `Q08_T16` (`COMMIT`) |

> **Lưu ý phối hợp phụ thuộc:** TV2 hoàn thành sớm `Q04` (`cf_check_new_section`) để TV3 gọi trong `Q06` (`pl_add`); TV3 hoàn thành sớm `Q05` (`cf_list_student_conflicts`) để TV4 gọi trong `Q08` (`pl_confirm_schedule`). Khi đóng gói nộp bài, dùng schema riêng `university_btl_nhomXX` theo quy cách môn học.

---

## 3. Thứ tự code & kiểm tra nhanh

1. **SQL trước:** Copy nguyên văn `DDL.sql` → `sql/02_DDL.sql` và `largeRelationsInsertFile.sql` → `sql/03_largeRelationsInsertFile.sql`. Tự viết `01`, `04`, `05`, `06`.
   - Đối chiếu dữ liệu gốc: SV `'123'` = `Wingb`, đúng **`13`** bản ghi `takes`.
   - Chạy file SQL có `DELIMITER` bằng `mysql.exe` (không chạy qua extension SQL của VS Code):
     ```powershell
     & "D:\Apps\MySQL\mysql-8.4.11-winx64\bin\mysql.exe" -u root -p -e "SOURCE E:/Documents/csdl/sql/04_extra_schema.sql; SOURCE E:/Documents/csdl/sql/05_extra_data.sql; SOURCE E:/Documents/csdl/sql/06_test.sql;"
     ```
2. **Code `db.h` / `db.c`:** Kết nối MySQL đọc từ `db.cnf` (`MYSQL_READ_DEFAULT_FILE`), helper đọc input (`fgets`), validate ID/semester/year.
3. **Code lần lượt:** `Q01` → `Q02` → `Q03` → `Q04` → `Q05` → `Q06` → `Q07` → `Q08`. Mọi input người dùng đi qua Prepared Statement (`mysql_stmt_*`).
4. **Biên dịch & chạy (Windows + GCC có sẵn):**
   ```powershell
   New-Item -ItemType Directory -Force build | Out-Null
   gcc -std=c11 -Wall -Wextra -Iinclude -I"D:\Apps\MySQL\mysql-8.4.11-winx64\include" src\*.c -L"D:\Apps\MySQL\mysql-8.4.11-winx64\lib" -lmysql -o build\tkb_cli.exe
   Copy-Item "D:\Apps\MySQL\mysql-8.4.11-winx64\lib\libmysql.dll" build\ -Force
   .\build\tkb_cli.exe db.cnf
   ```
   *(Nếu nộp bài theo bộ `w64devkit`, dùng `Build-Windows.ps1` và `Run-Windows.ps1` của môn học.)*
5. **Chụp minh chứng** trong `evidence/` cho cả ca thành công, ca không có dữ liệu, ca nhập sai, ca **trùng lịch `C↔H`** và cặp ca **`COMMIT` / `ROLLBACK`** của `Q08`.
