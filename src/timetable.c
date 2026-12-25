#include "timetable.h"
#include "db.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* Một dòng kết quả: 1 buổi học của 1 lớp (dùng chung cho Q01, Q02, Q03). */
typedef struct {
    char nguon[16];     /* ENROLLED / PLANNED (Q01 để trống) */
    char mon[16];       /* course_id */
    char lop[16];       /* sec_id */
    char ten[64];       /* title */
    char slot[8];       /* time_slot_id */
    char thu[8];        /* M, T, W, R, F */
    int tin_chi;
    int gio_bd, phut_bd, gio_kt, phut_kt;
    bool is_null[11];   /* cột thứ i có phải NULL không */
} DongLich;

enum { COT_SLOT = 4, COT_THU = 5 }; /* vị trí 2 cột có thể NULL trong is_null */

/* Hàm phụ: gán 1 tham số chuỗi vào dấu '?'. */
static void gan_chuoi(MYSQL_BIND *b, const char *s, unsigned long *len) {
    *len = (unsigned long)strlen(s);
    b->buffer_type = MYSQL_TYPE_STRING;
    b->buffer = (void *)s;
    b->buffer_length = *len;
    b->length = len;
}

/* Hàm phụ: gán 1 tham số số nguyên vào dấu '?'. */
static void gan_so(MYSQL_BIND *b, int *n) {
    b->buffer_type = MYSQL_TYPE_LONG;
    b->buffer = n;
}

/*
 * Hàm phụ: chạy câu SQL rồi nối 11 cột kết quả vào biến d.
 * Sau đó mỗi lần gọi mysql_stmt_fetch() thì d chứa 1 dòng mới.
 * Trả về statement (nơi gọi phải tự đóng), hoặc NULL nếu lỗi.
 */
