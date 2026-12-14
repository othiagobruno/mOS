/*
 * mOS libSystem — núcleo do NSPredicate/NSExpression (ver fdn_pred_core.h).
 *
 * Gramática (a do "Predicate Format String Syntax" da Apple, com o que o macOS faz de verdade):
 *   OR < AND < NOT; "&&", "||" e "!" valem; cadeias do mesmo tipo viram um composto só, mesmo com parênteses;
 *   NOT NOT some; NONE vira NOT ANY; SOME = ANY.
 *   comparação: [ANY|ALL|NONE|SOME] expr op[cdnl] expr, op = == = != <> < <= =< > >= => MATCHES LIKE BEGINSWITH
 *   ENDSWITH IN CONTAINS BETWEEN UTI-CONFORMS-TO UTI-EQUALS.
 *   expressão: + - (esquerda), * / (esquerda), ** (esquerda), menos unário (vira 0 - x; antes de número é literal),
 *   sufixos [FIRST|LAST|SIZE|n|"chave"] e .caminho; primários: números (inteiro, real, 0x), strings '..' ".." com
 *   escapes, TRUE/YES FALSE/NO NULL/NIL SELF FIRST LAST SIZE ANYKEY, $variável, %@ %K %d %f %s %c, {agregado},
 *   FUNCTION(alvo, 'seletor', args), SUBQUERY(coleção, $x, predicado), TERNARY(pred, sim, não), CAST(x, 'Classe'),
 *   funções do _NSPredicateUtilities (sum:, raise:toPower:, now()...) e caminhos com @operadores e #escape.
 * Texto: o predicateFormat do macOS (compostos filhos entre parênteses, operadores aritméticos filhos também,
 *   constantes como o NSNumber e o NSString as escrevem, palavras reservadas do caminho com '#').
 * Avaliação: as regras do macOS para nil/NSNull, coleções, opções [cd], aritmética inteira × real e erros.
 */
#include "fdn_pred_core.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#ifndef MOS_HOST_TEST   /* o kshim não declara estes; a libSystem define */
double strtod(const char *s, char **end);
unsigned long long strtoull(const char *s, char **end, int base);
double fmod(double x, double y);
double log10(double x);
double exp(double x);
double trunc(double x);
int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
#endif

#define LLMAX 0x7fffffffffffffffLL
/* double para inteiro sem UB: satura e NaN vira 0 */
static long long d2ll(double d) { return d != d ? 0 : d >= 9.2233720368547758e18 ? LLMAX : d <= -9.2233720368547758e18 ? -LLMAX - 1 : (long long)d; }

/* ================================================================ texto crescente */
typedef struct { char *p; size_t n, cap; } sb_t;
static void sb_addn(sb_t *b, const char *s, size_t n) {
    if (b->n + n + 1 > b->cap) {
        b->cap = (b->n + n + 1) * 2 + 32;
        b->p = realloc(b->p, b->cap);
    }
    memcpy(b->p + b->n, s, n);
    b->n += n;
    b->p[b->n] = 0;
}
static void sb_add(sb_t *b, const char *s) { sb_addn(b, s, strlen(s)); }
static void sb_addf(sb_t *b, const char *fmt, ...) {
    char t[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(t, sizeof t, fmt, ap);
    va_end(ap);
    if (n > 0) sb_addn(b, t, (size_t)n < sizeof t ? (size_t)n : sizeof t - 1);
}
static char *xstrdup(const char *s) { size_t n = strlen(s); char *r = malloc(n + 1); memcpy(r, s, n + 1); return r; }
static char *xstrndup(const char *s, size_t n) { char *r = malloc(n + 1); memcpy(r, s, n); r[n] = 0; return r; }

/* ================================================================ nós */
fp_node *fp_new(int kind) { fp_node *n = calloc(1, sizeof *n); n->refs = 1; n->kind = kind; return n; }
fp_node *fp_retain(fp_node *n) { if (n) n->refs++; return n; }
void fp_release(const fv_ops *o, fp_node *n) {
    if (!n || --n->refs > 0) return;
    if (n->value && o->release) o->release(n->value);
    free(n->str);
    fp_release(o, n->operand);
    for (int i = 0; i < n->nargs; i++) fp_release(o, n->args[i]);
    free(n->args);
    fp_release(o, n->a);
    fp_release(o, n->b);
    fp_release(o, n->c);
    free(n);
}
fp_node *fp_const(const fv_ops *o, fv_t v) { fp_node *n = fp_new(FX_CONST); n->value = v && o->retain ? o->retain(v) : v; return n; }
fp_node *fp_keypath(const char *kp) { fp_node *n = fp_new(FX_KEYPATH); n->str = xstrdup(kp); return n; }
fp_node *fp_var(const char *name) { fp_node *n = fp_new(FX_VAR); n->str = xstrdup(name); return n; }
fp_node *fp_func(const char *name, fp_node *operand, fp_node **args, int nargs) {
    fp_node *n = fp_new(FX_FUNC);
    n->str = xstrdup(name);
    n->operand = operand;
    if (nargs) { n->args = malloc((size_t)nargs * sizeof *n->args); memcpy(n->args, args, (size_t)nargs * sizeof *n->args); }
    n->nargs = nargs;
    return n;
}
fp_node *fp_cmp(fp_node *l, fp_node *r, int mod, int op, int opts) {
    fp_node *n = fp_new(FP_CMP);
    n->a = l; n->b = r; n->mod = mod; n->op = op; n->opts = opts;
    return n;
}
fp_node *fp_compound(int kind, fp_node **subs, int k) {
    fp_node *n = fp_new(kind);
    if (k) { n->args = malloc((size_t)k * sizeof *n->args); memcpy(n->args, subs, (size_t)k * sizeof *n->args); }
    n->nargs = k;
    return n;
}
static void args_push(fp_node ***v, int *n, int *cap, fp_node *x) {
    if (*n == *cap) { *cap = *cap ? *cap * 2 : 4; *v = realloc(*v, (size_t)*cap * sizeof **v); }
    (*v)[(*n)++] = x;
}
static fp_node *func2(const char *name, fp_node *a, fp_node *b) { fp_node *v[2] = { a, b }; return fp_func(name, 0, v, 2); }

/* ================================================================ palavras reservadas */
static const char *const reserved[] = {
    "AND", "OR", "IN", "NOT", "ALL", "ANY", "SOME", "NONE", "LIKE", "CASEINSENSITIVE", "CI", "MATCHES", "CONTAINS",
    "BEGINSWITH", "ENDSWITH", "BETWEEN", "NULL", "NIL", "SELF", "TRUE", "YES", "FALSE", "NO", "FIRST", "LAST", "SIZE",
    "ANYKEY", "SUBQUERY", "FETCH", "CAST", "TRUEPREDICATE", "FALSEPREDICATE", "UTI-CONFORMS-TO", "UTI-EQUALS", 0
};
static int ieq(const char *a, size_t n, const char *b) {
    size_t i = 0;
    for (; i < n && b[i]; i++) {
        char x = a[i], y = b[i];
        if (x >= 'a' && x <= 'z') x = (char)(x - 32);
        if (x != y) return 0;
    }
    return i == n && !b[i];
}
static int is_reserved(const char *s, size_t n) {
    for (int i = 0; reserved[i]; i++) if (ieq(s, n, reserved[i])) return 1;
    return 0;
}

/* ================================================================ análise */
typedef struct {
    const fv_ops *o;
    const char *s;
    size_t i;
    const farg_t *args;
    int nargs, ai;
    ferr_t *e;
    int fail;
} px_t;
typedef struct { size_t i; int ai; } psave_t;
static psave_t save(px_t *p) { psave_t s = { p->i, p->ai }; return s; }
static void restore(px_t *p, psave_t s) { p->i = s.i; p->ai = s.ai; p->fail = 0; }
static int idch(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c >= 0x80; }
static void ws(px_t *p) { while (p->s[p->i] == ' ' || p->s[p->i] == '\t' || p->s[p->i] == '\n' || p->s[p->i] == '\r') p->i++; }
static char peek(px_t *p) { ws(p); return p->s[p->i]; }
static int lit(px_t *p, const char *t) {   /* pontuação */
    ws(p);
    size_t n = strlen(t);
    if (strncmp(p->s + p->i, t, n)) return 0;
    p->i += n;
    return 1;
}
/* palavra-chave sem diferença de caixa, inteira (não seguida de letra) */
static int kw(px_t *p, const char *w) {
    ws(p);
    size_t n = strlen(w);
    for (size_t k = 0; k < n; k++) {
        char x = p->s[p->i + k], y = w[k];
        if (!x) return 0;
        if (x >= 'a' && x <= 'z') x = (char)(x - 32);
        if (x != y) return 0;
    }
    if (idch((unsigned char)p->s[p->i + n]) || p->s[p->i + n] == '-') return 0;
    p->i += n;
    return 1;
}
static void *bad(px_t *p) { p->fail = 1; return 0; }

static fp_node *pred_or(px_t *p);
static fp_node *expr(px_t *p);

static fv_t mknum_i(const fv_ops *o, long long v) { fnum_t n = { FN_INT, v, 0, (double)v, {0} }; return o->mk_num(&n); }
static fv_t mknum_u(const fv_ops *o, unsigned long long v) { fnum_t n = { FN_UINT, 0, v, (double)v, {0} }; return o->mk_num(&n); }
static fv_t mknum_d(const fv_ops *o, double v) { fnum_t n = { FN_DOUBLE, d2ll(v), 0, v, {0} }; return o->mk_num(&n); }
static fp_node *constv(px_t *p, fv_t v) { fp_node *n = fp_const(p->o, v); return n; }

/* número literal; neg = já veio o '-' */
static fp_node *number(px_t *p, int neg) {
    const char *s = p->s + p->i;
    size_t k = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        k = 2;
        while ((s[k] >= '0' && s[k] <= '9') || (s[k] >= 'a' && s[k] <= 'f') || (s[k] >= 'A' && s[k] <= 'F')) k++;
        if (k == 2) return bad(p);
        unsigned long long u = strtoull(s + 2, 0, 16);
        p->i += k;
        return constv(p, u > (unsigned long long)LLMAX && !neg ? mknum_u(p->o, u) : mknum_i(p->o, neg ? -(long long)u : (long long)u));
    }
    if (s[0] == '0' && (s[1] == 'b' || s[1] == 'B' || s[1] == 'o' || s[1] == 'O')) {
        /* o macOS aceita 0b/0o e dá 0 (conferido: "a == 0b101" vira "a == 0") */
        k = 2;
        while (s[k] >= '0' && s[k] <= '9') k++;
        p->i += k;
        return constv(p, mknum_i(p->o, 0));
    }
    int real = 0;
    while (s[k] >= '0' && s[k] <= '9') k++;
    if (s[k] == '.') {
        real = 1;
        k++;
        size_t d0 = k;
        while (s[k] >= '0' && s[k] <= '9') k++;
        if (k == d0) return bad(p);         /* "1." não vale */
    }
    if (k == 0) return bad(p);
    if ((s[k] == 'e' || s[k] == 'E') && ((s[k + 1] >= '0' && s[k + 1] <= '9') ||
        ((s[k + 1] == '+' || s[k + 1] == '-') && s[k + 2] >= '0' && s[k + 2] <= '9'))) {
        real = 1;
        k += 2;
        while (s[k] >= '0' && s[k] <= '9') k++;
    }
    if (idch((unsigned char)s[k])) return bad(p);
    char *t = xstrndup(s, k);
    p->i += k;
    fv_t v;
    if (real) v = mknum_d(p->o, neg ? -strtod(t, 0) : strtod(t, 0));
    else {
        int over = 0;
        unsigned long long u = 0;
        for (size_t j = 0; t[j]; j++) {
            unsigned d = (unsigned)(t[j] - '0');
            if (u > (~0ULL - d) / 10) { over = 1; break; }
            u = u * 10 + d;
        }
        if (over) v = mknum_d(p->o, neg ? -strtod(t, 0) : strtod(t, 0));
        else if (neg) v = u > (unsigned long long)LLMAX + 1 ? mknum_d(p->o, -(double)u) : mknum_i(p->o, (long long)(0 - u));
        else v = u > (unsigned long long)LLMAX ? mknum_u(p->o, u) : mknum_i(p->o, (long long)u);
    }
    free(t);
    return constv(p, v);
}

