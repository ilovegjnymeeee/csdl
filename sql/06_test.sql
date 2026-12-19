-- =====================================================================
-- 06_test.sql
-- Kich ban kiem thu day du CSDL + tinh nang tu slide EE4253
-- Chay sau khi da chay theo thu tu 01 -> 02 -> 03 -> 04 -> 05
-- =====================================================================

USE university_large;

-- 1. Doi chieu du lieu goc (theo Quy_dinh_nop_bai_va_tai_tao_CSDL.pdf)
SELECT '=== 1. KIEM TRA DU LIEU GOC (SV 123 Wingb, 13 takes) ===' AS section_title;
SELECT ID, name, dept_name, tot_cred FROM student WHERE ID = '123';
SELECT COUNT(*) AS so_dang_ky_sv123 FROM takes WHERE ID = '123';

-- 2. Kiem tra so luong ban ghi cac bang core va mo rong
SELECT '=== 2. TONG QUAN SO BAN GHI ===' AS section_title;
SELECT 'student' AS tbl, COUNT(*) AS cnt FROM student
UNION ALL SELECT 'course', COUNT(*) FROM course
UNION ALL SELECT 'section', COUNT(*) FROM section
UNION ALL SELECT 'time_slot', COUNT(*) FROM time_slot
UNION ALL SELECT 'takes', COUNT(*) FROM takes
UNION ALL SELECT 'teaches', COUNT(*) FROM teaches
UNION ALL SELECT 'prereq', COUNT(*) FROM prereq
UNION ALL SELECT 'schedule_plan', COUNT(*) FROM schedule_plan
UNION ALL SELECT 'schedule_plan_log', COUNT(*) FROM schedule_plan_log
UNION ALL SELECT 'course_schedule_note', COUNT(*) FROM course_schedule_note;

-- 3. Kiem tra bang mo rong schedule_plan & trigger tu dong danh dau CONFLICT
SELECT '=== 3. KE HOACH TKB CUA SV 123 (KY VONG 105=PLANNED, 304/242=CONFLICT, 679=PLANNED) ===' AS section_title;
SELECT student_id, course_id, sec_id, semester, year, status, note
FROM schedule_plan
WHERE student_id = '123'
ORDER BY year, semester, course_id;

-- 4. Kiem tra cac cap time_slot chong gio (ky vong thay C vs H tren ngay W!)
SELECT '=== 4. CAP TIME_SLOT CHONG GIO ===' AS section_title;
SELECT * FROM v_time_slot_overlap;

-- 5. Kiem tra du lieu section thieu dinh nghia trong time_slot (audit thuc te)
SELECT '=== 5. SO SECTION THIEU TIME_SLOT TRONG UNIVERSITY_LARGE ===' AS section_title;
SELECT time_slot_status, COUNT(*) AS section_count
FROM v_section_timetable
GROUP BY time_slot_status;

-- 6. Kiem tra trung lich giang vien (ky vong thay GV 99052 Spring 2008!)
SELECT '=== 6. TRUNG LICH GIANG VIEN ===' AS section_title;
SELECT * FROM v_instructor_conflicts LIMIT 20;

-- 7. Kiem tra trung lich phong hoc
SELECT '=== 7. TRUNG LICH PHONG HOC ===' AS section_title;
SELECT * FROM v_room_conflicts LIMIT 20;

-- 8. Kiem tra trung lich trong takes cua sinh vien (C-H va SAME_SLOT)
SELECT '=== 8. THONG KE TRUNG LICH SINH VIEN TRONG TAKES ===' AS section_title;
SELECT conflict_type, COUNT(*) AS conflict_pairs
FROM v_student_takes_conflicts
GROUP BY conflict_type;

SELECT * FROM v_student_takes_conflicts
WHERE student_id = '46260' AND semester = 'Fall' AND year = 2009;

-- 9. Kiem tra ham va thu tuc xem TKB + kiem tra trung lich
SELECT '=== 9. GOI STORED PROCEDURE TKB & CONFLICT SV 123 FALL 2009 ===' AS section_title;
CALL sp_get_student_timetable('123', 'Fall', 2009);
SELECT fn_count_student_conflicts('123', 'Fall', 2009) AS conflict_pairs_sv123_fall2009;
CALL sp_check_section_conflict('123', '304', '1', 'Fall', 2009);

-- 10. Kiem tra Recursive CTE tien quyet + phat hien chu trinh (khong loi 3636!)
SELECT '=== 10. HOC PHAN TIEN QUYET (RECURSIVE CTE) & CYCLE ===' AS section_title;
SELECT * FROM v_prereq_closure WHERE course_id IN ('242', '591', '864') ORDER BY course_id, min_depth, prereq_id;
SELECT * FROM v_prereq_cycles;

-- 11. Ranking & Windowing (Slide 06): xep hang lop dong sinh vien nhat theo hoc ky
SELECT '=== 11. RANKING / WINDOWING: TOP LOP DONG SV NHAT MOI NAM (2008-2010) ===' AS section_title;
WITH ranked AS (
    SELECT
        year, semester, course_id, sec_id, course_title, enrolled_count, capacity, capacity_status,
        DENSE_RANK() OVER (PARTITION BY year, semester ORDER BY enrolled_count DESC) AS rnk,
        SUM(enrolled_count) OVER (PARTITION BY year, semester) AS total_sem_enroll
    FROM v_section_enrollment
    WHERE year BETWEEN 2008 AND 2010
)
SELECT * FROM ranked WHERE rnk <= 3 ORDER BY year, semester, rnk;

-- 12. Kiem tra Transaction ROLLBACK (SV 123 Fall 2009 dang co conflict -> phai ROLLBACK!)
SELECT '=== 12. DEMO TRANSACTION ROLLBACK (FALL 2009 CO CONFLICT) ===' AS section_title;
CALL sp_confirm_plan_transaction('123', 'Fall', 2009, @confirmed, @msg);
SELECT @confirmed AS confirmed_rows, @msg AS transaction_result;

-- 13. Kiem tra EXPLAIN su dung index (Slide 10)
SELECT '=== 13. EXPLAIN SU DUNG INDEX ===' AS section_title;
EXPLAIN SELECT * FROM takes WHERE ID = '123' AND year = 2009 AND semester = 'Fall';
EXPLAIN SELECT * FROM section WHERE year = 2009 AND semester = 'Fall' AND time_slot_id = 'C';
SHOW INDEXES FROM schedule_plan;

-- 14. Kiem tra log trigger
SELECT '=== 14. NHAT KY TRIGGER schedule_plan_log ===' AS section_title;
SELECT log_id, student_id, course_id, sec_id, semester, year, action, detail, logged_at
FROM schedule_plan_log
ORDER BY log_id DESC
LIMIT 15;
