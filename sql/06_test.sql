USE university_btl_nhom04;

-- === Q01: Tìm lớp học phần mở theo học kỳ, năm, mã môn hoặc tên môn ===
SELECT
    s.course_id, s.sec_id, s.semester, s.year,
    s.building, s.room_number, s.time_slot_id,
    c.title, c.dept_name, c.credits,
    ts.day, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min
FROM section s
INNER JOIN course c
    ON s.course_id = c.course_id
LEFT JOIN time_slot ts
    ON s.time_slot_id = ts.time_slot_id
WHERE s.semester = 'Fall'
  AND s.year = 2009
  AND (c.title LIKE '%Law%' OR s.course_id LIKE '%105%')
ORDER BY s.course_id ASC, s.sec_id ASC;


-- === Q02: Xem thời khóa biểu cá nhân (takes + schedule_plan) ===
SELECT
    'ENROLLED' AS source,
    t.ID AS student_id, t.course_id, t.sec_id, t.semester, t.year,
    c.title, c.dept_name, c.credits,
    s.building, s.room_number, s.time_slot_id,
    ts.day, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min
FROM takes t
INNER JOIN course c
    ON t.course_id = c.course_id
INNER JOIN section s
    ON t.course_id = s.course_id
   AND t.sec_id    = s.sec_id
   AND t.semester  = s.semester
   AND t.year      = s.year
LEFT JOIN time_slot ts
    ON s.time_slot_id = ts.time_slot_id
WHERE t.ID = '123'
  AND t.semester = 'Fall'
  AND t.year = 2009
UNION ALL
SELECT
    'PLANNED' AS source,
    p.student_id, p.course_id, p.sec_id, p.semester, p.year,
    c.title, c.dept_name, c.credits,
    s.building, s.room_number, s.time_slot_id,
    ts.day, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min
FROM schedule_plan p
INNER JOIN course c
    ON p.course_id = c.course_id
INNER JOIN section s
    ON p.course_id = s.course_id
   AND p.sec_id    = s.sec_id
   AND p.semester  = s.semester
   AND p.year      = s.year
LEFT JOIN time_slot ts
    ON s.time_slot_id = ts.time_slot_id
WHERE p.student_id = '123'
  AND p.semester = 'Fall'
  AND p.year = 2009
ORDER BY
    day IS NULL,
    FIELD(day, 'M', 'T', 'W', 'R', 'F'),
    start_hr ASC,
    start_min ASC;


-- === Q03: Lịch tuần, đánh dấu lớp thiếu khung giờ (MISSING_SLOT) ===
SELECT
    'ENROLLED' AS source,
    CASE
        WHEN ts.day IS NULL THEN 'MISSING_SLOT'
        ELSE 'HAS_SLOT'
    END AS slot_status,
    t.ID AS student_id, t.course_id, t.sec_id, t.semester, t.year,
    c.title, c.dept_name, c.credits,
    s.building, s.room_number, s.time_slot_id,
    ts.day, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min
FROM takes t
INNER JOIN course c
    ON t.course_id = c.course_id
INNER JOIN section s
    ON t.course_id = s.course_id
   AND t.sec_id    = s.sec_id
   AND t.semester  = s.semester
   AND t.year      = s.year
LEFT JOIN time_slot ts
    ON s.time_slot_id = ts.time_slot_id
WHERE t.ID = '123'
  AND t.semester = 'Fall'
  AND t.year = 2009
UNION ALL
SELECT
    'PLANNED' AS source,
    CASE
        WHEN ts.day IS NULL THEN 'MISSING_SLOT'
        ELSE 'HAS_SLOT'
    END AS slot_status,
    p.student_id, p.course_id, p.sec_id, p.semester, p.year,
    c.title, c.dept_name, c.credits,
    s.building, s.room_number, s.time_slot_id,
    ts.day, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min
FROM schedule_plan p
INNER JOIN course c
    ON p.course_id = c.course_id
INNER JOIN section s
    ON p.course_id = s.course_id
   AND p.sec_id    = s.sec_id
   AND p.semester  = s.semester
   AND p.year      = s.year
