#include "plan.h"
#include "db.h"

#include <stdio.h>
#include <string.h>

void pl_list_plan(MYSQL *db) {
    char id[32];
    if (!input_student_id(id, sizeof(id))) return;

    const char *sql =
        "SELECT sp.course_id AS ma_mon, sp.sec_id AS lop, c.title AS ten_mon, "
        "       sp.semester AS hoc_ky, sp.year AS nam, s.time_slot_id AS slot, "
        "       sp.status AS trang_thai, COALESCE(sp.note, '-') AS ghi_chu "
        "FROM schedule_plan sp "
        "JOIN section s ON s.course_id = sp.course_id AND s.sec_id = sp.sec_id "
        "               AND s.semester = sp.semester AND s.year = sp.year "
        "JOIN course c ON c.course_id = sp.course_id "
        "WHERE sp.student_id = ? "
        "ORDER BY sp.year, sp.semester, sp.course_id, sp.sec_id";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi xem schedule_plan"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[1];
    unsigned long l0 = 0;
    bind_string_in(&b[0], id, &l0);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi xem schedule_plan");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "KE HOACH THOI KHOA BIEU (schedule_plan) - SV %s", id);
    print_stmt_table(stmt, title);
    mysql_stmt_close(stmt);
}

void pl_add_to_plan(MYSQL *db) {
    char id[32], cid[16], sec[16], sem[16], note[201];
    int year = 0;
    if (!input_student_id(id, sizeof(id))) return;
    if (!input_course_id(cid, sizeof(cid))) return;
    if (!input_sec_id(sec, sizeof(sec))) return;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;
    if (!input_line("Ghi chu (Enter de bo trong): ", note, sizeof(note))) return;

    const char *sql =
        "INSERT INTO schedule_plan (student_id, course_id, sec_id, semester, year, status, note) "
        "VALUES (?, ?, ?, ?, ?, 'PLANNED', NULLIF(?, ''))";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi INSERT schedule_plan"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[6];
    unsigned long l0 = 0, l1 = 0, l2 = 0, l3 = 0, l5 = 0;
    bind_string_in(&b[0], id, &l0);
    bind_string_in(&b[1], cid, &l1);
    bind_string_in(&b[2], sec, &l2);
    bind_string_in(&b[3], sem, &l3);
    bind_int_in(&b[4], &year);
    bind_string_in(&b[5], note, &l5);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Khong them duoc vao schedule_plan");
        puts("Goi y: Kiem tra ma SV/lop hoc phan ton tai, khong bi trung khoa chinh, va chua co trong takes.");
        mysql_stmt_close(stmt);
        return;
    }
    mysql_stmt_close(stmt);

    /* Doc lai status thuc te (co the Trigger da tu dong chuyen sang CONFLICT) */
    const char *sql_check =
        "SELECT status, COALESCE(note, '-') FROM schedule_plan "
        "WHERE student_id = ? AND course_id = ? AND sec_id = ? AND semester = ? AND year = ?";
    stmt = mysql_stmt_init(db);
    if (stmt && mysql_stmt_prepare(stmt, sql_check, (unsigned long)strlen(sql_check)) == 0) {
        MYSQL_BIND bc[5];
        unsigned long cl0 = 0, cl1 = 0, cl2 = 0, cl3 = 0;
        bind_string_in(&bc[0], id, &cl0);
        bind_string_in(&bc[1], cid, &cl1);
        bind_string_in(&bc[2], sec, &cl2);
        bind_string_in(&bc[3], sem, &cl3);
        bind_int_in(&bc[4], &year);
        if (mysql_stmt_bind_param(stmt, bc) == 0 && mysql_stmt_execute(stmt) == 0) {
            print_stmt_table(stmt, "DA THEM VAO KE HOACH (TRIGGER DA KIEM TRA TRUNG LICH)");
        }
        mysql_stmt_close(stmt);
    }
}

