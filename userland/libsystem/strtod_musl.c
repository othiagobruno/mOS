/*
 * mOS libSystem — strtod, strtof, strtold, atof, wcstod, wcstof, wcstold com o leitor de ponto flutuante do musl
 * (__floatscan, MIT, userland/third_party/musl/src/internal/floatscan.c): arredondamento correto para o modo
 * corrente, hexadecimal ("0x1.8p3"), "inf"/"infinity"/"nan"/"nan(...)", ERANGE no estouro e no subfluxo, e a
 * precisão de cada tipo (float, double e o long double de 80 bits do x86_64; no arm64 long double é double).
 *
 * Aqui ficam os tipos e as constantes que o floatscan.c pede e o leitor de string que faz o papel do FILE do musl:
 * como no sh_fromstring do musl, o buffer não tem fim (o NUL é lido como um caractere qualquer e devolvido),
 * shlim(f, 0) marca o ponto a partir do qual shcnt conta. O leitor serve tanto para char quanto para wchar_t de 32
 * bits (wcstod): o caractere largo fora do ASCII vira '@', que não casa com nada do formato (como no musl).
 */
#include "sys.h"

/* ---------------------------------------------------------------- o que o floatscan.c espera dos cabeçalhos */
#define LDBL_MANT_DIG __LDBL_MANT_DIG__
#define LDBL_MAX_EXP __LDBL_MAX_EXP__
#define LDBL_MIN_EXP __LDBL_MIN_EXP__
#define LDBL_EPSILON __LDBL_EPSILON__
#define LDBL_MAX __LDBL_MAX__
#define LDBL_MIN __LDBL_MIN__
#define DBL_MANT_DIG __DBL_MANT_DIG__
#define DBL_MIN_EXP __DBL_MIN_EXP__
#define FLT_MANT_DIG __FLT_MANT_DIG__
#define FLT_MIN_EXP __FLT_MIN_EXP__
#define INT_MAX __INT_MAX__
#define LLONG_MAX __LONG_LONG_MAX__
#define LLONG_MIN (-__LONG_LONG_MAX__ - 1LL)
#define EINVAL 22
#define ERANGE 34                       /* <errno.h> do macOS */
#define errno cx_errno
#define INFINITY __builtin_inff()
#define NAN __builtin_nanf("")

long double scalbnl(long double, int);
double scalbn(double, int);
long double fmodl(long double, long double);
long double copysignl(long double, long double);
long double fabsl(long double);
int isspace(int c);
int iswspace(int c);

/* o "FILE" do leitor */
typedef struct {
    const unsigned char *s8;            /* um dos dois */
    const int *s32;
    long pos, mark;
} mos_scanf_t;
#define FILE mos_scanf_t

static inline int sc_get(mos_scanf_t *f) {
    int c;
    if (f->s8) c = f->s8[f->pos];
    else { c = f->s32[f->pos]; if ((unsigned)c >= 128) c = '@'; }
    f->pos++;
    return c;
}
#define shgetc(f) sc_get(f)
#define shunget(f) ((void)(f)->pos--)
#define shlim(f, lim) ((void)(lim), (void)((f)->mark = (f)->pos))
#define shcnt(f) ((f)->pos - (f)->mark)

#pragma GCC visibility push(hidden)           /* __floatscan é interno: não vira export do libSystem */
#include "../third_party/musl/src/internal/floatscan.c"
#pragma GCC visibility pop

#undef FILE
#undef errno

/* ---------------------------------------------------------------- strtod e companhia */
/* errno como na libc do macOS, decidido pelo valor já no tipo pedido (o floatscan do musl decide antes do
 * arredondamento final e deixa passar casos, como o estouro de float em hexadecimal): ERANGE quando o resultado é
 * ±inf vindo de um número (não da palavra "inf"), quando é subnormal e inexato, ou quando é zero mas havia dígito
 * diferente de zero na mantissa. Subnormal exato só acontece aqui em hexadecimal (o bit mais baixo do número não fica
 * abaixo do menor subnormal do tipo); em decimal o subnormal conta sempre como inexato. Sem conversão, o errno fica
 * como estava (o musl põe EINVAL). Fora isso não mexe no errno. */
