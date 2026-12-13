/*
 * mOS libSystem — libsystem_c: getopt, getopt_long e getopt_long_only com o comportamento da libc do macOS (que é a
 * do FreeBSD: getopt.c POSIX e getopt_long.c com GNU_COMPATIBLE).
 *
 * getopt: POSIX, sem permutação; para no primeiro não-opção e em "--"; ':' no começo do optstring cala as mensagens
 *   e devolve ':' para argumento ausente; "x::" é argumento opcional (só colado); optreset recomeça.
 * getopt_long/getopt_long_only: permuta os não-opções para o fim (menos com '+' no começo do optstring ou com
 *   POSIXLY_CORRECT no ambiente); '-' no começo devolve cada não-opção como a opção 1 (optarg = ele); "--nome",
 *   "--nome=valor", "--nome valor", abreviação única (a exata ganha; ambígua dá '?'); "W;" aceita "-W nome";
 *   getopt_long_only aceita "-nome" e cai na opção curta quando não há nome longo que case; optind = 0 reinicia.
 * As mensagens vão para o stderr com o nome do programa, com os mesmos textos do macOS.
 * Código próprio, escrito a partir do comportamento documentado (getopt(3), getopt_long(3)) e conferido contra o
 * macOS no teste de host (tools/getopt_hosttest.sh).
 */
#include "sys.h"
#include <stdarg.h>

struct option { const char *name; int has_arg; int *flag; int val; };
enum { no_argument = 0, required_argument = 1, optional_argument = 2 };

char *optarg;
int optind = 1, opterr = 1, optopt, optreset;

typedef struct cx_file FILE;
extern FILE *__stderrp;
int fprintf(FILE *f, const char *fmt, ...);
int vfprintf(FILE *f, const char *fmt, va_list ap);
int fputc(int c, FILE *f);
const char *getprogname(void);
char *getenv(const char *n);
char *strchr(const char *s, int c);
size_t strlen(const char *s);
int strncmp(const char *a, const char *b, size_t n);

#define EMSG ((char *)"")

static const char *g_prog;     /* getopt: o macOS põe argv[0] nas mensagens; getopt_long: getprogname() */
static void avisa(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const char *p = g_prog ? g_prog : getprogname();
    fprintf(__stderrp, "%s: ", p ? p : "");
    vfprintf(__stderrp, fmt, ap);
    fputc('\n', __stderrp);
    va_end(ap);
}

/* ================================================================ getopt (POSIX) */
int getopt(int nargc, char *const nargv[], const char *ostr) {
    static char *place = EMSG;
    const char *oli;
    if (!ostr) return -1;
    g_prog = nargc > 0 ? nargv[0] : 0;
    if (optreset || !*place) {
        optreset = 0;
        if (optind >= nargc || !nargv[optind] || *(place = nargv[optind]) != '-') { place = EMSG; return -1; }
        place++;
        optopt = *place++;
        if (optopt == '-' && !*place) { ++optind; place = EMSG; return -1; }       /* "--" */
        if (optopt == 0) {                                                       /* "-" sozinho */
            place = EMSG;
            if (!strchr(ostr, '-')) return -1;
            optopt = '-';
        }
    } else optopt = *place++;
    if (optopt == ':' || !(oli = strchr(ostr, optopt))) {
        if (!*place) ++optind;
        if (opterr && *ostr != ':') avisa("illegal option -- %c", optopt);
        return '?';
    }
    if (oli[1] != ':') {
        if (!*place) ++optind;
    } else {
        optarg = 0;
        if (*place) optarg = place;
        else if (oli[2] == ':') optarg = 0;                                     /* opcional: só colado */
        else if (nargc > ++optind) optarg = nargv[optind];
        else {
            place = EMSG;
            ++optind;                /* a libc do macOS deixa optind uma posição além de argc aqui */
            if (*ostr == ':') return ':';
            if (opterr) avisa("option requires an argument -- %c", optopt);
            return '?';
        }
        place = EMSG;
        ++optind;
    }
    return optopt;
}

/* ================================================================ getopt_long */
#define FLAG_PERMUTE 0x01
#define FLAG_ALLARGS 0x02
#define FLAG_LONGONLY 0x04

static char *lplace = EMSG;          /* posição dentro do argumento atual */
static int nonopt_start = -1, nonopt_end = -1;
static int posixly_correct = -1;
enum { NO_PREFIX = -1, D_PREFIX = 0, DD_PREFIX, W_PREFIX };
static int dash_prefix = NO_PREFIX;

