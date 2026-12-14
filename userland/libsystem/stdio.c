/*
 * mOS libSystem — stdio: FILE (com o prefixo de layout do macOS, para os macros
 * getc_unlocked/putc_unlocked), printf completo, scanf básico e arquivos via syscalls.
 */
#include "sys.h"
#include "libc.h"

#if defined(__x86_64__)
_Static_assert(sizeof(long double) == 16, "x86_64 SysV: long double ocupa 16 bytes no va_arg");
#elif defined(__aarch64__)
_Static_assert(sizeof(long double) == 8, "arm64 Darwin: long double tem o tamanho de double");
#endif

typedef struct { unsigned char *_base; int _size; } sbuf_t;

typedef struct cx_file {
    /* prefixo idêntico ao struct __sFILE do macOS */
    unsigned char *_p;
    int _r, _w;
    short _flags, _file;
    sbuf_t _bf;
    int _lbfsize;
    /* resto do __sFILE (152 bytes), sempre zerado: o gnulib (coreutils) lê _ub/_ur/_flags direto */
    void *_cookie, *_close, *_read, *_seek, *_write;
    sbuf_t _ub;
    void *_extra;
    int _ur;
    unsigned char _ubuf[3], _nbuf[1];
    sbuf_t _lb;
    int _blksize;
    long long _offset;
    /* nosso estado */
    int fd;
    int readable, writable, append;
    int eof, err;
    u8 ubk[32]; int nub;    /* bytes devolvidos por ungetc (pilha; o ungetwc de um caractere UTF-8 põe vários) */
    int bufmode;            /* 0 sem buffer, 1 por linha, 2 total */
    u8 *wbuf; size_t wlen, wcap;
    u8 *rbuf; size_t rpos, rlen;
    int is_static;
    struct cx_file *next;
} FILE;

_Static_assert(__builtin_offsetof(FILE, fd) == 152, "prefixo do FILE deve ter o tamanho do __sFILE do macOS");
static FILE f_stdin, f_stdout, f_stderr;
FILE *__stdinp = &f_stdin, *__stdoutp = &f_stdout, *__stderrp = &f_stderr;
static FILE *open_files;

static void file_init(FILE *f, int fd, int r, int w, int bufmode) {
    memset(f, 0, sizeof *f);
    f->fd = fd;
    f->_file = (short)fd;
    f->readable = r;
    f->writable = w;
    f->bufmode = bufmode;
    f->nub = 0;
}

void cx_stdio_init(void) {
    file_init(&f_stdin, 0, 1, 0, 2);
    file_init(&f_stdout, 1, 0, 1, 1);
    file_init(&f_stderr, 2, 0, 1, 0);
    f_stdin.is_static = f_stdout.is_static = f_stderr.is_static = 1;
}

static int raw_write(int fd, const void *b, size_t n) {
    const u8 *p = b;
    while (n) {
        ssize_t r = write(fd, p, n);
        if (r <= 0) return -1;
        p += r;
        n -= (size_t)r;
    }
    return 0;
}

/* funopen/fropen/fwopen: quando _write/_read estão definidos, o fluxo passa pelos callbacks (cookie),
 * como no __sFILE do macOS; senão vai direto no descritor f->fd. */
typedef int (*cx_readfn)(void *, char *, int);
typedef int (*cx_writefn)(void *, const char *, int);
typedef long long (*cx_seekfn)(void *, long long, int);
typedef int (*cx_closefn)(void *);
static int stream_write(FILE *f, const void *b, size_t n) {
    if (f->_write) {
        const u8 *p = b;
        while (n) {
            int chunk = n > 0x7fffffff ? 0x7fffffff : (int)n;
            int r = ((cx_writefn)f->_write)(f->_cookie, (const char *)p, chunk);
            if (r <= 0) return -1;
            p += r; n -= (size_t)r;
        }
        return 0;
    }
    return raw_write(f->fd, b, n);
}
static ssize_t stream_read(FILE *f, void *b, size_t n) {
    if (f->_read) {
        int chunk = n > 0x7fffffff ? 0x7fffffff : (int)n;
        return ((cx_readfn)f->_read)(f->_cookie, (char *)b, chunk);
    }
    return read(f->fd, b, n);
}

int fflush(FILE *f) {
    if (!f) { cx_stdio_flush_all(); return 0; }
    if (f->wlen) {
        int r = stream_write(f, f->wbuf, f->wlen);
        f->wlen = 0;
        if (r < 0) { f->err = 1; f->_flags |= 0x40; return -1; }
    }
    return 0;
}

void cx_stdio_flush_all(void) {
    fflush(&f_stdout);
    fflush(&f_stderr);
    for (FILE *f = open_files; f; f = f->next) fflush(f);
}

static int put_bytes(FILE *f, const void *data, size_t n) {
    if (!f->writable) { f->err = 1; f->_flags |= 0x40; cx_errno = CX_EBADF; return -1; }
    if (f->bufmode == 0) return stream_write(f, data, n) < 0 ? (f->err = 1, f->_flags |= 0x40, -1) : 0;
    if (f->wlen + n > f->wcap) {
        if (fflush(f) < 0) return -1;
        if (n >= 4096) return stream_write(f, data, n) < 0 ? (f->err = 1, f->_flags |= 0x40, -1) : 0;
        if (!f->wbuf) { f->wbuf = malloc(4096); f->wcap = f->wbuf ? 4096 : 0; if (!f->wbuf) return stream_write(f, data, n); }
    }
    memcpy(f->wbuf + f->wlen, data, n);
    f->wlen += n;
    if (f->bufmode == 1 && memchr(data, '\n', n)) return fflush(f);
    return 0;
}

static int fill(FILE *f) {
    if (!f->readable) { f->err = 1; f->_flags |= 0x40; return -1; }
    if (f == &f_stdin) fflush(&f_stdout);
    if (!f->rbuf) { f->rbuf = malloc(4096); if (!f->rbuf) return -1; }
    ssize_t r = stream_read(f, f->rbuf, 4096);
    if (r < 0) { f->err = 1; f->_flags |= 0x40; return -1; }
    if (r == 0) { f->eof = 1; f->_flags |= 0x20; return -1; }
    f->rpos = 0;
    f->rlen = (size_t)r;
    return 0;
}

