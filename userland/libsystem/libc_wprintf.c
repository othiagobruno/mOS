/*
 * mOS libSystem — printf largo: swprintf/vswprintf, fwprintf/vfwprintf, wprintf/vwprintf (frente runtime C).
 *
 * Antes (libc_corpus3.c) o formato largo virava UTF-8 e ia inteiro para o vsnprintf estreito. Isso errava a
 * largura e a precisão de %s/%ls/%c (contadas em bytes, não em caracteres), cortava caractere no meio, não aceitava
 * argumento posicional com tipo misto e não dava EILSEQ/EOVERFLOW como a libc do macOS.
 *
 * Aqui o formato é lido em caractere largo, como o __vfwprintf da libc do macOS (FreeBSD): texto, %s/%ls/%c/%lc/%S/
 * %C, %n, %% e o caractere desconhecido são feitos em largo, contando caracteres; os números (%d %i %o %u %x %X %D
 * %O %U %f %F %e %E %g %G %a %A %p) são formatados um a um pelo snprintf estreito do libSystem (a saída deles é
 * ASCII) e alargados. Argumentos posicionais (%2$d, %*3$d) passam por uma tabela de tipos, como no macOS.
 *
 * O que segue o macOS (conferido em tools/wprintf_hosttest.sh contra a libc do sistema):
 *   - %s converte a string multibyte com mbrtowc; a precisão conta caracteres; sequência inválida dá -1/EILSEQ.
 *   - %c sem "l" passa o byte pelo btowc; um byte que não é caractere sozinho dá -1/EILSEQ.
 *   - NULL em %s/%ls sai "(null)" (cortado pela precisão).
 *   - a flag 0 também preenche %s/%c/desconhecido com zeros.
 *   - swprintf que não cabe: copia n-1 caracteres, termina com L'\0', errno = EOVERFLOW e devolve -1; n == 0 é EINVAL.
 *   - vfwprintf de um caractere largo que não vira UTF-8 (substituto, > U+10FFFF): o que veio antes é escrito e
 *     devolve -1 com EILSEQ.
 * Não feito: a extensão de vetor da Apple (%v), que nenhum app do corpus usa.
 */
#include "sys.h"
#include <stdarg.h>

typedef int wchar_t_;
typedef void FILE;
typedef struct { union { char c[128]; long long a; } u; } mbst_t;   /* mbstate_t do macOS: 128 bytes */

int snprintf(char *buf, size_t n, const char *fmt, ...);
size_t mbrtowc(wchar_t_ *pwc, const char *s, size_t n, mbst_t *ps);
size_t wcrtomb(char *s, wchar_t_ wc, mbst_t *ps);
size_t fwrite(const void *p, size_t sz, size_t n, FILE *f);
void *malloc(size_t n);
void *realloc(void *p, size_t n);
void free(void *p);
extern FILE *__stdoutp;

#define W_EILSEQ    92
#define W_EOVERFLOW 84
#define W_EINVAL    22
#define W_ENOMEM    12
#define W_INT_MAX   0x7fffffff
#define W_NOERRNO   1000   /* erro que devolve -1 sem mudar o errno */

/* ---------------------------------------------------------------- saída */
typedef struct {
    wchar_t_ *buf;
    size_t cap;      /* modo fixo: capacidade do buffer do usuário; modo crescente: alocado */
    size_t len;      /* caracteres produzidos (no modo fixo pode passar de cap) */
    int grow;        /* 1 = buffer próprio que cresce */
    int err;         /* errno a devolver, 0 = ok */
} wout_t;

static void wput(wout_t *o, wchar_t_ c) {
    if (o->len < o->cap) o->buf[o->len] = c;
    else if (o->grow && !o->err) {
        size_t nc = o->cap ? o->cap * 2 : 256;
        wchar_t_ *nb = realloc(o->buf, nc * sizeof(wchar_t_));
        if (!nb) { o->err = W_ENOMEM; return; }
        o->buf = nb; o->cap = nc;
        o->buf[o->len] = c;
    }
    o->len++;
}
static void wpad(wout_t *o, int n, wchar_t_ c) { while (n-- > 0) wput(o, c); }

