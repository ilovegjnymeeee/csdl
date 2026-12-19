-- =====================================================================
-- 04_extra_schema.sql
-- Mo rong schema cho De 08: Lap thoi khoa bieu ca nhan & canh bao trung lich
-- NGUYEN TAC:
--   - KHONG sua khoa chinh, khoa ngoai hay kieu du lieu cua cac bang core.
--   - Ap dung day du kien thuc tu slide EE4253:
--     + Bang mo rong co PK/FK/CHECK (Slide 04)
--     + Views & LEFT JOIN (Slide 05)
--     + CTE de quy chong vong lap (Slide 05 + thuc te prereq co cycle!)
--     + Ranking & Windowing views/queries (Slide 06)
--     + Stored Functions, Stored Procedures, Triggers (Slide 07)
--     + Transaction + ROLLBACK (Slide 08)
--     + Indexing (Slide 10)
-- Yeu cau MySQL 8.4.x
-- =====================================================================

USE university_large;

-- ---------------------------------------------------------------------
-- 1. CAC BANG MO RONG (EXTENSION TABLES)
-- ---------------------------------------------------------------------

-- Bang ke hoach thoi khoa bieu ca nhan truoc khi dang ky chinh thuc (takes)
CREATE TABLE IF NOT EXISTS schedule_plan (
    student_id  VARCHAR(5)    NOT NULL,
    course_id   VARCHAR(8)    NOT NULL,
    sec_id      VARCHAR(8)    NOT NULL,
    semester    VARCHAR(6)    NOT NULL,
    year        DECIMAL(4,0)  NOT NULL,
    status      ENUM('PLANNED','CONFIRMED','CONFLICT','CANCELLED') NOT NULL DEFAULT 'PLANNED',
    note        VARCHAR(200)  NULL,
    created_at  TIMESTAMP     NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at  TIMESTAMP     NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    PRIMARY KEY (student_id, course_id, sec_id, semester, year),
    CONSTRAINT fk_plan_student FOREIGN KEY (student_id)
        REFERENCES student(ID) ON DELETE CASCADE,
    CONSTRAINT fk_plan_section FOREIGN KEY (course_id, sec_id, semester, year)
        REFERENCES section(course_id, sec_id, semester, year) ON DELETE CASCADE,
    CONSTRAINT chk_plan_semester CHECK (semester IN ('Fall','Winter','Spring','Summer')),
    CONSTRAINT chk_plan_year CHECK (year > 1701 AND year < 2100)
) ENGINE=InnoDB;

-- Bang nhat ky thay doi ke hoach TKB / xac nhan dang ky (phuc vu audit & transaction)
CREATE TABLE IF NOT EXISTS schedule_plan_log (
    log_id      INT           AUTO_INCREMENT PRIMARY KEY,
    student_id  VARCHAR(5)    NOT NULL,
    course_id   VARCHAR(8)    NOT NULL,
    sec_id      VARCHAR(8)    NOT NULL,
    semester    VARCHAR(6)    NOT NULL,
    year        DECIMAL(4,0)  NOT NULL,
    action      VARCHAR(30)   NOT NULL,
    detail      VARCHAR(255)  NULL,
    actor       VARCHAR(100)  NULL,
    logged_at   TIMESTAMP     NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_log_student FOREIGN KEY (student_id)
        REFERENCES student(ID) ON DELETE CASCADE,
    CONSTRAINT chk_log_action CHECK (
        action IN ('ADD','REMOVE','CONFIRM','UPDATE_STATUS','CONFLICT_DETECTED','CANCEL')
    )
) ENGINE=InnoDB;

