EE4253 — README BÀI TẬP LỚN

1. THÔNG TIN NHÓM
Mã nhóm: [NhomXX]
Mã đề / tên đề: [01–15 / tên đề]
Schema: [university_btl_nhomXX]
Thành viên: [MSSV — họ tên; liệt kê đủ thành viên]
Commit hoặc phiên bản nộp: [mã commit / tên ZIP]

2. MÔI TRƯỜNG
Windows: [phiên bản]
Visual Studio Code: [phiên bản]
w64devkit: [phiên bản / x64]
MySQL Server: [phiên bản]
MySQL C API: [đường dẫn MYSQL_HOME nếu khác mặc định]

3. TẠO LẠI CƠ SỞ DỮ LIỆU
1) Tạo schema riêng university_btl_nhomXX.
2) Chạy theo thứ tự các tệp sql/01_create_database.sql đến sql/06_test.sql.
3) Ghi rõ lệnh hoặc thao tác Workbench đã dùng: [điền]
4) Cách xóa/tạo lại dữ liệu thử nếu cần: [điền]

Lưu ý: Không sửa nội dung 02_DDL.sql và 03_largeRelationsInsertFile.sql. Không ghi mật khẩu vào README; cấu hình cục bộ để trong db.cnf (không nộp).

4. BUILD VÀ CHẠY CHƯƠNG TRÌNH C
1) Sao chép db.cnf.example thành db.cnf và điền cấu hình trên máy cá nhân.
2) Build: .\Build-Windows.ps1
3) Chạy: .\Run-Windows.ps1
4) Kết quả mong đợi / thao tác demo: [điền]
5) Lỗi thường gặp và cách xử lý (nếu có): [điền]

5. KIỂM TRA KẾT QUẢ
- Đối chiếu dữ liệu gốc hoặc mốc kiểm tra được giao: [điền]
- Kiểm tra Q01, Q02...: [điền kết quả ngắn]
- Giao dịch COMMIT/ROLLBACK: [điều kiện, kết quả]
- Danh sách ca kiểm thử: xem test_matrix.csv.

6. PHÂN CÔNG VÀ MINH CHỨNG
Đóng góp chi tiết theo từng thành viên: REPORT.docx và member_work.csv.
Kết quả kiểm thử và minh chứng: test_matrix.csv và evidence/.
Slide trình bày nộp riêng dưới tên slides.pptx, tối đa 4 slide; bản sao được giữ trong thư mục này.

7. GIỚI HẠN / GHI CHÚ
[Điền các phần chưa hoàn thành hoặc giới hạn đã biết.]
