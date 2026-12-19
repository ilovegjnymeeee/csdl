#include "db.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

MYSQL *db_connect(const char *config_path) {
    if (!config_path || config_path[0] == '\0') {
        fprintf(stderr, "Duong dan file cau hinh khong hop le.\n");
        return NULL;
    }

    FILE *f = fopen(config_path, "r");
    if (!f) {
        fprintf(stderr, "Khong tim thay file cau hinh: %s\n", config_path);
        fprintf(stderr, "Hay sao chep db.cnf.example thanh db.cnf va cap nhat thong tin MySQL.\n");
        return NULL;
    }
    fclose(f);

    if (mysql_library_init(0, NULL, NULL) != 0) {
        fprintf(stderr, "Khong khoi tao duoc thu vien MySQL client.\n");
        return NULL;
    }

    MYSQL *db = mysql_init(NULL);
    if (!db) {
        fprintf(stderr, "Khong khoi tao duoc doi tuong ket noi MYSQL.\n");
        mysql_library_end();
        return NULL;
    }

    if (mysql_options(db, MYSQL_READ_DEFAULT_FILE, config_path) != 0) {
        db_print_error(db, "Loi doc file cau hinh db.cnf");
        mysql_close(db);
        mysql_library_end();
        return NULL;
    }

    if (mysql_real_connect(db, NULL, NULL, NULL, NULL, 0, NULL, 0) == NULL) {
        db_print_error(db, "Khong ket noi duoc toi MySQL Server");
        mysql_close(db);
        mysql_library_end();
        return NULL;
    }

    if (mysql_set_character_set(db, "utf8mb4") != 0) {
        db_print_error(db, "Canh bao khong dat duoc bo ma utf8mb4");
    }

    return db;
}

void db_close(MYSQL *db) {
    if (db) {
        mysql_close(db);
    }
    mysql_library_end();
}

void trim_spaces(char *s) {
    if (!s) return;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[--len] = '\0';
    }
    size_t start = 0;
    while (s[start] != '\0' && isspace((unsigned char)s[start])) {
        start++;
    }
    if (start > 0) {
        memmove(s, s + start, len - start + 1);
    }
}

bool input_line(const char *prompt, char *buf, size_t size) {
    if (prompt) {
        printf("%s", prompt);
        fflush(stdout);
    }
    if (!fgets(buf, (int)size, stdin)) {
        return false;
    }
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] != '\n' && !feof(stdin)) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {}
    }
    buf[strcspn(buf, "\r\n")] = '\0';
    trim_spaces(buf);
    return true;
}

bool is_valid_id5(const char *s) {
    size_t n = strlen(s);
    if (n == 0 || n > 5) return false;
    for (size_t i = 0; i < n; ++i) {
        if (!isdigit((unsigned char)s[i])) return false;
    }
    return true;
}

bool is_valid_code8(const char *s) {
    size_t n = strlen(s);
    if (n == 0 || n > 8) return false;
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (!isalnum(c) && c != '-' && c != '_') return false;
    }
    return true;
}

bool is_valid_semester(const char *s) {
    return strcmp(s, "Fall") == 0 ||
           strcmp(s, "Winter") == 0 ||
           strcmp(s, "Spring") == 0 ||
           strcmp(s, "Summer") == 0;
}

bool is_valid_year(int year) {
    return year > 1701 && year < 2100;
}

bool input_student_id(char *buf, size_t size) {
    if (!input_line("Nhap ma sinh vien (1-5 chu so, VD: 123): ", buf, size)) return false;
    if (!is_valid_id5(buf)) {
        puts("[LOI] Ma sinh vien khong hop le (chi gom 1-5 chu so).");
        return false;
    }
    return true;
}

bool input_instructor_id(char *buf, size_t size) {
    if (!input_line("Nhap ma giang vien (1-5 chu so, VD: 99052): ", buf, size)) return false;
    if (!is_valid_id5(buf)) {
        puts("[LOI] Ma giang vien khong hop le (chi gom 1-5 chu so).");
        return false;
    }
    return true;
}

bool input_course_id(char *buf, size_t size) {
    if (!input_line("Nhap ma mon hoc (VD: 105, 304, 242, 679): ", buf, size)) return false;
    if (!is_valid_code8(buf)) {
        puts("[LOI] Ma mon hoc khong hop le (1-8 ky tu chu/so/-/_).");
        return false;
    }
    return true;
}

bool input_sec_id(char *buf, size_t size) {
    if (!input_line("Nhap ma lop (sec_id, VD: 1): ", buf, size)) return false;
    if (!is_valid_code8(buf)) {
        puts("[LOI] Ma lop khong hop le (1-8 ky tu chu/so/-/_).");
        return false;
    }
    return true;
}

