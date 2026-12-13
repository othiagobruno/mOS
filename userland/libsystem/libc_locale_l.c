/*
 * mOS libSystem — as variantes _l (xlocale) do libc e as classes de caractere extras do BSD (ishexnumber,
 * isideogram, isnumber, isphonogram, isrune, isspecial e as isw*). O mOS tem um só locale de caracteres (C/UTF-8,
 * libc.c): o locale_t recebido é aceito e ignorado, e cada função chama a versão sem _l.
 * As classes vêm de __maskrune (a mesma tabela que isalpha etc. consultam); os bits são os de <_ctype.h>.
 */
#include "sys.h"
#include <stdarg.h>

typedef void *locale_t;
typedef int wint_t_;
typedef void FILE_;

unsigned long __maskrune(int c, unsigned long f);
int isalnum(int), isalpha(int), isblank(int), iscntrl(int), isdigit(int), isgraph(int), islower(int);
int isprint(int), ispunct(int), isspace(int), isupper(int), isxdigit(int), tolower(int), toupper(int), digittoint(int);
int iswalnum(int), iswalpha(int), iswblank(int), iswcntrl(int), iswdigit(int), iswgraph(int), iswlower(int);
int iswprint(int), iswpunct(int), iswspace(int), iswupper(int), iswxdigit(int), towlower(int), towupper(int);
int iswctype(int, unsigned long);
unsigned long wctype(const char *);
int towctrans(int, int);
int wctrans(const char *);
int wcwidth(int);
int wcswidth(const int *, size_t);
int mbsinit(const void *);
size_t mbstowcs(int *, const char *, size_t);
size_t wcsrtombs(char *, const int **, size_t, void *);
size_t wcsftime(int *, size_t, const int *, const void *);
int strcasecmp(const char *, const char *);
char *strcasestr(const char *, const char *);
int wcscasecmp(const int *, const int *);
int wcsncasecmp(const int *, const int *, size_t);
double atof(const char *);
int atoi(const char *);
long atol(const char *);
long long atoll(const char *);
long strtol(const char *, char **, int);
unsigned long strtoul(const char *, char **, int);
long long strtoq(const char *, char **, int);
unsigned long long strtouq(const char *, char **, int);
long long strtoimax(const char *, char **, int);
unsigned long long strtoumax(const char *, char **, int);
long long wcstoll(const int *, int **, int);
unsigned long long wcstoull(const int *, int **, int);
int vdprintf(int, const char *, va_list);
int vfwprintf(FILE_ *, const int *, va_list);
int vswprintf(int *, size_t, const int *, va_list);
int vwprintf(const int *, va_list);
int vfscanf(FILE_ *, const char *, va_list);
int vscanf(const char *, va_list);
int vsscanf(const char *, const char *, va_list);
int vswscanf(const int *, const int *, va_list);
wint_t_ fgetwc(FILE_ *);
int *fgetws(int *, int, FILE_ *);
wint_t_ fputwc(int, FILE_ *);
int fputws(const int *, FILE_ *);
wint_t_ getwc(FILE_ *);
wint_t_ getwchar(void);
wint_t_ putwc(int, FILE_ *);
wint_t_ putwchar(int);
wint_t_ ungetwc(wint_t_, FILE_ *);
void *realloc(void *, size_t);

enum {
    C_A = 0x100, C_C = 0x200, C_D = 0x400, C_G = 0x800, C_L = 0x1000, C_P = 0x2000, C_S = 0x4000, C_U = 0x8000,
    C_X = 0x10000, C_B = 0x20000, C_R = 0x40000, C_I = 0x80000, C_T = 0x100000, C_Q = 0x200000,
};
static int tipo(int c, unsigned long m) { return __maskrune(c, m) != 0; }

/* ---- classes extras (byte e caractere largo) */
int ishexnumber(int c) { return tipo(c, C_X); }
int isideogram(int c) { return tipo(c, C_I); }
int isnumber(int c) { return tipo(c, C_D); }
int isphonogram(int c) { return tipo(c, C_Q); }
int isrune(int c) { return tipo(c, 0xFFFFFFF0ul); }
int isspecial(int c) { return tipo(c, C_T); }
int iswhexnumber(int c) { return tipo(c, C_X); }
int iswideogram(int c) { return tipo(c, C_I); }
int iswnumber(int c) { return tipo(c, C_D); }
int iswphonogram(int c) { return tipo(c, C_Q); }
int iswrune(int c) { return tipo(c, 0xFFFFFFF0ul); }
int iswspecial(int c) { return tipo(c, C_T); }
int __istype_l(int c, unsigned long f, locale_t l) { (void)l; return tipo(c, f); }
/* largura de tela nos bits 30-31 (_CTYPE_SWM); sem largura e imprimível = 1, não imprimível = -1 */
int __wcwidth(int c) {
    unsigned long x = __maskrune(c, 0xe0000000ul | C_R);
    if (x & 0xe0000000ul) return (int)((x & 0xe0000000ul) >> 30);
    return (x & C_R) ? 1 : -1;
}
int __wcwidth_l(int c, locale_t l) { (void)l; return __wcwidth(c); }

