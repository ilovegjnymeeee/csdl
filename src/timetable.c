#include "timetable.h"
#include "db.h"

#include <stdio.h>
#include <string.h>

void tt_show_student_takes(MYSQL *db) {
    char id[32];
    if (!input_student_id(id, sizeof(id))) return;

    /* Hien thi thong tin sinh vien */
    const char *sql_stu =
        "SELECT ID, name, dept_name, tot_cred FROM student WHERE ID = ?";
    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql_stu, (unsigned long)strlen(sql_stu)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi truy van thong tin SV"); mysql_stmt_close(stmt); }
        return;
    }
    MYSQL_BIND b[1];
    unsigned long len0 = 0;
    bind_string_in(&b[0], id, &len0);
    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi truy van thong tin SV");
        mysql_stmt_close(stmt);
        return;
    }
    print_stmt_table(stmt, "THONG TIN SINH VIEN");
    mysql_stmt_close(stmt);

    /* Hien thi cac lan dang ky hoc phan (takes JOIN course) */
    const char *sql =
        "SELECT c.course_id AS ma_mon, c.title AS ten_mon, t.sec_id AS lop, "
        "       t.semester AS hoc_ky, t.year AS nam, "
        "       COALESCE(NULLIF(TRIM(t.grade), ''), '-') AS diem "
        "FROM takes t "
        "JOIN course c ON t.course_id = c.course_id "
        "WHERE t.ID = ? "
        "ORDER BY t.year, t.semester, c.course_id, t.sec_id";

    stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi truy van takes"); mysql_stmt_close(stmt); }
        return;
    }
    bind_string_in(&b[0], id, &len0);
    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi truy van takes");
        mysql_stmt_close(stmt);
        return;
    }
    print_stmt_table(stmt, "DANH SACH DANG KY HOC PHAN (TAKES)");
    mysql_stmt_close(stmt);
}

void tt_show_student_timetable(MYSQL *db) {
    char id[32], sem[16];
    int year = 0;
    if (!input_student_id(id, sizeof(id))) return;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;

    const char *sql =
        "SELECT source AS nguon, status_or_grade AS trang_thai, "
        "       course_id AS ma_mon, sec_id AS lop, course_title AS ten_mon, "
        "       credits AS tc, COALESCE(day, '-') AS thu, "
        "       time_range AS gio_hoc, time_slot_id AS slot, "
        "       CONCAT(COALESCE(building,'?'), ' ', COALESCE(room_number,'?')) AS phong, "
        "       COALESCE(instructor_name, '(chua gan)') AS giang_vien "
        "FROM v_student_timetable "
        "WHERE student_id = ? AND semester = ? AND year = ? "
        "ORDER BY FIELD(day, 'M','T','W','R','F','S','U'), "
        "         start_total_min IS NULL, start_total_min, course_id, sec_id";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi truy van TKB SV"); mysql_stmt_close(stmt); }
        return;
    }
    MYSQL_BIND b[3];
    unsigned long l0 = 0, l1 = 0;
    bind_string_in(&b[0], id, &l0);
    bind_string_in(&b[1], sem, &l1);
    bind_int_in(&b[2], &year);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi truy van TKB SV");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "TKB HOP NHAT (TAKES + PLAN) - SV %s - %s %d", id, sem, year);
    print_stmt_table(stmt, title);
    mysql_stmt_close(stmt);
}

static int day_to_idx(const char *d) {
    if (!d) return -1;
    if (strcmp(d, "M") == 0) return 0;
    if (strcmp(d, "T") == 0) return 1;
    if (strcmp(d, "W") == 0) return 2;
    if (strcmp(d, "R") == 0) return 3;
    if (strcmp(d, "F") == 0) return 4;
    return -1;
}

