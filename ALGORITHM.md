# Khung thuật toán gợi ý tự code — SQL & C (`Q01`–`Q08`)

File này đưa **luồng thuật toán + vài dòng code mồi (có `TODO`)** cho **cả phần SQL (`sql/01`–`06`) lẫn phần C (`src/*.c`)** để bạn tự triển khai.

```mermaid
flowchart LR
    S["SQL: 01 -> 06"] --> Q["Truy van Q01 - Q08"]
    Q --> C["C: db.c -> timetable.c / conflict.c / plan.c"]
    C --> M["main.c (Menu)"]
```

## Phân công Giai đoạn 1: Code SQL trước (Nhóm 4 người — Đề 08)

> **Lưu ý:** Giai đoạn 1 chia **100% phần SQL (`sql/01`–`06` và `Q01`–`Q08`)** cho 4 thành viên làm và test xong trên MySQL trước. **Phần code C (Phần B) sẽ chia ở Giai đoạn 2** sau khi SQL đã chạy chuẩn.

| Thành viên | Truy vấn SQL chính (`sql/06_test.sql`) | Phần SQL nền phụ trách (`sql/01`, `04`, `05`, `06`) | Ca kiểm thử SQL (`Txx`) |
|---|---|---|---|
| **TV1** | `Q01`, `Q02` | `01_create_database.sql` + bảng `schedule_plan`, index, view `v_student_timetable` (`04_extra_schema.sql`) | Đối chiếu gốc + `T01`–`T04` |
| **TV2** | `Q03`, `Q04` | Hàm `fn_slots_overlap()` (`04_extra_schema.sql`) + dữ liệu test `05_extra_data.sql` | `T05`–`T08` |
| **TV3** | `Q05`, `Q06` | Trigger `BEFORE INSERT` (`04_extra_schema.sql`) + ghép hoàn chỉnh `06_test.sql` | `T09`–`T12` |
| **TV4** | `Q07`, `Q08` | Chạy kiểm tra toàn bộ `01`→`06` (reset/re-run sạch không lỗi) + lưu minh chứng SQL | `T13`–`T16` |

> **Thứ tự thực hiện SQL:** **TV1** & **TV2** hoàn thành `01`, `04` (bảng, hàm, view) và `05` (dữ liệu test) trước để **TV3** & **TV4** có sẵn dữ liệu chạy `Q05`–`Q08`.

---

# PHẦN A — Khung thuật toán code SQL (`sql/`)

## A1. `sql/01_create_database.sql` *(Đầu mối: TV1)*
- **Thuật toán:** dùng thẳng **`university_large`** (chỉ tạo nếu chưa có; nếu máy đã có sẵn dữ liệu thì bỏ qua chạy lại `02` và `03`).
```sql
CREATE DATABASE IF NOT EXISTS university_large
    CHARACTER SET utf8mb4;
USE university_large;
```

## A2. `sql/02_DDL.sql` & `sql/03_largeRelationsInsertFile.sql`
- Copy **nguyên văn** từ `university.zip`, **không chỉnh sửa**.

## A3. `sql/04_extra_schema.sql` (Thiết kế bảng, hàm, view, trigger)
> **Chia nhỏ phần `04_extra_schema.sql`:** **TV1** viết mục 1, 2, 4 (bảng + index + view); **TV2** viết mục 3 (`fn_slots_overlap`); **TV3** viết mục 5 (trigger `BEFORE INSERT`).
Thứ tự nên viết:
1. **Bảng `schedule_plan`:**
   - Thuật toán chọn khóa: 1 SV không được xếp trùng cùng 1 `(course_id, sec_id, semester, year)` → dùng **PK 5 cột**.
   - Khớp kiểu dữ liệu với `section` (`semester VARCHAR(6)`, `year DECIMAL(4,0)`) để tạo FK thành công.
   - Ràng buộc `status` bằng `ENUM('PLANNED','CONFIRMED','CONFLICT','CANCELLED')`.
   ```sql
   CREATE TABLE IF NOT EXISTS schedule_plan (
       student_id VARCHAR(5) NOT NULL,
       /* TODO: course_id, sec_id, semester, year, status, note */
       PRIMARY KEY (student_id, course_id, sec_id, semester, year)
       /* TODO: 2 FOREIGN KEY (student, section) + CHECK semester/year */
   ) ENGINE=InnoDB;
   ```
