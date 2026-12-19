#ifndef REPORTS_H
#define REPORTS_H

#include <mysql.h>

void rp_student_stats_by_day(MYSQL *db);
void rp_room_overload(MYSQL *db);
void rp_top_sections_window(MYSQL *db);
void rp_missing_time_slots(MYSQL *db);
void rp_explain_indexes(MYSQL *db);

#endif /* REPORTS_H */
