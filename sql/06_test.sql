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