LEFT JOIN time_slot ts
    ON s.time_slot_id = ts.time_slot_id
WHERE p.student_id = '123'
  AND p.semester = 'Fall'
  AND p.year = 2009
ORDER BY
    day IS NULL,
    FIELD(day, 'M', 'T', 'W', 'R', 'F'),
    start_hr ASC,
    start_min ASC;


-- === Q04: Kiểm tra trùng lịch trước khi thêm 1 lớp mới ===
-- Ca T08 (trùng C<->H): SV '123', Fall 2009, thử thêm lớp 304-1 (slot H)
-- Ca T07 (sạch, 0 dòng): đổi thành @cid='679', @sec='1', @sem='Spring', @yr=2010
SET @sid = '123';    -- Mã sinh viên
SET @cid = '304';    -- Mã môn muốn thêm (slot H)
SET @sec = '1';      -- Mã lớp
SET @sem = 'Fall';   -- Học kỳ
SET @yr  = 2009;     -- Năm học

-- Tạo 1 bảng tạm tóm tắt thông tin lớp mới
WITH target_slot AS (
    SELECT course_id, sec_id, time_slot_id -- chỉ cần lấy mã môn, mã lớp, khung giờ
    FROM section
    WHERE course_id = @cid
      AND sec_id    = @sec -- đúng mã lớp
      AND semester  = @sem -- đúng học kỳ
      AND year      = @yr  -- đúng năm học
),
-- Tạo 1 bảng gom tất cả các lớp sinh viên đang có trong kỳ (takes + schedule_plan) để so sánh
existing AS (
    -- Nhánh 1: các lớp đã đăng ký chính thức (takes)
    SELECT 'TAKES' AS src, tk.course_id, tk.sec_id, s.time_slot_id, c.title -- nhãn TAKES; time_slot_id lấy từ section, title lấy từ course
    FROM takes tk
    JOIN section s -- viết tắt section là s để lấy time_slot_id
        ON s.course_id = tk.course_id -- khóa chính của section gồm 4 cột nên phải khớp đủ cả 4 cột
       AND s.sec_id    = tk.sec_id
       AND s.semester  = tk.semester
       AND s.year      = tk.year
    JOIN course c -- ghép với bảng course (c) để lấy tên môn title
        ON c.course_id = tk.course_id
    WHERE tk.ID       = @sid -- chỉ lấy lớp của đúng SV (trong takes cột này là ID)
      AND tk.semester = @sem -- chỉ lấy lớp trong học kỳ đang kiểm tra
      AND tk.year     = @yr  -- chỉ lấy lớp trong năm đang kiểm tra

    UNION ALL -- nối nhánh 2 vào ngay dưới nhánh 1

    -- Nhánh 2: các lớp sinh viên đang lên kế hoạch (schedule_plan)
    SELECT sp.status AS src, -- lấy luôn cột status (PLANNED hoặc CONFLICT) làm nguồn
           sp.course_id,
           sp.sec_id,
           s.time_slot_id,
           c.title
    FROM schedule_plan sp -- viết tắt schedule_plan là sp
    JOIN section s
        ON s.course_id = sp.course_id
       AND s.sec_id    = sp.sec_id
       AND s.semester  = sp.semester
       AND s.year      = sp.year
    JOIN course c
        ON c.course_id = sp.course_id
    WHERE sp.student_id = @sid -- trong schedule_plan cột mã SV tên là student_id (khác takes là ID)
      AND sp.semester   = @sem
      AND sp.year       = @yr
      AND sp.status IN ('PLANNED', 'CONFLICT') -- chỉ tính lớp đang dự định học, bỏ qua CANCELLED
)
-- So sánh từng lớp đang có với lớp mới
SELECT e.src, e.course_id, e.sec_id, e.title,
       e.time_slot_id AS existing_slot, -- slot của lớp đang có
       t.time_slot_id AS new_slot,      -- slot của lớp mới định thêm
       CASE
           WHEN e.time_slot_id = t.time_slot_id THEN 'SAME_SLOT' -- kiểm tra có cùng mã slot không
           ELSE 'TIME_OVERLAP'                                   -- khác mã slot nhưng đè giờ lên nhau
       END AS conflict_type
