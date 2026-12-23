-- dữ liệu để test cho Đề 08
INSERT IGNORE INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note)
VALUES
    ('123', '105', '1', 'Fall',   2009, 'PLANNED', 'Test slot C'),             -- slot c
    ('123', '304', '1', 'Fall',   2009, 'PLANNED', 'Test chong gio C<->H'),    -- slot h
    ('123', '242', '1', 'Fall',   2009, 'PLANNED', 'Test trung cung slot C'),  -- slot c
    ('123', '679', '1', 'Spring', 2010, 'PLANNED', 'Test lop sach (slot D)');  -- slot d không trùng gì hết