/* ---------------------------------------------------------------- especificação */
enum { F_MINUS = 1, F_PLUS = 2, F_SPACE = 4, F_HASH = 8, F_ZERO = 16, F_QUOTE = 32 };
enum { L_NONE, L_HH, L_H, L_L, L_LL, L_BIGL, L_J, L_Z, L_T };
/* tipos de argumento (a tabela posicional e o va_arg) */
enum { T_NONE, T_INT, T_I64, T_DBL, T_LDBL, T_PTR };

typedef union { long long i; double d; long double ld; void *p; } arg_t;

typedef struct {
    int flags, width, prec;     /* prec < 0 = sem precisão */
    int wpos, ppos;             /* posição do '*' (0 = sequencial, -1 = sem '*') */
    int len, conv, pos;         /* pos = n$ do valor (0 = sequencial) */
} spec_t;

static int arg_type(const spec_t *s) {
    switch (s->conv) {
    case 'd': case 'i': case 'o': case 'u': case 'x': case 'X':
        return (s->len == L_NONE || s->len == L_HH || s->len == L_H) ? T_INT : T_I64;
    case 'D': case 'O': case 'U': return T_I64;
    case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A':
        return s->len == L_BIGL ? T_LDBL : T_DBL;
    case 'c': case 'C': return T_INT;
    case 's': case 'S': case 'p': case 'n': return T_PTR;
    default: return T_NONE;
    }
}

/* lê um número decimal; devolve -1 se passar de INT_MAX */
static int rd_num(const wchar_t_ **pp) {
    const wchar_t_ *p = *pp; long long v = 0; int big = 0;
    while (*p >= '0' && *p <= '9') { v = v * 10 + (*p - '0'); if (v > W_INT_MAX) { big = 1; v = W_INT_MAX; } p++; }
    *pp = p;
    return big ? -1 : (int)v;
}

/* lê "n$" logo em p, se houver; senão devolve 0 e não anda */
static int rd_pos(const wchar_t_ **pp) {
    const wchar_t_ *p = *pp;
    if (*p < '1' || *p > '9') return 0;
    const wchar_t_ *q = p; int n = rd_num(&q);
    if (*q != '$' || n <= 0) return 0;
    *pp = q + 1;
    return n;
}

/* analisa a especificação que começa logo depois do '%'; devolve o ponteiro depois dela, 0 em largura absurda */
static const wchar_t_ *parse_spec(const wchar_t_ *p, spec_t *s) {
    s->flags = 0; s->width = 0; s->prec = -1; s->wpos = -1; s->ppos = -1; s->len = L_NONE; s->conv = 0;
    s->pos = rd_pos(&p);
    for (;; p++) {
        if (*p == '-') s->flags |= F_MINUS;
        else if (*p == '+') s->flags |= F_PLUS;
        else if (*p == ' ') s->flags |= F_SPACE;
        else if (*p == '#') s->flags |= F_HASH;
        else if (*p == '0') s->flags |= F_ZERO;
        else if (*p == '\'') s->flags |= F_QUOTE;
        else break;
    }
    if (*p == '*') { p++; s->wpos = rd_pos(&p); }
    else if (*p >= '1' && *p <= '9') { s->width = rd_num(&p); if (s->width < 0) return 0; }
    if (*p == '.') {
        p++;
        if (*p == '*') { p++; s->ppos = rd_pos(&p); }
        else { s->prec = rd_num(&p); if (s->prec < 0) return 0; }
    }
    switch (*p) {
    case 'h': p++; if (*p == 'h') { p++; s->len = L_HH; } else s->len = L_H; break;
    case 'l': p++; if (*p == 'l') { p++; s->len = L_LL; } else s->len = L_L; break;
    case 'q': p++; s->len = L_LL; break;
    case 'L': p++; s->len = L_BIGL; break;
    case 'j': p++; s->len = L_J; break;
    case 'z': p++; s->len = L_Z; break;
    case 't': p++; s->len = L_T; break;
    }
    s->conv = *p;
    if (*p) p++;
    return p;
}