void tt_show_weekly_grid(MYSQL *db) {
    char id[32], sem[16];
    int year = 0;
    if (!input_student_id(id, sizeof(id))) return;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;

    const char *sql =
        "SELECT source, status_or_grade, course_id, sec_id, "
        "       COALESCE(day, '-') AS d, time_range, time_slot_id, "
        "       COALESCE(start_hr, -1) AS sh, COALESCE(end_hr, -1) AS eh "
        "FROM v_student_timetable "
        "WHERE student_id = ? AND semester = ? AND year = ? "
        "ORDER BY start_total_min, course_id";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi luoi TKB"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND bp[3];
    unsigned long l0 = 0, l1 = 0;
    bind_string_in(&bp[0], id, &l0);
    bind_string_in(&bp[1], sem, &l1);
    bind_int_in(&bp[2], &year);

    if (mysql_stmt_bind_param(stmt, bp) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi luoi TKB");
        mysql_stmt_close(stmt);
        return;
    }

    /* 10 hourly buckets from 08:00 to 17:59 across M,T,W,R,F */
    char grid[10][5][64];
    memset(grid, 0, sizeof(grid));
    char unscheduled[256] = "";

    char src[16], stat[16], cid[16], sid[16], day[8], tr[32], slot[8];
    int sh = -1, eh = -1;
    unsigned long blen[7];
    bool bnull[9], berr[9];
    MYSQL_BIND br[9];
    memset(br, 0, sizeof(br));

    br[0].buffer_type = MYSQL_TYPE_STRING; br[0].buffer = src;  br[0].buffer_length = sizeof(src);  br[0].length = &blen[0]; br[0].is_null = &bnull[0]; br[0].error = &berr[0];
    br[1].buffer_type = MYSQL_TYPE_STRING; br[1].buffer = stat; br[1].buffer_length = sizeof(stat); br[1].length = &blen[1]; br[1].is_null = &bnull[1]; br[1].error = &berr[1];
    br[2].buffer_type = MYSQL_TYPE_STRING; br[2].buffer = cid;  br[2].buffer_length = sizeof(cid);  br[2].length = &blen[2]; br[2].is_null = &bnull[2]; br[2].error = &berr[2];
    br[3].buffer_type = MYSQL_TYPE_STRING; br[3].buffer = sid;  br[3].buffer_length = sizeof(sid);  br[3].length = &blen[3]; br[3].is_null = &bnull[3]; br[3].error = &berr[3];
    br[4].buffer_type = MYSQL_TYPE_STRING; br[4].buffer = day;  br[4].buffer_length = sizeof(day);  br[4].length = &blen[4]; br[4].is_null = &bnull[4]; br[4].error = &berr[4];
    br[5].buffer_type = MYSQL_TYPE_STRING; br[5].buffer = tr;   br[5].buffer_length = sizeof(tr);   br[5].length = &blen[5]; br[5].is_null = &bnull[5]; br[5].error = &berr[5];
    br[6].buffer_type = MYSQL_TYPE_STRING; br[6].buffer = slot; br[6].buffer_length = sizeof(slot); br[6].length = &blen[6]; br[6].is_null = &bnull[6]; br[6].error = &berr[6];
    br[7].buffer_type = MYSQL_TYPE_LONG;   br[7].buffer = &sh;  br[7].is_null = &bnull[7]; br[7].error = &berr[7];
    br[8].buffer_type = MYSQL_TYPE_LONG;   br[8].buffer = &eh;  br[8].is_null = &bnull[8]; br[8].error = &berr[8];

    if (mysql_stmt_bind_result(stmt, br) != 0 || mysql_stmt_store_result(stmt) != 0) {
        stmt_print_error(stmt, "Doc luoi TKB");
        mysql_stmt_close(stmt);
        return;
    }

    int rows = 0;
    int fetch_rc;
    while ((fetch_rc = mysql_stmt_fetch(stmt)) == 0 || fetch_rc == MYSQL_DATA_TRUNCATED) {
        src[sizeof(src) - 1] = '\0';
        stat[sizeof(stat) - 1] = '\0';
        cid[sizeof(cid) - 1] = '\0';
        sid[sizeof(sid) - 1] = '\0';
        day[sizeof(day) - 1] = '\0';
        tr[sizeof(tr) - 1] = '\0';
        slot[sizeof(slot) - 1] = '\0';
        rows++;
        int di = day_to_idx(day);
        if (di < 0 || sh < 8 || sh > 17) {
            char tmp[64];
            snprintf(tmp, sizeof(tmp), "%s-%s(slot %s) ", cid, sid, bnull[6] ? "?" : slot);
            if (strlen(unscheduled) + strlen(tmp) < sizeof(unscheduled) - 1) {
                strcat(unscheduled, tmp);
            }
            continue;
        }
        int start_h = sh;
        int end_h = (eh > sh) ? eh : sh;
        if (end_h > 17) end_h = 17;
        for (int h = start_h; h <= end_h; ++h) {
            int bi = h - 8;
            char tag[64];
            char mark = (strcmp(stat, "CONFLICT") == 0) ? '!' : ((strcmp(src, "TAKES") == 0) ? 'T' : 'P');
            snprintf(tag, sizeof(tag), "%c:%s-%s(%s)", mark, cid, sid, bnull[6] ? "?" : slot);
            if (grid[bi][di][0] == '\0') {
                snprintf(grid[bi][di], sizeof(grid[bi][di]), "%s", tag);
            } else {
                size_t cur = strlen(grid[bi][di]);
                if (cur + strlen(tag) + 2 < sizeof(grid[bi][di])) {
                    strcat(grid[bi][di], "!");
                    strcat(grid[bi][di], tag);
                } else {
                    snprintf(grid[bi][di], sizeof(grid[bi][di]), "[TRUNG!]");
                }
            }
        }
    }
    mysql_stmt_close(stmt);

    printf("\n=== LUOI THOI KHOA BIEU TUAN - SV %s - %s %d ===\n", id, sem, year);
    if (rows == 0) {
        puts("(Khong co lop hoc phan nao trong hoc ky nay.)");
        return;
    }
    puts("Ky hieu: T=TAKES (chinh thuc), P=PLAN (du kien), !=CONFLICT/TRUNG GIO");
    puts("+-------+------------------+------------------+------------------+------------------+------------------+");
    puts("| Gio   | Thu 2 (M)        | Thu 3 (T)        | Thu 4 (W)        | Thu 5 (R)        | Thu 6 (F)        |");
    puts("+-------+------------------+------------------+------------------+------------------+------------------+");
    for (int bi = 0; bi < 10; ++bi) {
        printf("| %02d:00 |", bi + 8);
        for (int di = 0; di < 5; ++di) {
            printf(" %-16.16s |", grid[bi][di][0] ? grid[bi][di] : "");
        }
        putchar('\n');
    }
    puts("+-------+------------------+------------------+------------------+------------------+------------------+");
    if (unscheduled[0] != '\0') {
        printf("Cac lop chua dinh nghia khung gio trong time_slot: %s\n", unscheduled);
    }
}