void pl_update_status_or_note(MYSQL *db) {
    char id[32], cid[16], sec[16], sem[16], status[16], note[201];
    int year = 0;
    if (!input_student_id(id, sizeof(id))) return;
    if (!input_course_id(cid, sizeof(cid))) return;
    if (!input_sec_id(sec, sizeof(sec))) return;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;
    if (!input_line("Trang thai moi (PLANNED/CANCELLED): ", status, sizeof(status))) return;

    if (strcmp(status, "PLANNED") != 0 && strcmp(status, "CANCELLED") != 0) {
        puts("[LOI] Chi chap nhan PLANNED hoac CANCELLED (CONFIRMED chi do Transaction thuc hien).");
        return;
    }
    if (!input_line("Ghi chu moi (Enter de bo trong): ", note, sizeof(note))) return;

    const char *sql =
        "UPDATE schedule_plan SET status = ?, note = NULLIF(?, '') "
        "WHERE student_id = ? AND course_id = ? AND sec_id = ? AND semester = ? AND year = ?";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi UPDATE schedule_plan"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[7];
    unsigned long l0 = 0, l1 = 0, l2 = 0, l3 = 0, l4 = 0, l5 = 0;
    bind_string_in(&b[0], status, &l0);
    bind_string_in(&b[1], note, &l1);
    bind_string_in(&b[2], id, &l2);
    bind_string_in(&b[3], cid, &l3);
    bind_string_in(&b[4], sec, &l4);
    bind_string_in(&b[5], sem, &l5);
    bind_int_in(&b[6], &year);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Loi cap nhat schedule_plan");
        mysql_stmt_close(stmt);
        return;
    }
    my_ulonglong aff = mysql_stmt_affected_rows(stmt);
    mysql_stmt_close(stmt);

    if (aff == 0) {
        puts("Khong tim thay muc ke hoach phu hop (hoac du lieu khong thay doi).");
    } else {
        printf("Da cap nhat %llu dong thanh cong (Trigger da ghi log neu doi trang thai).\n",
               (unsigned long long)aff);
    }
}

void pl_remove_from_plan(MYSQL *db) {
    char id[32], cid[16], sec[16], sem[16];
    int year = 0;
    if (!input_student_id(id, sizeof(id))) return;
    if (!input_course_id(cid, sizeof(cid))) return;
    if (!input_sec_id(sec, sizeof(sec))) return;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;

    const char *sql =
        "DELETE FROM schedule_plan "
        "WHERE student_id = ? AND course_id = ? AND sec_id = ? AND semester = ? AND year = ?";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi DELETE schedule_plan"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[5];
    unsigned long l0 = 0, l1 = 0, l2 = 0, l3 = 0;
    bind_string_in(&b[0], id, &l0);
    bind_string_in(&b[1], cid, &l1);
    bind_string_in(&b[2], sec, &l2);
    bind_string_in(&b[3], sem, &l3);
    bind_int_in(&b[4], &year);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Loi xoa khoi schedule_plan");
        mysql_stmt_close(stmt);
        return;
    }
    my_ulonglong aff = mysql_stmt_affected_rows(stmt);
    mysql_stmt_close(stmt);

    if (aff == 0) {
        puts("Khong tim thay muc ke hoach de xoa.");
    } else {
        printf("Da xoa %llu muc khoi schedule_plan (Trigger da ghi log REMOVE).\n",
               (unsigned long long)aff);
    }
}

/* Helper to fetch a single INT result from a prepared query */
static bool fetch_single_int(MYSQL *db, const char *sql, MYSQL_BIND *params, int *out_val) {
    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi truy van dem"); mysql_stmt_close(stmt); }
        return false;
    }
    if (mysql_stmt_bind_param(stmt, params) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi truy van dem");
        mysql_stmt_close(stmt);
        return false;
    }
    int val = 0;
    bool is_null = false, err = false;
    MYSQL_BIND r;
    memset(&r, 0, sizeof(r));
    r.buffer_type = MYSQL_TYPE_LONG;
    r.buffer = &val;
    r.is_null = &is_null;
    r.error = &err;
    if (mysql_stmt_bind_result(stmt, &r) != 0 || mysql_stmt_store_result(stmt) != 0) {
        stmt_print_error(stmt, "Bind ket qua dem");
        mysql_stmt_close(stmt);
        return false;
    }
    int rc = mysql_stmt_fetch(stmt);
    mysql_stmt_close(stmt);
    if (rc != 0 && rc != MYSQL_NO_DATA) return false;
    *out_val = (rc == MYSQL_NO_DATA || is_null) ? 0 : val;
    return true;
}

