#include "conflict.h"
#include "db.h"
#include "plan.h"

#include <stdio.h>

/*
 * Chương trình CLI gọi các chức năng SQL Q04, Q05, Q06.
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
        puts("\n===== MENU TKB & TRUNG LICH (Q04 - Q06) =====");
        puts("4. [Q04] Kiem tra trung lich khi them 1 lop moi");
        puts("5. [Q05] Liet ke moi cap lop trung lich trong ky");
        puts("6. [Q06] Them lop vao ke hoach (INSERT)");
        puts("7. [Q06] Cap nhat trang thai / ghi chu (UPDATE)");
        puts("8. [Q06] Xoa lop khoi ke hoach (DELETE)");
        puts("0. Thoat");

        if (!doc_int("Chon chuc nang: ", &chon)) {
            puts("Vui long nhap so hop le.");
            continue;
        }

        switch (chon) {
            case 4: cf_menu_check_new(db);      break;
            case 5: cf_menu_list_conflicts(db); break;
            case 6: pl_add(db);                 break;
            case 7: pl_update(db);              break;
            case 8: pl_remove(db);              break;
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
