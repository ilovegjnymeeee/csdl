#ifndef CONFLICT_H
#define CONFLICT_H

#include <mysql.h>

/* Q04: Kiểm tra trùng lịch khi thêm 1 lớp mới (trả về số lớp trùng, -1 nếu lỗi hoặc lớp không tồn tại). */
int cf_check_new_section(MYSQL *db,
                         const char *student_id,
                         const char *course_id,
                         const char *sec_id,
                         const char *semester,
                         int year,
                         int verbose);

/* Q05: Liệt kê mọi cặp lớp trùng lịch trong kỳ (trả về số cặp trùng, -1 nếu lỗi). */
int cf_list_student_conflicts(MYSQL *db,
                              const char *student_id,
                              const char *semester,
                              int year,
                              int verbose);

/* Hàm giao diện console gọi từ menu main.c. */
void cf_menu_check_new(MYSQL *db);
void cf_menu_list_conflicts(MYSQL *db);

#endif
