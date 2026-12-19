-- =====================================================================
-- 05_extra_data.sql
-- Du lieu gia lap kiem thu cho bang mo rong (dung ID that tu university_large)
-- An toan khi chay lap lai (INSERT IGNORE).
-- Kich ban kiem thu duoc tao san:
--   1. SV 123 (Wingb) - Fall 2009:
--      + 105-1 (slot C: M/W/F 11:00-11:50) -> PLANNED (sach)
--      + 304-1 (slot H: W 10:00-12:30)     -> Trigger tu gan CONFLICT (chong gio C-H sang Thu Tu!)
--      + 242-1 (slot C, prereq 304 & 594)  -> Trigger tu gan CONFLICT (trung C voi 105-1 va chong gio H voi 304-1)
--   2. SV 123 (Wingb) - Spring 2010:
--      + Da hoc 493-1 (slot H) trong takes.
--      + 679-1 (slot D: M/W/F 13:00-13:50) -> PLANNED (hop le, san sang demo COMMIT Transaction!)
-- =====================================================================

USE university_large;

-- 1. Seed schedule_plan
INSERT IGNORE INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note)
VALUES
    ('123', '105', '1', 'Fall',   2009, 'PLANNED', 'Du kien hoc Image Processing (slot C)'),
    ('123', '304', '1', 'Fall',   2009, 'PLANNED', 'Du kien thu conflict C-H (slot H)'),
    ('123', '242', '1', 'Fall',   2009, 'PLANNED', 'Du kien thu trung slot C + thieu prereq 304,594'),
    ('123', '679', '1', 'Spring', 2010, 'PLANNED', 'Hop le (slot D), khong trung 493-1 (slot H)');

-- 2. Seed ghi chu ca nhan
INSERT INTO course_schedule_note (student_id, course_id, note_text)
SELECT '123', '105', 'Chuan bi laptop cho thuc hanh xu ly anh'
WHERE NOT EXISTS (
    SELECT 1 FROM course_schedule_note
    WHERE student_id = '123' AND course_id = '105'
      AND note_text = 'Chuan bi laptop cho thuc hanh xu ly anh'
);

INSERT INTO course_schedule_note (student_id, course_id, note_text)
SELECT '123', '679', 'Doc truoc giao trinh tuan 1'
WHERE NOT EXISTS (
    SELECT 1 FROM course_schedule_note
    WHERE student_id = '123' AND course_id = '679'
      AND note_text = 'Doc truoc giao trinh tuan 1'
);

INSERT INTO course_schedule_note (student_id, course_id, note_text)
SELECT '123', '493', 'Lop da co trong takes ky Spring 2010'
WHERE NOT EXISTS (
    SELECT 1 FROM course_schedule_note
    WHERE student_id = '123' AND course_id = '493'
      AND note_text = 'Lop da co trong takes ky Spring 2010'
);