/* ---------------------------------------------------------------- argumentos */
#define W_MAXPOS 128

typedef struct {
    va_list ap;
    int positional;
    arg_t tab[W_MAXPOS + 1];
} args_t;

static arg_t fetch(va_list *ap, int t) {   /* por ponteiro: no arm64 o va_list é char * e iria por cópia */
    arg_t a; a.i = 0;
    switch (t) {
    case T_INT: a.i = va_arg(*ap, int); break;
    case T_I64: a.i = va_arg(*ap, long long); break;
    case T_DBL: a.d = va_arg(*ap, double); break;
    case T_LDBL: a.ld = va_arg(*ap, long double); break;
    case T_PTR: a.p = va_arg(*ap, void *); break;
    default: a.i = va_arg(*ap, int); break;   /* lacuna na numeração: o macOS também lê como int */
    }
    return a;
}

/* pré-leitura do modo posicional: tipo de cada n$, depois va_arg em ordem */
static int load_positional(const wchar_t_ *fmt, args_t *A) {
    unsigned char ty[W_MAXPOS + 1];
    for (int i = 0; i <= W_MAXPOS; i++) ty[i] = T_NONE;
    int maxp = 0, seq = 0;
    for (const wchar_t_ *p = fmt; *p; ) {
        if (*p++ != '%') continue;
        if (*p == '%') { p++; continue; }
        spec_t s;
        p = parse_spec(p, &s);
        if (!p) return -W_EOVERFLOW;
        int pos[3] = { s.wpos, s.ppos, s.pos };
        int t[3] = { T_INT, T_INT, arg_type(&s) };
        for (int k = 0; k < 3; k++) {
            int n = pos[k];
            if (k < 2 && n < 0) continue;          /* sem '*' */
            if (k == 2 && t[k] == T_NONE) continue; /* %% e desconhecido não consomem */
            if (n == 0) n = ++seq;                  /* mistura com sequencial: segue a contagem */
            else seq = n;
            if (n > W_MAXPOS) return -W_EINVAL;
            if (ty[n] == T_NONE) ty[n] = (unsigned char)t[k];
            if (n > maxp) maxp = n;
        }
        if (!s.conv) break;
    }
    for (int i = 1; i <= maxp; i++) A->tab[i] = fetch(&A->ap, ty[i]);
    return 0;
}

/* ---------------------------------------------------------------- partes da formatação */
/* corpo de string larga com largura/precisão em caracteres (%s, %ls, %c, desconhecido) */
static void put_wstr(wout_t *o, const spec_t *s, const wchar_t_ *w, size_t n) {
    int pad = s->width > (long long)n ? s->width - (int)n : 0;
    if (!(s->flags & F_MINUS)) wpad(o, pad, (s->flags & F_ZERO) ? '0' : ' ');
    for (size_t i = 0; i < n; i++) wput(o, w[i]);
    if (s->flags & F_MINUS) wpad(o, pad, ' ');
}

static size_t wlen_max(const wchar_t_ *w, int prec) {
    size_t n = 0;
    while ((prec < 0 || n < (size_t)prec) && w[n]) n++;
    return n;
}

/* %s com char *: converte com mbrtowc, no máximo prec caracteres */
static int put_mbs(wout_t *o, const spec_t *s, const char *mb) {
    mbst_t st; for (int i = 0; i < 128; i++) st.u.c[i] = 0;
    size_t cap = 64, n = 0;
    wchar_t_ stackbuf[64], *w = stackbuf;
    for (;;) {
        if (s->prec >= 0 && n >= (size_t)s->prec) break;
        wchar_t_ c;
        /* sem precisão o macOS limita ao strlen (sequência cortada no fim = incompleta); com precisão, a MB_CUR_MAX */
        size_t lim = 4;
        if (s->prec < 0) { lim = 0; while (lim < 4 && mb[lim]) lim++; if (!lim) break; }
        size_t r = mbrtowc(&c, mb, lim, &st);
        if (r == 0) break;
        /* inválida: EILSEQ (o mbrtowc do macOS põe); incompleta: -1 sem mexer no errno, como o __mbsconv de lá */
        if (r == (size_t)-1 || r == (size_t)-2) { if (w != stackbuf) free(w); return r == (size_t)-1 ? -W_EILSEQ : -W_NOERRNO; }
        if (n == cap) {
            wchar_t_ *nw = malloc(cap * 2 * sizeof(wchar_t_));
            if (!nw) { if (w != stackbuf) free(w); return -W_ENOMEM; }
            for (size_t i = 0; i < n; i++) nw[i] = w[i];
            if (w != stackbuf) free(w);
            w = nw; cap *= 2;
        }
        w[n++] = c;
        mb += r;
    }
    put_wstr(o, s, w, n);
    if (w != stackbuf) free(w);
    return 0;
}