/* Multi-step TRANSACTION executed directly from C (Slide 08 + EE4253 requirement) */
void pl_confirm_transaction(MYSQL *db) {
    char id[32], sem[16];
    int year = 0;
    if (!input_student_id(id, sizeof(id))) return;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;

    puts("\n--- BAT DAU TRANSACTION XAC NHAN KE HOACH VAO TAKES ---");
    if (mysql_autocommit(db, 0) != 0) {
        db_print_error(db, "Khong tat duoc autocommit");
        return;
    }

    MYSQL_BIND b3[3];
    unsigned long l0 = 0, l1 = 0;
    bind_string_in(&b3[0], id, &l0);
    bind_string_in(&b3[1], sem, &l1);
    bind_int_in(&b3[2], &year);

    /* Buoc 1: Kiem tra & khoa cac dong PLANNED / CONFLICT trong ky */
    int planned_cnt = 0;
    const char *sql_lock =
        "SELECT COUNT(*) FROM schedule_plan "
        "WHERE student_id = ? AND semester = ? AND year = ? "
        "  AND status IN ('PLANNED', 'CONFLICT') FOR UPDATE";
    if (!fetch_single_int(db, sql_lock, b3, &planned_cnt)) {
        mysql_rollback(db);
        mysql_autocommit(db, 1);
        puts("[ROLLBACK] Loi o buoc 1 (doc & khoa schedule_plan).");
        return;
    }
    if (planned_cnt == 0) {
        mysql_rollback(db);
        mysql_autocommit(db, 1);
        puts("[ROLLBACK] Khong co muc PLANNED/CONFLICT nao trong ky nay de xac nhan.");
        return;
    }
    printf("Buoc 1/5 OK: Tim thay %d muc PLANNED/CONFLICT da duoc khoa (FOR UPDATE).\n", planned_cnt);

    /* Buoc 2: Kiem tra trung/chong khung gio */
    int conflict_cnt = 0;
    const char *sql_conf = "SELECT fn_count_student_conflicts(?, ?, ?)";
    if (!fetch_single_int(db, sql_conf, b3, &conflict_cnt)) {
        mysql_rollback(db);
        mysql_autocommit(db, 1);
        puts("[ROLLBACK] Loi o buoc 2 (kiem tra trung lich).");
        return;
    }
    if (conflict_cnt > 0) {
        mysql_rollback(db);
        mysql_autocommit(db, 1);
        printf("[ROLLBACK] Phat hien %d cap trung/chong lich trong ke hoach hoac takes! Giao dich bi huy.\n",
               conflict_cnt);
        return;
    }
    puts("Buoc 2/5 OK: Khong co trung/chong khung gio.");

    /* Buoc 3: Kiem tra hoc phan tien quyet truc tiep con thieu */
    int miss_prereq = 0;
    const char *sql_prereq =
        "SELECT COALESCE(SUM(fn_missing_prereq_count(sp.student_id, sp.course_id)), 0) "
        "FROM schedule_plan sp "
        "WHERE sp.student_id = ? AND sp.semester = ? AND sp.year = ? AND sp.status = 'PLANNED'";
    if (!fetch_single_int(db, sql_prereq, b3, &miss_prereq)) {
        mysql_rollback(db);
        mysql_autocommit(db, 1);
        puts("[ROLLBACK] Loi o buoc 3 (kiem tra hoc phan tien quyet).");
        return;
    }
    if (miss_prereq > 0) {
        mysql_rollback(db);
        mysql_autocommit(db, 1);
        printf("[ROLLBACK] Thieu %d hoc phan tien quyet truc tiep! Giao dich bi huy.\n", miss_prereq);
        return;
    }
    puts("Buoc 3/5 OK: Du dieu kien tien quyet truc tiep.");

    /* Buoc 4: INSERT INTO takes */
    const char *sql_ins =
        "INSERT INTO takes (ID, course_id, sec_id, semester, year, grade) "
        "SELECT sp.student_id, sp.course_id, sp.sec_id, sp.semester, sp.year, NULL "
        "FROM schedule_plan sp "
        "WHERE sp.student_id = ? AND sp.semester = ? AND sp.year = ? AND sp.status = 'PLANNED'";
    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql_ins, (unsigned long)strlen(sql_ins)) != 0 ||
        mysql_stmt_bind_param(stmt, b3) != 0 || mysql_stmt_execute(stmt) != 0) {
        if (stmt) { stmt_print_error(stmt, "Buoc 4 INSERT INTO takes"); mysql_stmt_close(stmt); }
        mysql_rollback(db);
        mysql_autocommit(db, 1);
        puts("[ROLLBACK] Khong the ghi vao bang takes. Moi thay doi da duoc hoan tac.");
        return;
    }
    my_ulonglong inserted = mysql_stmt_affected_rows(stmt);
    mysql_stmt_close(stmt);
    printf("Buoc 4/5 OK: Da chen %llu ban ghi vao takes.\n", (unsigned long long)inserted);

    /* Buoc 5: UPDATE schedule_plan -> CONFIRMED (trigger ghi log CONFIRM) */
    const char *sql_upd =
        "UPDATE schedule_plan SET status = 'CONFIRMED' "
        "WHERE student_id = ? AND semester = ? AND year = ? AND status = 'PLANNED'";
    stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql_upd, (unsigned long)strlen(sql_upd)) != 0 ||
        mysql_stmt_bind_param(stmt, b3) != 0 || mysql_stmt_execute(stmt) != 0) {
        if (stmt) { stmt_print_error(stmt, "Buoc 5 UPDATE schedule_plan"); mysql_stmt_close(stmt); }
        mysql_rollback(db);
        mysql_autocommit(db, 1);
        puts("[ROLLBACK] Khong cap nhat duoc trang thai schedule_plan. Moi thay doi da duoc hoan tac.");
        return;
    }
    my_ulonglong updated = mysql_stmt_affected_rows(stmt);
    mysql_stmt_close(stmt);
    printf("Buoc 5/5 OK: Da cap nhat %llu muc thanh CONFIRMED.\n", (unsigned long long)updated);

    if (mysql_commit(db) != 0) {
        db_print_error(db, "Loi COMMIT");
        mysql_rollback(db);
        mysql_autocommit(db, 1);
        return;
    }
    mysql_autocommit(db, 1);
    puts("[COMMIT THANH CONG] Toan bo giao dich da duoc luu nhat quan!");
}

