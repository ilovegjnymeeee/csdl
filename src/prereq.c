#include "prereq.h"
#include "db.h"

#include <stdio.h>
#include <string.h>

void pr_show_course_prereqs(MYSQL *db) {
    char cid[16];
    if (!input_course_id(cid, sizeof(cid))) return;

    const char *sql =
        "SELECT vp.course_id AS ma_mon, vp.prereq_id AS ma_tien_quyet, "
        "       c.title AS ten_mon_tien_quyet, vp.min_depth AS bac, "
        "       vp.prereq_type AS loai, IF(vp.has_cycle = 1, 'CO_CYCLE', 'OK') AS ghi_chu "
        "FROM v_prereq_closure vp "
        "JOIN course c ON c.course_id = vp.prereq_id "
        "WHERE vp.course_id = ? "
        "ORDER BY vp.min_depth, vp.prereq_id";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi truy van tien quyet"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[1];
    unsigned long l0 = 0;
    bind_string_in(&b[0], cid, &l0);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi truy van tien quyet");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "TIEN QUYET TRUC TIEP & GIAN TIEP (RECURSIVE CTE) - MON %s", cid);
    print_stmt_table(stmt, title);
    mysql_stmt_close(stmt);
}

void pr_show_student_prereq_check(MYSQL *db) {
    char id[32], cid[16];
    if (!input_student_id(id, sizeof(id))) return;
    if (!input_course_id(cid, sizeof(cid))) return;

    const char *sql =
        "SELECT vp.prereq_id AS ma_tq, c.title AS ten_mon_tq, vp.prereq_type AS loai, "
        "       CASE WHEN EXISTS ( "
        "           SELECT 1 FROM takes tk "
        "           WHERE tk.ID = ? AND tk.course_id = vp.prereq_id "
        "             AND (tk.grade IS NULL OR TRIM(tk.grade) <> 'F') "
        "       ) THEN 'DA_DAT' ELSE 'CHUA_HOC' END AS trang_thai_sv "
        "FROM v_prereq_closure vp "
        "JOIN course c ON c.course_id = vp.prereq_id "
        "WHERE vp.course_id = ? "
        "ORDER BY vp.min_depth, vp.prereq_id";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi kiem tra tien quyet SV"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[2];
    unsigned long l0 = 0, l1 = 0;
    bind_string_in(&b[0], id, &l0);
    bind_string_in(&b[1], cid, &l1);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi kiem tra tien quyet SV");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "KIEM TRA DIEU KIEN TIEN QUYET - SV %s VOI MON %s", id, cid);
    print_stmt_table(stmt, title);
    mysql_stmt_close(stmt);
}

void pr_show_cycles(MYSQL *db) {
    const char *sql =
        "SELECT start_course AS mon_bat_dau, depth AS do_dai_chu_trinh, cycle_path AS duong_di "
        "FROM v_prereq_cycles ORDER BY depth, start_course";

    if (mysql_query(db, sql) != 0) {
        db_print_error(db, "Loi truy van v_prereq_cycles");
        return;
    }
    MYSQL_RES *res = mysql_store_result(db);
    if (!res) {
        db_print_error(db, "Loi doc ket qua v_prereq_cycles");
        return;
    }
    print_result_table(res, "PHAT HIEN CHU TRINH (CYCLE) TRONG BANG prereq");
    mysql_free_result(res);
}
