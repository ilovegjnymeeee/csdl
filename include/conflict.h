#ifndef CONFLICT_H
#define CONFLICT_H

#include <mysql.h>

void cf_show_slot_overlaps(MYSQL *db);
void cf_check_student_conflicts(MYSQL *db);
void cf_check_target_section(MYSQL *db);
void cf_check_room_conflicts(MYSQL *db);
void cf_check_instructor_conflicts(MYSQL *db);
void cf_show_takes_conflict_summary(MYSQL *db);

#endif /* CONFLICT_H */
