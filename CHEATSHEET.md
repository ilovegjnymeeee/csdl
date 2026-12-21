# CHEATSHEET — TKB & Trùng lịch (`Q01`–`Q08`)

Tra cứu gọn đúng những thứ cần dùng để tự code **8 nhiệm vụ TKB & trùng lịch** bằng SQL (MySQL 8.4) và C11 (`libmysql`).

---

## 1. Bảng & dữ liệu cần nhớ trong `university_large`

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

### `Q07` — Thống kê tải học theo ngày (`GROUP BY`)
```sql
SELECT COALESCE(ts.day, 'UNDEF') AS thu,
       COUNT(DISTINCT s.course_id, s.sec_id) AS so_lop,
       SUM(c.credits) AS tong_tc
FROM (/* takes UNION ALL schedule_plan PLANNED/CONFLICT */) u
JOIN section s ON s.course_id = u.course_id AND s.sec_id = u.sec_id
              AND s.semester = u.semester   AND s.year = u.year
JOIN course c  ON c.course_id = u.course_id
LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id
GROUP BY COALESCE(ts.day, 'UNDEF');
```

### `Q08` — Transaction xác nhận vào `takes`
```sql
START TRANSACTION;
-- 1. Khoa dong ke hoach
SELECT COUNT(*) FROM schedule_plan
WHERE student_id = ? AND semester = ? AND year = ?
  AND status IN ('PLANNED','CONFLICT') FOR UPDATE;
-- 2. Kiem tra so cap trung (Q05) == 0; neu > 0 -> ROLLBACK;
-- 3. Ghi vao takes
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
mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql));

/* Bind IN */
unsigned long len = (unsigned long)strlen(id);
MYSQL_BIND in[2] = {0};
in[0].buffer_type = MYSQL_TYPE_STRING; in[0].buffer = id; in[0].buffer_length = len; in[0].length = &len;
in[1].buffer_type = MYSQL_TYPE_LONG;   in[1].buffer = &year;
mysql_stmt_bind_param(st, in);
mysql_stmt_execute(st);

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
| Thiếu `libmysql.dll` khi chạy `.exe` | Copy `libmysql.dll` vào cạnh `.exe` trong `build/` |
