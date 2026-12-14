/*
 * mOS libSystem — printf extensível do macOS (<printf.h>, Libc/stdio/FreeBSD/xprintf*): domínios de conversão
 * (new/copy/free_printf_domain), conversões do usuário (register_printf_domain_function com render e arginfo), as
 * conversões prontas H (hexdump), M (texto do errno), Q (texto entre aspas), T (tempo) e V (vis), a família
 * [v][a|d|f|s]xprintf, os formatos compilados (new_printf_comp) e as variantes _exec.
 * O motor: o formato vira uma lista de pedaços; cada conversão diz os tipos dos argumentos (a tabela padrão do C ou o
 * arginfo do usuário); os argumentos são lidos do va_list em ordem de posição (aceita %n$ e *m$); depois cada pedaço é
 * desenhado — as conversões do C pelo vsnprintf do libSystem, as do usuário num FILE de memória (funopen) que vai para
 * o mesmo buffer. Os detalhes de saída das conversões prontas foram medidos no macOS 27.
 * O locale do parâmetro não muda nada: o mOS tem um locale só (o "C" com UTF-8).
 */
#include "sys.h"
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>

typedef struct cx14x_file FILE;
extern FILE *__stdoutp;
int vsnprintf(char *b, size_t n, const char *f, va_list ap);
int snprintf(char *b, size_t n, const char *f, ...);
FILE *funopen(const void *c, int (*rf)(void *, char *, int), int (*wf)(void *, const char *, int),
              long long (*sf)(void *, long long, int), int (*cf)(void *));
int fflush(FILE *f);
int fclose(FILE *f);
size_t fwrite(const void *p, size_t sz, size_t n, FILE *f);
long write(int fd, const void *b, size_t n);
char *strerror(int e);
char *strdup(const char *s);
int strvisx(char *dst, const char *src, size_t len, int flags);
int isprint(int c);
int isspace(int c);
int isdigit(int c);

/* ----------------------------------------------------------------- tipos públicos (printf.h) */
typedef int wchar14_t;
struct printf_info {
    void *context;
    void *loc;
    wchar14_t vsep;
    int prec;
    int width;
    wchar14_t spec;
    wchar14_t pad;
    wchar14_t signchar;
    unsigned is_long_double : 1, is_char : 1, is_short : 1, is_long : 1, alt : 1, space : 1, left : 1, showsign : 1,
        group : 1, extra : 1, wide : 1, is_quad : 1, is_intmax : 1, is_ptrdiff : 1, is_size : 1, is_vec : 1;
    int sofar;
    unsigned get_width;
    unsigned get_prec;
    const char *begin;
    const char *end;
    void *arg[2];
};
_Static_assert(sizeof(struct printf_info) == 88, "struct printf_info do macOS");
#define PMAXARG 2
enum { PA_INT = 1, PA_CHAR = 2, PA_WCHAR = 4, PA_STRING = 8, PA_WSTRING = 16, PA_POINTER = 32, PA_FLOAT = 64,
       PA_DOUBLE = 128, PA_VECTOR = 256 };
#define PA_FLAG_LONG_LONG (1 << 16)
#define PA_FLAG_LONG (1 << 17)
#define PA_FLAG_SHORT (1 << 18)
#define PA_FLAG_PTR (1 << 19)
#define PA_FLAG_QUAD (1 << 20)
#define PA_FLAG_INTMAX (1 << 21)
#define PA_FLAG_SIZE (1 << 22)
#define PA_FLAG_PTRDIFF (1 << 23)
typedef int printf_arginfo_function(const struct printf_info *info, size_t n, int *argtypes);
typedef int printf_function(FILE *stream, const struct printf_info *info, const void *const *args);

enum { STD_NONE, STD_H, STD_M, STD_Q, STD_T, STD_V };
typedef struct { printf_function *render; printf_arginfo_function *arginfo; void *ctx; int std; } slot_t;
typedef struct _printf_domain { slot_t t[256]; } *printf_domain_t;

