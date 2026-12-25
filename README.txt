EE4253 — README BÀI TẬP LỚN

1. THÔNG TIN NHÓM
Mã nhóm: Nhom04
Mã đề / tên đề: 08 / Lập thời khóa biểu cá nhân và cảnh báo trùng lịch
Schema: university_btl_nhom04
Thành viên:
202513055 — Trần Quang Dũng
202513056 — Nguyễn Minh Dương
202513070 — Nguyễn Tiến Minh
202513083 — Bùi Minh Vĩ
Commit hoặc phiên bản nộp: EE4253_BTL_Nhom04.zip

2. MÔI TRƯỜNG
Windows: Windows 11 Pro, 26H2 (OS Build 26300.10251)
Visual Studio Code: 1.151.1
w64devkit: 2.11.0 / x64
MySQL Server: 8.0.46
MySQL C API: MYSQL_HOME = C:\Program Files\MySQL\MySQL Server 8.0

3. TẠO LẠI CƠ SỞ DỮ LIỆU
1) Tạo schema riêng university_btl_nhom04: tệp sql/01_create_database.sql tự tạo, không cần tạo tay.
2) Chạy theo thứ tự các tệp sql/01_create_database.sql đến sql/06_test.sql.
3) Lệnh đã dùng: mở PowerShell tại thư mục BTL_Nhom04, đăng nhập bằng root:
  & "C:\Program Files\MySQL\MySQL Server 8.4\bin\mysql.exe" -u root -p --default-character-set=utf8mb4
(Đổi 8.4 nếu cài phiên bản khác.)
Tại dấu nhắc mysql>, chạy lần lượt:
  SOURCE sql/01_create_database.sql;
  SOURCE sql/02_DDL.sql;
  SOURCE sql/03_largeRelationsInsertFile.sql;
  SOURCE sql/04_extra_schema.sql;
  SOURCE sql/05_extra_data.sql;
  SOURCE sql/06_test.sql;

4) Xóa/tạo lại dữ liệu thử: tệp 06 có chốt thử lớp 679/1 vào takes, nên sau khi chạy SV 123 có 14 lượt đăng ký. Đưa dữ liệu thử về ban đầu (13 lượt):
  DELETE FROM schedule_plan WHERE student_id = '123';
  DELETE FROM takes WHERE ID = '123' AND grade IS NULL;
  SOURCE sql/05_extra_data.sql;

Tạo lại từ đầu: chạy DROP DATABASE university_btl_nhom04; rồi chạy lại 01 đến 06.

Lưu ý: Không sửa nội dung 02_DDL.sql và 03_largeRelationsInsertFile.sql. Không ghi mật khẩu vào README; cấu hình cục bộ để trong db.cnf (không nộp).

4. BUILD VÀ CHẠY CHƯƠNG TRÌNH C
1) Sao chép db.cnf.example thành db.cnf, điền user và password trên máy cá nhân.
2) Mở PowerShell tại BTL_Nhom04:
   Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass
   Nếu cài khác mặc định (MySQL 8.4, C:\tools\w64devkit) thì đặt $env:MYSQL_HOME và $env:W64DEVKIT_HOME.
3) Build: .\Build-Windows.ps1
4) Chạy: .\Run-Windows.ps1
5) Kết quả mong đợi: "Build succeeded", sau đó hiện menu Q01 - Q08.
   Thao tác demo: chọn menu 4, nhập 123, 304, 1, Fall, 2009 -> cảnh báo trùng lịch với 105/1 và 242/1.
6) Lỗi thường gặp:
   - "running scripts is disabled": chạy lại lệnh Set-ExecutionPolicy.
   - "Required file not found": đặt lại MYSQL_HOME hoặc W64DEVKIT_HOME.
   - "db.cnf not found": chưa sao chép db.cnf.example.

5. KIỂM TRA KẾT QUẢ
- Đối chiếu dữ liệu gốc hoặc mốc kiểm tra được giao: SV 123 là Wingb, khoa Civil Eng., có 13 lượt đăng ký trong takes (số 13: ảnh Q08_T05_truoc.png).
- Kiểm tra Q01 đến Q08:
  Q01: Fall 2009 có 7 lớp (T02); từ khóa 999 báo không tìm thấy, học kỳ "fall" báo không hợp lệ (T03).
  Q02: thời khóa biểu Fall 2009 của SV 123 có 8 dòng (T01); mã SV "abc" và "123456" báo không hợp lệ (T15).
  Q03: lưới Fall 2009 của SV 123 có ô [TRUNG!] lúc 11:00 các thứ 2, 4, 6 (T16).
  Q04: SV 123 thêm 304/1 Fall 2009 bị cảnh báo trùng với 105/1 và 242/1 (T08).
  Q05: SV 46260 Fall 2009 có 3 cặp lớp trùng lịch (T09).
  Q06: thêm, sửa, xóa lớp trong kế hoạch chạy đúng (T11); thêm lớp đã có báo lỗi 1062, SV không tồn tại báo lỗi 1452 (T12).
  Q07: 105, 242, 304 chưa đăng ký; 486 chỉ có trong takes (T21).
  Q08: xem dòng COMMIT/ROLLBACK bên dưới.
- Giao dịch COMMIT/ROLLBACK:
  COMMIT khi có lớp chờ xác nhận và không trùng lịch: takes của SV 123 tăng từ 13 lên 15 (T04).
  ROLLBACK khi còn trùng lịch (T23) hoặc có lỗi giữa giao dịch (T05): takes vẫn là 13, các lớp vẫn PLANNED.
- Danh sách ca kiểm thử: xem test_matrix.csv.

6. PHÂN CÔNG VÀ MINH CHỨNG
Đóng góp chi tiết theo từng thành viên: REPORT.docx và member_work.csv.
Kết quả kiểm thử và minh chứng: test_matrix.csv và evidence/.
Slide trình bày nộp riêng dưới tên slides.pptx, tối đa 4 slide; bản sao được giữ trong thư mục này.

7. GIỚI HẠN / GHI CHÚ
- T19 đang FAIL: lớp có mã khung giờ không tồn tại trong time_slot (ví dụ 843/1 Fall 2010, mã J) vẫn được báo "[OK] khong trung lich", thay vì báo thiếu dữ liệu giờ học.
- Các ca kiểm thử được chạy trên MySQL 8.0.46, chưa chạy lại trên MySQL 8.4.x.