static void put_utf8(sb_t *b, unsigned long c) {
    char t[4];
    if (c < 0x80) { t[0] = (char)c; sb_addn(b, t, 1); }
    else if (c < 0x800) { t[0] = (char)(0xC0 | (c >> 6)); t[1] = (char)(0x80 | (c & 63)); sb_addn(b, t, 2); }
    else if (c < 0x10000) { t[0] = (char)(0xE0 | (c >> 12)); t[1] = (char)(0x80 | ((c >> 6) & 63)); t[2] = (char)(0x80 | (c & 63)); sb_addn(b, t, 3); }
    else { t[0] = (char)(0xF0 | (c >> 18)); t[1] = (char)(0x80 | ((c >> 12) & 63)); t[2] = (char)(0x80 | ((c >> 6) & 63)); t[3] = (char)(0x80 | (c & 63)); sb_addn(b, t, 4); }
}
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
/* string literal; devolve malloc (0 = mal formada) */
static char *strlit(px_t *p, size_t *len) {
    char q = p->s[p->i];
    size_t i = p->i + 1;
    sb_t b = {0};
    sb_addn(&b, "", 0);
    for (;;) {
        char c = p->s[i];
        if (!c) { free(b.p); return 0; }
        if (c == q) { i++; break; }
        if (c == '\\' && p->s[i + 1]) {
            char x = p->s[i + 1];
            i += 2;
            switch (x) {
            case 'n': sb_add(&b, "\n"); break;
            case 't': sb_add(&b, "\t"); break;
            case 'r': sb_add(&b, "\r"); break;
            case 'a': sb_add(&b, "\a"); break;
            case 'b': sb_add(&b, "\b"); break;
            case 'f': sb_add(&b, "\f"); break;
            case 'v': sb_add(&b, "\v"); break;
            case 'u': case 'x': {
                int want = x == 'u' ? 4 : 2;
                unsigned long cp = 0;
                int got = 0;
                while (got < want && hexv(p->s[i]) >= 0) { cp = cp * 16 + (unsigned long)hexv(p->s[i]); i++; got++; }
                if (!got) { free(b.p); return 0; }
                put_utf8(&b, cp);
                break;
            }
            default:
                if (x >= '0' && x <= '7') {
                    unsigned long cp = (unsigned long)(x - '0');
                    for (int k = 0; k < 2 && p->s[i] >= '0' && p->s[i] <= '7'; k++) cp = cp * 8 + (unsigned long)(p->s[i++] - '0');
                    put_utf8(&b, cp);
                } else sb_addn(&b, &x, 1);
            }
            continue;
        }
        sb_addn(&b, &c, 1);
        i++;
    }
    p->i = i;
    *len = b.n;
    return b.p;
}

/* componente de caminho: [#]ident ou @ident; 0 = não há */
static char *path_comp(px_t *p, int first) {
    const char *s = p->s + p->i;
    size_t k = 0;
    int esc = 0;
    if (s[0] == '#') { esc = 1; k = 1; }
    else if (s[0] == '@') k = 1;
    size_t st = k;
    if (!((s[k] >= 'a' && s[k] <= 'z') || (s[k] >= 'A' && s[k] <= 'Z') || s[k] == '_' || (unsigned char)s[k] >= 0x80))
        return 0;
    while (idch((unsigned char)s[k])) k++;
    if (!esc && s[0] != '@' && is_reserved(s + st, k - st)) { (void)first; return 0; }
    p->i += k;
    return xstrndup(s + (esc ? 1 : 0), k - (esc ? 1 : 0));
}
/* .caminho depois de um primário: os componentes juntos por '.' */
static char *path_rest(px_t *p) {
    sb_t b = {0};
    while (p->s[p->i] == '.') {
        psave_t sv = save(p);
        p->i++;
        char *c = path_comp(p, 0);
        if (!c) { restore(p, sv); break; }
        if (b.n) sb_add(&b, ".");
        sb_add(&b, c);
        free(c);
    }
    return b.p;
}

static fp_node *arg_node(px_t *p) {
    const char *s = p->s + p->i;   /* em '%' */
    size_t k = 1;
    while (strchr("lqhztjL", s[k]) && s[k]) k++;
    char c = s[k];
    if (!c) return bad(p);
    p->i += k + 1;
    if (p->ai >= p->nargs) return bad(p);
    const farg_t *a = &p->args[p->ai++];
    const fv_ops *o = p->o;
    switch (a->conv) {
    case '@': return constv(p, a->v);
    case 'K': {
        const char *kp = a->v && o->kind(a->v) == FV_STR ? o->utf8(a->v) : 0;
        if (!kp) return bad(p);
        return fp_keypath(kp);
    }
    case 'd': return constv(p, mknum_i(o, a->i));
    case 'u': return constv(p, a->u > (unsigned long long)LLMAX ? mknum_u(o, a->u) : mknum_i(o, (long long)a->u));
    case 'f': return constv(p, mknum_d(o, a->d));
    case 's': return constv(p, a->s ? o->mk_str(a->s, strlen(a->s)) : 0);
    default: return bad(p);
    }
}

static const char *const known[] = {
    "sum:", "count:", "min:", "max:", "average:", "median:", "mode:", "stddev:", "add:to:", "from:subtract:",
    "multiply:by:", "divide:by:", "modulus:by:", "sqrt:", "log:", "ln:", "raise:toPower:", "exp:", "floor:",
    "ceiling:", "abs:", "trunc:", "uppercase:", "lowercase:", "random", "random:", "now", "bitwiseAnd:with:",
    "bitwiseOr:with:", "bitwiseXor:with:", "leftshift:by:", "rightshift:by:", "onesComplement:", "noindex:",
    "castObject:toType:", "objectFrom:withIndex:", "distanceToLocation:fromLocation:", "length:", 0
};
static int known_fn(const char *s, size_t k) {
    for (int j = 0; known[j]; j++) if (strlen(known[j]) == k && !memcmp(known[j], s, k)) return 1;
    return 0;
}
int fp_known_function(const char *name) { return name && known_fn(name, strlen(name)); }

/* nome de função do _NSPredicateUtilities: ident(:ident)*: seguido de '(' */
static char *func_name(px_t *p) {
    const char *s = p->s + p->i;
    size_t k = 0;
    for (;;) {
        size_t st = k;
        while (idch((unsigned char)s[k])) k++;
        if (k == st) break;
        if (s[k] == ':') { k++; continue; }
        break;
    }
    if (!k || s[k] != '(') return 0;
    if (!(s[0] >= 'a' && s[0] <= 'z') && !(s[0] >= 'A' && s[0] <= 'Z')) return 0;
    /* "now(" e "sum:(", mas não um caminho reservado */
    if (!known_fn(s, k)) return 0;   /* função que o _NSPredicateUtilities não tem: o macOS recusa o formato */
    char *n = xstrndup(s, k);
    p->i += k;
    return n;
}

static int arglist(px_t *p, fp_node ***v, int *n) {   /* "(" já lido; lê até ")" */
    int cap = 0;
    *v = 0; *n = 0;
    if (lit(p, ")")) return 1;
    for (;;) {
        fp_node *x = expr(p);
        if (!x) return 0;
        args_push(v, n, &cap, x);
        if (lit(p, ")")) return 1;
        if (!lit(p, ",")) return 0;
    }
}
static void free_list(const fv_ops *o, fp_node **v, int n) { for (int i = 0; i < n; i++) fp_release(o, v[i]); free(v); }

/* CAST com constantes: o macOS já resolve na análise */
static fp_node *cast_node(px_t *p, fp_node *x, fp_node *t) {
    const fv_ops *o = p->o;
    if (x->kind == FX_CONST && t->kind == FX_CONST && t->value && o->kind(t->value) == FV_STR) {
        const char *cls = o->utf8(t->value);
        fv_t v = x->value;
        int k = v ? o->kind(v) : FV_NIL;
        fv_t r = 0;
        int done = 0;
        if (!strcmp(cls, "NSDate") && k == FV_NUM) {
            fnum_t nv; o->num(v, &nv);
            double d = nv.type == FN_INT ? (double)nv.i : nv.type == FN_UINT ? (double)nv.u : nv.type == FN_DEC ? fdn_dec_to_double(&nv.dec) : nv.d;
            r = o->mk_date(d); done = 1;
        } else if (!strcmp(cls, "NSNumber") && k == FV_STR) {
            const char *s = o->utf8(v);
            char *end = 0;
            double d = strtod(s, &end);
            if (!*s || (end && *end)) {
                fv_raise(p->e, "NSInternalInconsistencyException", "Can't convert '%s' to NSNumber", s);
                fp_release(o, x); fp_release(o, t);
                return 0;
            }
            int integral = !strchr(s, '.') && !strchr(s, 'e') && !strchr(s, 'E');
            r = integral ? mknum_i(o, d2ll(d)) : mknum_d(o, d); done = 1;
        } else if (!strcmp(cls, "NSNumber") && k == FV_NUM) { r = v; done = 1; }
        else if (!strcmp(cls, "NSString") && k == FV_STR) { r = v; done = 1; }
        else if (!strcmp(cls, "NSString") && k == FV_NUM) {
            char *t2 = fp_format(o, x);
            r = o->mk_str(t2, strlen(t2)); free(t2); done = 1;
        }
        if (done) { fp_node *c = constv(p, r); fp_release(o, x); fp_release(o, t); return c; }
    }
    return func2("castObject:toType:", x, t);
}

