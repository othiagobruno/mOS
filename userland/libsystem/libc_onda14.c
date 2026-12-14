/*
 * mOS libSystem — o resto do libsystem_c que faltava (onda 14):
 *   - scanf largo: [v]fwscanf, [v]wscanf e as variantes _l, com o motor próprio sobre fgetwc/ungetwc. Como no
 *     vfwscanf do macOS (FreeBSD), o %[ largo não tem intervalos: "a-c" são os três caracteres 'a', '-', 'c';
 *   - __svfscanf (o vfscanf sem trava, privado do stdio), __cxa_thread_atexit (o destrutor de thread_local do C++ pelo
 *     _tlv_atexit de extra.c);
 *   - err_set_file/err_set_exit/err_set_exit_b (o destino e o gancho de saída do err(3), lidos em stdio.c);
 *   - <dirent.h>: fdclosedir, fdscandir(_b), scandir_b, scandirat(_b); glob_b; <rune.h> (fgetrune, fputrune,
 *     fungetrune, mbrune, mbrrune, mbmb, setrunelocale, setinvalidrune);
 *   - filesec_unset_property e as variantes "x" que faltavam (statx64_np, lstatx64_np, fstatx64_np, mkdirx_np,
 *     mkfifox_np, openx_np, umaskx_np); fsync_volume_np/sync_volume_np;
 *   - fmtmsg (XSI), getdate/getdate_err (DATEMSK + strptime), os filtros de fonte multicast do RFC 3678, getmntinfo64,
 *     getvfsbyname, utmp/lastlog (getutmp, getutmpx, login, logout, logwtmp, wtmpxname, getlastlogx[byname]),
 *     o monitor(3) do gprof, open_wmemstream, as regex largas (regw*), regncomp_l, encrypt/setkey (DES),
 *     wcpcpy/wcpncpy (a kOSThermalNotificationPressureLevelName já está em svcclient.c).
 * Comportamentos medidos no macOS 27 (programas em rascunho/g10/mac). Código próprio.
 */
#include "sys.h"
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

typedef struct cx14_file FILE;
typedef int wch_t;                                   /* wchar_t do macOS: 32 bits */
typedef int wint14_t;
#define WEOF14 (-1)
extern FILE *__stdinp, *__stdoutp, *__stderrp;
FILE *fopen(const char *p, const char *m);
int fclose(FILE *f);
int fflush(FILE *f);
int fgetc(FILE *f);
int ungetc(int c, FILE *f);
size_t fwrite(const void *p, size_t sz, size_t n, FILE *f);
size_t fread(void *p, size_t sz, size_t n, FILE *f);
char *fgets(char *s, int n, FILE *f);
int fprintf(FILE *f, const char *fmt, ...);
int vfscanf(FILE *f, const char *fmt, va_list ap);
wint14_t fgetwc(FILE *f);
wint14_t ungetwc(wint14_t c, FILE *f);
FILE *funopen(const void *c, int (*rf)(void *, char *, int), int (*wf)(void *, const char *, int),
              long long (*sf)(void *, long long, int), int (*cf)(void *));
size_t mbrtowc(wch_t *pwc, const char *s, size_t n, void *ps);
size_t wcrtomb(char *s, wch_t wc, void *ps);
long long strtoll(const char *s, char **e, int b);
unsigned long long strtoull(const char *s, char **e, int b);
long double strtold(const char *s, char **e);
char *strdup(const char *s);
size_t strlcpy(char *d, const char *s, size_t n);
size_t strlcat(char *d, const char *s, size_t n);
char *getenv(const char *n);
int open(const char *p, int fl, ...);
int openat(int fd, const char *p, int fl, ...);
int close(int fd);
long write(int fd, const void *b, size_t n);
long read(int fd, void *b, size_t n);
int dup(int fd);
int dup2(int a, int b);
int fcntl(int fd, int cmd, ...);
int mkdir(const char *p, u16 m);
int mkfifo(const char *p, u16 m);
u16 umask(u16 m);
void sync(void);
int getpid(void);
int isatty(int fd);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void qsort(void *b, size_t n, size_t sz, int (*cmp)(const void *, const void *));
void qsort_b(void *b, size_t n, size_t sz, const void *blk);
long mktime(struct tm *tm);
struct tm *localtime_r(const long *t, struct tm *out);
char *strptime(const char *s, const char *fmt, struct tm *tm);
int gettimeofday(void *tv, void *tz);

/* chamada de um bloco do clang: o ponteiro da função fica no byte 16 */
typedef struct { void *isa; int flags, reserved; void *invoke; } blk_t;
#define BLK_FN(b, T) ((T)(((const blk_t *)(b))->invoke))

/* ================================================================== __cxa_thread_atexit, __svfscanf */
void _tlv_atexit(void (*fn)(void *), void *obj);
int __cxa_thread_atexit(void (*dtor)(void *), void *obj, void *dso) {
    (void)dso;                                         /* o dso só importa para descarregar a imagem, que o mOS não faz */
    _tlv_atexit(dtor, obj);
    return 0;
}
int __svfscanf(FILE *f, const char *fmt, va_list ap) { return vfscanf(f, fmt, ap); }

