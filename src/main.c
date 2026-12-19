/*
 * Bai tap lon Co so du lieu (EE4253) - De 08:
 *   He thong lap Thoi khoa bieu ca nhan & Canh bao trung lich
 *   CSDL: university_large (tu University_DB_Student_Kit_v1.2)
 *   API : MySQL 8.4 C API (libmysql) - Chuan C11
 *
 * Cach chay:
 *   Windows: .\build\tkb_cli.exe db.cnf
 *   Linux  : ./build/tkb_cli db.cnf
 */

#include "conflict.h"
#include "db.h"
#include "plan.h"
#include "prereq.h"
#include "reports.h"
#include "timetable.h"

#include <stdio.h>
#include <string.h>

static void print_menu(void) {
    puts("\n=================================================================");
    puts("  BTL CSDL (EE4253) - THOI KHOA BIEU & CANH BAO TRUNG LICH");
    puts("=================================================================");
    puts("[TRA CUU THOI KHOA BIEU]");
    puts("  1. Xem thong tin SV & danh sach da dang ky (takes)");
    puts("  2. Xem TKB hop nhat cua SV (takes + schedule_plan)");
    puts("  3. Xem LUOI TKB tuan cua SV (Thu 2 -> Thu 6)");
    puts("  4. Tim lop hoc phan mo theo hoc ky / nam / tu khoa");
    puts("  5. Xem lich giang day cua giang vien");
    puts("  6. Xem lich su dung phong hoc");
    puts("[PHAT HIEN TRUNG LICH]");
    puts("  7. Xem cac cap khung gio (time_slot_id) chong nhau (C vs H)");
    puts("  8. Kiem tra trung lich TKB ca nhan cua SV (takes + plan)");
    puts("  9. Kiem tra truoc 1 lop hoc phan co trung lich voi SV khong");
    puts(" 10. Phat hien trung lich PHONG HOC (toan CSDL)");
    puts(" 11. Phat hien trung lich GIANG VIEN (toan CSDL)");
    puts(" 12. Thong ke trung lich co san trong bang takes");
    puts("[KE HOACH TKB & TRANSACTION]");
    puts(" 13. Xem ke hoach TKB ca nhan (schedule_plan)");
    puts(" 14. Them lop hoc phan vao ke hoach (Trigger tu canh bao CONFLICT)");
    puts(" 15. Cap nhat trang thai / ghi chu mot muc ke hoach");
    puts(" 16. Xoa mot muc khoi ke hoach TKB");
    puts(" 17. XAC NHAN KE HOACH VAO takes (Transaction COMMIT/ROLLBACK)");
    puts(" 18. So sanh schedule_plan voi takes trong hoc ky");
    puts(" 19. Xem nhat ky thao tac (schedule_plan_log)");
    puts(" 20. Quan ly ghi chu mon hoc (CRUD course_schedule_note)");
    puts("[TIEN QUYET (RECURSIVE CTE) & BAO CAO]");
    puts(" 21. Xem hoc phan tien quyet truc tiep & gian tiep (chong cycle)");
    puts(" 22. Kiem tra dieu kien tien quyet cua SV voi 1 mon hoc");
    puts(" 23. Phat hien chu trinh (cycle) trong bang prereq");
    puts(" 24. Thong ke so lop / tin chi / gio hoc theo ngay cua SV");
    puts(" 25. Bao cao qua tai phong hoc (GROUP BY + LEFT JOIN)");
    puts(" 26. Ranking & Windowing: Top 3 lop dong SV nhat moi ky");
    puts(" 27. Audit cac section thieu dinh nghia trong time_slot");
    puts(" 28. Xem EXPLAIN kiem tra su dung index");
    puts("  0. Thoat");
    puts("=================================================================");
}

int main(int argc, char **argv) {
    const char *config_path = (argc >= 2) ? argv[1] : "db.cnf";
    MYSQL *db = db_connect(config_path);
    if (!db) {
        return 1;
    }
    printf("Da ket noi MySQL thanh cong (cau hinh: %s, client: %s).\n",
           config_path, mysql_get_client_info());

    char buf[32];
    for (;;) {
        print_menu();
        if (!input_line("Chon chuc nang (0-28): ", buf, sizeof(buf))) {
            break;
        }
        int opt = -1;
        if (sscanf(buf, "%d", &opt) != 1) {
            puts("[LOI] Vui long nhap so tu 0 den 28.");
            continue;
        }

        switch (opt) {
            case 0:  goto done;
            case 1:  tt_show_student_takes(db); break;
            case 2:  tt_show_student_timetable(db); break;
            case 3:  tt_show_weekly_grid(db); break;
            case 4:  tt_search_sections(db); break;
            case 5:  tt_show_instructor_timetable(db); break;
            case 6:  tt_show_room_timetable(db); break;
            case 7:  cf_show_slot_overlaps(db); break;
            case 8:  cf_check_student_conflicts(db); break;
            case 9:  cf_check_target_section(db); break;
            case 10: cf_check_room_conflicts(db); break;
            case 11: cf_check_instructor_conflicts(db); break;
            case 12: cf_show_takes_conflict_summary(db); break;
            case 13: pl_list_plan(db); break;
            case 14: pl_add_to_plan(db); break;
            case 15: pl_update_status_or_note(db); break;
            case 16: pl_remove_from_plan(db); break;
            case 17: pl_confirm_transaction(db); break;
            case 18: pl_compare_with_takes(db); break;
            case 19: pl_show_logs(db); break;
            case 20: pl_notes_menu(db); break;
            case 21: pr_show_course_prereqs(db); break;
            case 22: pr_show_student_prereq_check(db); break;
            case 23: pr_show_cycles(db); break;
            case 24: rp_student_stats_by_day(db); break;
            case 25: rp_room_overload(db); break;
            case 26: rp_top_sections_window(db); break;
            case 27: rp_missing_time_slots(db); break;
            case 28: rp_explain_indexes(db); break;
            default:
                puts("[LOI] Lua chon khong hop le (chi tu 0 den 28).");
                break;
        }
    }

done:
    db_close(db);
    puts("Da dong ket noi MySQL. Ket thuc chuong trinh.");
    return 0;
}