/* ----------------------------------------------------------------- domínios */
printf_domain_t new_printf_domain(void) { return calloc(1, sizeof(struct _printf_domain)); }
printf_domain_t copy_printf_domain(printf_domain_t d) {
    printf_domain_t n = new_printf_domain();
    if (n && d) memcpy(n, d, sizeof *n);
    return n;
}
void free_printf_domain(printf_domain_t d) { free(d); }
/* letras que são flag, tamanho, largura ou modificador não podem virar conversão (o macOS recusa 'z' com -1) */
static int spec_ok(int c) { return c > 0 && c < 256 && !strchr("hjlLqtzv*.$0123456789 #'+-", c); }
int register_printf_domain_function(printf_domain_t d, int spec, printf_function *render, printf_arginfo_function *arginfo,
                                    void *context) {
    if (!d || !spec_ok(spec)) { cx_errno = 22; return -1; }
    slot_t *s = &d->t[spec];
    if (!render) { memset(s, 0, sizeof *s); return 0; }       /* render nulo: tira a conversão do domínio */
    s->render = render; s->arginfo = arginfo; s->ctx = context; s->std = STD_NONE;
    return 0;
}
int register_printf_domain_render_std(printf_domain_t d, const char *specs) {
    if (!d || !specs) { cx_errno = 22; return -1; }
    for (const char *p = specs; *p; p++) {
        int k = *p == 'H' ? STD_H : *p == 'M' ? STD_M : *p == 'Q' ? STD_Q : *p == 'T' ? STD_T : *p == 'V' ? STD_V : 0;
        if (!k) { cx_errno = 22; return -1; }
        slot_t *s = &d->t[(u8)*p];
        memset(s, 0, sizeof *s);
        s->std = k;
    }
    return 0;
}

/* ----------------------------------------------------------------- buffer de saída */
typedef struct { char *b; size_t n, cap; int err; } xb_t;
static void xb_put(xb_t *x, const char *s, size_t n) {
    if (x->err) return;
    if (x->n + n + 1 > x->cap) {
        size_t c = x->cap ? x->cap : 256;
        while (c < x->n + n + 1) c *= 2;
        char *nb = realloc(x->b, c);
        if (!nb) { x->err = 12; return; }
        x->b = nb; x->cap = c;
    }
    memcpy(x->b + x->n, s, n);
    x->n += n;
    x->b[x->n] = 0;
}
static void xb_pad(xb_t *x, int n, char c) { char t[32]; memset(t, c, sizeof t); while (n > 0) { int k = n > 32 ? 32 : n; xb_put(x, t, (size_t)k); n -= k; } }
static int xb_write(void *c, const char *s, int n) { xb_put((xb_t *)c, s, (size_t)n); return ((xb_t *)c)->err ? -1 : n; }

/* ----------------------------------------------------------------- formato analisado */
enum { L_NONE, L_HH, L_H, L_L, L_LL, L_LD, L_J, L_T, L_Z, L_Q };
enum { T_NONE, T_INT, T_LONG, T_LLONG, T_PTR, T_DBL, T_LDBL, T_VEC };
typedef struct {
    const char *lit; size_t litn;                 /* texto literal antes da conversão */
    const char *begin, *end;                      /* "%...c" */
    int conv, lmod, alt, space, left, plus, zero, group, vec;
    char vsep;
    int width, prec;                              /* -1: sem valor */
    int wstar, pstar;                             /* índice do argumento de * (-1: nenhum) */
    int argi, nargs, types[PMAXARG];
    int has_conv;
} piece_t;
typedef struct _printf_compiled {
    struct _printf_domain dom;
    void *loc;
    char *fmt;
    piece_t *p; int np;
    int *atype; int nargs;
} *printf_comp_t;

typedef union { int i; long l; long long ll; void *p; double d; long double ld; unsigned char v[16]; } arg_t;
typedef unsigned char vec16_t __attribute__((vector_size(16)));

