#ifndef PLAN_H
#define PLAN_H

#include <mysql.h>

/* Q06: CRUD bảng kế hoạch schedule_plan. */
void pl_add(MYSQL *db);
void pl_update(MYSQL *db);
void pl_remove(MYSQL *db);

/* Q07: đối chiếu kế hoạch với takes và thống kê tải học theo ngày. */
void pl_compare_with_takes(MYSQL *db, const char *sid, const char *sem, int year);
void pl_stats_by_day(MYSQL *db, const char *sid, const char *sem, int year);

/* Q08: xác nhận kế hoạch vào takes (trả về 1 nếu COMMIT, 0 nếu ROLLBACK). */
int pl_confirm_schedule(MYSQL *db, const char *sid, const char *sem, int year);

/* Hàm giao diện console gọi từ menu main.c. */
void pl_menu_compare_stats(MYSQL *db);
void pl_menu_confirm(MYSQL *db);

#endif