static int gcd(int a, int b) { while (b) { int c = a % b; a = b; b = c; } return a; }

/* troca o bloco [panonopt_start, panonopt_end) de não-opções com o bloco de opções que vem depois (até opt_end) */
static void permute_args(int panonopt_start, int panonopt_end, int opt_end, char *const *nargv) {
    int nnonopts = panonopt_end - panonopt_start, nopts = opt_end - panonopt_end;
    if (nnonopts <= 0 || nopts <= 0) return;
    int ncycle = gcd(nnonopts, nopts), cyclelen = (opt_end - panonopt_start) / ncycle;
    char **v = (char **)nargv;
    for (int i = 0; i < ncycle; i++) {
        int cstart = panonopt_end + i, pos = cstart;
        for (int j = 0; j < cyclelen; j++) {
            if (pos >= panonopt_end) pos -= nnonopts; else pos += nopts;
            char *swap = v[pos];
            v[pos] = v[cstart];
            v[cstart] = swap;
        }
    }
}

static const char *prefixo(void) {
    return dash_prefix == D_PREFIX ? "-" : dash_prefix == DD_PREFIX ? "--" : dash_prefix == W_PREFIX ? "-W " : "";
}

/* BADCH é '?'; BADARG é ':' com ':' no começo do optstring */
static int parse_long(char *const *nargv, const char *options, const struct option *lo, int *idx, int short_too,
                      int flags, int print_err) {
    char *current = lplace;
    const char *has_equal;
    size_t len;
    int match = -1, exact = 0, second_partial = 0;
    optind++;
    if ((has_equal = strchr(current, '='))) { len = (size_t)(has_equal - current); has_equal++; }
    else len = strlen(current);
    for (int i = 0; lo[i].name; i++) {
        if (strncmp(current, lo[i].name, len)) continue;
        if (strlen(lo[i].name) == len) { match = i; exact = 1; break; }
        if (short_too && len == 1) continue;           /* "-x" curto conhecido não vira abreviação de longo */
        if (match == -1) match = i;
        else if ((flags & FLAG_LONGONLY) || lo[i].has_arg != lo[match].has_arg || lo[i].flag != lo[match].flag ||
                 lo[i].val != lo[match].val)
            second_partial = 1;
    }
    if (!exact && second_partial) {
        if (print_err) avisa("option `%s%.*s' is ambiguous", prefixo(), (int)len, current);
        optopt = 0;
        return '?';
    }
    if (match != -1) {
        if (lo[match].has_arg == no_argument && has_equal) {
            if (print_err) avisa("option `%s%.*s' doesn't allow an argument", prefixo(), (int)len, current);
            optopt = lo[match].flag ? 0 : lo[match].val;
            return '?';
        }
        if (lo[match].has_arg == required_argument || lo[match].has_arg == optional_argument) {
            if (has_equal) optarg = (char *)has_equal;
            else if (lo[match].has_arg == required_argument) optarg = nargv[optind++];   /* pode ser NULL */
        }
        if (lo[match].has_arg == required_argument && !optarg) {
            if (print_err) avisa("option `%s%s' requires an argument", prefixo(), current);
            optopt = lo[match].flag ? 0 : lo[match].val;
            --optind;
            return *options == ':' ? ':' : '?';
        }
    } else {
        if (short_too) { --optind; return -1; }
        if (print_err) avisa("unrecognized option `%s%s'", prefixo(), current);
        optopt = 0;
        return '?';
    }
    if (idx) *idx = match;
    if (lo[match].flag) { *lo[match].flag = lo[match].val; return 0; }
    return lo[match].val;
}