2. **Index tăng tốc (Slide 10):**
   - Lọc bảng lớn `takes` (30.000 dòng) theo `(ID, year, semester)`.
   - Lọc `section` theo `(year, semester, time_slot_id)`.
   ```sql
   CREATE INDEX idx_takes_id_sy     ON takes (ID, year, semester);
   CREATE INDEX idx_section_sy_slot ON section (year, semester, time_slot_id);
   ```
3. **Hàm kiểm tra chồng giờ `fn_slots_overlap(slot1, slot2)` (dùng lại cho Q04, Q05, Q08):**
   - **Thuật toán:**
     1. Nếu `slot1 IS NULL` hoặc `slot2 IS NULL` → `RETURN 0`.
     2. Nếu `slot1 = slot2` → `RETURN 1` (trùng cùng mã slot, kể cả slot `I..P` chưa định nghĩa trong `time_slot`!).
     3. Ngược lại: `JOIN time_slot t1, t2` theo `t1.day = t2.day`, quy đổi giờ sang phút (`hr * 60 + min`), kiểm tra giao nhau `s1 < e2 AND s2 < e1`. Có ít nhất 1 dòng → `RETURN 1`, ngược lại `0`.
   ```sql
   DELIMITER //
   CREATE FUNCTION fn_slots_overlap(p_s1 VARCHAR(4), p_s2 VARCHAR(4))
   RETURNS TINYINT
   READS SQL DATA
   BEGIN
       DECLARE v_cnt INT DEFAULT 0;
       /* TODO: xu ly NULL va truong hop p_s1 = p_s2 */
       SELECT COUNT(*) INTO v_cnt
       FROM time_slot t1 JOIN time_slot t2 ON t1.day = t2.day
       WHERE t1.time_slot_id = p_s1 AND t2.time_slot_id = p_s2
         AND /* TODO: (s1 < e2) AND (s2 < e1) */;
       RETURN IF(v_cnt > 0, 1, 0);
   END //
   DELIMITER ;
   ```
4. **View `v_student_timetable` (tái dùng cho Q02, Q03, Q07):**
   - Ghép `takes` (`source = 'TAKES'`) và `schedule_plan` (`status IN ('PLANNED','CONFLICT')`) bằng `UNION ALL`, rồi `JOIN section`, `JOIN course`, **`LEFT JOIN time_slot`** (để không mất 49 section thiếu `I..P`).
5. **Trigger `BEFORE INSERT` trên `schedule_plan` (tùy chọn nhưng rất ăn điểm):**
   - **Thuật toán:**
     1. Nếu `(NEW.student_id, course_id, sec_id, semester, year)` đã có trong `takes` → `SIGNAL SQLSTATE '45000'`.
     2. Đếm số lớp trong `takes` hoặc `schedule_plan` có `fn_slots_overlap(slot_cu, slot_moi) = 1`.
     3. Nếu `> 0` → `SET NEW.status = 'CONFLICT';`.

## A4. `sql/05_extra_data.sql` (Dữ liệu test có chủ đích) *(Đầu mối: TV2)*
- **Thuật toán chọn dữ liệu mẫu** (chỉ dùng ID có sẵn trong `university_large`, dùng `INSERT IGNORE` để chạy lại không lỗi):
  - 1 cặp lớp **chồng giờ `C↔H`**: SV `'123'`, `Fall 2009`, thêm `105-1` (`C`) và `304-1` (`H`).
  - 1 lớp **trùng cùng slot `C`**: SV `'123'`, `Fall 2009`, thêm `242-1` (`C`).
  - 1 lớp **sạch (không trùng)** để test `COMMIT`: SV `'123'`, `Spring 2010`, thêm `679-1` (`D`) — không trùng `493-1` (`H`) đang có trong `takes`.
```sql
INSERT IGNORE INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note)
VALUES ('123', '105', '1', 'Fall', 2009, 'PLANNED', 'Test slot C');
/* TODO: them 304-1 (Fall 2009), 242-1 (Fall 2009), 679-1 (Spring 2010) */
```

## A5. `sql/06_test.sql` — Thuật toán SQL cho `Q01`–`Q08` *(Đầu mối ghép file: TV3; mỗi thành viên tự viết phần truy vấn của mình)*
1. **Đối chiếu gốc (bắt buộc — Phần chung):**
   ```sql
   SELECT ID, name, dept_name FROM student WHERE ID = '123';
   SELECT COUNT(*) FROM takes WHERE ID = '123';  -- ky vong: 13
   ```
