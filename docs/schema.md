# Thiết kế Schema, Ràng buộc & Chuẩn hóa (M3 / M6)

## 1. Core schema (giữ nguyên 100%)
Tệp `sql/02_DDL.sql` sao chép nguyên văn từ `University_DB_Student_Kit_v1.2/university.zip`. Không thay đổi khóa chính, khóa ngoại hay kiểu dữ liệu của 11 bảng gốc (`classroom`, `department`, `course`, `instructor`, `section`, `teaches`, `student`, `takes`, `advisor`, `time_slot`, `prereq`).

## 2. Schema mở rộng (`sql/04_extra_schema.sql`)

### 2.1. `schedule_plan`
Lưu các lớp học phần sinh viên dự kiến đăng ký trước khi ghi chính thức vào `takes`.
- **PK**: `(student_id, course_id, sec_id, semester, year)` — đảm bảo một SV không lập trùng cùng một lớp học phần trong cùng kỳ.
- **FK**:
  - `student_id` → `student(ID) ON DELETE CASCADE`
  - `(course_id, sec_id, semester, year)` → `section(course_id, sec_id, semester, year) ON DELETE CASCADE`
- **CHECK**:
  - `semester IN ('Fall','Winter','Spring','Summer')`
  - `year > 1701 AND year < 2100`
  - `status` dùng `ENUM('PLANNED','CONFIRMED','CONFLICT','CANCELLED')`
- **FD & Chuẩn hóa**:
  - `(student_id, course_id, sec_id, semester, year) → (status, note, created_at, updated_at)`
  - Không lưu dư `title`, `credits`, `time_slot_id`, `building`, `room_number` trong `schedule_plan` → truy xuất qua JOIN với `section`, `course`, `time_slot`. Đạt **BCNF**.

### 2.2. `schedule_plan_log`
Nhật ký thao tác tự động ghi bởi các Trigger `AFTER INSERT`, `AFTER UPDATE`, `AFTER DELETE` trên `schedule_plan`.
- **PK**: `log_id` (`INT AUTO_INCREMENT`)
- **FK**: `student_id` → `student(ID) ON DELETE CASCADE`
- **CHECK**: `action IN ('ADD','REMOVE','CONFIRM','UPDATE_STATUS','CONFLICT_DETECTED','CANCEL')`
- **Ghi chú thiết kế**: Cố ý không đặt FK từ `schedule_plan_log` tới `schedule_plan` để bản ghi log `REMOVE` vẫn được giữ lại sau khi dòng trong `schedule_plan` bị xóa!

### 2.3. `course_schedule_note`
Lưu ghi chú cá nhân của sinh viên cho một môn học (phục vụ CRUD đơn giản).
- **PK**: `note_id` (`INT AUTO_INCREMENT`)
- **FK**: `student_id` → `student(ID)`, `course_id` → `course(course_id)` (cả hai `ON DELETE CASCADE`)
- **FD & Chuẩn hóa**: `note_id → (student_id, course_id, note_text, created_at, updated_at)` → đạt **BCNF**.

## 3. Ràng buộc xử lý bằng Trigger & Function
- `fn_slots_overlap(slot1, slot2)`: phát hiện cùng `time_slot_id` hoặc giao khoảng thời gian `[start_min, end_min)` trên cùng thứ.
- `fn_count_student_conflicts(student_id, semester, year)`: đếm tổng số cặp trùng lịch giữa `takes` và `schedule_plan` đang hoạt động.
- `fn_missing_prereq_count(student_id, course_id)`: đếm số học phần tiên quyết trực tiếp chưa đạt.
- `trg_schedule_plan_bi`: chặn thêm vào `schedule_plan` nếu đã có trong `takes`; tự gắn `status = 'CONFLICT'` nếu trùng/chồng khung giờ.
- `trg_schedule_plan_ai/au/ad`: tự động ghi log vào `schedule_plan_log`.

## 4. Vấn đề dữ liệu có sẵn trong `university_large`
- **Thiếu FK `section.time_slot_id → time_slot`**: DDL gốc không có FK này; dữ liệu gốc có 49/100 section dùng mã `I..P` chưa tồn tại trong `time_slot`. Không tự ý thêm FK này để tránh phá vỡ việc import `03_largeRelationsInsertFile.sql`.
- **Chu trình trong `prereq`**: Tồn tại `852 ↔ 133` và `864 ↔ 634`. View `v_prereq_closure` dùng `path` guard để chống đệ quy vô hạn.
