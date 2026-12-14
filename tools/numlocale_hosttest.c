/*
 * mOS — teste de host do LC_NUMERIC no printf/strtod/scanf do libSystem (stdio.c, strtod_musl.c, libc_locale.c,
 * libc_locale_l.c, libc_wprintf.c) contra a libc do macOS: o ponto decimal de %f/%e/%g/%a, a flag ' (agrupamento de
 * %d/%i/%u/%o e de %f/%F/%g/%G com largura, precisão, '0', '-', '+', ' ' e '#'), o strtod/strtof/strtold/wcstod e o
 * %f do sscanf com o radix do locale, e as variantes _l (snprintf_l, asprintf_l, strtod_l, sscanf_l, swprintf_l)
 * com objetos de newlocale, NULL ("C") e LC_GLOBAL_LOCALE, em todos os locales UTF-8 do macOS.
 * As funções do mOS entram com prefixo mos_ (tools/numlocale_hosttest.sh); o cx_tsd do teste é uma tabela por thread.
 */
#include <dirent.h>
#include <errno.h>
#include <locale.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <xlocale.h>

void **cx_tsd(void) { static __thread void *t[16]; return t; }

char *mos_setlocale(int, const char *);
void *mos_newlocale(int, const char *, void *);
int mos_freelocale(void *);
void *mos_uselocale(void *);
int mos_snprintf(char *, size_t, const char *, ...);
int mos_snprintf_l(char *, size_t, void *, const char *, ...);
int mos_asprintf_l(char **, void *, const char *, ...);
double mos_strtod(const char *, char **);
float mos_strtof(const char *, char **);
long double mos_strtold(const char *, char **);
double mos_strtod_l(const char *, char **, void *);
double mos_atof_l(const char *, void *);
double mos_wcstod(const wchar_t *, wchar_t **);
int mos_sscanf(const char *, const char *, ...);
int mos_sscanf_l(const char *, void *, const char *, ...);
int mos_swprintf_l(wchar_t *, size_t, void *, const wchar_t *, ...);

static unsigned long long st = 0x9E3779B97F4A7C15ull;
static unsigned long long rnd(void) { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return st; }
static long falhas, total;
static const char *loc_atual = "C";
static char a[8192], b[8192];

static void falha(const char *o, const char *ma, const char *mb) {
    if (falhas++ < 200) printf("FALHA [%s] %s: macOS [%s] / mOS [%s]\n", loc_atual, o, ma, mb);
}

#define CMP(fmt, ...) do { \
    total++; \
    int ra = snprintf(a, sizeof a, fmt, __VA_ARGS__); \
    int rb = mos_snprintf(b, sizeof b, fmt, __VA_ARGS__); \
    if (ra != rb || strcmp(a, b)) falha(fmt, a, b); \
} while (0)

static const char *ifmts[] = {
    "%'d", "%'i", "%'u", "%'o", "%'x", "%'X", "%'ld", "%'lu", "%'lld", "%'hd", "%'hhu", "%'.8d", "%'.12d", "%'.3d",
    "%'010d", "%'-14d|", "%'+d", "%' d", "%'14.10d", "%'#o", "%'#x", "%'.0d", "%'012lu", "%'-+15.9ld|", "%d", "%'#.12o",
};
static const char *ffmts[] = {
    "%f", "%e", "%g", "%a", "%F", "%E", "%G", "%A", "%.0f", "%#.0f", "%#.0e", "%#g", "%.3a", "%.17g", "%.30f",
    "%'f", "%'.2f", "%'.0f", "%'#.0f", "%'g", "%'G", "%'.10g", "%'#g", "%'e", "%'a", "%'F", "%'012.2f", "%'-16.3f|",
    "%'+f", "%' .1f", "%'020.4g", "%'-20g|", "%015f", "%-15e|", "%+015.3g", "%-+12.4a|", "%025a", "%'30.20f",
    "%'.40f", "%'#.3g",
};
static const char *lfmts[] = { "%Lf", "%'Lf", "%'.0Lf", "%Le", "%'Lg", "%'#.0Lf", "%'030.5Lf", "%.25Le" };

static void inteiros(void) {
    long long fix[] = { 0, 1, -1, 7, 12, 123, 999, 1000, -1000, 12345, 123456, 1234567, -9876543, 2147483647,
                        -2147483647 - 1, 1000000000000LL, -9223372036854775807LL - 1, 9223372036854775807LL };
    for (unsigned i = 0; i < sizeof fix / sizeof *fix + 60; i++) {
        long long v = i < sizeof fix / sizeof *fix ? fix[i] : (long long)(rnd() >> (rnd() % 64));
        if (i & 1) v = -v;
        for (unsigned k = 0; k < sizeof ifmts / sizeof *ifmts; k++) {
            const char *f = ifmts[k];
            if (strstr(f, "ll")) CMP(f, v);
            else if (strchr(f, 'l')) CMP(f, (long)v);
            else CMP(f, (int)v);
        }
    }
}

