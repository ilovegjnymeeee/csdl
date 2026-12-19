# BTL Cơ sở dữ liệu (EE4253) — Thời khóa biểu cá nhân & Cảnh báo trùng lịch

Đề tài thực hiện theo **Đề 08** (`EE4253_BTL_15_de_student.md`), bám sát toàn bộ slide môn học (ERD/Relational, SQL, JOIN/View/CTE đệ quy, Ranking/Windowing, Stored Function/Procedure/Trigger, Transaction/Roles, Indexing, Database Application Development — MySQL với C) và sử dụng **University DB Student Kit v1.2** (`DDL.sql` + `largeRelationsInsertFile.sql`).

## 1. Cấu trúc thư mục

```text
csdl/
├─ README.md
├─ db.cnf.example                 # Cấu hình mẫu (KHÔNG chứa mật khẩu thật)
├─ .gitignore                     # Chặn db.cnf, build/, *.exe, *.dll
├─ build.ps1                      # Build 1 lệnh trên Windows (MinGW GCC + MySQL 8.4)
├─ Makefile                       # Build trên Linux / WSL (mysql_config)
├─ sql/
│  ├─ 01_create_database.sql      # Tạo (nếu chưa có) & USE university_large
│  ├─ 02_DDL.sql                  # Bản sao NGUYÊN VĂN DDL.sql từ University Kit v1.2
│  ├─ 03_largeRelationsInsertFile.sql # Bản sao NGUYÊN VĂN dữ liệu gốc (30.000 takes)
│  ├─ 04_extra_schema.sql         # Bảng mở rộng, Index, Function, View, CTE đệ quy, Trigger, Procedure
│  ├─ 05_extra_data.sql           # Dữ liệu kiểm thử mẫu (idempotent, dùng ID thật)
│  ├─ 06_test.sql                 # Kịch bản kiểm thử đầy đủ (core + mở rộng + EXPLAIN + rollback)
│  ├─ 07_roles_and_users.sql      # Phân quyền Roles theo slide 08 (không chứa mật khẩu thật)
│  └─ 90_reset.sql                # Reset sạch dữ liệu bảng mở rộng
├─ include/                       # Header C (db, timetable, conflict, plan, prereq, reports)
├─ src/                           # Mã nguồn C11 dùng MySQL C API (libmysql + prepared statement)
└─ docs/
   ├─ requirements.md             # Đặc tả yêu cầu (M1)
   ├─ schema.md                   # Thiết kế schema, ràng buộc & chuẩn hóa (M3/M6)
   ├─ transaction.md              # Thiết kế Transaction & ROLLBACK (M5)
   ├─ index_review.md             # Phân tích Index & EXPLAIN (M4)
   ├─ tests.md                    # Kịch bản kiểm thử (M8/M9)
   └─ progress.md                 # Bảng tiến độ M0–M9
```

## 2. Phát hiện quan trọng trên bộ dữ liệu gốc `university_large`

Qua phân tích dữ liệu thật của `largeRelationsInsertFile.sql` (2.000 SV, 200 môn, 100 section, 30.000 `takes`, 100 `prereq`):

1. **Chồng giờ khác mã `time_slot_id`**: `C` (Thứ 2/4/6, `11:00–11:50`) và `H` (Thứ 4, `10:00–12:30`) bị chồng giờ sáng Thứ 4 (`11:00–11:50`).
   - Có **407** sinh viên-kỳ trùng cùng `time_slot_id` và **83** sinh viên-kỳ chồng giờ ẩn `C ↔ H` ngay trong `takes`! (VD: SV `46260` kỳ `Fall 2009`).
2. **Trùng lịch giảng viên**: GV `99052` kỳ `Spring 2008` dạy cả `237-1` (slot `D`, `Power 717`) và `158-2` (slot `D`, `Taylor 812`).
3. **Chu trình trong bảng `prereq`**: Tồn tại 2 chu trình thật (`852 ↔ 133` và `864 ↔ 634`). Nếu dùng `WITH RECURSIVE` ngây thơ như slide 05 sẽ gặp lỗi `3636` (vượt `cte_max_recursion_depth`). Project đã xử lý bằng kiểm tra `path` trong `v_prereq_closure` và thêm view `v_prereq_cycles`.
4. **Thiếu định nghĩa `time_slot_id`**: Bảng `time_slot` chỉ có `A..H` (51/100 section); **49/100 section** tham chiếu `I..P` chưa có trong `time_slot`. Project giữ nguyên dữ liệu gốc, dùng `LEFT JOIN` và báo cáo rõ mục `MISSING_TIME_SLOT`.
5. **Quá tải phòng học**: Cả 100 section đều có sĩ số vượt sức chứa phòng (`OVERLOADED`). Không sửa dữ liệu nguồn.

## 3. Sử dụng CSDL `university_large` (đã có sẵn hoặc nạp mới)

