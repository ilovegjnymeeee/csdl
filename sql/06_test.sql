-- ============================================================================
-- TỆP 06_test.sql — KIỂM THỬ TOÀN BỘ 8 NHIỆM VỤ SQL (Q01 - Q08) — ĐỀ 08
-- Mục đích:
--   Kiểm tra lại dữ liệu nền, bảng mở rộng `schedule_plan`, hàm `fn_slots_overlap`
--   và toàn bộ nghiệp vụ: tìm lớp, xem TKB, bắt trùng lịch, CRUD, thống kê,
--   và transaction xác nhận (COMMIT / ROLLBACK).
--
-- Cách chạy (dùng mysql.exe vì Q08 có DELIMITER //):
--   SOURCE D:/download/csdl-main/sql/06_test.sql;
--
-- LƯU Ý: Chọn đúng schema riêng của nhóm, KHÔNG chạy trên `university_large`.
-- ============================================================================
USE university_btl_nhom04;


-- ============================================================================
-- Q01: TÌM LỚP HỌC PHẦN MỞ THEO HỌC KỲ, NĂM, MÃ MÔN HOẶC TÊN MÔN
-- Ca thử T01/T02:
--   - Tìm các lớp mở ở học kỳ 'Fall' năm 2009 có tên môn chứa 'Law'
--     HOẶC mã môn chứa '105'.
--   - Kết quả mong đợi: trả về lớp 105-1 (slot C, có đủ 3 buổi M/W/F)
--     VÀ lớp 960-1 (slot J, KHÔNG có trong bảng time_slot nên day/giờ = NULL).
--
-- [VÌ SAO LÀM NÀY MÀ KHÔNG LÀM KIA?]
--   1. LEFT JOIN time_slot (không dùng INNER JOIN):
--      49/100 section mang mã slot I..P không có trong time_slot -> INNER JOIN làm mất lớp 960-1.
--   2. INNER JOIN course (không cần LEFT JOIN):
--      mọi section hợp lệ đều có FK trỏ về course -> không tồn tại section mồ côi.
--   3. Bọc ngoặc (title LIKE ... OR course_id LIKE ...) (không bỏ ngoặc):
--      toán tử AND ưu tiên hơn OR -> nếu bỏ ngoặc sẽ lọt cả lớp '105' của kỳ/năm KHÁC!
--   4. Dùng LIKE '%...%' (không dùng '='):
--      hỗ trợ tìm kiếm gần đúng theo từ khóa người dùng nhập.
-- ============================================================================
SELECT
    s.course_id, s.sec_id, s.semester, s.year,      -- khóa chính 4 cột xác định duy nhất 1 lớp học phần
    s.building, s.room_number, s.time_slot_id,      -- phòng học và mã khung giờ của lớp
    c.title, c.dept_name, c.credits,                -- tên môn, khoa, số tín chỉ (lấy từ bảng course)
    ts.day, ts.start_hr, ts.start_min,              -- thứ và giờ bắt đầu (NULL nếu slot thiếu trong time_slot)
    ts.end_hr, ts.end_min                           -- giờ kết thúc (NULL nếu slot thiếu trong time_slot)
FROM section s
-- INNER JOIN vì mọi section hợp lệ đều phải thuộc 1 môn có trong bảng course (FK)
INNER JOIN course c
    ON s.course_id = c.course_id
-- BẮT BUỘC dùng LEFT JOIN (không dùng INNER JOIN):
-- vì trong bộ dữ liệu gốc có 49/100 section mang mã slot I..P không tồn tại
-- trong bảng time_slot. Nếu dùng INNER JOIN, lớp 960-1 (slot J) sẽ bị mất!
LEFT JOIN time_slot ts
    ON s.time_slot_id = ts.time_slot_id
WHERE s.semester = 'Fall'                           -- lọc đúng học kỳ
  AND s.year = 2009                                 -- lọc đúng năm học
  -- Dùng ngoặc đơn bao quanh OR để AND phía trên luôn áp dụng cho cả 2 điều kiện lọc
  AND (c.title LIKE '%Law%' OR s.course_id LIKE '%105%')
ORDER BY s.course_id ASC, s.sec_id ASC;             -- sắp xếp gọn theo mã môn rồi mã lớp


-- ============================================================================
-- Q02: XEM THỜI KHÓA BIỂU CÁ NHÂN (GỘP `takes` + `schedule_plan`)
-- Ca thử T03/T04:
--   - SV '123' (Wingb), học kỳ 'Fall' 2009.
--   - Gom cả lớp ĐÃ đăng ký chính thức (takes) lẫn lớp ĐANG lên kế hoạch (schedule_plan).
--   - Kết quả mong đợi:
--     * 105-1 (PLANNED, slot C: M/W/F 11:00-11:50) -> 3 dòng
--     * 242-1 (PLANNED, slot C: M/W/F 11:00-11:50) -> 3 dòng
--     * 304-1 (PLANNED, slot H: W 10:00-12:30)     -> 1 dòng (chồng giờ với C sáng T4)
--     * 486-1 (ENROLLED, slot K: thiếu trong time_slot) -> 1 dòng ở cuối (day = NULL)
--
-- [VÌ SAO LÀM NÀY MÀ KHÔNG LÀM KIA?]
--   1. UNION ALL (không dùng UNION):
--      2 nhánh đã có nhãn source khác nhau ('ENROLLED' vs 'PLANNED') nên không trùng;
--      dùng UNION sẽ tốn thêm bước sort/khử trùng không cần thiết.
--   2. UNION ALL (không dùng JOIN giữa takes và schedule_plan):
--      ta cần GỘP danh sách theo chiều dọc (thêm dòng), không phải ghép ngang 2 bảng.
--   3. JOIN section khớp đủ 4 cột (không chỉ course_id):
--      khóa chính của section gồm 4 cột; nếu chỉ khớp course_id sẽ nhân bản sai dòng.
--   4. ORDER BY day IS NULL, FIELD(day, 'M','T','W','R','F') (không ORDER BY day):
--      xếp alphabet sẽ ra F, M, R, T, W và trong MySQL giá trị NULL mặc định nhảy lên ĐẦU!
-- ============================================================================
-- Nhánh 1: các lớp sinh viên ĐÃ đăng ký chính thức trong bảng `takes`
SELECT
    'ENROLLED' AS source,                           -- gắn nhãn nguồn để phân biệt với lớp kế hoạch
    t.ID AS student_id,                             -- đổi tên cột ID -> student_id cho khớp với nhánh 2
    t.course_id, t.sec_id, t.semester, t.year,
    c.title, c.dept_name, c.credits,
    s.building, s.room_number, s.time_slot_id,
    ts.day, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min
FROM takes t
INNER JOIN course c
    ON t.course_id = c.course_id                    -- ghép course để lấy tên môn, khoa, tín chỉ
-- Khóa chính của section gồm 4 cột nên phải JOIN khớp ĐỦ cả 4 cột để không nhân dòng
INNER JOIN section s
    ON t.course_id = s.course_id
   AND t.sec_id    = s.sec_id
   AND t.semester  = s.semester
   AND t.year      = s.year
-- LEFT JOIN để giữ cả lớp chưa có định nghĩa giờ học (vd: 486-1 slot K)
LEFT JOIN time_slot ts
    ON s.time_slot_id = ts.time_slot_id
WHERE t.ID = '123'                                  -- trong bảng takes, mã SV tên là ID
  AND t.semester = 'Fall'
  AND t.year = 2009

UNION ALL
-- Dùng UNION ALL (không dùng UNION) để giữ nguyên mọi dòng và chạy nhanh hơn
-- vì 2 nhánh đã có nhãn `source` khác nhau ('ENROLLED' vs 'PLANNED').

-- Nhánh 2: các lớp sinh viên ĐANG lên kế hoạch trong bảng `schedule_plan`
SELECT
    'PLANNED' AS source,                            -- gắn nhãn nguồn là lớp kế hoạch
    p.student_id,                                   -- số lượng và thứ tự cột PHẢI khớp hệt nhánh 1
    p.course_id, p.sec_id, p.semester, p.year,
    c.title, c.dept_name, c.credits,
    s.building, s.room_number, s.time_slot_id,
    ts.day, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min
FROM schedule_plan p
INNER JOIN course c
    ON p.course_id = c.course_id
INNER JOIN section s
    ON p.course_id = s.course_id
   AND p.sec_id    = s.sec_id
   AND p.semester  = s.semester
   AND p.year      = s.year
LEFT JOIN time_slot ts
    ON s.time_slot_id = ts.time_slot_id
WHERE p.student_id = '123'                          -- trong schedule_plan, mã SV tên là student_id
  AND p.semester = 'Fall'
  AND p.year = 2009
-- ORDER BY áp dụng cho toàn bộ kết quả sau UNION ALL:
ORDER BY
    day IS NULL,                                    -- FALSE (0) lên trước, TRUE (1 - NULL) xuống cuối bảng
    FIELD(day, 'M', 'T', 'W', 'R', 'F'),            -- ép đúng thứ tự Thứ 2 -> Thứ 6 (thay vì A-Z: F, M, R, T, W)
    start_hr ASC,                                   -- cùng thứ thì xếp theo giờ bắt đầu tăng dần
    start_min ASC;                                  -- cùng giờ thì xếp theo phút bắt đầu tăng dần


-- ============================================================================
-- Q03: LỊCH TUẦN — ĐÁNH DẤU LỚP THIẾU KHUNG GIỜ (MISSING_SLOT)
-- Ca thử T05/T06:
--   - Mở rộng từ Q02: thêm cột `slot_status` để chương trình C dễ phân loại
--     lớp vẽ lên lưới T2-T6 (`HAS_SLOT`) và lớp đưa vào mục "Chưa có giờ" (`MISSING_SLOT`).
--   - Kết quả mong đợi: giống Q02, riêng lớp 486-1 (slot K) có `slot_status = 'MISSING_SLOT'`.
--
-- [VÌ SAO LÀM NÀY MÀ KHÔNG LÀM KIA?]
--   1. Kiểm tra ts.day IS NULL (không kiểm tra s.time_slot_id IS NULL):
--      lớp 486-1 vẫn CÓ s.time_slot_id = 'K' (không NULL!), nhưng 'K' không tồn tại
--      trong bảng time_slot nên ts.day mới là NULL.
--   2. Đánh dấu sẵn slot_status trong SQL (không để C tự suy luận chuỗi rỗng):
--      test SQL độc lập vẫn rõ nghĩa, giảm logic lặp lại ở phía ứng dụng C.
-- ============================================================================
-- Nhánh 1: lớp đã đăng ký chính thức (`takes`)
SELECT
    'ENROLLED' AS source,
    CASE
        WHEN ts.day IS NULL THEN 'MISSING_SLOT'     -- LEFT JOIN không tìm thấy mã slot trong time_slot
        ELSE 'HAS_SLOT'                             -- có đủ thứ và giờ học -> vẽ được lên lịch tuần
    END AS slot_status,
    t.ID AS student_id, t.course_id, t.sec_id, t.semester, t.year,
    c.title, c.dept_name, c.credits,
    s.building, s.room_number, s.time_slot_id,
    ts.day, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min
FROM takes t
INNER JOIN course c
    ON t.course_id = c.course_id
INNER JOIN section s
    ON t.course_id = s.course_id
   AND t.sec_id    = s.sec_id
   AND t.semester  = s.semester
   AND t.year      = s.year
LEFT JOIN time_slot ts
    ON s.time_slot_id = ts.time_slot_id
WHERE t.ID = '123'
  AND t.semester = 'Fall'
  AND t.year = 2009

UNION ALL

-- Nhánh 2: lớp đang trong kế hoạch (`schedule_plan`)
SELECT
    'PLANNED' AS source,
    CASE
        WHEN ts.day IS NULL THEN 'MISSING_SLOT'
        ELSE 'HAS_SLOT'
    END AS slot_status,
    p.student_id, p.course_id, p.sec_id, p.semester, p.year,
    c.title, c.dept_name, c.credits,
    s.building, s.room_number, s.time_slot_id,
    ts.day, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min
FROM schedule_plan p
INNER JOIN course c
    ON p.course_id = c.course_id
INNER JOIN section s
    ON p.course_id = s.course_id
   AND p.sec_id    = s.sec_id
   AND p.semester  = s.semester
   AND p.year      = s.year
LEFT JOIN time_slot ts
    ON s.time_slot_id = ts.time_slot_id
WHERE p.student_id = '123'
  AND p.semester = 'Fall'
  AND p.year = 2009
ORDER BY
    day IS NULL,                                    -- đưa lớp MISSING_SLOT xuống cuối
    FIELD(day, 'M', 'T', 'W', 'R', 'F'),            -- Thứ 2 -> Thứ 6
    start_hr ASC,
    start_min ASC;


-- ============================================================================
-- Q04: KIỂM TRA TRÙNG LỊCH TRƯỚC KHI THÊM 1 LỚP MỚI
-- Cách dùng: dùng biến phiên (@sid, @cid, @sec, @sem, @yr) để đổi ca test nhanh.
--   - Ca T08 (trùng C <-> H): SV '123', Fall 2009, thử thêm 304-1 (slot H).
--     Mong đợi: báo trùng TIME_OVERLAP với cả 105-1 (slot C) và 242-1 (slot C).
--   - Ca T07 (sạch, 0 dòng): đổi thành @cid='679', @sec='1', @sem='Spring', @yr=2010.
--
-- [VÌ SAO LÀM NÀY MÀ KHÔNG LÀM KIA?]
--   1. Gọi fn_slots_overlap() (không chỉ so e.time_slot_id = t.time_slot_id):
--      so bằng sẽ BỎ SÓT cặp khác mã nhưng vẫn chồng giờ (C: M/W/F 11:00-11:50 vs H: W 10:00-12:30).
--   2. Dùng WITH / CTE (không lồng subquery nhiều tầng):
--      tách rõ 2 bước "lớp định thêm" và "lớp đang có", đọc và bảo trì dễ hơn nhiều.
--   3. Dùng CROSS JOIN target_slot (không dùng INNER JOIN):
--      target_slot chỉ có 1 dòng lớp mới, ta cần đem nó so với TẤT CẢ lớp đang có.
--   4. Chỉ lấy status IN ('PLANNED','CONFLICT') (bỏ CANCELLED và CONFIRMED):
--      CANCELLED đã hủy nên không được báo trùng giả; CONFIRMED đã nằm ở takes nên bỏ qua tránh trùng.
--   5. Có WHERE NOT (e.course_id = t.course_id AND e.sec_id = t.sec_id):
--      tránh trường hợp lớp kiểm tra tự báo trùng với chính nó nếu đã có trong schedule_plan.
-- ============================================================================
SET @sid = '123';    -- Mã sinh viên cần kiểm tra
SET @cid = '304';    -- Mã môn muốn thêm (slot H: T4 10:00-12:30)
SET @sec = '1';      -- Mã lớp học phần muốn thêm
SET @sem = 'Fall';   -- Học kỳ muốn thêm
SET @yr  = 2009;     -- Năm học muốn thêm

-- CTE 1 (`target_slot`): lấy duy nhất thông tin khung giờ của lớp mới định thêm
WITH target_slot AS (
    SELECT course_id, sec_id, time_slot_id
    FROM section
    WHERE course_id = @cid
      AND sec_id    = @sec
      AND semester  = @sem
      AND year      = @yr
),
-- CTE 2 (`existing`): gom tất cả lớp sinh viên ĐANG CÓ trong kỳ (takes + schedule_plan)
existing AS (
    -- Nhánh 1: lớp đã đăng ký chính thức (takes)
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

    -- Nhánh 2: lớp đang trong kế hoạch (chỉ lấy PLANNED / CONFLICT, bỏ CANCELLED)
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
-- CROSS JOIN ghép từng lớp đang có (`e`) với 1 dòng lớp mới (`t`) để so sánh giờ
SELECT e.src, e.course_id, e.sec_id, e.title,
       e.time_slot_id AS existing_slot,             -- slot của lớp đang có
       t.time_slot_id AS new_slot,                  -- slot của lớp định thêm
       CASE
           WHEN e.time_slot_id = t.time_slot_id THEN 'SAME_SLOT'    -- trùng y hệt mã slot (bắt cả I..P)
           ELSE 'TIME_OVERLAP'                                      -- khác mã slot nhưng giao nhau về phút
       END AS conflict_type
FROM existing e
CROSS JOIN target_slot t
-- Loại bỏ chính lớp đang kiểm tra (phòng trường hợp lớp 304-1 đã nằm sẵn trong schedule_plan)
WHERE NOT (e.course_id = t.course_id AND e.sec_id = t.sec_id)
  -- Gọi hàm tự định nghĩa `fn_slots_overlap` trong 04_extra_schema.sql:
  -- trả về 1 nếu cùng slot HOẶC cùng thứ & (start1 < end2 AND end1 > start2)
  AND fn_slots_overlap(e.time_slot_id, t.time_slot_id) = 1;


-- ============================================================================
-- Q05: LIỆT KÊ MỌI CẶP LỚP ĐANG BỊ TRÙNG LỊCH TRONG KỲ
-- Cách dùng:
--   - Ca T09 (có trùng): SV '46260', Fall 2009.
--     Mong đợi: 3 dòng (105-1 vs 242-1 SAME_SLOT; 105-1 vs 304-1 TIME_OVERLAP;
--     242-1 vs 304-1 TIME_OVERLAP).
--   - Ca T10 (không trùng, 0 dòng): đổi thành @sid='123', @sem='Spring', @yr=2010.
--
-- [VÌ SAO LÀM NÀY MÀ KHÔNG LÀM KIA?]
--   1. Self-join bằng (a.course_id < b.course_id OR (a.course_id = b.course_id AND a.sec_id < b.sec_id))
--      (không dùng a.course_id != b.course_id):
--      - Nếu dùng != sẽ sinh 2 DÒNG LẶP NGƯỢC cho mỗi cặp: (105, 242) và (242, 105)!
--      - Nếu dùng != còn BỎ SÓT 2 lớp khác sec_id nhưng CÙNG course_id (vd 105-1 vs 105-2)!
--   2. Gom cả takes + schedule_plan (không chỉ quét riêng schedule_plan):
--      vì lớp kế hoạch hoàn toàn có thể trùng giờ với lớp ĐÃ đăng ký chính thức trong takes.
-- ============================================================================
SET @sid = '46260';  -- Mã sinh viên có sẵn cả trùng mã slot lẫn chồng giờ khác slot
SET @sem = 'Fall';
SET @yr  = 2009;

-- CTE `stu_secs`: gom toàn bộ lớp sinh viên đang học hoặc dự định học trong kỳ
WITH stu_secs AS (
    -- Nhánh 1: lớp đã đăng ký chính thức (takes)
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

    -- Nhánh 2: lớp kế hoạch đang hoạt động (PLANNED / CONFLICT)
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
-- Self-join: ghép bảng `stu_secs` với chính nó (bí danh a và b) để xét mọi cặp lớp
SELECT a.src AS src_1, a.course_id AS course_1, a.sec_id AS sec_1, a.time_slot_id AS slot_1,
       b.src AS src_2, b.course_id AS course_2, b.sec_id AS sec_2, b.time_slot_id AS slot_2,
       CASE
           WHEN a.time_slot_id = b.time_slot_id THEN 'SAME_SLOT'
           ELSE 'TIME_OVERLAP'
       END AS conflict_type
FROM stu_secs a
JOIN stu_secs b
    -- Điều kiện quan trọng để KHỬ cặp tự so sánh (A, A) và cặp lặp ngược (A, B) vs (B, A):
    -- chỉ xét những cặp mà mã của `a` đứng trước mã của `b` theo thứ tự từ điển.
    ON (a.course_id < b.course_id OR (a.course_id = b.course_id AND a.sec_id < b.sec_id))
WHERE fn_slots_overlap(a.time_slot_id, b.time_slot_id) = 1
ORDER BY a.course_id, a.sec_id, b.course_id, b.sec_id;


-- ============================================================================
-- Q06: CRUD TRÊN BẢNG KẾ HOẠCH `schedule_plan`
-- Ca thử T11 (thành công: INSERT -> UPDATE -> SELECT -> DELETE -> khôi phục).
-- Ca thử T12 (lỗi ràng buộc 1062 / 1452 — đã comment để không làm dừng file).
--
-- [VÌ SAO LÀM NÀY MÀ KHÔNG LÀM KIA?]
--   1. Dùng NULLIF(ghi_chu, '') (không lưu thẳng chuỗi rỗng ''):
--      giá trị NULL chuẩn ngữ nghĩa "không có ghi chú", dễ kiểm tra bằng IS NULL.
--   2. Không tự UPDATE status = 'CONFIRMED' ở Q06:
--      trạng thái CONFIRMED chỉ được phép đặt bởi transaction Q08 sau khi kiểm tra 0 cặp trùng,
--      tránh dữ liệu schedule_plan báo CONFIRMED mà bảng takes chưa hề có dòng đó.
--   3. Dùng INSERT IGNORE ở bước khôi phục cuối (không dùng INSERT thường):
--      giúp chạy lại file 06_test.sql nhiều lần không bị văng lỗi 1062.
--   4. Comment 2 câu test lỗi 1062/1452 (không chạy mặc định):
--      để lệnh SOURCE cả file không bị ngắt giữa chừng; khi demo thì bỏ comment từng câu.
-- ============================================================================
-- Bước 1 (chuẩn bị): xóa trước lớp 679-1 (Spring 2010) nếu tồn tại để chạy lại không lỗi
DELETE FROM schedule_plan
WHERE student_id = '123' AND course_id = '679' AND sec_id = '1'
  AND semester = 'Spring' AND year = 2010;

-- Bước 2 (INSERT): thêm lớp sạch 679-1 (slot D) vào kế hoạch ở trạng thái mặc định 'PLANNED'
-- NULLIF(x, '') biến chuỗi rỗng '' thành NULL để lưu ghi chú sạch hơn
INSERT INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note)
VALUES ('123', '679', '1', 'Spring', 2010, 'PLANNED', NULLIF('Thêm thử Q06', ''));

-- Bước 3 (UPDATE): đổi trạng thái sang 'CANCELLED' và cập nhật ghi chú
-- (không tự UPDATE thành 'CONFIRMED' vì trạng thái đó chỉ do transaction Q08 set)
UPDATE schedule_plan
SET status = 'CANCELLED',
    note   = NULLIF('Tạm hủy lớp Q06', '')
WHERE student_id = '123' AND course_id = '679' AND sec_id = '1'
  AND semester = 'Spring' AND year = 2010;

-- Kiểm tra lại kết quả sau UPDATE (mong đợi: status='CANCELLED', note='Tạm hủy lớp Q06')
SELECT * FROM schedule_plan
WHERE student_id = '123' AND course_id = '679' AND sec_id = '1'
  AND semester = 'Spring' AND year = 2010;

-- Bước 4 (DELETE): xóa lớp vừa test ra khỏi kế hoạch
DELETE FROM schedule_plan
WHERE student_id = '123' AND course_id = '679' AND sec_id = '1'
  AND semester = 'Spring' AND year = 2010;

-- Bước 5 (khôi phục dữ liệu mẫu): nạp lại dòng 679-1 ở trạng thái 'PLANNED' để Q08 dùng test COMMIT
INSERT IGNORE INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note)
VALUES ('123', '679', '1', 'Spring', 2010, 'PLANNED', 'Test lop sach (slot D)');

-- Ca T12 — Bỏ dấu `--` từng câu để tự test lỗi ràng buộc khóa:
-- -- Lỗi 1062 (Duplicate entry — trùng khóa chính 5 cột):
-- INSERT INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note)
-- VALUES ('123', '105', '1', 'Fall', 2009, 'PLANNED', 'Trùng PK - lỗi 1062');
-- -- Lỗi 1452 (Cannot add child row — vi phạm FK vì student_id '99999' không tồn tại):
-- INSERT INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note)
-- VALUES ('99999', '105', '1', 'Fall', 2009, 'PLANNED', 'Sai FK - lỗi 1452');