FROM existing e              -- tập lớp sinh viên đang có
CROSS JOIN target_slot t     -- ghép mỗi lớp đang có với 1 dòng lớp mới
WHERE NOT (e.course_id = t.course_id AND e.sec_id = t.sec_id) -- bỏ qua chính nó
  AND fn_slots_overlap(e.time_slot_id, t.time_slot_id) = 1;   -- chỉ giữ các lớp bị trùng để cảnh báo


-- === Q05: Liệt kê mọi cặp lớp đang bị trùng lịch trong kỳ ===
-- Ca T09 (có trùng): SV '46260', Fall 2009 (bắt cả SAME_SLOT và TIME_OVERLAP C<->H)
-- Ca T10 (không trùng, 0 dòng): đổi thành @sid='123', @sem='Spring', @yr=2010
SET @sid = '46260';  -- Mã sinh viên
SET @sem = 'Fall';   -- Học kỳ
SET @yr  = 2009;     -- Năm học

-- Gom tất cả lớp SV đang có trong kỳ (giống 'existing' ở Q04, bỏ 'target_slot')
WITH stu_secs AS (
    -- Nhánh 1: các lớp đã đăng ký chính thức (takes)
    SELECT 'TAKES' AS src, tk.course_id, tk.sec_id, s.time_slot_id, c.title
    FROM takes tk
    JOIN section s
        ON s.course_id = tk.course_id
       AND s.sec_id    = tk.sec_id
       AND s.semester  = tk.semester
       AND s.year      = tk.year
    JOIN course c
        ON c.course_id = tk.course_id
    WHERE tk.ID       = @sid
      AND tk.semester = @sem
      AND tk.year     = @yr

    UNION ALL

    -- Nhánh 2: các lớp đang lên kế hoạch (schedule_plan)
    SELECT sp.status AS src, sp.course_id, sp.sec_id, s.time_slot_id, c.title
    FROM schedule_plan sp
    JOIN section s
        ON s.course_id = sp.course_id
       AND s.sec_id    = sp.sec_id
       AND s.semester  = sp.semester
       AND s.year      = sp.year
    JOIN course c
        ON c.course_id = sp.course_id
    WHERE sp.student_id = @sid
      AND sp.semester   = @sem
      AND sp.year       = @yr
      AND sp.status IN ('PLANNED', 'CONFLICT')
)
-- Self-join: tự ghép stu_secs với chính nó (a và b) để so sánh từng cặp lớp
SELECT a.src AS src_1, a.course_id AS course_1, a.sec_id AS sec_1, a.time_slot_id AS slot_1,
       b.src AS src_2, b.course_id AS course_2, b.sec_id AS sec_2, b.time_slot_id AS slot_2,
       CASE
           WHEN a.time_slot_id = b.time_slot_id THEN 'SAME_SLOT'
           ELSE 'TIME_OVERLAP'
       END AS conflict_type
FROM stu_secs a
JOIN stu_secs b
    -- Khử tự so sánh (A, A) và khử cặp lặp ngược (A, B) vs (B, A)
    ON (a.course_id < b.course_id OR (a.course_id = b.course_id AND a.sec_id < b.sec_id))
WHERE fn_slots_overlap(a.time_slot_id, b.time_slot_id) = 1 -- chỉ giữ cặp trùng giờ
ORDER BY a.course_id, a.sec_id, b.course_id, b.sec_id;


-- === Q06: CRUD trên bảng kế hoạch schedule_plan (Ca T11) ===
-- 1. INSERT: xóa trước nếu có rồi thêm thử 1 lớp sạch vào Spring 2010
DELETE FROM schedule_plan
WHERE student_id = '123' AND course_id = '679' AND sec_id = '1'
  AND semester = 'Spring' AND year = 2010;

INSERT INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note)
VALUES ('123', '679', '1', 'Spring', 2010, 'PLANNED', NULLIF('Thêm thử Q06', ''));

