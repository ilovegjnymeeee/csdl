#include "conflict.h"
#include "db.h"
#include "plan.h"
#include "timetable.h"

#include <stdio.h>

/*
 * Chương trình CLI gọi các chức năng SQL từ Q01 đến Q08.
 * Cách chạy: .\build\tkb_cli.exe db.cnf (không truyền tham số sẽ mặc định dùng "db.cnf").
 */
int main(int argc, char *argv[]) {
    const char *config = (argc >= 2) ? argv[1] : "db.cnf";
    MYSQL *db = db_connect(config);
    if (!db) {
        return 1;
    }

    int chon = -1;
    for (;;) {
        puts("\n===== MENU TKB & TRUNG LICH (Q01 - Q08) =====");
        puts("1. [Q01] Tim lop hoc phan mo");
        puts("2. [Q02] Xem thoi khoa bieu ca nhan");
        puts("3. [Q03] Xem luoi thoi khoa bieu tuan");
        puts("4. [Q04] Kiem tra trung lich khi them 1 lop moi");
        puts("5. [Q05] Liet ke moi cap lop trung lich trong ky");
        puts("6. [Q06] Them lop vao ke hoach (INSERT)");
        puts("7. [Q06] Cap nhat trang thai / ghi chu (UPDATE)");
        puts("8. [Q06] Xoa lop khoi ke hoach (DELETE)");
        puts("9. [Q07] Doi chieu ke hoach voi takes + thong ke theo ngay");
        puts("10. [Q08] Xac nhan ke hoach vao takes (COMMIT/ROLLBACK)");
        puts("0. Thoat");

        if (!doc_int("Chon chuc nang: ", &chon)) {
            puts("Vui long nhap so hop le.");
            continue;
        }

        switch (chon) {
            case 1: tt_menu_search(db);         break;
            case 2: tt_menu_timetable(db);      break;
            case 3: tt_menu_weekly_grid(db);    break;
            case 4: cf_menu_check_new(db);      break;
            case 5: cf_menu_list_conflicts(db); break;
            case 6: pl_add(db);                 break;
            case 7: pl_update(db);              break;
            case 8: pl_remove(db);              break;
            case 9: pl_menu_compare_stats(db);  break;
            case 10: pl_menu_confirm(db);       break;
            case 0:
                mysql_close(db); /* đóng kết nối MySQL trước khi thoát */
                puts("Da thoat.");
                return 0;
            default:
                puts("Lua chon khong hop le.");
                break;
        }
    }
}
