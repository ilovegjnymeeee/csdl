# CHEATSHEET — TKB & Trùng lịch (`Q01`–`Q08`, Đề 08 EE4253)

Tra cứu gọn đúng những thứ cần dùng để tự code **8 nhiệm vụ TKB & trùng lịch** bằng SQL (MySQL 8.4) và C11 (`libmysql`), bám đúng quy định bài tập lớn EE4253.

---

## 1. Bảng & dữ liệu cần nhớ (`university_large` → `university_btl_nhomXX`)

> **Quy định schema:** Không thao tác trực tiếp trên schema tham chiếu `university_large`. Mỗi nhóm tạo schema riêng `university_btl_nhomXX` (viết thường, ví dụ `university_btl_nhom01`), nạp `02_DDL.sql` và `03_largeRelationsInsertFile.sql` nguyên trạng rồi dùng đúng tên schema này trong `team.json` và `db.cnf`.

| Bảng | Khóa chính | Cột chính |
|---|---|---|
| `student` | `(ID)` | `ID VARCHAR(5)`, `name`, `dept_name`, `tot_cred` |
| `course` | `(course_id)` | `course_id VARCHAR(8)`, `title`, `credits` |
| `section` | `(course_id, sec_id, semester, year)` | `semester VARCHAR(6)`, `year DECIMAL(4,0)`, `building`, `room_number`, `time_slot_id` |
| `time_slot` | `(time_slot_id, day, start_hr, start_min)` | `day` (`M,T,W,R,F`), `start_hr`, `start_min`, `end_hr`, `end_min` |
| `takes` | `(ID, course_id, sec_id, semester, year)` | `grade VARCHAR(2)` (có thể `NULL`) |

**Bẫy dữ liệu thật phải biết:**
- **Mốc chuẩn:** SV `'123'` = `Wingb`, đúng **`13`** dòng `takes`.
- **Chồng giờ khác mã slot:** `C` (M/W/F `11:00–11:50`) giao **`H`** (W `10:00–12:30`) vào sáng Thứ 4.
  - Có sẵn SV **`'46260'`** kỳ **`Fall 2009`** bị cả trùng slot (`105-1` & `242-1` đều `C`) lẫn chồng giờ (`304-1` slot `H`).
- **49/100 `section` thiếu định nghĩa trong `time_slot`** (mã `I..P` không có trong bảng `time_slot` — chỉ có `A..H`). → **Luôn dùng `LEFT JOIN time_slot`**!
- **Dữ liệu test đẹp cho SV `'123'`:**
  - `Fall 2009`: `takes` có `486-1` (slot `K`); lớp mở: `105-1` (`C`), `304-1` (`H`, **chồng giờ `C↔H`** với `105-1`), `242-1` (`C`, trùng `105-1`).
  - `Spring 2010`: `takes` có `493-1` (`H`); lớp mở: `679-1` (`D`, **không trùng**, tiện demo `COMMIT`).

---

## 2. Mẫu SQL đúng cho 8 nhiệm vụ

### Tạo schema riêng (`sql/01_create_database.sql`)
```sql
CREATE DATABASE university_btl_nhomXX
    CHARACTER SET utf8mb4;
USE university_btl_nhomXX;
```
> Thay `XX` bằng mã nhóm do giảng viên xác nhận. Không sửa `sql/02_DDL.sql` và `sql/03_largeRelationsInsertFile.sql`; chỉ chạy lại 2 tệp gốc trên CSDL mới (chúng có lệnh xóa dữ liệu trước khi nạp).