-- ============================================================================
-- Q07: ĐỐI CHIẾU KẾ HOẠCH VỚI `takes` & THỐNG KÊ TẢI HỌC THEO NGÀY
-- Ca thử T13 (đối chiếu 2 chiều) và T14 (GROUP BY theo thứ).
--
-- [VÌ SAO LÀM NÀY MÀ KHÔNG LÀM KIA?]
--   1. LEFT JOIN + UNION ALL + RIGHT JOIN ... WHERE p.student_id IS NULL (không dùng FULL OUTER JOIN):
--      vì MySQL 8.x KHÔNG hỗ trợ cú pháp FULL OUTER JOIN trực tiếp!
--   2. Trong CTE `u` dùng UNION (KHÔNG dùng UNION ALL):
--      khác với Q02, ở đây ta đếm số lớp & cộng tín chỉ -> nếu 1 lớp có ở cả 2 bảng,
--      UNION ALL sẽ cộng đúp sai số liệu!
--   3. Dùng COUNT(DISTINCT u.course_id, u.sec_id) (không chỉ COUNT(*)):
--      chắc chắn đếm theo lớp học phần duy nhất trong từng thứ.
--   4. Dùng COALESCE(ts.day, 'UNDEF') (không để nguyên NULL):
--      báo cáo gọn đẹp hơn và dùng trực tiếp được trong ORDER BY FIELD(..., 'UNDEF').
--   5. Lưu ý nghiệp vụ: SUM(c.credits) sau JOIN time_slot là tổng tín chỉ THEO NGÀY
--      (môn học 3 buổi M/W/F sẽ tính ở cả 3 ngày).
-- ============================================================================
-- Phần 1: Đối chiếu 2 chiều giữa `schedule_plan` và `takes` (mô phỏng FULL OUTER JOIN
--         vì MySQL không có cú pháp FULL OUTER JOIN trực tiếp).
--   a. Các lớp trong `schedule_plan`: kiểm tra đã đăng ký trong `takes` hay chưa
SELECT p.course_id, p.sec_id, p.status,
    IF (t.ID IS NULL, 'CHUA_DANG_KI', 'DA_CO_TRONG_TAKES') AS doi_chieu