Nếu máy đã có sẵn **`university_large`** (từ `University_DB_Student_Kit_v1.2`), bạn **chỉ cần chạy phần mở rộng** (không cần chạy lại `02` và `03` để tránh ghi đè dữ liệu gốc):

```sql
SOURCE E:/Documents/csdl/sql/04_extra_schema.sql;
SOURCE E:/Documents/csdl/sql/05_extra_data.sql;
SOURCE E:/Documents/csdl/sql/06_test.sql;
```

Nếu khôi phục trên máy mới chưa có `university_large`, chạy đủ từ `01 → 06`:

```sql
SOURCE E:/Documents/csdl/sql/01_create_database.sql;
SOURCE E:/Documents/csdl/sql/02_DDL.sql;
SOURCE E:/Documents/csdl/sql/03_largeRelationsInsertFile.sql;
SOURCE E:/Documents/csdl/sql/04_extra_schema.sql;
SOURCE E:/Documents/csdl/sql/05_extra_data.sql;
SOURCE E:/Documents/csdl/sql/06_test.sql;
```

> Lưu ý: Tệp `02_DDL.sql` và `03_largeRelationsInsertFile.sql` là bản sao nguyên văn từ `University_DB_Student_Kit_v1.2/university.zip`. Không chạy lại `03_largeRelationsInsertFile.sql` trên CSDL đã chỉnh sửa dữ liệu.

Kiểm tra nhanh dữ liệu gốc (theo quy định môn học):
- `student WHERE ID = '123'` → `123 | Wingb | Civil Eng. | 86`
- `COUNT(*) FROM takes WHERE ID = '123'` → **`13`**

## 4. Cấu hình kết nối (`db.cnf`)

```powershell
Copy-Item db.cnf.example db.cnf
# Mo db.cnf va thay MAT_KHAU_CUA_BAN bang mat khau MySQL tren may cua ban
```

> **Bảo mật:** Không nộp `db.cnf` chứa mật khẩu thật và không commit lên Git.

## 5. Biên dịch & Chạy chương trình C

### Windows (PowerShell + MinGW-w64 GCC + MySQL 8.4.11)

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
.\build\tkb_cli.exe db.cnf
```

Nếu MySQL cài ở thư mục khác:
```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1 -MySqlDir "C:\Program Files\MySQL\MySQL Server 8.4"
```

### Linux / WSL

```bash
sudo apt install build-essential default-libmysqlclient-dev
make
./build/tkb_cli db.cnf
```

## 6. Kịch bản Demo nhanh (khi thuyết trình/bảo vệ)

| Mục menu | Input demo | Kết quả kỳ vọng |
|---|---|---|
| `1` | SV `123` | `Wingb` (`Civil Eng.`), **13** bản ghi `takes` |
| `2` & `3` | SV `123`, `Fall`, `2009` | TKB hợp nhất & lưới Thứ 2–6; thấy `105-1` (slot `C`) xung đột với `304-1` (slot `H`) sáng Thứ 4! |
| `7` | (không nhập) | Cặp `C`–`H` chồng giờ sáng Thứ 4 (`11:00–11:50` vs `10:00–12:30`) |
| `8` | SV `46260`, `Fall`, `2009` | Phát hiện cả `SAME_SLOT` (`105-1` vs `242-1`) và `TIME_OVERLAP` (`C` vs `H` với `304-1`) |
| `11` | (không nhập) | Phát hiện GV `99052` dạy trùng slot `D` kỳ `Spring 2008` |
| `17` | SV `123`, `Fall`, `2009` | **`ROLLBACK`** do có xung đột lịch & thiếu tiên quyết (`242` cần `304, 594`) |
| `17` | SV `123`, `Spring`, `2010` | **`COMMIT`** thành công (`679-1` slot `D` không trùng `493-1` slot `H`) |
| `19` | SV `123` | Xem log tự động từ Trigger (`ADD`, `CONFLICT_DETECTED`, `CONFIRM`, ...) |
| `21` & `23` | Môn `591` / toàn bảng | Tiên quyết đa bậc bằng CTE đệ quy + phát hiện chu trình `852↔133`, `864↔634` |
| `26` | `2008` – `2010` | Ranking & Windowing (`DENSE_RANK() OVER`, `SUM() OVER`) |
| `28` | (không nhập) | `EXPLAIN` xác nhận dùng `idx_takes_id_sy` & `idx_section_sy_slot` |

Reset dữ liệu bảng mở rộng trước mỗi lần demo:
```sql
SOURCE E:/Documents/csdl/sql/90_reset.sql;
SOURCE E:/Documents/csdl/sql/05_extra_data.sql;
```

> **Lưu ý khi clone repo:** Tệp dữ liệu mẫu `sql/03_largeRelationsInsertFile.sql` chưa được đưa lên kho mã nguồn công khai. Hãy chép tệp `largeRelationsInsertFile.sql` từ University DB Student Kit v1.2 vào đúng đường dẫn này trước khi khởi tạo cơ sở dữ liệu.