/* ================================================================== scanf largo */
typedef struct { FILE *f; long nread; } wsrc_t;
static wint14_t ws_get(wsrc_t *s) { wint14_t c = fgetwc(s->f); if (c != WEOF14) s->nread++; return c; }
static void ws_unget(wsrc_t *s, wint14_t c) { if (c != WEOF14) { ungetwc(c, s->f); s->nread--; } }
static int w_isspace(wint14_t c) { return c == ' ' || (c >= '\t' && c <= '\r') || c == 0x85 || c == 0xa0 || c == 0x2028 || c == 0x2029 || c == 0x3000 || (c >= 0x2000 && c <= 0x200a); }
static int ws_skip(wsrc_t *s) {                      /* pula espaço; devolve o próximo (devolvido ao fluxo) */
    wint14_t c;
    while ((c = ws_get(s)) != WEOF14 && w_isspace(c)) {}
    ws_unget(s, c);
    return c;
}
enum { LM_NONE, LM_HH, LM_H, LM_L, LM_LL, LM_BIGL, LM_J, LM_Z, LM_T };
static void store_int(va_list *ap, int lm, unsigned long long v) {
    switch (lm) {
    case LM_HH: *va_arg(*ap, signed char *) = (signed char)v; break;
    case LM_H: *va_arg(*ap, short *) = (short)v; break;
    case LM_L: case LM_J: case LM_Z: case LM_T: *va_arg(*ap, long *) = (long)v; break;
    case LM_LL: case LM_BIGL: *va_arg(*ap, long long *) = (long long)v; break;
    default: *va_arg(*ap, int *) = (int)v;
    }
}
static int in_set(const wch_t *set, int n, int neg, wint14_t c) {
    int hit = 0;
    for (int i = 0; i < n; i++) if (set[i] == c) { hit = 1; break; }
    return neg ? !hit : hit;
}
/* lê um número inteiro na base (0 = pelo prefixo) para buf; devolve o tamanho (0 = nada válido) */
static int ws_int(wsrc_t *s, int width, int base, char *buf, int cap) {
    int n = 0, digits = 0;
    wint14_t c = ws_get(s);
    if (width <= 0 || width > cap - 1) width = cap - 1;
    if ((c == '+' || c == '-') && n < width) { buf[n++] = (char)c; c = ws_get(s); }
    if ((base == 0 || base == 16) && c == '0' && n < width) {
        buf[n++] = '0'; digits = 1; c = ws_get(s);
        if ((c == 'x' || c == 'X') && n < width) {
            wint14_t x = c; c = ws_get(s);
            int hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
            if (hex) { buf[n++] = (char)x; base = 16; digits = 0; }
            else { ws_unget(s, c); c = x; if (!base) base = 8; buf[n] = 0; ws_unget(s, c); return n; }   /* "0x" sem dígito: vale o 0 */
        } else if (!base) base = 8;
    }
    if (!base) base = 10;
    for (; c != WEOF14 && n < width; c = ws_get(s)) {
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : 99;
        if (d >= base) break;
        buf[n++] = (char)c; digits++;
    }
    ws_unget(s, c);
    buf[n] = 0;
    return digits ? n : 0;
}
static int ws_float(wsrc_t *s, int width, char *buf, int cap) {
    int n = 0, digits = 0, hex = 0;
    wint14_t c = ws_get(s);
    if (width <= 0 || width > cap - 1) width = cap - 1;
    if ((c == '+' || c == '-') && n < width) { buf[n++] = (char)c; c = ws_get(s); }
    if ((c == 'i' || c == 'I' || c == 'n' || c == 'N') && n < width) {   /* inf, infinity, nan */
        const char *w = (c == 'i' || c == 'I') ? "infinity" : "nan";
        int k = 0;
        while (w[k] && n < width && c != WEOF14 && (c | 0x20) == w[k]) { buf[n++] = (char)c; k++; c = ws_get(s); }
        ws_unget(s, c);
        buf[n] = 0;
        return (k == 3 || k == 8) ? n : 0;
    }
    if (c == '0' && n < width) {
        buf[n++] = '0'; digits = 1; c = ws_get(s);
        if ((c == 'x' || c == 'X') && n < width) { buf[n++] = (char)c; hex = 1; digits = 0; c = ws_get(s); }
    }
    #define ISD(ch) (((ch) >= '0' && (ch) <= '9') || (hex && (((ch) | 0x20) >= 'a' && ((ch) | 0x20) <= 'f')))
    for (; c != WEOF14 && n < width && ISD(c); c = ws_get(s)) { buf[n++] = (char)c; digits++; }
    if (c == '.' && n < width) { buf[n++] = '.'; c = ws_get(s); for (; c != WEOF14 && n < width && ISD(c); c = ws_get(s)) { buf[n++] = (char)c; digits++; } }
    if (digits && n < width && ((!hex && (c == 'e' || c == 'E')) || (hex && (c == 'p' || c == 'P')))) {
        buf[n++] = (char)c; c = ws_get(s);
        if ((c == '+' || c == '-') && n < width) { buf[n++] = (char)c; c = ws_get(s); }
        for (; c != WEOF14 && n < width && c >= '0' && c <= '9'; c = ws_get(s)) buf[n++] = (char)c;
    }
    #undef ISD
    ws_unget(s, c);
    buf[n] = 0;
    return digits ? n : 0;
}
static int wscan_core(FILE *f, const wch_t *fmt, va_list ap0) {
    va_list ap;
    va_copy(ap, ap0);
    wsrc_t S = {f, 0}, *s = &S;
    int nconv = 0, failed_input = 0;
    char nb[512];
    for (; *fmt; fmt++) {
        if (w_isspace(*fmt)) { ws_skip(s); continue; }
        if (*fmt != '%' || fmt[1] == '%') {
            if (*fmt == '%') { fmt++; ws_skip(s); }
            wint14_t c = ws_get(s);
            if (c != *fmt) { ws_unget(s, c); if (c == WEOF14) failed_input = 1; break; }
            continue;
        }
        fmt++;
        int supp = 0, width = 0, lm = LM_NONE;
        if (*fmt == '*') { supp = 1; fmt++; }
        while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        switch (*fmt) {
        case 'h': fmt++; if (*fmt == 'h') { lm = LM_HH; fmt++; } else lm = LM_H; break;
        case 'l': fmt++; if (*fmt == 'l') { lm = LM_LL; fmt++; } else lm = LM_L; break;
        case 'q': fmt++; lm = LM_LL; break;
        case 'L': fmt++; lm = LM_BIGL; break;
        case 'j': fmt++; lm = LM_J; break;
        case 'z': fmt++; lm = LM_Z; break;
        case 't': fmt++; lm = LM_T; break;
        }
        wch_t cv = *fmt;
        if (!cv) break;
        if (cv == 'n') { if (!supp) store_int(&ap, lm, (unsigned long long)s->nread); continue; }
        if (cv == 'C') { cv = 'c'; lm = LM_L; }
        if (cv == 'S') { cv = 's'; lm = LM_L; }
        if (cv == 'c' || cv == 's' || cv == '[') {
            wch_t set[256]; int ns = 0, neg = 0;
            if (cv == '[') {
                fmt++;
                if (*fmt == '^') { neg = 1; fmt++; }
                if (*fmt == ']') { set[ns++] = ']'; fmt++; }
                while (*fmt && *fmt != ']') { if (ns < 256) set[ns++] = *fmt; fmt++; }
                if (!*fmt) break;
            }
            if (cv == 's' && ws_skip(s) == WEOF14) { failed_input = 1; break; }
            if (cv == 'c' && !width) width = 1;
            wch_t *wd = 0; char *cd = 0;
            if (!supp) { if (lm == LM_L) wd = va_arg(ap, wch_t *); else cd = va_arg(ap, char *); }
            int got = 0;
            wint14_t c = 0;
            while (!width || got < width) {
                c = ws_get(s);
                if (c == WEOF14) break;
                if ((cv == 's' && w_isspace(c)) || (cv == '[' && !in_set(set, ns, neg, c))) { ws_unget(s, c); break; }
                if (wd) *wd++ = c;
                else if (cd) { char mb[8]; size_t k = wcrtomb(mb, c, 0); if (k == (size_t)-1) { mb[0] = '?'; k = 1; } memcpy(cd, mb, k); cd += k; }
                got++;
            }
            if (!got || (cv == 'c' && got < width)) { if (c == WEOF14) failed_input = 1; break; }
            if (cv != 'c') { if (wd) *wd = 0; if (cd) *cd = 0; }
            if (!supp) nconv++;
            continue;
        }
        if (ws_skip(s) == WEOF14) { failed_input = 1; break; }
        if (cv == 'd' || cv == 'i' || cv == 'o' || cv == 'u' || cv == 'x' || cv == 'X' || cv == 'p') {
            int base = cv == 'd' || cv == 'u' ? 10 : cv == 'i' ? 0 : cv == 'o' ? 8 : 16;
            if (!ws_int(s, width, base, nb, sizeof nb)) break;
            unsigned long long v = (cv == 'd' || cv == 'i') ? (unsigned long long)strtoll(nb, 0, base) : strtoull(nb, 0, base);
            if (!supp) {
                if (cv == 'p') *va_arg(ap, void **) = (void *)(uintptr_t)v;
                else store_int(&ap, lm, v);
                nconv++;
            }
            continue;
        }
        if (cv == 'e' || cv == 'f' || cv == 'g' || cv == 'a' || cv == 'E' || cv == 'F' || cv == 'G' || cv == 'A') {
            if (!ws_float(s, width, nb, sizeof nb)) break;
            long double v = strtold(nb, 0);
            if (!supp) {
                if (lm == LM_BIGL) *va_arg(ap, long double *) = v;
                else if (lm == LM_L) *va_arg(ap, double *) = (double)v;
                else *va_arg(ap, float *) = (float)v;
                nconv++;
            }
            continue;
        }
        break;                                         /* conversão desconhecida: para, como no macOS */
    }
    va_end(ap);
    return (failed_input && !nconv) ? -1 : nconv;
}
int vfwscanf(FILE *f, const wch_t *fmt, va_list ap) { return wscan_core(f, fmt, ap); }
/* as variantes _l: o locale só mudaria o ctype largo, que no mOS é um só (Unicode) */
int vfwscanf_l(FILE *f, void *loc, const wch_t *fmt, va_list ap) { (void)loc; return wscan_core(f, fmt, ap); }
int fwscanf(FILE *f, const wch_t *fmt, ...) { va_list ap; va_start(ap, fmt); int r = wscan_core(f, fmt, ap); va_end(ap); return r; }
int fwscanf_l(FILE *f, void *loc, const wch_t *fmt, ...) { (void)loc; va_list ap; va_start(ap, fmt); int r = wscan_core(f, fmt, ap); va_end(ap); return r; }
int vwscanf(const wch_t *fmt, va_list ap) { return wscan_core(__stdinp, fmt, ap); }
int vwscanf_l(void *loc, const wch_t *fmt, va_list ap) { (void)loc; return wscan_core(__stdinp, fmt, ap); }
int wscanf(const wch_t *fmt, ...) { va_list ap; va_start(ap, fmt); int r = wscan_core(__stdinp, fmt, ap); va_end(ap); return r; }
int wscanf_l(void *loc, const wch_t *fmt, ...) { (void)loc; va_list ap; va_start(ap, fmt); int r = wscan_core(__stdinp, fmt, ap); va_end(ap); return r; }