static int std_type(const piece_t *s) {
    switch (s->conv) {
    case 'd': case 'i': case 'o': case 'u': case 'x': case 'X':
        if (s->vec) return T_VEC;
        switch (s->lmod) { case L_L: return T_LONG; case L_LL: case L_Q: case L_J: case L_T: case L_Z: return T_LLONG; default: return T_INT; }
    case 'D': case 'O': case 'U': return T_LONG;
    case 'c': return s->vec ? T_VEC : T_INT;
    case 'C': return T_INT;
    case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': case 'a': case 'A':
        if (s->vec) return T_VEC;
        return s->lmod == L_LD ? T_LDBL : T_DBL;
    case 's': case 'S': case 'p': case 'n': return s->vec && s->conv == 'p' ? T_VEC : T_PTR;
    }
    return T_NONE;
}
static int pa_type(int pa) {
    int base = pa & 0xffff, fl = pa & 0xff0000;
    if (fl & PA_FLAG_PTR) return T_PTR;
    switch (base) {
    case PA_INT: return fl & (PA_FLAG_LONG_LONG | PA_FLAG_QUAD | PA_FLAG_INTMAX | PA_FLAG_SIZE | PA_FLAG_PTRDIFF) ? T_LLONG : fl & PA_FLAG_LONG ? T_LONG : T_INT;
    case PA_CHAR: case PA_WCHAR: return T_INT;
    case PA_STRING: case PA_WSTRING: case PA_POINTER: return T_PTR;
    case PA_FLOAT: case PA_DOUBLE: return fl & PA_FLAG_LONG_LONG ? T_LDBL : T_DBL;
    case PA_VECTOR: return T_VEC;
    }
    return T_NONE;
}
static void info_of(const piece_t *s, const slot_t *sl, void *loc, int sofar, struct printf_info *pi) {
    memset(pi, 0, sizeof *pi);
    pi->context = sl ? sl->ctx : 0;
    pi->loc = loc;
    pi->vsep = s->vsep ? s->vsep : 'X';
    pi->prec = s->prec;
    pi->width = s->width < 0 ? 0 : s->width;
    pi->spec = s->conv;
    pi->pad = s->zero ? '0' : ' ';
    pi->signchar = s->plus ? '+' : s->space ? ' ' : 0;
    pi->is_long_double = s->lmod == L_LL || s->lmod == L_LD;
    pi->is_char = s->lmod == L_HH; pi->is_short = s->lmod == L_H; pi->is_long = s->lmod == L_L;
    pi->alt = s->alt; pi->space = s->space; pi->left = s->left; pi->showsign = s->plus; pi->group = s->group;
    pi->is_quad = s->lmod == L_Q; pi->is_intmax = s->lmod == L_J; pi->is_ptrdiff = s->lmod == L_T; pi->is_size = s->lmod == L_Z;
    pi->is_vec = s->vec;
    pi->sofar = sofar;
    pi->get_width = s->wstar >= 0 ? (unsigned)s->wstar + 1 : 0;
    pi->get_prec = s->pstar >= 0 ? (unsigned)s->pstar + 1 : 0;
    pi->begin = s->begin; pi->end = s->end;
}
static int read_num(const char **p) { int n = 0; while (isdigit((u8)**p)) { n = n * 10 + (**p - '0'); (*p)++; } return n; }
/* "n$" logo adiante: devolve n (1..) e avança; senão 0 */
static int read_pos(const char **p) {
    const char *q = *p;
    if (!isdigit((u8)*q)) return 0;
    int n = read_num(&q);
    if (*q != '$' || n <= 0) return 0;
    *p = q + 1;
    return n;
}