static void reais(void) {
    double fix[] = { 0.0, -0.0, 0.5, 1.5, -2.25, 999.5, 1000.0, 1234.5678, 123456.0, 1234567.25, -9876543.21, 1e15,
                     1e21, 1.7976931348623157e308, 2.2250738585072014e-308, 5e-324, 1.0 / 3, HUGE_VAL, -HUGE_VAL,
                     NAN, 0.000123, 99999.95, 1e6 };
    for (unsigned i = 0; i < sizeof fix / sizeof *fix + 120; i++) {
        double d;
        if (i < sizeof fix / sizeof *fix) d = fix[i];
        else {
            unsigned long long r = rnd();
            d = i % 3 ? ldexp((double)(r >> 11), (int)(r % 120) - 80) : (double)(long long)(r >> (r % 50)) / 100.0;
            if (r & 1) d = -d;
        }
        for (unsigned k = 0; k < sizeof ffmts / sizeof *ffmts; k++) CMP(ffmts[k], d);
        int p = (int)(rnd() % 20), w = (int)(rnd() % 40) - 10;
        CMP("%'*.*f", w, p, d);
        CMP("%'*.*g", w, p, d);
        long double x = (long double)d * 3.0L;
        for (unsigned k = 0; k < sizeof lfmts / sizeof *lfmts; k++) CMP(lfmts[k], x);
    }
}

static void texto_conv(const char *s) {
    total += 4;
    char *ea, *eb;
    errno = 0; double da = strtod(s, &ea); int xa = errno;
    errno = 0; double db = mos_strtod(s, &eb); int xb = errno;
    if (memcmp(&da, &db, sizeof da) && !(da != da && db != db)) { snprintf(a, sizeof a, "%a", da); snprintf(b, sizeof b, "%a", db); falha(s, a, b); }
    else if (ea != eb || xa != xb) { snprintf(a, sizeof a, "fim %ld errno %d", (long)(ea - s), xa); snprintf(b, sizeof b, "fim %ld errno %d", (long)(eb - s), xb); falha(s, a, b); }
    float fa = strtof(s, &ea), fb = mos_strtof(s, &eb);
    if ((fa != fb && !(fa != fa && fb != fb)) || ea != eb) falha(s, "strtof", "difere");
    long double la = strtold(s, &ea), lb = mos_strtold(s, &eb);
    if ((la != lb && !(la != la && lb != lb)) || ea != eb) falha(s, "strtold", "difere");
    /* o %lf do sscanf: o valor e quantos casaram (o scanf do mOS é um subconjunto: só o caso de um número) */
    double sa = -7, sb = -7;
    int na = sscanf(s, "%lf", &sa), nb = mos_sscanf(s, "%lf", &sb);
    if (na != nb || (na == 1 && sa != sb && !(sa != sa && sb != sb))) {
        snprintf(a, sizeof a, "%d %a", na, sa); snprintf(b, sizeof b, "%d %a", nb, sb); falha(s, a, b);
    }
    /* wcstod com o mesmo texto em largo */
    wchar_t w[256];
    size_t n = mbstowcs(w, s, 255);
    if (n != (size_t)-1) {
        total++;
        wchar_t *wa, *wb;
        double va = wcstod(w, &wa), vb = mos_wcstod(w, &wb);
        if ((va != vb && !(va != va && vb != vb)) || wa - w != wb - w) falha(s, "wcstod", "difere");
    }
}

static void textos(const char *dp, const char *ts) {
    const char *fix[] = { "1.5", "1,5", "-2,25e3", "0x1,8p1", "0x1.8p1", ",5", ".5", "1,", "1.", "12.345,67", "1 234",
                          "inf", "nan", "  3,0x", "1e400", "1,0e-400", "+,e", "4,9e-324", "", "abc" };
    for (unsigned i = 0; i < sizeof fix / sizeof *fix; i++) texto_conv(fix[i]);
    const char *pecas[] = { "0", "1", "7", "9", "12", "00", ".", ",", "e", "E", "-", "+", "x", "p", " ", dp, ts, "5" };
    char s[96];
    for (int k = 0; k < 400; k++) {
        size_t o = 0;
        int n = 1 + (int)(rnd() % 8);
        for (int j = 0; j < n; j++) {
            const char *p = pecas[rnd() % (sizeof pecas / sizeof *pecas)];
            size_t l = strlen(p);
            if (o + l + 1 >= sizeof s) break;
            memcpy(s + o, p, l);
            o += l;
        }
        s[o] = 0;
        texto_conv(s);
    }
}