typedef struct { int nz, inf, hex, exato_em; long bit_baixo; } analise_t;
static int hexval(int c) { c |= 32; return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
/* olha o texto consumido: há dígito não zero? é "inf"? é hexadecimal e, se for, qual o expoente do bit mais baixo */
static analise_t analisa(const int *w, const unsigned char *c, long n) {
    analise_t a = {0, 0, 0, 0, 0};
    long i = 0;
#define CH(k) (c ? (int)c[k] : w[k])
    while (i < n && (CH(i) == '+' || CH(i) == '-' || CH(i) == ' ' || (CH(i) >= 9 && CH(i) <= 13))) i++;
    a.inf = i < n && (CH(i) | 32) == 'i';
    a.hex = i + 1 < n && CH(i) == '0' && (CH(i + 1) | 32) == 'x';
    if (a.hex) i += 2;
    long frac = 0, zeros_fim = 0;     /* dígitos depois do ponto; dígitos zero desde o último não zero */
    int ponto = 0, ultimo = 0;
    for (; i < n; i++) {
        int ch = CH(i);
        if (ch == '.') { ponto = 1; continue; }
        int d = a.hex ? hexval(ch) : (ch >= '0' && ch <= '9' ? ch - '0' : -1);
        if (d < 0) break;
        if (ponto) frac++;
        if (d) { a.nz = 1; ultimo = d; zeros_fim = 0; } else zeros_fim++;
    }
    if (a.hex && a.nz) {
        long e = 0; int neg = 0;
        if (i < n && (CH(i) | 32) == 'p') {
            i++;
            if (i < n && (CH(i) == '+' || CH(i) == '-')) { neg = CH(i) == '-'; i++; }
            for (; i < n && CH(i) >= '0' && CH(i) <= '9'; i++) if (e < 100000) e = e * 10 + (CH(i) - '0');
        }
        if (neg) e = -e;
        a.bit_baixo = e - 4 * frac + 4 * zeros_fim + __builtin_ctz((unsigned)ultimo);
        a.exato_em = 1;
    }
#undef CH
    return a;
}
static void ajusta_errno(int prec, long double y, const int *w, const unsigned char *c, long n, int sv) {
    long double v, mn;
    int subnorm_min;                                 /* expoente do menor subnormal do tipo */
    if (prec == 0) { float r = (float)y; v = r < 0 ? -r : r; mn = __FLT_MIN__; subnorm_min = __FLT_MIN_EXP__ - __FLT_MANT_DIG__; }
    else if (prec == 1) { double r = (double)y; v = r < 0 ? -r : r; mn = __DBL_MIN__; subnorm_min = __DBL_MIN_EXP__ - __DBL_MANT_DIG__; }
    else { v = y < 0 ? -y : y; mn = __LDBL_MIN__; subnorm_min = __LDBL_MIN_EXP__ - __LDBL_MANT_DIG__; }
    analise_t a = analisa(w, c, n);
    int range;
    if (v == __builtin_infl()) range = !a.inf;
    else if (v == 0) range = a.nz;
    else if (v < mn) range = !(a.exato_em && a.bit_baixo >= subnorm_min);
    else range = 0;
    cx_errno = range ? ERANGE : sv;
}

static long double strtox(const char *s, char **p, int prec) {
    mos_scanf_t f = {(const unsigned char *)s, 0, 0, 0};
    shlim(&f, 0);
    int sv = cx_errno;
    long double y = __floatscan(&f, prec, 1);
    long cnt = shcnt(&f);
    if (!cnt) f.pos = 0;
    if (y == y) ajusta_errno(prec, y, 0, (const unsigned char *)s, f.pos, sv); else cx_errno = sv;
    if (p) *p = (char *)s + f.pos;
    return y;
}

float strtof(const char *s, char **p) { return (float)strtox(s, p, 0); }
double strtod(const char *s, char **p) { return (double)strtox(s, p, 1); }
long double strtold(const char *s, char **p) { return strtox(s, p, 2); }
double atof(const char *s) { return strtod(s, 0); }

/* wcstod: o espaço largo (iswspace) do começo sai antes; o resto passa pelo mesmo leitor */
static long double wcstox(const int *s, int **p, int prec) {
    const int *t = s;
    while (iswspace(*t)) t++;
    mos_scanf_t f = {0, t, 0, 0};
    shlim(&f, 0);
    int sv = cx_errno;
    long double y = __floatscan(&f, prec, 1);
    long cnt = shcnt(&f);
    if (!cnt) { if (p) *p = (int *)s; cx_errno = sv; return y; }
    if (y == y) ajusta_errno(prec, y, t, 0, f.pos, sv); else cx_errno = sv;
    if (p) *p = (int *)t + f.pos;
    return y;
}

float wcstof(const int *s, int **p) { return (float)wcstox(s, p, 0); }
double wcstod(const int *s, int **p) { return (double)wcstox(s, p, 1); }
long double wcstold(const int *s, int **p) { return wcstox(s, p, 2); }