/* ================================================================== err(3): destino e saída */
extern void *cx_err_file;                            /* definidos em stdio.c, lidos pelo vwarn_impl/err* */
extern void (*cx_err_exit)(int);
static void *g_err_blk;
static void err_blk_tramp(int code) { if (g_err_blk) BLK_FN(g_err_blk, void (*)(void *, int))(g_err_blk, code); }
void err_set_file(void *fp) { cx_err_file = fp; }   /* NULL volta para o stderr */
void err_set_exit(void (*fn)(int)) {
    if (g_err_blk) { _Block_release(g_err_blk); g_err_blk = 0; }
    cx_err_exit = fn;
}
void err_set_exit_b(const void *blk) {
    void *old = g_err_blk;
    g_err_blk = blk ? _Block_copy(blk) : 0;
    cx_err_exit = blk ? err_blk_tramp : 0;
    if (old) _Block_release(old);
}

/* ================================================================== diretórios */
typedef struct { u64 d_ino, d_seekoff; u16 d_reclen, d_namlen; u8 d_type; char d_name[1024]; } dent_t;
void *opendir(const char *p);
void *fdopendir(int fd);
dent_t *readdir(void *d);
int closedir(void *d);
int dirfd(void *d);
/* fdclosedir: fecha o DIR e devolve o fd aberto. O closedir do libSystem fecha o fd, então ele é guardado num dup e
 * volta ao mesmo número, com o FD_CLOEXEC de antes. */
int fdclosedir(void *d) {
    int fd = dirfd(d);
    if (fd < 0) return -1;
    int fl = fcntl(fd, 1 /* F_GETFD */);
    int keep = dup(fd);
    if (keep < 0) return -1;
    closedir(d);
    if (dup2(keep, fd) < 0) { close(keep); return -1; }
    close(keep);
    if (fl >= 0) fcntl(fd, 2 /* F_SETFD */, fl);
    return fd;
}
typedef int (*dsel_f)(const dent_t *);
typedef int (*dcmp_f)(const dent_t **, const dent_t **);
static int scan_core(void *dir, dsel_f sel, const void *selb, dcmp_f cmp, const void *cmpb, dent_t ***out) {
    if (!dir) return -1;
    int n = 0, cap = 32;
    dent_t **v = malloc(sizeof *v * (size_t)cap);
    if (!v) { closedir(dir); return -1; }
    for (dent_t *e; (e = readdir(dir));) {
        if (sel && !sel(e)) continue;
        if (selb && !BLK_FN(selb, int (*)(const void *, const dent_t *))(selb, e)) continue;
        if (n == cap) { cap *= 2; dent_t **nv = realloc(v, sizeof *v * (size_t)cap); if (!nv) goto fail; v = nv; }
        if (!(v[n] = malloc(sizeof *e))) goto fail;
        memcpy(v[n++], e, sizeof *e);
    }
    closedir(dir);
    if (n > 1) {
        if (cmp) qsort(v, (size_t)n, sizeof *v, (int (*)(const void *, const void *))cmp);
        else if (cmpb) qsort_b(v, (size_t)n, sizeof *v, cmpb);
    }
    *out = v;
    return n;
fail:
    for (int i = 0; i < n; i++) free(v[i]);
    free(v);
    closedir(dir);
    cx_errno = 12;
    return -1;
}
static void *dir_of_fd(int fd) {                    /* o fd do chamador fica aberto: o DIR usa uma cópia */
    int c = dup(fd);
    if (c < 0) return 0;
    void *d = fdopendir(c);
    if (!d) close(c);
    return d;
}
int fdscandir(int fd, dent_t ***out, dsel_f sel, dcmp_f cmp) { return scan_core(dir_of_fd(fd), sel, 0, cmp, 0, out); }
int fdscandir_b(int fd, dent_t ***out, const void *sel, const void *cmp) { return scan_core(dir_of_fd(fd), 0, sel, 0, cmp, out); }
int scandir_b(const char *path, dent_t ***out, const void *sel, const void *cmp) { return scan_core(opendir(path), 0, sel, 0, cmp, out); }
static void *dir_at(int dfd, const char *path) {
    if (!path) { cx_errno = 22; return 0; }
    if (path[0] == '/' || dfd == -2 /* AT_FDCWD */) return opendir(path);
    int fd = openat(dfd, path, 0x100000 /* O_DIRECTORY */ | 0x1000000 /* O_CLOEXEC */);
    if (fd < 0) return 0;
    void *d = fdopendir(fd);
    if (!d) close(fd);
    return d;
}
int scandirat(int dfd, const char *path, dent_t ***out, dsel_f sel, dcmp_f cmp) { return scan_core(dir_at(dfd, path), sel, 0, cmp, 0, out); }
int scandirat_b(int dfd, const char *path, dent_t ***out, const void *sel, const void *cmp) { return scan_core(dir_at(dfd, path), 0, sel, 0, cmp, out); }

/* glob_b: o bloco de erro passa pelo trampolim de uma variável da thread */
int glob(const char *pat, int flags, int (*errf)(const char *, int), void *g);
static __thread const void *t_glob_blk;
static int glob_tramp(const char *p, int e) { return t_glob_blk ? BLK_FN(t_glob_blk, int (*)(const void *, const char *, int))(t_glob_blk, p, e) : 0; }
int glob_b(const char *pat, int flags, const void *blk, void *g) {
    const void *old = t_glob_blk;
    t_glob_blk = blk;
    int r = glob(pat, flags, blk ? glob_tramp : 0, g);
    t_glob_blk = old;
    return r;
}

/* ================================================================== <rune.h> (obsoleto desde o 10.4) */
typedef int rune14_t;
static rune14_t g_invalid_rune = 0xfffd;
void setinvalidrune(rune14_t r) { g_invalid_rune = r; }
char *setlocale(int cat, const char *loc);
/* setrunelocale(codificação): troca só o LC_CTYPE; devolve 0 ou o código de erro (não mexe no errno) */
int setrunelocale(char *enc) {
    if (!enc) return 22;
    if (!strcmp(enc, "NONE") || !strcmp(enc, "C") || !strcmp(enc, "POSIX") || !strcmp(enc, "ASCII"))
        return setlocale(2 /* LC_CTYPE */, "C") ? 0 : 2;
    if (!strcmp(enc, "UTF-8") || !strcmp(enc, "UTF8") || !strcmp(enc, "UTF2"))
        return setlocale(2, "UTF-8") ? 0 : 2;
    return 2;                                        /* ENOENT: codificação que o mOS não tem */
}
/* uma runa a partir de s (até n bytes); *used = bytes; inválida: g_invalid_rune com 1 byte */
static rune14_t rune_at(const char *s, size_t n, size_t *used) {
    wch_t w = 0;
    u8 st[128] = {0};
    size_t k = mbrtowc(&w, s, n, st);
    if (k == 0) { *used = 1; return 0; }
    if (k == (size_t)-1 || k == (size_t)-2) { *used = 1; return g_invalid_rune; }
    *used = k;
    return w;
}
char *mbrune(const char *s, rune14_t r) {
    for (;;) {
        size_t u;
        rune14_t c = rune_at(s, strlen(s) + 1, &u);
        if (c == r) return (char *)s;
        if (!c) return 0;
        s += u;
    }
}
char *mbrrune(const char *s, rune14_t r) {
    const char *last = 0;
    for (;;) {
        size_t u;
        rune14_t c = rune_at(s, strlen(s) + 1, &u);
        if (c == r) last = s;
        if (!c) return (char *)last;
        s += u;
    }
}
/* mbmb: como o do macOS, só casa onde o resto da cadeia é o padrão (o laço compara até o fim, não até o tamanho do
 * padrão); padrão vazio dá o fim da cadeia */