static int getopt_internal(int nargc, char *const *nargv, const char *options, const struct option *lo, int *idx,
                           int flags) {
    const char *oli;
    int optchar, short_too;
    if (!options) return -1;
    g_prog = 0;                      /* o getopt_long do macOS avisa com warnx: nome de getprogname() */
    if (optind == 0) optind = optreset = 1;          /* extensão do GNU: optind = 0 reinicia */
    if (posixly_correct == -1 || optreset) posixly_correct = getenv("POSIXLY_CORRECT") != 0;
    if (*options == '-') flags |= FLAG_ALLARGS;
    else if (posixly_correct || *options == '+') flags &= ~FLAG_PERMUTE;
    if (*options == '+' || *options == '-') options++;
    int print_err = opterr && *options != ':';
    optarg = 0;
    if (optreset) nonopt_start = nonopt_end = -1;
start:
    if (optreset || !*lplace) {
        optreset = 0;
        if (optind >= nargc) {                       /* fim do vetor */
            lplace = EMSG;
            if (nonopt_end != -1) {
                permute_args(nonopt_start, nonopt_end, optind, nargv);
                optind -= nonopt_end - nonopt_start;
            } else if (nonopt_start != -1) optind = nonopt_start;
            nonopt_start = nonopt_end = -1;
            return -1;
        }
        /* "-" sozinho é sempre não-opção, mesmo com '-' no optstring (assim no macOS) */
        if (*(lplace = nargv[optind]) != '-' || lplace[1] == '\0') {
            lplace = EMSG;                           /* não-opção */
            if (flags & FLAG_ALLARGS) { optarg = nargv[optind++]; return 1; }
            if (!(flags & FLAG_PERMUTE)) return -1;
            if (nonopt_start == -1) nonopt_start = optind;
            else if (nonopt_end != -1) {
                permute_args(nonopt_start, nonopt_end, optind, nargv);
                nonopt_start = optind - (nonopt_end - nonopt_start);
                nonopt_end = -1;
            }
            optind++;
            goto start;
        }
        if (nonopt_start != -1 && nonopt_end == -1) nonopt_end = optind;
        /* "-" não faz nada; "--" termina */
        if (lplace[1] != '\0' && *++lplace == '-' && lplace[1] == '\0') {
            optind++;
            lplace = EMSG;
            if (nonopt_end != -1) {
                permute_args(nonopt_start, nonopt_end, optind, nargv);
                optind -= nonopt_end - nonopt_start;
            }
            nonopt_start = nonopt_end = -1;
            return -1;
        }
    }
    /* opção longa: há tabela, o argumento não é só "-", e começa com "--" ou é getopt_long_only */
    if (lo && lplace != nargv[optind] && (*lplace == '-' || (flags & FLAG_LONGONLY))) {
        short_too = 0;
        dash_prefix = D_PREFIX;
        if (*lplace == '-') {
            lplace++;                                /* --nome */
            if (!*lplace) return *options == ':' ? ':' : '?';
            dash_prefix = DD_PREFIX;
        } else if (*lplace != ':' && strchr(options, *lplace)) short_too = 1;
        optchar = parse_long(nargv, options, lo, idx, short_too, flags, print_err);
        if (optchar != -1) { lplace = EMSG; return optchar; }
    }
    if ((optchar = (int)*lplace++) == ':' || (optchar == '-' && *lplace != '\0') || !(oli = strchr(options, optchar))) {
        if (optchar == '-' && *lplace == '\0') return -1;
        if (!*lplace) ++optind;
        if (print_err) avisa(posixly_correct ? "illegal option -- %c" : "invalid option -- %c", optchar);
        optopt = optchar;
        return '?';
    }
    if (lo && optchar == 'W' && oli[1] == ';') {      /* -W nome-longo */
        if (*lplace) { /* colado */ }
        else if (++optind >= nargc) {
            lplace = EMSG;
            if (print_err) avisa("option requires an argument -- %c", optchar);
            optopt = optchar;
            return *options == ':' ? ':' : '?';
        } else lplace = nargv[optind];
        dash_prefix = W_PREFIX;
        optchar = parse_long(nargv, options, lo, idx, 0, flags, print_err);
        lplace = EMSG;
        return optchar;
    }
    if (*++oli != ':') {
        if (!*lplace) ++optind;
    } else {
        optarg = 0;
        if (*lplace) optarg = lplace;
        else if (oli[1] != ':') {
            if (++optind >= nargc) {
                lplace = EMSG;
                if (print_err) avisa("option requires an argument -- %c", optchar);
                optopt = optchar;
                return *options == ':' ? ':' : '?';
            } else optarg = nargv[optind];
        }
        lplace = EMSG;
        ++optind;
    }
    return optchar;
}

int getopt_long(int nargc, char *const *nargv, const char *options, const struct option *lo, int *idx) {
    return getopt_internal(nargc, nargv, options, lo, idx, FLAG_PERMUTE);
}

int getopt_long_only(int nargc, char *const *nargv, const char *options, const struct option *lo, int *idx) {
    return getopt_internal(nargc, nargv, options, lo, idx, FLAG_PERMUTE | FLAG_LONGONLY);
}