-- 2. UPDATE: đổi trạng thái sang CANCELLED và cập nhật ghi chú (không tự set CONFIRMED)
UPDATE schedule_plan
SET status = 'CANCELLED',
    note   = NULLIF('Tạm hủy lớp Q06', '')
WHERE student_id = '123' AND course_id = '679' AND sec_id = '1'
  AND semester = 'Spring' AND year = 2010;

SELECT * FROM schedule_plan
WHERE student_id = '123' AND course_id = '679' AND sec_id = '1'
  AND semester = 'Spring' AND year = 2010;

-- 3. DELETE: bỏ lớp test ra khỏi kế hoạch, rồi nạp lại dòng mẫu gốc
DELETE FROM schedule_plan
WHERE student_id = '123' AND course_id = '679' AND sec_id = '1'
  AND semester = 'Spring' AND year = 2010;

INSERT IGNORE INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note)
VALUES ('123', '679', '1', 'Spring', 2010, 'PLANNED', 'Test lop sach (slot D)');

-- Ca T12 (bỏ comment để test lỗi ràng buộc khóa):
-- -- Lỗi 1062 (trùng khóa chính 5 cột):
-- INSERT INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note)
-- VALUES ('123', '105', '1', 'Fall', 2009, 'PLANNED', 'Trùng PK - lỗi 1062');
-- -- Lỗi 1452 (sai khóa ngoại - student_id không tồn tại):
-- INSERT INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note)
-- VALUES ('99999', '105', '1', 'Fall', 2009, 'PLANNED', 'Sai FK - lỗi 1452');


-- === Q07: Đối chiếu kế hoạch với takes và thống kê tải học theo ngày ===
-- 1. đối chiếu kế hoạch trong takes
-- a. lớp trong schedule plan đã có trong takes chưa
SELECT p.course_id, p.sec_id, p.status,
    IF (t.ID IS NULL, 'CHUA_DANG_KI', 'DA_CO_TRONG_TAKES') AS doi_chieu
FROM schedule_plan p 
LEFT JOIN takes t 
    ON t.ID = p.student_id AND t.course_id = p.course_id
    AND t.sec_id = p.sec_id AND t.semester = p.semester 
    AND t.year = p.year
WHERE p.student_id = '123' AND p.semester = 'Fall' AND p.year = 2009

UNION ALL
-- b. lớp có trong takes mà không có trong schedule plan
SELECT t.course_id, t.sec_id, NULL, 'CHI_CO_TRONG_TAKES'
FROM  schedule_plan p 
RIGHT JOIN takes t  
    ON t.ID = p.student_id AND t.course_id = p.course_id
    AND t.sec_id = p.sec_id AND t.semester = p.semester 
    AND t.year = p.year
WHERE t.ID = '123' AND t.semester = 'FALL' AND t.year = 2009
AND p.student_id IS NULL;

-- 2. thống kê tải học theo ngày (mỗi ngày có bao nhiêu lớp, bao nhiêu tín chỉ)
WITH u AS (
    SELECT course_id, sec_id, semester, year 
    FROM takes t                             -- chọn các lớp trong takes
    WHERE ID = '123' AND semester = 'Fall' AND year = 2009

    UNION -- bỏ dòng trùng, để một lớp không bị đếm lại

    SELECT course_id, sec_id, semester, year
    FROM schedule_plan                      -- chọn các lớp trong schedule plan
    WHERE student_id = '123' AND semester = 'Fall' AND year = 2009
    AND (status = 'PLANNED' OR status = 'CONFLICT')
)


SELECT COALESCE(ts.day, 'UNDEF') AS thu,              -- thứ học; chưa có giờ (NULL) thì ghi UNDEF
       COUNT(DISTINCT u.course_id, u.sec_id) AS so_lop, -- đếm số lớp khác nhau trong thứ đó
       SUM(c.credits) AS tong_tc                      -- cộng tín chỉ các lớp trong thứ đó