int fgetc(FILE *f) {
    if (f->nub) return f->ubk[--f->nub];
    if (f->rpos >= f->rlen && fill(f) < 0) return -1;
    return f->rbuf[f->rpos++];
}
int getc(FILE *f) { return fgetc(f); }
int getc_unlocked(FILE *f) { return fgetc(f); }
int getchar(void) { return fgetc(__stdinp); }
int getchar_unlocked(void) { return fgetc(__stdinp); }
int ungetc(int c, FILE *f) {
    if (c < 0 || f->nub >= (int)sizeof f->ubk) return -1;
    f->ubk[f->nub++] = (u8)c; f->eof = 0; f->_flags &= ~0x20;
    return (u8)c;
}
/* para o stdio largo (fgetwc/fputwc/ungetwc em libc_wstdio.c): marca o erro do fluxo, como o __SERR do macOS */
void cx_stdio_seterr(FILE *f) { f->err = 1; f->_flags |= 0x40; }

/* usados pelos macros do <stdio.h> do macOS (__sgetc/__sputc) */
int __srget(FILE *f) { f->_r = 0; return fgetc(f); }
int __swbuf(int c, FILE *f) { f->_w = 0; u8 b = (u8)c; return put_bytes(f, &b, 1) < 0 ? -1 : (u8)c; }

int fputc(int c, FILE *f) { u8 b = (u8)c; return put_bytes(f, &b, 1) < 0 ? -1 : (u8)c; }
int putc(int c, FILE *f) { return fputc(c, f); }
int putc_unlocked(int c, FILE *f) { return fputc(c, f); }
int putchar(int c) { return fputc(c, __stdoutp); }
int putchar_unlocked(int c) { return fputc(c, __stdoutp); }
int fputs(const char *s, FILE *f) { return put_bytes(f, s, strlen(s)) < 0 ? -1 : 0; }
int puts(const char *s) { if (fputs(s, __stdoutp) < 0) return -1; return fputc('\n', __stdoutp) < 0 ? -1 : 0; }

size_t fwrite(const void *p, size_t sz, size_t n, FILE *f) {
    if (!sz || !n) return 0;
    return put_bytes(f, p, sz * n) < 0 ? 0 : n;
}

size_t fread(void *p, size_t sz, size_t n, FILE *f) {
    size_t want = sz * n, got = 0;
    u8 *o = p;
    if (!want) return 0;
    while (f->nub && got < want) o[got++] = f->ubk[--f->nub];
    while (got < want) {
        if (f->rpos >= f->rlen && fill(f) < 0) break;
        size_t k = f->rlen - f->rpos;
        if (k > want - got) k = want - got;
        memcpy(o + got, f->rbuf + f->rpos, k);
        f->rpos += k;
        got += k;
    }
    return got / sz;
}

char *fgets(char *s, int n, FILE *f) {
    int i = 0;
    if (n <= 0) return 0;
    while (i < n - 1) {
        int c = fgetc(f);
        if (c < 0) break;
        s[i++] = (char)c;
        if (c == '\n') break;
    }
    if (!i) return 0;
    s[i] = 0;
    return s;
}

ssize_t getdelim(char **line, size_t *cap, int delim, FILE *f) {
    size_t n = 0;
    if (!*line || !*cap) { *cap = 128; *line = malloc(*cap); if (!*line) return -1; }
    for (;;) {
        int c = fgetc(f);
        if (c < 0) break;
        if (n + 2 > *cap) { char *nl = realloc(*line, *cap * 2); if (!nl) return -1; *line = nl; *cap *= 2; }
        (*line)[n++] = (char)c;
        if (c == delim) break;
    }
    if (!n) return -1;
    (*line)[n] = 0;
    return (ssize_t)n;
}
ssize_t getline(char **line, size_t *cap, FILE *f) { return getdelim(line, cap, '\n', f); }

int feof(FILE *f) { return f->eof; }
int ferror(FILE *f) { return f->err; }
void clearerr(FILE *f) { f->eof = f->err = 0; f->_flags &= ~0x60; }   /* __SEOF|__SERR: os macros feof_unlocked/ferror_unlocked do macOS leem _flags */
int fileno(FILE *f) { return f->fd; }
int setvbuf(FILE *f, char *buf, int mode, size_t size) { (void)buf; (void)size; fflush(f); f->bufmode = mode == 2 ? 0 : mode == 1 ? 1 : 2; return 0; }
void setbuf(FILE *f, char *buf) { setvbuf(f, buf, buf ? 0 : 2, 0); }
void setlinebuf(FILE *f) { setvbuf(f, 0, 1, 0); }
void flockfile(FILE *f) { (void)f; }
void funlockfile(FILE *f) { (void)f; }

FILE *fdopen(int fd, const char *mode) {
    FILE *f = malloc(sizeof *f);
    if (!f) return 0;
    int plus = strchr(mode, '+') != 0;
    file_init(f, fd, mode[0] == 'r' || plus, mode[0] != 'r' || plus, 2);
    f->append = mode[0] == 'a';
    f->next = open_files;
    open_files = f;
    return f;
}

FILE *fopen(const char *path, const char *mode) {
    int plus = strchr(mode, '+') != 0, flags;
    if (mode[0] == 'r') flags = plus ? MAC_O_RDWR : 0;
    else if (mode[0] == 'w') flags = (plus ? MAC_O_RDWR : MAC_O_WRONLY) | MAC_O_CREAT | MAC_O_TRUNC;
    else if (mode[0] == 'a') flags = (plus ? MAC_O_RDWR : MAC_O_WRONLY) | MAC_O_CREAT | MAC_O_APPEND;
    else { cx_errno = CX_EINVAL; return 0; }
    if (strchr(mode, 'x')) flags |= MAC_O_EXCL;
    int fd = open(path, flags, 0644);
    if (fd < 0) return 0;
    FILE *f = fdopen(fd, mode);
    if (!f) close(fd);
    return f;
}

int fclose(FILE *f) {
    if (!f) return -1;
    int r = fflush(f);
    if (f->is_static) return r;
    if (f->_close) { if (((cx_closefn)f->_close)(f->_cookie) < 0) r = -1; }   /* stream de funopen */
    else if (f->fd >= 0) close(f->fd);
    for (FILE **pp = &open_files; *pp; pp = &(*pp)->next)
        if (*pp == f) { *pp = f->next; break; }
    free(f->wbuf);
    free(f->rbuf);
    free(f);
    return r;
}

FILE *freopen(const char *path, const char *mode, FILE *f) {
    if (f) fclose(f);
    return path ? fopen(path, mode) : 0;
}