static fp_node *pred_inner(px_t *p);

static fp_node *primary(px_t *p) {
    const fv_ops *o = p->o;
    char c = peek(p);
    const char *s = p->s + p->i;
    if (!c) return bad(p);
    if ((c >= '0' && c <= '9') || (c == '.' && s[1] >= '0' && s[1] <= '9')) {
        if (c == '.') {   /* ".5" */
            size_t k = 1;
            while (s[k] >= '0' && s[k] <= '9') k++;
            char *t = xstrndup(s, k);
            p->i += k;
            fv_t v = mknum_d(o, strtod(t, 0));
            free(t);
            return constv(p, v);
        }
        return number(p, 0);
    }
    if (c == '\'' || c == '"') {
        size_t n;
        char *t = strlit(p, &n);
        if (!t) return bad(p);
        fv_t v = o->mk_str(t, n);
        free(t);
        return constv(p, v);
    }
    if (c == '%') return arg_node(p);
    if (c == '$') {
        p->i++;
        size_t k = 0;
        while (idch((unsigned char)p->s[p->i + k])) k++;
        if (!k) return bad(p);
        fp_node *v = fp_new(FX_VAR);
        v->str = xstrndup(p->s + p->i, k);
        p->i += k;
        return v;
    }
    if (c == '{') {
        p->i++;
        fp_node **v = 0; int n = 0, cap = 0;
        if (!lit(p, "}")) {
            for (;;) {
                fp_node *x = expr(p);
                if (!x) { free_list(o, v, n); return bad(p); }
                args_push(&v, &n, &cap, x);
                if (lit(p, "}")) break;
                if (!lit(p, ",")) { free_list(o, v, n); return bad(p); }
            }
        }
        fp_node *a = fp_compound(FX_AGG, v, n);
        free(v);
        return a;
    }
    if (c == '(') {
        p->i++;
        fp_node *x = expr(p);
        if (!x || !lit(p, ")")) { fp_release(o, x); return bad(p); }
        x->parens = 1;
        return x;
    }
    if (kw(p, "TRUE") || kw(p, "YES")) return constv(p, o->mk_bool(1));
    if (kw(p, "FALSE") || kw(p, "NO")) return constv(p, o->mk_bool(0));
    if (kw(p, "NULL") || kw(p, "NIL")) return constv(p, 0);
    if (kw(p, "SELF")) {
        if (p->s[p->i] == '.' && (p->s[p->i + 1] == '@' || p->s[p->i + 1] == '#' || idch((unsigned char)p->s[p->i + 1]))) {
            char *r = path_rest(p);
            if (!r) return fp_new(FX_SELF);
            fp_node *k = fp_keypath(r);
            free(r);
            return k;
        }
        return fp_new(FX_SELF);
    }
    {
        static const char *const sym[] = { "FIRST", "LAST", "SIZE", 0 };
        for (int k = 0; sym[k]; k++) if (kw(p, sym[k])) { fp_node *n = fp_new(FX_SYMBOLIC); n->str = xstrdup(sym[k]); return n; }
    }
    if (kw(p, "ANYKEY")) return fp_new(FX_ANYKEY);
    if (kw(p, "FUNCTION")) {
        if (!lit(p, "(")) return bad(p);
        fp_node **v; int n;
        if (!arglist(p, &v, &n) || n < 2 || v[1]->kind != FX_CONST || !v[1]->value || o->kind(v[1]->value) != FV_STR) {
            if (!p->fail) { free_list(o, v, n); return bad(p); }
            return 0;
        }
        fp_node *f = fp_func(o->utf8(v[1]->value), v[0], v + 2, n - 2);
        fp_release(o, v[1]);
        free(v);
        return f;
    }
    if (kw(p, "SUBQUERY")) {
        if (!lit(p, "(")) return bad(p);
        fp_node *col = expr(p);
        if (!col || !lit(p, ",") || peek(p) != '$') { fp_release(o, col); return bad(p); }
        p->i++;
        size_t k = 0;
        while (idch((unsigned char)p->s[p->i + k])) k++;
        if (!k) { fp_release(o, col); return bad(p); }
        char *var = xstrndup(p->s + p->i, k);
        p->i += k;
        fp_node *pr = 0;
        if (!lit(p, ",") || !(pr = pred_or(p)) || !lit(p, ")")) { fp_release(o, col); fp_release(o, pr); free(var); return bad(p); }
        fp_node *n = fp_new(FX_SUBQUERY);
        n->a = col; n->b = pr; n->str = var;
        return n;
    }
    if (kw(p, "TERNARY")) {
        if (!lit(p, "(")) return bad(p);
        fp_node *pr = pred_or(p), *t = 0, *f = 0;
        if (!pr || !lit(p, ",") || !(t = expr(p)) || !lit(p, ",") || !(f = expr(p)) || !lit(p, ")")) {
            fp_release(o, pr); fp_release(o, t); fp_release(o, f);
            return bad(p);
        }
        fp_node *n = fp_new(FX_COND);
        n->a = pr; n->b = t; n->c = f;
        return n;
    }
    if (kw(p, "CAST")) {
        if (!lit(p, "(")) return bad(p);
        fp_node *x = expr(p), *t = 0;
        if (!x || !lit(p, ",") || !(t = expr(p)) || !lit(p, ")")) { fp_release(o, x); fp_release(o, t); return bad(p); }
        return cast_node(p, x, t);
    }
    if (kw(p, "FETCH")) return bad(p);
    {   /* função do _NSPredicateUtilities */
        psave_t sv = save(p);
        char *fn = func_name(p);
        if (fn) {
            p->i++;   /* '(' */
            fp_node **v; int n;
            if (!arglist(p, &v, &n)) { free(fn); free_list(o, v, n); return bad(p); }
            fp_node *f = fp_func(fn, 0, v, n);
            free(fn); free(v);
            return f;
        }
        restore(p, sv);
    }
    {   /* caminho */
        char *c1 = path_comp(p, 1);
        if (!c1) return bad(p);
        sb_t b = {0};
        sb_add(&b, c1);
        free(c1);
        char *r = path_rest(p);
        if (r) { sb_add(&b, "."); sb_add(&b, r); free(r); }
        fp_node *k = fp_keypath(b.p);
        free(b.p);
        return k;
    }
}

static fp_node *postfix(px_t *p) {
    fp_node *x = primary(p);
    while (x) {
        if (p->s[p->i] == '[' || (peek(p) == '[')) {
            p->i++;
            fp_node *ix;
            static const char *const sym[] = { "FIRST", "LAST", "SIZE", 0 };
            ix = 0;
            for (int k = 0; sym[k] && !ix; k++) if (kw(p, sym[k])) { ix = fp_new(FX_SYMBOLIC); ix->str = xstrdup(sym[k]); }
            if (!ix) ix = expr(p);
            if (!ix || !lit(p, "]")) { fp_release(p->o, x); fp_release(p->o, ix); return bad(p); }
            x = func2("objectFrom:withIndex:", x, ix);
            continue;
        }
        if (p->s[p->i] == '.' && x->kind == FX_KEYPATH) {   /* "%K.v": o caminho continua */
            char *r = path_rest(p);
            if (!r) break;
            size_t a = strlen(x->str), b = strlen(r);
            x->str = realloc(x->str, a + b + 2);
            x->str[a] = '.';
            memcpy(x->str + a + 1, r, b + 1);
            free(r);
            continue;
        }
        if (p->s[p->i] == '.') {
            char *r = path_rest(p);
            if (!r) break;
            fp_node *k = fp_keypath(r);
            free(r);
            fp_node *v[1] = { k };
            x = fp_func("valueForKeyPath:", x, v, 1);
            continue;
        }
        break;
    }
    return x;
}

static fp_node *unary(px_t *p) {
    char c = peek(p);
    if (c == '~') {
        p->i++;
        fp_node *x = unary(p);
        return x ? fp_func("onesComplement:", 0, &x, 1) : 0;
    }
    if (c == '-') {
        const char *s = p->s + p->i + 1;
        if ((s[0] >= '0' && s[0] <= '9') || (s[0] == '.' && s[1] >= '0' && s[1] <= '9')) {
            p->i++;
            if (s[0] == '.') {
                size_t k = 1;
                while (s[k] >= '0' && s[k] <= '9') k++;
                char *t = xstrndup(s, k);
                p->i += k;
                fv_t v = mknum_d(p->o, -strtod(t, 0));
                free(t);
                return constv(p, v);
            }
            return number(p, 1);
        }
        p->i++;
        fp_node *x = unary(p);
        if (!x) return 0;
        return func2("from:subtract:", constv(p, mknum_i(p->o, 0)), x);
    }
    return postfix(p);
}
static fp_node *power(px_t *p) {
    fp_node *l = unary(p);
    while (l && lit(p, "**")) {
        fp_node *r = unary(p);
        if (!r) { fp_release(p->o, l); return 0; }
        l = func2("raise:toPower:", l, r);
    }
    return l;
}
static fp_node *term(px_t *p) {
    fp_node *l = power(p);
    while (l) {
        ws(p);
        const char *s = p->s + p->i;
        const char *fn = 0;
        if (s[0] == '*' && s[1] != '*') fn = "multiply:by:";
        else if (s[0] == '/') fn = "divide:by:";
        if (!fn) break;
        p->i++;
        fp_node *r = power(p);
        if (!r) { fp_release(p->o, l); return 0; }
        l = func2(fn, l, r);
    }
    return l;
}
static fp_node *additive(px_t *p) {
    fp_node *l = term(p);
    while (l) {
        ws(p);
        const char *s = p->s + p->i;
        const char *fn = 0;
        if (s[0] == '+') fn = "add:to:";
        else if (s[0] == '-') fn = "from:subtract:";
        if (!fn) break;
        p->i++;
        fp_node *r = term(p);
        if (!r) { fp_release(p->o, l); return 0; }
        l = func2(fn, l, r);
    }
    return l;
}

/* Na Foundation os operadores de bits têm a mesma precedência, abaixo da soma.
 * && e || pertencem à expressão lógica que envolve a comparação. */
