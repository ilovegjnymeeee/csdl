#include "plan.h"
#include "conflict.h"
#include "db.h"

#include <stdio.h>
#include <string.h>

/*
 * Q06 - INSERT: Thêm 1 lớp vào bảng kế hoạch schedule_plan.
 * Tự động gọi Q04 trước để cảnh báo nếu bị trùng lịch:
 *   - Không trùng -> lưu status = 'PLANNED'
 *   - Có trùng    -> hỏi xác nhận; nếu đồng ý thì lưu status = 'CONFLICT'
 * Bắt rõ mã lỗi MySQL: 1062 (trùng khóa chính 5 cột), 1452 (sai khóa ngoại).
 */
void pl_add(MYSQL *db) {
    char sid[16], cid[16], sec[16], sem[16], note[201];
    int year = 0;

    /* 1. Nhập và validate đủ 5 cột khóa chính + ghi chú tùy chọn */
    if (!doc_dong("Nhap student_id: ", sid, sizeof(sid)) || !hop_le_id(sid)) {
        puts("student_id khong hop le (1-5 chu so).");
        return;
    }
    if (!doc_dong("Nhap course_id: ", cid, sizeof(cid)) || !hop_le_ma_ngan(cid, 8)) {
        puts("course_id khong hop le.");
        return;
    }
    if (!doc_dong("Nhap sec_id: ", sec, sizeof(sec)) || !hop_le_ma_ngan(sec, 8)) {
        puts("sec_id khong hop le.");
        return;
    }
    if (!doc_dong("Nhap semester (Fall/Winter/Spring/Summer): ", sem, sizeof(sem)) || !hop_le_semester(sem)) {
        puts("semester khong hop le.");
        return;
    }
    if (!doc_int("Nhap year (1702-2099): ", &year) || !hop_le_year(year)) {
        puts("year khong hop le.");
        return;
    }
    if (!doc_dong("Nhap ghi chu (Enter de bo trong): ", note, sizeof(note))) {
        return;
    }

    /* 2. Gọi Q04 kiểm tra trùng lịch trước khi INSERT */
    int conflicts = cf_check_new_section(db, sid, cid, sec, sem, year, 1);
    if (conflicts < 0) {
        return; /* lớp không tồn tại hoặc lỗi SQL */
    }

    const char *status = (conflicts > 0) ? "CONFLICT" : "PLANNED";
    if (conflicts > 0) {
        char ans[16];
        doc_dong("Lop bi trung lich! Van luu voi trang thai CONFLICT? (y/n): ", ans, sizeof(ans));
        if (ans[0] != 'y' && ans[0] != 'Y') {
            puts("Da huy them lop.");
            return;
        }
    }

    /* 3. NULLIF(?, '') chuyển chuỗi rỗng thành SQL NULL cho cột note */
    const char *sql =
        "INSERT INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note) "
        "VALUES (?, ?, ?, ?, ?, ?, NULLIF(?, ''))";

    MYSQL_STMT *st = mysql_stmt_init(db);
    if (!st) {
        fprintf(stderr, "Loi mysql_stmt_init.\n");
        return;
    }
    if (mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0) {
        fprintf(stderr, "Loi prepare Q06 INSERT (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return;
    }

    /* 4. Bind 7 tham số đầu vào theo đúng thứ tự dấu '?' */
    unsigned long l_sid = (unsigned long)strlen(sid);
    unsigned long l_cid = (unsigned long)strlen(cid);
    unsigned long l_sec = (unsigned long)strlen(sec);
    unsigned long l_sem = (unsigned long)strlen(sem);
    unsigned long l_sta = (unsigned long)strlen(status);
    unsigned long l_not = (unsigned long)strlen(note);

    MYSQL_BIND in[7] = {0};
    in[0].buffer_type = MYSQL_TYPE_STRING; in[0].buffer = sid;            in[0].buffer_length = l_sid; in[0].length = &l_sid;
    in[1].buffer_type = MYSQL_TYPE_STRING; in[1].buffer = cid;            in[1].buffer_length = l_cid; in[1].length = &l_cid;
    in[2].buffer_type = MYSQL_TYPE_STRING; in[2].buffer = sec;            in[2].buffer_length = l_sec; in[2].length = &l_sec;
    in[3].buffer_type = MYSQL_TYPE_STRING; in[3].buffer = sem;            in[3].buffer_length = l_sem; in[3].length = &l_sem;
    in[4].buffer_type = MYSQL_TYPE_LONG;   in[4].buffer = &year;
    in[5].buffer_type = MYSQL_TYPE_STRING; in[5].buffer = (void *)status; in[5].buffer_length = l_sta; in[5].length = &l_sta;
    in[6].buffer_type = MYSQL_TYPE_STRING; in[6].buffer = note;           in[6].buffer_length = l_not; in[6].length = &l_not;

    /* 5. Thực thi và phân tích mã lỗi nếu thất bại */
    if (mysql_stmt_bind_param(st, in) != 0 || mysql_stmt_execute(st) != 0) {
        unsigned int err = mysql_stmt_errno(st);
        if (err == 1062) {
            puts("Loi (1062): Lop nay da ton tai trong schedule_plan.");
        } else if (err == 1452) {
            puts("Loi (1452): Sinh vien hoac lop hoc phan khong ton tai.");
        } else {
            fprintf(stderr, "Loi SQL (%u): %s\n", err, mysql_stmt_error(st));
        }
    } else {
        printf("Da them lop %s-%s (%s %d) cho SV %s voi trang thai %s.\n",
               cid, sec, sem, year, sid, status);
    }
    mysql_stmt_close(st);
}

/*
 * Q06 - UPDATE: Đổi trạng thái (chỉ cho phép PLANNED / CANCELLED) và ghi chú.
 * Không cho người dùng tự đặt 'CONFIRMED' vì chỉ transaction Q08 mới được phép chốt vào takes.
 */
void pl_update(MYSQL *db) {
    char sid[16], cid[16], sec[16], sem[16], status[16], note[201];
    int year = 0;

    if (!doc_dong("Nhap student_id: ", sid, sizeof(sid)) || !hop_le_id(sid)) {
        puts("student_id khong hop le (1-5 chu so).");
        return;
    }
    if (!doc_dong("Nhap course_id: ", cid, sizeof(cid)) || !hop_le_ma_ngan(cid, 8)) {
        puts("course_id khong hop le.");
        return;
    }
    if (!doc_dong("Nhap sec_id: ", sec, sizeof(sec)) || !hop_le_ma_ngan(sec, 8)) {
        puts("sec_id khong hop le.");
        return;
    }
    if (!doc_dong("Nhap semester (Fall/Winter/Spring/Summer): ", sem, sizeof(sem)) || !hop_le_semester(sem)) {
        puts("semester khong hop le.");
        return;
    }
    if (!doc_int("Nhap year (1702-2099): ", &year) || !hop_le_year(year)) {
        puts("year khong hop le.");
        return;
    }
    if (!doc_dong("Nhap status moi (PLANNED/CANCELLED): ", status, sizeof(status))) {
        return;
    }
    if (strcmp(status, "PLANNED") != 0 && strcmp(status, "CANCELLED") != 0) {
        puts("Chi cho phep doi sang PLANNED hoac CANCELLED (CONFIRMED chi duoc cap nhat boi Q08).");
        return;
    }
    if (!doc_dong("Nhap ghi chu moi (Enter de xoa ghi chu): ", note, sizeof(note))) {
        return;
    }

    const char *sql =
        "UPDATE schedule_plan SET status = ?, note = NULLIF(?, '') "
        "WHERE student_id = ? AND course_id = ? AND sec_id = ? AND semester = ? AND year = ?";

    MYSQL_STMT *st = mysql_stmt_init(db);
    if (!st) {
        fprintf(stderr, "Loi mysql_stmt_init.\n");
        return;
    }
    if (mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0) {
        fprintf(stderr, "Loi prepare Q06 UPDATE (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return;
    }

    unsigned long l_sta = (unsigned long)strlen(status);
    unsigned long l_not = (unsigned long)strlen(note);
    unsigned long l_sid = (unsigned long)strlen(sid);
    unsigned long l_cid = (unsigned long)strlen(cid);
    unsigned long l_sec = (unsigned long)strlen(sec);
    unsigned long l_sem = (unsigned long)strlen(sem);

    /* Bind đúng thứ tự: 2 cột SET trước, 5 cột WHERE sau */
    MYSQL_BIND in[7] = {0};
    in[0].buffer_type = MYSQL_TYPE_STRING; in[0].buffer = status; in[0].buffer_length = l_sta; in[0].length = &l_sta;
    in[1].buffer_type = MYSQL_TYPE_STRING; in[1].buffer = note;   in[1].buffer_length = l_not; in[1].length = &l_not;
    in[2].buffer_type = MYSQL_TYPE_STRING; in[2].buffer = sid;    in[2].buffer_length = l_sid; in[2].length = &l_sid;
    in[3].buffer_type = MYSQL_TYPE_STRING; in[3].buffer = cid;    in[3].buffer_length = l_cid; in[3].length = &l_cid;
    in[4].buffer_type = MYSQL_TYPE_STRING; in[4].buffer = sec;    in[4].buffer_length = l_sec; in[4].length = &l_sec;
    in[5].buffer_type = MYSQL_TYPE_STRING; in[5].buffer = sem;    in[5].buffer_length = l_sem; in[5].length = &l_sem;
    in[6].buffer_type = MYSQL_TYPE_LONG;   in[6].buffer = &year;

    if (mysql_stmt_bind_param(st, in) != 0 || mysql_stmt_execute(st) != 0) {
        fprintf(stderr, "Loi SQL (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
    } else if (mysql_stmt_affected_rows(st) == 0) {
        /* Không tìm thấy khóa chính hoặc dữ liệu mới giống hệt dữ liệu cũ */
        puts("Khong tim thay dong nao (hoac gia tri khong doi) trong schedule_plan.");
    } else {
        printf("Da cap nhat thanh cong (%llu dong).\n", (unsigned long long)mysql_stmt_affected_rows(st));
    }
    mysql_stmt_close(st);
}

/*
 * Q06 - DELETE: Xóa 1 lớp khỏi schedule_plan theo khóa chính 5 cột.
 */
void pl_remove(MYSQL *db) {
    char sid[16], cid[16], sec[16], sem[16];
    int year = 0;

    if (!doc_dong("Nhap student_id: ", sid, sizeof(sid)) || !hop_le_id(sid)) {
        puts("student_id khong hop le (1-5 chu so).");
        return;
    }
    if (!doc_dong("Nhap course_id: ", cid, sizeof(cid)) || !hop_le_ma_ngan(cid, 8)) {
        puts("course_id khong hop le.");
        return;
    }
    if (!doc_dong("Nhap sec_id: ", sec, sizeof(sec)) || !hop_le_ma_ngan(sec, 8)) {
        puts("sec_id khong hop le.");
        return;
    }
    if (!doc_dong("Nhap semester (Fall/Winter/Spring/Summer): ", sem, sizeof(sem)) || !hop_le_semester(sem)) {
        puts("semester khong hop le.");
        return;
    }
    if (!doc_int("Nhap year (1702-2099): ", &year) || !hop_le_year(year)) {
        puts("year khong hop le.");
        return;
    }

    const char *sql =
        "DELETE FROM schedule_plan "
        "WHERE student_id = ? AND course_id = ? AND sec_id = ? AND semester = ? AND year = ?";

    MYSQL_STMT *st = mysql_stmt_init(db);
    if (!st) {
        fprintf(stderr, "Loi mysql_stmt_init.\n");
        return;
    }
    if (mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0) {
        fprintf(stderr, "Loi prepare Q06 DELETE (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return;
    }

    unsigned long l_sid = (unsigned long)strlen(sid);
    unsigned long l_cid = (unsigned long)strlen(cid);
    unsigned long l_sec = (unsigned long)strlen(sec);
    unsigned long l_sem = (unsigned long)strlen(sem);

    MYSQL_BIND in[5] = {0};
    in[0].buffer_type = MYSQL_TYPE_STRING; in[0].buffer = sid; in[0].buffer_length = l_sid; in[0].length = &l_sid;
    in[1].buffer_type = MYSQL_TYPE_STRING; in[1].buffer = cid; in[1].buffer_length = l_cid; in[1].length = &l_cid;
    in[2].buffer_type = MYSQL_TYPE_STRING; in[2].buffer = sec; in[2].buffer_length = l_sec; in[2].length = &l_sec;
    in[3].buffer_type = MYSQL_TYPE_STRING; in[3].buffer = sem; in[3].buffer_length = l_sem; in[3].length = &l_sem;
    in[4].buffer_type = MYSQL_TYPE_LONG;   in[4].buffer = &year;

    if (mysql_stmt_bind_param(st, in) != 0 || mysql_stmt_execute(st) != 0) {
        fprintf(stderr, "Loi SQL (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
    } else if (mysql_stmt_affected_rows(st) == 0) {
        puts("Khong tim thay lop nay trong schedule_plan de xoa.");
    } else {
        printf("Da xoa %llu dong khoi schedule_plan.\n", (unsigned long long)mysql_stmt_affected_rows(st));
    }
    mysql_stmt_close(st);
}