int fseeko(FILE *f, off_t off, int wh) {
    fflush(f);
    if (wh == 1) off -= (off_t)(f->rlen - f->rpos) + f->nub;
    f->rpos = f->rlen = 0;
    f->nub = 0;
    if (f->_seek) { if (((cx_seekfn)f->_seek)(f->_cookie, off, wh) < 0) return -1; }   /* stream de funopen */
    else if (lseek(f->fd, off, wh) < 0) return -1;
    f->eof = 0; f->_flags &= ~0x20;
    return 0;
}
/* funopen(cookie, readfn, writefn, seekfn, closefn): fluxo com callbacks (BSD). readfn/writefn 0 = sem
 * aquele sentido; precisa de ao menos um. fseek/ftell usam seekfn se dado. */
FILE *funopen(const void *cookie,
              int (*readfn)(void *, char *, int),
              int (*writefn)(void *, const char *, int),
              long long (*seekfn)(void *, long long, int),
              int (*closefn)(void *)) {
    if (!readfn && !writefn) { cx_errno = CX_EINVAL; return 0; }
    FILE *f = malloc(sizeof *f);
    if (!f) return 0;
    file_init(f, -1, readfn != 0, writefn != 0, 2);
    f->_cookie = (void *)cookie;
    f->_read = (void *)readfn;
    f->_write = (void *)writefn;
    f->_seek = (void *)seekfn;
    f->_close = (void *)closefn;
    f->next = open_files;
    open_files = f;
    return f;
}
int fseek(FILE *f, long off, int wh) { return fseeko(f, off, wh); }
off_t ftello(FILE *f) {
    off_t p = lseek(f->fd, 0, 1);
    if (p < 0) return -1;
    return p - (off_t)(f->rlen - f->rpos) - f->nub + (off_t)f->wlen;
}
long ftell(FILE *f) { return ftello(f); }
void rewind(FILE *f) { fseek(f, 0, 0); clearerr(f); }
int fgetpos(FILE *f, long *pos) { *pos = ftell(f); return *pos < 0 ? -1 : 0; }
int fsetpos(FILE *f, const long *pos) { return fseek(f, *pos, 0); }

void perror(const char *s) {
    if (s && *s) cx_fdprintf(2, "%s: %s\n", s, strerror(cx_errno));
    else cx_fdprintf(2, "%s\n", strerror(cx_errno));
}

/* ================================================================ formatação */
typedef struct {
    void (*put)(void *ctx, const char *s, size_t n);
    void *ctx;
    size_t total;
} sink_t;

static void emit(sink_t *k, const char *s, size_t n) { if (n) { k->put(k->ctx, s, n); k->total += n; } }
static void pad(sink_t *k, char c, int n) { char b[32]; memset(b, c, sizeof b); while (n > 0) { int m = n > 32 ? 32 : n; emit(k, b, (size_t)m); n -= m; } }

/* ---- %f %e %g %a: o fmt_fp do musl (MIT, userland/third_party/musl/src/stdio/fmt_fp.c), com dígitos exatos em
 * qualquer precisão e o long double inteiro (80 bits no x86_64). Aqui ficam o FILE (o sink), out, pad e as
 * constantes que ele espera. */
#define LDBL_MANT_DIG __LDBL_MANT_DIG__
#define LDBL_MAX_EXP __LDBL_MAX_EXP__
#define LDBL_EPSILON __LDBL_EPSILON__
#define INT_MAX __INT_MAX__
#define ULONG_MAX __LONG_MAX__ * 2UL + 1UL
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define ALT_FORM (1U << ('#' - ' '))
#define ZERO_PAD (1U << ('0' - ' '))
#define LEFT_ADJ (1U << ('-' - ' '))
#define PAD_POS (1U << (' ' - ' '))
#define MARK_POS (1U << ('+' - ' '))
#define signbit(x) __builtin_signbit(x)
#define isfinite(x) __builtin_isfinite(x)
long double frexpl(long double, int *);
long double scalbnl(long double, int);
static void mfp_out(sink_t *k, const char *s, size_t l) { emit(k, s, l); }
static void mfp_pad(sink_t *k, char c, int w, int l, int fl) {
    if (fl & (LEFT_ADJ | ZERO_PAD) || l >= w) return;
    pad(k, c, w - l);
}
#define FILE sink_t
#define out mfp_out
#define pad mfp_pad
#include "../third_party/musl/src/stdio/fmt_fp.c"
#undef pad
#undef out
#undef FILE

/* %a de double como a libc do macOS (o __hdtoa do FreeBSD): primeiro dígito 1, 13 dígitos hexadecimais depois do
 * ponto, e com precisão menor o corte arredonda para cima só se o primeiro dígito cortado passa de 8, ou é 8 e o
 * seguinte é ímpar (a regra do dorounding de lá, conferida contra o macOS no teste de host). O vai-um não renormaliza:
 * 0x1.fffp+1023 com %.3a vira 0x2.000p+1023. */
static void fmt_a_mac(sink_t *k, double y, int w, int p, int fl, int t) {
    int neg = __builtin_signbit(y), e2;
    if (neg) y = -y;
    double m = __builtin_frexp(y, &e2) * 2;                     /* [1, 2) */
    e2--;
    u64 fr = (u64)__builtin_scalbn(m - 1, 52);                  /* os 52 bits depois do 1 */
    unsigned char d[16];
    d[0] = 1;
    for (int i = 0; i < 13; i++) d[1 + i] = (unsigned char)((fr >> (48 - 4 * i)) & 15);
    d[14] = d[15] = 0;
    int nd;                                                      /* dígitos depois do ponto */
    if (p < 0) { nd = 13; while (nd > 0 && !d[nd]) nd--; }
    else if (p < 13) {
        nd = p;
        if (d[nd + 1] > 8 || (d[nd + 1] == 8 && (d[nd + 2] & 1))) {
            int i = nd;
            while (i > 0 && d[i] == 15) d[i--] = 0;
            d[i]++;
        }
    } else nd = 13;
    int extra0 = p > 13 ? p - 13 : 0;
    char buf[64], ebuf[16];
    int n = 0;
    const char *xd = (t & 32) ? "0123456789abcdef" : "0123456789ABCDEF";
    buf[n++] = xd[d[0]];
    if (nd || extra0 || (fl & ALT_FORM)) buf[n++] = '.';
    for (int i = 1; i <= nd; i++) buf[n++] = xd[d[i]];
    int en = cx_snprintf(ebuf, sizeof ebuf, "%c%c%d", (t & 32) ? 'p' : 'P', e2 < 0 ? '-' : '+', e2 < 0 ? -e2 : e2);
    char sg = neg ? '-' : (fl & MARK_POS) ? '+' : (fl & PAD_POS) ? ' ' : 0;
    int l = (sg ? 1 : 0) + 2 + n + extra0 + en;
    if (!(fl & (LEFT_ADJ | ZERO_PAD)) && w > l) pad(k, ' ', w - l);
    if (sg) emit(k, &sg, 1);
    emit(k, (t & 32) ? "0x" : "0X", 2);
    if ((fl & ZERO_PAD) && w > l) pad(k, '0', w - l);
    emit(k, buf, (size_t)n);
    pad(k, '0', extra0);
    emit(k, ebuf, (size_t)en);
    if ((fl & LEFT_ADJ) && w > l) pad(k, ' ', w - l);
}

