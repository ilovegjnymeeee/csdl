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

/* ===================== Q07 + Q08 ===================== */

/*
 * Hàm phụ: chuẩn bị, gán tham số và chạy 1 câu SQL.
 * Các dấu '?' trong SQL luôn đi theo bộ 3: (mã SV, học kỳ, năm).
 * so_bo = số bộ 3 trong câu SQL (1 hoặc 2).
 * Trả về statement đã chạy xong (nơi gọi phải tự đóng), hoặc NULL nếu lỗi.
 */
static MYSQL_STMT *chay_sql(MYSQL *db, const char *sql, int so_bo,
                            const char *sid, const char *sem, int year) {
    MYSQL_STMT *st = mysql_stmt_init(db);
    if (!st) {
        fprintf(stderr, "Loi mysql_stmt_init.\n");
        return NULL;
    }

    unsigned long l_sid = (unsigned long)strlen(sid);
    unsigned long l_sem = (unsigned long)strlen(sem);
    MYSQL_BIND in[6] = {0};
    for (int i = 0; i < so_bo; ++i) {
        MYSQL_BIND *b = &in[i * 3]; /* vị trí bắt đầu của bộ 3 thứ i */
        b[0].buffer_type = MYSQL_TYPE_STRING; b[0].buffer = (void *)sid; b[0].buffer_length = l_sid; b[0].length = &l_sid;
        b[1].buffer_type = MYSQL_TYPE_STRING; b[1].buffer = (void *)sem; b[1].buffer_length = l_sem; b[1].length = &l_sem;
        b[2].buffer_type = MYSQL_TYPE_LONG;   b[2].buffer = &year;
    }

    if (mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0 ||
        mysql_stmt_bind_param(st, in) != 0 ||
        mysql_stmt_execute(st) != 0) {
        fprintf(stderr, "Loi SQL (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return NULL;
    }
    return st;
}

/* Q07a: đối chiếu kế hoạch (schedule_plan) với lớp đã đăng ký (takes). */
void pl_compare_with_takes(MYSQL *db, const char *sid, const char *sem, int year) {
    const char *sql =
        /* nửa đầu: lớp trong kế hoạch đã có trong takes chưa */
        "SELECT p.course_id, p.sec_id, p.status, "
        "       IF(t.ID IS NULL, 'CHUA_DANG_KI', 'DA_CO_TRONG_TAKES') AS doi_chieu "
        "FROM schedule_plan p "
        "LEFT JOIN takes t "
        "  ON t.ID = p.student_id AND t.course_id = p.course_id "
        " AND t.sec_id = p.sec_id AND t.semester = p.semester AND t.year = p.year "
        "WHERE p.student_id = ? AND p.semester = ? AND p.year = ? "
        "UNION ALL "
        /* nửa sau: lớp có trong takes mà không có trong kế hoạch */
        "SELECT t.course_id, t.sec_id, NULL, 'CHI_CO_TRONG_TAKES' "
        "FROM schedule_plan p "
        "RIGHT JOIN takes t "
        "  ON t.ID = p.student_id AND t.course_id = p.course_id "
        " AND t.sec_id = p.sec_id AND t.semester = p.semester AND t.year = p.year "
        "WHERE t.ID = ? AND t.semester = ? AND t.year = ? "
        "  AND p.student_id IS NULL";

    MYSQL_STMT *st = chay_sql(db, sql, 2, sid, sem, year);
    if (!st) {
        return;
    }

    /* 4 cột kết quả đều là chuỗi */
    char mon[16] = "", lop[16] = "", status[16] = "", doi_chieu[32] = "";
    char *bufs[4] = {mon, lop, status, doi_chieu};
    unsigned long sizes[4] = {sizeof(mon), sizeof(lop), sizeof(status), sizeof(doi_chieu)};
    bool is_null[4] = {false};
    MYSQL_BIND out[4] = {0};
    for (int i = 0; i < 4; ++i) {
        out[i].buffer_type = MYSQL_TYPE_STRING;
        out[i].buffer = bufs[i];
        out[i].buffer_length = sizes[i];
        out[i].is_null = &is_null[i];
    }
    if (mysql_stmt_bind_result(st, out) != 0 || mysql_stmt_store_result(st) != 0) {
        fprintf(stderr, "Loi ket qua Q07a (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return;
    }

    printf("\n[DOI CHIEU KE HOACH - TAKES] SV %s (%s %d):\n", sid, sem, year);
    printf("%-8s %-6s %-10s %-20s\n", "MON", "LOP", "STATUS", "DOI CHIEU");
    int count = 0, rc;
    while ((rc = mysql_stmt_fetch(st)) == 0) {
        /* lớp chỉ có trong takes thì status là NULL, in dấu '-' */
        printf("%-8s %-6s %-10s %-20s\n", mon, lop, is_null[2] ? "-" : status, doi_chieu);
        ++count;
    }
    if (rc != MYSQL_NO_DATA) {
        fprintf(stderr, "Loi doc ket qua Q07a (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
    } else if (count == 0) {
        puts("(khong co lop nao)");
    }
    mysql_stmt_close(st);
}

/* Q07b: thống kê số lớp và số tín chỉ theo từng ngày. */
void pl_stats_by_day(MYSQL *db, const char *sid, const char *sem, int year) {
    const char *sql =
        "WITH u AS ("
        "    SELECT course_id, sec_id, semester, year FROM takes "
        "    WHERE ID = ? AND semester = ? AND year = ? "
        "    UNION " /* bỏ dòng trùng, để một lớp không bị đếm 2 lần */
        "    SELECT course_id, sec_id, semester, year FROM schedule_plan "
        "    WHERE student_id = ? AND semester = ? AND year = ? "
        "      AND (status = 'PLANNED' OR status = 'CONFLICT')"
        ") "
        "SELECT COALESCE(ts.day, 'UNDEF') AS thu, "
        "       COUNT(DISTINCT u.course_id, u.sec_id) AS so_lop, "
        "       SUM(c.credits) AS tong_tc "
        "FROM u "
        "JOIN section s USING (course_id, sec_id, semester, year) "
        "JOIN course c USING (course_id) "
        "LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id "
        "GROUP BY thu "
        "ORDER BY FIELD(thu, 'M', 'T', 'W', 'R', 'F', 'UNDEF')";

    MYSQL_STMT *st = chay_sql(db, sql, 2, sid, sem, year);
    if (!st) {
        return;
    }

    /* 3 cột kết quả: 1 chuỗi + 2 số */
    char thu[8] = "";
    long long so_lop = 0, tong_tc = 0;
    MYSQL_BIND out[3] = {0};
    out[0].buffer_type = MYSQL_TYPE_STRING;   out[0].buffer = thu; out[0].buffer_length = sizeof(thu);
    out[1].buffer_type = MYSQL_TYPE_LONGLONG; out[1].buffer = &so_lop;
    out[2].buffer_type = MYSQL_TYPE_LONGLONG; out[2].buffer = &tong_tc;
    if (mysql_stmt_bind_result(st, out) != 0 || mysql_stmt_store_result(st) != 0) {
        fprintf(stderr, "Loi ket qua Q07b (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return;
    }

    printf("\n[TAI HOC THEO NGAY] SV %s (%s %d):\n", sid, sem, year);
    printf("%-6s %-7s %-8s\n", "THU", "SO LOP", "TIN CHI");
    int count = 0, rc;
    while ((rc = mysql_stmt_fetch(st)) == 0) {
        printf("%-6s %-7lld %-8lld\n", thu, so_lop, tong_tc);
        ++count;
    }
    if (rc != MYSQL_NO_DATA) {
        fprintf(stderr, "Loi doc ket qua Q07b (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
    } else if (count == 0) {
        puts("(khong co lop nao)");
    }
    mysql_stmt_close(st);
}

/* Hàm phụ Q08: đếm và khóa các lớp đang chờ xác nhận. Trả về -1 nếu lỗi. */
static long long dem_lop_cho(MYSQL *db, const char *sid, const char *sem, int year) {
    MYSQL_STMT *st = chay_sql(db,
        "SELECT COUNT(*) FROM schedule_plan "
        "WHERE student_id = ? AND semester = ? AND year = ? "
        "  AND status = 'PLANNED' FOR UPDATE",
        1, sid, sem, year);
    if (!st) {
        return -1;
    }
    long long cnt = 0;
    MYSQL_BIND out[1] = {0};
    out[0].buffer_type = MYSQL_TYPE_LONGLONG;
    out[0].buffer = &cnt;
    if (mysql_stmt_bind_result(st, out) != 0 || mysql_stmt_store_result(st) != 0 ||
        mysql_stmt_fetch(st) != 0) {
        fprintf(stderr, "Loi dem lop cho (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        cnt = -1;
    }
    mysql_stmt_close(st);
    return cnt;
}

/*
 * Q08: xác nhận kế hoạch vào takes bằng transaction.
 * Trả về 1 nếu COMMIT, 0 nếu ROLLBACK.
 */
int pl_confirm_schedule(MYSQL *db, const char *sid, const char *sem, int year) {
    MYSQL_STMT *st;
    int ok = 0; /* chỉ thành 1 khi COMMIT xong */

    /* tắt tự động lưu: từ đây mọi thay đổi chỉ là tạm cho tới khi COMMIT */
    if (mysql_autocommit(db, 0) != 0) {
        fprintf(stderr, "Khong mo duoc transaction (%u): %s\n", mysql_errno(db), mysql_error(db));
        return 0;
    }

    /* bước 1: đếm và khóa các lớp chờ xác nhận */
    long long so_lop = dem_lop_cho(db, sid, sem, year);
    if (so_lop < 0) {
        goto ket_thuc;
    }
    if (so_lop == 0) {
        puts("Khong co lop PLANNED nao de xac nhan.");
        goto ket_thuc;
    }

    /* bước 2: gọi lại Q05, in và đếm các cặp trùng lịch */
    int so_cap = cf_list_student_conflicts(db, sid, sem, year, 1);
    if (so_cap != 0) {
        if (so_cap > 0) {
            printf("Con %d cap trung lich, khong the xac nhan.\n", so_cap);
        }
        goto ket_thuc;
    }

    /* bước 3: ghi các lớp PLANNED vào takes */
    st = chay_sql(db,
        "INSERT INTO takes (ID, course_id, sec_id, semester, year, grade) "
        "SELECT student_id, course_id, sec_id, semester, year, NULL "
        "FROM schedule_plan "
        "WHERE student_id = ? AND semester = ? AND year = ? AND status = 'PLANNED'",
        1, sid, sem, year);
    if (!st) {
        goto ket_thuc;
    }
    mysql_stmt_close(st);

    /* bước 4: đánh dấu đã xác nhận */
    st = chay_sql(db,
        "UPDATE schedule_plan SET status = 'CONFIRMED' "
        "WHERE student_id = ? AND semester = ? AND year = ? AND status = 'PLANNED'",
        1, sid, sem, year);
    if (!st) {
        goto ket_thuc;
    }
    mysql_stmt_close(st);

    /* bước 5: lưu thật */
    if (mysql_commit(db) != 0) {
        fprintf(stderr, "Loi COMMIT (%u): %s\n", mysql_errno(db), mysql_error(db));
        goto ket_thuc;
    }
    ok = 1;

ket_thuc:
    if (ok) {
        printf("[COMMIT] Da ghi %lld lop vao takes.\n", so_lop);
    } else {
        mysql_rollback(db); /* hủy mọi thay đổi tạm */
        puts("[ROLLBACK] Khong co thay doi nao duoc luu.");
    }
    mysql_autocommit(db, 1); /* luôn bật lại cho các chức năng khác */
    return ok;
}

/* Hàm phụ: nhập và kiểm tra 3 tham số dùng chung cho Q07, Q08. */
static bool nhap_sv_ky_nam(char *sid, size_t sz_sid, char *sem, size_t sz_sem, int *year) {
    if (!doc_dong("Nhap student_id: ", sid, sz_sid) || !hop_le_id(sid)) {
        puts("student_id khong hop le (1-5 chu so).");
        return false;
    }
    if (!doc_dong("Nhap semester (Fall/Winter/Spring/Summer): ", sem, sz_sem) || !hop_le_semester(sem)) {
        puts("semester khong hop le.");
        return false;
    }
    if (!doc_int("Nhap year (1702-2099): ", year) || !hop_le_year(*year)) {
        puts("year khong hop le.");
        return false;
    }
    return true;
}

/* Giao diện console cho Q07: chạy cả đối chiếu và thống kê. */
void pl_menu_compare_stats(MYSQL *db) {
    char sid[16], sem[16];
    int year = 0;
    if (nhap_sv_ky_nam(sid, sizeof(sid), sem, sizeof(sem), &year)) {
        pl_compare_with_takes(db, sid, sem, year);
        pl_stats_by_day(db, sid, sem, year);
    }
}

/* Giao diện console cho Q08. */
void pl_menu_confirm(MYSQL *db) {
    char sid[16], sem[16];
    int year = 0;
    if (nhap_sv_ky_nam(sid, sizeof(sid), sem, sizeof(sem), &year)) {
        pl_confirm_schedule(db, sid, sem, year);
    }
}
