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