/* ---- LC_NUMERIC no printf (como a libc do macOS, conferido por tools/numlocale_hosttest.sh): o ponto decimal de
 * %f/%e/%g/%a é o decimal_point do locale da thread (as variantes _l trocam o locale da thread durante a chamada, em
 * libc_locale_l.c), e a flag ' agrupa a parte inteira de %d/%i/%u/%o e de %f/%F/%g/%G com o thousands_sep e o
 * grouping (o último grupo se repete; CHAR_MAX encerra). A largura e a precisão contam bytes, com os separadores. */
typedef struct {
    char *decimal_point, *thousands_sep, *grouping;
} lc_num_t;
lc_num_t *localeconv(void);
static size_t lc_len(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
static int grp_ok(const char *ts, const char *g) { return ts && *ts && g && g[0] > 0 && g[0] != 127; }

/* agrupamento à moda do __ultoa/vfprintf da BSD: lead dígitos à esquerda, depois nseps grupos que andam no grouping
 * e nrepeats repetições do último */
typedef struct { int lead, nseps, nrepeats; const char *g; } grp_t;
static grp_t grp_plan(int ndig, const char *g) {
    grp_t p = {ndig, 0, 0, g};
    while (*p.g != 127) {
        if (p.lead <= *p.g) break;
        p.lead -= *p.g;
        if (p.g[1]) { p.nseps++; p.g++; } else p.nrepeats++;
    }
    return p;
}

typedef struct {
    int st;                 /* passada 1: conta */
    size_t len;
    int dot, nint;
    int pre;
} fpc_t;
static void fpc_put(void *ctx, const char *s, size_t n) {
    fpc_t *c = ctx;
    for (size_t i = 0; i < n; i++, c->len++) {
        char ch = s[i];
        if (ch == '.') c->dot = 1;
        if ((int)c->len < c->pre) continue;
        if (c->st == 0 && ch >= '0' && ch <= '9') c->nint++;
        else c->st = 1;
    }
}
typedef struct {
    sink_t *k;
    size_t pos;
    int pre, zeros, nint, di;
    const char *dp, *ts;
    size_t dpl, tsl;
    grp_t p;
    int rest, grp;          /* dígitos que faltam no grupo corrente; agrupa? */
} fpt_t;
static void fpt_put(void *ctx, const char *s, size_t n) {
    fpt_t *t = ctx;
    for (size_t i = 0; i < n; i++, t->pos++) {
        char ch = s[i];
        if ((int)t->pos == t->pre && t->zeros) { pad(t->k, '0', t->zeros); t->zeros = 0; }
        if (ch == '.') { emit(t->k, t->dp, t->dpl); continue; }
        if (t->grp && (int)t->pos >= t->pre && t->di < t->nint) {
            if (t->di > 0 && t->rest == 0) {
                emit(t->k, t->ts, t->tsl);
                if (t->p.nrepeats > 0) t->p.nrepeats--;
                else { t->p.g--; t->p.nseps--; }
                t->rest = *t->p.g;
            }
            t->di++;
            t->rest--;
        }
        emit(t->k, &ch, 1);
    }
}
/* um %f/%e/%g/%a finito com o locale: passada 1 conta, passada 2 escreve com o radix, os separadores e a largura */
static void fmt_fp_loc(sink_t *k, long double v, int w, int p, int fl, int t, int mac_a, int group, lc_num_t *lc) {
    int base_fl = fl & ~(LEFT_ADJ | ZERO_PAD);
    int pre = (signbit(v) || (fl & (MARK_POS | PAD_POS))) ? 1 : 0;
    if ((t | 32) == 'a') pre += 2;
    fpc_t c = {0, 0, 0, 0, pre};
    sink_t kc = {fpc_put, &c, 0};
    if (mac_a) fmt_a_mac(&kc, (double)v, 0, p, base_fl, t); else fmt_fp(&kc, v, 0, p, base_fl, t);
    int g = group && (t | 32) != 'e' && (t | 32) != 'a' && grp_ok(lc->thousands_sep, lc->grouping) && c.nint > 0;
    fpt_t tr = {k, 0, pre, 0, c.nint, 0, lc->decimal_point, lc->thousands_sep, lc_len(lc->decimal_point),
                lc_len(lc->thousands_sep), {0, 0, 0, 0}, 0, g};
    size_t total = c.len - (size_t)c.dot + (c.dot ? tr.dpl : 0);
    if (g) {
        tr.p = grp_plan(c.nint, lc->grouping);
        tr.rest = tr.p.lead;
        total += (size_t)(tr.p.nseps + tr.p.nrepeats) * tr.tsl;
    }
    int padn = w > (int)total ? w - (int)total : 0;
    if (!(fl & (LEFT_ADJ | ZERO_PAD))) pad(k, ' ', padn);
    if (fl & ZERO_PAD) tr.zeros = padn;
    sink_t kt = {fpt_put, &tr, 0};
    if (mac_a) fmt_a_mac(&kt, (double)v, 0, p, base_fl, t); else fmt_fp(&kt, v, 0, p, base_fl, t);
    if (tr.zeros) pad(k, '0', tr.zeros);
    if (fl & LEFT_ADJ) pad(k, ' ', padn);
}

/* um ponto de código em UTF-8 (inválido vira U+FFFD) */
static int fmt_utf8(u32 c, char *o) {
    if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) c = 0xFFFD;
    if (c < 0x80) { o[0] = (char)c; return 1; }
    if (c < 0x800) { o[0] = (char)(0xC0 | c >> 6); o[1] = (char)(0x80 | (c & 63)); return 2; }
    if (c < 0x10000) { o[0] = (char)(0xE0 | c >> 12); o[1] = (char)(0x80 | ((c >> 6) & 63)); o[2] = (char)(0x80 | (c & 63)); return 3; }
    o[0] = (char)(0xF0 | c >> 18); o[1] = (char)(0x80 | ((c >> 12) & 63)); o[2] = (char)(0x80 | ((c >> 6) & 63)); o[3] = (char)(0x80 | (c & 63));
    return 4;
}
/* dígitos de u na base, da esquerda para a direita, em o (>= 160 bytes); com group, os separadores do locale entram
 * como no __ultoa da BSD: depois de cada grupo completo, se ainda houver dígito */
