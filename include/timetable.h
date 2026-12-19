#ifndef TIMETABLE_H
#define TIMETABLE_H

#include <mysql.h>

void tt_show_student_takes(MYSQL *db);
void tt_show_student_timetable(MYSQL *db);
void tt_show_weekly_grid(MYSQL *db);
void tt_search_sections(MYSQL *db);
void tt_show_instructor_timetable(MYSQL *db);
void tt_show_room_timetable(MYSQL *db);

#endif /* TIMETABLE_H */
