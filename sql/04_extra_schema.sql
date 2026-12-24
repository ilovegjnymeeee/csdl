-- ============================================================================
-- TỆP 04_extra_schema.sql — MỞ RỘNG SCHEMA CHO ĐỀ 08
-- (Lập thời khóa biểu cá nhân & cảnh báo trùng lịch)
--
-- Cách chạy:
--   SOURCE D:/download/csdl-main/sql/04_extra_schema.sql;
--   (Phải chạy bằng mysql.exe hoặc nút tia sét trong MySQL Workbench
--    vì file có dùng DELIMITER // cho hàm fn_slots_overlap.)
--
-- Nguyên tắc thiết kế (hay bị hỏi khi vấn đáp):
--   - KHÔNG sửa cấu trúc, khóa hay kiểu dữ liệu của các bảng core gốc
--     (student, course, section, time_slot, takes).
--   - Bổ sung đúng 1 bảng `schedule_plan` để lưu KẾ HOẠCH trước khi đăng ký thật
--     và 1 hàm `fn_slots_overlap()` dùng chung cho Q04, Q05, Q08.
-- ============================================================================

CREATE TABLE IF NOT EXISTS schedule_plan (
    -- Kiểu dữ liệu BẮT BUỘC khớp y hệt cột tham chiếu ở bảng gốc thì MySQL
    -- mới cho tạo Khóa ngoại (FOREIGN KEY):
    student_id VARCHAR(5)   NOT NULL,   -- khớp student.ID       (VARCHAR(5))
    course_id  VARCHAR(8)   NOT NULL,   -- khớp section.course_id (VARCHAR(8))
    sec_id     VARCHAR(8)   NOT NULL,   -- khớp section.sec_id    (VARCHAR(8))
    semester   VARCHAR(6)   NOT NULL,   -- khớp section.semester  (VARCHAR(6))
    year       DECIMAL(4,0) NOT NULL,   -- khớp section.year      (DECIMAL(4,0))

    -- Trạng thái vòng đời của 1 dòng kế hoạch:
    --   PLANNED   : mới thêm vào kế hoạch, chờ xác nhận (trạng thái mặc định)
    --   CONFIRMED : đã xác nhận thành công sang bảng `takes` qua transaction Q08
    --   CONFLICT  : đánh dấu đang bị trùng lịch với lớp khác
    --   CANCELLED : tạm hủy / bỏ qua (không tính khi kiểm tra trùng hay thống kê)
    status     ENUM('PLANNED','CONFIRMED','CONFLICT','CANCELLED') NOT NULL DEFAULT 'PLANNED',

    -- Ghi chú tự do của sinh viên (cho phép NULL vì không bắt buộc nhập)
    note       VARCHAR(200) NULL,

    -- Khóa chính tổ hợp 5 cột:
    --   Đảm bảo 1 sinh viên KHÔNG THỂ thêm trùng 1 lớp học phần 2 lần trong cùng kỳ/năm.
    --   Nếu cố tình INSERT trùng 5 cột này -> MySQL báo lỗi 1062 (Duplicate entry).
    PRIMARY KEY (student_id, course_id, sec_id, semester, year),

    -- Khóa ngoại 1: mã SV phải tồn tại trong bảng `student`.
    --   Nếu INSERT mã SV không có thật (vd '99999') -> báo lỗi 1452.
    --   ON DELETE CASCADE: nếu SV bị xóa khỏi `student`, kế hoạch của SV đó tự động xóa theo.
    FOREIGN KEY (student_id) REFERENCES student(ID) ON DELETE CASCADE,

    -- Khóa ngoại 2: tổ hợp 4 cột phải tồn tại trong bảng `section`.
    --   Đảm bảo SV chỉ lập kế hoạch được cho lớp học phần thực sự có mở.
    --   Nếu INSERT lớp không tồn tại -> báo lỗi 1452.
    FOREIGN KEY (course_id, sec_id, semester, year)
        REFERENCES section(course_id, sec_id, semester, year) ON DELETE CASCADE,

    -- Ràng buộc miền giá trị (CHECK) đồng bộ với bảng `section` gốc:
    CHECK (semester IN ('Fall', 'Winter', 'Spring', 'Summer')),
    CHECK (year > 1701 AND year < 2100)
) ENGINE=InnoDB;
-- Tại sao PHẢI dùng ENGINE=InnoDB?
--   1. Chỉ InnoDB mới thực thi FOREIGN KEY (MyISAM bỏ qua FK).
--   2. Chỉ InnoDB mới hỗ trợ Transaction (START TRANSACTION / COMMIT / ROLLBACK / FOR UPDATE) ở Q08.


-- Index tăng tốc truy vấn trên bảng takes và section (tùy chọn, chỉ tạo 1 lần nếu chưa có)
--   - idx_takes_id_sy     : tăng tốc lọc takes theo (ID, year, semester) ở Q02/Q04/Q05/Q07/Q08.
--   - idx_section_sy_slot : tăng tốc lọc section theo (year, semester, time_slot_id).
-- CREATE INDEX idx_takes_id_sy     ON takes (ID, year, semester);
-- CREATE INDEX idx_section_sy_slot ON section (year, semester, time_slot_id);


-- ============================================================================
-- HÀM `fn_slots_overlap(p_s1, ps_2)` — TRÁI TIM PHÁT HIỆN TRÙNG LỊCH (Q04, Q05, Q08)
-- Ý nghĩa:
--   Nhận 2 mã khung giờ (vd 'C' và 'H').
--   Trả về 1 nếu trùng / chồng giờ, trả về 0 nếu không trùng.
--
-- Câu hỏi vấn đáp hay gặp:
--   1. Tại sao phải so sánh theo phút thay vì chỉ so sánh `s1.time_slot_id = s2.time_slot_id`?
--      -> Vì trong dữ liệu thật có cặp KHÁC mã nhưng VẪN chồng giờ:
--         slot C (M/W/F 11:00–11:50) đè lên slot H (W 10:00–12:30) vào sáng Thứ 4!
--   2. Tại sao lại kiểm tra `IF p_s1 = ps_2 THEN RETURN 1;` trước khi JOIN bảng `time_slot`?
--      -> Vì 49/100 section mang mã slot I..P KHÔNG có định nghĩa trong `time_slot`.
--         Nếu 2 lớp cùng mã 'K' thì chắc chắn trùng nhau, dù không tra được giờ!
--   3. Lớp 1 kết thúc 11:00, lớp 2 bắt đầu 11:00 thì có bị tính là trùng không?
--      -> KHÔNG! Vì dùng dấu bất đẳng thức nghiêm ngặt (< và >), coi khung giờ là
--         khoảng nửa mở [start, end). Hai lớp học sát giờ nhau vẫn hợp lệ.
-- ============================================================================
DROP FUNCTION IF EXISTS fn_slots_overlap;

DELIMITER //
CREATE FUNCTION fn_slots_overlap(p_s1 VARCHAR(4), ps_2 VARCHAR(4))
RETURNS TINYINT                                 -- trả về 1 (trùng giờ) hoặc 0 (không trùng)
READS SQL DATA                                  -- khai báo hàm có đọc bảng (time_slot) nhưng không sửa dữ liệu
BEGIN
    DECLARE v_cnt INT DEFAULT 0;                -- biến đếm số buổi bị giao nhau (mặc định 0)

    -- Trường hợp 1: 1 trong 2 lớp chưa gán khung giờ (NULL) -> chưa đủ căn cứ báo trùng
    IF p_s1 IS NULL OR ps_2 IS NULL THEN
        RETURN 0;
    END IF;

    -- Trường hợp 2: cùng mã khung giờ -> trùng luôn (bắt được cả mã I..P thiếu trong time_slot)
    IF p_s1 = ps_2 THEN
        RETURN 1;
    END IF;

    -- Trường hợp 3: khác mã khung giờ -> đổi giờ sang phút kể từ 00:00 rồi kiểm tra giao nhau:
    --   Hai khoảng [start1, end1) và [start2, end2) giao nhau khi và chỉ khi:
    --     start1 < end2  VÀ  end1 > start2
    --   (cùng ngày `t1.day = t2.day`).
    SELECT COUNT(*) INTO v_cnt                  -- đếm số cặp buổi cùng thứ bị chồng giờ
    FROM time_slot t1
    JOIN time_slot t2 ON t1.day = t2.day        -- chỉ so sánh các buổi diễn ra cùng 1 thứ (M/T/W/R/F)
    WHERE t1.time_slot_id = p_s1                -- các buổi của khung giờ thứ 1
      AND t2.time_slot_id = ps_2                -- các buổi của khung giờ thứ 2
      AND (t1.start_hr * 60 + t1.start_min) < (t2.end_hr * 60 + t2.end_min)
      AND (t1.end_hr * 60 + t1.end_min) > (t2.start_hr * 60 + t2.start_min);

    RETURN IF(v_cnt > 0, 1, 0);                 -- có ít nhất 1 buổi giao nhau -> trả 1, ngược lại trả 0
END //
DELIMITER ;