static fp_node *bitwise(px_t *p) {
    fp_node *l = additive(p);
    while (l) {
        ws(p);
        const char *s = p->s + p->i;
        const char *fn;
        if (*s == '&' && s[1] != '&') fn = "bitwiseAnd:with:";
        else if (*s == '|' && s[1] != '|') fn = "bitwiseOr:with:";
        else if (*s == '^') fn = "bitwiseXor:with:";
        else if (*s == '<' && s[1] == '<') fn = "leftshift:by:";
        else if (*s == '>' && s[1] == '>') fn = "rightshift:by:";
        else break;
        p->i += (*s == '<' || *s == '>') ? 2 : 1;
        fp_node *r = additive(p);
        if (!r) { fp_release(p->o, l); return 0; }
        l = func2(fn, l, r);
    }
    return l;
}

/* {..} UNION/INTERSECT/MINUS {..}: o mais fraco das expressões */
static fp_node *expr(px_t *p) {
    fp_node *l = bitwise(p);
    while (l) {
        int k = kw(p, "UNION") ? FX_UNION : kw(p, "INTERSECT") ? FX_INTERSECT : kw(p, "MINUS") ? FX_MINUS : -1;
        if (k < 0) break;
        fp_node *r = bitwise(p);
        if (!r) { fp_release(p->o, l); return 0; }
        fp_node *n = fp_new(k);
        n->a = l; n->b = r;
        l = n;
    }
    return l;
}

static int cmp_op(px_t *p, int *opts) {
    int op = -1;
    ws(p);
    if (lit(p, "==")) op = FO_EQ;
    else if (lit(p, "=<")) op = FO_LE;
    else if (lit(p, "=>")) op = FO_GE;
    else if (lit(p, "=")) op = FO_EQ;
    else if (lit(p, "!=") || lit(p, "<>")) op = FO_NE;
    else if (lit(p, "<=")) op = FO_LE;
    else if (lit(p, ">=")) op = FO_GE;
    else if (p->s[p->i] == '<' && p->s[p->i + 1] != '<') { p->i++; op = FO_LT; }
    else if (p->s[p->i] == '>' && p->s[p->i + 1] != '>') { p->i++; op = FO_GT; }
    else if (kw(p, "MATCHES")) op = FO_MATCHES;
    else if (kw(p, "LIKE")) op = FO_LIKE;
    else if (kw(p, "BEGINSWITH")) op = FO_BEGINS;
    else if (kw(p, "ENDSWITH")) op = FO_ENDS;
    else if (kw(p, "IN")) op = FO_IN;
    else if (kw(p, "CONTAINS")) op = FO_CONTAINS;
    else if (kw(p, "BETWEEN")) op = FO_BETWEEN;
    else if (kw(p, "UTI-CONFORMS-TO")) op = FO_UTI_CONF;
    else if (kw(p, "UTI-EQUALS")) op = FO_UTI_EQ;
    if (op < 0) return -1;
    *opts = 0;
    if (p->s[p->i] == '[') {
        size_t k = p->i + 1;
        for (; p->s[k] && p->s[k] != ']'; k++) {
            char c = p->s[k];
            if (c == 'c' || c == 'C') *opts |= FPO_C;
            else if (c == 'd' || c == 'D') *opts |= FPO_D;
            else if (c == 'n' || c == 'N') *opts |= FPO_N;
            else if (c == 'l' || c == 'L') *opts |= FPO_L;
            else return -1;
        }
        if (p->s[k] != ']') return -1;
        p->i = k + 1;
        if (op == FO_BETWEEN && *opts) return -1;   /* o macOS recusa BETWEEN[c] */
    }
    return op;
}

static fp_node *comparison(px_t *p) {
    int mod = FM_DIRECT, none = 0;
    if (kw(p, "ANY") || kw(p, "SOME")) mod = FM_ANY;
    else if (kw(p, "ALL")) mod = FM_ALL;
    else if (kw(p, "NONE")) { mod = FM_ANY; none = 1; }
    fp_node *l = expr(p);
    if (!l) return bad(p);
    int opts = 0, op = cmp_op(p, &opts);
    if (op < 0) { fp_release(p->o, l); return bad(p); }
    fp_node *r = expr(p);
    if (!r) { fp_release(p->o, l); return bad(p); }
    fp_node *c = fp_cmp(l, r, mod, op, opts);
    if (none) { fp_node *v[1] = { c }; c = fp_compound(FP_NOT, v, 1); }
    return c;
}

static fp_node *pred_prim(px_t *p) {
    if (kw(p, "TRUEPREDICATE")) return fp_new(FP_TRUE);
    if (kw(p, "FALSEPREDICATE")) return fp_new(FP_FALSE);
    if (peek(p) == '(') {
        psave_t sv = save(p);
        p->i++;
        fp_node *x = pred_or(p);
        if (x && lit(p, ")")) {
            /* "(a + b) * c == 4": o parêntese era de uma expressão */
            psave_t after = save(p);
            int o2;
            if (cmp_op(p, &o2) < 0) { restore(p, after); x->parens = 1; return x; }
            restore(p, after);
        }
        fp_release(p->o, x);
        if (p->e->err) return 0;
        restore(p, sv);
    }
    return comparison(p);
}
static fp_node *pred_not(px_t *p) {
    ws(p);
    if (kw(p, "NOT") || (p->s[p->i] == '!' && p->s[p->i + 1] != '=' && (p->i++, 1))) {
        fp_node *x = pred_not(p);
        if (!x) return 0;
        if (x->kind == FP_NOT && x->nargs == 1) {   /* NOT NOT a = a */
            fp_node *in = fp_retain(x->args[0]);
            fp_release(p->o, x);
            return in;
        }
        fp_node *v[1] = { x };
        return fp_compound(FP_NOT, v, 1);
    }
    return pred_prim(p);
}
/* junta as cadeias do mesmo tipo num composto só */
static fp_node *chain(px_t *p, int kind, fp_node *(*sub)(px_t *), const char *w, const char *sym) {
    fp_node *x = sub(p);
    if (!x) return 0;
    fp_node **v = 0; int n = 0, cap = 0;
    for (;;) {
        psave_t sv = save(p);
        if (!kw(p, w) && !lit(p, sym)) break;
        fp_node *y = sub(p);
        if (!y) {
            if (!n) { fp_release(p->o, x); return 0; }
            free_list(p->o, v, n); return 0;
        }
        (void)sv;
        if (!n) {
            if (x->kind == kind) { for (int i = 0; i < x->nargs; i++) args_push(&v, &n, &cap, fp_retain(x->args[i])); fp_release(p->o, x); }
            else args_push(&v, &n, &cap, x);
        }
        if (y->kind == kind) { for (int i = 0; i < y->nargs; i++) args_push(&v, &n, &cap, fp_retain(y->args[i])); fp_release(p->o, y); }
        else args_push(&v, &n, &cap, y);
    }
    if (!n) return x;
    fp_node *c = fp_compound(kind, v, n);
    free(v);
    return c;
}
static fp_node *pred_and(px_t *p) { return chain(p, FP_AND, pred_not, "AND", "&&"); }
static fp_node *pred_or(px_t *p) { return chain(p, FP_OR, pred_and, "OR", "||"); }
static fp_node *pred_inner(px_t *p) { return pred_or(p); }

static void px_init(px_t *p, const fv_ops *o, const char *fmt, const farg_t *args, int nargs, ferr_t *e) {
    memset(p, 0, sizeof *p);
    p->o = o; p->s = fmt ? fmt : ""; p->args = args; p->nargs = nargs; p->e = e;
}
static fp_node *finish(px_t *p, fp_node *x) {
    if (x && !p->e->err && peek(p) == 0) return x;
    fp_release(p->o, x);
    if (!p->e->err) fv_raise(p->e, "NSInvalidArgumentException", "Unable to parse the format string \"%s\"", p->s);
    return 0;
}
fp_node *fp_parse_predicate(const fv_ops *o, const char *fmt, const farg_t *args, int nargs, ferr_t *e) {
    px_t p;
    px_init(&p, o, fmt, args, nargs, e);
    (void)pred_inner;
    return finish(&p, pred_or(&p));
}
fp_node *fp_parse_expression(const fv_ops *o, const char *fmt, const farg_t *args, int nargs, ferr_t *e) {
    px_t p;
    px_init(&p, o, fmt, args, nargs, e);
    return finish(&p, expr(&p));
}

int fp_scan_args(const char *f, char *conv, int *lmod, int max) {
    int n = 0;
    for (size_t i = 0; f && f[i]; i++) {
        char c = f[i];
        if (c == '\'' || c == '"') {
            for (i++; f[i] && f[i] != c; i++) if (f[i] == '\\' && f[i + 1]) i++;
            if (!f[i]) break;
            continue;
        }
        if (c != '%') continue;
        if (f[i + 1] == '%') { i++; continue; }
        size_t k = i + 1;
        int l = 0;
        while (f[k] && strchr("lqhztjL", f[k])) { if (f[k] == 'l' || f[k] == 'q' || f[k] == 'j' || f[k] == 'z' || f[k] == 't') l++; k++; }
        char x = f[k], m = 0;
        if (x == '@') m = '@';
        else if (x == 'K') m = 'K';
        else if (x == 'd' || x == 'i' || x == 'c' || x == 'C') m = 'd';
        else if (x == 'u' || x == 'o' || x == 'x' || x == 'X' || x == 'p') m = 'u';
        else if (strchr("fFeEgGaA", x) && x) m = 'f';
        else if (x == 's' || x == 'S') m = 's';
        if (!m) continue;
        if (n < max) { conv[n] = m; if (lmod) lmod[n] = l; }
        n++;
        i = k;
    }
    return n;
}

/* ================================================================ texto */
static void fmt_expr(const fv_ops *o, sb_t *b, const fp_node *x);
static void fmt_pred(const fv_ops *o, sb_t *b, const fp_node *n);

