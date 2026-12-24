#include "db.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Kết nối MySQL dựa trên file cấu hình (mặc định db.cnf).
 * Dùng MYSQL_READ_DEFAULT_FILE để không phải hard-code user/password trong code C.
 */
MYSQL *db_connect(const char *config_path) {
    /* Kiểm tra file cấu hình có tồn tại trước khi gọi MySQL */
    FILE *fp = fopen(config_path, "r");
    if (!fp) {
        fprintf(stderr, "Khong mo duoc file cau hinh '%s'.\n", config_path);
        return NULL;
    }
    fclose(fp);

    /* Khởi tạo đối tượng kết nối MYSQL */
    MYSQL *db = mysql_init(NULL);
    if (!db) {
        fprintf(stderr, "mysql_init() that bai.\n");
        return NULL;
    }

    /* Đọc thông tin [client] (host, port, user, password, database) từ db.cnf */
    if (mysql_options(db, MYSQL_READ_DEFAULT_FILE, config_path) != 0) {
        fprintf(stderr, "Loi doc file cau hinh (%u): %s\n", mysql_errno(db), mysql_error(db));
        mysql_close(db);
        return NULL;
    }

    /* Mở kết nối tới MySQL Server (để NULL vì đã đọc từ db.cnf) */
    if (mysql_real_connect(db, NULL, NULL, NULL, NULL, 0, NULL, 0) == NULL) {
        fprintf(stderr, "Ket noi MySQL that bai (%u): %s\n", mysql_errno(db), mysql_error(db));
        mysql_close(db);
        return NULL;
    }

    /* Bật utf8mb4 để hiển thị đúng tiếng Việt có dấu */
    if (mysql_set_character_set(db, "utf8mb4") != 0) {
        fprintf(stderr, "Khong dat duoc utf8mb4 (%u): %s\n", mysql_errno(db), mysql_error(db));
    }
    return db;
}

/* Đọc 1 dòng an toàn bằng fgets (tránh tràn bộ đệm như gets/scanf) và cắt \r\n ở cuối. */
int doc_dong(const char *prompt, char *buf, size_t sz) {
    if (prompt) {
        printf("%s", prompt);
        fflush(stdout);
    }
    if (!fgets(buf, (int)sz, stdin)) {
        return 0;
    }
    /* Nếu người dùng nhập dài hơn kích thước buffer thì xả phần thừa trên stdin */
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] != '\n') {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* xả phần dư trên dòng */
        }
    }
    buf[strcspn(buf, "\r\n")] = '\0';
    return 1;
}

/* Đọc 1 số nguyên an toàn: đọc dạng chuỗi rồi dùng strtol kiểm tra toàn bộ là chữ số. */
int doc_int(const char *prompt, int *out) {
    char buf[64];
    if (!doc_dong(prompt, buf, sizeof(buf))) {
        return 0;
    }
    char *end = NULL;
    long val = strtol(buf, &end, 10);
    if (buf[0] == '\0' || !end || *end != '\0') {
        return 0; /* chuỗi rỗng hoặc có ký tự lạ không phải số */
    }
    *out = (int)val;
    return 1;
}

/* Kiểm tra mã sinh viên: độ dài 1-5 và chỉ gồm chữ số. */
bool hop_le_id(const char *s) {
    size_t n = strlen(s);
    if (n == 0 || n > 5) {
        return false;
    }
    for (size_t i = 0; i < n; ++i) {
        if (!isdigit((unsigned char)s[i])) {
            return false;
        }
    }
    return true;
}

/* Kiểm tra học kỳ khớp đúng ràng buộc CHECK của bảng section và schedule_plan. */
bool hop_le_semester(const char *s) {
    return strcmp(s, "Fall") == 0 ||
           strcmp(s, "Winter") == 0 ||
           strcmp(s, "Spring") == 0 ||
           strcmp(s, "Summer") == 0;
}

/* Kiểm tra năm học khớp đúng ràng buộc CHECK (year > 1701 AND year < 2100). */
bool hop_le_year(int year) {
    return year > 1701 && year < 2100;
}

/* Kiểm tra mã môn / mã lớp: không rỗng và không vượt quá độ dài cột trong CSDL. */
bool hop_le_ma_ngan(const char *s, size_t max_len) {
    size_t n = strlen(s);
    return n > 0 && n <= max_len;
}