char *mbmb(const char *s, char *pat) {
    size_t pl = strlen(pat), sl = strlen(s);
    if (pl > sl) return 0;
    if (!pl) return (char *)s + sl;
    size_t u;
    rune14_t first = rune_at(pat, pl, &u);
    while (sl >= pl) {
        rune14_t c = rune_at(s, sl, &u);
        if (c == first && !strcmp(s, pat)) return (char *)s;
        s += u; sl -= u;
    }
    return 0;
}
long fgetrune(FILE *f) {
    char b[8];
    for (int n = 0; n < 6;) {
        int c = fgetc(f);
        if (c == -1) return n ? g_invalid_rune : -1;   /* EOF */
        b[n++] = (char)c;
        wch_t w; u8 st[128] = {0};
        size_t k = mbrtowc(&w, b, (size_t)n, st);
        if (k == (size_t)-2) continue;
        if (k == (size_t)-1) {                         /* devolve o resto e marca a runa inválida */
            for (int i = n - 1; i >= 1; i--) ungetc((u8)b[i], f);
            return g_invalid_rune;
        }
        return k == 0 ? 0 : w;
    }
    return g_invalid_rune;
}
int fputrune(rune14_t r, FILE *f) {
    char b[8];
    size_t k = wcrtomb(b, r, 0);
    if (k == (size_t)-1) return 0;                   /* sem codificação no locale: o macOS não grava nada e dá 0 */
    return fwrite(b, 1, k, f) == k ? 0 : -1;
}
int fungetrune(rune14_t r, FILE *f) {
    char b[8];
    size_t k = wcrtomb(b, r, 0);
    if (k == (size_t)-1) return -1;
    while (k) if (ungetc((u8)b[--k], f) == -1) return -1;
    return 0;
}

/* ================================================================== filesec e variantes "x" */
int filesec_set_property(void *f, int prop, const void *in);
int filesec_get_property(void *f, int prop, void *out);
int statx_np(const char *p, void *st, void *fsec);
int fstatx_np(int fd, void *st, void *fsec);
int lstatx_np(const char *p, void *st, void *fsec);
int chmodx_np(const char *p, void *fsec);
int fchmodx_np(int fd, void *fsec);
int filesec_unset_property(void *f, int prop) {
    if (!f || prop < 1 || prop > 6) { cx_errno = 22; return -1; }
    return filesec_set_property(f, prop, 0);
}
int statx64_np(const char *p, void *st, void *fsec) { return statx_np(p, st, fsec); }       /* stat64 = o $INODE64 */
int lstatx64_np(const char *p, void *st, void *fsec) { return lstatx_np(p, st, fsec); }
int fstatx64_np(int fd, void *st, void *fsec) { return fstatx_np(fd, st, fsec); }
static int fsec_mode(void *fsec, u16 dflt) {
    u16 m;
    int salvo = cx_errno;
    if (fsec && filesec_get_property(fsec, 4 /* FILESEC_MODE */, &m) == 0) return m & 07777;
    cx_errno = salvo;
    return dflt;
}
/* dono e grupo do filesec depois de criar (o modo já foi na criação); a ACL o mOS não guarda */
static int fsec_owner_after(const char *p, int fd, void *fsec) {
    if (!fsec) return 0;
    u32 v;
    int salvo = cx_errno, need = filesec_get_property(fsec, 1, &v) == 0 || filesec_get_property(fsec, 2, &v) == 0;
    cx_errno = salvo;
    if (!need) return 0;
    u16 none;
    int had = filesec_get_property(fsec, 4, &none) == 0;   /* o modo foi aplicado pelo umask na criação: não repete */
    cx_errno = salvo;
    if (had) filesec_set_property(fsec, 4, 0);
    int r = p ? chmodx_np(p, fsec) : fchmodx_np(fd, fsec);
    if (had) filesec_set_property(fsec, 4, &none);
    return r;
}
int mkdirx_np(const char *p, void *fsec) {
    if (mkdir(p, (u16)fsec_mode(fsec, 0777)) < 0) return -1;
    return fsec_owner_after(p, -1, fsec);
}
int mkfifox_np(const char *p, void *fsec) {
    if (mkfifo(p, (u16)fsec_mode(fsec, 0666)) < 0) return -1;
    return fsec_owner_after(p, -1, fsec);
}
int openx_np(const char *p, int flags, void *fsec) {
    int fd = open(p, flags, fsec_mode(fsec, 0666));
    if (fd < 0) return -1;
    if ((flags & 0x200 /* O_CREAT */) && fsec_owner_after(0, fd, fsec) < 0) { close(fd); return -1; }
    return fd;
}
int umaskx_np(void *fsec) {
    u16 old = umask(0);
    umask(old);
    if (fsec) {
        u16 m;
        int salvo = cx_errno;
        if (filesec_get_property(fsec, 4, &m) == 0) umask(m & 0777);
        cx_errno = salvo;
    }
    return old;
}
/* fsync_volume_np/sync_volume_np: devolvem o código de erro (0 = ok), sem mexer no errno */
int fstat(int fd, void *st);
int stat(const char *p, void *st);
int fsync_volume_np(int fd, int flags) {
    u8 st[144];
    int salvo = cx_errno;
    if (fstat(fd, st) < 0) { int e = cx_errno; cx_errno = salvo; return e; }
    if (flags & ~3) { cx_errno = salvo; return 22; }
    sync();                                          /* o mOS grava o volume inteiro: SYNC_VOLUME_WAIT de graça */
    cx_errno = salvo;
    return 0;
}
int sync_volume_np(const char *path, int flags) {
    u8 st[144];
    int salvo = cx_errno;
    if (!path || stat(path, st) < 0) { int e = path ? cx_errno : 22; cx_errno = salvo; return e; }
    if (flags & ~3) { cx_errno = salvo; return 22; }
    sync();
    cx_errno = salvo;
    return 0;
}
int acl_calc_mask(void **acl) {
    (void)acl;                                       /* o Darwin não tem a entrada ACL_MASK do POSIX.1e */
    cx_errno = 45;                                   /* ENOTSUP, como no macOS */
    return -1;
}

/* ================================================================== fmtmsg (XSI) */
int fmtmsg(long cls, const char *label, int sev, const char *text, const char *act, const char *tag) {
    static const char *const sevn[] = {0, "HALT", "ERROR", "WARNING", "INFO"};
    enum { V_LABEL = 1, V_SEV = 2, V_TEXT = 4, V_ACT = 8, V_TAG = 16, V_ALL = 31 };
    int verb = V_ALL;
    const char *mv = getenv("MSGVERB");
    if (mv && *mv) {                                 /* lista com ':'; uma palavra que não existe volta a tudo */
        static const char *const kw[] = {"label", "severity", "text", "action", "tag"};
        int v = 0, bad = 0;
        for (const char *p = mv; *p && !bad;) {
            const char *e = strchr(p, ':');
            size_t n = e ? (size_t)(e - p) : strlen(p);
            int hit = 0;
            for (int i = 0; i < 5; i++) if (strlen(kw[i]) == n && !strncmp(p, kw[i], n)) { v |= 1 << i; hit = 1; }
            if (!hit) bad = 1;
            p += n + (e ? 1 : 0);
        }
        if (!bad && v) verb = v;
    }
    const char *sv = sev >= 1 && sev <= 4 ? sevn[sev] : 0;
    int rc = 0;
    for (int dest = 0; dest < 2; dest++) {
        if (dest == 0 && !(cls & 0x100)) continue;   /* MM_PRINT */
        if (dest == 1 && !(cls & 0x200)) continue;   /* MM_CONSOLE: a mensagem inteira, sem o MSGVERB */
        int vb = dest == 0 ? verb : V_ALL;
        char out[2048];
        out[0] = 0;
        int any = 0;
        #define ADD(s) do { if (any) strlcat(out, ": ", sizeof out); strlcat(out, (s), sizeof out); any = 1; } while (0)
        if ((vb & V_LABEL) && label) ADD(label);
        if ((vb & V_SEV) && sv) ADD(sv);
        if ((vb & V_TEXT) && text) ADD(text);
        #undef ADD
        strlcat(out, "\n", sizeof out);
        if (vb & V_ACT) {
            strlcat(out, "TO FIX: ", sizeof out);
            if (act) strlcat(out, act, sizeof out);
            if ((vb & V_TAG) && tag) { strlcat(out, " ", sizeof out); strlcat(out, tag, sizeof out); }
            strlcat(out, "\n", sizeof out);
        } else if ((vb & V_TAG) && tag) { strlcat(out, tag, sizeof out); strlcat(out, "\n", sizeof out); }
        if (dest == 0) {
            if (fprintf(__stderrp, "%s", out) < 0) rc |= 1;   /* MM_NOMSG */
        } else {
            int fd = open("/dev/console", 1 /* O_WRONLY */);
            if (fd < 0 || write(fd, out, strlen(out)) < 0) rc |= 2;   /* MM_NOCON */
            if (fd >= 0) close(fd);
        }
    }
    return rc;                                       /* 0 MM_OK, 1 MM_NOMSG, 2 MM_NOCON, 3 MM_NOTOK */
}