static void fmt_num(sb_t *b, const fnum_t *v) {
    switch (v->type) {
    case FN_INT: sb_addf(b, "%lld", v->i); break;
    case FN_UINT: sb_addf(b, "%llu", v->u); break;
    case FN_FLOAT: sb_addf(b, "%.7g", v->d); break;
    case FN_DEC: { char t[200]; fdn_dec_to_str(&v->dec, t, sizeof t, "."); sb_add(b, t); break; }
    default: sb_addf(b, "%.16g", v->d);
    }
}
static void fmt_str(sb_t *b, const char *s) {
    sb_add(b, "\"");
    for (; *s; s++) {
        if (*s == '"') sb_add(b, "\\\"");
        else if (*s == '\\') sb_add(b, "\\\\");
        else sb_addn(b, s, 1);
    }
    sb_add(b, "\"");
}
static void fmt_value(const fv_ops *o, sb_t *b, fv_t v) {
    int k = v ? o->kind(v) : FV_NIL;
    switch (k) {
    case FV_NIL: sb_add(b, "nil"); return;
    case FV_NULL: sb_add(b, "<null>"); return;
    case FV_BOOL: { fnum_t n; o->num(v, &n); sb_add(b, (n.i || n.d) ? "1" : "0"); return; }
    case FV_NUM: { fnum_t n; o->num(v, &n); fmt_num(b, &n); return; }
    case FV_STR: fmt_str(b, o->utf8(v)); return;
    case FV_DATE: sb_addf(b, "CAST(%f, \"NSDate\")", o->date(v)); return;
    case FV_ARRAY: case FV_SET: case FV_OSET: {
        sb_add(b, "{");
        size_t n = o->count(v);
        for (size_t i = 0; i < n; i++) { if (i) sb_add(b, ", "); fmt_value(o, b, o->at(v, i)); }
        sb_add(b, "}");
        return;
    }
    case FV_DICT: {   /* {"k" = 1, "b" = {1, 2}}, na ordem da enumeração */
        sb_add(b, "{");
        size_t n = o->count(v);
        for (size_t i = 0; i < n; i++) {
            if (i) sb_add(b, ", ");
            fmt_value(o, b, o->key_at(v, i));
            sb_add(b, " = ");
            fmt_value(o, b, o->at(v, i));
        }
        sb_add(b, "}");
        return;
    }
    default: {
        char *d = o->describe ? o->describe(v) : 0;
        sb_add(b, d ? d : "<objeto>");
        free(d);
    }
    }
}

static int is_op_func(const fp_node *x, const char **sym) {
    static const char *const names[][2] = {
        {"add:to:", "+"}, {"from:subtract:", "-"}, {"multiply:by:", "*"}, {"divide:by:", "/"}, {"raise:toPower:", "**"},
        {"bitwiseAnd:with:", "&"}, {"bitwiseOr:with:", "|"}, {"bitwiseXor:with:", "^"}, {"leftshift:by:", "<<"},
        {"rightshift:by:", ">>"}, {0, 0}
    };
    if (x->kind != FX_FUNC || x->operand || x->nargs != 2) return 0;
    for (int i = 0; names[i][0]; i++) if (!strcmp(x->str, names[i][0])) { if (sym) *sym = names[i][1]; return 1; }
    return 0;
}
static void fmt_keypath(sb_t *b, const char *kp) {
    const char *s = kp;
    while (*s) {
        const char *d = strchr(s, '.');
        size_t n = d ? (size_t)(d - s) : strlen(s);
        if (s[0] != '@' && is_reserved(s, n)) sb_add(b, "#");
        sb_addn(b, s, n);
        if (!d) break;
        sb_add(b, ".");
        s = d + 1;
    }
}
static void fmt_operand(const fv_ops *o, sb_t *b, const fp_node *x) {
    int wrap = is_op_func(x, 0) || (x->kind == FX_FUNC && !x->operand && !strcmp(x->str, "onesComplement:"));
    if (wrap) sb_add(b, "(");
    fmt_expr(o, b, x);
    if (wrap) sb_add(b, ")");
}
static void fmt_expr(const fv_ops *o, sb_t *b, const fp_node *x) {
    const char *sym;
    switch (x->kind) {
    case FX_CONST: fmt_value(o, b, x->value); return;
    case FX_SELF: sb_add(b, "SELF"); return;
    case FX_VAR: sb_add(b, "$"); sb_add(b, x->str); return;
    case FX_KEYPATH: fmt_keypath(b, x->str); return;
    case FX_SYMBOLIC: sb_add(b, x->str); return;
    case FX_ANYKEY: sb_add(b, "ANYKEY"); return;
    case FX_AGG:
        sb_add(b, "{");
        for (int i = 0; i < x->nargs; i++) { if (i) sb_add(b, ", "); fmt_expr(o, b, x->args[i]); }
        sb_add(b, "}");
        return;
    case FX_UNION: case FX_INTERSECT: case FX_MINUS:
        fmt_expr(o, b, x->a);
        sb_add(b, x->kind == FX_UNION ? " UNION " : x->kind == FX_INTERSECT ? " INTERSECT " : " MINUS ");
        fmt_expr(o, b, x->b);
        return;
    case FX_SUBQUERY:
        sb_add(b, "SUBQUERY(");
        fmt_expr(o, b, x->a);
        sb_add(b, ", $"); sb_add(b, x->str); sb_add(b, ", ");
        fmt_pred(o, b, x->b);
        sb_add(b, ")");
        return;
    case FX_COND:
        sb_add(b, "TERNARY(");
        fmt_pred(o, b, x->a); sb_add(b, ", ");
        fmt_expr(o, b, x->b); sb_add(b, ", ");
        fmt_expr(o, b, x->c); sb_add(b, ")");
        return;
    case FX_BLOCK:
        sb_addf(b, "BLOCK(%p, ", x->blk);
        for (int i = 0; i < x->nargs; i++) { if (i) sb_add(b, ", "); fmt_expr(o, b, x->args[i]); }
        sb_add(b, ")");
        return;
    case FX_FUNC:
        break;
    default:
        return;
    }
    if (is_op_func(x, &sym)) {
        fmt_operand(o, b, x->args[0]);
        sb_add(b, " "); sb_add(b, sym); sb_add(b, " ");
        fmt_operand(o, b, x->args[1]);
        return;
    }
    if (!x->operand && !strcmp(x->str, "onesComplement:") && x->nargs == 1) {
        sb_add(b, "~");
        fmt_operand(o, b, x->args[0]);
        return;
    }
    if (!x->operand && !strcmp(x->str, "objectFrom:withIndex:") && x->nargs == 2) {
        fmt_expr(o, b, x->args[0]);
        sb_add(b, "[");
        fmt_expr(o, b, x->args[1]);
        sb_add(b, "]");
        return;
    }
    if (!x->operand && !strcmp(x->str, "castObject:toType:") && x->nargs == 2) {
        sb_add(b, "CAST(");
        fmt_expr(o, b, x->args[0]); sb_add(b, ", ");
        fmt_expr(o, b, x->args[1]); sb_add(b, ")");
        return;
    }
    if (x->operand && !strcmp(x->str, "valueForKeyPath:") && x->nargs == 1) {
        fmt_expr(o, b, x->operand);
        sb_add(b, ".");
        const fp_node *k = x->args[0];
        if (k->kind == FX_KEYPATH) fmt_keypath(b, k->str);
        else if (k->kind == FX_CONST && k->value && o->kind(k->value) == FV_STR) sb_add(b, o->utf8(k->value));
        else fmt_expr(o, b, k);
        return;
    }
    if (x->operand) {
        sb_add(b, "FUNCTION(");
        fmt_expr(o, b, x->operand);
        sb_add(b, ", ");
        fmt_str(b, x->str);
        for (int i = 0; i < x->nargs; i++) { sb_add(b, i ? ", " : " , "); fmt_expr(o, b, x->args[i]); }
        sb_add(b, ")");
        return;
    }
    sb_add(b, x->str);
    sb_add(b, "(");
    for (int i = 0; i < x->nargs; i++) { if (i) sb_add(b, ", "); fmt_expr(o, b, x->args[i]); }
    sb_add(b, ")");
}

static const char *op_text(int op) {
    switch (op) {
    case FO_LT: return "<"; case FO_LE: return "<="; case FO_GT: return ">"; case FO_GE: return ">=";
    case FO_EQ: return "=="; case FO_NE: return "!="; case FO_MATCHES: return "MATCHES"; case FO_LIKE: return "LIKE";
    case FO_BEGINS: return "BEGINSWITH"; case FO_ENDS: return "ENDSWITH"; case FO_IN: return "IN";
    case FO_CONTAINS: return "CONTAINS"; case FO_BETWEEN: return "BETWEEN"; case FO_UTI_CONF: return "UTI-CONFORMS-TO";
    case FO_UTI_EQ: return "UTI-EQUALS";
    default: return "?";
    }
}
static int is_compound(const fp_node *n) { return n->kind == FP_AND || n->kind == FP_OR || n->kind == FP_NOT; }
static void fmt_pred(const fv_ops *o, sb_t *b, const fp_node *n) {
    switch (n->kind) {
    case FP_TRUE: sb_add(b, "TRUEPREDICATE"); return;
    case FP_FALSE: sb_add(b, "FALSEPREDICATE"); return;
    case FP_BLOCK: sb_addf(b, "BLOCKPREDICATE(%p)", n->blk); return;
    case FP_AND: case FP_OR:
        if (!n->nargs) { sb_add(b, n->kind == FP_AND ? "TRUEPREDICATE" : "FALSEPREDICATE"); return; }
        if (n->nargs == 1) { fmt_pred(o, b, n->args[0]); return; }
        for (int i = 0; i < n->nargs; i++) {
            if (i) sb_add(b, n->kind == FP_AND ? " AND " : " OR ");
            int w = is_compound(n->args[i]);
            if (w) sb_add(b, "(");
            fmt_pred(o, b, n->args[i]);
            if (w) sb_add(b, ")");
        }
        return;
    case FP_NOT: {
        sb_add(b, "NOT ");
        const fp_node *c = n->nargs ? n->args[0] : 0;
        if (!c) { sb_add(b, "TRUEPREDICATE"); return; }
        int w = is_compound(c);
        if (w) sb_add(b, "(");
        fmt_pred(o, b, c);
        if (w) sb_add(b, ")");
        return;
    }
    case FP_CMP:
        if (n->mod == FM_ANY) sb_add(b, "ANY ");
        else if (n->mod == FM_ALL) sb_add(b, "ALL ");
        fmt_expr(o, b, n->a);
        sb_add(b, " ");
        if (n->op == FO_CUSTOM) sb_add(b, n->str ? n->str : "?");
        else {
            sb_add(b, op_text(n->op));
            if (n->opts & (FPO_C | FPO_D | FPO_N | FPO_L)) {
                sb_add(b, "[");
                if (n->opts & FPO_C) sb_add(b, "c");
                if (n->opts & FPO_D) sb_add(b, "d");
                if (n->opts & FPO_N) sb_add(b, "n");
                if (n->opts & FPO_L) sb_add(b, "l");
                sb_add(b, "]");
            }
        }
        sb_add(b, " ");
        fmt_expr(o, b, n->b);
        return;
    default:
        fmt_expr(o, b, n);
    }
}
char *fp_format(const fv_ops *o, const fp_node *n) {
    sb_t b = {0};
    sb_addn(&b, "", 0);
    if (n) { if (n->kind >= FP_TRUE) fmt_pred(o, &b, n); else fmt_expr(o, &b, n); }
    return b.p;
}