-- Bang ghi chu ca nhan cho tung mon trong TKB (demo CRUD don gian)
CREATE TABLE IF NOT EXISTS course_schedule_note (
    note_id     INT           AUTO_INCREMENT PRIMARY KEY,
    student_id  VARCHAR(5)    NOT NULL,
    course_id   VARCHAR(8)    NOT NULL,
    note_text   VARCHAR(200)  NOT NULL,
    created_at  TIMESTAMP     NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at  TIMESTAMP     NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    CONSTRAINT fk_csn_student FOREIGN KEY (student_id)
        REFERENCES student(ID) ON DELETE CASCADE,
    CONSTRAINT fk_csn_course FOREIGN KEY (course_id)
        REFERENCES course(course_id) ON DELETE CASCADE
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------
-- 2. INDEXING (Slide 10)
--    Tao chi muc cho cac cot thuong xuyen dung trong JOIN / WHERE kiem tra TKB & trung lich.
--    Su dung stored helper de script chay lap lai an toan (khong loi duplicate index).
-- ---------------------------------------------------------------------

DROP PROCEDURE IF EXISTS sp_create_index_if_missing;
DELIMITER //
CREATE PROCEDURE sp_create_index_if_missing(
    IN p_table VARCHAR(64),
    IN p_index VARCHAR(64),
    IN p_cols  VARCHAR(255)
)
BEGIN
    IF NOT EXISTS (
        SELECT 1
        FROM information_schema.statistics
        WHERE table_schema = DATABASE()
          AND table_name   = p_table
          AND index_name   = p_index
    ) THEN
        SET @ddl = CONCAT('CREATE INDEX `', p_index, '` ON `', p_table, '` (', p_cols, ')');
        PREPARE stmt FROM @ddl;
        EXECUTE stmt;
        DEALLOCATE PREPARE stmt;
    END IF;
END //
DELIMITER ;

CALL sp_create_index_if_missing('section',           'idx_section_sy_slot',       'year, semester, time_slot_id');
CALL sp_create_index_if_missing('section',           'idx_section_room_sy',       'building, room_number, year, semester');
CALL sp_create_index_if_missing('takes',             'idx_takes_id_sy',           'ID, year, semester');
CALL sp_create_index_if_missing('takes',             'idx_takes_section',         'course_id, sec_id, semester, year');
CALL sp_create_index_if_missing('teaches',           'idx_teaches_id_sy',         'ID, year, semester');
CALL sp_create_index_if_missing('schedule_plan',     'idx_plan_student_sy',       'student_id, year, semester, status');
CALL sp_create_index_if_missing('schedule_plan_log', 'idx_plan_log_student_time', 'student_id, logged_at');

DROP PROCEDURE IF EXISTS sp_create_index_if_missing;

-- ---------------------------------------------------------------------
-- 3. STORED FUNCTIONS (Slide 07)
-- ---------------------------------------------------------------------

DROP FUNCTION IF EXISTS fn_slots_overlap;
DROP FUNCTION IF EXISTS fn_count_student_conflicts;
DROP FUNCTION IF EXISTS fn_missing_prereq_count;

DELIMITER //

-- Kiem tra 2 time_slot_id co bi trung/chong gio hay khong.
-- Tra ve 1 neu:
--   - cung time_slot_id (khac NULL), HOAC
--   - cung ngay (day) va giao nhau khoang [start_min, end_min)
-- Nguoc lai tra ve 0.
CREATE FUNCTION fn_slots_overlap(p_slot1 VARCHAR(4), p_slot2 VARCHAR(4))
RETURNS TINYINT
READS SQL DATA
BEGIN
    DECLARE v_cnt INT DEFAULT 0;

    IF p_slot1 IS NULL OR p_slot2 IS NULL THEN
        RETURN 0;
    END IF;

    IF p_slot1 = p_slot2 THEN
        RETURN 1;
    END IF;

    SELECT COUNT(*) INTO v_cnt
    FROM time_slot t1
    JOIN time_slot t2 ON t1.day = t2.day
    WHERE t1.time_slot_id = p_slot1
      AND t2.time_slot_id = p_slot2
      AND (t1.start_hr * 60 + t1.start_min) < (t2.end_hr * 60 + t2.end_min)
      AND (t2.start_hr * 60 + t2.start_min) < (t1.end_hr * 60 + t1.end_min);

    RETURN IF(v_cnt > 0, 1, 0);
END //

-- Dem so cap lop hoc phan bi trung lich cua mot sinh vien trong 1 hoc ky
-- (bao gom ca takes vs takes, plan vs takes, plan vs plan voi status PLANNED/CONFLICT)
CREATE FUNCTION fn_count_student_conflicts(
    p_student_id VARCHAR(5),
    p_semester   VARCHAR(6),
    p_year       DECIMAL(4,0)
)
RETURNS INT
READS SQL DATA
BEGIN
    DECLARE v_cnt INT DEFAULT 0;

    WITH stu_secs AS (
        SELECT tk.course_id, tk.sec_id, tk.semester, tk.year, s.time_slot_id, 'TAKES' AS src
        FROM takes tk
        JOIN section s
          ON s.course_id = tk.course_id
         AND s.sec_id    = tk.sec_id
         AND s.semester  = tk.semester
         AND s.year      = tk.year
        WHERE tk.ID = p_student_id
          AND tk.semester = p_semester
          AND tk.year = p_year
        UNION ALL
        SELECT sp.course_id, sp.sec_id, sp.semester, sp.year, s.time_slot_id, 'PLAN' AS src
        FROM schedule_plan sp
        JOIN section s
          ON s.course_id = sp.course_id
         AND s.sec_id    = sp.sec_id
         AND s.semester  = sp.semester
         AND s.year      = sp.year
        WHERE sp.student_id = p_student_id
          AND sp.semester   = p_semester
          AND sp.year       = p_year
          AND sp.status IN ('PLANNED', 'CONFLICT')
    )
    SELECT COUNT(*) INTO v_cnt
    FROM stu_secs a
    JOIN stu_secs b
      ON (a.course_id < b.course_id OR (a.course_id = b.course_id AND a.sec_id < b.sec_id))
    WHERE fn_slots_overlap(a.time_slot_id, b.time_slot_id) = 1;

    RETURN v_cnt;
END //

-- Dem so mon tien quyet truc tiep con thieu cua sinh vien (chua co trong takes voi diem dat != 'F')
CREATE FUNCTION fn_missing_prereq_count(
    p_student_id VARCHAR(5),
    p_course_id  VARCHAR(8)
)
RETURNS INT
READS SQL DATA
BEGIN
    DECLARE v_cnt INT DEFAULT 0;

    SELECT COUNT(*) INTO v_cnt
    FROM prereq p
    WHERE p.course_id = p_course_id
      AND NOT EXISTS (
          SELECT 1
          FROM takes tk
          WHERE tk.ID = p_student_id
            AND tk.course_id = p.prereq_id
            AND (tk.grade IS NULL OR TRIM(tk.grade) <> 'F')
      );

    RETURN v_cnt;
END //

DELIMITER ;

-- ---------------------------------------------------------------------
-- 4. VIEWS (Slide 05)
-- ---------------------------------------------------------------------

-- 4.1 View TKB tong hop cac lop hoc phan (LEFT JOIN de khong mat 49 section thieu time_slot)
CREATE OR REPLACE VIEW v_section_timetable AS
SELECT
    s.course_id,
    c.title         AS course_title,
    c.dept_name,
    c.credits,
    s.sec_id,
    s.semester,
    s.year,
    s.building,
    s.room_number,
    cr.capacity     AS room_capacity,
    s.time_slot_id,
    ts.day,
    ts.start_hr,
    ts.start_min,
    ts.end_hr,
    ts.end_min,
    CASE WHEN ts.day IS NOT NULL THEN ts.start_hr * 60 + ts.start_min ELSE NULL END AS start_total_min,
    CASE WHEN ts.day IS NOT NULL THEN ts.end_hr * 60 + ts.end_min     ELSE NULL END AS end_total_min,
    CASE
        WHEN ts.day IS NOT NULL THEN
            CONCAT(
                LPAD(ts.start_hr, 2, '0'), ':', LPAD(ts.start_min, 2, '0'),
                '-',
                LPAD(ts.end_hr, 2, '0'),   ':', LPAD(ts.end_min, 2, '0')
            )
        ELSE 'CHUA_DINH_NGHIA'
    END AS time_range,
    CASE
        WHEN ts.day IS NOT NULL THEN 'DEFINED'
        ELSE 'MISSING_TIME_SLOT'
    END AS time_slot_status,
    th.ID           AS instructor_id,
    i.name          AS instructor_name
FROM section s
JOIN course c ON c.course_id = s.course_id
LEFT JOIN classroom cr ON cr.building = s.building AND cr.room_number = s.room_number
LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id
LEFT JOIN teaches th
  ON th.course_id = s.course_id
 AND th.sec_id    = s.sec_id
 AND th.semester  = s.semester
 AND th.year      = s.year
LEFT JOIN instructor i ON i.ID = th.ID;

-- 4.2 View tat ca cac cap time_slot_id bi chong gio (VD: C va H trung sang Thu Tu!)
CREATE OR REPLACE VIEW v_time_slot_overlap AS
SELECT DISTINCT
    t1.time_slot_id AS slot_1,
    t2.time_slot_id AS slot_2,
    t1.day,
    CONCAT(LPAD(t1.start_hr,2,'0'),':',LPAD(t1.start_min,2,'0'),'-',LPAD(t1.end_hr,2,'0'),':',LPAD(t1.end_min,2,'0')) AS range_1,
    CONCAT(LPAD(t2.start_hr,2,'0'),':',LPAD(t2.start_min,2,'0'),'-',LPAD(t2.end_hr,2,'0'),':',LPAD(t2.end_min,2,'0')) AS range_2
FROM time_slot t1
JOIN time_slot t2
  ON t1.day = t2.day
 AND t1.time_slot_id < t2.time_slot_id
 AND (t1.start_hr * 60 + t1.start_min) < (t2.end_hr * 60 + t2.end_min)
 AND (t2.start_hr * 60 + t2.start_min) < (t1.end_hr * 60 + t1.end_min);

-- 4.3 View trung lich phong hoc trong cung hoc ky
CREATE OR REPLACE VIEW v_room_conflicts AS
SELECT
    a.semester,
    a.year,
    a.building,
    a.room_number,
    a.course_id AS course_1, a.sec_id AS sec_1, a.time_slot_id AS slot_1,
    b.course_id AS course_2, b.sec_id AS sec_2, b.time_slot_id AS slot_2,
    CASE WHEN a.time_slot_id = b.time_slot_id THEN 'SAME_SLOT' ELSE 'TIME_OVERLAP' END AS conflict_type
FROM section a
JOIN section b
  ON a.semester    = b.semester
 AND a.year        = b.year
 AND a.building    = b.building
 AND a.room_number = b.room_number
 AND (a.course_id < b.course_id OR (a.course_id = b.course_id AND a.sec_id < b.sec_id))
WHERE fn_slots_overlap(a.time_slot_id, b.time_slot_id) = 1;

-- 4.4 View trung lich giang day cua giang vien
CREATE OR REPLACE VIEW v_instructor_conflicts AS
SELECT
    t1.ID       AS instructor_id,
    i.name      AS instructor_name,
    t1.semester,
    t1.year,
    s1.course_id AS course_1, s1.sec_id AS sec_1, s1.time_slot_id AS slot_1,
    CONCAT(s1.building, ' ', s1.room_number) AS room_1,
    s2.course_id AS course_2, s2.sec_id AS sec_2, s2.time_slot_id AS slot_2,
    CONCAT(s2.building, ' ', s2.room_number) AS room_2,
    CASE WHEN s1.time_slot_id = s2.time_slot_id THEN 'SAME_SLOT' ELSE 'TIME_OVERLAP' END AS conflict_type
FROM teaches t1
JOIN teaches t2
  ON t1.ID       = t2.ID
 AND t1.semester = t2.semester
 AND t1.year     = t2.year
 AND (t1.course_id < t2.course_id OR (t1.course_id = t2.course_id AND t1.sec_id < t2.sec_id))
JOIN instructor i ON i.ID = t1.ID
JOIN section s1
  ON s1.course_id = t1.course_id AND s1.sec_id = t1.sec_id
 AND s1.semester  = t1.semester  AND s1.year   = t1.year
JOIN section s2
  ON s2.course_id = t2.course_id AND s2.sec_id = t2.sec_id
 AND s2.semester  = t2.semester  AND s2.year   = t2.year
WHERE fn_slots_overlap(s1.time_slot_id, s2.time_slot_id) = 1;

-- 4.5 View trung lich trong dang ky chinh thuc (takes) cua sinh vien
CREATE OR REPLACE VIEW v_student_takes_conflicts AS
SELECT
    tk1.ID       AS student_id,
    st.name      AS student_name,
    tk1.semester,
    tk1.year,
    s1.course_id AS course_1, s1.sec_id AS sec_1, s1.time_slot_id AS slot_1,
    s2.course_id AS course_2, s2.sec_id AS sec_2, s2.time_slot_id AS slot_2,
    CASE WHEN s1.time_slot_id = s2.time_slot_id THEN 'SAME_SLOT' ELSE 'TIME_OVERLAP' END AS conflict_type
FROM takes tk1
JOIN takes tk2
  ON tk1.ID       = tk2.ID
 AND tk1.semester = tk2.semester
 AND tk1.year     = tk2.year
 AND (tk1.course_id < tk2.course_id OR (tk1.course_id = tk2.course_id AND tk1.sec_id < tk2.sec_id))
JOIN student st ON st.ID = tk1.ID
JOIN section s1
  ON s1.course_id = tk1.course_id AND s1.sec_id = tk1.sec_id
 AND s1.semester  = tk1.semester  AND s1.year   = tk1.year
JOIN section s2
  ON s2.course_id = tk2.course_id AND s2.sec_id = tk2.sec_id
 AND s2.semester  = tk2.semester  AND s2.year   = tk2.year
WHERE fn_slots_overlap(s1.time_slot_id, s2.time_slot_id) = 1;

-- 4.6 View si so lop hoc phan & canh bao qua tai phong (bao gom ca lop 0 sinh vien)
CREATE OR REPLACE VIEW v_section_enrollment AS
SELECT
    s.course_id,
    c.title         AS course_title,
    c.dept_name,
    s.sec_id,
    s.semester,
    s.year,
    s.building,
    s.room_number,
    s.time_slot_id,
    cr.capacity,
    COUNT(tk.ID)    AS enrolled_count,
    ROUND(COUNT(tk.ID) * 100.0 / NULLIF(cr.capacity, 0), 1) AS fill_pct,
    CASE
        WHEN cr.capacity IS NULL THEN 'NO_CAPACITY'
        WHEN COUNT(tk.ID) > cr.capacity THEN 'OVERLOADED'
        WHEN COUNT(tk.ID) = cr.capacity THEN 'FULL'
        ELSE 'OK'
    END AS capacity_status
FROM section s
JOIN course c ON c.course_id = s.course_id
LEFT JOIN classroom cr ON cr.building = s.building AND cr.room_number = s.room_number
LEFT JOIN takes tk
  ON tk.course_id = s.course_id
 AND tk.sec_id    = s.sec_id
 AND tk.semester  = s.semester
 AND tk.year      = s.year
GROUP BY
    s.course_id, c.title, c.dept_name,
    s.sec_id, s.semester, s.year,
    s.building, s.room_number, s.time_slot_id, cr.capacity;

-- 4.7 View TKB hop nhat cua sinh vien (TAKES + PLAN)
CREATE OR REPLACE VIEW v_student_timetable AS
SELECT
    tk.ID AS student_id,
    'TAKES' AS source,
    COALESCE(NULLIF(TRIM(tk.grade), ''), 'IN_PROG') AS status_or_grade,
    vt.*
FROM takes tk
JOIN v_section_timetable vt
  ON vt.course_id = tk.course_id
 AND vt.sec_id    = tk.sec_id
 AND vt.semester  = tk.semester
 AND vt.year      = tk.year
UNION ALL
SELECT
    sp.student_id,
    'PLAN' AS source,
    sp.status AS status_or_grade,
    vt.*
FROM schedule_plan sp
JOIN v_section_timetable vt
  ON vt.course_id = sp.course_id
 AND vt.sec_id    = sp.sec_id
 AND vt.semester  = sp.semester
 AND vt.year      = sp.year
WHERE sp.status <> 'CANCELLED';

-- 4.8 View hoc phan tien quyet truc tiep & gian tiep (CTE DE QUY CHONG VONG LAP!)
--     Thuc te university_large co 2 cycle: 852 <-> 133 va 864 <-> 634.
--     Neu khong co path guard, MySQL se dung loi 3636 (exceeded cte_max_recursion_depth).
CREATE OR REPLACE VIEW v_prereq_closure AS
WITH RECURSIVE rp (course_id, prereq_id, depth, path, is_cycle) AS (
    SELECT
        p.course_id,
        p.prereq_id,
        1 AS depth,
        CAST(CONCAT(',', p.course_id, ',', p.prereq_id, ',') AS CHAR(500)) AS path,
        0 AS is_cycle
    FROM prereq p
    UNION ALL
    SELECT
        rp.course_id,
        p.prereq_id,
        rp.depth + 1,
        CAST(CONCAT(rp.path, p.prereq_id, ',') AS CHAR(500)),
        IF(LOCATE(CONCAT(',', p.prereq_id, ','), rp.path) > 0, 1, 0)
    FROM rp
    JOIN prereq p ON p.course_id = rp.prereq_id
    WHERE rp.is_cycle = 0
      AND rp.depth < 12
)
SELECT
    course_id,
    prereq_id,
    MIN(depth) AS min_depth,
    MAX(is_cycle) AS has_cycle,
    CASE WHEN MIN(depth) = 1 THEN 'DIRECT' ELSE 'INDIRECT' END AS prereq_type
FROM rp
WHERE prereq_id <> course_id
GROUP BY course_id, prereq_id;

-- 4.9 View phat hien chu trinh (cycle) trong bang prereq
CREATE OR REPLACE VIEW v_prereq_cycles AS
WITH RECURSIVE rp (start_course, current_course, depth, path, is_cycle) AS (
    SELECT
        p.course_id,
        p.prereq_id,
        1,
        CAST(CONCAT(p.course_id, ' -> ', p.prereq_id) AS CHAR(500)),
        IF(p.prereq_id = p.course_id, 1, 0)
    FROM prereq p
    UNION ALL
    SELECT
        rp.start_course,
        p.prereq_id,
        rp.depth + 1,
        CAST(CONCAT(rp.path, ' -> ', p.prereq_id) AS CHAR(500)),
        IF(p.prereq_id = rp.start_course, 1, 0)
    FROM rp
    JOIN prereq p ON p.course_id = rp.current_course
    WHERE rp.is_cycle = 0
      AND rp.depth < 8
      AND LOCATE(CONCAT('-> ', p.prereq_id, ' '), CONCAT(rp.path, ' ')) = 0
)
SELECT start_course, depth, path AS cycle_path
FROM rp
WHERE is_cycle = 1;

-- ---------------------------------------------------------------------
-- 5. TRIGGERS ON schedule_plan (Slide 07)
-- ---------------------------------------------------------------------

DROP TRIGGER IF EXISTS trg_schedule_plan_bi;
DROP TRIGGER IF EXISTS trg_schedule_plan_ai;
DROP TRIGGER IF EXISTS trg_schedule_plan_au;
DROP TRIGGER IF EXISTS trg_schedule_plan_ad;

DELIMITER //

-- BEFORE INSERT:
--   1. Chan neu sinh vien da co dung lop hoc phan nay trong takes.
--   2. Tu dong danh dau status = 'CONFLICT' neu trung/chong gio voi takes hoac ke hoach khac.
CREATE TRIGGER trg_schedule_plan_bi
BEFORE INSERT ON schedule_plan
FOR EACH ROW
BEGIN
    DECLARE v_taken INT DEFAULT 0;
    DECLARE v_new_slot VARCHAR(4);
    DECLARE v_conflict INT DEFAULT 0;

    SELECT COUNT(*) INTO v_taken
    FROM takes
    WHERE ID = NEW.student_id
      AND course_id = NEW.course_id
      AND sec_id    = NEW.sec_id
      AND semester  = NEW.semester
      AND year      = NEW.year;

    IF v_taken > 0 THEN
        SIGNAL SQLSTATE '45000'
            SET MESSAGE_TEXT = 'Sinh vien da dang ky lop hoc phan nay trong bang takes.';
    END IF;

    IF NEW.status IN ('PLANNED', 'CONFLICT') THEN
        SELECT time_slot_id INTO v_new_slot
        FROM section
        WHERE course_id = NEW.course_id
          AND sec_id    = NEW.sec_id
          AND semester  = NEW.semester
          AND year      = NEW.year;

        -- Kiem tra trung voi takes trong cung ky
        SELECT COUNT(*) INTO v_conflict
        FROM takes tk
        JOIN section s
          ON s.course_id = tk.course_id AND s.sec_id = tk.sec_id
         AND s.semester  = tk.semester  AND s.year   = tk.year
        WHERE tk.ID = NEW.student_id
          AND tk.semester = NEW.semester
          AND tk.year     = NEW.year
          AND fn_slots_overlap(s.time_slot_id, v_new_slot) = 1;

        -- Kiem tra trung voi cac muc khac trong schedule_plan
        IF v_conflict = 0 THEN
            SELECT COUNT(*) INTO v_conflict
            FROM schedule_plan sp
            JOIN section s
              ON s.course_id = sp.course_id AND s.sec_id = sp.sec_id
             AND s.semester  = sp.semester  AND s.year   = sp.year
            WHERE sp.student_id = NEW.student_id
              AND sp.semester   = NEW.semester
              AND sp.year       = NEW.year
              AND sp.status IN ('PLANNED', 'CONFLICT')
              AND NOT (sp.course_id = NEW.course_id AND sp.sec_id = NEW.sec_id)
              AND fn_slots_overlap(s.time_slot_id, v_new_slot) = 1;
        END IF;

        IF v_conflict > 0 THEN
            SET NEW.status = 'CONFLICT';
            IF NEW.note IS NULL OR TRIM(NEW.note) = '' THEN
                SET NEW.note = 'Canh bao tu Trigger: trung/chong khung gio';
            END IF;
        END IF;
    END IF;
END //

-- AFTER INSERT: ghi log ADD (hoac CONFLICT_DETECTED neu bi trung)
CREATE TRIGGER trg_schedule_plan_ai
AFTER INSERT ON schedule_plan
FOR EACH ROW
BEGIN
    INSERT INTO schedule_plan_log
        (student_id, course_id, sec_id, semester, year, action, detail, actor)
    VALUES
        (NEW.student_id, NEW.course_id, NEW.sec_id, NEW.semester, NEW.year,
         IF(NEW.status = 'CONFLICT', 'CONFLICT_DETECTED', 'ADD'),
         CONCAT('status=', NEW.status, IF(NEW.note IS NOT NULL, CONCAT('; ', NEW.note), '')),
         CURRENT_USER());
END //

-- AFTER UPDATE: ghi log khi doi trang thai
CREATE TRIGGER trg_schedule_plan_au
AFTER UPDATE ON schedule_plan
FOR EACH ROW
BEGIN
    IF OLD.status <> NEW.status THEN
        INSERT INTO schedule_plan_log
            (student_id, course_id, sec_id, semester, year, action, detail, actor)
        VALUES
            (NEW.student_id, NEW.course_id, NEW.sec_id, NEW.semester, NEW.year,
             CASE
                 WHEN NEW.status = 'CONFIRMED' THEN 'CONFIRM'
                 WHEN NEW.status = 'CANCELLED' THEN 'CANCEL'
                 ELSE 'UPDATE_STATUS'
             END,
             CONCAT(OLD.status, ' -> ', NEW.status),
             CURRENT_USER());
    END IF;
END //

-- AFTER DELETE: ghi log REMOVE
CREATE TRIGGER trg_schedule_plan_ad
AFTER DELETE ON schedule_plan
FOR EACH ROW
BEGIN
    INSERT INTO schedule_plan_log
        (student_id, course_id, sec_id, semester, year, action, detail, actor)
    VALUES
        (OLD.student_id, OLD.course_id, OLD.sec_id, OLD.semester, OLD.year,
         'REMOVE',
         CONCAT('Removed from plan (old status=', OLD.status, ')'),
         CURRENT_USER());
END //

DELIMITER ;

-- ---------------------------------------------------------------------
-- 6. STORED PROCEDURES (Slide 07 & Slide 08)
-- ---------------------------------------------------------------------

DROP PROCEDURE IF EXISTS sp_get_student_timetable;
DROP PROCEDURE IF EXISTS sp_check_section_conflict;
DROP PROCEDURE IF EXISTS sp_confirm_plan_transaction;

DELIMITER //

-- 6.1 Lay TKB ca nhan cua sinh vien trong 1 hoc ky (sap xep theo thu & gio)
CREATE PROCEDURE sp_get_student_timetable(
    IN p_student_id VARCHAR(5),
    IN p_semester   VARCHAR(6),
    IN p_year       DECIMAL(4,0)
)
BEGIN
    SELECT
        source,
        status_or_grade,
        course_id,
        sec_id,
        course_title,
        credits,
        COALESCE(day, '-') AS day,
        time_range,
        time_slot_id,
        CONCAT(COALESCE(building,'?'), ' ', COALESCE(room_number,'?')) AS room,
        COALESCE(instructor_name, '(chua phan cong)') AS instructor
    FROM v_student_timetable
    WHERE student_id = p_student_id
      AND semester   = p_semester
      AND year       = p_year
    ORDER BY
        FIELD(day, 'M','T','W','R','F','S','U'),
        start_total_min IS NULL,
        start_total_min,
        course_id,
        sec_id;
END //

-- 6.2 Kiem tra xem 1 lop hoc phan co trung lich voi TKB hien tai (takes + plan) cua sinh vien khong
CREATE PROCEDURE sp_check_section_conflict(
    IN p_student_id VARCHAR(5),
    IN p_course_id  VARCHAR(8),
    IN p_sec_id     VARCHAR(8),
    IN p_semester   VARCHAR(6),
    IN p_year       DECIMAL(4,0)
)
BEGIN
    DECLARE v_new_slot VARCHAR(4);

    SELECT time_slot_id INTO v_new_slot
    FROM section
    WHERE course_id = p_course_id
      AND sec_id    = p_sec_id
      AND semester  = p_semester
      AND year      = p_year;

    SELECT
        'TAKES' AS conflict_source,
        tk.course_id,
        tk.sec_id,
        c.title,
        s.time_slot_id AS existing_slot,
        v_new_slot     AS target_slot,
        CASE WHEN s.time_slot_id = v_new_slot THEN 'SAME_SLOT' ELSE 'TIME_OVERLAP' END AS conflict_type
    FROM takes tk
    JOIN section s
      ON s.course_id = tk.course_id AND s.sec_id = tk.sec_id
     AND s.semester  = tk.semester  AND s.year   = tk.year
    JOIN course c ON c.course_id = tk.course_id
    WHERE tk.ID = p_student_id
      AND tk.semester = p_semester
      AND tk.year     = p_year
      AND fn_slots_overlap(s.time_slot_id, v_new_slot) = 1
    UNION ALL
    SELECT
        CONCAT('PLAN(', sp.status, ')') AS conflict_source,
        sp.course_id,
        sp.sec_id,
        c.title,
        s.time_slot_id AS existing_slot,
        v_new_slot     AS target_slot,
        CASE WHEN s.time_slot_id = v_new_slot THEN 'SAME_SLOT' ELSE 'TIME_OVERLAP' END AS conflict_type
    FROM schedule_plan sp
    JOIN section s
      ON s.course_id = sp.course_id AND s.sec_id = sp.sec_id
     AND s.semester  = sp.semester  AND s.year   = sp.year
    JOIN course c ON c.course_id = sp.course_id
    WHERE sp.student_id = p_student_id
      AND sp.semester   = p_semester
      AND sp.year       = p_year
      AND sp.status IN ('PLANNED', 'CONFLICT')
      AND NOT (sp.course_id = p_course_id AND sp.sec_id = p_sec_id)
      AND fn_slots_overlap(s.time_slot_id, v_new_slot) = 1;
END //

-- 6.3 Transaction xac nhan tat ca muc PLANNED trong schedule_plan vao takes (CO ROLLBACK khi loi!)
CREATE PROCEDURE sp_confirm_plan_transaction(
    IN  p_student_id VARCHAR(5),
    IN  p_semester   VARCHAR(6),
    IN  p_year       DECIMAL(4,0),
    OUT p_confirmed  INT,
    OUT p_message    VARCHAR(255)
)
proc_block: BEGIN
    DECLARE v_conflict_cnt INT DEFAULT 0;
    DECLARE v_planned_cnt  INT DEFAULT 0;
    DECLARE v_prereq_miss  INT DEFAULT 0;
    DECLARE v_sql_err      TEXT;

    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        GET DIAGNOSTICS CONDITION 1 v_sql_err = MESSAGE_TEXT;
        ROLLBACK;
        SET p_confirmed = 0;
        SET p_message = CONCAT('ROLLBACK do loi SQL: ', LEFT(v_sql_err, 200));
    END;

    SET p_confirmed = 0;
    START TRANSACTION;

    SELECT COUNT(*) INTO v_planned_cnt
    FROM schedule_plan
    WHERE student_id = p_student_id
      AND semester   = p_semester
      AND year       = p_year
      AND status IN ('PLANNED', 'CONFLICT')
    FOR UPDATE;

    IF v_planned_cnt = 0 THEN
        ROLLBACK;
        SET p_message = 'Khong co lop nao o trang thai PLANNED/CONFLICT trong ky nay.';
        LEAVE proc_block;
    END IF;

    -- Kiem tra trung lich
    SET v_conflict_cnt = fn_count_student_conflicts(p_student_id, p_semester, p_year);
    IF v_conflict_cnt > 0 THEN
        ROLLBACK;
        SET p_message = CONCAT('ROLLBACK: Phat hien ', v_conflict_cnt, ' cap trung/chong lich trong ke hoach/takes.');
        LEAVE proc_block;
    END IF;

    -- Kiem tra hoc phan tien quyet truc tiep con thieu
    SELECT COALESCE(SUM(fn_missing_prereq_count(p_student_id, sp.course_id)), 0)
      INTO v_prereq_miss
    FROM schedule_plan sp
    WHERE sp.student_id = p_student_id
      AND sp.semester   = p_semester
      AND sp.year       = p_year
      AND sp.status     = 'PLANNED';

    IF v_prereq_miss > 0 THEN
        ROLLBACK;
        SET p_message = CONCAT('ROLLBACK: Thieu ', v_prereq_miss, ' hoc phan tien quyet truc tiep.');
        LEAVE proc_block;
    END IF;

    -- Ghi vao bang takes
    INSERT INTO takes (ID, course_id, sec_id, semester, year, grade)
    SELECT sp.student_id, sp.course_id, sp.sec_id, sp.semester, sp.year, NULL
    FROM schedule_plan sp
    WHERE sp.student_id = p_student_id
      AND sp.semester   = p_semester
      AND sp.year       = p_year
      AND sp.status     = 'PLANNED';

    SET p_confirmed = ROW_COUNT();

    -- Cap nhat trang thai ke hoach thanh CONFIRMED (trigger AFTER UPDATE tu dong ghi log)
    UPDATE schedule_plan
    SET status = 'CONFIRMED'
    WHERE student_id = p_student_id
      AND semester   = p_semester
      AND year       = p_year
      AND status     = 'PLANNED';

    COMMIT;
    SET p_message = CONCAT('COMMIT thanh cong: da xac nhan ', p_confirmed, ' lop hoc phan vao takes.');
END //

DELIMITER ;
