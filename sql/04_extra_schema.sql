-- Mở rộng schema cho Đề 08: Lập thời khóa biểu & cảnh báo trùng lịch
-- Chạy bằng mysql.exe (SOURCE .../04_extra_schema.sql;) hoặc nút tia sét trong MySQL Workbench.

CREATE TABLE IF NOT EXISTS schedule_plan (
    student_id VARCHAR(5)   NOT NULL,
    course_id  VARCHAR(8)   NOT NULL,
    sec_id     VARCHAR(8)   NOT NULL,
    semester   VARCHAR(6)   NOT NULL,
    year       DECIMAL(4,0) NOT NULL,
    status     ENUM('PLANNED','CONFIRMED','CONFLICT','CANCELLED') NOT NULL DEFAULT 'PLANNED',
    note       VARCHAR(200) NULL,
    PRIMARY KEY (student_id, course_id, sec_id, semester, year),
    FOREIGN KEY (student_id) REFERENCES student(ID) ON DELETE CASCADE,
    FOREIGN KEY (course_id, sec_id, semester, year)
        REFERENCES section(course_id, sec_id, semester, year) ON DELETE CASCADE,
    CHECK (semester IN ('Fall', 'Winter', 'Spring', 'Summer')),
    CHECK (year > 1701 AND year < 2100)
) ENGINE=InnoDB;

-- Index tăng tốc truy vấn trên bảng takes và section (chỉ tạo 1 lần nếu chưa có)
-- CREATE INDEX idx_takes_id_sy     ON takes (ID, year, semester);
-- CREATE INDEX idx_section_sy_slot ON section (year, semester, time_slot_id);

-- Hàm kiểm tra 2 mã time_slot có trùng nhau hoặc chồng giờ không (dùng cho Q04, Q05, Q08)
DROP FUNCTION IF EXISTS fn_slots_overlap;

DELIMITER //
CREATE FUNCTION fn_slots_overlap(p_s1 VARCHAR(4), ps_2 VARCHAR(4))
RETURNS TINYINT -- trả về 1 nếu trùng giờ, 0 nếu không trùng
READS SQL DATA
BEGIN
    DECLARE v_cnt INT DEFAULT 0; -- biến đếm số buổi trùng (mặc định 0)

    -- 1 trong 2 lớp chưa có khung giờ (NULL) thì tính là không trùng giờ
    IF p_s1 IS NULL OR ps_2 IS NULL THEN
        RETURN 0;
    END IF;

    -- cùng mã khung giờ thì trùng luôn (bắt cả mã I..P thiếu trong time_slot)
    IF p_s1 = ps_2 THEN
        RETURN 1;
    END IF;

    -- đổi giờ sang phút, kiểm tra cùng ngày và khoảng thời gian giao nhau
    SELECT COUNT(*) INTO v_cnt -- đếm số buổi trùng lưu vào biến v_cnt
    FROM time_slot t1 JOIN time_slot t2 ON t1.day = t2.day -- chỉ so sánh các buổi cùng thứ
    WHERE t1.time_slot_id = p_s1 -- lọc mã khung giờ thứ 1
      AND t2.time_slot_id = ps_2 -- lọc mã khung giờ thứ 2
      AND (t1.start_hr * 60 + t1.start_min) < (t2.end_hr * 60 + t2.end_min)
      AND (t1.end_hr * 60 + t1.end_min) > (t2.start_hr * 60 + t2.start_min); -- chắc chắn đè giờ nhau

    RETURN IF(v_cnt > 0, 1, 0); -- đúng (> 0) thì trả 1, sai (= 0) thì trả 0
END //
DELIMITER ;
