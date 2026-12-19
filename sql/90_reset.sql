-- =====================================================================
-- 90_reset.sql
-- Reset du lieu cac bang MO RONG ve trang thai ban dau (KHONG dong den bang core!)
-- Sau khi chay file nay, co the chay lai sql/05_extra_data.sql.
-- =====================================================================

USE university_large;

-- Xoa cac ban ghi xac nhan mau trong takes (chi nhung dong grade IS NULL duoc tao tu demo confirm)
-- LUU Y: Neu ban muon reset 100% du lieu goc, hay DROP & CREATE lai tu 01 -> 05.
DELETE FROM schedule_plan_log;
DELETE FROM course_schedule_note;
DELETE FROM schedule_plan;

ALTER TABLE schedule_plan_log AUTO_INCREMENT = 1;
ALTER TABLE course_schedule_note AUTO_INCREMENT = 1;

SELECT 'Da reset sach schedule_plan, schedule_plan_log, course_schedule_note.' AS status;
