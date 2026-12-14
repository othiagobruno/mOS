/*
 * mOS — teste de host do strftime/strftime_l/wcsftime de userland/libsystem/libc_strftime.c (com o LC_TIME de
 * libc_locale.c) contra a libc do macOS: todas as conversões, os modificadores E/O e '-'/'_'/'0', datas sorteadas
 * (inclusive dia da semana e mês fora da faixa, anos negativos e grandes), buffer curto (retorno 0), em todos os
 * locales UTF-8 do macOS. TZ=UTC (o %s passa por mktime). As funções do mOS entram com prefixo mos_.
 */
#include <dirent.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>
#include <xlocale.h>

void **cx_tsd(void) { static __thread void *t[16]; return t; }
char *mos_setlocale(int, const char *);
void *mos_newlocale(int, const char *, void *);
int mos_freelocale(void *);
size_t mos_strftime(char *, size_t, const char *, const struct tm *);
size_t mos_strftime_l(char *, size_t, const char *, const struct tm *, void *);
size_t mos_wcsftime(wchar_t *, size_t, const wchar_t *, const struct tm *);

static unsigned long long st = 0x2545F4914F6CDD1Dull;
static unsigned long long rnd(void) { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return st; }
static long falhas, total;
static const char *loc = "C";

static void cmp(const char *f, const struct tm *t, size_t max) {
    char a[1024], b[1024];
    total++;
    memset(a, 0, sizeof a); memset(b, 0, sizeof b);
    size_t ra = strftime(a, max, f, t), rb = mos_strftime(b, max, f, t);
    if (ra != rb || (ra && strcmp(a, b))) {
        if (falhas++ < 100) printf("FALHA [%s] \"%s\" (max %zu, ano %d mês %d wday %d): macOS [%s] (%zu) / mOS [%s] (%zu)\n",
                                   loc, f, max, t->tm_year, t->tm_mon, t->tm_wday, a, ra, b, rb);
    }
}

static const char *convs = "AaBbCcDdeFGgHhIjklMmnpRrSsTtUuVvWwXxYyZz+%QPq";
static const char *mods[] = { "", "E", "O", "-", "_", "0", "-0", "_E" };

static void tm_rand(struct tm *t) {
    memset(t, 0, sizeof *t);
    unsigned long long r = rnd();
    t->tm_sec = (int)(r % 61); t->tm_min = (int)(r >> 8) % 60; t->tm_hour = (int)(r >> 16) % 24;
    t->tm_mday = 1 + (int)(r >> 24) % 31; t->tm_mon = (int)(r >> 32) % 12; t->tm_wday = (int)(r >> 40) % 7;
    t->tm_yday = (int)(r >> 44) % 366; t->tm_isdst = (int)(r >> 54) % 3 - 1;
    int k = (int)(r >> 58) % 8;
    t->tm_year = k == 0 ? -1900 - (int)(r % 3000) : k == 1 ? (int)(r % 100000) : 70 + (int)(r % 80);
    if (k == 2) t->tm_wday = (int)(r % 20) - 5;
    if (k == 3) t->tm_mon = (int)(r % 30) - 10;
    t->tm_gmtoff = (long)((r >> 20) % 100000) - 50000;
    t->tm_zone = k == 4 ? NULL : "XYZ";
}

int main(void) {
    setenv("TZ", "UTC", 1);
    tzset();
    char *nomes[300];
    int n = 0;
    nomes[n++] = "C";
    DIR *d = opendir("/usr/share/locale");
    struct dirent *e;
    while (d && (e = readdir(d)) && n < 300) {
        size_t k = strlen(e->d_name);
        if (k > 6 && !strcmp(e->d_name + k - 6, ".UTF-8") && strcmp(e->d_name, "C.UTF-8")) nomes[n++] = strdup(e->d_name);
    }
    if (d) closedir(d);
    for (int i = 0; i < n; i++) {
        loc = nomes[i];
        setlocale(LC_ALL, nomes[i]);
        mos_setlocale(LC_ALL, nomes[i]);
        for (int j = 0; j < 60; j++) {
            struct tm t;
            tm_rand(&t);
            char f[16];
            for (const char *c = convs; *c; c++)
                for (unsigned m = 0; m < sizeof mods / sizeof *mods; m++) {
                    snprintf(f, sizeof f, "%%%s%c", mods[m], *c);
                    cmp(f, &t, 1024);
                }
            cmp("%c|%x|%X|%r|%+|%v|%D %T %F %R", &t, 1024);
            cmp("%A %B %OB %d", &t, 1 + (size_t)(rnd() % 40));
            cmp("fim %", &t, 1024);
            cmp("", &t, 1);
        }
        /* strftime_l e wcsftime contra os do macOS */
        locale_t la = newlocale(LC_ALL_MASK, nomes[i], 0);
        void *lb = mos_newlocale(LC_ALL_MASK, nomes[i], 0);
        setlocale(LC_ALL, "C"); mos_setlocale(LC_ALL, "C");
        struct tm t; tm_rand(&t); t.tm_year = 126; t.tm_mon = 2; t.tm_wday = 3;
        char a[512], b[512];
        total++;
        size_t ra = strftime_l(a, sizeof a, "%c %A %B %OB %p %+", &t, la), rb = mos_strftime_l(b, sizeof b, "%c %A %B %OB %p %+", &t, lb);
        if (ra != rb || strcmp(a, b)) { if (falhas++ < 100) printf("FALHA [%s] strftime_l: [%s] / [%s]\n", loc, a, b); }
        total++;
        ra = strftime_l(a, sizeof a, "%c", &t, NULL), rb = mos_strftime_l(b, sizeof b, "%c", &t, NULL);
        if (ra != rb || strcmp(a, b)) { if (falhas++ < 100) printf("FALHA [%s] strftime_l NULL: [%s] / [%s]\n", loc, a, b); }
        setlocale(LC_ALL, nomes[i]); mos_setlocale(LC_ALL, nomes[i]);
        wchar_t wa[256], wb[256];
        size_t cap = (size_t)(rnd() % 80) + 1;
        total++;
        ra = wcsftime(wa, cap, L"%A, %d de %B %Y %X", &t); rb = mos_wcsftime(wb, cap, L"%A, %d de %B %Y %X", &t);
        if (ra != rb || (ra && wcscmp(wa, wb))) { if (falhas++ < 100) printf("FALHA [%s] wcsftime cap %zu: %zu / %zu\n", loc, cap, ra, rb); }
        freelocale(la); mos_freelocale(lb);
    }
    printf("strftime_hosttest (%d locales): %ld/%ld ok\n", n, total - falhas, total);
    return falhas != 0;
}