FROM u                                                -- danh sách lớp đã gom ở phần WITH
JOIN section s USING (course_id, sec_id, semester, year)   -- lấy mã khung giờ của lớp
JOIN course c USING (course_id)                       -- lấy số tín chỉ của môn
LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id -- lấy thứ học, giữ cả lớp chưa có giờ
GROUP BY thu                                          -- gom các dòng cùng thứ thành 1 nhóm
ORDER BY FIELD(thu, 'M', 'T', 'W', 'R', 'F', 'UNDEF'); -- xếp từ thứ 2 đến thứ 6, UNDEF cuối cùng


-- === Q08: Xác nhận kế hoạch vào takes, chặn nếu còn trùng lịch ===

DROP PROCEDURE IF EXISTS sp_confirm_schedule;

DELIMITER //
CREATE PROCEDURE sp_confirm_schedule(
    IN p_id   VARCHAR(5),
    IN p_sem  VARCHAR(6),
    IN p_year DECIMAL(4,0)
)
BEGIN
    DECLARE v_plan     INT DEFAULT 0;   -- số lớp đang chờ xác nhận
    DECLARE v_conflict INT DEFAULT 0;   -- số cặp lớp trùng giờ

    -- có lỗi SQL bất kỳ: hủy hết rồi báo lại lỗi đó
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    START TRANSACTION;

    -- bước 1: đếm và khóa các lớp chờ xác nhận
    SELECT COUNT(*) INTO v_plan
    FROM schedule_plan
    WHERE student_id = p_id AND semester = p_sem AND year = p_year
      AND status = 'PLANNED'
    FOR UPDATE;

    -- bước 2: đếm số cặp lớp trùng giờ
    WITH u AS (   -- mọi lớp của sinh viên trong kỳ
        SELECT course_id, sec_id, semester, year
        FROM takes
        WHERE ID = p_id AND semester = p_sem AND year = p_year
        UNION
        SELECT course_id, sec_id, semester, year
        FROM schedule_plan
        WHERE student_id = p_id AND semester = p_sem AND year = p_year
          AND (status = 'PLANNED' OR status = 'CONFLICT')
    ),
    x AS (        -- thêm mã khung giờ cho từng lớp
        SELECT u.course_id, u.sec_id, s.time_slot_id
        FROM u
        JOIN section s USING (course_id, sec_id, semester, year)
    )
    SELECT COUNT(*) INTO v_conflict
    FROM x a
    JOIN x b ON a.course_id < b.course_id   -- mỗi cặp chỉ xét một lần
             OR (a.course_id = b.course_id AND a.sec_id < b.sec_id)
    WHERE fn_slots_overlap(a.time_slot_id, b.time_slot_id) = 1;

    -- bước 3: quyết định
    IF v_plan = 0 OR v_conflict > 0 THEN
        ROLLBACK;
        SELECT 'ROLLBACK' AS ket_qua, v_plan AS so_lop_cho, v_conflict AS so_cap_trung;
    ELSE
        -- ghi vào takes
        INSERT INTO takes (ID, course_id, sec_id, semester, year, grade)
        SELECT student_id, course_id, sec_id, semester, year, NULL
        FROM schedule_plan
        WHERE student_id = p_id AND semester = p_sem AND year = p_year
          AND status = 'PLANNED';

        -- đánh dấu đã xác nhận
        UPDATE schedule_plan
        SET status = 'CONFIRMED'
        WHERE student_id = p_id AND semester = p_sem AND year = p_year
          AND status = 'PLANNED';

        COMMIT;
        SELECT 'COMMIT' AS ket_qua, v_plan AS so_lop_cho, v_conflict AS so_cap_trung;
    END IF;
END //
DELIMITER ;

-- dọn lớp test 679 của lần chạy trước khỏi takes, để chạy lại file không bị lỗi 1062
-- (Q06 ở trên luôn nạp lại 679 về PLANNED)
DELETE FROM takes
WHERE ID = '123' AND course_id = '679' AND sec_id = '1'
  AND semester = 'Spring' AND year = 2010 AND grade IS NULL;

-- gọi thử
CALL sp_confirm_schedule('123', 'Fall', 2009);     -- còn trùng lịch -> ROLLBACK
CALL sp_confirm_schedule('123', 'Spring', 2010);   -- không trùng -> COMMIT
