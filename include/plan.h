#ifndef PLAN_H
#define PLAN_H

#include <mysql.h>

void pl_list_plan(MYSQL *db);
void pl_add_to_plan(MYSQL *db);
void pl_update_status_or_note(MYSQL *db);
void pl_remove_from_plan(MYSQL *db);
void pl_confirm_transaction(MYSQL *db);
void pl_compare_with_takes(MYSQL *db);
void pl_show_logs(MYSQL *db);
void pl_notes_menu(MYSQL *db);

#endif /* PLAN_H */