### Bảng mở rộng (`sql/04_extra_schema.sql`)
```sql
CREATE TABLE IF NOT EXISTS schedule_plan (
    student_id VARCHAR(5)   NOT NULL,
    course_id  VARCHAR(8)   NOT NULL,
    sec_id     VARCHAR(8)   NOT NULL,
    semester   VARCHAR(6)   NOT NULL,
    year       DECIMAL(4,0) NOT NULL,
    status     ENUM('PLANNED','CONFIRMED','CONFLICT','CANCELLED') NOT NULL DEFAULT 'PLANNED',
    note       VARCHAR(200) NULL,
    PRIMARY KEY (student_id, course_id, sec_id, semester, year),
    FOREIGN KEY (student_id) REFERENCES student(ID) ON DELETE CASCADE,
    FOREIGN KEY (course_id, sec_id, semester, year)
        REFERENCES section(course_id, sec_id, semester, year) ON DELETE CASCADE,
    CHECK (semester IN ('Fall','Winter','Spring','Summer')),
    CHECK (year > 1701 AND year < 2100)
) ENGINE=InnoDB;
```
> Bắt buộc khớp kiểu `semester VARCHAR(6)` và `year DECIMAL(4,0)` với `section` để tạo FK.

### `Q01` — Tìm lớp mở
```sql
SELECT s.course_id, s.sec_id, c.title, c.credits,
       s.time_slot_id, ts.day, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min
FROM section s
JOIN course c ON c.course_id = s.course_id
LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id
WHERE s.semester = ? AND s.year = ?
  AND (s.course_id LIKE ? OR c.title LIKE ?)
ORDER BY s.course_id, s.sec_id, FIELD(ts.day, 'M','T','W','R','F');
```

### `Q02` / `Q03` — TKB cá nhân hợp nhất (`takes` + `schedule_plan`)
```sql
SELECT 'TAKES' AS src, tk.course_id, tk.sec_id, c.title, c.credits,
       s.time_slot_id, ts.day, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min
FROM takes tk
JOIN section s ON s.course_id = tk.course_id AND s.sec_id = tk.sec_id
              AND s.semester = tk.semester   AND s.year = tk.year
JOIN course c  ON c.course_id = tk.course_id
LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id
WHERE tk.ID = ? AND tk.semester = ? AND tk.year = ?
UNION ALL
SELECT sp.status AS src, sp.course_id, sp.sec_id, c.title, c.credits,
       s.time_slot_id, ts.day, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min
FROM schedule_plan sp
JOIN section s ON s.course_id = sp.course_id AND s.sec_id = sp.sec_id
              AND s.semester = sp.semester   AND s.year = sp.year
JOIN course c  ON c.course_id = sp.course_id
LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id
WHERE sp.student_id = ? AND sp.semester = ? AND sp.year = ?
  AND sp.status IN ('PLANNED','CONFLICT')
ORDER BY FIELD(day,'M','T','W','R','F'), start_hr, start_min, course_id;
```

### `Q04` / `Q05` — Điều kiện phát hiện trùng lịch (cốt lõi!)
Hai khung giờ trùng nhau khi **cùng `time_slot_id`** HOẶC **cùng ngày và giao `[start, end)`**:
```sql
(s1.time_slot_id = s2.time_slot_id)
OR EXISTS (
    SELECT 1
    FROM time_slot t1
    JOIN time_slot t2 ON t1.day = t2.day
    WHERE t1.time_slot_id = s1.time_slot_id
      AND t2.time_slot_id = s2.time_slot_id
      AND (t1.start_hr * 60 + t1.start_min) < (t2.end_hr * 60 + t2.end_min)
      AND (t2.start_hr * 60 + t2.start_min) < (t1.end_hr * 60 + t1.end_min)
)
```
Khử cặp lặp `(A,B)` / `(B,A)` khi self-join (`Q05`):
```sql
AND (a.course_id < b.course_id OR (a.course_id = b.course_id AND a.sec_id < b.sec_id))
```

### `Q06` — CRUD `schedule_plan`
```sql
INSERT INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note)
VALUES (?, ?, ?, ?, ?, 'PLANNED', NULLIF(?, ''));

UPDATE schedule_plan SET status = ?, note = NULLIF(?, '')
WHERE student_id = ? AND course_id = ? AND sec_id = ? AND semester = ? AND year = ?;

DELETE FROM schedule_plan
WHERE student_id = ? AND course_id = ? AND sec_id = ? AND semester = ? AND year = ?;
```