/* ================================================================ avaliação */
typedef struct env { const char *name; fv_t v; const struct env *next; fv_t dict; } env_t;
typedef struct { const fv_ops *o; ferr_t *e; } ev_t;

static int eval_p(ev_t *c, const fp_node *p, fv_t obj, const env_t *env);
static fv_t eval_x(ev_t *c, const fp_node *x, fv_t obj, const env_t *env);

static int kindof(const fv_ops *o, fv_t v) { return v ? o->kind(v) : FV_NIL; }
static int is_coll(int k) { return k == FV_ARRAY || k == FV_SET || k == FV_OSET; }

static fv_t lookup(ev_t *c, const env_t *env, const char *name) {
    for (const env_t *x = env; x; x = x->next) {
        if (x->name) { if (!strcmp(x->name, name)) return x->v; continue; }
        if (x->dict) {
            fv_t k = c->o->mk_str(name, strlen(name));
            fv_t v = c->o->dict_get(x->dict, k);
            if (v) return v;
        }
    }
    fv_raise(c->e, "NSInvalidArgumentException", "Can't get value for '%s' in bindings.", name);
    return 0;
}

/* número de um valor (bool não entra na aritmética) */
static int numv(ev_t *c, fv_t v, fnum_t *n, const char *fn) {
    int k = kindof(c->o, v);
    if (k != FV_NUM || !c->o->num(v, n)) {
        fv_raise(c->e, "NSInvalidArgumentException", "Can't do %s on a non-number", fn);
        return 0;
    }
    if (n->type == FN_UINT) { if (n->u <= (unsigned long long)LLMAX) { n->type = FN_INT; n->i = (long long)n->u; } else { n->type = FN_DOUBLE; n->d = (double)n->u; } }
    if (n->type == FN_DEC) { n->type = FN_DOUBLE; n->d = fdn_dec_to_double(&n->dec); }
    if (n->type == FN_FLOAT) n->type = FN_DOUBLE;
    if (n->type == FN_INT) n->d = (double)n->i;
    return 1;
}
static double dv(const fnum_t *n) { return n->type == FN_INT ? (double)n->i : n->d; }
static int nums_of(ev_t *c, fv_t coll, fnum_t **out, size_t *n, const char *fn) {
    const fv_ops *o = c->o;
    int k = kindof(o, coll);
    if (!is_coll(k)) { fv_raise(c->e, "NSInvalidArgumentException", "%s needs a collection", fn); return 0; }
    *n = o->count(coll);
    *out = malloc((*n ? *n : 1) * sizeof **out);
    for (size_t i = 0; i < *n; i++) if (!numv(c, o->at(coll, i), &(*out)[i], fn)) { free(*out); return 0; }
    return 1;
}
static void sort_d(double *v, size_t n) {
    for (size_t i = 1; i < n; i++) { double x = v[i]; size_t j = i; while (j && v[j - 1] > x) { v[j] = v[j - 1]; j--; } v[j] = x; }
}

static fv_t arith(ev_t *c, const char *fn, fv_t av, fv_t bv) {
    const fv_ops *o = c->o;
    fnum_t a, b;
    if (!numv(c, av, &a, fn) || !numv(c, bv, &b, fn)) return 0;
    int ints = a.type == FN_INT && b.type == FN_INT;
    if (!strcmp(fn, "raise:toPower:")) return mknum_d(o, pow(dv(&a), dv(&b)));
    if (!strcmp(fn, "add:to:")) return ints ? mknum_i(o, (long long)((unsigned long long)a.i + (unsigned long long)b.i)) : mknum_d(o, dv(&a) + dv(&b));
    if (!strcmp(fn, "from:subtract:")) return ints ? mknum_i(o, (long long)((unsigned long long)a.i - (unsigned long long)b.i)) : mknum_d(o, dv(&a) - dv(&b));
    if (!strcmp(fn, "multiply:by:")) return ints ? mknum_i(o, (long long)((unsigned long long)a.i * (unsigned long long)b.i)) : mknum_d(o, dv(&a) * dv(&b));
    if (!strcmp(fn, "divide:by:")) return ints ? mknum_i(o, !b.i || (b.i == -1 && a.i == -LLMAX - 1) ? 0 : a.i / b.i) : mknum_d(o, dv(&a) / dv(&b));
    if (!strcmp(fn, "modulus:by:")) return ints ? mknum_i(o, !b.i || b.i == -1 ? 0 : a.i % b.i) : mknum_d(o, fmod(dv(&a), dv(&b)));
    long long x = a.type == FN_INT ? a.i : d2ll(a.d), y = b.type == FN_INT ? b.i : d2ll(b.d);
    if (!strcmp(fn, "bitwiseAnd:with:")) return mknum_i(o, x & y);
    if (!strcmp(fn, "bitwiseOr:with:")) return mknum_i(o, x | y);
    if (!strcmp(fn, "bitwiseXor:with:")) return mknum_i(o, x ^ y);
    if (!strcmp(fn, "leftshift:by:")) return mknum_i(o, y < 0 || y > 63 ? 0 : (long long)((unsigned long long)x << y));
    if (!strcmp(fn, "rightshift:by:")) return mknum_i(o, y < 0 || y > 63 ? (x < 0 ? -1 : 0) : x >> y);
    return 0;
}

static fv_t utility(ev_t *c, const char *fn, fv_t *v, int n) {
    const fv_ops *o = c->o;
    if (n == 2) {
        fv_t r = arith(c, fn, v[0], v[1]);
        if (r || c->e->err) return r;
    }
    if (!strcmp(fn, "now") && !n) return o->mk_date(o->now());
    if (!strcmp(fn, "random") && !n) return mknum_d(o, o->random());
    if (n != 1) { fv_raise(c->e, "NSInvalidArgumentException", "Unsupported function %s", fn); return 0; }
    fv_t x = v[0];
    if (!strcmp(fn, "noindex:")) return x;
    if (!strcmp(fn, "uppercase:") || !strcmp(fn, "lowercase:")) {
        if (kindof(o, x) != FV_STR) { fv_raise(c->e, "NSInvalidArgumentException", "%s needs a string", fn); return 0; }
        return o->str_case(x, fn[0] == 'u');
    }
    if (!strcmp(fn, "count:")) {
        if (!is_coll(kindof(o, x)) && kindof(o, x) != FV_DICT) { fv_raise(c->e, "NSInvalidArgumentException", "count: needs a collection"); return 0; }
        return mknum_i(o, (long long)o->count(x));
    }
    if (!strcmp(fn, "sum:") || !strcmp(fn, "average:") || !strcmp(fn, "min:") || !strcmp(fn, "max:") ||
        !strcmp(fn, "median:") || !strcmp(fn, "stddev:") || !strcmp(fn, "mode:")) {
        fnum_t *a; size_t m;
        if (!nums_of(c, x, &a, &m, fn)) return 0;
        fv_t r = 0;
        if (!strcmp(fn, "sum:")) {
            int ints = 1; long long si = 0; double sd = 0;
            for (size_t i = 0; i < m; i++) { if (a[i].type != FN_INT) ints = 0; si += a[i].type == FN_INT ? a[i].i : 0; sd += dv(&a[i]); }
            r = ints ? mknum_i(o, si) : mknum_d(o, sd);
        } else if (!m) {   /* coleção vazia: o macOS dá erro (o median: lê além do fim) */
            fv_raise(c->e, !strcmp(fn, "median:") ? "NSRangeException" : "NSInvalidArgumentException", "%s of an empty collection", fn);
        } else if (!strcmp(fn, "min:") || !strcmp(fn, "max:")) {
            size_t best = 0;
            for (size_t i = 1; i < m; i++) if (fn[1] == 'i' ? dv(&a[i]) < dv(&a[best]) : dv(&a[i]) > dv(&a[best])) best = i;
            r = o->at(x, best);
        } else if (!strcmp(fn, "average:") || !strcmp(fn, "stddev:")) {
            double s = 0;
            for (size_t i = 0; i < m; i++) s += dv(&a[i]);
            double mean = s / (double)m;
            if (fn[0] == 'a') r = mknum_d(o, mean);
            else {
                double q = 0;
                for (size_t i = 0; i < m; i++) q += (dv(&a[i]) - mean) * (dv(&a[i]) - mean);
                r = mknum_d(o, sqrt(q / (double)m));
            }
        } else if (!strcmp(fn, "median:")) {
            double *d = malloc(m * sizeof *d);
            for (size_t i = 0; i < m; i++) d[i] = dv(&a[i]);
            sort_d(d, m);
            double md = m % 2 ? d[m / 2] : (d[m / 2 - 1] + d[m / 2]) / 2;
            free(d);
            r = md == (double)(long long)md && fabs(md) < 9e15 ? mknum_i(o, (long long)md) : mknum_d(o, md);
        } else {   /* mode: os mais frequentes, na ordem em que aparecem */
            size_t *cnt = calloc(m, sizeof *cnt), top = 0;
            for (size_t i = 0; i < m; i++) for (size_t j = 0; j <= i; j++) if (dv(&a[j]) == dv(&a[i])) { cnt[j]++; if (cnt[j] > top) top = cnt[j]; break; }
            fv_t *items = malloc(m * sizeof *items);
            size_t k = 0;
            for (size_t i = 0; i < m; i++) if (cnt[i] == top) items[k++] = o->at(x, i);
            r = o->mk_coll(FV_ARRAY, items, k);
            free(items); free(cnt);
        }
        free(a);
        return r;
    }
    fnum_t a;
    if (!numv(c, x, &a, fn)) return 0;
    double d = dv(&a);
    if (!strcmp(fn, "sqrt:")) return mknum_d(o, sqrt(d));
    if (!strcmp(fn, "log:")) return mknum_d(o, log10(d));
    if (!strcmp(fn, "ln:")) return mknum_d(o, log(d));
    if (!strcmp(fn, "exp:")) return mknum_d(o, exp(d));
    if (!strcmp(fn, "floor:")) return mknum_d(o, floor(d));
    if (!strcmp(fn, "ceiling:")) return mknum_d(o, ceil(d));
    if (!strcmp(fn, "trunc:")) return mknum_d(o, trunc(d));
    if (!strcmp(fn, "abs:")) return a.type == FN_INT ? mknum_i(o, a.i < 0 ? -a.i : a.i) : mknum_d(o, fabs(d));
    if (!strcmp(fn, "onesComplement:")) return mknum_i(o, ~(a.type == FN_INT ? a.i : d2ll(d)));
    fv_raise(c->e, "NSInvalidArgumentException", "Unsupported function %s", fn);
    return 0;
}