/* analisa o formato inteiro; preenche as peças e a tabela de tipos por posição. 0 ou errno. */
static int compile(printf_comp_t c, const char *fmt) {
    int cap = 8, ncap = 8, seq = 0;
    c->p = calloc((size_t)cap, sizeof *c->p);
    c->atype = calloc((size_t)ncap, sizeof(int));
    if (!c->p || !c->atype) return 12;
    const char *f = fmt;
    #define NEEDARG(i, t) do { int _i = (i); if (_i >= ncap) { int nc = ncap; while (nc <= _i) nc *= 2; int *na = realloc(c->atype, (size_t)nc * sizeof(int)); \
        if (!na) return 12; memset(na + ncap, 0, (size_t)(nc - ncap) * sizeof(int)); c->atype = na; ncap = nc; } \
        if (c->atype[_i] && c->atype[_i] != (t)) { if (c->atype[_i] == T_INT && (t) == T_LONG) c->atype[_i] = (t); } else c->atype[_i] = (t); \
        if (_i + 1 > c->nargs) c->nargs = _i + 1; } while (0)
    for (;;) {
        if (c->np == cap) { cap *= 2; piece_t *np = realloc(c->p, (size_t)cap * sizeof *np); if (!np) return 12; c->p = np; }
        piece_t *s = &c->p[c->np];
        memset(s, 0, sizeof *s);
        s->lit = f;
        while (*f && *f != '%') f++;
        s->litn = (size_t)(f - s->lit);
        if (!*f) { c->np++; break; }
        s->begin = f++;
        s->width = -1; s->prec = -1; s->wstar = -1; s->pstar = -1; s->argi = -1;
        int pos = read_pos(&f);
        for (;; f++) {                                       /* flags */
            if (*f == '-') s->left = 1; else if (*f == '+') s->plus = 1; else if (*f == ' ') s->space = 1;
            else if (*f == '#') s->alt = 1; else if (*f == '0') s->zero = 1; else if (*f == '\'') s->group = 1;
            else if ((*f == ',' || *f == ':' || *f == ';' || *f == '_') && (f[1] == 'v' || (f[1] && strchr("hl", f[1]) && f[2] == 'v'))) s->vsep = *f;
            else break;
        }
        if (*f == '*') {
            f++;
            int wp = read_pos(&f);
            s->wstar = wp ? wp - 1 : seq++;
            NEEDARG(s->wstar, T_INT);
        } else if (isdigit((u8)*f)) s->width = read_num(&f);
        if (*f == '.') {
            f++;
            if (*f == '*') {
                f++;
                int pp = read_pos(&f);
                s->pstar = pp ? pp - 1 : seq++;
                NEEDARG(s->pstar, T_INT);
            } else s->prec = read_num(&f);
        }
        for (;; f++) {                                       /* tamanho e vetor (v, hv, vh, lv, vl, llv) */
            if (*f == 'v') s->vec = 1;
            else if (*f == 'h') s->lmod = s->lmod == L_H ? L_HH : L_H;
            else if (*f == 'l') s->lmod = s->lmod == L_L ? L_LL : L_L;
            else if (*f == 'L') s->lmod = L_LD;
            else if (*f == 'q') s->lmod = L_Q;
            else if (*f == 'j') s->lmod = L_J;
            else if (*f == 't') s->lmod = L_T;
            else if (*f == 'z') s->lmod = L_Z;
            else break;
        }
        if (!*f) { s->begin = 0; s->litn = (size_t)(f - s->lit); c->np++; break; }   /* '%' no fim: sai como texto */
        s->conv = (u8)*f++;
        s->end = f;
        s->has_conv = 1;
        const slot_t *sl = &c->dom.t[s->conv];
        int types[PMAXARG] = {0}, n = 0;
        if (sl->render && sl->arginfo) {
            struct printf_info pi;
            info_of(s, sl, c->loc, 0, &pi);
            n = sl->arginfo(&pi, PMAXARG, types);
            if (n < 0) return 22;
            if (n > PMAXARG) n = PMAXARG;
            for (int k = 0; k < n; k++) types[k] = pa_type(types[k]);
        } else if (sl->render) n = 0;
        else if (sl->std) {
            n = sl->std == STD_H ? 2 : 1;
            types[0] = sl->std == STD_M ? T_INT : T_PTR;
            types[1] = T_INT;
        } else if (s->conv != '%') {
            int t = std_type(s);
            if (t) { types[0] = t; n = 1; }
        }
        s->nargs = n;
        if (n) {
            s->argi = pos ? pos - 1 : seq;
            if (!pos) seq += n;
            for (int k = 0; k < n; k++) {
                if (!types[k]) return 22;
                s->types[k] = types[k];
                NEEDARG(s->argi + k, types[k]);
            }
        }
        c->np++;
    }
    #undef NEEDARG
    for (int i = 0; i < c->nargs; i++) if (!c->atype[i]) return 22;   /* buraco nas posições (%3$ sem %2$): o macOS aborta */
    return 0;
}
static printf_comp_t comp_new(printf_domain_t d, void *loc, const char *fmt, int *err) {
    printf_comp_t c = calloc(1, sizeof *c);
    if (!c) { *err = 12; return 0; }
    if (d) memcpy(&c->dom, d, sizeof c->dom);
    c->loc = loc;
    c->fmt = strdup(fmt ? fmt : "");
    if (!c->fmt) { free(c); *err = 12; return 0; }
    *err = compile(c, c->fmt);
    return c;
}
void free_printf_comp(printf_comp_t c) {
    if (!c) return;
    free(c->p); free(c->atype); free(c->fmt); free(c);
}
printf_comp_t new_printf_comp(printf_domain_t d, void *loc, const char *fmt) {
    int e = 0;
    printf_comp_t c = comp_new(d, loc, fmt, &e);
    if (e) { free_printf_comp(c); cx_errno = e; return 0; }
    return c;
}