/* número: monta o especificador estreito e formata com o snprintf do libSystem */
static int put_num(wout_t *o, const spec_t *s, arg_t a) {
    char nf[48]; int k = 0;
    nf[k++] = '%';
    if (s->flags & F_MINUS) nf[k++] = '-';
    if (s->flags & F_PLUS) nf[k++] = '+';
    if (s->flags & F_SPACE) nf[k++] = ' ';
    if (s->flags & F_HASH) nf[k++] = '#';
    if (s->flags & F_ZERO) nf[k++] = '0';
    if (s->flags & F_QUOTE) nf[k++] = '\'';
    nf[k++] = '*';
    if (s->prec >= 0) { nf[k++] = '.'; nf[k++] = '*'; }
    int conv = s->conv, t = arg_type(s);
    if (conv == 'D' || conv == 'O' || conv == 'U') conv += 'a' - 'A';
    if (t == T_INT) {
        if (s->len == L_HH) { nf[k++] = 'h'; nf[k++] = 'h'; }
        else if (s->len == L_H) nf[k++] = 'h';
    } else if (t == T_I64) { nf[k++] = 'l'; nf[k++] = 'l'; }
    else if (t == T_LDBL) nf[k++] = 'L';
    nf[k++] = (char)conv;
    nf[k] = 0;

    char small[256], *buf = small;
    int n = 0;
    /* com precisão o formato tem "*.*" (largura e precisão); sem, só "*" */
    for (int pass = 0; pass < 2; pass++) {
        size_t sz = pass ? (size_t)n + 1 : sizeof small;
        if (pass) { buf = malloc(sz); if (!buf) return -W_ENOMEM; }
        if (s->prec >= 0) {
            int w = s->width, pr = s->prec;
            n = t == T_INT ? snprintf(buf, sz, nf, w, pr, (int)a.i) :
                t == T_I64 ? snprintf(buf, sz, nf, w, pr, a.i) :
                t == T_DBL ? snprintf(buf, sz, nf, w, pr, a.d) :
                t == T_LDBL ? snprintf(buf, sz, nf, w, pr, a.ld) : snprintf(buf, sz, nf, w, pr, a.p);
        } else {
            int w = s->width;
            n = t == T_INT ? snprintf(buf, sz, nf, w, (int)a.i) :
                t == T_I64 ? snprintf(buf, sz, nf, w, a.i) :
                t == T_DBL ? snprintf(buf, sz, nf, w, a.d) :
                t == T_LDBL ? snprintf(buf, sz, nf, w, a.ld) : snprintf(buf, sz, nf, w, a.p);
        }
        if (n < 0 || (size_t)n < sz) break;
    }
    if (n < 0) { if (buf != small) free(buf); return -W_EOVERFLOW; }
    /* a saída numérica é ASCII, mas o separador do locale pode ser multibyte: decodifica */
    mbst_t st; for (int i = 0; i < 128; i++) st.u.c[i] = 0;
    for (int i = 0; i < n; ) {
        wchar_t_ c;
        size_t r = mbrtowc(&c, buf + i, (size_t)(n - i), &st);
        if (r == 0 || r > (size_t)(n - i)) { c = (unsigned char)buf[i]; r = 1; for (int j = 0; j < 128; j++) st.u.c[j] = 0; }
        wput(o, c);
        i += (int)r;
    }
    if (buf != small) free(buf);
    return 0;
}