static int int_digits(char *o, u64 u, unsigned base, const char *dig, int group, int lead0) {
    char t[160];
    int n = 0;
    const char *ts = 0, *g = 0;
    size_t tsl = 0;
    if (group) {
        lc_num_t *lc = localeconv();
        if (lc && grp_ok(lc->thousands_sep, lc->grouping)) { ts = lc->thousands_sep; g = lc->grouping; tsl = lc_len(ts); }
        if (tsl > 8) tsl = 8;
    }
    int nd = 0;
    /* lead0: o '0' do %#o entra como dígito (e no agrupamento, como no macOS: "0.361.100") */
    do {
        t[n++] = u || !lead0 ? dig[u % base] : '0';
        if (!u) lead0 = 0;
        nd++;
        u /= base;
        if (g && (u || lead0) && *g != 127 && nd == *g) {
            for (size_t i = tsl; i-- > 0; ) t[n++] = ts[i];
            nd = 0;
            if (g[1]) g++;
        }
    } while (u || lead0);
    for (int i = 0; i < n; i++) o[i] = t[n - 1 - i];
    return n;
}

static void format_core(sink_t *k, const char *f, va_list ap) {
    for (; *f; f++) {
        if (*f != '%') {
            const char *s = f;
            while (f[1] && f[1] != '%') f++;
            emit(k, s, (size_t)(f - s + 1));
            continue;
        }
        f++;
        int left = 0, plus = 0, space = 0, alt = 0, zero = 0, width = -1, prec = -1, lng = 0, ldbl = 0, group = 0;
        for (;; f++) {
            if (*f == '-') left = 1;
            else if (*f == '+') plus = 1;
            else if (*f == ' ') space = 1;
            else if (*f == '#') alt = 1;
            else if (*f == '0') zero = 1;
            else if (*f == '\'') group = 1;
            else break;
        }
        if (*f == '*') { width = va_arg(ap, int); if (width < 0) { left = 1; width = -width; } f++; }
        else { width = 0; while (isdigit((u8)*f)) width = width * 10 + (*f++ - '0'); }
        if (*f == '.') {
            f++;
            if (*f == '*') { prec = va_arg(ap, int); f++; }
            else { prec = 0; while (isdigit((u8)*f)) prec = prec * 10 + (*f++ - '0'); }
        }
        for (;; f++) {
            if (*f == 'h') lng--;
            else if (*f == 'l') lng++;
            else if (*f == 'L') { ldbl = 1; lng = 2; }   /* %Lf: long double, não long long */
            else if (*f == 'q' || *f == 'j') lng = 2;
            else if (*f == 'z' || *f == 't') lng = 1;
            else break;
        }
        char c = *f;
        char buf[512];
        char wtmp[2048];                                   /* %ls convertido para UTF-8 */
        const char *s = buf;
        int len = 0;
        char sign = 0;
        const char *prefix = "";
        int pz = 0;                                        /* zeros da precisão, antes dos dígitos */
        switch (c) {
        case 'd': case 'i': {
            i64 v = lng >= 1 ? va_arg(ap, i64) : va_arg(ap, int);
            if (lng == -1) v = (short)v;
            if (lng <= -2) v = (signed char)v;
            u64 u = v < 0 ? (u64)(-(v + 1)) + 1 : (u64)v;
            if (v < 0) sign = '-'; else if (plus) sign = '+'; else if (space) sign = ' ';
            len = int_digits(buf, u, 10, "0123456789", group, 0);
            if (prec == 0 && v == 0) len = 0;
            if (prec > len) pz = prec - len;
            if (prec >= 0) zero = 0;
            break;
        }
        case 'u': case 'x': case 'X': case 'o': case 'p': case 'b': {
            u64 u;
            if (c == 'p') { u = (u64)va_arg(ap, void *); alt = 1; c = 'x'; prefix = "0x"; }
            else {
                u = lng >= 1 ? va_arg(ap, u64) : va_arg(ap, unsigned);
                if (lng == -1) u = (unsigned short)u;
                if (lng <= -2) u = (unsigned char)u;
            }
            unsigned base = c == 'o' ? 8 : c == 'u' ? 10 : c == 'b' ? 2 : 16;
            const char *dig = c == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
            u64 orig = u;
            /* a flag ' agrupa %u e, como no macOS, também %o; %x e %X não */
            len = int_digits(buf, u, base, dig, group && (base == 10 || base == 8), alt && c == 'o' && orig);
            if (prec == 0 && orig == 0) len = 0;
            if (prec > len) pz = prec - len;
            if (alt && c == 'o' && !pz && len == 0) pz = 1;
            if (alt && orig && base == 16 && !*prefix) prefix = c == 'X' ? "0X" : "0x";
            if (prec >= 0) zero = 0;
            break;
        }
        case 'c': case 'C':
            if (c == 'C' || lng >= 1) {                  /* %lc / %C: wint_t (UTF-32) vira UTF-8 */
                len = fmt_utf8((u32)va_arg(ap, int), buf);
                break;
            }
            buf[0] = (char)va_arg(ap, int);
            len = 1;
            break;
        case 's': case 'S':
            if (c == 'S' || lng >= 1) {                  /* %ls / %S: wchar_t * (4 bytes no macOS); a precisão conta bytes */
                const int *ws = va_arg(ap, const int *);
                if (!ws) { s = "(null)"; len = (int)(prec >= 0 ? strnlen(s, (size_t)prec) : strlen(s)); zero = 0; break; }
                size_t o = 0;
                for (; *ws && o + 4 < sizeof wtmp; ws++) {
                    char e[4];
                    int k2 = fmt_utf8((u32)*ws, e);
                    if (prec >= 0 && (int)(o + (size_t)k2) > prec) break;
                    memcpy(wtmp + o, e, (size_t)k2);
                    o += (size_t)k2;
                }
                wtmp[o] = 0;
                s = wtmp;
                len = (int)o;
                zero = 0;
                break;
            }
            s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            len = (int)(prec >= 0 ? strnlen(s, (size_t)prec) : strlen(s));
            zero = 0;
            break;
        case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A': {
            /* %Lf consome long double (16 bytes alinhados a 16 no x86_64; 8 no arm64) e formata com todos os bits */
            long double v = ldbl ? va_arg(ap, long double) : (long double)va_arg(ap, double);
            int fl = (alt ? ALT_FORM : 0) | (left ? LEFT_ADJ : zero ? ZERO_PAD : 0) | (space ? PAD_POS : 0) | (plus ? MARK_POS : 0);
            if (v != v) {                            /* a libc do macOS escreve "nan" sem sinal, nem com '+' ou ' ' */
                v = __builtin_nanl("");
                fl &= ~(MARK_POS | PAD_POS);
                fmt_fp(k, v, width, prec, (int)fl, c);
                continue;
            }
            int mac_a = (c | 32) == 'a' && (!ldbl || LDBL_MANT_DIG == 53) && v != 0;
            if (v - v == 0) {                        /* finito: radix e agrupamento do locale */
                lc_num_t *lc = localeconv();
                if (lc && ((lc->decimal_point[0] != '.' || lc->decimal_point[1]) ||
                           (group && grp_ok(lc->thousands_sep, lc->grouping)))) {
                    fmt_fp_loc(k, v, width, prec, (int)fl, c, mac_a, group, lc);
                    continue;
                }
            } else mac_a = 0;
            if (mac_a) fmt_a_mac(k, (double)v, width, prec, (int)fl, c);
            else fmt_fp(k, v, width, prec, (int)fl, c);
            continue;
        }
        case '@': {                                  /* objeto Objective-C: [obj description] */
            extern const char *cx_describe(void *o) __attribute__((weak));
            void *o = va_arg(ap, void *);
            s = cx_describe ? cx_describe(o) : "(objeto)";
            len = (int)(prec >= 0 ? strnlen(s, (size_t)prec) : strlen(s));
            zero = 0;
            break;
        }
        case 'n': {
            int *p = va_arg(ap, int *);
            if (p) *p = (int)k->total;
            continue;
        }
        case '%':
            buf[0] = '%';
            len = 1;
            break;
        default:
            buf[0] = '%';
            buf[1] = c;
            len = c ? 2 : 1;
            if (!c) f--;
            break;
        }
        int extra = (sign ? 1 : 0) + (int)strlen(prefix) + pz;
        int padn = width > len + extra ? width - len - extra : 0;
        if (!left && !zero) pad(k, ' ', padn);
        if (sign) emit(k, &sign, 1);
        emit(k, prefix, strlen(prefix));
        if (!left && zero) pad(k, '0', padn);
        pad(k, '0', pz);
        emit(k, s, (size_t)len);
        if (left) pad(k, ' ', padn);
    }
}

