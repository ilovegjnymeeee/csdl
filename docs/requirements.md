# Đặc tả yêu cầu — Đề 08: Thời khóa biểu cá nhân & Cảnh báo trùng lịch (M1)

## 1. Mục tiêu
Xây dựng hệ thống console C kết nối MySQL 8.4 trên nền CSDL `university_large` (`University_DB_Student_Kit_v1.2`) hỗ trợ:
- Lập kế hoạch thời khóa biểu (TKB) cá nhân trước khi đăng ký chính thức (`takes`).
- Phát hiện và cảnh báo trùng/chồng khung giờ học (không chỉ cùng `time_slot_id`, mà còn chồng khoảng `[start_min, end_min)` trên cùng ngày — ví dụ `C` vs `H`).
- Kiểm tra trùng lịch phòng học, trùng lịch giảng viên và thiếu định nghĩa `time_slot`.
- Kiểm tra học phần tiên quyết trực tiếp & gián tiếp bằng Recursive CTE (có chống chu trình).
- Xác nhận kế hoạch TKB vào `takes` bằng **transaction nhiều bước** có `COMMIT` và `ROLLBACK`.

## 2. Tác nhân (Actors)
- **Sinh viên**: tra cứu lớp mở, xem TKB cá nhân/lưới tuần, kiểm tra trùng lịch & tiên quyết, quản lý `schedule_plan` và ghi chú môn học, xác nhận đăng ký.
- **Giảng viên / Cố vấn**: xem lịch giảng dạy, kiểm tra trùng lịch dạy, kiểm tra trùng lịch SV trong `takes`.
- **Quản trị / Phòng đào tạo**: kiểm tra trùng lịch phòng học, báo cáo quá tải phòng, audit thiếu `time_slot`, xem nhật ký log và phân quyền Roles.

## 3. Bảng dữ liệu sử dụng
- **Core tables (giữ nguyên cấu trúc)**: `student`, `instructor`, `department`, `classroom`, `course`, `section`, `time_slot`, `takes`, `teaches`, `prereq`.
- **Extension tables (thêm mới trong `sql/04_extra_schema.sql`)**:
  - `schedule_plan`: lưu kế hoạch TKB nháp trước khi đăng ký chính thức.
  - `schedule_plan_log`: lưu nhật ký audit tự động từ Trigger.
  - `course_schedule_note`: lưu ghi chú cá nhân cho môn học (CRUD).

## 4. Danh sách chức năng chính (Input → Output → Bảng)
1. **Tra cứu TKB & lớp mở** (menu `1–6`):
   - Input: `student_id`/`instructor_id`/`building`+`room_number`, `semester`, `year`, từ khóa.
   - Output: bảng thông tin SV + `takes`, TKB hợp nhất (`takes` + `schedule_plan`), lưới tuần Thứ 2–6.
   - Bảng: `student`, `takes`, `course`, `section`, `time_slot`, `classroom`, `teaches`, `instructor`, `schedule_plan`.
2. **Phát hiện trùng lịch** (menu `7–12`):
   - Input: không cần (toàn CSDL) hoặc `student_id`, `semester`, `year`, `course_id`, `sec_id`.
   - Output: cặp trùng cùng slot (`SAME_SLOT`) hoặc chồng giờ khác mã slot (`TIME_OVERLAP`).
   - Bảng/View: `v_time_slot_overlap`, `v_room_conflicts`, `v_instructor_conflicts`, `v_student_takes_conflicts`, `fn_slots_overlap`.
3. **Quản lý kế hoạch TKB & Transaction** (menu `13–20`):
   - Input: `student_id`, `course_id`, `sec_id`, `semester`, `year`, trạng thái/ghi chú.
   - Output: thêm/sửa/xóa `schedule_plan` (Trigger tự đánh dấu `CONFLICT` & ghi `schedule_plan_log`), so sánh với `takes`, `COMMIT`/`ROLLBACK` xác nhận vào `takes`.
   - Bảng: `schedule_plan`, `schedule_plan_log`, `takes`, `course_schedule_note`.
4. **Kiểm tra tiên quyết bằng CTE đệ quy** (menu `21–23`):
   - Input: `course_id`, tùy chọn `student_id`.
   - Output: danh sách tiên quyết trực tiếp/gián tiếp, bậc (`min_depth`), trạng thái đạt/chưa đạt, các chu trình `prereq`.
   - View: `v_prereq_closure`, `v_prereq_cycles`.
5. **Báo cáo, Windowing, Audit & EXPLAIN** (menu `24–28`):
   - Input: `student_id`/`semester`/`year` hoặc khoảng năm `[y_from, y_to]`.
   - Output: thống kê theo ngày (`GROUP BY`), quá tải phòng (`LEFT JOIN`), Top 3 lớp đông SV nhất (`DENSE_RANK() OVER`, `SUM() OVER`), audit section thiếu `time_slot`, kế hoạch thực thi `EXPLAIN`.