### `Q07` — Đối chiếu kế hoạch & thống kê tải học theo ngày (`GROUP BY`)
```sql
SELECT COALESCE(ts.day, 'UNDEF') AS thu,
       u.src,
       COUNT(DISTINCT s.course_id, s.sec_id) AS so_lop,
       COUNT(ts.time_slot_id) AS so_buoi,
       SUM(c.credits) AS tong_tc
FROM (/* takes ('TAKES') UNION ALL schedule_plan PLANNED/CONFLICT */) u
JOIN section s ON s.course_id = u.course_id AND s.sec_id = u.sec_id
              AND s.semester = u.semester   AND s.year = u.year
JOIN course c  ON c.course_id = u.course_id
LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id
GROUP BY COALESCE(ts.day, 'UNDEF'), u.src
ORDER BY FIELD(thu, 'M','T','W','R','F','UNDEF'), u.src;
```
> `SUM(c.credits)` ở đây là tổng tín chỉ của các lớp có buổi học trong ngày (một môn học M/W/F sẽ xuất hiện ở cả 3 ngày). Khi cần tổng tín chỉ không lặp theo kỳ, tính trực tiếp trên bảng `u` trước khi `JOIN time_slot`.

### `Q08` — Transaction xác nhận vào `takes`
```sql
START TRANSACTION;
-- 1. Khoa dong ke hoach
SELECT COUNT(*) FROM schedule_plan
WHERE student_id = ? AND semester = ? AND year = ?
  AND status IN ('PLANNED','CONFLICT') FOR UPDATE;
-- 2. Kiem tra so cap trung (Q05) == 0; neu > 0 -> ROLLBACK;
-- 3. Ghi vao takes (neu lop da co trong takes se dinh loi 1062 -> ROLLBACK)
INSERT INTO takes (ID, course_id, sec_id, semester, year, grade)
SELECT student_id, course_id, sec_id, semester, year, NULL
FROM schedule_plan
WHERE student_id = ? AND semester = ? AND year = ? AND status = 'PLANNED';
-- 4. Cap nhat status = 'CONFIRMED'
UPDATE schedule_plan SET status = 'CONFIRMED'
WHERE student_id = ? AND semester = ? AND year = ? AND status = 'PLANNED';
COMMIT;
```

---

## 3. Mẫu C11 + MySQL 8.4 C API (`libmysql`)

### Kết nối từ `db.cnf`
```c
MYSQL *db = mysql_init(NULL);
if (!db) return NULL;
if (mysql_options(db, MYSQL_READ_DEFAULT_FILE, config_path) != 0 ||
    mysql_real_connect(db, NULL, NULL, NULL, NULL, 0, NULL, 0) == NULL) {
    fprintf(stderr, "Loi (%u): %s\n", mysql_errno(db), mysql_error(db));
    mysql_close(db);
    return NULL;
}
mysql_set_character_set(db, "utf8mb4");
```

### Prepared Statement (dùng `bool` trong MySQL 8.4, không dùng `my_bool`)
```c
MYSQL_STMT *st = mysql_stmt_init(db);
if (!st) {
    fprintf(stderr, "Init loi (%u): %s\n", mysql_errno(db), mysql_error(db));
    return -1;
}
if (mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0) {
    fprintf(stderr, "Prepare loi (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
    mysql_stmt_close(st);
    return -1;
}

/* Bind IN */
unsigned long len = (unsigned long)strlen(id);
MYSQL_BIND in[2] = {0};
in[0].buffer_type = MYSQL_TYPE_STRING; in[0].buffer = id; in[0].buffer_length = len; in[0].length = &len;
in[1].buffer_type = MYSQL_TYPE_LONG;   in[1].buffer = &year;
if (mysql_stmt_bind_param(st, in) != 0 || mysql_stmt_execute(st) != 0) {
    fprintf(stderr, "Execute loi (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
    mysql_stmt_close(st);
    return -1;
}

/* Bind OUT */
char col0[64];
unsigned long l0 = 0;
bool null0 = false, err0 = false;
MYSQL_BIND out[1] = {0};
out[0].buffer_type = MYSQL_TYPE_STRING; out[0].buffer = col0; out[0].buffer_length = sizeof(col0);
out[0].length = &l0; out[0].is_null = &null0; out[0].error = &err0;
mysql_stmt_bind_result(st, out);
mysql_stmt_store_result(st);

int rc;
while ((rc = mysql_stmt_fetch(st)) == 0 || rc == MYSQL_DATA_TRUNCATED) {
    col0[sizeof(col0) - 1] = '\0';
    printf("%s\n", null0 ? "-" : col0);
}
mysql_stmt_free_result(st);
mysql_stmt_close(st);
```