FROM schedule_plan p
LEFT JOIN takes t
    ON t.ID = p.student_id
   AND t.course_id = p.course_id
   AND t.sec_id = p.sec_id
   AND t.semester = p.semester
   AND t.year = p.year
WHERE p.student_id = '123' AND p.semester = 'Fall' AND p.year = 2009

UNION ALL

--   b. Các lớp CHỈ có trong `takes` mà không nằm trong `schedule_plan`
SELECT t.course_id, t.sec_id, NULL, 'CHI_CO_TRONG_TAKES'
FROM schedule_plan p
RIGHT JOIN takes t
    ON t.ID = p.student_id
   AND t.course_id = p.course_id
   AND t.sec_id = p.sec_id
   AND t.semester = p.semester
   AND t.year = p.year
WHERE t.ID = '123' AND t.semester = 'FALL' AND t.year = 2009
  AND p.student_id IS NULL;                         -- chỉ giữ những dòng không khớp schedule_plan

-- Phần 2: Thống kê tải học theo ngày (mỗi thứ có bao nhiêu lớp, bao nhiêu tín chỉ)
-- Kết quả mong đợi với SV '123' Fall 2009:
--   M: 2 lớp / 6 TC | W: 3 lớp / 10 TC | F: 2 lớp / 6 TC | UNDEF: 1 lớp / 3 TC
WITH u AS (
    -- Lớp đã đăng ký chính thức (takes)
    SELECT course_id, sec_id, semester, year
    FROM takes t
    WHERE ID = '123' AND semester = 'Fall' AND year = 2009

    -- Dùng UNION (KHÔNG phải UNION ALL) để khử dòng trùng nếu 1 lớp nằm ở cả 2 bảng,
    -- tránh cộng đúp số lớp và số tín chỉ.
    UNION

    -- Lớp kế hoạch đang hoạt động (bỏ qua CANCELLED và CONFIRMED để tránh lặp với takes)
    SELECT course_id, sec_id, semester, year
    FROM schedule_plan
    WHERE student_id = '123' AND semester = 'Fall' AND year = 2009
      AND (status = 'PLANNED' OR status = 'CONFLICT')
)
SELECT
    COALESCE(ts.day, 'UNDEF') AS thu,                   -- nếu day là NULL (slot K) thì đổi thành nhãn 'UNDEF'
    COUNT(DISTINCT u.course_id, u.sec_id) AS so_lop,    -- đếm số lớp học phần khác nhau học trong thứ đó
    SUM(c.credits) AS tong_tc                           -- tổng tín chỉ các lớp có buổi học trong thứ đó