/* ================================================================== getdate (DATEMSK) */
int getdate_err;
struct tm *getdate(const char *str) {
    static struct tm res;
    const char *path = getenv("DATEMSK");
    if (!path || !*path) { getdate_err = 1; return 0; }
    u8 st[144];
    if (stat(path, st) < 0) { getdate_err = cx_errno == 2 ? 2 : 3; return 0; }
    if ((*(u16 *)(st + 4) & 0170000) != 0100000) { getdate_err = 4; return 0; }
    FILE *f = fopen(path, "r");
    if (!f) { getdate_err = 2; return 0; }
    char line[512];
    long now = time(0);
    struct tm cur;
    localtime_r(&now, &cur);
    int found = 0;
    while (fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        if (n && line[n - 1] == '\n') line[--n] = 0;
        if (!n) continue;
        struct tm t;
        const int U = -0x7fffffff;                  /* campo não lido */
        t.tm_sec = t.tm_min = t.tm_hour = t.tm_mday = t.tm_mon = t.tm_year = t.tm_wday = U;
        t.tm_yday = 0; t.tm_isdst = -1; t.tm_gmtoff = 0; t.tm_zone = 0;
        const char *e = strptime(str, line, &t);
        if (!e) continue;
        while (*e == ' ' || *e == '\t' || *e == '\n') e++;
        if (*e) continue;                            /* sobrou texto: o modelo não cobre a entrada */
        int has_date = t.tm_year != U || t.tm_mon != U || t.tm_mday != U;
        int has_time = t.tm_hour != U || t.tm_min != U || t.tm_sec != U;
        if (t.tm_year == U) t.tm_year = cur.tm_year;
        if (t.tm_mon == U) t.tm_mon = (t.tm_mday == U && has_date) ? 0 : cur.tm_mon;
        if (t.tm_mday == U) t.tm_mday = (has_date && !(t.tm_mon == cur.tm_mon && t.tm_year == cur.tm_year)) ? 1 : cur.tm_mday;
        if (!has_time) { t.tm_hour = cur.tm_hour; t.tm_min = cur.tm_min; t.tm_sec = cur.tm_sec; }
        else {
            if (t.tm_hour == U) t.tm_hour = cur.tm_hour;
            if (t.tm_min == U) t.tm_min = 0;
            if (t.tm_sec == U) t.tm_sec = 0;
        }
        int wday = t.tm_wday;
        struct tm chk = t;
        chk.tm_isdst = -1;
        long tt = mktime(&chk);
        if (tt == -1) { fclose(f); getdate_err = 8; return 0; }
        if (!has_date && wday != U && wday != chk.tm_wday) {   /* só o dia da semana: a próxima ocorrência */
            chk.tm_mday += (wday - chk.tm_wday + 7) % 7;
            chk.tm_isdst = -1;
            mktime(&chk);
        } else if (!has_date && has_time && wday == U && tt < now) {   /* hora que já passou hoje: amanhã */
            chk.tm_mday++;
            chk.tm_isdst = -1;
            mktime(&chk);
        } else if (chk.tm_mday != t.tm_mday || chk.tm_mon != t.tm_mon) { fclose(f); getdate_err = 8; return 0; }   /* 31/02 */
        res = chk;
        found = 1;
        break;
    }
    fclose(f);
    if (!found) { getdate_err = 7; return 0; }
    return &res;
}

/* ================================================================== filtros de fonte multicast (RFC 3678) */
typedef struct { u8 len, family; u8 data[126]; } ss_t;                        /* sockaddr_storage */
typedef struct { u32 ifindex, fmode, nsrcs, align; ss_t group; ss_t *srcs; } msfr_t;   /* struct __msfilterreq */
_Static_assert(sizeof(msfr_t) == 152, "__msfilterreq do macOS");
int setsockopt(int s, int lvl, int opt, const void *v, u32 len);
int getsockopt(int s, int lvl, int opt, void *v, u32 *len);
typedef struct ifa { struct ifa *next; char *name; u32 flags; ss_t *addr, *mask, *dst; void *data; } ifa_t;
int getifaddrs(ifa_t **out);
void freeifaddrs(ifa_t *p);
unsigned if_nametoindex(const char *n);
static u32 inaddr_to_index(u32 a) {                  /* o índice da interface que tem o endereço IPv4 */
    if (!a) return 0;
    ifa_t *l, *i;
    if (getifaddrs(&l) < 0) return 0;
    u32 idx = 0;
    for (i = l; i; i = i->next)
        if (i->addr && i->addr->family == 2 && !memcmp(i->addr->data + 2, &a, 4)) { idx = if_nametoindex(i->name); break; }
    freeifaddrs(l);
    return idx;
}
static void sin_of(ss_t *ss, u32 a) { memset(ss, 0, sizeof *ss); ss->len = 16; ss->family = 2; memcpy(ss->data + 2, &a, 4); }
static int msf_level(int fam) { return fam == 2 ? 0 : fam == 30 ? 41 : -1; }   /* IPPROTO_IP / IPPROTO_IPV6 */
int setsourcefilter(int s, u32 ifindex, const ss_t *group, u32 grouplen, u32 fmode, u32 numsrc, ss_t *slist) {
    if (!group || grouplen > sizeof(ss_t) || (fmode != 1 && fmode != 2) || (numsrc && !slist)) { cx_errno = 22; return -1; }
    int lvl = msf_level(group->family);
    if (lvl < 0) { cx_errno = 47; return -1; }       /* EAFNOSUPPORT */
    msfr_t m;
    memset(&m, 0, sizeof m);
    m.ifindex = ifindex; m.fmode = fmode; m.nsrcs = numsrc; m.srcs = slist;
    memcpy(&m.group, group, grouplen);
    return setsockopt(s, lvl, 74 /* IP_MSFILTER / IPV6_MSFILTER */, &m, sizeof m);
}
int getsourcefilter(int s, u32 ifindex, const ss_t *group, u32 grouplen, u32 *fmode, u32 *numsrc, ss_t *slist) {
    if (!group || grouplen > sizeof(ss_t) || !fmode || !numsrc) { cx_errno = 22; return -1; }
    int lvl = msf_level(group->family);
    if (lvl < 0) { cx_errno = 47; return -1; }
    msfr_t m;
    memset(&m, 0, sizeof m);
    m.ifindex = ifindex; m.nsrcs = *numsrc; m.srcs = *numsrc ? slist : 0;
    memcpy(&m.group, group, grouplen);
    u32 len = sizeof m;
    if (getsockopt(s, lvl, 74, &m, &len) < 0) return -1;
    *fmode = m.fmode;
    *numsrc = m.nsrcs;
    return 0;
}
int setipv4sourcefilter(int s, u32 iface, u32 group, u32 fmode, u32 numsrc, u32 *slist) {
    if (numsrc && !slist) { cx_errno = 22; return -1; }
    ss_t g, *v = 0;
    sin_of(&g, group);
    if (numsrc) {
        if (numsrc > 0x10000 || !(v = calloc(numsrc, sizeof *v))) { cx_errno = numsrc > 0x10000 ? 22 : 12; return -1; }
        for (u32 i = 0; i < numsrc; i++) sin_of(&v[i], slist[i]);
    }
    int r = setsourcefilter(s, inaddr_to_index(iface), &g, 16, fmode, numsrc, v);
    free(v);
    return r;
}
int getipv4sourcefilter(int s, u32 iface, u32 group, u32 *fmode, u32 *numsrc, u32 *slist) {
    if (!fmode || !numsrc) { cx_errno = 22; return -1; }
    ss_t g, *v = 0;
    sin_of(&g, group);
    u32 cap = *numsrc;
    if (cap && slist && !(v = calloc(cap, sizeof *v))) { cx_errno = 12; return -1; }
    u32 n = v ? cap : 0;
    int r = getsourcefilter(s, inaddr_to_index(iface), &g, 16, fmode, &n, v);
    if (r == 0) {
        for (u32 i = 0; v && i < n && i < cap; i++) memcpy(&slist[i], v[i].data + 2, 4);
        *numsrc = n;
    }
    free(v);
    return r;
}