2. **[TV1] Q01 (Tìm lớp mở):** `section JOIN course LEFT JOIN time_slot` → lọc `semester`, `year`, `course_id/title LIKE '%tu_khoa%'` → sắp theo mã môn, lớp, thứ (`FIELD(day,'M','T','W','R','F')`).
3. **[TV1] Q02 (TKB cá nhân):** lọc từ `v_student_timetable` theo `student_id, semester, year` → `ORDER BY FIELD(day,...), start_hr IS NULL, start_hr, start_min`.
4. **[TV2] Q03 (Dữ liệu cho lưới tuần):** dùng chính kết quả Q02 (trả `day, start_hr, end_hr, course_id, sec_id, src`), C sẽ gom vào mảng 2 chiều.
5. **[TV2] Q04 (Check 1 lớp mới trước khi thêm):**
   - Lấy `v_new_slot` của lớp mới từ `section`.
   - `UNION ALL` giữa `takes` và `schedule_plan` (loại trừ chính lớp mới) → lọc `fn_slots_overlap(s.time_slot_id, v_new_slot) = 1`.
   - Dùng `CASE WHEN s.time_slot_id = v_new_slot THEN 'SAME_SLOT' ELSE 'TIME_OVERLAP' END`.
6. **[TV3] Q05 (Tất cả cặp trùng của SV trong kỳ):**
   - Tạo CTE `stu_secs` = `takes UNION ALL schedule_plan(PLANNED/CONFLICT)` trong kỳ.
   - Self-join `stu_secs a JOIN stu_secs b` với điều kiện **khử cặp lặp & tự so sánh**:
     `(a.course_id < b.course_id OR (a.course_id = b.course_id AND a.sec_id < b.sec_id))`.
   - Lọc `WHERE fn_slots_overlap(a.time_slot_id, b.time_slot_id) = 1`.
   ```sql
   WITH stu_secs AS (
       /* TODO: SELECT tu takes UNION ALL SELECT tu schedule_plan */
   )
   SELECT a.course_id, a.sec_id, b.course_id, b.sec_id
   FROM stu_secs a JOIN stu_secs b
     ON (a.course_id < b.course_id OR (a.course_id = b.course_id AND a.sec_id < b.sec_id))
   WHERE /* TODO: dieu kien trung slot hoac giao [start, end) */;
   ```
7. **[TV3] Q06 (CRUD `schedule_plan`):** thử đủ `INSERT` → `UPDATE` → `DELETE` và 1 ca lỗi trùng PK (`1062`) / 1 ca sai FK (`1452`).
8. **[TV4] Q07 (Đối chiếu & thống kê `GROUP BY`):**
   - Đối chiếu: `schedule_plan LEFT JOIN takes` (`UNION` với `takes LEFT JOIN schedule_plan WHERE sp.student_id IS NULL`).
   - Thống kê tải học theo ngày: `FROM v_student_timetable ... GROUP BY COALESCE(day, 'UNDEF')` với `COUNT(DISTINCT course_id, sec_id)` và `SUM(credits)`.
9. **[TV4] Q08 (Transaction `COMMIT`/`ROLLBACK`):**
   - Chạy `START TRANSACTION` → `SELECT ... FOR UPDATE` → kiểm tra Q05 `== 0` (nếu `> 0` → `ROLLBACK`!) → `INSERT INTO takes ... SELECT ...` → `UPDATE schedule_plan SET status = 'CONFIRMED' ...` → `COMMIT`.
   - Test trên **2 ca**: SV `'123'` `Fall 2009` (**phải `ROLLBACK`**) và SV `'123'` `Spring 2010` (**phải `COMMIT`**).

> **Lưu ý khi chạy SQL có `DELIMITER //`:** chạy bằng `mysql.exe` (`SOURCE E:/.../04_extra_schema.sql;`) hoặc nút **tia sét** trong MySQL Workbench, không chạy qua extension SQL cắt câu theo dấu `;`.

---

# PHẦN B — Khung thuật toán code C (`include/`, `src/`) *(Giai đoạn 2 — chia sau khi xong SQL)*

> **Ghi chú:** Phần C bên dưới là tài liệu tham khảo trước cho **Giai đoạn 2**; chưa phân công cố định cho đến khi nhóm chạy thông toàn bộ phần SQL (`Phần A`).