FROM u
JOIN section s USING (course_id, sec_id, semester, year)    -- lấy time_slot_id của từng lớp
JOIN course c USING (course_id)                             -- lấy số tín chỉ credits của từng môn
LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id  -- lấy thứ học, giữ lại lớp thiếu slot (UNDEF)
GROUP BY thu                                                -- gom nhóm theo từng thứ
ORDER BY FIELD(thu, 'M', 'T', 'W', 'R', 'F', 'UNDEF');      -- xếp đúng T2 -> T6, UNDEF cuối cùng


-- ============================================================================
-- Q08: TRANSACTION XÁC NHẬN KẾ HOẠCH VÀO `takes` (CHẶN TUYỆT ĐỐI NẾU TRÙNG LỊCH)
-- Ca thử T15 (ROLLBACK): SV '123', Fall 2009 (3 lớp chờ, 3 cặp trùng -> ROLLBACK).
-- Ca thử T16 (COMMIT):   SV '123', Spring 2010 (1 lớp chờ 679-1, 0 cặp trùng -> COMMIT).
--
-- [VÌ SAO LÀM NÀY MÀ KHÔNG LÀM KIA?]
--   1. Bọc trong START TRANSACTION ... COMMIT/ROLLBACK (không để autocommit = 1):
--      vì thao tác gồm 2 bước ghi (INSERT takes + UPDATE schedule_plan). Nếu để autocommit,
--      bước 1 thành công mà bước 2 lỗi thì 2 bảng sẽ lệch nhau hoàn toàn!
--   2. Dùng SELECT ... FOR UPDATE (không dùng SELECT COUNT(*) thường):
--      khóa các dòng PLANNED trong suốt giao dịch để tránh 2 phiên cùng lúc xác nhận
--      trùng 1 kế hoạch (race condition).
--   3. Dùng DECLARE EXIT HANDLER FOR SQLEXCEPTION + ROLLBACK + RESIGNAL (không bỏ qua lỗi):
--      nếu gặp lỗi bất ngờ (vd 1062 trùng PK trong takes), tự ROLLBACK sạch rồi ném lỗi ra ngoài.
--   4. Kiểm tra v_plan = 0 OR v_conflict > 0 -> ROLLBACK ngay trước khi INSERT:
--      ngăn tuyệt đối không cho lớp trùng lịch lọt vào bảng chính thức `takes`.
--   5. Dọn 679-1 bằng điều kiện `AND grade IS NULL` (không DELETE bừa):
--      chỉ dọn dòng test chưa có điểm do lần chạy trước tạo ra để chạy lại idempotent.
-- ============================================================================
DROP PROCEDURE IF EXISTS sp_confirm_schedule;

