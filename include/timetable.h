#ifndef TIMETABLE_H
#define TIMETABLE_H

#include <mysql.h>

/* Q01: Tìm lớp học phần mở theo học kỳ, năm và từ khóa (từ khóa rỗng = lấy tất cả). */
void tt_search_sections(MYSQL *db, const char *sem, int year, const char *keyword);

/* Q02: Xem thời khóa biểu cá nhân (takes + schedule_plan), xếp theo thứ và giờ. */
void tt_show_student_timetable(MYSQL *db, const char *sid, const char *sem, int year);

/* Q03: In lưới thời khóa biểu tuần, đánh dấu ô bị trùng và lớp thiếu khung giờ. */
void tt_show_weekly_grid(MYSQL *db, const char *sid, const char *sem, int year);

/* Hàm giao diện console gọi từ menu main.c. */
void tt_menu_search(MYSQL *db);
void tt_menu_timetable(MYSQL *db);
void tt_menu_weekly_grid(MYSQL *db);

#endif