/* ================================================================== montagens */
int getmntinfo(void **out, int flags);
int getmntinfo64(void **out, int flags) { return getmntinfo(out, flags); }   /* statfs64 = o statfs $INODE64 */
/* struct vfsconf do macOS: 40 bytes. Números de tipo medidos no macOS 27 (os de msdos/exfat são de kext carregada
 * sob demanda, então números livres depois dos fixos). */
typedef struct { u32 rsv1; char name[15]; int typenum, refcount, flags, rsv2, rsv3; } vfsconf_t;
_Static_assert(sizeof(vfsconf_t) == 40, "struct vfsconf do macOS");
int getvfsbyname(const char *name, vfsconf_t *vc) {
    static const struct { const char *n; int num, flags; } tab[] = {
        {"apfs", 26, 0x1000}, {"hfs", 25, 0x1000}, {"devfs", 19, 0x4000000}, {"nfs", 2, 0},
        {"autofs", 29, 0}, {"lifs", 24, 0x1000}, {"nullfs", 22, 0x100001}, {"msdos", 30, 0x1000}, {"exfat", 31, 0x1000},
    };
    if (!name || !vc) { cx_errno = 22; return -1; }
    for (unsigned i = 0; i < sizeof tab / sizeof *tab; i++) {
        if (strcmp(name, tab[i].n)) continue;
        memset(vc, 0, sizeof *vc);
        strlcpy(vc->name, name, sizeof vc->name);
        vc->typenum = tab[i].num;
        vc->flags = tab[i].flags;
        u8 *m = 0;
        int n = getmntinfo((void **)&m, 2 /* MNT_NOWAIT */);
        for (int k = 0; m && k < n; k++) if (!strcmp((char *)m + (size_t)k * 2168 + 72, name)) vc->refcount++;
        return 0;
    }
    cx_errno = 2;
    return -1;
}

/* ================================================================== utmp, wtmp e lastlog */
typedef struct {
    char ut_user[256]; char ut_id[4]; char ut_line[32]; int ut_pid; short ut_type;
    struct { long tv_sec; int tv_usec; } ut_tv; char ut_host[256]; unsigned ut_pad[16];
} utx_t;
_Static_assert(sizeof(utx_t) == 640, "struct utmpx do macOS");
typedef struct { char ut_line[8], ut_name[8], ut_host[16]; long ut_time; } ut_t;
_Static_assert(sizeof(ut_t) == 40, "struct utmp do macOS");
typedef struct { struct { long tv_sec; int tv_usec; } ll_tv; char ll_line[32]; char ll_host[256]; } llx_t;
void setutxent(void);
void endutxent(void);
utx_t *getutxent(void);
void *pututxline(const utx_t *u);
const char *getlogin(void);
typedef struct { char *pw_name, *pw_passwd; u32 pw_uid, pw_gid; long pw_change; char *pw_class, *pw_gecos, *pw_dir, *pw_shell; long pw_expire; } pw_t;
pw_t *getpwuid(u32 uid);
pw_t *getpwnam(const char *n);
static void cpyn(char *d, const char *s, size_t n) { size_t i = 0; for (; i < n && s[i]; i++) d[i] = s[i]; for (; i < n; i++) d[i] = 0; }
void getutmp(const utx_t *ux, ut_t *u) {
    cpyn(u->ut_line, ux->ut_line, sizeof u->ut_line);
    cpyn(u->ut_name, ux->ut_user, sizeof u->ut_name);
    cpyn(u->ut_host, ux->ut_host, sizeof u->ut_host);
    u->ut_time = ux->ut_tv.tv_sec;
}
void getutmpx(const ut_t *u, utx_t *ux) {
    memset(ux, 0, sizeof *ux);
    cpyn(ux->ut_line, u->ut_line, sizeof u->ut_line);
    cpyn(ux->ut_user, u->ut_name, sizeof u->ut_name);
    cpyn(ux->ut_host, u->ut_host, sizeof u->ut_host);
    ux->ut_tv.tv_sec = u->ut_time;
    ux->ut_type = u->ut_name[0] ? 7 /* USER_PROCESS */ : 8 /* DEAD_PROCESS */;
    ux->ut_pid = getpid();
}
/* login/logwtmp gravam pelo pututxline, que no mOS só o sistema pode (EPERM, como para quem não é root) */
void login(ut_t *u) {
    utx_t x;
    getutmpx(u, &x);
    pututxline(&x);
}
void logwtmp(const char *line, const char *name, const char *host) {
    utx_t x;
    memset(&x, 0, sizeof x);
    strlcpy(x.ut_line, line ? line : "", sizeof x.ut_line);
    strlcpy(x.ut_user, name ? name : "", sizeof x.ut_user);
    strlcpy(x.ut_host, host ? host : "", sizeof x.ut_host);
    x.ut_type = name && *name ? 7 : 8;
    x.ut_pid = getpid();
    struct { long s; int us; } tv;
    gettimeofday(&tv, 0);
    x.ut_tv.tv_sec = tv.s; x.ut_tv.tv_usec = tv.us;
    pututxline(&x);
}
/* logout: 1 se a linha foi marcada como encerrada; 0 se não havia sessão nela ou se não pôde gravar */
int logout(const char *line) {
    utx_t *u, x;
    int found = 0;
    setutxent();
    while ((u = getutxent())) if (u->ut_type == 7 && !strncmp(u->ut_line, line, sizeof u->ut_line)) { x = *u; found = 1; break; }
    endutxent();
    if (!found) return 0;
    x.ut_type = 8;
    memset(x.ut_user, 0, sizeof x.ut_user);
    memset(x.ut_host, 0, sizeof x.ut_host);
    return pututxline(&x) ? 1 : 0;
}
static char g_wtmpx[1024];
int wtmpxname(const char *p) {
    if (!p) { g_wtmpx[0] = 0; return 1; }            /* volta ao padrão */
    if (strlen(p) >= sizeof g_wtmpx) return 0;
    strlcpy(g_wtmpx, p, sizeof g_wtmpx);
    return 1;
}
static llx_t *lastlog_for(const char *user, llx_t *out) {
    llx_t best;
    int have = 0;
    if (g_wtmpx[0]) {                                /* arquivo dado ao wtmpxname: registros de 640 bytes */
        int fd = open(g_wtmpx, 0);
        utx_t r;
        while (fd >= 0 && read(fd, &r, sizeof r) == (long)sizeof r)
            if (r.ut_type == 7 && !strncmp(r.ut_user, user, sizeof r.ut_user) &&
                (!have || r.ut_tv.tv_sec >= best.ll_tv.tv_sec)) {
                memset(&best, 0, sizeof best);
                best.ll_tv.tv_sec = r.ut_tv.tv_sec; best.ll_tv.tv_usec = r.ut_tv.tv_usec;
                memcpy(best.ll_line, r.ut_line, sizeof best.ll_line);
                memcpy(best.ll_host, r.ut_host, sizeof best.ll_host);
                have = 1;
            }
        if (fd >= 0) close(fd);
    }
    if (!have) {                                     /* a sessão aberta (o console do desktop) */
        utx_t *u;
        setutxent();
        while ((u = getutxent()))
            if (u->ut_type == 7 && !strncmp(u->ut_user, user, sizeof u->ut_user)) {
                memset(&best, 0, sizeof best);
                best.ll_tv.tv_sec = u->ut_tv.tv_sec; best.ll_tv.tv_usec = u->ut_tv.tv_usec;
                memcpy(best.ll_line, u->ut_line, sizeof best.ll_line);
                memcpy(best.ll_host, u->ut_host, sizeof best.ll_host);
                have = 1;
            }
        endutxent();
    }
    if (!have) return 0;
    if (!out && !(out = malloc(sizeof *out))) return 0;
    *out = best;
    return out;
}
llx_t *getlastlogx(u32 uid, llx_t *out) {
    pw_t *p = getpwuid(uid);
    return p && p->pw_name ? lastlog_for(p->pw_name, out) : 0;
}
llx_t *getlastlogxbyname(const char *user, llx_t *out) {
    if (!user || !getpwnam(user)) return 0;
    return lastlog_for(user, out);
}