/* ---- ctype _l */
#define L1(nome, base) int nome(int c, locale_t l) { (void)l; return base(c); }
L1(isalnum_l, isalnum) L1(isalpha_l, isalpha) L1(isblank_l, isblank) L1(iscntrl_l, iscntrl) L1(isdigit_l, isdigit)
L1(isgraph_l, isgraph) L1(islower_l, islower) L1(isprint_l, isprint) L1(ispunct_l, ispunct) L1(isspace_l, isspace)
L1(isupper_l, isupper) L1(isxdigit_l, isxdigit) L1(tolower_l, tolower) L1(toupper_l, toupper) L1(digittoint_l, digittoint)
L1(ishexnumber_l, ishexnumber) L1(isideogram_l, isideogram) L1(isnumber_l, isnumber) L1(isphonogram_l, isphonogram)
L1(isrune_l, isrune) L1(isspecial_l, isspecial)
L1(iswalnum_l, iswalnum) L1(iswalpha_l, iswalpha) L1(iswblank_l, iswblank) L1(iswcntrl_l, iswcntrl) L1(iswdigit_l, iswdigit)
L1(iswgraph_l, iswgraph) L1(iswlower_l, iswlower) L1(iswprint_l, iswprint) L1(iswpunct_l, iswpunct) L1(iswspace_l, iswspace)
L1(iswupper_l, iswupper) L1(iswxdigit_l, iswxdigit) L1(towlower_l, towlower) L1(towupper_l, towupper)
L1(iswhexnumber_l, iswhexnumber) L1(iswideogram_l, iswideogram) L1(iswnumber_l, iswnumber) L1(iswphonogram_l, iswphonogram)
L1(iswrune_l, iswrune) L1(iswspecial_l, iswspecial) L1(wcwidth_l, wcwidth)
int iswctype_l(int c, unsigned long t, locale_t l) { (void)l; return iswctype(c, t); }
unsigned long wctype_l(const char *n, locale_t l) { (void)l; return wctype(n); }
int towctrans_l(int c, int t, locale_t l) { (void)l; return towctrans(c, t); }
int wctrans_l(const char *n, locale_t l) { (void)l; return wctrans(n); }
int wcswidth_l(const int *s, size_t n, locale_t l) { (void)l; return wcswidth(s, n); }
/* próxima classe: o menor caractere > c que tem algum bit de t (wctype); -1 quando acaba (Unicode até 0x10FFFF) */
int nextwctype(int c, unsigned long t) {
    for (int x = c < 0 ? 0 : c + 1; x <= 0x10FFFF; x++) if (__maskrune(x, t)) return x;
    return -1;
}
int nextwctype_l(int c, unsigned long t, locale_t l) { (void)l; return nextwctype(c, t); }

/* ---- multibyte e strings _l */
int mbsinit_l(const void *ps, locale_t l) { (void)l; return mbsinit(ps); }
size_t mbstowcs_l(int *d, const char *s, size_t n, locale_t l) { (void)l; return mbstowcs(d, s, n); }
size_t wcsrtombs_l(char *d, const int **s, size_t n, void *ps, locale_t l) { (void)l; return wcsrtombs(d, s, n, ps); }
size_t wcsftime_l(int *s, size_t n, const int *f, const void *tm, locale_t l) { (void)l; return wcsftime(s, n, f, tm); }
int strcasecmp_l(const char *a, const char *b, locale_t l) { (void)l; return strcasecmp(a, b); }
char *strcasestr_l(const char *a, const char *b, locale_t l) { (void)l; return strcasestr(a, b); }
int wcscasecmp_l(const int *a, const int *b, locale_t l) { (void)l; return wcscasecmp(a, b); }
int wcsncasecmp_l(const int *a, const int *b, size_t n, locale_t l) { (void)l; return wcsncasecmp(a, b, n); }

/* ---- conversões numéricas _l */
double atof_l(const char *s, locale_t l) { (void)l; return atof(s); }
int atoi_l(const char *s, locale_t l) { (void)l; return atoi(s); }
long atol_l(const char *s, locale_t l) { (void)l; return atol(s); }
long long atoll_l(const char *s, locale_t l) { (void)l; return atoll(s); }
long strtol_l(const char *s, char **e, int b, locale_t l) { (void)l; return strtol(s, e, b); }
unsigned long strtoul_l(const char *s, char **e, int b, locale_t l) { (void)l; return strtoul(s, e, b); }
long long strtoq_l(const char *s, char **e, int b, locale_t l) { (void)l; return strtoq(s, e, b); }
unsigned long long strtouq_l(const char *s, char **e, int b, locale_t l) { (void)l; return strtouq(s, e, b); }
long long strtoimax_l(const char *s, char **e, int b, locale_t l) { (void)l; return strtoimax(s, e, b); }
unsigned long long strtoumax_l(const char *s, char **e, int b, locale_t l) { (void)l; return strtoumax(s, e, b); }
/* intmax_t é long long nos dois alvos */
long long wcstoimax(const int *s, int **e, int b) { return wcstoll(s, e, b); }
unsigned long long wcstoumax(const int *s, int **e, int b) { return wcstoull(s, e, b); }
long long wcstoimax_l(const int *s, int **e, int b, locale_t l) { (void)l; return wcstoll(s, e, b); }
unsigned long long wcstoumax_l(const int *s, int **e, int b, locale_t l) { (void)l; return wcstoull(s, e, b); }

