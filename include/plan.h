#ifndef PLAN_H
#define PLAN_H

#include <mysql.h>

/* Q06: CRUD bảng kế hoạch schedule_plan. */
void pl_add(MYSQL *db);
void pl_update(MYSQL *db);
void pl_remove(MYSQL *db);

#endif