DELIMITER //
CREATE PROCEDURE sp_confirm_schedule(
    IN p_id   VARCHAR(5),       -- mã sinh viên cần xác nhận
    IN p_sem  VARCHAR(6),       -- học kỳ
    IN p_year DECIMAL(4,0)      -- năm học
)
BEGIN
    DECLARE v_plan     INT DEFAULT 0;   -- số lớp đang ở trạng thái PLANNED chờ xác nhận
    DECLARE v_conflict INT DEFAULT 0;   -- số cặp lớp bị trùng giờ (cả trong takes và plan)

    -- Bộ bắt lỗi an toàn: nếu có BẤT KỲ lỗi SQL nào xảy ra giữa chừng
    -- (ví dụ 1062 Duplicate entry khi INSERT takes), tự động ROLLBACK toàn bộ
    -- giao dịch rồi ném lại lỗi (RESIGNAL) để ứng dụng C hoặc client biết.
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    -- Bắt đầu giao dịch (mọi thao tác sau đây chỉ thật sự lưu khi gọi COMMIT)
    START TRANSACTION;

    -- Bước 1: Đếm và KHÓA các dòng kế hoạch bằng FOR UPDATE
    -- để tránh 2 phiên cùng lúc xác nhận trùng 1 kế hoạch (race condition).
    SELECT COUNT(*) INTO v_plan
    FROM schedule_plan
    WHERE student_id = p_id AND semester = p_sem AND year = p_year
      AND status = 'PLANNED'
    FOR UPDATE;

    -- Bước 2: Đếm tổng số cặp lớp bị trùng giờ trong kỳ (logic giống Q05)
    WITH u AS (
        -- Tập hợp tất cả lớp SV đang có (takes UNION schedule_plan PLANNED/CONFLICT)
        SELECT course_id, sec_id, semester, year
        FROM takes
        WHERE ID = p_id AND semester = p_sem AND year = p_year
        UNION
        SELECT course_id, sec_id, semester, year
        FROM schedule_plan
        WHERE student_id = p_id AND semester = p_sem AND year = p_year
          AND (status = 'PLANNED' OR status = 'CONFLICT')
    ),
    x AS (
        -- Gắn thêm time_slot_id từ bảng section cho từng lớp
        SELECT u.course_id, u.sec_id, s.time_slot_id
        FROM u
        JOIN section s USING (course_id, sec_id, semester, year)
    )
    SELECT COUNT(*) INTO v_conflict
    FROM x a
    JOIN x b
        -- Khử tự so sánh và cặp lặp ngược để mỗi cặp chỉ đếm đúng 1 lần
        ON a.course_id < b.course_id
        OR (a.course_id = b.course_id AND a.sec_id < b.sec_id)
    WHERE fn_slots_overlap(a.time_slot_id, b.time_slot_id) = 1;

    -- Bước 3: Quyết định ROLLBACK hay COMMIT
    IF v_plan = 0 OR v_conflict > 0 THEN
        -- Không có lớp nào chờ xác nhận HOẶC còn ít nhất 1 cặp trùng lịch -> HỦY BỎ
        ROLLBACK;
        SELECT 'ROLLBACK' AS ket_qua, v_plan AS so_lop_cho, v_conflict AS so_cap_trung;
    ELSE
        -- Ghi toàn bộ lớp PLANNED sang bảng chính thức `takes` (grade để NULL vì chưa có điểm)
        INSERT INTO takes (ID, course_id, sec_id, semester, year, grade)
        SELECT student_id, course_id, sec_id, semester, year, NULL
        FROM schedule_plan
        WHERE student_id = p_id AND semester = p_sem AND year = p_year
          AND status = 'PLANNED';

        -- Đánh dấu các lớp vừa ghi là 'CONFIRMED' (thành công đồng bộ với INSERT ở trên)
        UPDATE schedule_plan
        SET status = 'CONFIRMED'
        WHERE student_id = p_id AND semester = p_sem AND year = p_year
          AND status = 'PLANNED';

        -- Chốt cả 2 thao tác INSERT + UPDATE cùng lúc
        COMMIT;
        SELECT 'COMMIT' AS ket_qua, v_plan AS so_lop_cho, v_conflict AS so_cap_trung;
    END IF;
END //
DELIMITER ;

-- Dọn lớp test 679-1 của lần chạy trước khỏi `takes` (nếu có) để chạy lại file
-- không bị lỗi 1062 (Q06 phía trên luôn nạp lại 679-1 về 'PLANNED').
DELETE FROM takes
WHERE ID = '123' AND course_id = '679' AND sec_id = '1'
  AND semester = 'Spring' AND year = 2010 AND grade IS NULL;

-- Gọi thử 2 ca trái ngược để chứng minh transaction:
CALL sp_confirm_schedule('123', 'Fall', 2009);     -- Mong đợi: ROLLBACK (3 lớp chờ, 3 cặp trùng)
CALL sp_confirm_schedule('123', 'Spring', 2010);   -- Mong đợi: COMMIT   (1 lớp chờ, 0 cặp trùng)