void pl_compare_with_takes(MYSQL *db) {
    char id[32], sem[16];
    int year = 0;
    if (!input_student_id(id, sizeof(id))) return;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;

    const char *sql =
        "SELECT sp.course_id AS ma_mon, sp.sec_id AS lop, c.title AS ten_mon, "
        "       s.time_slot_id AS slot, sp.status AS trang_thai_plan, "
        "       CASE WHEN tk.ID IS NOT NULL THEN 'DA_CO_TRONG_TAKES' ELSE 'CHUA_DANG_KY' END AS doi_chieu_takes "
        "FROM schedule_plan sp "
        "JOIN section s ON s.course_id = sp.course_id AND s.sec_id = sp.sec_id "
        "               AND s.semester = sp.semester AND s.year = sp.year "
        "JOIN course c ON c.course_id = sp.course_id "
        "LEFT JOIN takes tk ON tk.ID = sp.student_id AND tk.course_id = sp.course_id "
        "                  AND tk.sec_id = sp.sec_id AND tk.semester = sp.semester AND tk.year = sp.year "
        "WHERE sp.student_id = ? AND sp.semester = ? AND sp.year = ? "
        "UNION "
        "SELECT tk.course_id, tk.sec_id, c.title, s.time_slot_id, "
        "       '(khong co trong plan)', 'CHI_CO_TRONG_TAKES' "
        "FROM takes tk "
        "JOIN section s ON s.course_id = tk.course_id AND s.sec_id = tk.sec_id "
        "               AND s.semester = tk.semester AND s.year = tk.year "
        "JOIN course c ON c.course_id = tk.course_id "
        "LEFT JOIN schedule_plan sp ON sp.student_id = tk.ID AND sp.course_id = tk.course_id "
        "                          AND sp.sec_id = tk.sec_id AND sp.semester = tk.semester AND sp.year = tk.year "
        "WHERE tk.ID = ? AND tk.semester = ? AND tk.year = ? AND sp.student_id IS NULL "
        "ORDER BY 1, 2";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi so sanh plan vs takes"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[6];
    unsigned long l0 = 0, l1 = 0, l3 = 0, l4 = 0;
    bind_string_in(&b[0], id, &l0);
    bind_string_in(&b[1], sem, &l1);
    bind_int_in(&b[2], &year);
    bind_string_in(&b[3], id, &l3);
    bind_string_in(&b[4], sem, &l4);
    bind_int_in(&b[5], &year);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi so sanh plan vs takes");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "SO SANH KE HOACH (PLAN) VOI TAKES - SV %s - %s %d", id, sem, year);
    print_stmt_table(stmt, title);
    mysql_stmt_close(stmt);
}