bool input_semester(char *buf, size_t size) {
    if (!input_line("Nhap hoc ky (Fall/Winter/Spring/Summer): ", buf, size)) return false;
    /* Chuan hoa chu cai dau viet hoa */
    if (buf[0] != '\0') {
        buf[0] = (char)toupper((unsigned char)buf[0]);
        for (size_t i = 1; buf[i] != '\0'; ++i) {
            buf[i] = (char)tolower((unsigned char)buf[i]);
        }
    }
    if (!is_valid_semester(buf)) {
        puts("[LOI] Hoc ky phai la mot trong: Fall, Winter, Spring, Summer.");
        return false;
    }
    return true;
}

bool input_int(const char *prompt, int *out_val) {
    char buf[64];
    if (!input_line(prompt, buf, sizeof(buf))) return false;
    if (buf[0] == '\0') {
        puts("[LOI] Gia tri khong duoc de trong.");
        return false;
    }
    char *endptr = NULL;
    long val = strtol(buf, &endptr, 10);
    if (*endptr != '\0') {
        puts("[LOI] Vui long nhap so nguyen hop le.");
        return false;
    }
    *out_val = (int)val;
    return true;
}

bool input_year(int *year_out) {
    int y = 0;
    if (!input_int("Nhap nam hoc (1702-2099, VD: 2009): ", &y)) return false;
    if (!is_valid_year(y)) {
        puts("[LOI] Nam hoc phai nam trong khoang 1702..2099.");
        return false;
    }
    *year_out = y;
    return true;
}

void db_print_error(MYSQL *db, const char *context) {
    fprintf(stderr, "[LOI SQL] %s (ma %u): %s\n",
            context ? context : "Loi",
            mysql_errno(db),
            mysql_error(db));
}

void stmt_print_error(MYSQL_STMT *stmt, const char *context) {
    fprintf(stderr, "[LOI STMT] %s (ma %u): %s\n",
            context ? context : "Loi",
            mysql_stmt_errno(stmt),
            mysql_stmt_error(stmt));
}

void bind_string_in(MYSQL_BIND *b, const char *val, unsigned long *len) {
    memset(b, 0, sizeof(*b));
    *len = (unsigned long)strlen(val);
    b->buffer_type = MYSQL_TYPE_STRING;
    b->buffer = (char *)val;
    b->buffer_length = *len;
    b->length = len;
}

void bind_int_in(MYSQL_BIND *b, int *val) {
    memset(b, 0, sizeof(*b));
    b->buffer_type = MYSQL_TYPE_LONG;
    b->buffer = (void *)val;
    b->is_unsigned = false;
}

static void print_separator(const unsigned int *widths, unsigned int ncols) {
    putchar('+');
    for (unsigned int i = 0; i < ncols; ++i) {
        for (unsigned int j = 0; j < widths[i] + 2; ++j) putchar('-');
        putchar('+');
    }
    putchar('\n');
}

void print_result_table(MYSQL_RES *res, const char *title) {
    if (!res) return;
    unsigned int ncols = mysql_num_fields(res);
    MYSQL_FIELD *fields = mysql_fetch_fields(res);
    my_ulonglong nrows = mysql_num_rows(res);

    if (title) {
        printf("\n=== %s ===\n", title);
    }
    if (nrows == 0) {
        puts("(Khong co ban ghi nao.)");
        return;
    }

    unsigned int *widths = calloc(ncols, sizeof(unsigned int));
    if (!widths) {
        puts("[LOI] Khong du bo nho de in bang.");
        return;
    }

    for (unsigned int i = 0; i < ncols; ++i) {
        size_t flen = fields[i].name ? strlen(fields[i].name) : 0;
        widths[i] = (unsigned int)(flen > 40 ? 40 : flen);
        if (widths[i] < 3) widths[i] = 3;
    }

    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res)) != NULL) {
        for (unsigned int i = 0; i < ncols; ++i) {
            const char *val = row[i] ? row[i] : "-";
            size_t len = strlen(val);
            if (len > 42) len = 42;
            if (len > widths[i]) widths[i] = (unsigned int)len;
        }
    }
    mysql_data_seek(res, 0);

    print_separator(widths, ncols);
    putchar('|');
    for (unsigned int i = 0; i < ncols; ++i) {
        printf(" %-*.*s |", (int)widths[i], (int)widths[i], fields[i].name);
    }
    putchar('\n');
    print_separator(widths, ncols);

    unsigned long long count = 0;
    while ((row = mysql_fetch_row(res)) != NULL) {
        putchar('|');
        for (unsigned int i = 0; i < ncols; ++i) {
            const char *val = row[i] ? row[i] : "-";
            printf(" %-*.*s |", (int)widths[i], (int)widths[i], val);
        }
        putchar('\n');
        ++count;
    }
    print_separator(widths, ncols);
    printf("Tong so ban ghi: %llu\n", count);

    free(widths);
}