static MYSQL_STMT *mo_truy_van(MYSQL *db, const char *sql, MYSQL_BIND *in, DongLich *d) {
    MYSQL_STMT *st = mysql_stmt_init(db);
    if (!st) {
        fprintf(stderr, "Loi mysql_stmt_init.\n");
        return NULL;
    }

    char *chuoi[6] = {d->nguon, d->mon, d->lop, d->ten, d->slot, d->thu};
    unsigned long co[6] = {sizeof(d->nguon), sizeof(d->mon), sizeof(d->lop),
                           sizeof(d->ten), sizeof(d->slot), sizeof(d->thu)};
    int *so[5] = {&d->tin_chi, &d->gio_bd, &d->phut_bd, &d->gio_kt, &d->phut_kt};

    MYSQL_BIND out[11] = {0};
    for (int i = 0; i < 6; ++i) { /* 6 cột đầu là chuỗi */
        out[i].buffer_type = MYSQL_TYPE_STRING;
        out[i].buffer = chuoi[i];
        out[i].buffer_length = co[i];
    }
    for (int i = 0; i < 5; ++i) { /* 5 cột sau là số */
        gan_so(&out[6 + i], so[i]);
    }
    for (int i = 0; i < 11; ++i) {
        out[i].is_null = &d->is_null[i];
    }

    if (mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0 ||
        mysql_stmt_bind_param(st, in) != 0 ||
        mysql_stmt_execute(st) != 0 ||
        mysql_stmt_bind_result(st, out) != 0 ||
        mysql_stmt_store_result(st) != 0) {
        fprintf(stderr, "Loi SQL (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
        mysql_stmt_close(st);
        return NULL;
    }
    return st;
}

/* Hàm phụ: đọc dòng tiếp theo. Trả về true nếu có dòng, false nếu hết hoặc lỗi. */
static bool doc_dong_tiep(MYSQL_STMT *st) {
    int rc = mysql_stmt_fetch(st);
    if (rc == 0) {
        return true;
    }
    if (rc != MYSQL_NO_DATA) {
        fprintf(stderr, "Loi doc ket qua (%u): %s\n", mysql_stmt_errno(st), mysql_stmt_error(st));
    }
    return false;
}

/* Hàm phụ: in thứ và giờ học; lớp thiếu khung giờ (NULL) thì in CHUA_DINH_NGHIA. */
static void in_gio_hoc(const DongLich *d) {
    if (d->is_null[COT_THU]) {
        printf("%-4s %s\n", "-", "CHUA_DINH_NGHIA");
    } else {
        printf("%-4s %02d:%02d-%02d:%02d\n", d->thu, d->gio_bd, d->phut_bd, d->gio_kt, d->phut_kt);
    }
}

/* Q01: tìm lớp học phần mở. */
void tt_search_sections(MYSQL *db, const char *sem, int year, const char *keyword) {
    const char *sql =
        "SELECT '', s.course_id, s.sec_id, c.title, s.time_slot_id, ts.day, "
        "       c.credits, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min "
        "FROM section s "
        "JOIN course c ON c.course_id = s.course_id "
        "LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id " /* giữ cả lớp thiếu giờ */
        "WHERE s.semester = ? AND s.year = ? "
        "  AND (s.course_id LIKE ? OR c.title LIKE ?) "
        "ORDER BY s.course_id, s.sec_id, FIELD(ts.day, 'M', 'T', 'W', 'R', 'F'), ts.start_hr";

    /* ghép dấu % ở 2 đầu: "Law" -> "%Law%"; từ khóa rỗng -> "%%" (khớp tất cả) */
    char mau[80];
    snprintf(mau, sizeof(mau), "%%%s%%", keyword);

    unsigned long len[3];
    MYSQL_BIND in[4] = {0};
    gan_chuoi(&in[0], sem, &len[0]);
    gan_so(&in[1], &year);
    gan_chuoi(&in[2], mau, &len[1]);
    gan_chuoi(&in[3], mau, &len[2]);

    DongLich d = {0};
    MYSQL_STMT *st = mo_truy_van(db, sql, in, &d);
    if (!st) {
        return;
    }

    int count = 0;
    while (doc_dong_tiep(st)) {
        if (count == 0) {
            printf("\n[LOP HOC PHAN MO] %s %d, tu khoa '%s':\n", sem, year, keyword);
            printf("%-8s %-5s %-40s %-3s %-5s %-4s %s\n",
                   "MON", "LOP", "TEN MON", "TC", "SLOT", "THU", "GIO HOC");
        }
        printf("%-8s %-5s %-40s %-3d %-5s ",
               d.mon, d.lop, d.ten, d.tin_chi, d.is_null[COT_SLOT] ? "-" : d.slot);
        in_gio_hoc(&d);
        ++count;
    }
    if (count > 0) {
        printf("Tong cong: %d dong (moi buoi hoc la 1 dong).\n", count);
    } else if (mysql_stmt_errno(st) == 0) {
        puts("Khong tim thay lop nao.");
    }
    mysql_stmt_close(st);
}

/*
 * Hàm phụ: chạy truy vấn TKB cá nhân, dùng chung cho Q02 và Q03.
 * Giống Q02, Q03 trong sql/06_test.sql: lớp trong takes ghi nhãn ENROLLED,
 * mọi lớp trong schedule_plan ghi nhãn PLANNED (không lọc theo status).
 */
static MYSQL_STMT *mo_tkb(MYSQL *db, const char *sid, const char *sem, int year, DongLich *d) {
    const char *sql =
        "SELECT 'ENROLLED' AS nguon, t.course_id, t.sec_id, c.title, s.time_slot_id, ts.day, "
        "       c.credits, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min "
        "FROM takes t "
        "JOIN section s USING (course_id, sec_id, semester, year) "
        "JOIN course c ON c.course_id = t.course_id "
        "LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id "
        "WHERE t.ID = ? AND t.semester = ? AND t.year = ? "
        "UNION ALL "
        "SELECT 'PLANNED', p.course_id, p.sec_id, c.title, s.time_slot_id, ts.day, "
        "       c.credits, ts.start_hr, ts.start_min, ts.end_hr, ts.end_min "
        "FROM schedule_plan p "
        "JOIN section s USING (course_id, sec_id, semester, year) "
        "JOIN course c ON c.course_id = p.course_id "
        "LEFT JOIN time_slot ts ON ts.time_slot_id = s.time_slot_id "
        "WHERE p.student_id = ? AND p.semester = ? AND p.year = ? "
        "ORDER BY day IS NULL, FIELD(day, 'M', 'T', 'W', 'R', 'F'), "
        "         start_hr, start_min, course_id, sec_id";

    /* 2 vế của UNION ALL, mỗi vế 3 tham số */
    unsigned long len[4];
    MYSQL_BIND in[6] = {0};
    for (int i = 0; i < 2; ++i) {
        gan_chuoi(&in[i * 3], sid, &len[i * 2]);
        gan_chuoi(&in[i * 3 + 1], sem, &len[i * 2 + 1]);
        gan_so(&in[i * 3 + 2], &year);
    }
    return mo_truy_van(db, sql, in, d);
}

/* Q02: in thời khóa biểu cá nhân dạng danh sách. */
void tt_show_student_timetable(MYSQL *db, const char *sid, const char *sem, int year) {
    DongLich d = {0};
    MYSQL_STMT *st = mo_tkb(db, sid, sem, year, &d);
    if (!st) {
        return;
    }

    int count = 0;
    while (doc_dong_tiep(st)) {
        if (count == 0) {
            printf("\n[THOI KHOA BIEU] SV %s (%s %d):\n", sid, sem, year);
            printf("%-10s %-8s %-5s %-40s %-3s %-5s %-4s %s\n",
                   "NGUON", "MON", "LOP", "TEN MON", "TC", "SLOT", "THU", "GIO HOC");
        }
        printf("%-10s %-8s %-5s %-40s %-3d %-5s ",
               d.nguon, d.mon, d.lop, d.ten, d.tin_chi, d.is_null[COT_SLOT] ? "-" : d.slot);
        in_gio_hoc(&d);
        ++count;
    }
    if (count == 0 && mysql_stmt_errno(st) == 0) {
        printf("SV %s khong co lop nao trong %s %d.\n", sid, sem, year);
    }
    mysql_stmt_close(st);
}

/* Lưới tuần: 10 khung giờ (08:00 -> 17:00) x 5 ngày. */
enum { SO_GIO = 10, SO_NGAY = 5, GIO_DAU = 8 };

/* Hàm phụ: đổi mã thứ sang số cột, -1 nếu không hợp lệ. */
static int thu_sang_cot(const char *thu) {
    const char *ma = "MTWRF";
    const char *p = (thu[0] != '\0' && thu[1] == '\0') ? strchr(ma, thu[0]) : NULL;
    return p ? (int)(p - ma) : -1;
}

/* Hàm phụ: nối thêm chuỗi vào cuối dst, không ghi tràn. */
static void noi_chuoi(char *dst, size_t sz, const char *s) {
    size_t n = strlen(dst);
    snprintf(dst + n, sz - n, "%s", s);
}

/* Q03: in lưới thời khóa biểu tuần. */
void tt_show_weekly_grid(MYSQL *db, const char *sid, const char *sem, int year) {
    static const char *TEN_THU[SO_NGAY] = {"THU 2", "THU 3", "THU 4", "THU 5", "THU 6"};
    char o[SO_GIO][SO_NGAY][128] = {{{0}}}; /* các lớp nằm trong từng ô, cách nhau dấu cách */
    int so_lop[SO_GIO][SO_NGAY] = {{0}};    /* số lớp khác nhau trong từng ô */
    char chua_xep[256] = "";                /* các lớp chưa có khung giờ */

    DongLich d = {0};
    MYSQL_STMT *st = mo_tkb(db, sid, sem, year, &d);
    if (!st) {
        return;
    }

    int count = 0;
    while (doc_dong_tiep(st)) {
        ++count;
        /* nhãn "T:105-1 " (takes) hoặc "P:105-1 " (kế hoạch) */
        char nhan[48];
        snprintf(nhan, sizeof(nhan), "%c:%s-%s ",
                 strcmp(d.nguon, "ENROLLED") == 0 ? 'T' : 'P', d.mon, d.lop);

        int cot = d.is_null[COT_THU] ? -1 : thu_sang_cot(d.thu);
        if (cot < 0) {
            noi_chuoi(chua_xep, sizeof(chua_xep), nhan);
            continue;
        }

        /* lớp chiếm mọi ô từ giờ bắt đầu tới phút cuối cùng còn học */
        int gio_cuoi = (d.gio_kt * 60 + d.phut_kt - 1) / 60;
        for (int h = d.gio_bd; h <= gio_cuoi; ++h) {
            int hang = h - GIO_DAU;
            if (hang < 0 || hang >= SO_GIO) {
                continue;
            }
            /* cùng 1 lớp có ở cả takes và kế hoạch thì không tính là trùng (so phần ":105-1 ") */
            if (strstr(o[hang][cot], nhan + 1) != NULL) {
                continue;
            }
            noi_chuoi(o[hang][cot], sizeof(o[hang][cot]), nhan);
            ++so_lop[hang][cot];
        }
    }
    bool loi = mysql_stmt_errno(st) != 0;
    mysql_stmt_close(st);
    if (loi) {
        return;
    }
    if (count == 0) {
        printf("SV %s khong co lop nao trong %s %d.\n", sid, sem, year);
        return;
    }

    printf("\n[LUOI TKB TUAN] SV %s (%s %d) - T: da dang ky, P: ke hoach\n", sid, sem, year);
    printf("%-7s", "GIO");
    for (int c = 0; c < SO_NGAY; ++c) {
        printf("| %-18s", TEN_THU[c]);
    }
    puts("|");

    int so_o_trung = 0;
    for (int g = 0; g < SO_GIO; ++g) {
        printf("%02d:00  ", g + GIO_DAU);
        for (int c = 0; c < SO_NGAY; ++c) {
            if (so_lop[g][c] > 1) { /* ô có từ 2 lớp trở lên */
                printf("| %-18s", "[TRUNG!]");
                ++so_o_trung;
            } else {
                printf("| %-18s", o[g][c]);
            }
        }
        puts("|");
    }

    if (so_o_trung > 0) {
        puts("Cac o bi trung:");
        for (int c = 0; c < SO_NGAY; ++c) {
            for (int g = 0; g < SO_GIO; ++g) {
                if (so_lop[g][c] > 1) {
                    printf("  %s %02d:00: %s\n", TEN_THU[c], g + GIO_DAU, o[g][c]);
                }
            }
        }
    }
    if (chua_xep[0] != '\0') {
        printf("Lop chua co khung gio: %s\n", chua_xep);
    }
}

/* Hàm phụ: nhập và kiểm tra học kỳ, năm. */
static bool nhap_ky_nam(char *sem, size_t sz_sem, int *year) {
    if (!doc_dong("Nhap semester (Fall/Winter/Spring/Summer): ", sem, sz_sem) || !hop_le_semester(sem)) {
        puts("semester khong hop le.");
        return false;
    }
    if (!doc_int("Nhap year (1702-2099): ", year) || !hop_le_year(*year)) {
        puts("year khong hop le.");
        return false;
    }
    return true;
}

/* Hàm phụ: nhập và kiểm tra mã sinh viên. */
static bool nhap_ma_sv(char *sid, size_t sz_sid) {
    if (!doc_dong("Nhap student_id: ", sid, sz_sid) || !hop_le_id(sid)) {
        puts("student_id khong hop le (1-5 chu so).");
        return false;
    }
    return true;
}

/* Giao diện console cho Q01. */
void tt_menu_search(MYSQL *db) {
    char sem[16], keyword[64];
    int year = 0;
    if (!nhap_ky_nam(sem, sizeof(sem), &year)) {
        return;
    }
    if (!doc_dong("Nhap ma mon hoac ten mon (Enter de xem tat ca): ", keyword, sizeof(keyword))) {
        return;
    }
    tt_search_sections(db, sem, year, keyword);
}

/* Giao diện console cho Q02. */
void tt_menu_timetable(MYSQL *db) {
    char sid[16], sem[16];
    int year = 0;
    if (nhap_ma_sv(sid, sizeof(sid)) && nhap_ky_nam(sem, sizeof(sem), &year)) {
        tt_show_student_timetable(db, sid, sem, year);
    }
}

/* Giao diện console cho Q03. */
void tt_menu_weekly_grid(MYSQL *db) {
    char sid[16], sem[16];
    int year = 0;
    if (nhap_ma_sv(sid, sizeof(sid)) && nhap_ky_nam(sem, sizeof(sem), &year)) {
        tt_show_weekly_grid(db, sid, sem, year);
    }
}
