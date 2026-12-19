#ifndef DB_H
#define DB_H

#include <mysql.h>
#include <stdbool.h>
#include <stddef.h>

/* Connect to MySQL using option file (default: db.cnf). Never hard-code passwords. */
MYSQL *db_connect(const char *config_path);
void db_close(MYSQL *db);

/* Safe console input helpers */
bool input_line(const char *prompt, char *buf, size_t size);
bool input_student_id(char *buf, size_t size);
bool input_instructor_id(char *buf, size_t size);
bool input_course_id(char *buf, size_t size);
bool input_sec_id(char *buf, size_t size);
bool input_semester(char *buf, size_t size);
bool input_year(int *year_out);
bool input_int(const char *prompt, int *out_val);

/* Validators aligned with university_large core schema */
bool is_valid_id5(const char *s);
bool is_valid_code8(const char *s);
bool is_valid_semester(const char *s);
bool is_valid_year(int year);
void trim_spaces(char *s);

/* Error & prepared-statement helpers */
void db_print_error(MYSQL *db, const char *context);
void stmt_print_error(MYSQL_STMT *stmt, const char *context);
void bind_string_in(MYSQL_BIND *b, const char *val, unsigned long *len);
void bind_int_in(MYSQL_BIND *b, int *val);
void print_result_table(MYSQL_RES *res, const char *title);
void print_stmt_table(MYSQL_STMT *stmt, const char *title);

#endif /* DB_H */