static void store_n(const spec_t *s, void *p, long long v) {
    if (!p) return;
    switch (s->len) {
    case L_HH: *(signed char *)p = (signed char)v; break;
    case L_H: *(short *)p = (short)v; break;
    case L_L: case L_J: case L_Z: case L_T: *(long *)p = (long)v; break;
    case L_LL: *(long long *)p = v; break;
    default: *(int *)p = (int)v; break;
    }
}

/* ---------------------------------------------------------------- núcleo */
/* devolve 0 ou -errno; o->len tem o total produzido */
static int wformat(wout_t *o, const wchar_t_ *fmt, va_list ap) {
    args_t A;
    va_copy(A.ap, ap);
    A.positional = 0;
    for (const wchar_t_ *p = fmt; *p; p++) {
        if (*p != '%') continue;
        const wchar_t_ *q = p + 1;
        if (*q == '%') { p++; continue; }
        if (rd_pos(&q)) { A.positional = 1; break; }
        /* "%*3$d" também é posicional */
        spec_t s;
        q = parse_spec(p + 1, &s);
        if (!q) break;
        if (s.wpos > 0 || s.ppos > 0) { A.positional = 1; break; }
        p = q - 1;
        if (!s.conv) break;
    }
    int rc = 0;
    if (A.positional) { rc = load_positional(fmt, &A); if (rc) { va_end(A.ap); return rc; } }
    int seq = 0;

    const wchar_t_ *p = fmt;
    while (*p) {
        if (*p != '%') { wput(o, *p++); continue; }
        p++;
        if (*p == '%') { wput(o, '%'); p++; continue; }
        spec_t s;
        const wchar_t_ *q = parse_spec(p, &s);
        if (!q) { rc = -W_EOVERFLOW; break; }
        p = q;
        if (!s.conv) break;                           /* '%' no fim do formato */
        /* '*' de largura e precisão */
        if (s.wpos >= 0) {
            int v = A.positional ? (int)A.tab[s.wpos ? (seq = s.wpos) : ++seq].i : va_arg(A.ap, int);
            if (v < 0) { s.flags |= F_MINUS; v = v == (int)0x80000000 ? -1 : -v; if (v < 0) { rc = -W_EOVERFLOW; break; } }
            s.width = v;
        }
        if (s.ppos >= 0) {
            int v = A.positional ? (int)A.tab[s.ppos ? (seq = s.ppos) : ++seq].i : va_arg(A.ap, int);
            s.prec = v < 0 ? -1 : v;
        }
        int t = arg_type(&s);
        arg_t a; a.i = 0;
        if (t != T_NONE) {
            if (A.positional) a = A.tab[s.pos ? (seq = s.pos) : ++seq];
            else a = fetch(&A.ap, t);
        }
        switch (s.conv) {
        case 'c': case 'C': {
            wchar_t_ c;
            if (s.conv == 'C' || s.len == L_L) c = (wchar_t_)a.i;
            else {
                /* btowc do byte: em UTF-8, só ASCII é caractere sozinho */
                unsigned char b = (unsigned char)a.i;
                mbst_t st; for (int i = 0; i < 128; i++) st.u.c[i] = 0;
                char cb = (char)b;
                size_t r = mbrtowc(&c, &cb, 1, &st);
                if (r == (size_t)-1 || r == (size_t)-2) { rc = -W_EILSEQ; break; }
                if (r == 0) c = 0;
            }
            put_wstr(o, &s, &c, 1);
            break;
        }
        case 's': case 'S':
            if (s.conv == 'S' || s.len == L_L) {
                static const wchar_t_ nul[] = { '(', 'n', 'u', 'l', 'l', ')', 0 };
                const wchar_t_ *w = a.p ? (const wchar_t_ *)a.p : nul;
                put_wstr(o, &s, w, wlen_max(w, s.prec));
            } else if (!a.p) {
                static const wchar_t_ nul[] = { '(', 'n', 'u', 'l', 'l', ')', 0 };
                put_wstr(o, &s, nul, wlen_max(nul, s.prec));
            } else rc = put_mbs(o, &s, (const char *)a.p);
            break;
        case 'n':
            store_n(&s, a.p, (long long)o->len);
            break;
        case 'd': case 'i': case 'o': case 'u': case 'x': case 'X': case 'D': case 'O': case 'U':
        case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A': case 'p':
            rc = put_num(o, &s, a);
            break;
        default: {
            /* conversão desconhecida: o macOS imprime o próprio caractere, com a largura */
            wchar_t_ c = (wchar_t_)s.conv;
            put_wstr(o, &s, &c, 1);
            break;
        }
        }
        if (rc) break;
        if (o->err) { rc = -o->err; break; }
    }
    va_end(A.ap);
    if (!rc && o->err) rc = -o->err;
    if (!rc && o->len > W_INT_MAX) rc = -W_EOVERFLOW;
    return rc;
}