## 0. Nền tảng chung (`include/db.h`, `src/db.c`, `src/main.c`)

### Các bước
1. `db_connect(config_path)`: kiểm tra file tồn tại (`fopen`) → `mysql_init` → `mysql_options(..., MYSQL_READ_DEFAULT_FILE, config_path)` → `mysql_real_connect(..., NULL, ...)` → `mysql_set_character_set("utf8mb4")`.
2. `doc_dong(prompt, buf, sz)`: dùng `fgets`, xả phần thừa nếu dòng dài, cắt `\r\n`.
3. Hàm validate đầu vào (trước khi chạm SQL):
   - `id`: 1–5 chữ số (`isdigit`).
   - `semester`: đúng 1 trong `Fall | Winter | Spring | Summer`.
   - `year`: `1702 <= year <= 2099`.
4. `main()`: đọc `config = (argc >= 2) ? argv[1] : "db.cnf"` → gọi `db_connect` → vòng lặp menu `0..8` gọi hàm tương ứng → `mysql_close(db)`.

### Dòng code gợi ý
```c
/* Kiem tra ma SV/GV: 1-5 chu so */
bool hop_le_id(const char *s) {
    size_t n = strlen(s);
    if (n == 0 || n > 5) return false;
    for (size_t i = 0; i < n; ++i)
        if (!isdigit((unsigned char)s[i])) return false;
    return true;
}

/* Chuan hoa dong nhap tu fgets */
buf[strcspn(buf, "\r\n")] = '\0';
```

---

## Q01 — Tìm lớp học phần mở (`src/timetable.c`: `tt_search_sections`)

- **Input:** `semester`, `year`, `keyword` (có thể rỗng → lấy tất cả).
- **Output:** Bảng lớp mở gồm `course_id`, `sec_id`, `title`, `credits`, `time_slot_id`, `day`, `gio_hoc`.
- **Thuật toán:**
  1. Nhập và validate `semester`, `year`; nhập `keyword` (cho phép Enter rỗng).
  2. Ghép wildcard **trong C**: `snprintf(pattern, sizeof(pattern), "%%%s%%", keyword);`.
  3. Chuẩn bị Prepared Statement (`JOIN course`, `LEFT JOIN time_slot` để không mất 49 section thiếu `I..P`).
  4. Bind 4 tham số `(semester, year, pattern, pattern)` → `execute` → `store_result` → lặp `fetch` in bảng (nếu 0 dòng thì báo `"Khong tim thay lop nao"`).
  5. `mysql_stmt_close(st)`.
- **Dòng code gợi ý:**
  ```c
  char pattern[80];
  snprintf(pattern, sizeof(pattern), "%%%s%%", keyword);
  /* TODO: prepare SQL co WHERE s.semester=? AND s.year=? AND (s.course_id LIKE ? OR c.title LIKE ?) */
  /* TODO: bind 4 tham so, execute, fetch & in bang */
  ```

---

## Q02 — Xem TKB cá nhân (`src/timetable.c`: `tt_show_student_timetable`)

- **Input:** `student_id`, `semester`, `year`.
- **Output:** Danh sách lớp từ `takes` (nhãn `TAKES`) + `schedule_plan` (`PLANNED`/`CONFLICT`), sắp xếp theo thứ (`M,T,W,R,F`) rồi giờ bắt đầu.
- **Thuật toán:**
  1. Validate `student_id`, `semester`, `year`.
  2. Viết truy vấn `UNION ALL` giữa `takes` và `schedule_plan` (lọc `status IN ('PLANNED','CONFLICT')`), đều `LEFT JOIN time_slot`.
  3. Sắp xếp: `ORDER BY FIELD(day,'M','T','W','R','F'), start_hr IS NULL, start_hr, start_min, course_id`.
  4. Bind **6 tham số** (`id, sem, year` cho vế 1 và lặp lại `id, sem, year` cho vế 2).
  5. Lặp `fetch`: nếu `day` là `NULL` thì in `"CHUA_DINH_NGHIA"` thay vì crash hoặc bỏ dòng.
- **Dòng code gợi ý:**
  ```c
  /* Ghi nho: UNION ALL co 2 menh de WHERE -> bind du 6 tham so */
  /* TODO: in [TAKES] / [PLANNED] / [CONFLICT] va dinh dang HH:MM-HH:MM */
  printf("%02d:%02d-%02d:%02d", sh, sm, eh, em);
  ```