/* ---- printf/scanf _l */
int vdprintf_l(int fd, locale_t l, const char *f, va_list ap) { (void)l; return vdprintf(fd, f, ap); }
int dprintf_l(int fd, locale_t l, const char *f, ...) { va_list ap; va_start(ap, f); int r = vdprintf(fd, f, ap); va_end(ap); (void)l; return r; }
int vfwprintf_l(FILE_ *fp, locale_t l, const int *f, va_list ap) { (void)l; return vfwprintf(fp, f, ap); }
int fwprintf_l(FILE_ *fp, locale_t l, const int *f, ...) { va_list ap; va_start(ap, f); int r = vfwprintf(fp, f, ap); va_end(ap); (void)l; return r; }
int vswprintf_l(int *s, size_t n, locale_t l, const int *f, va_list ap) { (void)l; return vswprintf(s, n, f, ap); }
int swprintf_l(int *s, size_t n, locale_t l, const int *f, ...) { va_list ap; va_start(ap, f); int r = vswprintf(s, n, f, ap); va_end(ap); (void)l; return r; }
int vwprintf_l(locale_t l, const int *f, va_list ap) { (void)l; return vwprintf(f, ap); }
int wprintf_l(locale_t l, const int *f, ...) { va_list ap; va_start(ap, f); int r = vwprintf(f, ap); va_end(ap); (void)l; return r; }
int vfscanf_l(FILE_ *fp, locale_t l, const char *f, va_list ap) { (void)l; return vfscanf(fp, f, ap); }
int fscanf_l(FILE_ *fp, locale_t l, const char *f, ...) { va_list ap; va_start(ap, f); int r = vfscanf(fp, f, ap); va_end(ap); (void)l; return r; }
int vscanf_l(locale_t l, const char *f, va_list ap) { (void)l; return vscanf(f, ap); }
int scanf_l(locale_t l, const char *f, ...) { va_list ap; va_start(ap, f); int r = vscanf(f, ap); va_end(ap); (void)l; return r; }
int vsscanf_l(const char *s, locale_t l, const char *f, va_list ap) { (void)l; return vsscanf(s, f, ap); }
int vswscanf_l(const int *s, locale_t l, const int *f, va_list ap) { (void)l; return vswscanf(s, f, ap); }
int swscanf_l(const int *s, locale_t l, const int *f, ...) { va_list ap; va_start(ap, f); int r = vswscanf(s, f, ap); va_end(ap); (void)l; return r; }

/* ---- E/S larga _l */
wint_t_ fgetwc_l(FILE_ *f, locale_t l) { (void)l; return fgetwc(f); }
int *fgetws_l(int *s, int n, FILE_ *f, locale_t l) { (void)l; return fgetws(s, n, f); }
wint_t_ fputwc_l(int c, FILE_ *f, locale_t l) { (void)l; return fputwc(c, f); }
int fputws_l(const int *s, FILE_ *f, locale_t l) { (void)l; return fputws(s, f); }
wint_t_ getwc_l(FILE_ *f, locale_t l) { (void)l; return getwc(f); }
wint_t_ getwchar_l(locale_t l) { (void)l; return getwchar(); }
wint_t_ putwc_l(int c, FILE_ *f, locale_t l) { (void)l; return putwc(c, f); }
wint_t_ putwchar_l(int c, locale_t l) { (void)l; return putwchar(c); }
wint_t_ ungetwc_l(wint_t_ c, FILE_ *f, locale_t l) { (void)l; return ungetwc(c, f); }
/* fgetwln: a linha (com o '\n', sem terminador) num buffer da biblioteca, válido até a próxima chamada */
int *fgetwln(FILE_ *f, size_t *len) {
    static int *buf;
    static size_t cap;
    size_t n = 0;
    for (;;) {
        wint_t_ c = fgetwc(f);
        if (c == -1) break;
        if (n == cap) {
            size_t nc = cap ? cap * 2 : 128;
            int *nb = realloc(buf, nc * sizeof *nb);
            if (!nb) break;
            buf = nb; cap = nc;
        }
        buf[n++] = c;
        if (c == '\n') break;
    }
    *len = n;
    return n ? buf : 0;
}
int *fgetwln_l(FILE_ *f, size_t *len, locale_t l) { (void)l; return fgetwln(f, len); }