/* as variantes _l com um objeto de outro locale, com o "C" (NULL) e com o global */
static void variantes_l(const char *nome) {
    locale_t la = newlocale(LC_ALL_MASK, nome, 0);
    void *lb = mos_newlocale(LC_ALL_MASK, nome, 0);
    if (!la || !lb) { falha(nome, la ? "ok" : "NULL", lb ? "ok" : "NULL"); return; }
    for (int q = 0; q < 3; q++) {
        locale_t xa = q == 0 ? la : q == 1 ? NULL : LC_GLOBAL_LOCALE;
        void *xb = q == 0 ? lb : q == 1 ? NULL : (void *)-1L;
        double v = (double)(long long)(rnd() >> 20) / 1000.0;
        total += 4;
        snprintf_l(a, sizeof a, xa, "%'.3f|%g|%'d|%a", v, v, (int)v, v);
        mos_snprintf_l(b, sizeof b, xb, "%'.3f|%g|%'d|%a", v, v, (int)v, v);
        if (strcmp(a, b)) falha("snprintf_l", a, b);
        char *pa = 0, *pb = 0;
        asprintf_l(&pa, xa, "%'15.2f", -v);
        mos_asprintf_l(&pb, xb, "%'15.2f", -v);
        if (!pa || !pb || strcmp(pa, pb)) falha("asprintf_l", pa ? pa : "-", pb ? pb : "-");
        free(pa); free(pb);
        const char *txt[] = { "3,75", "3.75", "-0,5e2" };
        for (int t = 0; t < 3; t++) {
            char *ea, *eb;
            double da = strtod_l(txt[t], &ea, xa), db = mos_strtod_l(txt[t], &eb, xb);
            if (da != db || ea - txt[t] != eb - txt[t]) { snprintf(a, sizeof a, "%g", da); snprintf(b, sizeof b, "%g", db); falha("strtod_l", a, b); }
            double sa = 0, sb = 0;
            int na = sscanf_l(txt[t], xa, "%lf", &sa), nb = mos_sscanf_l(txt[t], xb, "%lf", &sb);
            if (na != nb || sa != sb) { snprintf(a, sizeof a, "%d %g", na, sa); snprintf(b, sizeof b, "%d %g", nb, sb); falha("sscanf_l", a, b); }
        }
        /* swprintf_l: o esperado é o snprintf_l do macOS passado a largo. O swprintf do macOS não serve de oráculo
         * aqui: com radix ou separador de vários bytes (fa_IR, cs_CZ, fr_FR...) ele escreve só o primeiro byte como
         * caractere largo (U+00C2 no lugar do U+00A0); o mOS escreve o caractere inteiro */
        wchar_t wa[128], wb[128];
        snprintf_l(a, sizeof a, xa, "%.2f %'d", v, 1234567);
        mbstowcs_l(wa, a, 128, la);
        mos_swprintf_l(wb, 128, xb, L"%.2f %'d", v, 1234567);
        if (wcscmp(wa, wb)) {
            size_t o1 = 0, o2 = 0;
            for (wchar_t *p = wa; *p && o1 < 900; p++) o1 += (size_t)snprintf(a + o1, sizeof a - o1, *p < 128 ? "%c" : "<%x>", (int)*p);
            for (wchar_t *p = wb; *p && o2 < 900; p++) o2 += (size_t)snprintf(b + o2, sizeof b - o2, *p < 128 ? "%c" : "<%x>", (int)*p);
            falha("swprintf_l", a, b);
        }
    }
    freelocale(la);
    mos_freelocale(lb);
}

int main(void) {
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
        loc_atual = nomes[i];
        if (!setlocale(LC_ALL, nomes[i]) || !mos_setlocale(LC_ALL, nomes[i])) { falha("setlocale", "", ""); continue; }
        inteiros();
        reais();
        struct lconv *lc = localeconv();
        textos(lc->decimal_point, lc->thousands_sep);
        /* LC_NUMERIC sozinho de um locale e o resto "C" */
        setlocale(LC_ALL, "C"); mos_setlocale(LC_ALL, "C");
        setlocale(LC_NUMERIC, nomes[i]); mos_setlocale(LC_NUMERIC, nomes[i]);
        CMP("%'.2f %g", 1234567.891, 0.25);
        variantes_l(nomes[i]);
        setlocale(LC_ALL, "C"); mos_setlocale(LC_ALL, "C");
    }
    /* uselocale: o printf segue o locale da thread */
    loc_atual = "uselocale";
    locale_t la = newlocale(LC_ALL_MASK, "de_DE.UTF-8", 0);
    void *lb = mos_newlocale(LC_ALL_MASK, "de_DE.UTF-8", 0);
    uselocale(la); mos_uselocale(lb);
    CMP("%'.2f|%e", 9876543.21, 1.5);
    uselocale(LC_GLOBAL_LOCALE); mos_uselocale((void *)-1L);
    CMP("%'.2f|%e", 9876543.21, 1.5);
    printf("numlocale_hosttest (%s, %d locales): %ld/%ld ok\n",
#if defined(__x86_64__)
           "x86_64",
#else
           "arm64",
#endif
           n, total - falhas, total);
    return falhas != 0;
}