---

## Q03 — Lưới TKB tuần Thứ 2 → Thứ 6 (`src/timetable.c`: `tt_show_weekly_grid`)

- **Input:** `student_id`, `semester`, `year`.
- **Output:** Bảng lưới 10 khung giờ (`08:00` → `17:00`) × 5 ngày (`M, T, W, R, F`), đánh dấu ô bị trùng.
- **Thuật toán:**
  1. Khởi tạo mảng rỗng `char grid[10][5][64] = {{{0}}};` và chuỗi `unscheduled` cho lớp thiếu `time_slot`.
  2. Chạy lại truy vấn của **Q02**.
  3. Với mỗi dòng kết quả:
     - Đổi `day` → chỉ số cột `di` (`M=0, T=1, W=2, R=3, F=4`); không hợp lệ thì nối vào `unscheduled` rồi `continue`.
     - Chạy `for (h = start_hr; h <= end_hr; ++h)` (giới hạn `8..17`), tính chỉ số hàng `bi = h - 8`.
     - Nếu ô `grid[bi][di]` đang rỗng → ghi nhãn `T:105-1` (takes) hoặc `P:105-1` (plan).
     - Nếu ô **đã có nội dung** → nối thêm `"!"` hoặc đổi thành cảnh báo trùng `[TRUNG!]`.
  4. In header Thứ 2–6 và vòng lặp `bi = 0..9` in từng dòng giờ.
  5. Nếu `unscheduled` không rỗng → in thêm dòng liệt kê lớp chưa có khung giờ.
- **Dòng code gợi ý:**
  ```c
  static int day_to_col(const char *d) {
      if (strcmp(d, "M") == 0) return 0;
      if (strcmp(d, "T") == 0) return 1;
      if (strcmp(d, "W") == 0) return 2;
      if (strcmp(d, "R") == 0) return 3;
      if (strcmp(d, "F") == 0) return 4;
      return -1;
  }
  /* TODO: lap for (h = start_hr; h <= end_hr; ++h) va danh dau neu grid[h-8][di] != "" */
  ```

---

## Q04 — Kiểm tra trùng lịch khi thêm 1 lớp mới (`src/conflict.c`: `cf_check_new_section`)

- **Input:** `student_id`, `course_id`, `sec_id`, `semester`, `year`.
- **Output:** Danh sách các lớp hiện có (trong `takes` hoặc `schedule_plan`) bị trùng với lớp mới; trả về số lượng trùng (`int`).
- **Thuật toán:**
  1. Validate 5 tham số.
  2. Lấy `time_slot_id` của lớp mục tiêu (nếu không tìm thấy `section` → báo lỗi `"Lop khong ton tai"` và trả `-1`).
  3. **Kiểm tra sớm:** nếu lớp mục tiêu đã có đúng trong `takes` → báo trùng đăng ký chính thức.
  4. Truy vấn tập `(takes ∪ schedule_plan PLANNED/CONFLICT)` của SV trong cùng `(semester, year)`, loại trừ chính lớp `(course_id, sec_id)`.
  5. Lọc bằng điều kiện trùng:
     - **Trùng cùng slot:** `existing.time_slot_id = target_slot` (`SAME_SLOT`).
     - **Chồng giờ khác mã slot (VD: `C↔H`):** tồn tại cặp dòng trong `time_slot` cùng `day` và `start1 < end2 AND start2 < end1` (`TIME_OVERLAP`).
  6. Đếm và in từng lớp xung đột, trả `conflict_count` để **Q06/Q08 tái sử dụng**!
- **Dòng code gợi ý:**
  ```c
  /* Cong thuc kiem tra giao nhau 2 khoang phut trong ngay [s1, e1) va [s2, e2) */
  int s1 = h1_s * 60 + m1_s, e1 = h1_e * 60 + m1_e;
  int s2 = h2_s * 60 + m2_s, e2 = h2_e * 60 + m2_e;
  bool overlap = (day1 == day2) && (s1 < e2) && (s2 < e1);
  ```

---

## Q05 — Liệt kê toàn bộ cặp lớp trùng lịch trong kỳ (`src/conflict.c`: `cf_list_student_conflicts`)