void print_stmt_table(MYSQL_STMT *stmt, const char *title) {
    MYSQL_RES *meta = mysql_stmt_result_metadata(stmt);
    if (!meta) {
        puts("(Truy van khong tra ve tap ket qua.)");
        return;
    }

    unsigned int ncols = mysql_num_fields(meta);
    MYSQL_FIELD *fields = mysql_fetch_fields(meta);

    MYSQL_BIND *binds = calloc(ncols, sizeof(MYSQL_BIND));
    char **bufs = calloc(ncols, sizeof(char *));
    unsigned long *lens = calloc(ncols, sizeof(unsigned long));
    bool *is_nulls = calloc(ncols, sizeof(bool));
    bool *errors = calloc(ncols, sizeof(bool));
    unsigned int *widths = calloc(ncols, sizeof(unsigned int));

    if (!binds || !bufs || !lens || !is_nulls || !errors || !widths) {
        puts("[LOI] Khong du bo nho de doc ket qua.");
        goto cleanup;
    }

    const size_t COL_BUF_SIZE = 256;
    for (unsigned int i = 0; i < ncols; ++i) {
        bufs[i] = calloc(COL_BUF_SIZE, 1);
        if (!bufs[i]) goto cleanup;
        binds[i].buffer_type = MYSQL_TYPE_STRING;
        binds[i].buffer = bufs[i];
        binds[i].buffer_length = COL_BUF_SIZE;
        binds[i].length = &lens[i];
        binds[i].is_null = &is_nulls[i];
        binds[i].error = &errors[i];
        size_t flen = fields[i].name ? strlen(fields[i].name) : 0;
        widths[i] = (unsigned int)(flen > 40 ? 40 : flen);
        if (widths[i] < 3) widths[i] = 3;
    }

    if (mysql_stmt_bind_result(stmt, binds) != 0) {
        stmt_print_error(stmt, "Loi bind ket qua");
        goto cleanup;
    }

    if (mysql_stmt_store_result(stmt) != 0) {
        stmt_print_error(stmt, "Loi luu tap ket qua");
        goto cleanup;
    }

    if (title) {
        printf("\n=== %s ===\n", title);
    }

    my_ulonglong nrows = mysql_stmt_num_rows(stmt);
    if (nrows == 0) {
        puts("(Khong co ban ghi nao.)");
        goto cleanup;
    }

    /* Pass 1: compute column widths */
    for (my_ulonglong r = 0; r < nrows; ++r) {
        int rc = mysql_stmt_fetch(stmt);
        if (rc == MYSQL_NO_DATA) break;
        if (rc == 1) {
            stmt_print_error(stmt, "Loi doc dong du lieu");
            goto cleanup;
        }
        for (unsigned int i = 0; i < ncols; ++i) {
            bufs[i][COL_BUF_SIZE - 1] = '\0';
            const char *val = is_nulls[i] ? "-" : bufs[i];
            size_t len = strlen(val);
            if (len > 42) len = 42;
            if (len > widths[i]) widths[i] = (unsigned int)len;
        }
    }

    mysql_stmt_data_seek(stmt, 0);
    print_separator(widths, ncols);
    putchar('|');
    for (unsigned int i = 0; i < ncols; ++i) {
        printf(" %-*.*s |", (int)widths[i], (int)widths[i], fields[i].name);
    }
    putchar('\n');
    print_separator(widths, ncols);

    unsigned long long count = 0;
    for (my_ulonglong r = 0; r < nrows; ++r) {
        int rc = mysql_stmt_fetch(stmt);
        if (rc == MYSQL_NO_DATA) break;
        if (rc == 1) {
            stmt_print_error(stmt, "Loi doc dong du lieu");
            break;
        }
        putchar('|');
        for (unsigned int i = 0; i < ncols; ++i) {
            bufs[i][COL_BUF_SIZE - 1] = '\0';
            const char *val = is_nulls[i] ? "-" : bufs[i];
            printf(" %-*.*s |", (int)widths[i], (int)widths[i], val);
        }
        putchar('\n');
        ++count;
    }
    print_separator(widths, ncols);
    printf("Tong so ban ghi: %llu\n", count);

cleanup:
    if (bufs) {
        for (unsigned int i = 0; i < ncols; ++i) free(bufs[i]);
        free(bufs);
    }
    free(binds);
    free(lens);
    free(is_nulls);
    free(errors);
    free(widths);
    mysql_free_result(meta);
}