void tt_search_sections(MYSQL *db) {
    char sem[16], keyword[64];
    int year = 0;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;
    if (!input_line("Tu khoa ma mon / ten mon / khoa (Enter de lay tat ca): ", keyword, sizeof(keyword))) return;

    char pattern[80];
    snprintf(pattern, sizeof(pattern), "%%%s%%", keyword);

    const char *sql =
        "SELECT vt.course_id AS ma_mon, vt.sec_id AS lop, vt.course_title AS ten_mon, "
        "       vt.dept_name AS khoa, vt.credits AS tc, vt.time_slot_id AS slot, "
        "       GROUP_CONCAT(DISTINCT CONCAT(COALESCE(vt.day,'?'),' ',vt.time_range) ORDER BY vt.day SEPARATOR '; ') AS lich_hoc, "
        "       CONCAT(COALESCE(vt.building,'?'),' ',COALESCE(vt.room_number,'?')) AS phong, "
        "       COALESCE(vt.instructor_name, '(chua gan)') AS giang_vien "
        "FROM v_section_timetable vt "
        "WHERE vt.semester = ? AND vt.year = ? "
        "  AND (vt.course_id LIKE ? OR vt.course_title LIKE ? OR vt.dept_name LIKE ?) "
        "GROUP BY vt.course_id, vt.sec_id, vt.course_title, vt.dept_name, vt.credits, "
        "         vt.time_slot_id, vt.building, vt.room_number, vt.instructor_name "
        "ORDER BY vt.course_id, vt.sec_id";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi tim lop mo"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[5];
    unsigned long l0 = 0, l2 = 0, l3 = 0, l4 = 0;
    bind_string_in(&b[0], sem, &l0);
    bind_int_in(&b[1], &year);
    bind_string_in(&b[2], pattern, &l2);
    bind_string_in(&b[3], pattern, &l3);
    bind_string_in(&b[4], pattern, &l4);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi tim lop mo");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "DANH SACH LOP HOC PHAN MO - %s %d", sem, year);
    print_stmt_table(stmt, title);
    mysql_stmt_close(stmt);
}

