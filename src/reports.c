#include "reports.h"
#include "db.h"

#include <stdio.h>
#include <string.h>

void rp_student_stats_by_day(MYSQL *db) {
    char id[32], sem[16];
    int year = 0;
    if (!input_student_id(id, sizeof(id))) return;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;

    const char *sql =
        "SELECT COALESCE(day, 'CHUA_CO_GIO') AS thu, "
        "       COUNT(DISTINCT CONCAT(course_id, '-', sec_id)) AS so_lop, "
        "       SUM(credits) AS tong_tin_chi, "
        "       ROUND(SUM(CASE WHEN end_total_min IS NOT NULL AND start_total_min IS NOT NULL "
        "                      THEN (end_total_min - start_total_min) ELSE 0 END) / 60.0, 2) AS tong_gio_hoc "
        "FROM v_student_timetable "
        "WHERE student_id = ? AND semester = ? AND year = ? "
        "GROUP BY COALESCE(day, 'CHUA_CO_GIO') "
        "ORDER BY FIELD(COALESCE(day, 'CHUA_CO_GIO'), 'M','T','W','R','F','S','U','CHUA_CO_GIO')";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi thong ke theo ngay"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[3];
    unsigned long l0 = 0, l1 = 0;
    bind_string_in(&b[0], id, &l0);
    bind_string_in(&b[1], sem, &l1);
    bind_int_in(&b[2], &year);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi thong ke theo ngay");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "THONG KE SO LOP/TIN CHI/GIO HOC THEO NGAY - SV %s - %s %d", id, sem, year);
    print_stmt_table(stmt, title);
    mysql_stmt_close(stmt);
}

void rp_room_overload(MYSQL *db) {
    const char *sql_sum =
        "SELECT capacity_status AS trang_thai, COUNT(*) AS so_lop_hp, "
        "       MIN(enrolled_count) AS si_so_min, MAX(enrolled_count) AS si_so_max, "
        "       ROUND(AVG(fill_pct), 1) AS tb_ty_le_lap_day_pct "
        "FROM v_section_enrollment "
        "GROUP BY capacity_status";

    if (mysql_query(db, sql_sum) != 0) {
        db_print_error(db, "Loi thong ke qua tai phong");
        return;
    }
    MYSQL_RES *res = mysql_store_result(db);
    if (res) {
        print_result_table(res, "TONG HOP SI SO VS SUC CHUA PHONG (GROUP BY)");
        mysql_free_result(res);
    }

    const char *sql_top =
        "SELECT course_id AS ma_mon, sec_id AS lop, semester AS hoc_ky, year AS nam, "
        "       CONCAT(building,' ',room_number) AS phong, capacity AS suc_chua, "
        "       enrolled_count AS si_so, fill_pct AS ty_le_pct, capacity_status AS trang_thai "
        "FROM v_section_enrollment "
        "ORDER BY fill_pct DESC LIMIT 15";

    if (mysql_query(db, sql_top) == 0) {
        res = mysql_store_result(db);
        if (res) {
            print_result_table(res, "TOP 15 LOP QUA TAI PHONG CAO NHAT");
            mysql_free_result(res);
        }
    }
}

void rp_top_sections_window(MYSQL *db) {
    int y_from = 2008, y_to = 2010;
    if (!input_int("Tu nam (VD: 2008): ", &y_from)) return;
    if (!input_int("Den nam (VD: 2010): ", &y_to)) return;
    if (!is_valid_year(y_from) || !is_valid_year(y_to) || y_from > y_to) {
        puts("[LOI] Khoang nam khong hop le.");
        return;
    }

    const char *sql =
        "WITH ranked AS ( "
        "  SELECT year, semester, course_id, sec_id, course_title, enrolled_count, capacity, "
        "         DENSE_RANK() OVER (PARTITION BY year, semester ORDER BY enrolled_count DESC) AS hang, "
        "         SUM(enrolled_count) OVER (PARTITION BY year, semester) AS tong_luot_dk_ky "
        "  FROM v_section_enrollment "
        "  WHERE year BETWEEN ? AND ? "
        ") "
        "SELECT year AS nam, semester AS hoc_ky, hang, course_id AS ma_mon, sec_id AS lop, "
        "       course_title AS ten_mon, enrolled_count AS si_so, tong_luot_dk_ky "
        "FROM ranked WHERE hang <= 3 "
        "ORDER BY year, semester, hang, course_id";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi bao cao Windowing"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[2];
    bind_int_in(&b[0], &y_from);
    bind_int_in(&b[1], &y_to);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi bao cao Windowing");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "RANKING & WINDOWING: TOP 3 LOP DONG SV NHAT MOI KY (%d-%d)", y_from, y_to);
    print_stmt_table(stmt, title);
    mysql_stmt_close(stmt);
}

void rp_missing_time_slots(MYSQL *db) {
    const char *sql_sum =
        "SELECT time_slot_status AS trang_thai_slot, "
        "       COUNT(DISTINCT CONCAT(course_id,'-',sec_id,'-',semester,'-',year)) AS so_section "
        "FROM v_section_timetable "
        "GROUP BY time_slot_status";

    if (mysql_query(db, sql_sum) != 0) {
        db_print_error(db, "Loi kiem tra thieu time_slot");
        return;
    }
    MYSQL_RES *res = mysql_store_result(db);
    if (res) {
        print_result_table(res, "AUDIT DU LIEU: SECTION THIEU DINH NGHIA TRONG time_slot");
        mysql_free_result(res);
    }

    const char *sql_det =
        "SELECT s.time_slot_id AS slot_thieu, COUNT(*) AS so_section "
        "FROM section s "
        "LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id "
        "WHERE ts.time_slot_id IS NULL "
        "GROUP BY s.time_slot_id "
        "ORDER BY s.time_slot_id";

    if (mysql_query(db, sql_det) == 0) {
        res = mysql_store_result(db);
        if (res) {
            print_result_table(res, "CAC MA time_slot_id CHUA CO TRONG BANG time_slot");
            mysql_free_result(res);
        }
    }
}

void rp_explain_indexes(MYSQL *db) {
    const char *q1 = "EXPLAIN SELECT * FROM takes WHERE ID = '123' AND year = 2009 AND semester = 'Fall'";
    if (mysql_query(db, q1) == 0) {
        MYSQL_RES *res = mysql_store_result(db);
        if (res) {
            print_result_table(res, "EXPLAIN TRUY VAN takes (idx_takes_id_sy)");
            mysql_free_result(res);
        }
    } else {
        db_print_error(db, "Loi EXPLAIN takes");
    }

    const char *q2 = "EXPLAIN SELECT * FROM section WHERE year = 2009 AND semester = 'Fall' AND time_slot_id = 'C'";
    if (mysql_query(db, q2) == 0) {
        MYSQL_RES *res = mysql_store_result(db);
        if (res) {
            print_result_table(res, "EXPLAIN TRUY VAN section (idx_section_sy_slot)");
            mysql_free_result(res);
        }
    } else {
        db_print_error(db, "Loi EXPLAIN section");
    }
}