static fv_t index_of(ev_t *c, fv_t coll, const fp_node *ixn, fv_t ix) {
    const fv_ops *o = c->o;
    int k = kindof(o, coll);
    if (k == FV_NIL || k == FV_NULL) return 0;
    if (ixn->kind == FX_SYMBOLIC) {
        size_t n = o->count(coll);
        if (!strcmp(ixn->str, "SIZE")) return mknum_i(o, (long long)n);
        if (!n) return 0;
        return o->at(coll, !strcmp(ixn->str, "FIRST") ? 0 : n - 1);
    }
    if (k == FV_DICT) return o->dict_get(coll, ix);
    fnum_t nv;
    if (!numv(c, ix, &nv, "objectFrom:withIndex:")) return 0;
    long long i = nv.type == FN_INT ? nv.i : d2ll(nv.d);
    size_t n = o->count(coll);
    if (i < 0 || (size_t)i >= n) {
        fv_raise(c->e, "NSRangeException", "*** -[NSArray objectAtIndex:]: index %lld beyond bounds [0 .. %ld]", i, (long)n - 1);
        return 0;
    }
    return o->at(coll, (size_t)i);
}

static fv_t cast_rt(ev_t *c, fv_t v, fv_t t) {
    const fv_ops *o = c->o;
    if (kindof(o, t) != FV_STR) { fv_raise(c->e, "NSInvalidArgumentException", "CAST needs a class name"); return 0; }
    const char *cls = o->utf8(t);
    int k = kindof(o, v);
    if (!strcmp(cls, "NSString")) {
        if (k == FV_STR || k == FV_NIL) return v;
        if (k == FV_NUM || k == FV_BOOL) { sb_t b = {0}; sb_addn(&b, "", 0); fmt_value(o, &b, v); fv_t r = o->mk_str(b.p, b.n); free(b.p); return r; }
    }
    if (!strcmp(cls, "NSNumber")) {
        if (k == FV_NUM || k == FV_NIL) return v;
        if (k == FV_STR) {
            const char *s = o->utf8(v); char *end = 0; double d = strtod(s, &end);
            if (!*s || (end && *end)) { fv_raise(c->e, "NSInternalInconsistencyException", "Can't convert '%s' to NSNumber", s); return 0; }
            return strchr(s, '.') || strchr(s, 'e') || strchr(s, 'E') ? mknum_d(o, d) : mknum_i(o, d2ll(d));
        }
        if (k == FV_DATE) return mknum_d(o, o->date(v));
    }
    if (!strcmp(cls, "NSDate")) {
        if (k == FV_DATE || k == FV_NIL) return v;
        if (k == FV_NUM) { fnum_t n; numv(c, v, &n, "CAST"); return o->mk_date(dv(&n)); }
    }
    if (o->cast) return o->cast(v, cls, c->e);
    return v;
}

static fv_t set_op(ev_t *c, int kind, fv_t a, fv_t b) {
    const fv_ops *o = c->o;
    int ka = kindof(o, a), kb = kindof(o, b);
    if (!is_coll(ka) || !is_coll(kb)) { fv_raise(c->e, "NSInvalidArgumentException", "Can't evaluate set expression; values are not collections"); return 0; }
    size_t na = o->count(a), nb = o->count(b);
    fv_t *v = malloc((na + nb + 1) * sizeof *v);
    size_t n = 0;
    for (size_t i = 0; i < na; i++) {
        fv_t x = o->at(a, i);
        int inb = 0;
        if (kind != FX_UNION) for (size_t j = 0; j < nb && !inb; j++) inb = o->equal(x, o->at(b, j));
        if (kind == FX_UNION || (kind == FX_INTERSECT && inb) || (kind == FX_MINUS && !inb)) v[n++] = x;
    }
    if (kind == FX_UNION) for (size_t j = 0; j < nb; j++) v[n++] = o->at(b, j);
    fv_t r = o->mk_coll(FV_SET, v, n);
    free(v);
    return r;
}

static fv_t eval_x(ev_t *c, const fp_node *x, fv_t obj, const env_t *env) {
    const fv_ops *o = c->o;
    if (c->e->err) return 0;
    switch (x->kind) {
    case FX_CONST: return x->value;
    case FX_SELF: return obj;
    case FX_VAR: return lookup(c, env, x->str);
    case FX_KEYPATH: return obj ? o->value_for_keypath(obj, x->str, c->e) : 0;
    case FX_SYMBOLIC: return o->mk_str(x->str, strlen(x->str));
    case FX_ANYKEY:
        fv_raise(c->e, "NSInvalidArgumentException", "ANYKEY can't be evaluated outside a comparison");
        return 0;
    case FX_AGG: {
        fv_t *v = malloc(((size_t)x->nargs + 1) * sizeof *v);
        for (int i = 0; i < x->nargs; i++) v[i] = eval_x(c, x->args[i], obj, env);
        fv_t r = c->e->err ? 0 : o->mk_coll(FV_ARRAY, v, (size_t)x->nargs);
        free(v);
        return r;
    }
    case FX_UNION: case FX_INTERSECT: case FX_MINUS: {
        fv_t a = eval_x(c, x->a, obj, env), b = eval_x(c, x->b, obj, env);
        return c->e->err ? 0 : set_op(c, x->kind, a, b);
    }
    case FX_SUBQUERY: {
        fv_t col = eval_x(c, x->a, obj, env);
        int k = kindof(o, col);
        if (c->e->err) return 0;
        if (k == FV_NIL || k == FV_NULL) return o->mk_coll(FV_ARRAY, 0, 0);
        if (!is_coll(k)) { fv_raise(c->e, "NSInvalidArgumentException", "Can't perform collection evaluate with non-collection object."); return 0; }
        size_t n = o->count(col), m = 0;
        fv_t *v = malloc((n + 1) * sizeof *v);
        for (size_t i = 0; i < n && !c->e->err; i++) {
            fv_t el = o->at(col, i);
            env_t bind = { x->str, el, env, 0 };
            if (eval_p(c, x->b, el, &bind)) v[m++] = el;
        }
        fv_t r = c->e->err ? 0 : o->mk_coll(FV_ARRAY, v, m);
        free(v);
        return r;
    }
    case FX_COND: {
        int t = eval_p(c, x->a, obj, env);
        if (c->e->err) return 0;
        return eval_x(c, t ? x->b : x->c, obj, env);
    }
    case FX_BLOCK: {
        fv_t *v = malloc(((size_t)x->nargs + 1) * sizeof *v);
        for (int i = 0; i < x->nargs; i++) v[i] = eval_x(c, x->args[i], obj, env);
        fv_t r = c->e->err || !o->block_expr ? 0 : o->block_expr(x->blk, obj, v, x->nargs, env ? env->dict : 0);
        free(v);
        return r;
    }
    case FX_FUNC: break;
    default: return 0;
    }
    if (x->operand && !strcmp(x->str, "valueForKeyPath:") && x->nargs == 1) {
        fv_t t = eval_x(c, x->operand, obj, env);
        if (c->e->err || !t) return 0;
        const fp_node *k = x->args[0];
        const char *kp = k->kind == FX_KEYPATH ? k->str : 0;
        fv_t kv = 0;
        if (!kp) { kv = eval_x(c, k, obj, env); kp = kindof(o, kv) == FV_STR ? o->utf8(kv) : 0; }
        if (!kp) { fv_raise(c->e, "NSInvalidArgumentException", "valueForKeyPath: needs a key path"); return 0; }
        return o->value_for_keypath(t, kp, c->e);
    }
    if (!x->operand && !strcmp(x->str, "objectFrom:withIndex:") && x->nargs == 2) {
        fv_t col = eval_x(c, x->args[0], obj, env);
        fv_t ix = x->args[1]->kind == FX_SYMBOLIC ? 0 : eval_x(c, x->args[1], obj, env);
        return c->e->err ? 0 : index_of(c, col, x->args[1], ix);
    }
    fv_t *v = malloc(((size_t)x->nargs + 1) * sizeof *v);
    for (int i = 0; i < x->nargs; i++) v[i] = eval_x(c, x->args[i], obj, env);
    fv_t r = 0;
    if (!c->e->err) {
        if (x->operand) {
            fv_t t = eval_x(c, x->operand, obj, env);
            if (!c->e->err) {
                if (o->perform) r = o->perform(t, x->str, v, x->nargs, c->e);
                else fv_raise(c->e, "NSInvalidArgumentException", "FUNCTION is not supported");
            }
        } else if (!strcmp(x->str, "castObject:toType:") && x->nargs == 2) r = cast_rt(c, v[0], v[1]);
        else r = utility(c, x->str, v, x->nargs);
    }
    free(v);
    return c->e->err ? 0 : r;
}