void tt_show_instructor_timetable(MYSQL *db) {
    char id[32], sem[16];
    int year = 0;
    if (!input_instructor_id(id, sizeof(id))) return;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;

    const char *sql =
        "SELECT vt.instructor_id AS ma_gv, vt.instructor_name AS giang_vien, "
        "       vt.course_id AS ma_mon, vt.sec_id AS lop, vt.course_title AS ten_mon, "
        "       COALESCE(vt.day, '-') AS thu, vt.time_range AS gio_hoc, "
        "       vt.time_slot_id AS slot, "
        "       CONCAT(COALESCE(vt.building,'?'),' ',COALESCE(vt.room_number,'?')) AS phong "
        "FROM v_section_timetable vt "
        "WHERE vt.instructor_id = ? AND vt.semester = ? AND vt.year = ? "
        "ORDER BY FIELD(vt.day,'M','T','W','R','F','S','U'), vt.start_total_min, vt.course_id";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi TKB giang vien"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[3];
    unsigned long l0 = 0, l1 = 0;
    bind_string_in(&b[0], id, &l0);
    bind_string_in(&b[1], sem, &l1);
    bind_int_in(&b[2], &year);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi TKB giang vien");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "LICH GIANG DAY - GV %s - %s %d", id, sem, year);
    print_stmt_table(stmt, title);
    mysql_stmt_close(stmt);
}

void tt_show_room_timetable(MYSQL *db) {
    char building[32], room[16], sem[16];
    int year = 0;
    if (!input_line("Nhap toa nha (building, VD: Taylor, Lamberton, Fairchild): ", building, sizeof(building))) return;
    if (!input_line("Nhap so phong (room_number, VD: 183, 143, 145): ", room, sizeof(room))) return;
    if (!input_semester(sem, sizeof(sem))) return;
    if (!input_year(&year)) return;

    const char *sql =
        "SELECT vt.building AS toa_nha, vt.room_number AS phong, vt.room_capacity AS suc_chua, "
        "       vt.course_id AS ma_mon, vt.sec_id AS lop, vt.course_title AS ten_mon, "
        "       COALESCE(vt.day, '-') AS thu, vt.time_range AS gio_hoc, "
        "       vt.time_slot_id AS slot, COALESCE(vt.instructor_name, '(chua gan)') AS giang_vien "
        "FROM v_section_timetable vt "
        "WHERE vt.building = ? AND vt.room_number = ? AND vt.semester = ? AND vt.year = ? "
        "ORDER BY FIELD(vt.day,'M','T','W','R','F','S','U'), vt.start_total_min, vt.course_id";

    MYSQL_STMT *stmt = mysql_stmt_init(db);
    if (!stmt || mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
        if (stmt) { stmt_print_error(stmt, "Chuan bi lich phong hoc"); mysql_stmt_close(stmt); }
        return;
    }

    MYSQL_BIND b[4];
    unsigned long l0 = 0, l1 = 0, l2 = 0;
    bind_string_in(&b[0], building, &l0);
    bind_string_in(&b[1], room, &l1);
    bind_string_in(&b[2], sem, &l2);
    bind_int_in(&b[3], &year);

    if (mysql_stmt_bind_param(stmt, b) != 0 || mysql_stmt_execute(stmt) != 0) {
        stmt_print_error(stmt, "Thuc thi lich phong hoc");
        mysql_stmt_close(stmt);
        return;
    }

    char title[128];
    snprintf(title, sizeof(title), "LICH SU DUNG PHONG %s %s - %s %d", building, room, sem, year);
    print_stmt_table(stmt, title);
    mysql_stmt_close(stmt);
}
