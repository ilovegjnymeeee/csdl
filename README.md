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

| Mã | Nhiệm vụ truy vấn SQL | Kỹ thuật SQL chính | Mức độ | Ca thử SQL (`Txx`) |
|---|---|---|---|---|
| **Q01** | **Tìm lớp học phần mở** theo học kỳ/năm (+ lọc mã môn/tên môn) | `SELECT` + `JOIN course` + `LEFT JOIN time_slot` + `LIKE` | Dễ | `T01`, `T02` |
| **Q02** | **Xem TKB cá nhân** (`takes` + `schedule_plan`) sắp xếp theo thứ & giờ học | `UNION ALL` + `LEFT JOIN time_slot` + `ORDER BY FIELD(...)` | Dễ | `T03`, `T04` |
| **Q03** | **Truy vấn dữ liệu lịch tuần** (Thứ 2 → Thứ 6, đánh dấu lớp thiếu slot `I..P`) | Tái dùng `Q02` / `v_student_timetable`, chuẩn hóa `day, start_hr, end_hr` | Dễ | `T05`, `T06` |
| **Q04** | **Kiểm tra trùng lịch trước khi thêm 1 lớp mới** (cùng `time_slot_id` hoặc chồng giờ `C↔H`) | `JOIN time_slot` với `t1.day = t2.day AND s1 < e2 AND s2 < e1` | Khó | `T07`, `T08` |
| **Q05** | **Liệt kê mọi cặp lớp bị trùng lịch** trong kỳ (`takes` ∪ `schedule_plan`) | CTE + self-join khử cặp lặp `(a < b)` | Khó | `T09`, `T10` |
| **Q06** | **CRUD kế hoạch TKB (`schedule_plan`)**: thêm / đổi trạng thái hoặc ghi chú / bỏ lớp | `INSERT`, `UPDATE`, `DELETE` + test lỗi `1062` / `1452` | Vừa | `T11`, `T12` |
| **Q07** | **Đối chiếu kế hoạch với `takes` & thống kê tải học theo ngày** | `LEFT JOIN`/`UNION` + `GROUP BY day` (`COUNT(DISTINCT ...)`, `SUM(credits)`) | Vừa-Khó | `T13`, `T14` |
| **Q08** | **Xác nhận xếp TKB vào `takes` (Transaction)** — chặn tuyệt đối nếu còn trùng lịch | `START TRANSACTION` → `FOR UPDATE` → check `Q05` = 0 → `INSERT takes` → `UPDATE` → `COMMIT`/`ROLLBACK` | Rất khó | `T15`, `T16` |

### Gợi ý gom 8 truy vấn SQL thành 4 gói việc (Đề 08 — chưa gán thành viên cụ thể)

> **Nguyên tắc:** Chỉ chia phần **SQL (`sql/01`–`06` + `Q01`–`Q08`)** thành **4 gói cân bằng** (mỗi gói gồm 2 truy vấn: 1 dễ/vừa + 1 khó, kèm phần SQL nền liên quan) để nhóm tự chọn hoặc bốc thăm.

| Gói việc | 2 truy vấn SQL chính (`sql/06_test.sql`) | Phần SQL nền đi kèm | Ca thử SQL (`Txx`) |
|---|---|---|---|
| **Gói 1** | **Q01** *(Dễ)* + **Q04** *(Khó)* | `sql/01_create_database.sql` + bảng `schedule_plan`, index trong `sql/04_extra_schema.sql` | Đối chiếu gốc + `T01`, `T02`, `T07`, `T08` |
| **Gói 2** | **Q02** *(Dễ)* + **Q05** *(Khó)* | View `v_student_timetable` + hàm `fn_slots_overlap()` trong `sql/04_extra_schema.sql` | `T03`, `T04`, `T09`, `T10` |
| **Gói 3** | **Q03** *(Dễ)* + **Q08** *(Rất khó)* | Trigger `BEFORE INSERT` (`sql/04_extra_schema.sql`) + ghép hoàn chỉnh `sql/06_test.sql` | `T05`, `T06`, `T15`, `T16` |
| **Gói 4** | **Q06** *(Vừa)* + **Q07** *(Vừa-Khó)* | Dữ liệu test mẫu `sql/05_extra_data.sql` + rà soát chạy lại toàn bộ `sql/01`→`06` | `T11`, `T12`, `T13`, `T14` |

> **Thứ tự phối hợp SQL:** Chốt trước `01`, `04` (bảng, index, view, `fn_slots_overlap`) và `05_extra_data.sql` để cả nhóm chạy & test `Q01`–`Q08` trên cùng dữ liệu chuẩn.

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