### Transaction trong C
```c
mysql_autocommit(db, 0);
if (co_loi_hoac_trung_lich) {
    mysql_rollback(db);
    mysql_autocommit(db, 1);
    return;
}
if (mysql_commit(db) != 0) mysql_rollback(db);
mysql_autocommit(db, 1);
```

### Đọc input an toàn (`fgets`)
```c
if (!fgets(buf, (int)sizeof(buf), stdin)) return 0;
buf[strcspn(buf, "\r\n")] = '\0';
```

---

## 4. Lỗi thường gặp
| Lỗi | Cách sửa |
|---|---|
| `1045 Access denied` | Kiểm tra `user`/`password` trong `db.cnf` |
| `1062 Duplicate entry` | Trùng khóa chính `(student_id, course_id, sec_id, semester, year)` |
| `1452 Cannot add child row` | `student_id` hoặc `section` không tồn tại |
| `1064 ... near 'DELIMITER //'` | Không chạy bằng extension SQL VS Code → dùng `mysql.exe` hoặc Workbench nút tia sét |
| `1146 Table doesn't exist` | Chưa chạy `02_DDL.sql` / `04_extra_schema.sql` hoặc sai tên `database` trong `db.cnf` |
| `unknown type name 'my_bool'` | Đổi sang `bool` (`#include <stdbool.h>`) |
| Thiếu `libmysql.dll` khi chạy `.exe` | Copy `libmysql.dll` vào cạnh `.exe` trong `build/` (hoặc chạy `Build-Windows.ps1` / `Run-Windows.ps1` với `w64devkit`) |

---

## 5. Checklist nộp bài (EE4253)

- **Gói nộp:** Thư mục `BTL_NhomXX/` nén thành `EE4253_BTL_NhomXX.zip` (chứa đúng 1 thư mục gốc `BTL_NhomXX`).
- **Tệp bắt buộc ở gốc `BTL_NhomXX/`:** `README.txt`, `REPORT.docx`, `slides.pptx` (tối đa **4 slide**, đồng thời nộp riêng), `team.json`, `member_work.csv`, `test_matrix.csv`, `db.cnf.example`.
- **Thư mục bắt buộc:** `sql/` (`01`–`06` đúng tên & thứ tự; `02`/`03` nguyên trạng), `src/*.c`, `include/*.h`, `evidence/team/`, `evidence/members/MSSV/`.
- **Tên schema đồng nhất:** `university_btl_nhomXX` trong `sql/01_create_database.sql`, `team.json`, `db.cnf.example`.
- **Không được nộp:** `db.cnf`, mật khẩu thật, file `.exe`/`.dll`, thư mục `build/`, tệp tạm.
- **CSV & đường dẫn:** Lưu UTF-8, phân cách dấu phẩy, không xuống dòng trong ô; dùng đường dẫn tương đối dấu `/` (vd `evidence/members/20260001/Q01_T01.png`).
- **Đóng góp & AI:** Mỗi thành viên phụ trách **1–2 truy vấn SQL chính** + chức năng C + ca thử + minh chứng (khớp giữa `REPORT.docx`, `member_work.csv`, `test_matrix.csv`). Khai báo sử dụng AI trong `REPORT.docx`.
- **Tự kiểm tra trước khi nén:**
  ```powershell
  .\04_Submission_Kit\Validate-Submission.ps1 -SubmissionPath .\BTL_NhomXX
  ```
  *(Sau khi `PASS`, vẫn phải tự tạo CSDL mới, chạy `01`→`06`, build & chạy thử chương trình C, rồi kiểm tra ZIP có đúng 1 thư mục gốc `BTL_NhomXX`.)*
