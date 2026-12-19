#include "conflict.h"
#include "db.h"

#include <stdio.h>
#include <string.h>

void cf_show_slot_overlaps(MYSQL *db) {
    const char *sql =
        "SELECT slot_1, slot_2, day AS thu, range_1 AS khung_gio_1, range_2 AS khung_gio_2 "
        "FROM v_time_slot_overlap ORDER BY day, slot_1, slot_2";

    if (mysql_query(db, sql) != 0) {
        db_print_error(db, "Loi truy van v_time_slot_overlap");
        return;
    }
    MYSQL_RES *res = mysql_store_result(db);
    if (!res) {
        db_print_error(db, "Loi doc ket qua v_time_slot_overlap");
        return;
    }
    print_result_table(res, "CAC CAP KHUNG GIO (time_slot_id) BI CHONG NHAU");
    mysql_free_result(res);
}

void cf_check_student_conflicts(MYSQL *db) {
    char id[32], sem[16];
    int year = 0;
    if (!input_student_id(id, sizeof(id))) return;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;

    const char *sql =
        "WITH stu_secs AS ( "
        "  SELECT tk.course_id, tk.sec_id, s.time_slot_id, 'TAKES' AS src "
        "  FROM takes tk "
        "  JOIN section s ON s.course_id = tk.course_id AND s.sec_id = tk.sec_id "
        "                  AND s.semester = tk.semester AND s.year = tk.year "
        "  WHERE tk.ID = ? AND tk.semester = ? AND tk.year = ? "
        "  UNION ALL "
        "  SELECT sp.course_id, sp.sec_id, s.time_slot_id, CONCAT('PLAN(', sp.status, ')') AS src "
        "  FROM schedule_plan sp "
        "  JOIN section s ON s.course_id = sp.course_id AND s.sec_id = sp.sec_id "
        "                  AND s.semester = sp.semester AND s.year = sp.year "
        "  WHERE sp.student_id = ? AND sp.semester = ? AND sp.year = ? "
        "    AND sp.status IN ('PLANNED', 'CONFLICT') "
        ") "
        "SELECT a.src AS nguon_1, a.course_id AS mon_1, a.sec_id AS lop_1, a.time_slot_id AS slot_1, "
        "       b.src AS nguon_2, b.course_id AS mon_2, b.sec_id AS lop_2, b.time_slot_id AS slot_2, "
        "       CASE WHEN a.time_slot_id = b.time_slot_id THEN 'SAME_SLOT' ELSE 'TIME_OVERLAP' END AS loai_trung "
        "FROM stu_secs a "
        "JOIN stu_secs b ON (a.course_id < b.course_id OR (a.course_id = b.course_id AND a.sec_id < b.sec_id)) "
        "WHERE fn_slots_overlap(a.time_slot_id, b.time_slot_id) = 1 "
        "ORDER BY loai_trung, a.course_id, b.course_id";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi kiem tra trung lich SV"); mysql_stmt_close(stmt); }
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
        stmt_print_error(stmt, "Thuc thi kiem tra trung lich SV");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "CANH BAO TRUNG LICH - SV %s - %s %d", id, sem, year);
    print_stmt_table(stmt, title);
    mysql_stmt_close(stmt);
}

void cf_check_target_section(MYSQL *db) {
    char id[32], cid[16], sec[16], sem[16];
    int year = 0;
    if (!input_student_id(id, sizeof(id))) return;
    if (!input_course_id(cid, sizeof(cid))) return;
    if (!input_sec_id(sec, sizeof(sec))) return;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;

    const char *sql = "CALL sp_check_section_conflict(?, ?, ?, ?, ?)";
    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi sp_check_section_conflict"); mysql_stmt_close(stmt); }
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
        stmt_print_error(stmt, "Thuc thi sp_check_section_conflict");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "KIEM TRA XUNG DOT NEU SV %s CHON %s-%s (%s %d)", id, cid, sec, sem, year);
    print_stmt_table(stmt, title);
    while (mysql_stmt_next_result(stmt) == 0) {}
    mysql_stmt_close(stmt);
}

void cf_check_room_conflicts(MYSQL *db) {
    const char *sql =
        "SELECT semester AS hoc_ky, year AS nam, building AS toa_nha, room_number AS phong, "
        "       course_1, sec_1, slot_1, course_2, sec_2, slot_2, conflict_type AS loai_trung "
        "FROM v_room_conflicts ORDER BY year, semester, building, room_number";

    if (mysql_query(db, sql) != 0) {
        db_print_error(db, "Loi truy van v_room_conflicts");
        return;
    }
    MYSQL_RES *res = mysql_store_result(db);
    if (!res) {
        db_print_error(db, "Loi doc ket qua v_room_conflicts");
        return;
    }
    print_result_table(res, "PHAT HIEN TRUNG LICH PHONG HOC (TOAN CSDL)");
    mysql_free_result(res);
}

void cf_check_instructor_conflicts(MYSQL *db) {
    const char *sql =
        "SELECT instructor_id AS ma_gv, instructor_name AS giang_vien, "
        "       semester AS hoc_ky, year AS nam, "
        "       course_1, sec_1, slot_1, room_1, "
        "       course_2, sec_2, slot_2, room_2, conflict_type AS loai_trung "
        "FROM v_instructor_conflicts ORDER BY year, semester, instructor_id";

    if (mysql_query(db, sql) != 0) {
        db_print_error(db, "Loi truy van v_instructor_conflicts");
        return;
    }
    MYSQL_RES *res = mysql_store_result(db);
    if (!res) {
        db_print_error(db, "Loi doc ket qua v_instructor_conflicts");
        return;
    }
    print_result_table(res, "PHAT HIEN TRUNG LICH GIANG DAY (GIANG VIEN)");
    mysql_free_result(res);
}

void cf_show_takes_conflict_summary(MYSQL *db) {
    const char *sql_sum =
        "SELECT conflict_type AS loai_trung, COUNT(*) AS so_cap_trung, "
        "       COUNT(DISTINCT student_id) AS so_sv_bi_anh_huong "
        "FROM v_student_takes_conflicts "
        "GROUP BY conflict_type";

    if (mysql_query(db, sql_sum) != 0) {
        db_print_error(db, "Loi thong ke v_student_takes_conflicts");
        return;
    }
    MYSQL_RES *res = mysql_store_result(db);
    if (res) {
        print_result_table(res, "THONG KE TRUNG LICH CO SAN TRONG BANG TAKES");
        mysql_free_result(res);
    }

    const char *sql_sample =
        "SELECT student_id AS ma_sv, student_name AS ten_sv, semester AS hoc_ky, year AS nam, "
        "       course_1, sec_1, slot_1, course_2, sec_2, slot_2, conflict_type AS loai_trung "
        "FROM v_student_takes_conflicts "
        "ORDER BY conflict_type DESC, year DESC, semester, student_id "
        "LIMIT 15";

    if (mysql_query(db, sql_sample) == 0) {
        res = mysql_store_result(db);
        if (res) {
            print_result_table(res, "15 MAU TRUNG LICH DIEN HINH TRONG TAKES (BAO GOM C-H)");
            mysql_free_result(res);
        }
    }
}