/* ----------------------------------------------------------------- conversões prontas */
static void out_padded(xb_t *x, const piece_t *s, const char *t, size_t n) {
    int w = s->width > 0 ? s->width : 0;
    if (!s->left && w > (int)n) xb_pad(x, w - (int)n, ' ');
    xb_put(x, t, n);
    if (s->left && w > (int)n) xb_pad(x, w - (int)n, ' ');
}
static void r_hexdump(xb_t *x, const piece_t *s, const u8 *p, int len) {
    static const char hx[] = "0123456789abcdef";
    for (int l = 0; l < len; l += 16) {
        char line[128];
        int o = 0;
        if (l) xb_put(x, "\n", 1);
        if (s->plus) o += snprintf(line + o, sizeof line - (size_t)o, "%04x", l);
        for (int j = 0; j < 16; j++) {
            if (l + j < len) {
                if (o) line[o++] = ' ';
                line[o++] = hx[p[l + j] >> 4]; line[o++] = hx[p[l + j] & 15];
            } else if (s->alt) { memcpy(line + o, "   ", 3); o += 3; }
        }
        if (s->alt) {
            memcpy(line + o, "  |", 3); o += 3;
            for (int j = 0; j < 16; j++) line[o++] = l + j < len ? (isprint(p[l + j]) ? (char)p[l + j] : '.') : ' ';
            line[o++] = '|';
        }
        xb_put(x, line, (size_t)o);
    }
}
static void r_errno(xb_t *x, const piece_t *s, int e) {
    char t[160];
    const char *m = strerror(e);
    if (e < 0 || !m || !strncmp(m, "Unknown error", 13)) snprintf(t, sizeof t, "errno=%d/0x%x", e, (unsigned)e);
    else snprintf(t, sizeof t, "%s", m);
    out_padded(x, s, t, strlen(t));
}
static void r_quote(xb_t *x, const piece_t *s, const char *str) {
    if (!str) str = "(null)";
    const char *p = str;
    while (*p && !isspace((u8)*p) && *p != '\\' && *p != '"') p++;
    if (*str && !*p) { out_padded(x, s, str, strlen(str)); return; }
    xb_t q = {0};
    xb_put(&q, "\"", 1);
    for (p = str; *p; p++) {
        switch (*p) {
        case '"': xb_put(&q, "\\\"", 2); break;
        case '\\': xb_put(&q, "\\\\", 2); break;
        case '\n': xb_put(&q, "\\n", 2); break;
        case '\r': xb_put(&q, "\\r", 2); break;
        case '\t': xb_put(&q, "\\t", 2); break;
        default: xb_put(&q, p, 1);
        }
    }
    xb_put(&q, "\"", 1);
    if (q.err) x->err = q.err;
    else out_padded(x, s, q.b, q.n);
    free(q.b);
}
static void r_time(xb_t *x, const piece_t *s, const void *arg) {
    long long t, frac = 0;
    int digits = 0;
    if (s->lmod == L_L) { const struct { long sec; int usec; } *tv = arg; t = tv->sec; frac = tv->usec; digits = 6; }
    else if (s->lmod == L_LD || s->lmod == L_LL) { const struct { long sec; long nsec; } *ts = arg; t = ts->sec; frac = ts->nsec; digits = 9; }
    else t = *(const long *)arg;
    char b[128];
    int o = 0;
    if (s->alt) {
        enum { MIN = 60, HOUR = 3600, DAY = 86400, YEAR = 86400 * 365 };
        long long tx = t;
        int fr = digits && (s->prec < 0 || s->prec > 0);
        if (t >= YEAR) { o += snprintf(b + o, sizeof b - (size_t)o, "%lldy", t / YEAR); t %= YEAR; }
        if (tx >= DAY && (t || fr)) { o += snprintf(b + o, sizeof b - (size_t)o, "%lldd", t / DAY); t %= DAY; }
        if (tx >= HOUR && (t || fr)) { o += snprintf(b + o, sizeof b - (size_t)o, "%lldh", t / HOUR); t %= HOUR; }
        if (tx >= MIN && (t || fr)) { o += snprintf(b + o, sizeof b - (size_t)o, "%lldm", t / MIN); t %= MIN; }
        if (t || !tx || fr) o += snprintf(b + o, sizeof b - (size_t)o, "%llds", t);
    } else o += snprintf(b, sizeof b, "%lld", t);
    if (digits) {
        int p = s->prec >= 0 && s->prec < digits ? s->prec : digits;
        for (int k = p; k < digits; k++) frac /= 10;
        if (p > 0) o += snprintf(b + o, sizeof b - (size_t)o, ".%0*lld", p, frac);
    }
    out_padded(x, s, b, (size_t)o);
}
/* %V: vis(3) do texto. Sem flag: C (\t \n \s, o resto em octal), '#': octal, '+': estilo HTTP (%hh); a precisão corta a entrada */
static void r_vis(xb_t *x, const piece_t *s, const char *str) {
    enum { VIS_OCTAL = 1, VIS_CSTYLE = 2, VIS_WHITE = 0x1c, VIS_HTTPSTYLE = 0x80 };
    if (!str) str = "(null)";
    size_t n = strlen(str);
    if (s->prec >= 0 && (size_t)s->prec < n) n = (size_t)s->prec;
    int fl = VIS_WHITE | (s->plus ? VIS_HTTPSTYLE : s->alt ? VIS_OCTAL : VIS_CSTYLE | VIS_OCTAL);
    char *o = malloc(n * 4 + 1);
    if (!o) { x->err = 12; return; }
    int k = strvisx(o, str, n, fl);
    out_padded(x, s, o, k > 0 ? (size_t)k : 0);
    free(o);
}