void pl_show_logs(MYSQL *db) {
    char id[32];
    if (!input_student_id(id, sizeof(id))) return;

    const char *sql =
        "SELECT log_id, course_id AS ma_mon, sec_id AS lop, semester AS hoc_ky, year AS nam, "
        "       action AS hanh_dong, COALESCE(detail, '-') AS chi_tiet, logged_at AS thoi_gian "
        "FROM schedule_plan_log "
        "WHERE student_id = ? "
        "ORDER BY log_id DESC LIMIT 30";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi xem log"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[1];
    unsigned long l0 = 0;
    bind_string_in(&b[0], id, &l0);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi xem log");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "NHAT KY THAO TAC (schedule_plan_log) - SV %s", id);
    print_stmt_table(stmt, title);
    mysql_stmt_close(stmt);
}

void pl_notes_menu(MYSQL *db) {
    char choice[16];
    for (;;) {
        puts("\n--- QUAN LY GHI CHU MON HOC (course_schedule_note) ---");
        puts("1. Xem ghi chu cua sinh vien");
        puts("2. Them ghi chu moi");
        puts("3. Sua noi dung ghi chu theo note_id");
        puts("4. Xoa ghi chu theo note_id");
        puts("0. Quay lai menu chinh");
        if (!input_line("Chon: ", choice, sizeof(choice))) return;
        if (strcmp(choice, "0") == 0) return;

        if (strcmp(choice, "1") == 0) {
            char id[32];
            if (!input_student_id(id, sizeof(id))) continue;
            const char *sql =
                "SELECT n.note_id, n.course_id AS ma_mon, c.title AS ten_mon, "
                "       n.note_text AS noi_dung, n.updated_at AS cap_nhat "
                "FROM course_schedule_note n "
                "JOIN course c ON c.course_id = n.course_id "
                "WHERE n.student_id = ? ORDER BY n.note_id DESC";
            MYSQL_STMT *st = mysql_stmt_init(db);
            if (!st || mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0) {
                if (st) { stmt_print_error(st, "Chuan bi xem ghi chu"); mysql_stmt_close(st); }
                continue;
            }
            MYSQL_BIND b[1]; unsigned long l0 = 0;
            bind_string_in(&b[0], id, &l0);
            if (mysql_stmt_bind_param(st, b) == 0 && mysql_stmt_execute(st) == 0)
                print_stmt_table(st, "DANH SACH GHI CHU");
            else
                stmt_print_error(st, "Thuc thi xem ghi chu");
            mysql_stmt_close(st);
        } else if (strcmp(choice, "2") == 0) {
            char id[32], cid[16], text[201];
            if (!input_student_id(id, sizeof(id))) continue;
            if (!input_course_id(cid, sizeof(cid))) continue;
            if (!input_line("Noi dung ghi chu (<=200 ky tu): ", text, sizeof(text)) || text[0] == '\0') {
                puts("[LOI] Noi dung khong duoc de trong.");
                continue;
            }
            const char *sql =
                "INSERT INTO course_schedule_note (student_id, course_id, note_text) VALUES (?, ?, ?)";
            MYSQL_STMT *st = mysql_stmt_init(db);
            if (!st || mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0) {
                if (st) { stmt_print_error(st, "Chuan bi them ghi chu"); mysql_stmt_close(st); }
                continue;
            }
            MYSQL_BIND b[3]; unsigned long l0 = 0, l1 = 0, l2 = 0;
            bind_string_in(&b[0], id, &l0);
            bind_string_in(&b[1], cid, &l1);
            bind_string_in(&b[2], text, &l2);
            if (mysql_stmt_bind_param(st, b) == 0 && mysql_stmt_execute(st) == 0)
                printf("Da them ghi chu thanh cong (note_id=%llu).\n",
                       (unsigned long long)mysql_stmt_insert_id(st));
            else
                stmt_print_error(st, "Khong them duoc ghi chu");
            mysql_stmt_close(st);
        } else if (strcmp(choice, "3") == 0) {
            int note_id = 0;
            char text[201];
            if (!input_int("Nhap note_id can sua: ", &note_id) || note_id <= 0) {
                puts("[LOI] note_id phai la so nguyen duong.");
                continue;
            }
            if (!input_line("Noi dung moi (<=200 ky tu): ", text, sizeof(text)) || text[0] == '\0') {
                puts("[LOI] Noi dung khong duoc de trong.");
                continue;
            }
            const char *sql = "UPDATE course_schedule_note SET note_text = ? WHERE note_id = ?";
            MYSQL_STMT *st = mysql_stmt_init(db);
            if (!st || mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0) {
                if (st) { stmt_print_error(st, "Chuan bi sua ghi chu"); mysql_stmt_close(st); }
                continue;
            }
            MYSQL_BIND b[2]; unsigned long l0 = 0;
            bind_string_in(&b[0], text, &l0);
            bind_int_in(&b[1], &note_id);
            if (mysql_stmt_bind_param(st, b) == 0 && mysql_stmt_execute(st) == 0)
                printf("So dong da cap nhat: %llu\n", (unsigned long long)mysql_stmt_affected_rows(st));
            else
                stmt_print_error(st, "Khong sua duoc ghi chu");
            mysql_stmt_close(st);
        } else if (strcmp(choice, "4") == 0) {
            int note_id = 0;
            if (!input_int("Nhap note_id can xoa: ", &note_id) || note_id <= 0) {
                puts("[LOI] note_id phai la so nguyen duong.");
                continue;
            }
            const char *sql = "DELETE FROM course_schedule_note WHERE note_id = ?";
            MYSQL_STMT *st = mysql_stmt_init(db);
            if (!st || mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0) {
                if (st) { stmt_print_error(st, "Chuan bi xoa ghi chu"); mysql_stmt_close(st); }
                continue;
            }
            MYSQL_BIND b[1];
            bind_int_in(&b[0], &note_id);
            if (mysql_stmt_bind_param(st, b) == 0 && mysql_stmt_execute(st) == 0)
                printf("So dong da xoa: %llu\n", (unsigned long long)mysql_stmt_affected_rows(st));
            else
                stmt_print_error(st, "Khong xoa duoc ghi chu");
            mysql_stmt_close(st);
        } else {
            puts("Lua chon khong hop le.");
        }
    }
}