/* ---------------------------------------------------------------- API */
int vswprintf(wchar_t_ *ws, size_t n, const wchar_t_ *fmt, va_list ap) {
    if (n == 0) { cx_errno = W_EINVAL; return -1; }
    /* formata num buffer próprio, como o macOS: num erro (EILSEQ...) o buffer do usuário fica intacto */
    wout_t o = { 0, 0, 0, 1, 0 };
    int rc = wformat(&o, fmt, ap);
    if (rc) { free(o.buf); if (rc != -W_NOERRNO) cx_errno = -rc; return -1; }
    size_t k = o.len < n ? o.len : n - 1;
    for (size_t i = 0; i < k; i++) ws[i] = o.buf[i];
    ws[k] = 0;
    free(o.buf);
    if (o.len >= n) { cx_errno = W_EOVERFLOW; return -1; }
    return (int)o.len;
}
int swprintf(wchar_t_ *ws, size_t n, const wchar_t_ *fmt, ...) {
    va_list ap; va_start(ap, fmt); int r = vswprintf(ws, n, fmt, ap); va_end(ap); return r;
}

int vfwprintf(FILE *f, const wchar_t_ *fmt, va_list ap) {
    wout_t o = { 0, 0, 0, 1, 0 };
    int rc = wformat(&o, fmt, ap);
    if (rc) {
        /* erro na conversão de um argumento: o macOS descarta a saída que ainda estava no buffer de formatação */
        free(o.buf);
        if (rc != -W_NOERRNO) cx_errno = -rc;
        return -1;
    }
    size_t ok = o.len < o.cap ? o.len : o.cap;   /* o que de fato está no buffer */
    /* largo -> UTF-8, em blocos; um caractere que não codifica para a escrita ali com EILSEQ */
    char chunk[512]; size_t cl = 0; int bad = 0;
    mbst_t st; for (int i = 0; i < 128; i++) st.u.c[i] = 0;
    for (size_t i = 0; i < ok; i++) {
        if (cl + 8 > sizeof chunk) { if (fwrite(chunk, 1, cl, f) != cl) { bad = -1; break; } cl = 0; }
        size_t r = wcrtomb(chunk + cl, o.buf[i], &st);
        if (r == (size_t)-1) { bad = W_EILSEQ; break; }
        cl += r;
    }
    if (bad >= 0 && cl && fwrite(chunk, 1, cl, f) != cl) bad = -1;
    free(o.buf);
    if (bad > 0) { cx_errno = bad; return -1; }
    if (bad < 0) return -1;                          /* erro de escrita: errno do fwrite */
    return (int)o.len;
}
int fwprintf(FILE *f, const wchar_t_ *fmt, ...) {
    va_list ap; va_start(ap, fmt); int r = vfwprintf(f, fmt, ap); va_end(ap); return r;
}
int vwprintf(const wchar_t_ *fmt, va_list ap) { return vfwprintf(__stdoutp, fmt, ap); }
int wprintf(const wchar_t_ *fmt, ...) {
    va_list ap; va_start(ap, fmt); int r = vfwprintf(__stdoutp, fmt, ap); va_end(ap); return r;
}