/* ----------------------------------------------------------------- conversões do C */
/* uma conversão do C pelo vsnprintf, com largura e precisão já resolvidas */
static void spec_text(const piece_t *s, char *f, int w, int p, int conv, int lmod_override) {
    int o = 0;
    f[o++] = '%';
    if (s->left) f[o++] = '-';
    if (s->plus) f[o++] = '+';
    if (s->space) f[o++] = ' ';
    if (s->alt) f[o++] = '#';
    if (s->zero) f[o++] = '0';
    if (s->group) f[o++] = '\'';
    if (w >= 0) o += snprintf(f + o, 16, "%d", w);
    if (p >= 0) o += snprintf(f + o, 16, ".%d", p);
    static const char *lm[] = {"", "hh", "h", "l", "ll", "L", "j", "t", "z", "q"};
    const char *m = lm[lmod_override >= 0 ? lmod_override : s->lmod];
    while (*m) f[o++] = *m++;
    f[o++] = (char)conv;
    f[o] = 0;
}
static void put_fmt(xb_t *x, const char *f, ...) {
    va_list ap, c;
    va_start(ap, f);
    va_copy(c, ap);
    char tmp[256];
    int n = vsnprintf(tmp, sizeof tmp, f, c);
    va_end(c);
    if (n < 0) { x->err = 22; va_end(ap); return; }
    if ((size_t)n < sizeof tmp) xb_put(x, tmp, (size_t)n);
    else {
        char *b = malloc((size_t)n + 1);
        if (!b) x->err = 12;
        else { vsnprintf(b, (size_t)n + 1, f, ap); xb_put(x, b, (size_t)n); free(b); }
    }
    va_end(ap);
}
/* %v: um vetor de 16 bytes (SSE/NEON), elemento por elemento com o separador (' ' ou o da flag; nada para %vc) */
static void r_vector(xb_t *x, const piece_t *s, const arg_t *a, int w, int p) {
    char f[48];
    int fl = s->conv == 'e' || s->conv == 'E' || s->conv == 'f' || s->conv == 'F' || s->conv == 'g' || s->conv == 'G' ||
             s->conv == 'a' || s->conv == 'A';
    int esz = fl ? 4 : s->lmod == L_LL ? 8 : s->lmod == L_L ? 4 : s->lmod == L_H ? 2 : 1;
    char sep = s->vsep ? s->vsep : s->conv == 'c' ? 0 : ' ';
    spec_text(s, f, w, p, s->conv == 'p' ? 'x' : s->conv, fl ? L_NONE : esz == 8 ? L_LL : L_NONE);
    for (int i = 0; i < 16 / esz; i++) {
        if (i && sep) xb_put(x, &sep, 1);
        const u8 *e = a->v + i * esz;
        if (fl) { float v; memcpy(&v, e, 4); put_fmt(x, f, (double)v); }
        else if (esz == 8) { long long v; memcpy(&v, e, 8); put_fmt(x, f, v); }
        else if (esz == 4) { int v; memcpy(&v, e, 4); put_fmt(x, f, v); }
        else if (esz == 2) { short v; memcpy(&v, e, 2); put_fmt(x, f, s->conv == 'd' || s->conv == 'i' ? (int)v : (int)(unsigned short)v); }
        else put_fmt(x, f, s->conv == 'd' || s->conv == 'i' ? (int)(signed char)e[0] : (int)e[0]);
    }
}
static void r_std(xb_t *x, const piece_t *s, const arg_t *a, int w, int p) {
    char f[48];
    if (s->vec) { r_vector(x, s, a, w, p); return; }
    spec_text(s, f, w, p, s->conv, -1);
    switch (std_type(s)) {
    case T_INT: put_fmt(x, f, a->i); break;
    case T_LONG: put_fmt(x, f, a->l); break;
    case T_LLONG: put_fmt(x, f, a->ll); break;
    case T_DBL: put_fmt(x, f, a->d); break;
    case T_LDBL: put_fmt(x, f, a->ld); break;
    case T_PTR:
        if (s->conv == 'n') {
            long long n = (long long)x->n;
            switch (s->lmod) {
            case L_HH: *(signed char *)a->p = (signed char)n; break;
            case L_H: *(short *)a->p = (short)n; break;
            case L_L: *(long *)a->p = (long)n; break;
            case L_LL: case L_Q: case L_J: case L_T: case L_Z: *(long long *)a->p = n; break;
            default: *(int *)a->p = (int)n;
            }
        } else put_fmt(x, f, a->p);
        break;
    }
}