/* destinos */
static void put_file(void *ctx, const char *s, size_t n) { put_bytes((FILE *)ctx, s, n); }
typedef struct { char *buf; size_t cap, len; } strbuf_t;
static void put_str(void *ctx, const char *s, size_t n) {
    strbuf_t *b = ctx;
    for (size_t i = 0; i < n; i++) { if (b->len + 1 < b->cap) b->buf[b->len] = s[i]; b->len++; }
}
static void put_dyn(void *ctx, const char *s, size_t n) {
    strbuf_t *b = ctx;
    if (!b->buf) return;
    if (b->len + n + 1 > b->cap) {
        size_t nc = (b->len + n + 1) * 2;
        char *nb = realloc(b->buf, nc);
        if (!nb) { free(b->buf); b->buf = 0; return; }
        b->buf = nb;
        b->cap = nc;
    }
    memcpy(b->buf + b->len, s, n);
    b->len += n;
}
typedef struct { int fd; char buf[256]; size_t n; } fdbuf_t;
static void put_fd(void *ctx, const char *s, size_t n) {
    fdbuf_t *b = ctx;
    for (size_t i = 0; i < n; i++) {
        if (b->n == sizeof b->buf) { write(b->fd, b->buf, b->n); b->n = 0; }
        b->buf[b->n++] = s[i];
    }
}

int vfprintf(FILE *f, const char *fmt, va_list ap) {
    sink_t k = {put_file, f, 0};
    format_core(&k, fmt, ap);
    return f->err ? -1 : (int)k.total;
}
int vprintf(const char *fmt, va_list ap) { return vfprintf(__stdoutp, fmt, ap); }
int vsnprintf(char *buf, size_t n, const char *fmt, va_list ap) {
    strbuf_t b = {buf, n, 0};
    sink_t k = {put_str, &b, 0};
    format_core(&k, fmt, ap);
    if (n) buf[b.len < n ? b.len : n - 1] = 0;
    return (int)k.total;
}
int vsprintf(char *buf, const char *fmt, va_list ap) { return vsnprintf(buf, (size_t)-1 >> 1, fmt, ap); }
int vasprintf(char **out, const char *fmt, va_list ap) {
    strbuf_t b = {malloc(64), 64, 0};
    sink_t k = {put_dyn, &b, 0};
    format_core(&k, fmt, ap);
    if (!b.buf) { *out = 0; return -1; }
    b.buf[b.len] = 0;
    *out = b.buf;
    return (int)b.len;
}
int vdprintf(int fd, const char *fmt, va_list ap) {
    fdbuf_t b = {fd, {0}, 0};
    sink_t k = {put_fd, &b, 0};
    format_core(&k, fmt, ap);
    if (b.n) write(fd, b.buf, b.n);
    return (int)k.total;
}

int printf(const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vprintf(fmt, ap); va_end(ap); return r; }
int fprintf(FILE *f, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vfprintf(f, fmt, ap); va_end(ap); return r; }
int sprintf(char *b, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vsprintf(b, fmt, ap); va_end(ap); return r; }
int snprintf(char *b, size_t n, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vsnprintf(b, n, fmt, ap); va_end(ap); return r; }
int asprintf(char **o, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vasprintf(o, fmt, ap); va_end(ap); return r; }
int dprintf(int fd, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vdprintf(fd, fmt, ap); va_end(ap); return r; }

