#include "conflict.h"
#include "db.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/*
 * Hàm phụ: kiểm tra lớp học phần (course_id, sec_id, semester, year) có tồn tại
 * trong bảng section hay không trước khi chạy Q04.
 * Trả về:
 *   1  = có tồn tại
 *   0  = không tồn tại
 *  -1  = lỗi kết nối / lỗi SQL
 */
static int kiem_tra_section_ton_tai(MYSQL *db,
                                    const char *cid,
                                    const char *sec,
                                    const char *sem,
                                    int year) {
    const char *sql =
        "SELECT COUNT(*) FROM section "
        "WHERE course_id = ? AND sec_id = ? AND semester = ? AND year = ?";

    /* 1. Khởi tạo Prepared Statement (tránh SQL injection và bind tham số an toàn) */
    MYSQL_STMT *st = mysql_stmt_init(db);
    if (!st) {
        fprintf(stderr, "Loi mysql_stmt_init.\n");
        return -1;
    }

    /* 2. Biên dịch (prepare) câu lệnh SQL chứa dấu '?' */
    if (mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0) {
        fprintf(stderr, "Loi prepare (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return -1;
    }

    /* 3. Gán (bind) 4 tham số đầu vào tương ứng với 4 dấu '?' trong SQL */
    unsigned long l_cid = (unsigned long)strlen(cid);
    unsigned long l_sec = (unsigned long)strlen(sec);
    unsigned long l_sem = (unsigned long)strlen(sem);

    MYSQL_BIND in[4] = {0}; /* luôn khởi tạo bằng 0 để tránh rác bộ nhớ */
    in[0].buffer_type = MYSQL_TYPE_STRING; in[0].buffer = (void *)cid; in[0].buffer_length = l_cid; in[0].length = &l_cid;
    in[1].buffer_type = MYSQL_TYPE_STRING; in[1].buffer = (void *)sec; in[1].buffer_length = l_sec; in[1].length = &l_sec;
    in[2].buffer_type = MYSQL_TYPE_STRING; in[2].buffer = (void *)sem; in[2].buffer_length = l_sem; in[2].length = &l_sem;
    in[3].buffer_type = MYSQL_TYPE_LONG;   in[3].buffer = &year;

    /* 4. Thực thi câu SQL */
    if (mysql_stmt_bind_param(st, in) != 0 || mysql_stmt_execute(st) != 0) {
        fprintf(stderr, "Loi execute (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return -1;
    }

    /* 5. Gán biến nhận kết quả COUNT(*) (kiểu LONGLONG = int 64-bit) */
    long long cnt = 0;
    MYSQL_BIND out[1] = {0};
    out[0].buffer_type = MYSQL_TYPE_LONGLONG;
    out[0].buffer = &cnt;

    if (mysql_stmt_bind_result(st, out) != 0 || mysql_stmt_store_result(st) != 0) {
        fprintf(stderr, "Loi bind_result/store_result (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return -1;
    }

    /* 6. Đọc 1 dòng kết quả rồi luôn đóng statement để tránh rò rỉ bộ nhớ */
    int rc = mysql_stmt_fetch(st);
    mysql_stmt_close(st);
    if (rc != 0 && rc != MYSQL_DATA_TRUNCATED) {
        return -1;
    }
    return cnt > 0 ? 1 : 0;
}

/*
 * Q04: Kiểm tra trùng lịch trước khi thêm 1 lớp mới cho sinh viên.
 * Tham số verbose = 1: in bảng cảnh báo ra màn hình; verbose = 0: chỉ đếm và trả số lượng.
 * Trả về: số lớp bị trùng (>= 0), hoặc -1 nếu lớp không tồn tại / lỗi SQL.
 */
int cf_check_new_section(MYSQL *db,
                         const char *student_id,
                         const char *course_id,
                         const char *sec_id,
                         const char *semester,
                         int year,
                         int verbose) {
    /* Kiểm tra sớm: nếu lớp mới không có trong bảng section thì báo ngay, tránh báo nhầm 0 trùng */
    int exists = kiem_tra_section_ton_tai(db, course_id, sec_id, semester, year);
    if (exists < 0) {
        return -1;
    }
    if (exists == 0) {
        if (verbose) {
            printf("Lop hoc phan %s-%s (%s %d) khong ton tai trong bang section.\n",
                   course_id, sec_id, semester, year);
        }
        return -1;
    }

    /*
     * Câu SQL Q04 gồm 10 dấu '?':
     *   - target_slot (4 dấu): course_id, sec_id, semester, year
     *   - takes       (3 dấu): student_id, semester, year
     *   - schedule_plan (3 dấu): student_id, semester, year
     * Gọi hàm SQL fn_slots_overlap() đã tạo trong sql/04_extra_schema.sql.
     */
    const char *sql =
        "WITH target_slot AS ("
        "    SELECT course_id, sec_id, time_slot_id FROM section "
        "    WHERE course_id = ? AND sec_id = ? AND semester = ? AND year = ?"
        "), existing AS ("
        "    SELECT 'TAKES' AS src, tk.course_id, tk.sec_id, s.time_slot_id, c.title "
        "    FROM takes tk "
        "    JOIN section s ON s.course_id = tk.course_id AND s.sec_id = tk.sec_id "
        "                  AND s.semester = tk.semester AND s.year = tk.year "
        "    JOIN course c ON c.course_id = tk.course_id "
        "    WHERE tk.ID = ? AND tk.semester = ? AND tk.year = ? "
        "    UNION ALL "
        "    SELECT sp.status AS src, sp.course_id, sp.sec_id, s.time_slot_id, c.title "
        "    FROM schedule_plan sp "
        "    JOIN section s ON s.course_id = sp.course_id AND s.sec_id = sp.sec_id "
        "                  AND s.semester = sp.semester AND s.year = sp.year "
        "    JOIN course c ON c.course_id = sp.course_id "
        "    WHERE sp.student_id = ? AND sp.semester = ? AND sp.year = ? "
        "      AND sp.status IN ('PLANNED', 'CONFLICT')"
        ") "
        "SELECT e.src, e.course_id, e.sec_id, e.title, "
        "       e.time_slot_id, t.time_slot_id, "
        "       CASE WHEN e.time_slot_id = t.time_slot_id THEN 'SAME_SLOT' ELSE 'TIME_OVERLAP' END "
        "FROM existing e CROSS JOIN target_slot t "
        "WHERE NOT (e.course_id = t.course_id AND e.sec_id = t.sec_id) "
        "  AND fn_slots_overlap(e.time_slot_id, t.time_slot_id) = 1";

    MYSQL_STMT *st = mysql_stmt_init(db);
    if (!st) {
        fprintf(stderr, "Loi mysql_stmt_init.\n");
        return -1;
    }
    if (mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0) {
        fprintf(stderr, "Loi prepare Q04 (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return -1;
    }

    /* Bind đúng thứ tự 10 tham số đầu vào */
    unsigned long l_cid = (unsigned long)strlen(course_id);
    unsigned long l_sec = (unsigned long)strlen(sec_id);
    unsigned long l_sem = (unsigned long)strlen(semester);
    unsigned long l_sid = (unsigned long)strlen(student_id);

    MYSQL_BIND in[10] = {0};
    /* 4 tham số cho CTE target_slot */
    in[0].buffer_type = MYSQL_TYPE_STRING; in[0].buffer = (void *)course_id;  in[0].buffer_length = l_cid; in[0].length = &l_cid;
    in[1].buffer_type = MYSQL_TYPE_STRING; in[1].buffer = (void *)sec_id;     in[1].buffer_length = l_sec; in[1].length = &l_sec;
    in[2].buffer_type = MYSQL_TYPE_STRING; in[2].buffer = (void *)semester;   in[2].buffer_length = l_sem; in[2].length = &l_sem;
    in[3].buffer_type = MYSQL_TYPE_LONG;   in[3].buffer = &year;
    /* 3 tham số cho nhánh takes */
    in[4].buffer_type = MYSQL_TYPE_STRING; in[4].buffer = (void *)student_id; in[4].buffer_length = l_sid; in[4].length = &l_sid;
    in[5].buffer_type = MYSQL_TYPE_STRING; in[5].buffer = (void *)semester;   in[5].buffer_length = l_sem; in[5].length = &l_sem;
    in[6].buffer_type = MYSQL_TYPE_LONG;   in[6].buffer = &year;
    /* 3 tham số cho nhánh schedule_plan */
    in[7].buffer_type = MYSQL_TYPE_STRING; in[7].buffer = (void *)student_id; in[7].buffer_length = l_sid; in[7].length = &l_sid;
    in[8].buffer_type = MYSQL_TYPE_STRING; in[8].buffer = (void *)semester;   in[8].buffer_length = l_sem; in[8].length = &l_sem;
    in[9].buffer_type = MYSQL_TYPE_LONG;   in[9].buffer = &year;

    if (mysql_stmt_bind_param(st, in) != 0 || mysql_stmt_execute(st) != 0) {
        fprintf(stderr, "Loi execute Q04 (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return -1;
    }

    /* Chuẩn bị 7 buffer nhận 7 cột kết quả (MySQL 8 dùng bool thay vì my_bool) */
    char src[16], c_id[16], s_id[16], title[64], slot_old[8], slot_new[8], ctype[16];
    unsigned long len[7] = {0};
    bool is_null[7] = {false}, is_err[7] = {false};

    MYSQL_BIND out[7] = {0};
    char *bufs[7] = {src, c_id, s_id, title, slot_old, slot_new, ctype};
    unsigned long sizes[7] = {sizeof(src), sizeof(c_id), sizeof(s_id), sizeof(title),
                              sizeof(slot_old), sizeof(slot_new), sizeof(ctype)};
    for (int i = 0; i < 7; ++i) {
        out[i].buffer_type = MYSQL_TYPE_STRING;
        out[i].buffer = bufs[i];
        out[i].buffer_length = sizes[i];
        out[i].length = &len[i];
        out[i].is_null = &is_null[i];
        out[i].error = &is_err[i];
    }

    if (mysql_stmt_bind_result(st, out) != 0 || mysql_stmt_store_result(st) != 0) {
        fprintf(stderr, "Loi ket qua Q04 (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return -1;
    }

    /* Lặp đọc từng lớp bị trùng; MYSQL_DATA_TRUNCATED nghĩa là chuỗi dài hơn buffer nhưng vẫn đọc được */
    int count = 0;
    int rc;
    while ((rc = mysql_stmt_fetch(st)) == 0 || rc == MYSQL_DATA_TRUNCATED) {
        for (int i = 0; i < 7; ++i) {
            bufs[i][sizes[i] - 1] = '\0'; /* đảm bảo luôn kết thúc chuỗi an toàn */
        }
        if (verbose) {
            if (count == 0) {
                printf("\n[CANH BAO TRUNG LICH] Lop %s-%s (%s %d) bi trung voi:\n",
                       course_id, sec_id, semester, year);
                printf("%-9s %-8s %-6s %-26s %-6s %-6s %-12s\n",
                       "NGUON", "MON", "LOP", "TEN MON", "SLOT_C", "SLOT_M", "LOAI");
            }
            printf("%-9s %-8s %-6s %-26s %-6s %-6s %-12s\n",
                   is_null[0] ? "-" : src,
                   is_null[1] ? "-" : c_id,
                   is_null[2] ? "-" : s_id,
                   is_null[3] ? "-" : title,
                   is_null[4] ? "-" : slot_old,
                   is_null[5] ? "-" : slot_new,
                   is_null[6] ? "-" : ctype);
        }
        ++count;
    }

    /* MYSQL_NO_DATA là hết dòng bình thường; giá trị khác là lỗi fetch */
    if (rc != MYSQL_NO_DATA) {
        fprintf(stderr, "Loi fetch Q04 (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return -1;
    }

    if (verbose && count == 0) {
        printf("\n[OK] Lop %s-%s (%s %d) khong trung lich voi lop nao.\n",
               course_id, sec_id, semester, year);
    }

    mysql_stmt_close(st);
    return count;
}

/*
 * Q05: Liệt kê mọi cặp lớp đang bị trùng lịch trong kỳ của sinh viên (gồm takes + schedule_plan).
 * Dùng CTE stu_secs rồi self-join (a JOIN b) với điều kiện a < b để khử cặp lặp và tự so sánh.
 * Trả về: số cặp trùng (>= 0) để Q08 có thể gọi lại kiểm tra, hoặc -1 nếu lỗi SQL.
 */
int cf_list_student_conflicts(MYSQL *db,
                              const char *student_id,
                              const char *semester,
                              int year,
                              int verbose) {
    /* 6 dấu '?': 3 cho nhánh takes + 3 cho nhánh schedule_plan */
    const char *sql =
        "WITH stu_secs AS ("
        "    SELECT 'TAKES' AS src, tk.course_id, tk.sec_id, s.time_slot_id, c.title "
        "    FROM takes tk "
        "    JOIN section s ON s.course_id = tk.course_id AND s.sec_id = tk.sec_id "
        "                  AND s.semester = tk.semester AND s.year = tk.year "
        "    JOIN course c ON c.course_id = tk.course_id "
        "    WHERE tk.ID = ? AND tk.semester = ? AND tk.year = ? "
        "    UNION ALL "
        "    SELECT sp.status AS src, sp.course_id, sp.sec_id, s.time_slot_id, c.title "
        "    FROM schedule_plan sp "
        "    JOIN section s ON s.course_id = sp.course_id AND s.sec_id = sp.sec_id "
        "                  AND s.semester = sp.semester AND s.year = sp.year "
        "    JOIN course c ON c.course_id = sp.course_id "
        "    WHERE sp.student_id = ? AND sp.semester = ? AND sp.year = ? "
        "      AND sp.status IN ('PLANNED', 'CONFLICT')"
        ") "
        "SELECT a.src, a.course_id, a.sec_id, a.time_slot_id, "
        "       b.src, b.course_id, b.sec_id, b.time_slot_id, "
        "       CASE WHEN a.time_slot_id = b.time_slot_id THEN 'SAME_SLOT' ELSE 'TIME_OVERLAP' END "
        "FROM stu_secs a "
        "JOIN stu_secs b "
        "  ON (a.course_id < b.course_id OR (a.course_id = b.course_id AND a.sec_id < b.sec_id)) "
        "WHERE fn_slots_overlap(a.time_slot_id, b.time_slot_id) = 1 "
        "ORDER BY a.course_id, a.sec_id, b.course_id, b.sec_id";

    MYSQL_STMT *st = mysql_stmt_init(db);
    if (!st) {
        fprintf(stderr, "Loi mysql_stmt_init.\n");
        return -1;
    }
    if (mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0) {
        fprintf(stderr, "Loi prepare Q05 (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return -1;
    }

    /* Bind 6 tham số (lặp lại bộ student_id, semester, year cho cả 2 vế UNION ALL) */
    unsigned long l_sid = (unsigned long)strlen(student_id);
    unsigned long l_sem = (unsigned long)strlen(semester);

    MYSQL_BIND in[6] = {0};
    in[0].buffer_type = MYSQL_TYPE_STRING; in[0].buffer = (void *)student_id; in[0].buffer_length = l_sid; in[0].length = &l_sid;
    in[1].buffer_type = MYSQL_TYPE_STRING; in[1].buffer = (void *)semester;   in[1].buffer_length = l_sem; in[1].length = &l_sem;
    in[2].buffer_type = MYSQL_TYPE_LONG;   in[2].buffer = &year;

    in[3].buffer_type = MYSQL_TYPE_STRING; in[3].buffer = (void *)student_id; in[3].buffer_length = l_sid; in[3].length = &l_sid;
    in[4].buffer_type = MYSQL_TYPE_STRING; in[4].buffer = (void *)semester;   in[4].buffer_length = l_sem; in[4].length = &l_sem;
    in[5].buffer_type = MYSQL_TYPE_LONG;   in[5].buffer = &year;

    if (mysql_stmt_bind_param(st, in) != 0 || mysql_stmt_execute(st) != 0) {
        fprintf(stderr, "Loi execute Q05 (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return -1;
    }

    /* 9 cột kết quả: (nguồn, môn, lớp, slot) của lớp 1 + (nguồn, môn, lớp, slot) của lớp 2 + loại trùng */
    char s1[16], c1[16], sec1[16], sl1[8], s2[16], c2[16], sec2[16], sl2[8], ctype[16];
    unsigned long len[9] = {0};
    bool is_null[9] = {false}, is_err[9] = {false};

    MYSQL_BIND out[9] = {0};
    char *bufs[9] = {s1, c1, sec1, sl1, s2, c2, sec2, sl2, ctype};
    unsigned long sizes[9] = {sizeof(s1), sizeof(c1), sizeof(sec1), sizeof(sl1),
                              sizeof(s2), sizeof(c2), sizeof(sec2), sizeof(sl2), sizeof(ctype)};
    for (int i = 0; i < 9; ++i) {
        out[i].buffer_type = MYSQL_TYPE_STRING;
        out[i].buffer = bufs[i];
        out[i].buffer_length = sizes[i];
        out[i].length = &len[i];
        out[i].is_null = &is_null[i];
        out[i].error = &is_err[i];
    }

    if (mysql_stmt_bind_result(st, out) != 0 || mysql_stmt_store_result(st) != 0) {
        fprintf(stderr, "Loi ket qua Q05 (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return -1;
    }

    int count = 0;
    int rc;
    while ((rc = mysql_stmt_fetch(st)) == 0 || rc == MYSQL_DATA_TRUNCATED) {
        for (int i = 0; i < 9; ++i) {
            bufs[i][sizes[i] - 1] = '\0';
        }
        if (verbose) {
            if (count == 0) {
                printf("\n[DANH SACH CAP TRUNG LICH] SV %s (%s %d):\n", student_id, semester, year);
                printf("%-18s %-6s  vs  %-18s %-6s  %-12s\n",
                       "LOP 1 (NGUON)", "SLOT1", "LOP 2 (NGUON)", "SLOT2", "LOAI");
            }
            printf("%s-%s (%s)%*s %-6s  vs  %s-%s (%s)%*s %-6s  %-12s\n",
                   is_null[1] ? "-" : c1, is_null[2] ? "-" : sec1, is_null[0] ? "-" : s1,
                   (int)(15 > strlen(c1) + strlen(sec1) + strlen(s1) + 3 ? 15 - (strlen(c1) + strlen(sec1) + strlen(s1) + 3) : 1), "",
                   is_null[3] ? "-" : sl1,
                   is_null[5] ? "-" : c2, is_null[6] ? "-" : sec2, is_null[4] ? "-" : s2,
                   (int)(15 > strlen(c2) + strlen(sec2) + strlen(s2) + 3 ? 15 - (strlen(c2) + strlen(sec2) + strlen(s2) + 3) : 1), "",
                   is_null[7] ? "-" : sl2,
                   is_null[8] ? "-" : ctype);
        }
        ++count;
    }

    if (rc != MYSQL_NO_DATA) {
        fprintf(stderr, "Loi fetch Q05 (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return -1;
    }

    if (verbose) {
        if (count == 0) {
            printf("\n[OK] SV %s (%s %d) khong co cap lop nao trung lich.\n",
                   student_id, semester, year);
        } else {
            printf("Tong cong: %d cap trung lich.\n", count);
        }
    }

    mysql_stmt_close(st);
    return count;
}

/* Giao diện console cho Q04: nhập & kiểm tra 5 tham số trước khi gọi cf_check_new_section(). */
void cf_menu_check_new(MYSQL *db) {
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

    cf_check_new_section(db, sid, cid, sec, sem, year, 1);
}

/* Giao diện console cho Q05: nhập & kiểm tra 3 tham số trước khi gọi cf_list_student_conflicts(). */
void cf_menu_list_conflicts(MYSQL *db) {
    char sid[16], sem[16];
    int year = 0;

    if (!doc_dong("Nhap student_id: ", sid, sizeof(sid)) || !hop_le_id(sid)) {
        puts("student_id khong hop le (1-5 chu so).");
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

    cf_list_student_conflicts(db, sid, sem, year, 1);
}