/* ----------------------------------------------------------------- execução */
static int run(printf_comp_t c, va_list ap, xb_t *x) {
    arg_t *av = c->nargs ? calloc((size_t)c->nargs, sizeof *av) : 0;
    if (c->nargs && !av) { cx_errno = 12; return -1; }
    for (int i = 0; i < c->nargs; i++) {
        switch (c->atype[i]) {
        case T_INT: av[i].i = va_arg(ap, int); break;
        case T_LONG: av[i].l = va_arg(ap, long); break;
        case T_LLONG: av[i].ll = va_arg(ap, long long); break;
        case T_PTR: av[i].p = va_arg(ap, void *); break;
        case T_DBL: av[i].d = va_arg(ap, double); break;
        case T_LDBL: av[i].ld = va_arg(ap, long double); break;
        case T_VEC: { vec16_t v = va_arg(ap, vec16_t); memcpy(av[i].v, &v, 16); break; }
        }
    }
    FILE *mf = 0;
    for (int i = 0; i < c->np && !x->err; i++) {
        piece_t *s = &c->p[i];
        xb_put(x, s->lit, s->litn);
        if (!s->has_conv) continue;
        int w = s->width, p = s->prec;
        if (s->wstar >= 0) { w = av[s->wstar].i; }
        if (s->pstar >= 0) { p = av[s->pstar].i; if (p < 0) p = -1; }
        piece_t r = *s;
        if (w < 0 && s->wstar >= 0) { r.left = 1; w = -w; }
        r.width = w; r.prec = p;
        const slot_t *sl = &c->dom.t[s->conv];
        if (sl->render) {
            if (!mf && !(mf = funopen(x, 0, xb_write, 0, 0))) { x->err = 12; break; }
            struct printf_info pi;
            info_of(&r, sl, c->loc, (int)x->n, &pi);
            const void *args[PMAXARG] = {0};
            for (int k = 0; k < s->nargs; k++) { args[k] = &av[s->argi + k]; pi.arg[k] = &av[s->argi + k]; }
            int rc = sl->render(mf, &pi, args);
            fflush(mf);
            if (rc < 0) { x->err = cx_errno ? cx_errno : 22; break; }
        } else if (sl->std) {
            const arg_t *a = &av[s->argi];
            switch (sl->std) {
            case STD_H: r_hexdump(x, &r, (const u8 *)a[0].p, a[1].i); break;
            case STD_M: r_errno(x, &r, a[0].i); break;
            case STD_Q: r_quote(x, &r, (const char *)a[0].p); break;
            case STD_T: r_time(x, &r, a[0].p); break;
            case STD_V: r_vis(x, &r, (const char *)a[0].p); break;
            }
        } else if (s->conv == '%') xb_put(x, "%", 1);
        else if (std_type(s)) r_std(x, &r, &av[s->argi], w, p);
        else { char ch = (char)s->conv; xb_put(x, &ch, 1); }       /* conversão desconhecida: a letra sai como texto */
    }
    if (mf) fclose(mf);
    free(av);
    if (x->err) { cx_errno = x->err; return -1; }
    return 0;
}
/* destinos: 0 memória nova (asxprintf), 1 fd, 2 FILE, 3 buffer com tamanho, 4 stdout */
static int deliver(xb_t *x, int kind, void *dst, size_t size) {
    int n = (int)x->n;
    switch (kind) {
    case 0: *(char **)dst = x->b ? x->b : strdup(""); x->b = 0; break;
    case 1: if (n && write((int)(long)dst, x->b, (size_t)n) < 0) n = -1; break;
    case 2: if (n && fwrite(x->b, 1, (size_t)n, (FILE *)dst) != (size_t)n) n = -1; break;
    case 3:
        if (size) { size_t k = (size_t)n < size ? (size_t)n : size - 1; if (k) memcpy(dst, x->b, k); ((char *)dst)[k] = 0; }
        break;
    case 4: if (n && fwrite(x->b, 1, (size_t)n, __stdoutp) != (size_t)n) n = -1; break;
    }
    free(x->b);
    return n;
}
static int exec_comp(printf_comp_t c, int kind, void *dst, size_t size, va_list ap) {
    xb_t x = {0};
    if (!c) { cx_errno = 22; return -1; }
    if (run(c, ap, &x) < 0) { free(x.b); if (kind == 0) *(char **)dst = 0; return -1; }
    return deliver(&x, kind, dst, size);
}
static int exec_fmt(printf_domain_t d, void *loc, const char *fmt, int kind, void *dst, size_t size, va_list ap) {
    int e = 0;
    printf_comp_t c = comp_new(d, loc, fmt, &e);
    if (e) { free_printf_comp(c); cx_errno = e; if (kind == 0) *(char **)dst = 0; return -1; }
    int r = exec_comp(c, kind, dst, size, ap);
    free_printf_comp(c);
    return r;
}

