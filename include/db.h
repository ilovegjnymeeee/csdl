#ifndef DB_H
#define DB_H

#include <stdbool.h>
#include <stddef.h>
#include <mysql.h>

/* Kết nối MySQL bằng file cấu hình db.cnf (không hard-code mật khẩu). */
MYSQL *db_connect(const char *config_path);

/* Đọc 1 dòng an toàn từ stdin bằng fgets và cắt ký tự xuống dòng. */
int doc_dong(const char *prompt, char *buf, size_t sz);

/* Đọc 1 số nguyên an toàn từ stdin. */
int doc_int(const char *prompt, int *out);

/* Kiểm tra hợp lệ đầu vào trước khi truy vấn SQL. */
bool hop_le_id(const char *s);
bool hop_le_semester(const char *s);
bool hop_le_year(int year);
bool hop_le_ma_ngan(const char *s, size_t max_len);

#endif