- **Input:** `student_id`, `semester`, `year`.
- **Output:** Tất cả cặp `(lớp 1, lớp 2, loại trùng SAME_SLOT/TIME_OVERLAP)` và tổng số cặp trùng (trả về `int` cho **Q08** gọi lại!).
- **Thuật toán:**
  1. Dùng CTE (hoặc subquery) gom tập `stu_secs = takes ∪ schedule_plan(PLANNED/CONFLICT)` của SV trong kỳ.
  2. Self-join `stu_secs a JOIN stu_secs b` với điều kiện **khử cặp lặp & tự so sánh**:
     `(a.course_id < b.course_id OR (a.course_id = b.course_id AND a.sec_id < b.sec_id))`.
  3. Áp dụng cùng điều kiện trùng khung giờ như **Q04** (phân biệt `SAME_SLOT` vs `TIME_OVERLAP` bằng `CASE WHEN`).
  4. In danh sách các cặp và trả về số dòng `conflict_pairs`.
- **Dòng code gợi ý:**
  ```sql
  /* Khung WHERE trong SQL self-join */
  WHERE (a.course_id < b.course_id OR (a.course_id = b.course_id AND a.sec_id < b.sec_id))
    AND (a.time_slot_id = b.time_slot_id OR EXISTS (
        SELECT 1 FROM time_slot t1 JOIN time_slot t2 ON t1.day = t2.day
        WHERE t1.time_slot_id = a.time_slot_id AND t2.time_slot_id = b.time_slot_id
          AND (t1.start_hr*60+t1.start_min) < (t2.end_hr*60+t2.end_min)
          AND (t2.start_hr*60+t2.start_min) < (t1.end_hr*60+t1.end_min)
    ))
  ```

---

## Q06 — CRUD kế hoạch TKB (`src/plan.c`: `pl_add`, `pl_update`, `pl_remove`)

- **Thuật toán 3 thao tác:**
  1. **`pl_add` (`INSERT`):**
     - Nhập `student_id, course_id, sec_id, semester, year, note`.
     - Gọi `cf_check_new_section()` (**Q04**) để biết lớp có xung đột không → nếu có, đặt `status = "CONFLICT"` và in cảnh báo (vẫn lưu vào kế hoạch để SV thấy lịch xung đột trên lưới Q03, hoặc cho SV chọn `y/n` có lưu không!).
     - Thực thi `INSERT INTO schedule_plan ...` bằng Prepared Statement.
     - Bắt lỗi cụ thể: `1062` (đã có trong kế hoạch), `1452` (SV hoặc `section` không tồn tại).
  2. **`pl_update` (`UPDATE`):**
     - Nhập khóa 5 cột + trạng thái mới (`PLANNED` / `CANCELLED`) + `note`.
     - Chặn người dùng tự set `CONFIRMED` (chỉ **Q08** mới được phép).
     - Kiểm tra `mysql_stmt_affected_rows(st)` (`0` → báo không tìm thấy dòng).
  3. **`pl_remove` (`DELETE`):**
     - Nhập khóa 5 cột → `DELETE FROM schedule_plan WHERE ...`.
     - In số dòng đã xóa từ `mysql_stmt_affected_rows(st)`.
- **Dòng code gợi ý:**
  ```c
  if (mysql_stmt_execute(st) != 0) {
      unsigned int err = mysql_stmt_errno(st);
      if (err == 1062)      puts("Da ton tai lop nay trong schedule_plan.");
      else if (err == 1452) puts("Sinh vien hoac lop hoc phan khong ton tai.");
      else                  fprintf(stderr, "Loi SQL (%u): %s\n", err, mysql_stmt_error(st));
  }
  ```

---

## Q07 — Đối chiếu `schedule_plan` với `takes` & thống kê theo ngày (`src/plan.c`)

- **Hai hàm nhỏ dùng chung `student_id`, `semester`, `year`:**
  1. **`pl_compare_with_takes()`**:
     - Vế 1: `schedule_plan LEFT JOIN takes` → cho biết mỗi lớp trong kế hoạch là `DA_CO_TRONG_TAKES` hay `CHUA_DANG_KY`.
     - `UNION` vế 2: `takes LEFT JOIN schedule_plan ... WHERE sp.student_id IS NULL` → lớp `CHI_CO_TRONG_TAKES`.
  2. **`pl_stats_by_day()`**:
     - Dùng `takes UNION ALL schedule_plan(PLANNED/CONFLICT)` → `JOIN course` → `LEFT JOIN time_slot` → `GROUP BY COALESCE(ts.day, 'UNDEF')`.
     - Tính `COUNT(DISTINCT course_id, sec_id)` (số lớp) và `SUM(credits)` (tổng tín chỉ) từng ngày.