int vasxprintf(char **ret, printf_domain_t d, void *loc, const char *fmt, va_list ap) { return exec_fmt(d, loc, fmt, 0, ret, 0, ap); }
int vdxprintf(int fd, printf_domain_t d, void *loc, const char *fmt, va_list ap) { return exec_fmt(d, loc, fmt, 1, (void *)(long)fd, 0, ap); }
int vfxprintf(FILE *f, printf_domain_t d, void *loc, const char *fmt, va_list ap) { return exec_fmt(d, loc, fmt, 2, f, 0, ap); }
int vsxprintf(char *str, size_t size, printf_domain_t d, void *loc, const char *fmt, va_list ap) { return exec_fmt(d, loc, fmt, 3, str, size, ap); }
int vxprintf(printf_domain_t d, void *loc, const char *fmt, va_list ap) { return exec_fmt(d, loc, fmt, 4, 0, 0, ap); }
int asxprintf(char **ret, printf_domain_t d, void *loc, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vasxprintf(ret, d, loc, fmt, ap); va_end(ap); return r; }
int dxprintf(int fd, printf_domain_t d, void *loc, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vdxprintf(fd, d, loc, fmt, ap); va_end(ap); return r; }
int fxprintf(FILE *f, printf_domain_t d, void *loc, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vfxprintf(f, d, loc, fmt, ap); va_end(ap); return r; }
int sxprintf(char *str, size_t size, printf_domain_t d, void *loc, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vsxprintf(str, size, d, loc, fmt, ap); va_end(ap); return r; }
int xprintf(printf_domain_t d, void *loc, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vxprintf(d, loc, fmt, ap); va_end(ap); return r; }

int vasxprintf_exec(char **ret, printf_comp_t c, va_list ap) { return exec_comp(c, 0, ret, 0, ap); }
int vdxprintf_exec(int fd, printf_comp_t c, va_list ap) { return exec_comp(c, 1, (void *)(long)fd, 0, ap); }
int vfxprintf_exec(FILE *f, printf_comp_t c, va_list ap) { return exec_comp(c, 2, f, 0, ap); }
int vsxprintf_exec(char *str, size_t size, printf_comp_t c, va_list ap) { return exec_comp(c, 3, str, size, ap); }
int vxprintf_exec(printf_comp_t c, va_list ap) { return exec_comp(c, 4, 0, 0, ap); }
int asxprintf_exec(char **ret, printf_comp_t c, ...) { va_list ap; va_start(ap, c); int r = vasxprintf_exec(ret, c, ap); va_end(ap); return r; }
int dxprintf_exec(int fd, printf_comp_t c, ...) { va_list ap; va_start(ap, c); int r = vdxprintf_exec(fd, c, ap); va_end(ap); return r; }
int fxprintf_exec(FILE *f, printf_comp_t c, ...) { va_list ap; va_start(ap, c); int r = vfxprintf_exec(f, c, ap); va_end(ap); return r; }
int sxprintf_exec(char *str, size_t size, printf_comp_t c, ...) { va_list ap; va_start(ap, c); int r = vsxprintf_exec(str, size, c, ap); va_end(ap); return r; }
int xprintf_exec(printf_comp_t c, ...) { va_list ap; va_start(ap, c); int r = vxprintf_exec(c, ap); va_end(ap); return r; }