/* variantes "_chk" do _FORTIFY_SOURCE */
static void ovf(void) { cx_puts_fd(2, "detected buffer overflow\n"); abort(); }
int __vsnprintf_chk(char *b, size_t n, int flag, size_t sl, const char *fmt, va_list ap) { (void)flag; if (n > sl) ovf(); return vsnprintf(b, n, fmt, ap); }
int __vsprintf_chk(char *b, int flag, size_t sl, const char *fmt, va_list ap) {
    (void)flag;
    va_list c;
    va_copy(c, ap);
    int need = vsnprintf(0, 0, fmt, c);
    va_end(c);
    if ((size_t)need >= sl) ovf();
    return vsnprintf(b, sl, fmt, ap);
}
int __snprintf_chk(char *b, size_t n, int flag, size_t sl, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = __vsnprintf_chk(b, n, flag, sl, fmt, ap); va_end(ap); return r; }
int __sprintf_chk(char *b, int flag, size_t sl, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = __vsprintf_chk(b, flag, sl, fmt, ap); va_end(ap); return r; }

int cx_snprintf(char *b, size_t n, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vsnprintf(b, n, fmt, ap); va_end(ap); return r; }
int cx_fdprintf(int fd, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vdprintf(fd, fmt, ap); va_end(ap); return r; }
void cx_puts_fd(int fd, const char *s) { write(fd, s, strlen(s)); }

/* err.h */
extern const char *__progname;
void *cx_err_file;                                   /* destino e gancho de saída do err(3); quem os muda é o */
void (*cx_err_exit)(int);                            /* err_set_file / err_set_exit(_b) de libc_onda14.c */
static void vwarn_impl(int with_errno, const char *fmt, va_list ap) {
    int e = cx_errno;
    FILE *o = cx_err_file ? (FILE *)cx_err_file : __stderrp;
    fflush(__stdoutp);
    fprintf(o, "%s: ", __progname);
    if (fmt) vfprintf(o, fmt, ap);
    if (with_errno) fprintf(o, "%s%s", fmt ? ": " : "", strerror(e));
    fputc('\n', o);
}
#define ERR_EXIT(ev) do { if (cx_err_exit) cx_err_exit(ev); exit(ev); } while (0)
void vwarn(const char *fmt, va_list ap) { vwarn_impl(1, fmt, ap); }
void vwarnx(const char *fmt, va_list ap) { vwarn_impl(0, fmt, ap); }
void warn(const char *fmt, ...) { va_list ap; va_start(ap, fmt); vwarn_impl(1, fmt, ap); va_end(ap); }
void warnx(const char *fmt, ...) { va_list ap; va_start(ap, fmt); vwarn_impl(0, fmt, ap); va_end(ap); }
__attribute__((noreturn)) void verr(int ev, const char *fmt, va_list ap) { vwarn_impl(1, fmt, ap); ERR_EXIT(ev); }
__attribute__((noreturn)) void verrx(int ev, const char *fmt, va_list ap) { vwarn_impl(0, fmt, ap); ERR_EXIT(ev); }
__attribute__((noreturn)) void err(int ev, const char *fmt, ...) { va_list ap; va_start(ap, fmt); vwarn_impl(1, fmt, ap); va_end(ap); ERR_EXIT(ev); }
__attribute__((noreturn)) void errx(int ev, const char *fmt, ...) { va_list ap; va_start(ap, fmt); vwarn_impl(0, fmt, ap); va_end(ap); ERR_EXIT(ev); }

/* ================================================================ scanf (subconjunto) */
typedef struct { const char *s; FILE *f; int peeked; } scan_src_t;
static int sc_get(scan_src_t *r) {
    if (r->s) return *r->s ? (u8)*r->s++ : -1;
    return fgetc(r->f);
}
static void sc_unget(scan_src_t *r, int c) {
    if (c < 0) return;
    if (r->s) r->s--; else ungetc(c, r->f);
}

/* %f/%e/%g/%a: o parsefloat da BSD (a libc do macOS), com o ponto decimal do locale da thread: lê o prefixo mais
 * longo que ainda pode ser número (sinal, inf/infinity, nan e nan(...), 0x, dígitos, radix, expoente) e devolve à
 * entrada o que passou do último ponto em que o texto era um número completo. 0 = nada casou. */
int isalnum(int c);
float strtof(const char *s, char **e);
static int parsefloat(scan_src_t *r, char *buf, char *end) {
    enum { S_START, S_GOTSIGN, S_INF, S_NAN, S_DONE, S_MAYBEHEX, S_DIGITS, S_DECPT, S_FRAC, S_EXP, S_EXPDIGITS };
    int state = S_START, infnanpos = 0, gotmantdig = 0, ishex = 0, c;
    lc_num_t *lc = localeconv();
    /* como a libc do macOS, só o primeiro byte do decimal_point conta (o radix de vários bytes, como o U+066B do
     * fa_IR, fica com o primeiro byte no texto e o strtod para antes dele) */
    int decpt = lc && lc->decimal_point[0] ? (u8)lc->decimal_point[0] : '.';
    char *commit = buf - 1, *p;
    for (p = buf; p < end; ) {
        c = sc_get(r);
        if (c < 0) break;
    reswitch:
        switch (state) {
        case S_START:
            state = S_GOTSIGN;
            if (c == '-' || c == '+') break;
            goto reswitch;
        case S_GOTSIGN:
            switch (c) {
            case '0': state = S_MAYBEHEX; commit = p; break;
            case 'I': case 'i': state = S_INF; break;
            case 'N': case 'n': state = S_NAN; break;
            default: state = S_DIGITS; goto reswitch;
            }
            break;
        case S_INF:
            if (infnanpos > 6 || (c != "nfinity"[infnanpos] && c != "NFINITY"[infnanpos])) goto parsedone;
            if (infnanpos == 1 || infnanpos == 6) commit = p;          /* inf ou infinity */
            infnanpos++;
            break;
        case S_NAN:
            switch (infnanpos) {
            case 0: if (c != 'A' && c != 'a') goto parsedone; break;
            case 1: if (c != 'N' && c != 'n') goto parsedone; commit = p; break;
            case 2: if (c != '(') goto parsedone; break;
            default:
                if (c == ')') { commit = p; state = S_DONE; }
                else if (!isalnum(c) && c != '_') goto parsedone;
                break;
            }
            infnanpos++;
            break;
        case S_DONE:
            goto parsedone;
        case S_MAYBEHEX:
            state = S_DIGITS;
            if (c == 'X' || c == 'x') { ishex = 1; break; }
            gotmantdig = 1;
            goto reswitch;
        case S_DIGITS:
            if ((ishex && isxdigit(c)) || isdigit(c)) { gotmantdig = 1; commit = p; break; }
            state = S_DECPT;
            goto reswitch;
        case S_DECPT:
            state = S_FRAC;
            if (c == decpt) {
                if (gotmantdig) commit = p;
                break;
            }
            goto reswitch;
        case S_FRAC:
            if (((c == 'E' || c == 'e') && !ishex) || ((c == 'P' || c == 'p') && ishex)) {
                if (!gotmantdig) goto parsedone;
                state = S_EXP;
            } else if ((ishex && isxdigit(c)) || isdigit(c)) {
                commit = p;
                gotmantdig = 1;
            } else goto parsedone;
            break;
        case S_EXP:
            state = S_EXPDIGITS;
            if (c == '-' || c == '+') break;
            goto reswitch;
        case S_EXPDIGITS:
            if (isdigit(c)) commit = p;
            else goto parsedone;
            break;
        }
        *p++ = (char)c;
        continue;
    parsedone:
        sc_unget(r, c);
        break;
    }
    while (commit < --p) sc_unget(r, (u8)*p);
    *++commit = 0;
    return (int)(commit - buf);
}