/* ================================================================== monitor(3) (gprof) */
/* O macOS desde o 10.11 não amostra mais o PC ("Monitor is no longer supported"): monoutput não grava nada. O mOS
 * guarda a faixa e o histograma como o gmon pede, mas não tem amostragem por profil, então o histograma fica vazio e,
 * como no macOS, nenhum arquivo é gravado. */
void monoutput(const char *fn);
static struct { char *low, *high; u16 *hist; size_t nh; int on, own; unsigned long samples; } g_mon;
void moninit(void) { if (g_mon.hist) memset(g_mon.hist, 0, g_mon.nh * sizeof *g_mon.hist); g_mon.samples = 0; }
void monreset(void) { moninit(); }
void moncontrol(int mode) { g_mon.on = mode && g_mon.hist; }   /* sem profil: ligar só marca o estado */
void monitor(char *low, char *high, char *buf, int bufsiz, int cntsiz) {
    (void)cntsiz;
    if (!low) {                                      /* monitor(0): encerra e grava */
        moncontrol(0);
        monoutput("mon.out");
        return;
    }
    if (g_mon.own) free(g_mon.hist);
    g_mon.low = low; g_mon.high = high;
    g_mon.hist = (u16 *)buf; g_mon.nh = bufsiz > 0 ? (size_t)bufsiz / sizeof(u16) : 0; g_mon.own = 0;
    moninit();
    moncontrol(1);
}
void monstartup(char *low, char *high) {
    if (!low || high <= low) return;
    size_t n = (size_t)(high - low) / 4 + 1;         /* HISTFRACTION 2, contador de 16 bits */
    u16 *h = calloc(n, sizeof *h);
    if (!h) return;
    if (g_mon.own) free(g_mon.hist);
    g_mon.low = low; g_mon.high = high; g_mon.hist = h; g_mon.nh = n; g_mon.own = 1;
    moncontrol(1);
}
void monoutput(const char *fn) {
    if (!fn || !g_mon.hist || !g_mon.samples) return;   /* sem amostras: nada a gravar (o mesmo que o macOS faz) */
    int fd = open(fn, 0x601 /* O_WRONLY|O_CREAT|O_TRUNC */, 0666);
    if (fd < 0) return;
    struct { u64 low, high; u32 ncnt, version, profrate, spare[3]; } hdr = {(u64)(uintptr_t)g_mon.low, (u64)(uintptr_t)g_mon.high,
        (u32)(sizeof hdr + g_mon.nh * sizeof(u16)), 0x00051879, 100, {0, 0, 0}};
    write(fd, &hdr, sizeof hdr);
    write(fd, g_mon.hist, g_mon.nh * sizeof(u16));
    close(fd);
}

/* ================================================================== open_wmemstream */
typedef struct { wch_t **bufp; size_t *sizep; wch_t *buf; size_t len, cap; char part[8]; int np; } wms_t;
static int wms_write(void *c, const char *b, int n) {
    wms_t *m = c;
    for (int i = 0; i < n; i++) {
        m->part[m->np++] = b[i];
        wch_t w; u8 st[128] = {0};
        size_t k = mbrtowc(&w, m->part, (size_t)m->np, st);
        if (k == (size_t)-2 && m->np < 6) continue;
        if (k == (size_t)-1 || k == (size_t)-2) w = 0xfffd;
        m->np = 0;
        if (m->len + 2 > m->cap) {
            size_t nc = m->cap ? m->cap * 2 : 64;
            wch_t *nb = realloc(m->buf, nc * sizeof *nb);
            if (!nb) { cx_errno = 12; return -1; }
            m->buf = nb; m->cap = nc;
        }
        m->buf[m->len++] = w;
    }
    if (m->buf) m->buf[m->len] = 0;
    *m->bufp = m->buf;
    *m->sizep = m->len;
    return n;
}
static int wms_close(void *c) { free(c); return 0; }   /* o buffer fica com o chamador */
FILE *open_wmemstream(wch_t **bufp, size_t *sizep) {
    if (!bufp || !sizep) { cx_errno = 22; return 0; }
    wms_t *m = calloc(1, sizeof *m);
    if (!m) return 0;
    m->bufp = bufp; m->sizep = sizep;
    m->cap = 16;
    if (!(m->buf = calloc(m->cap, sizeof *m->buf))) { free(m); return 0; }
    *bufp = m->buf; *sizep = 0;
    FILE *f = funopen(m, 0, wms_write, 0, wms_close);
    if (!f) { free(m->buf); free(m); }
    return f;
}

/* ================================================================== regex larga */
typedef struct { long re_magic; size_t re_nsub; const char *re_endp; void *re_g; } rx_t;
typedef struct { long long rm_so, rm_eo; } rm_t;
int regncomp(rx_t *re, const char *pat, size_t len, int flags);
int regnexec(const rx_t *re, const char *s, size_t len, size_t nm, rm_t *pm, int ef);
int regncomp_l(rx_t *re, const char *pat, size_t len, int flags, void *loc) { (void)loc; return regncomp(re, pat, len, flags); }
/* largo -> UTF-8; w2b[i] = byte do i-ésimo caractere (w2b[n] = fim) */
static char *w2u(const wch_t *w, size_t n, size_t *blen, size_t **w2b) {
    char *o = malloc(n * 4 + 1);
    size_t *m = w2b ? malloc((n + 1) * sizeof *m) : 0;
    if (!o || (w2b && !m)) { free(o); free(m); return 0; }
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        if (m) m[i] = k;
        size_t r = wcrtomb(o + k, w[i], 0);
        if (r == (size_t)-1) { free(o); free(m); return 0; }
        k += r;
    }
    if (m) m[n] = k;
    o[k] = 0;
    *blen = k;
    if (w2b) *w2b = m;
    return o;
}
static size_t wlen(const wch_t *w) { size_t n = 0; while (w[n]) n++; return n; }
int regwncomp(rx_t *re, const wch_t *pat, size_t len, int flags) {
    size_t bl;
    char *u = w2u(pat, len, &bl, 0);
    if (!u) return 12;                               /* REG_ESPACE / caractere sem codificação */
    int r = regncomp(re, u, bl, flags);
    free(u);
    return r;
}
int regwcomp(rx_t *re, const wch_t *pat, int flags) { return regwncomp(re, pat, wlen(pat), flags); }
int regwcomp_l(rx_t *re, const wch_t *pat, int flags, void *loc) { (void)loc; return regwcomp(re, pat, flags); }
static size_t b2w(const size_t *w2b, size_t n, long long b) {   /* byte -> índice largo (busca binária) */
    size_t lo = 0, hi = n;
    while (lo < hi) { size_t mid = (lo + hi + 1) / 2; if (w2b[mid] <= (size_t)b) lo = mid; else hi = mid - 1; }
    return lo;
}
int regwnexec(const rx_t *re, const wch_t *s, size_t len, size_t nm, rm_t *pm, int ef) {
    size_t bl, *map;
    char *u = w2u(s, len, &bl, &map);
    if (!u) return 12;
    if ((ef & 4 /* REG_STARTEND */) && pm) {
        long long so = pm[0].rm_so, eo = pm[0].rm_eo;
        if (so < 0 || eo < so || (size_t)eo > len) { free(u); free(map); return 16; }   /* REG_INVARG */
        pm[0].rm_so = (long long)map[so]; pm[0].rm_eo = (long long)map[eo];
    }
    int r = regnexec(re, u, bl, nm, pm, ef);
    if (r == 0 && pm) {
        for (size_t i = 0; i < nm; i++) {           /* os grupos que não casaram já vêm com -1 */
            if (pm[i].rm_so >= 0) pm[i].rm_so = (long long)b2w(map, len, pm[i].rm_so);
            if (pm[i].rm_eo >= 0) pm[i].rm_eo = (long long)b2w(map, len, pm[i].rm_eo);
        }
    }
    free(u);
    free(map);
    return r;
}
int regwexec(const rx_t *re, const wch_t *s, size_t nm, rm_t *pm, int ef) { return regwnexec(re, s, wlen(s), nm, pm, ef); }