/* ---------------------------------------------------------------- comparações */
static fv_t folded(const fv_ops *o, fv_t s, int opts) { return (opts & (FPO_C | FPO_D)) && o->fold ? o->fold(s, opts) : s; }
static unsigned long next_cp(const unsigned char **p) {
    const unsigned char *s = *p;
    unsigned long c = *s++;
    if (c >= 0xF0 && s[0] && s[1] && s[2]) { c = ((c & 7) << 18) | ((unsigned long)(s[0] & 63) << 12) | ((unsigned long)(s[1] & 63) << 6) | (s[2] & 63); s += 3; }
    else if (c >= 0xE0 && s[0] && s[1]) { c = ((c & 15) << 12) | ((unsigned long)(s[0] & 63) << 6) | (s[1] & 63); s += 2; }
    else if (c >= 0xC0 && s[0]) { c = ((c & 31) << 6) | (s[0] & 63); s += 1; }
    *p = s;
    return c;
}
/* LIKE: '*' qualquer sequência, '?' um caractere, '\' escapa */
static int like(const unsigned char *s, const unsigned char *p) {
    while (*p) {
        if (*p == '*') {
            while (*p == '*') p++;
            if (!*p) return 1;
            for (;;) {
                if (like(s, p)) return 1;
                if (!*s) return 0;
                next_cp(&s);
            }
        }
        if (!*s) return 0;
        if (*p == '?') { p++; next_cp(&s); continue; }
        if (*p == '\\' && p[1]) p++;
        unsigned long a = next_cp(&p), b = next_cp(&s);
        if (a != b) return 0;
    }
    return !*s;
}
static int str_test(ev_t *c, int op, int opts, fv_t l, fv_t r) {
    const fv_ops *o = c->o;
    if (op == FO_MATCHES) return o->regex ? o->regex(l, r, opts, c->e) : 0;
    fv_t fl = folded(o, l, opts), fr = folded(o, r, opts);
    const char *a = o->utf8(fl), *b = o->utf8(fr);
    size_t la = strlen(a), lb = strlen(b);
    switch (op) {
    case FO_EQ: return !strcmp(a, b);
    case FO_BEGINS: return lb <= la && !memcmp(a, b, lb);
    case FO_ENDS: return lb <= la && !memcmp(a + la - lb, b, lb);
    case FO_CONTAINS: return strstr(a, b) != 0;
    case FO_LIKE: return like((const unsigned char *)a, (const unsigned char *)b);
    default: {
        int res;
        if (!o->compare(fl, fr, &res)) return 0;
        return op == FO_LT ? res < 0 : op == FO_LE ? res <= 0 : op == FO_GT ? res > 0 : res >= 0;
    }
    }
}
static int order(ev_t *c, int op, int opts, fv_t l, fv_t r) {
    const fv_ops *o = c->o;
    int kl = kindof(o, l), kr = kindof(o, r);
    if (kl == FV_NIL || kl == FV_NULL || kr == FV_NIL || kr == FV_NULL) return 0;
    if (kl == FV_STR && kr == FV_STR) return str_test(c, op, opts, l, r);
    int res;
    if (!o->compare(l, r, &res)) {
        fv_raise(c->e, "NSInvalidArgumentException", "Can't compare values of different types");
        return 0;
    }
    return op == FO_LT ? res < 0 : op == FO_LE ? res <= 0 : op == FO_GT ? res > 0 : res >= 0;
}
static int equal(ev_t *c, int opts, fv_t l, fv_t r) {
    const fv_ops *o = c->o;
    int kl = kindof(o, l), kr = kindof(o, r);
    if (kl == FV_NULL) kl = FV_NIL;
    if (kr == FV_NULL) kr = FV_NIL;
    if (kl == FV_NIL || kr == FV_NIL) return kl == kr;
    if (kl == FV_STR && kr == FV_STR && (opts & (FPO_C | FPO_D))) return str_test(c, FO_EQ, opts, l, r);
    return l == r || o->equal(l, r);
}
static int contains(ev_t *c, int opts, fv_t coll, fv_t x) {
    const fv_ops *o = c->o;
    int k = kindof(o, coll), kx = kindof(o, x);
    if (k == FV_NIL || k == FV_NULL) return 0;
    if (is_coll(k) || k == FV_DICT) {
        size_t n = o->count(coll);
        for (size_t i = 0; i < n; i++) { fv_t e = o->at(coll, i); if (e == x || (x && o->equal(e, x))) return 1; }
        return 0;
    }
    if (k == FV_STR) {
        if (kx == FV_NIL || kx == FV_NULL) return 0;
        if (kx != FV_STR) { fv_raise(c->e, "NSInvalidArgumentException", "Can't look for value (%s) in string; value is not a string", "obj"); return 0; }
        return str_test(c, FO_CONTAINS, opts, coll, x);
    }
    fv_raise(c->e, "NSInvalidArgumentException", "Can't use in/contains operator with collection (not a collection)");
    return 0;
}
static int test(ev_t *c, const fp_node *n, fv_t l, fv_t r) {
    const fv_ops *o = c->o;
    int op = n->op, opts = n->opts;
    switch (op) {
    case FO_EQ: return equal(c, opts, l, r);
    case FO_NE: return !equal(c, opts, l, r);
    case FO_LT: case FO_LE: case FO_GT: case FO_GE: return order(c, op, opts, l, r);
    case FO_BETWEEN: {
        int kr = kindof(o, r);
        if (!is_coll(kr) || o->count(r) != 2) { fv_raise(c->e, "NSInvalidArgumentException", "BETWEEN needs a two-value collection"); return 0; }
        return order(c, FO_GE, opts, l, o->at(r, 0)) && !c->e->err && order(c, FO_LE, opts, l, o->at(r, 1));
    }
    case FO_IN: return contains(c, opts, r, l);
    case FO_CONTAINS: return contains(c, opts, l, r);
    case FO_BEGINS: case FO_ENDS: case FO_LIKE: case FO_MATCHES: {
        int kl = kindof(o, l), kr = kindof(o, r);
        if (kl == FV_NIL || kl == FV_NULL || kr == FV_NIL || kr == FV_NULL) return 0;
        if (kl != FV_STR || kr != FV_STR) {
            fv_raise(c->e, "NSInvalidArgumentException", "Can't do %s with non-string values", op_text(op));
            return 0;
        }
        return str_test(c, op, opts, l, r);
    }
    case FO_UTI_EQ: case FO_UTI_CONF: return o->uti ? o->uti(l, r, op == FO_UTI_CONF) : equal(c, 0, l, r);
    case FO_CUSTOM: return o->custom ? o->custom(l, n->str, r, c->e) : 0;
    default: return 0;
    }
}
static int eval_p(ev_t *c, const fp_node *p, fv_t obj, const env_t *env) {
    const fv_ops *o = c->o;
    if (c->e->err) return 0;
    switch (p->kind) {
    case FP_TRUE: return 1;
    case FP_FALSE: return 0;
    case FP_AND: for (int i = 0; i < p->nargs; i++) if (!eval_p(c, p->args[i], obj, env)) return 0; return !c->e->err;
    case FP_OR: for (int i = 0; i < p->nargs; i++) if (eval_p(c, p->args[i], obj, env)) return !c->e->err; return 0;
    case FP_NOT: return p->nargs && !eval_p(c, p->args[0], obj, env) && !c->e->err;
    case FP_BLOCK: return o->block_pred ? o->block_pred(p->blk, obj, env ? env->dict : 0) : 0;
    case FP_CMP: break;
    default: return 0;
    }
    fv_t l = eval_x(c, p->a, obj, env);
    fv_t r = c->e->err ? 0 : eval_x(c, p->b, obj, env);
    if (c->e->err) return 0;
    if (p->mod == FM_DIRECT) return test(c, p, l, r);
    int k = kindof(o, l);
    if (k == FV_NIL || k == FV_NULL) return p->mod == FM_ALL;
    if (!is_coll(k) && k != FV_DICT) {
        fv_raise(c->e, "NSInvalidArgumentException", "The left hand side for an ALL or ANY operator must be either an NSArray or an NSSet.");
        return 0;
    }
    size_t n = o->count(l);
    for (size_t i = 0; i < n; i++) {
        int t = test(c, p, o->at(l, i), r);
        if (c->e->err) return 0;
        if (p->mod == FM_ANY && t) return 1;
        if (p->mod == FM_ALL && !t) return 0;
    }
    return p->mod == FM_ALL;
}

int fp_eval_pred(const fv_ops *o, const fp_node *p, fv_t obj, fv_t vars, ferr_t *e) {
    ev_t c = { o, e };
    env_t root = { 0, 0, 0, vars };
    return p ? eval_p(&c, p, obj, vars ? &root : 0) : 0;
}
fv_t fp_eval_expr(const fv_ops *o, const fp_node *x, fv_t obj, fv_t vars, ferr_t *e) {
    ev_t c = { o, e };
    env_t root = { 0, 0, 0, vars };
    return x ? eval_x(&c, x, obj, vars ? &root : 0) : 0;
}

/* ================================================================ substituição */
typedef struct bound { const char *name; const struct bound *next; } bound_t;
static int is_bound(const bound_t *b, const char *n) { for (; b; b = b->next) if (!strcmp(b->name, n)) return 1; return 0; }
static fp_node *subst(const fv_ops *o, const fp_node *n, fv_t vars, const bound_t *bd, ferr_t *e) {
    if (!n || e->err) return 0;
    if (n->kind == FX_VAR && !is_bound(bd, n->str)) {
        fv_t k = o->mk_str(n->str, strlen(n->str));
        fv_t v = vars ? o->dict_get(vars, k) : 0;
        if (v) return fp_const(o, v);   /* a que não está no dicionário continua variável */
    }
    fp_node *r = fp_new(n->kind);
    r->value = n->value && o->retain ? o->retain(n->value) : n->value;
    r->str = n->str ? xstrdup(n->str) : 0;
    r->op = n->op; r->mod = n->mod; r->opts = n->opts; r->blk = n->blk; r->parens = n->parens;
    bound_t here = { n->str, bd };
    const bound_t *inner = n->kind == FX_SUBQUERY ? &here : bd;
    r->operand = n->operand ? subst(o, n->operand, vars, bd, e) : 0;
    if (n->nargs) {
        r->args = calloc((size_t)n->nargs, sizeof *r->args);
        r->nargs = n->nargs;
        for (int i = 0; i < n->nargs; i++) r->args[i] = subst(o, n->args[i], vars, bd, e);
    }
    r->a = n->a ? subst(o, n->a, vars, bd, e) : 0;
    r->b = n->b ? subst(o, n->b, vars, inner, e) : 0;
    r->c = n->c ? subst(o, n->c, vars, bd, e) : 0;
    if (e->err) { fp_release(o, r); return 0; }
    return r;
}
fp_node *fp_substitute(const fv_ops *o, const fp_node *n, fv_t vars, ferr_t *e) { return subst(o, n, vars, 0, e); }

/* ================================================================ igualdade */
int fp_equal(const fv_ops *o, const fp_node *a, const fp_node *b) {
    if (a == b) return 1;
    if (!a || !b || a->kind != b->kind || a->op != b->op || a->mod != b->mod || a->opts != b->opts || a->nargs != b->nargs) return 0;
    if ((a->str || b->str) && (!a->str || !b->str || strcmp(a->str, b->str))) return 0;
    if (a->kind == FX_CONST && !(a->value == b->value || (a->value && b->value && o->equal(a->value, b->value)))) return 0;
    if (a->blk != b->blk) return 0;
    if (!fp_equal(o, a->operand, b->operand) || !fp_equal(o, a->a, b->a) || !fp_equal(o, a->b, b->b) || !fp_equal(o, a->c, b->c)) return 0;
    for (int i = 0; i < a->nargs; i++) if (!fp_equal(o, a->args[i], b->args[i])) return 0;
    return 1;
}
unsigned long fp_hash(const fp_node *n) {
    if (!n) return 0;
    unsigned long h = (unsigned long)n->kind * 31u + (unsigned long)n->op * 7u + (unsigned long)n->nargs;
    if (n->str) for (const char *s = n->str; *s; s++) h = h * 131u + (unsigned char)*s;
    return h;
}