static int vscan(scan_src_t *r, const char *f, va_list ap) {
    int assigned = 0, c;
    for (; *f; f++) {
        if (isspace((u8)*f)) {
            while ((c = sc_get(r)) >= 0 && isspace(c)) {}
            sc_unget(r, c);
            continue;
        }
        if (*f != '%' || f[1] == '%') {
            if (*f == '%') f++;
            c = sc_get(r);
            if (c != (u8)*f) { sc_unget(r, c); return assigned ? assigned : (c < 0 ? -1 : 0); }
            continue;
        }
        f++;
        int skip = 0, width = 0, lng = 0, ldbl = 0;
        if (*f == '*') { skip = 1; f++; }
        while (isdigit((u8)*f)) width = width * 10 + (*f++ - '0');
        for (;; f++) {
            if (*f == 'l') lng++;
            else if (*f == 'h') lng--;
            else if (*f == 'L') { ldbl = 1; lng = 2; }
            else if (*f == 'z' || *f == 'j' || *f == 'q') lng = 2;
            else break;
        }
        char conv = *f;
        if (!width) width = 4096;
        if (conv != 'c' && conv != '[') {
            while ((c = sc_get(r)) >= 0 && isspace(c)) {}
            sc_unget(r, c);
        }
        char tok[512];
        int n = 0;
        if (conv == 'c') {
            if (width == 4096) width = 1;
            char *dst = skip ? 0 : va_arg(ap, char *);
            for (int i = 0; i < width; i++) { c = sc_get(r); if (c < 0) return assigned ? assigned : -1; if (dst) dst[i] = (char)c; }
            if (!skip) assigned++;
            continue;
        }
        if (conv == 's' || conv == '[') {
            int neg = 0;
            u8 set[256];
            memset(set, 0, sizeof set);
            if (conv == '[') {
                f++;
                if (*f == '^') { neg = 1; f++; }
                if (*f == ']') { set[']'] = 1; f++; }
                for (; *f && *f != ']'; f++) {
                    if (f[1] == '-' && f[2] && f[2] != ']') { for (int k = (u8)f[0]; k <= (u8)f[2]; k++) set[k] = 1; f += 2; }
                    else set[(u8)*f] = 1;
                }
            }
            char *dst = skip ? 0 : va_arg(ap, char *);
            while (n < width && (c = sc_get(r)) >= 0) {
                int ok = conv == 's' ? !isspace(c) : (neg ? !set[c] : set[c]);
                if (!ok) { sc_unget(r, c); break; }
                if (dst) dst[n] = (char)c;
                n++;
            }
            if (!n) return assigned ? assigned : (c < 0 ? -1 : 0);
            if (dst) { dst[n] = 0; assigned++; }
            continue;
        }
        int isfloat = conv == 'f' || conv == 'e' || conv == 'g' || conv == 'E' || conv == 'G' || conv == 'a' ||
                      conv == 'F' || conv == 'A';
        if (isfloat) {
            int w = width > (int)sizeof tok - 1 ? (int)sizeof tok - 1 : width;
            c = sc_get(r);
            if (c < 0) return assigned ? assigned : -1;
            sc_unget(r, c);
            n = parsefloat(r, tok, tok + w);
            if (!n) return assigned;
            if (skip) continue;
            if (ldbl) *va_arg(ap, long double *) = strtold(tok, 0);
            else if (lng >= 1) *va_arg(ap, double *) = strtod(tok, 0);
            else *va_arg(ap, float *) = strtof(tok, 0);
            assigned++;
            continue;
        }
        while (n < width && n < (int)sizeof tok - 1 && (c = sc_get(r)) >= 0) {
            int ok = isdigit(c) || ((c == '-' || c == '+') && n == 0);
            if (conv == 'x' || conv == 'X' || conv == 'i' || conv == 'p') ok = ok || isxdigit(c) || ((c | 32) == 'x' && n > 0 && n <= 2);
            if (!ok) { sc_unget(r, c); break; }
            tok[n++] = (char)c;
        }
        tok[n] = 0;
        if (!n) return assigned ? assigned : (c < 0 ? -1 : 0);
        if (skip) continue;
        {
            int base = conv == 'x' || conv == 'X' || conv == 'p' ? 16 : conv == 'o' ? 8 : conv == 'i' ? 0 : 10;
            long long v = (conv == 'u' || base != 10) ? (long long)strtoul(tok, 0, base) : strtol(tok, 0, base);
            if (conv == 'p') *va_arg(ap, void **) = (void *)v;
            else if (lng >= 1) *va_arg(ap, long long *) = v;
            else if (lng == -1) *va_arg(ap, short *) = (short)v;
            else if (lng <= -2) *va_arg(ap, char *) = (char)v;
            else *va_arg(ap, int *) = (int)v;
        }
        assigned++;
    }
    return assigned;
}

int vsscanf(const char *s, const char *fmt, va_list ap) { scan_src_t r = {s, 0, 0}; return vscan(&r, fmt, ap); }
int vfscanf(FILE *f, const char *fmt, va_list ap) { scan_src_t r = {0, f, 0}; return vscan(&r, fmt, ap); }
int vscanf(const char *fmt, va_list ap) { return vfscanf(__stdinp, fmt, ap); }
int sscanf(const char *s, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vsscanf(s, fmt, ap); va_end(ap); return r; }
int fscanf(FILE *f, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vfscanf(f, fmt, ap); va_end(ap); return r; }
int scanf(const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vfscanf(__stdinp, fmt, ap); va_end(ap); return r; }