/* ================================================================== crypt(3): setkey/encrypt (DES de 64 bits) */
static const u8 des_ip[64] = {58,50,42,34,26,18,10,2,60,52,44,36,28,20,12,4,62,54,46,38,30,22,14,6,64,56,48,40,32,24,16,8,
    57,49,41,33,25,17,9,1,59,51,43,35,27,19,11,3,61,53,45,37,29,21,13,5,63,55,47,39,31,23,15,7};
static const u8 des_fp[64] = {40,8,48,16,56,24,64,32,39,7,47,15,55,23,63,31,38,6,46,14,54,22,62,30,37,5,45,13,53,21,61,29,
    36,4,44,12,52,20,60,28,35,3,43,11,51,19,59,27,34,2,42,10,50,18,58,26,33,1,41,9,49,17,57,25};
static const u8 des_e[48] = {32,1,2,3,4,5,4,5,6,7,8,9,8,9,10,11,12,13,12,13,14,15,16,17,16,17,18,19,20,21,20,21,22,23,24,25,
    24,25,26,27,28,29,28,29,30,31,32,1};
static const u8 des_p[32] = {16,7,20,21,29,12,28,17,1,15,23,26,5,18,31,10,2,8,24,14,32,27,3,9,19,13,30,6,22,11,4,25};
static const u8 des_pc1[56] = {57,49,41,33,25,17,9,1,58,50,42,34,26,18,10,2,59,51,43,35,27,19,11,3,60,52,44,36,
    63,55,47,39,31,23,15,7,62,54,46,38,30,22,14,6,61,53,45,37,29,21,13,5,28,20,12,4};
static const u8 des_pc2[48] = {14,17,11,24,1,5,3,28,15,6,21,10,23,19,12,4,26,8,16,7,27,20,13,2,41,52,31,37,47,55,30,40,
    51,45,33,48,44,49,39,56,34,53,46,42,50,36,29,32};
static const u8 des_sh[16] = {1,1,2,2,2,2,2,2,1,2,2,2,2,2,2,1};
static const u8 des_s[8][64] = {
    {14,4,13,1,2,15,11,8,3,10,6,12,5,9,0,7,0,15,7,4,14,2,13,1,10,6,12,11,9,5,3,8,4,1,14,8,13,6,2,11,15,12,9,7,3,10,5,0,15,12,8,2,4,9,1,7,5,11,3,14,10,0,6,13},
    {15,1,8,14,6,11,3,4,9,7,2,13,12,0,5,10,3,13,4,7,15,2,8,14,12,0,1,10,6,9,11,5,0,14,7,11,10,4,13,1,5,8,12,6,9,3,2,15,13,8,10,1,3,15,4,2,11,6,7,12,0,5,14,9},
    {10,0,9,14,6,3,15,5,1,13,12,7,11,4,2,8,13,7,0,9,3,4,6,10,2,8,5,14,12,11,15,1,13,6,4,9,8,15,3,0,11,1,2,12,5,10,14,7,1,10,13,0,6,9,8,7,4,15,14,3,11,5,2,12},
    {7,13,14,3,0,6,9,10,1,2,8,5,11,12,4,15,13,8,11,5,6,15,0,3,4,7,2,12,1,10,14,9,10,6,9,0,12,11,7,13,15,1,3,14,5,2,8,4,3,15,0,6,10,1,13,8,9,4,5,11,12,7,2,14},
    {2,12,4,1,7,10,11,6,8,5,3,15,13,0,14,9,14,11,2,12,4,7,13,1,5,0,15,10,3,9,8,6,4,2,1,11,10,13,7,8,15,9,12,5,6,3,0,14,11,8,12,7,1,14,2,13,6,15,0,9,10,4,5,3},
    {12,1,10,15,9,2,6,8,0,13,3,4,14,7,5,11,10,15,4,2,7,12,9,5,6,1,13,14,0,11,3,8,9,14,15,5,2,8,12,3,7,0,4,10,1,13,11,6,4,3,2,12,9,5,15,10,11,14,1,7,6,0,8,13},
    {4,11,2,14,15,0,8,13,3,12,9,7,5,10,6,1,13,0,11,7,4,9,1,10,14,3,5,12,2,15,8,6,1,4,11,13,12,3,7,14,10,15,6,8,0,5,9,2,6,11,13,8,1,4,10,7,9,5,0,15,14,2,3,12},
    {13,2,8,4,6,15,11,1,10,9,3,14,5,0,12,7,1,15,13,8,10,3,7,4,12,5,6,11,0,14,9,2,7,11,4,1,9,12,14,2,0,6,10,13,15,3,5,8,2,1,14,7,4,10,8,13,15,12,9,0,3,5,6,11}};
static u8 des_ks[16][48];                            /* subchaves do último setkey */
void setkey(const char *key) {
    u8 cd[56];
    for (int i = 0; i < 56; i++) cd[i] = key[des_pc1[i] - 1] & 1;
    for (int r = 0; r < 16; r++) {
        for (int s = 0; s < des_sh[r]; s++) {        /* gira C (0..27) e D (28..55) para a esquerda */
            u8 c0 = cd[0], d0 = cd[28];
            memmove(cd, cd + 1, 27); cd[27] = c0;
            memmove(cd + 28, cd + 29, 27); cd[55] = d0;
        }
        for (int i = 0; i < 48; i++) des_ks[r][i] = cd[des_pc2[i] - 1];
    }
}
void encrypt(char *block, int edflag) {
    u8 lr[64], t[64];
    for (int i = 0; i < 64; i++) lr[i] = block[des_ip[i] - 1] & 1;
    for (int r = 0; r < 16; r++) {
        const u8 *k = des_ks[edflag ? 15 - r : r];
        u8 er[48], f[32], sout[32];
        for (int i = 0; i < 48; i++) er[i] = lr[32 + des_e[i] - 1] ^ k[i];
        for (int s = 0; s < 8; s++) {
            const u8 *b = er + s * 6;
            int row = (b[0] << 1) | b[5], col = (b[1] << 3) | (b[2] << 2) | (b[3] << 1) | b[4];
            int v = des_s[s][row * 16 + col];
            for (int j = 0; j < 4; j++) sout[s * 4 + j] = (v >> (3 - j)) & 1;
        }
        for (int i = 0; i < 32; i++) f[i] = sout[des_p[i] - 1];
        for (int i = 0; i < 32; i++) { u8 l = lr[i]; lr[i] = lr[32 + i]; lr[32 + i] = l ^ f[i]; }
    }
    for (int i = 0; i < 32; i++) { t[i] = lr[32 + i]; t[32 + i] = lr[i]; }   /* R16 L16 */
    for (int i = 0; i < 64; i++) block[i] = (char)t[des_fp[i] - 1];
}

/* ================================================================== wcpcpy/wcpncpy */
wch_t *wcpcpy(wch_t *d, const wch_t *s) { while ((*d = *s++)) d++; return d; }
wch_t *wcpncpy(wch_t *d, const wch_t *s, size_t n) {
    size_t i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    wch_t *end = d + i;
    for (; i < n; i++) d[i] = 0;
    return end;
}
