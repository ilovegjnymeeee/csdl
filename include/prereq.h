#ifndef PREREQ_H
#define PREREQ_H

#include <mysql.h>

void pr_show_course_prereqs(MYSQL *db);
void pr_show_student_prereq_check(MYSQL *db);
void pr_show_cycles(MYSQL *db);

#endif /* PREREQ_H */
