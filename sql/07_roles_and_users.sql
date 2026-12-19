-- =====================================================================
-- 07_roles_and_users.sql
-- Minh hoa phan quyen bang Roles va Users (Slide 08: Transactions, Accounts and Roles)
-- LUU Y BAO MAT:
--   - KHONG dat mat khau that trong file nop.
--   - Thay <MAT_KHAU_MANH_...> truoc khi chay tren may ca nhan.
--   - Khong bat buoc chay neu chi demo bang tai khoan root/student da co.
-- =====================================================================

USE university_large;

-- 1. Tao 3 vai tro (roles) theo nguyen tac least-privilege
CREATE ROLE IF NOT EXISTS 'role_tkb_student', 'role_tkb_instructor', 'role_tkb_admin';

-- 2. Quyen cho sinh vien: xem TKB/mon/phong/tien quyet, quan ly ke hoach & ghi chu ca nhan
GRANT SELECT ON university_large.course                TO 'role_tkb_student';
GRANT SELECT ON university_large.section               TO 'role_tkb_student';
GRANT SELECT ON university_large.time_slot             TO 'role_tkb_student';
GRANT SELECT ON university_large.classroom             TO 'role_tkb_student';
GRANT SELECT ON university_large.department            TO 'role_tkb_student';
GRANT SELECT ON university_large.prereq                TO 'role_tkb_student';
GRANT SELECT ON university_large.student               TO 'role_tkb_student';
GRANT SELECT ON university_large.takes                 TO 'role_tkb_student';
GRANT SELECT ON university_large.v_section_timetable   TO 'role_tkb_student';
GRANT SELECT ON university_large.v_student_timetable   TO 'role_tkb_student';
GRANT SELECT ON university_large.v_time_slot_overlap   TO 'role_tkb_student';
GRANT SELECT ON university_large.v_prereq_closure      TO 'role_tkb_student';
GRANT SELECT, INSERT, UPDATE, DELETE ON university_large.schedule_plan        TO 'role_tkb_student';
GRANT SELECT, INSERT, UPDATE, DELETE ON university_large.course_schedule_note TO 'role_tkb_student';
GRANT SELECT ON university_large.schedule_plan_log     TO 'role_tkb_student';
GRANT EXECUTE ON PROCEDURE university_large.sp_get_student_timetable  TO 'role_tkb_student';
GRANT EXECUTE ON PROCEDURE university_large.sp_check_section_conflict TO 'role_tkb_student';
GRANT EXECUTE ON FUNCTION  university_large.fn_slots_overlap          TO 'role_tkb_student';
GRANT EXECUTE ON FUNCTION  university_large.fn_count_student_conflicts TO 'role_tkb_student';
GRANT EXECUTE ON FUNCTION  university_large.fn_missing_prereq_count   TO 'role_tkb_student';

-- 3. Quyen cho giang vien / co van: xem TKB, conflict phong/GV/SV, bao cao si so
GRANT 'role_tkb_student' TO 'role_tkb_instructor';
GRANT SELECT ON university_large.teaches                  TO 'role_tkb_instructor';
GRANT SELECT ON university_large.instructor               TO 'role_tkb_instructor';
GRANT SELECT ON university_large.v_room_conflicts         TO 'role_tkb_instructor';
GRANT SELECT ON university_large.v_instructor_conflicts   TO 'role_tkb_instructor';
GRANT SELECT ON university_large.v_student_takes_conflicts TO 'role_tkb_instructor';
GRANT SELECT ON university_large.v_section_enrollment     TO 'role_tkb_instructor';
GRANT SELECT ON university_large.v_prereq_cycles          TO 'role_tkb_instructor';

-- 4. Quyen cho quan tri / app ung dung C (du quyen thuc thi transaction dang ky vao takes)
GRANT ALL PRIVILEGES ON university_large.* TO 'role_tkb_admin';

-- 5. Mau tao tai khoan (bo comment va thay mat khau gia truoc khi chay):
-- CREATE USER IF NOT EXISTS 'tkb_app'@'localhost' IDENTIFIED BY '<MAT_KHAU_MANH_APP>';
-- GRANT 'role_tkb_student', 'role_tkb_instructor' TO 'tkb_app'@'localhost';
-- GRANT INSERT ON university_large.takes TO 'tkb_app'@'localhost';
-- GRANT EXECUTE ON PROCEDURE university_large.sp_confirm_plan_transaction TO 'tkb_app'@'localhost';
-- SET DEFAULT ROLE ALL TO 'tkb_app'@'localhost';
-- FLUSH PRIVILEGES;