- **Dòng code gợi ý:**
  ```sql
  SELECT COALESCE(ts.day, 'UNDEF') AS thu,
         COUNT(DISTINCT u.course_id, u.sec_id) AS so_lop,
         SUM(c.credits) AS tong_tc
  FROM (/* Q02 subquery */) u
  JOIN course c USING (course_id)
  LEFT JOIN time_slot ts ON ts.time_slot_id = u.time_slot_id
  GROUP BY COALESCE(ts.day, 'UNDEF');
  ```

---

## Q08 — Xác nhận xếp TKB vào `takes` (Transaction `COMMIT`/`ROLLBACK`) (`src/plan.c`: `pl_confirm_schedule`)

- **Input:** `student_id`, `semester`, `year`.
- **Thuật toán 5 bước nguyên tử:**
  1. Tắt autocommit: `mysql_autocommit(db, 0);`.
  2. **Bước 1 (Khóa dòng):** `SELECT COUNT(*) FROM schedule_plan ... WHERE status IN ('PLANNED','CONFLICT') FOR UPDATE`. Nếu `== 0` → `ROLLBACK` + bật lại autocommit + return.
  3. **Bước 2 (Chặn trùng lịch):** gọi logic **Q05** đếm cặp trùng trên `(takes ∪ plan)` của SV. Nếu `> 0` → **`ROLLBACK`** + báo rõ lý do `"Con X cap trung lich"`.
  4. **Bước 3 (Ghi `takes`):** `INSERT INTO takes (ID, course_id, sec_id, semester, year, grade) SELECT student_id, course_id, sec_id, semester, year, NULL FROM schedule_plan WHERE ... AND status = 'PLANNED'`. Lỗi SQL (VD: trùng PK trong `takes`) → **`ROLLBACK`**.
  5. **Bước 4 (Chốt trạng thái):** `UPDATE schedule_plan SET status = 'CONFIRMED' WHERE ... AND status = 'PLANNED'`. Lỗi SQL → **`ROLLBACK`**.
  6. **Bước 5 (Commit):** `mysql_commit(db)` (nếu commit lỗi → `mysql_rollback(db)`) → luôn gọi `mysql_autocommit(db, 1)` trước khi thoát hàm!
- **Dòng code gợi ý:**
  ```c
  mysql_autocommit(db, 0);

  if (planned_cnt == 0 || cf_count_conflicts(db, id, sem, year) > 0) {
      mysql_rollback(db);
      mysql_autocommit(db, 1);
      puts("[ROLLBACK] Khong hop le hoac con trung lich.");
      return;
  }
  /* TODO: INSERT INTO takes (...) SELECT ... */
  /* TODO: UPDATE schedule_plan SET status='CONFIRMED' ... */
  /* Neu 1 trong 2 buoc loi -> goto fail_rollback; */
  if (mysql_commit(db) != 0) {
      mysql_rollback(db);
      puts("[ROLLBACK] Loi commit.");
  } else {
      puts("[COMMIT] Xac nhan TKB thanh cong!");
  }
  mysql_autocommit(db, 1);
  ```

---

## Kiểm thử nhanh sau khi tự code xong

| Test | Input | Kết quả phải thấy |
|---|---|---|
| Mốc gốc | SV `123` | `Wingb`, đúng `13` dòng `takes` |
| Trùng `C ↔ H` | SV `46260`, `Fall`, `2009` | Q05 phát hiện cả `SAME_SLOT` (`105-1` vs `242-1`) và `TIME_OVERLAP` (`C` vs `H` với `304-1`) |
| `ROLLBACK` | SV `123`, `Fall`, `2009` (có `105-1` + `304-1`) | Q08 hủy giao dịch, `takes` không thêm dòng nào |
| `COMMIT` | SV `123`, `Spring`, `2010` (chỉ thêm `679-1` slot `D`) | Q08 thêm `679-1` vào `takes` và đổi sang `CONFIRMED` |
| Input lỗi | ID `abc`, menu `99`, thiếu `db.cnf` | Báo lỗi rõ, không crash |
