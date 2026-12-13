/*
 * mOS — interpretador de JavaScript pequeno para os scripts da Distribution dos pacotes (.pkg).
 *
 * O Installer da Apple avalia em JavaScript os <script> da Distribution, o <installation-check script="...">,
 * o <volume-check script="..."> e os atributos das escolhas (selected, enabled, visible, start_selected,
 * start_enabled, start_visible) e o active dos pkg-ref. Os scripts reais usam um subconjunto pequeno da
 * linguagem: funções, var/let/const, if/else, for, for-in, while, do-while, switch, try/catch/finally, throw,
 * return, break, continue, operadores (aritméticos, comparação, lógicos, ternário, typeof, ++/--, atribuições
 * compostas), literais de objeto e de array, função anônima e métodos de String/Array/Math.
 * Não há regex, protótipos, new, classes, getters, arrow functions nem template strings: uma construção que o
 * analisador não conhece vira SyntaxError (a checagem falha, como um script quebrado no macOS).
 *
 * Interpreta direto da lista de tokens: um trecho que não deve rodar (ramo falso, corpo de função na definição,
 * resto do bloco depois de return) é analisado com exec = 0, sem efeito. A memória toda vem de uma arena,
 * solta de uma vez em js_free. Há limite de passos e de profundidade de chamada.
 * Incluído por userland/pkg/distcheck.c (installer) e pelo teste de host tools/minijs_test.c.
 */
#ifndef MINIJS_C
#define MINIJS_C
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ======================================================================== valores */
enum { JU, JN0, JB, JNUM, JS, JO };            /* undefined, null, bool, number, string, objeto */
typedef struct jo jo;
typedef struct { int t; double n; const char *s; jo *o; } jv;
struct js;
typedef jv (*jnative)(struct js *J, jv self, jv *a, int n);
typedef struct jprop { const char *k; jv v; struct jprop *next; } jprop;
typedef struct jtok { int t; double n; const char *s; int line; } jtok;
struct jo {
    jprop *props, *last;
    int is_array, alen, acap;
    jv *arr;
    int is_func, fpar, fbody;                   /* posição do '(' dos parâmetros e do '{' do corpo */
    jtok *ftk; int fntk;
    jo *fenv;                                   /* escopo da definição (closure) */
    jnative native;
    void *ud;
    jv (*getter)(struct js *J, jo *o, const char *k, int *found);   /* propriedades calculadas na leitura */
    jo *parent;                                 /* cadeia de escopos */
};
enum { TEOF, TNUM, TSTR, TID, TP };

typedef struct jarena { struct jarena *next; size_t used, cap; char mem[]; } jarena;
typedef struct js {
    jarena *ar;
    jtok *tk; int ntk, p;
    int exec;
    int flow;                                   /* 0, 1 return, 2 break, 3 continue, 4 throw */
    jv rv;                                      /* valor do return ou do throw */
    jo *scope, *global;
    int steps, depth, no_ref_err;
    int fatal;                                  /* erro de sintaxe: não é capturado por try/catch */
    char err[300];
    void *host;
} js;
#define JF_RET 1
#define JF_BRK 2
#define JF_CONT 3
#define JF_THROW 4
#define LIVE (J->exec && !J->flow)
#define JS_MAX_STEPS 2000000
#define JS_MAX_DEPTH 200

static void *ja(js *J, size_t n) {
    n = (n + 15) & ~(size_t)15;
    if (!J->ar || J->ar->used + n > J->ar->cap) {
        size_t cap = n > 65536 ? n : 65536;
        jarena *a = malloc(sizeof *a + cap);
        if (!a) { fprintf(stderr, "minijs: sem memória\n"); exit(70); }
        a->next = J->ar; a->used = 0; a->cap = cap;
        J->ar = a;
    }
    void *p = J->ar->mem + J->ar->used;
    J->ar->used += n;
    memset(p, 0, n);
    return p;
}
static char *jstrn(js *J, const char *s, size_t n) { char *o = ja(J, n + 1); memcpy(o, s, n); o[n] = 0; return o; }
static char *jstr(js *J, const char *s) { return jstrn(J, s, strlen(s)); }
static char *jfmt(js *J, const char *fmt, ...) {
    char b[1024];
    va_list ap;
    va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    return jstr(J, b);
}

static jv jundef(void) { jv v = {JU, 0, 0, 0}; return v; }
static jv jnull(void) { jv v = {JN0, 0, 0, 0}; return v; }
static jv jbool(int b) { jv v = {JB, b ? 1 : 0, 0, 0}; return v; }
static jv jnum(double n) { jv v = {JNUM, n, 0, 0}; return v; }
static jv jsv(const char *s) { jv v = {JS, 0, s ? s : "", 0}; return v; }
static jv jobjv(jo *o) { jv v = {JO, 0, 0, o}; return v; }
static jo *jnewo(js *J) { return ja(J, sizeof(jo)); }
static jo *jnewarr(js *J) { jo *o = jnewo(J); o->is_array = 1; return o; }
static void jarr_push(js *J, jo *a, jv v) {
    if (a->alen == a->acap) {
        int cap = a->acap ? a->acap * 2 : 8;
        jv *n = ja(J, sizeof(jv) * (size_t)cap);
        if (a->alen) memcpy(n, a->arr, sizeof(jv) * (size_t)a->alen);
        a->arr = n; a->acap = cap;
    }
    a->arr[a->alen++] = v;
}
static jprop *jown(jo *o, const char *k) { for (jprop *p = o->props; p; p = p->next) if (!strcmp(p->k, k)) return p; return 0; }
static void jset(js *J, jo *o, const char *k, jv v) {
    jprop *p = jown(o, k);
    if (p) { p->v = v; return; }
    p = ja(J, sizeof *p);
    p->k = jstr(J, k); p->v = v;
    if (o->last) o->last->next = p; else o->props = p;
    o->last = p;
}
static jo *jnative_fn(js *J, jnative f) { jo *o = jnewo(J); o->native = f; o->is_func = 1; return o; }
static void jset_fn(js *J, jo *o, const char *k, jnative f) { jset(J, o, k, jobjv(jnative_fn(J, f))); }

/* ======================================================================== erros */
static void jthrow(js *J, const char *fmt, ...) {
    if (!LIVE) return;
    char b[300];
    va_list ap;
    va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    int line = J->p < J->ntk ? J->tk[J->p].line : (J->ntk ? J->tk[J->ntk - 1].line : 0);
    snprintf(J->err, sizeof J->err, "%s (linha %d)", b, line);
    J->flow = JF_THROW;
    J->rv = jsv(jstr(J, b));
}
/* erro de sintaxe: vale também em modo de pular (o trecho não é JavaScript que o mOS entende) */
static void jsyntax(js *J, const char *what) {
    if (J->flow == JF_THROW && J->err[0]) return;
    int line = J->p < J->ntk ? J->tk[J->p].line : 0;
    snprintf(J->err, sizeof J->err, "SyntaxError: %s (linha %d)", what, line);
    J->flow = JF_THROW;
    J->fatal = 1;
    J->rv = jsv(jstr(J, J->err));
    J->exec = 0;
    J->p = J->ntk;                              /* para tudo: o resto do script não roda */
}

/* ======================================================================== conversões */
static const char *jnumstr(js *J, double n) {
    if (isnan(n)) return "NaN";
    if (isinf(n)) return n > 0 ? "Infinity" : "-Infinity";
    if (n == floor(n) && fabs(n) < 1e15) return jfmt(J, "%.0f", n == 0 ? 0.0 : n);
    char b[64];
    for (int pr = 1; pr <= 17; pr++) { snprintf(b, sizeof b, "%.*g", pr, n); if (strtod(b, 0) == n) break; }
    return jstr(J, b);
}
static const char *jtostr(js *J, jv v);
static double jtonum(js *J, jv v) {
    switch (v.t) {
    case JU: return NAN;
    case JN0: return 0;
    case JB: case JNUM: return v.n;
    case JS: {
        const char *s = v.s;
        while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
        if (!*s) return 0;
        char *e;
        double d = (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) ? (double)strtoull(s + 2, &e, 16) : strtod(s, &e);
        while (*e == ' ' || *e == '\t' || *e == '\n' || *e == '\r') e++;
        return *e ? NAN : d;
    }
    default:
        if (v.o->is_array) { if (!v.o->alen) return 0; if (v.o->alen == 1) return jtonum(J, v.o->arr[0]); }
        return NAN;
    }
}
static const char *jtostr(js *J, jv v) {
    switch (v.t) {
    case JU: return "undefined";
    case JN0: return "null";
    case JB: return v.n ? "true" : "false";
    case JNUM: return jnumstr(J, v.n);
    case JS: return v.s;
    default:
        if (v.o->is_array) {
            size_t tot = 1;
            const char **parts = ja(J, sizeof(char *) * (size_t)(v.o->alen + 1));
            for (int i = 0; i < v.o->alen; i++) {
                jv e = v.o->arr[i];
                parts[i] = (e.t == JU || e.t == JN0) ? "" : jtostr(J, e);
                tot += strlen(parts[i]) + 1;
            }
            char *o = ja(J, tot), *q = o;
            for (int i = 0; i < v.o->alen; i++) { if (i) *q++ = ','; size_t l = strlen(parts[i]); memcpy(q, parts[i], l); q += l; }
            *q = 0;
            return o;
        }
        return v.o->is_func ? "function" : "[object Object]";
    }
}
static int jtruthy(jv v) {
    switch (v.t) {
    case JU: case JN0: return 0;
    case JB: return v.n != 0;
    case JNUM: return v.n != 0 && !isnan(v.n);
    case JS: return v.s[0] != 0;
    default: return 1;
    }
}
static int jstrict_eq(jv a, jv b) {
    if (a.t != b.t) return 0;
    switch (a.t) {
    case JU: case JN0: return 1;
    case JB: case JNUM: return a.n == b.n;
    case JS: return !strcmp(a.s, b.s);
    default: return a.o == b.o;
    }
}
static int jloose_eq(js *J, jv a, jv b) {
    if (a.t == b.t) return jstrict_eq(a, b);
    if ((a.t == JU || a.t == JN0) && (b.t == JU || b.t == JN0)) return 1;
    if (a.t == JU || a.t == JN0 || b.t == JU || b.t == JN0) return 0;
    if (a.t == JO && b.t != JO) { jv s = jsv(jtostr(J, a)); return jloose_eq(J, s, b); }
    if (b.t == JO && a.t != JO) { jv s = jsv(jtostr(J, b)); return jloose_eq(J, a, s); }
    return jtonum(J, a) == jtonum(J, b);
}

/* ======================================================================== léxico */
static const char *const jpunct[] = {
    "===", "!==", ">>>", "<<=", ">>=", "==", "!=", "<=", ">=", "&&", "||", "++", "--", "+=", "-=", "*=", "/=", "%=",
    "<<", ">>", "=>", "{", "}", "(", ")", "[", "]", ";", ",", ".", "?", ":", "+", "-", "*", "/", "%", "<", ">", "=", "!",
    "&", "|", "^", "~", 0,
};
static void put_utf8(char *o, size_t *k, unsigned c) {
    if (c < 0x80) o[(*k)++] = (char)c;
    else if (c < 0x800) { o[(*k)++] = (char)(0xC0 | c >> 6); o[(*k)++] = (char)(0x80 | (c & 63)); }
    else { o[(*k)++] = (char)(0xE0 | c >> 12); o[(*k)++] = (char)(0x80 | ((c >> 6) & 63)); o[(*k)++] = (char)(0x80 | (c & 63)); }
}
/* tokens do fonte; -1 com J->err em erro léxico */
static int jlex(js *J, const char *s, size_t n, jtok **out, int *nout) {
    int cap = 256, nt = 0, line = 1;
    jtok *tk = ja(J, sizeof(jtok) * (size_t)cap);
    size_t i = 0;
    for (;;) {
        while (i < n) {
            if (s[i] == '\n') { line++; i++; }
            else if (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\f' || s[i] == '\v') i++;
            else if ((unsigned char)s[i] == 0xC2 && i + 1 < n && (unsigned char)s[i + 1] == 0xA0) i += 2;   /* nbsp */
            else if (s[i] == '/' && i + 1 < n && s[i + 1] == '/') { while (i < n && s[i] != '\n') i++; }
            else if (s[i] == '/' && i + 1 < n && s[i + 1] == '*') {
                i += 2;
                while (i + 1 < n && !(s[i] == '*' && s[i + 1] == '/')) { if (s[i] == '\n') line++; i++; }
                i += 2;
            } else break;
        }
        if (nt + 1 >= cap) {
            jtok *nk = ja(J, sizeof(jtok) * (size_t)cap * 2);
            memcpy(nk, tk, sizeof(jtok) * (size_t)nt);
            tk = nk; cap *= 2;
        }
        jtok *t = &tk[nt];
        t->line = line;
        if (i >= n) { t->t = TEOF; t->s = ""; nt++; break; }
        unsigned char c = (unsigned char)s[i];
        if ((c >= '0' && c <= '9') || (c == '.' && i + 1 < n && s[i + 1] >= '0' && s[i + 1] <= '9')) {
            char *e;
            if (c == '0' && i + 1 < n && (s[i + 1] == 'x' || s[i + 1] == 'X')) t->n = (double)strtoull(s + i + 2, &e, 16);
            else t->n = strtod(s + i, &e);
            t->t = TNUM;
            i = (size_t)(e - s);
        } else if (c == '"' || c == '\'') {
            char *o = ja(J, n - i + 1);
            size_t k = 0;
            i++;
            while (i < n && (unsigned char)s[i] != c) {
                if (s[i] == '\n') { snprintf(J->err, sizeof J->err, "SyntaxError: string sem fim (linha %d)", line); return -1; }
                if (s[i] == '\\' && i + 1 < n) {
                    i++;
                    switch (s[i]) {
                    case 'n': o[k++] = '\n'; break;
                    case 't': o[k++] = '\t'; break;
                    case 'r': o[k++] = '\r'; break;
                    case 'b': o[k++] = '\b'; break;
                    case 'f': o[k++] = '\f'; break;
                    case 'v': o[k++] = '\v'; break;
                    case '0': o[k++] = 0; break;
                    case '\n': line++; break;
                    case 'x': if (i + 2 < n) { char h[3] = {s[i + 1], s[i + 2], 0}; put_utf8(o, &k, (unsigned)strtoul(h, 0, 16)); i += 2; } break;
                    case 'u': if (i + 4 < n) { char h[5] = {s[i + 1], s[i + 2], s[i + 3], s[i + 4], 0}; put_utf8(o, &k, (unsigned)strtoul(h, 0, 16)); i += 4; } break;
                    default: o[k++] = s[i];
                    }
                    i++;
                    continue;
                }
                o[k++] = s[i++];
            }
            if (i >= n) { snprintf(J->err, sizeof J->err, "SyntaxError: string sem fim (linha %d)", line); return -1; }
            i++;
            o[k] = 0;
            t->t = TSTR; t->s = o;
        } else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$' || c >= 0x80) {
            size_t st = i;
            while (i < n && (((unsigned char)s[i] >= 'a' && (unsigned char)s[i] <= 'z') || (s[i] >= 'A' && s[i] <= 'Z') ||
                             (s[i] >= '0' && s[i] <= '9') || s[i] == '_' || s[i] == '$' || (unsigned char)s[i] >= 0x80)) i++;
            t->t = TID; t->s = jstrn(J, s + st, i - st);
        } else {
            int found = 0;
            for (int k = 0; jpunct[k]; k++) {
                size_t l = strlen(jpunct[k]);
                if (i + l <= n && !memcmp(s + i, jpunct[k], l)) { t->t = TP; t->s = jpunct[k]; i += l; found = 1; break; }
            }
            if (!found) { snprintf(J->err, sizeof J->err, "SyntaxError: caractere inesperado '%c' (linha %d)", c, line); return -1; }
        }
        nt++;
    }
    *out = tk; *nout = nt;
    return 0;
}

/* ======================================================================== análise e execução */
static jtok *cur(js *J) { return &J->tk[J->p < J->ntk ? J->p : J->ntk - 1]; }
static int isp(js *J, const char *p) { jtok *t = cur(J); return t->t == TP && !strcmp(t->s, p); }
static int isid(js *J, const char *w) { jtok *t = cur(J); return t->t == TID && !strcmp(t->s, w); }
static int isp_at(js *J, int at, const char *p) { if (at >= J->ntk) return 0; jtok *t = &J->tk[at]; return t->t == TP && !strcmp(t->s, p); }
static int isid_at(js *J, int at, const char *w) { if (at >= J->ntk) return 0; jtok *t = &J->tk[at]; return t->t == TID && (!w || !strcmp(t->s, w)); }
static void adv(js *J) { if (J->p < J->ntk - 1) J->p++; }
static int eat(js *J, const char *p) { if (isp(J, p)) { adv(J); return 1; } return 0; }
static void expect(js *J, const char *p) {
    if (eat(J, p)) return;
    char b[80]; snprintf(b, sizeof b, "esperava '%s' e veio '%s'", p, cur(J)->t == TEOF ? "fim" : cur(J)->s ? cur(J)->s : "número");
    jsyntax(J, b);
}
static int reserved(const char *w) {
    static const char *const r[] = {"var", "let", "const", "function", "if", "else", "for", "while", "do", "return", "break",
        "continue", "switch", "case", "default", "try", "catch", "finally", "throw", "typeof", "new", "delete", "in", "instanceof",
        "true", "false", "null", "undefined", "this", "void", "class", "with", 0};
    for (int i = 0; r[i]; i++) if (!strcmp(r[i], w)) return 1;
    return 0;
}

typedef struct { int k; jo *o; const char *name; int idx; } jref;  /* k: 0 nada, 1 variável, 2 propriedade, 3 índice de array */

static jv expr(js *J);
static jv assign(js *J);
static void stmt(js *J);
static void block(js *J);
static jv jcall(js *J, jv fn, jv self, jv *a, int n);

static jprop *jlookup(js *J, const char *name, jo **where) {
    for (jo *s = J->scope; s; s = s->parent) { jprop *p = jown(s, name); if (p) { if (where) *where = s; return p; } }
    return 0;
}
static void jdeclare(js *J, const char *name, jv v) { jset(J, J->scope, name, v); }

/* propriedade de um valor; métodos nativos de string e de array */
static jv str_m(js *J, jv self, const char *k);
static jv arr_m(js *J, jv self, const char *k);
static jv getprop(js *J, jv b, const char *k) {
    if (!LIVE) return jundef();
    if (b.t == JU || b.t == JN0) { jthrow(J, "TypeError: não é possível ler '%s' de %s", k, b.t == JU ? "undefined" : "null"); return jundef(); }
    if (b.t == JS) {
        if (!strcmp(k, "length")) return jnum((double)strlen(b.s));
        char *e; long ix = strtol(k, &e, 10);
        if (!*e && *k && ix >= 0 && (size_t)ix < strlen(b.s)) return jsv(jstrn(J, b.s + ix, 1));
        return str_m(J, b, k);
    }
    if (b.t == JNUM || b.t == JB) {
        if (!strcmp(k, "toString")) return str_m(J, b, "toString");
        if (!strcmp(k, "toFixed") && b.t == JNUM) return str_m(J, b, "toFixed");
        return jundef();
    }
    jo *o = b.o;
    if (o->is_array) {
        if (!strcmp(k, "length")) return jnum(o->alen);
        char *e; long ix = strtol(k, &e, 10);
        if (!*e && *k) return ix >= 0 && ix < o->alen ? o->arr[ix] : jundef();
        jv m = arr_m(J, b, k);
        if (m.t != JU) return m;
    }
    jprop *p = jown(o, k);
    if (p) return p->v;
    if (o->getter) { int f = 0; jv v = o->getter(J, o, k, &f); if (f) return v; }
    if (!strcmp(k, "toString")) return str_m(J, b, "toString");
    if (!strcmp(k, "hasOwnProperty")) return str_m(J, b, "hasOwnProperty");
    return jundef();
}
static void setprop(js *J, jv b, const char *k, jv v) {
    if (!LIVE) return;
    if (b.t != JO) { if (b.t == JU || b.t == JN0) jthrow(J, "TypeError: não é possível gravar '%s' em %s", k, b.t == JU ? "undefined" : "null"); return; }
    jo *o = b.o;
    if (o->is_array) {
        char *e; long ix = strtol(k, &e, 10);
        if (!*e && *k && ix >= 0 && ix < 1000000) { while (o->alen <= ix) jarr_push(J, o, jundef()); o->arr[ix] = v; return; }
        if (!strcmp(k, "length")) { double n = jtonum(J, v); if (n >= 0 && n <= o->alen) o->alen = (int)n; return; }
    }
    jset(J, o, k, v);
}
static jv refget(js *J, jref *r) {
    if (!LIVE) return jundef();
    if (r->k == 1) {
        jprop *p = jlookup(J, r->name, 0);
        if (p) return p->v;
        if (J->no_ref_err) return jundef();
        jthrow(J, "ReferenceError: %s não está definido", r->name);
        return jundef();
    }
    if (r->k == 2) return getprop(J, jobjv(r->o), r->name);
    return jundef();
}
static void refset(js *J, jref *r, jv v) {
    if (!LIVE) return;
    if (r->k == 1) {
        jo *w = 0;
        jprop *p = jlookup(J, r->name, &w);
        if (p) p->v = v; else jset(J, J->global, r->name, v);   /* atribuição sem declaração: global, como no modo não estrito */
    } else if (r->k == 2) setprop(J, jobjv(r->o), r->name, v);
    else jthrow(J, "SyntaxError: lado esquerdo da atribuição inválido");
}

/* function (a, b) { ... }: guarda as posições e pula o corpo */
static jo *func_lit(js *J) {
    jo *f = jnewo(J);
    f->is_func = 1; f->ftk = J->tk; f->fntk = J->ntk; f->fenv = J->scope;
    f->fpar = J->p;
    int save = J->exec; J->exec = 0;
    expect(J, "(");
    while (!isp(J, ")") && cur(J)->t != TEOF) {
        if (cur(J)->t != TID) { jsyntax(J, "parâmetro inválido"); break; }
        adv(J);
        if (!eat(J, ",")) break;
    }
    expect(J, ")");
    f->fbody = J->p;
    block(J);
    J->exec = save;
    return f;
}

static jv primary(js *J, jref *r) {
    jtok *t = cur(J);
    r->k = 0;
    if (t->t == TNUM) { adv(J); return jnum(t->n); }
    if (t->t == TSTR) { adv(J); return jsv(t->s); }
    if (t->t == TID) {
        const char *w = t->s;
        if (!strcmp(w, "true")) { adv(J); return jbool(1); }
        if (!strcmp(w, "false")) { adv(J); return jbool(0); }
        if (!strcmp(w, "null")) { adv(J); return jnull(); }
        if (!strcmp(w, "undefined")) { adv(J); return jundef(); }
        if (!strcmp(w, "this")) { adv(J); jprop *p = jlookup(J, "this", 0); return p ? p->v : jundef(); }
        if (!strcmp(w, "function")) {
            adv(J);
            if (cur(J)->t == TID && !isp(J, "(")) adv(J);       /* nome de função nomeada em expressão: ignorado */
            jo *f = func_lit(J);
            return LIVE ? jobjv(f) : jundef();
        }
        if (reserved(w)) { char b[80]; snprintf(b, sizeof b, "palavra inesperada '%s'", w); jsyntax(J, b); return jundef(); }
        adv(J);
        r->k = 1; r->name = w;
        return refget(J, r);
    }
    if (eat(J, "(")) { jv v = expr(J); expect(J, ")"); return v; }
    if (eat(J, "[")) {
        jo *a = LIVE ? jnewarr(J) : 0;
        while (!isp(J, "]") && cur(J)->t != TEOF) {
            jv v = assign(J);
            if (a && LIVE) jarr_push(J, a, v);
            if (!eat(J, ",")) break;
        }
        expect(J, "]");
        return a ? jobjv(a) : jundef();
    }
    if (eat(J, "{")) {
        jo *o = LIVE ? jnewo(J) : 0;
        while (!isp(J, "}") && cur(J)->t != TEOF) {
            jtok *k = cur(J);
            const char *key;
            if (k->t == TID || k->t == TSTR) key = k->s;
            else if (k->t == TNUM) key = jnumstr(J, k->n);
            else { jsyntax(J, "chave de objeto inválida"); break; }
            adv(J);
            expect(J, ":");
            jv v = assign(J);
            if (o && LIVE) jset(J, o, key, v);
            if (!eat(J, ",")) break;
        }
        expect(J, "}");
        return o ? jobjv(o) : jundef();
    }
    if (t->t == TEOF) jsyntax(J, "fim inesperado");
    else { char b[80]; snprintf(b, sizeof b, "token inesperado '%s'", t->s); jsyntax(J, b); }
    return jundef();
}

static int call_args(js *J, jv *a, int max) {
    int n = 0;
    expect(J, "(");
    while (!isp(J, ")") && cur(J)->t != TEOF) {
        jv v = assign(J);
        if (n < max) a[n++] = v;
        if (!eat(J, ",")) break;
    }
    expect(J, ")");
    return n;
}

static jv postfix(js *J, jref *r) {
    jv v = primary(J, r);
    jv self = jundef();
    for (;;) {
        if (isp(J, ".")) {
            adv(J);
            if (cur(J)->t != TID) { jsyntax(J, "nome de propriedade esperado"); return jundef(); }
            const char *k = cur(J)->s;
            adv(J);
            self = v;
            if (LIVE && v.t == JO) { r->k = 2; r->o = v.o; r->name = k; } else r->k = 0;
            v = getprop(J, v, k);
        } else if (isp(J, "[")) {
            adv(J);
            jv ix = expr(J);
            expect(J, "]");
            self = v;
            const char *k = LIVE ? jtostr(J, ix) : "";
            if (LIVE && v.t == JO) { r->k = 2; r->o = v.o; r->name = k; } else r->k = 0;
            v = getprop(J, v, k);
        } else if (isp(J, "(")) {
            jv a[16];
            int n = call_args(J, a, 16);
            r->k = 0;
            if (LIVE) v = jcall(J, v, self, a, n); else v = jundef();
            self = jundef();
        } else if (isp(J, "++") || isp(J, "--")) {
            int inc = isp(J, "++");
            adv(J);
            if (!LIVE) return jundef();
            if (!r->k) { jthrow(J, "SyntaxError: operando de ++/-- inválido"); return jundef(); }
            double old = jtonum(J, v);
            refset(J, r, jnum(inc ? old + 1 : old - 1));
            r->k = 0;
            return jnum(old);
        } else break;
    }
    return v;
}

static jv unary(js *J, jref *r) {
    if (isp(J, "!")) { adv(J); jref q = {0}; jv v = unary(J, &q); r->k = 0; return jbool(!jtruthy(v)); }
    if (isp(J, "-")) { adv(J); jref q = {0}; jv v = unary(J, &q); r->k = 0; return LIVE ? jnum(-jtonum(J, v)) : jundef(); }
    if (isp(J, "+")) { adv(J); jref q = {0}; jv v = unary(J, &q); r->k = 0; return LIVE ? jnum(jtonum(J, v)) : jundef(); }
    if (isp(J, "~")) { adv(J); jref q = {0}; jv v = unary(J, &q); r->k = 0; return LIVE ? jnum((double)~(int)(long long)jtonum(J, v)) : jundef(); }
    if (isp(J, "++") || isp(J, "--")) {
        int inc = isp(J, "++");
        adv(J);
        jref q = {0};
        jv v = unary(J, &q);
        r->k = 0;
        if (!LIVE) return jundef();
        if (!q.k) { jthrow(J, "SyntaxError: operando de ++/-- inválido"); return jundef(); }
        jv nv = jnum(jtonum(J, v) + (inc ? 1 : -1));
        refset(J, &q, nv);
        return nv;
    }
    if (isid(J, "typeof")) {
        adv(J);
        jref q = {0};
        int save = J->no_ref_err; J->no_ref_err = 1;
        jv v = unary(J, &q);
        J->no_ref_err = save;
        r->k = 0;
        if (!LIVE) return jundef();
        switch (v.t) {
        case JU: return jsv("undefined");
        case JN0: return jsv("object");
        case JB: return jsv("boolean");
        case JNUM: return jsv("number");
        case JS: return jsv("string");
        default: return jsv(v.o->is_func ? "function" : "object");
        }
    }
    if (isid(J, "void")) { adv(J); jref q = {0}; unary(J, &q); r->k = 0; return jundef(); }
    if (isid(J, "delete")) {
        adv(J);
        jref q = {0};
        unary(J, &q);
        r->k = 0;
        if (LIVE && q.k == 2) {
            jprop **pp = &q.o->props, *last = 0;
            while (*pp && strcmp((*pp)->k, q.name)) { last = *pp; pp = &(*pp)->next; }
            if (*pp) { if (q.o->last == *pp) q.o->last = last; *pp = (*pp)->next; }
        }
        return jbool(1);
    }
    if (isid(J, "new")) { jsyntax(J, "'new' não é suportado"); return jundef(); }
    return postfix(J, r);
}

static jv mul(js *J, jref *r) {
    jv a = unary(J, r);
    while (isp(J, "*") || isp(J, "/") || isp(J, "%")) {
        char op = cur(J)->s[0];
        adv(J);
        jref q = {0};
        jv b = unary(J, &q);
        r->k = 0;
        if (!LIVE) continue;
        double x = jtonum(J, a), y = jtonum(J, b);
        a = jnum(op == '*' ? x * y : op == '/' ? x / y : fmod(x, y));
    }
    return a;
}
static jv add(js *J, jref *r) {
    jv a = mul(J, r);
    while (isp(J, "+") || isp(J, "-")) {
        char op = cur(J)->s[0];
        adv(J);
        jref q = {0};
        jv b = mul(J, &q);
        r->k = 0;
        if (!LIVE) continue;
        if (op == '+' && (a.t == JS || b.t == JS || a.t == JO || b.t == JO)) {
            const char *x = jtostr(J, a), *y = jtostr(J, b);
            size_t lx = strlen(x), ly = strlen(y);
            char *o = ja(J, lx + ly + 1);
            memcpy(o, x, lx); memcpy(o + lx, y, ly + 1);
            a = jsv(o);
        } else {
            double x = jtonum(J, a), y = jtonum(J, b);
            a = jnum(op == '+' ? x + y : x - y);
        }
    }
    return a;
}
static jv shift(js *J, jref *r) {
    jv a = add(J, r);
    while (isp(J, "<<") || isp(J, ">>") || isp(J, ">>>")) {
        const char *op = cur(J)->s;
        adv(J);
        jref q = {0};
        jv b = add(J, &q);
        r->k = 0;
        if (!LIVE) continue;
        int x = (int)(long long)jtonum(J, a), y = (int)(long long)jtonum(J, b) & 31;
        a = jnum(!strcmp(op, "<<") ? (double)(int)((unsigned)x << y) : !strcmp(op, ">>") ? (double)(x >> y) : (double)((unsigned)x >> y));
    }
    return a;
}
static jv rel(js *J, jref *r) {
    jv a = shift(J, r);
    while (isp(J, "<") || isp(J, ">") || isp(J, "<=") || isp(J, ">=") || isid(J, "in") || isid(J, "instanceof")) {
        const char *op = cur(J)->s;
        adv(J);
        jref q = {0};
        jv b = shift(J, &q);
        r->k = 0;
        if (!LIVE) continue;
        if (!strcmp(op, "in")) {
            if (b.t != JO) { jthrow(J, "TypeError: 'in' sobre um valor que não é objeto"); continue; }
            a = jbool(getprop(J, b, jtostr(J, a)).t != JU);
            continue;
        }
        if (!strcmp(op, "instanceof")) { a = jbool(0); continue; }
        int c;
        if (a.t == JS && b.t == JS) c = strcmp(a.s, b.s);
        else {
            double x = jtonum(J, a), y = jtonum(J, b);
            if (isnan(x) || isnan(y)) { a = jbool(0); continue; }
            c = x < y ? -1 : x > y ? 1 : 0;
        }
        a = jbool(op[0] == '<' ? (op[1] ? c <= 0 : c < 0) : (op[1] ? c >= 0 : c > 0));
    }
    return a;
}
static jv eq(js *J, jref *r) {
    jv a = rel(J, r);
    while (isp(J, "==") || isp(J, "!=") || isp(J, "===") || isp(J, "!==")) {
        const char *op = cur(J)->s;
        adv(J);
        jref q = {0};
        jv b = rel(J, &q);
        r->k = 0;
        if (!LIVE) continue;
        int e = strlen(op) == 3 ? jstrict_eq(a, b) : jloose_eq(J, a, b);
        a = jbool(op[0] == '=' ? e : !e);
    }
    return a;
}
static jv bitand_(js *J, jref *r) {
    jv a = eq(J, r);
    while (isp(J, "&")) { adv(J); jref q = {0}; jv b = eq(J, &q); r->k = 0; if (LIVE) a = jnum((double)((int)(long long)jtonum(J, a) & (int)(long long)jtonum(J, b))); }
    return a;
}
static jv bitxor_(js *J, jref *r) {
    jv a = bitand_(J, r);
    while (isp(J, "^")) { adv(J); jref q = {0}; jv b = bitand_(J, &q); r->k = 0; if (LIVE) a = jnum((double)((int)(long long)jtonum(J, a) ^ (int)(long long)jtonum(J, b))); }
    return a;
}
static jv bitor_(js *J, jref *r) {
    jv a = bitxor_(J, r);
    while (isp(J, "|")) { adv(J); jref q = {0}; jv b = bitxor_(J, &q); r->k = 0; if (LIVE) a = jnum((double)((int)(long long)jtonum(J, a) | (int)(long long)jtonum(J, b))); }
    return a;
}
static jv land(js *J, jref *r) {
    jv a = bitor_(J, r);
    while (isp(J, "&&")) {
        adv(J);
        r->k = 0;
        int save = J->exec;
        if (LIVE && !jtruthy(a)) J->exec = 0;              /* curto-circuito: o lado direito só é analisado */
        jref q = {0};
        jv b = bitor_(J, &q);
        J->exec = save;
        if (LIVE && jtruthy(a)) a = b;
    }
    return a;
}
static jv lor(js *J, jref *r) {
    jv a = land(J, r);
    while (isp(J, "||")) {
        adv(J);
        r->k = 0;
        int save = J->exec;
        if (LIVE && jtruthy(a)) J->exec = 0;
        jref q = {0};
        jv b = land(J, &q);
        J->exec = save;
        if (LIVE && !jtruthy(a)) a = b;
    }
    return a;
}
static jv cond(js *J, jref *r) {
    jv c = lor(J, r);
    if (!isp(J, "?")) return c;
    adv(J);
    r->k = 0;
    int live = LIVE, t = live && jtruthy(c), save = J->exec;
    if (live && !t) J->exec = 0;
    jv a = assign(J);
    J->exec = save;
    expect(J, ":");
    if (live && t) J->exec = 0;
    jv b = assign(J);
    J->exec = save;
    if (!live) return jundef();
    return t ? a : b;
}
static jv assign(js *J) {
    jref r = {0};
    jv v = cond(J, &r);
    const char *ops[] = {"=", "+=", "-=", "*=", "/=", "%=", 0};
    for (int i = 0; ops[i]; i++) {
        if (!isp(J, ops[i])) continue;
        jref target = r;
        adv(J);
        jv rhs = assign(J);
        if (!LIVE) return jundef();
        if (!target.k) { jthrow(J, "SyntaxError: lado esquerdo da atribuição inválido"); return jundef(); }
        if (i == 1 && (v.t == JS || rhs.t == JS || v.t == JO || rhs.t == JO)) {
            const char *x = jtostr(J, v), *y = jtostr(J, rhs);
            size_t lx = strlen(x), ly = strlen(y);
            char *o = ja(J, lx + ly + 1);
            memcpy(o, x, lx); memcpy(o + lx, y, ly + 1);
            rhs = jsv(o);
        } else if (i >= 1) {
            double x = jtonum(J, v), y = jtonum(J, rhs);
            rhs = jnum(i == 1 ? x + y : i == 2 ? x - y : i == 3 ? x * y : i == 4 ? x / y : fmod(x, y));
        }
        refset(J, &target, rhs);
        return rhs;
    }
    return v;
}
static jv expr(js *J) {
    jv v = assign(J);
    while (eat(J, ",")) v = assign(J);
    return v;
}

/* ======================================================================== chamadas */
static jv jcall(js *J, jv fn, jv self, jv *a, int n) {
    if (!LIVE) return jundef();
    if (fn.t != JO || !fn.o->is_func) { jthrow(J, "TypeError: o valor não é uma função"); return jundef(); }
    jo *f = fn.o;
    if (f->native) return f->native(J, self, a, n);
    if (J->depth >= JS_MAX_DEPTH) { jthrow(J, "RangeError: chamadas aninhadas demais"); return jundef(); }
    jtok *stk = J->tk; int sntk = J->ntk, sp = J->p;
    jo *sscope = J->scope;
    jo *env = jnewo(J);
    env->parent = f->fenv;
    J->tk = f->ftk; J->ntk = f->fntk; J->p = f->fpar;
    J->scope = env;
    jdeclare(J, "this", self);
    jo *args = jnewarr(J);
    for (int i = 0; i < n; i++) jarr_push(J, args, a[i]);
    jdeclare(J, "arguments", jobjv(args));
    adv(J);                                                  /* '(' */
    int k = 0;
    while (cur(J)->t == TID) {
        jdeclare(J, cur(J)->s, k < n ? a[k] : jundef());
        k++;
        adv(J);
        if (!eat(J, ",")) break;
    }
    J->p = f->fbody;
    J->depth++;
    block(J);
    J->depth--;
    jv rv = jundef();
    if (J->flow == JF_RET) { rv = J->rv; J->flow = 0; }
    else if (J->flow == JF_BRK || J->flow == JF_CONT) J->flow = 0;
    J->tk = stk; J->ntk = sntk; J->p = sp;
    J->scope = sscope;
    return rv;
}

/* ======================================================================== instruções */
static int step(js *J) {
    if (!LIVE) return 1;
    if (++J->steps > JS_MAX_STEPS) { jthrow(J, "RangeError: o script passou do limite de passos"); return 0; }
    return 1;
}
static void var_decl(js *J) {
    adv(J);                                                  /* var/let/const */
    for (;;) {
        if (cur(J)->t != TID || reserved(cur(J)->s)) { jsyntax(J, "nome de variável esperado"); return; }
        const char *name = cur(J)->s;
        adv(J);
        jv v = jundef();
        int has = 0;
        if (eat(J, "=")) { v = assign(J); has = 1; }
        if (LIVE) {
            jprop *p = jown(J->scope, name);
            if (!p || has) jdeclare(J, name, v);
        }
        if (!eat(J, ",")) break;
    }
}
static void end_stmt(js *J) { if (!eat(J, ";") && !isp(J, "}") && cur(J)->t != TEOF) { /* ASI: aceita fim de linha */
        if (J->p > 0 && J->tk[J->p].line > J->tk[J->p - 1].line) return;
        jsyntax(J, "esperava ';'");
    } }
static void block(js *J) {
    expect(J, "{");
    while (!isp(J, "}") && cur(J)->t != TEOF) {
        int at = J->p;
        stmt(J);
        if (J->p == at) { jsyntax(J, "instrução inválida"); return; }
    }
    expect(J, "}");
}
/* executa o corpo de laço; devolve 0 para sair do laço */
static int loop_body(js *J, int pos) {
    J->p = pos;
    stmt(J);
    if (J->flow == JF_BRK) { J->flow = 0; return 0; }
    if (J->flow == JF_CONT) J->flow = 0;
    if (J->flow) return 0;
    return step(J);
}
static void skip_stmt(js *J) { int save = J->exec; J->exec = 0; stmt(J); J->exec = save; }
static void skip_expr(js *J) { int save = J->exec; J->exec = 0; expr(J); J->exec = save; }

static void stmt(js *J) {
    if (!step(J)) return;
    jtok *t = cur(J);
    if (t->t == TP && !strcmp(t->s, "{")) { block(J); return; }
    if (t->t == TP && !strcmp(t->s, ";")) { adv(J); return; }
    if (t->t == TID) {
        const char *w = t->s;
        if (!strcmp(w, "var") || !strcmp(w, "let") || !strcmp(w, "const")) { var_decl(J); end_stmt(J); return; }
        if (!strcmp(w, "function") && isid_at(J, J->p + 1, 0)) {
            adv(J);
            const char *name = cur(J)->s;
            adv(J);
            jo *f = func_lit(J);
            if (LIVE) jdeclare(J, name, jobjv(f));
            return;
        }
        if (!strcmp(w, "if")) {
            adv(J);
            expect(J, "(");
            jv c = expr(J);
            expect(J, ")");
            int live = LIVE, tr = live && jtruthy(c);
            if (tr) stmt(J); else skip_stmt(J);
            if (isid(J, "else")) {
                adv(J);
                if (live && !tr && !J->flow) stmt(J); else skip_stmt(J);
            }
            return;
        }
        if (!strcmp(w, "while")) {
            adv(J);
            expect(J, "(");
            int cpos = J->p;
            skip_expr(J);
            expect(J, ")");
            int bpos = J->p;
            skip_stmt(J);
            int end = J->p;
            if (LIVE) {
                for (;;) {
                    J->p = cpos;
                    jv c = expr(J);
                    if (!LIVE || !jtruthy(c)) break;
                    if (!loop_body(J, bpos)) break;
                }
            }
            J->p = end;
            return;
        }
        if (!strcmp(w, "do")) {
            adv(J);
            int bpos = J->p;
            skip_stmt(J);
            if (!isid(J, "while")) { jsyntax(J, "esperava 'while' depois do 'do'"); return; }
            adv(J);
            expect(J, "(");
            int cpos = J->p;
            skip_expr(J);
            expect(J, ")");
            eat(J, ";");
            int end = J->p;
            if (LIVE) {
                for (;;) {
                    if (!loop_body(J, bpos)) break;
                    J->p = cpos;
                    jv c = expr(J);
                    if (!LIVE || !jtruthy(c)) break;
                }
            }
            J->p = end;
            return;
        }
        if (!strcmp(w, "for")) {
            adv(J);
            expect(J, "(");
            /* for (var k in obj) */
            int at = J->p, decl = isid(J, "var") || isid(J, "let") || isid(J, "const");
            if (isid_at(J, at + decl, 0) && isid_at(J, at + decl + 1, "in")) {
                const char *name = J->tk[at + decl].s;
                J->p = at + decl + 2;
                jv o = expr(J);
                expect(J, ")");
                int bpos = J->p;
                skip_stmt(J);
                int end = J->p;
                if (LIVE && o.t == JO) {
                    jo *ob = o.o;
                    if (ob->is_array) {
                        int n = ob->alen;
                        for (int i = 0; i < n; i++) {
                            jref r = {1, 0, name, 0};
                            if (decl) jdeclare(J, name, jsv(jnumstr(J, i))); else refset(J, &r, jsv(jnumstr(J, i)));
                            if (!loop_body(J, bpos)) break;
                        }
                    } else {
                        for (jprop *p = ob->props; p; p = p->next) {
                            jref r = {1, 0, name, 0};
                            if (decl) jdeclare(J, name, jsv(p->k)); else refset(J, &r, jsv(p->k));
                            if (!loop_body(J, bpos)) break;
                        }
                    }
                } else if (LIVE && o.t == JS) {
                    size_t n = strlen(o.s);
                    for (size_t i = 0; i < n; i++) { jdeclare(J, name, jsv(jnumstr(J, (double)i))); if (!loop_body(J, bpos)) break; }
                }
                J->p = end;
                return;
            }
            if (decl) var_decl(J); else if (!isp(J, ";")) expr(J);
            expect(J, ";");
            int cpos = J->p;
            if (!isp(J, ";")) skip_expr(J);
            expect(J, ";");
            int spos = J->p;
            if (!isp(J, ")")) skip_expr(J);
            expect(J, ")");
            int bpos = J->p;
            skip_stmt(J);
            int end = J->p;
            if (LIVE) {
                for (;;) {
                    J->p = cpos;
                    if (!isp(J, ";")) { jv c = expr(J); if (!LIVE || !jtruthy(c)) break; }
                    if (!loop_body(J, bpos)) break;
                    J->p = spos;
                    if (!isp(J, ")")) expr(J);
                    if (!LIVE) break;
                }
            }
            J->p = end;
            return;
        }
        if (!strcmp(w, "return")) {
            adv(J);
            jv v = jundef();
            int line = J->tk[J->p - 1].line;
            if (!isp(J, ";") && !isp(J, "}") && cur(J)->t != TEOF && cur(J)->line == line) v = expr(J);
            end_stmt(J);
            if (LIVE) { J->rv = v; J->flow = JF_RET; }
            return;
        }
        if (!strcmp(w, "break") || !strcmp(w, "continue")) {
            int brk = w[0] == 'b';
            adv(J);
            end_stmt(J);
            if (LIVE) J->flow = brk ? JF_BRK : JF_CONT;
            return;
        }
        if (!strcmp(w, "throw")) {
            adv(J);
            jv v = expr(J);
            end_stmt(J);
            if (LIVE) {
                snprintf(J->err, sizeof J->err, "exceção: %s", jtostr(J, v));
                J->rv = v; J->flow = JF_THROW;
            }
            return;
        }
        if (!strcmp(w, "try")) {
            adv(J);
            int live = LIVE;
            block(J);
            int thrown = live && J->flow == JF_THROW && !J->fatal;
            if (isid(J, "catch")) {
                adv(J);
                const char *name = 0;
                if (eat(J, "(")) { if (cur(J)->t == TID) { name = cur(J)->s; adv(J); } expect(J, ")"); }
                if (thrown) {
                    jv ex = J->rv;
                    J->flow = 0; J->err[0] = 0;
                    jo *env = jnewo(J);
                    env->parent = J->scope;
                    jo *sv = J->scope;
                    J->scope = env;
                    if (name) jdeclare(J, name, ex);
                    block(J);
                    J->scope = sv;
                } else { int s = J->exec; J->exec = 0; block(J); J->exec = s; }
            }
            if (isid(J, "finally")) {
                adv(J);
                if (live && !J->fatal) {
                    int fl = J->flow; jv rv = J->rv;
                    J->flow = 0;
                    block(J);
                    if (!J->flow) { J->flow = fl; J->rv = rv; }
                } else block(J);
            }
            return;
        }
        if (!strcmp(w, "switch")) {
            adv(J);
            expect(J, "(");
            jv d = expr(J);
            expect(J, ")");
            expect(J, "{");
            int cpos[64], bpos[64], isdef[64], nc = 0;
            while (!isp(J, "}") && cur(J)->t != TEOF) {
                if (nc >= 64) { jsyntax(J, "switch com casos demais"); return; }
                if (isid(J, "case")) { adv(J); cpos[nc] = J->p; isdef[nc] = 0; skip_expr(J); }
                else if (isid(J, "default")) { adv(J); cpos[nc] = -1; isdef[nc] = 1; }
                else { jsyntax(J, "esperava 'case' ou 'default'"); return; }
                expect(J, ":");
                bpos[nc++] = J->p;
                while (!isid(J, "case") && !isid(J, "default") && !isp(J, "}") && cur(J)->t != TEOF) skip_stmt(J);
            }
            expect(J, "}");
            int end = J->p;
            if (LIVE) {
                int start = -1, def = -1;
                for (int i = 0; i < nc && start < 0; i++) {
                    if (isdef[i]) { def = i; continue; }
                    J->p = cpos[i];
                    jv c = expr(J);
                    if (!LIVE) break;
                    if (jstrict_eq(d, c)) start = i;
                }
                if (start < 0) start = def;
                for (int i = start; i >= 0 && i < nc && LIVE; i++) {
                    J->p = bpos[i];
                    while (!isid(J, "case") && !isid(J, "default") && !isp(J, "}") && cur(J)->t != TEOF && LIVE) stmt(J);
                }
                if (J->flow == JF_BRK) J->flow = 0;
            }
            J->p = end;
            return;
        }
    }
    expr(J);
    end_stmt(J);
}

/* ======================================================================== métodos e funções globais */
static double argn(js *J, jv *a, int n, int i, double def) { return i < n && a[i].t != JU ? jtonum(J, a[i]) : def; }
static const char *args(js *J, jv *a, int n, int i, const char *def) { return i < n && a[i].t != JU ? jtostr(J, a[i]) : def; }
static jv m_str_indexof(js *J, jv self, jv *a, int n) {
    const char *s = jtostr(J, self), *q = args(J, a, n, 0, "undefined");
    long from = (long)argn(J, a, n, 1, 0), l = (long)strlen(s);
    if (from < 0) from = 0;
    if (from > l) return jnum(*q ? -1 : l);
    const char *f = strstr(s + from, q);
    return jnum(f ? (double)(f - s) : -1);
}
static jv m_str_lastindexof(js *J, jv self, jv *a, int n) {
    const char *s = jtostr(J, self), *q = args(J, a, n, 0, "undefined");
    long best = -1, ql = (long)strlen(q), l = (long)strlen(s);
    for (long i = 0; i + ql <= l; i++) if (!strncmp(s + i, q, (size_t)ql)) best = i;
    return jnum((double)best);
}
static long clampl(double d, long lo, long hi) { if (isnan(d)) return lo; if (d < lo) return lo; if (d > hi) return hi; return (long)d; }
static jv m_str_substring(js *J, jv self, jv *a, int n) {
    const char *s = jtostr(J, self);
    long l = (long)strlen(s), b = clampl(argn(J, a, n, 0, 0), 0, l), e = clampl(argn(J, a, n, 1, (double)l), 0, l);
    if (b > e) { long t = b; b = e; e = t; }
    return jsv(jstrn(J, s + b, (size_t)(e - b)));
}
static jv m_str_slice(js *J, jv self, jv *a, int n) {
    const char *s = jtostr(J, self);
    long l = (long)strlen(s);
    double bd = argn(J, a, n, 0, 0), ed = argn(J, a, n, 1, (double)l);
    if (bd < 0) bd += l;
    if (ed < 0) ed += l;
    long b = clampl(bd, 0, l), e = clampl(ed, 0, l);
    return jsv(e > b ? jstrn(J, s + b, (size_t)(e - b)) : "");
}
static jv m_str_substr(js *J, jv self, jv *a, int n) {
    const char *s = jtostr(J, self);
    long l = (long)strlen(s);
    double bd = argn(J, a, n, 0, 0);
    if (bd < 0) bd += l;
    long b = clampl(bd, 0, l), c = clampl(argn(J, a, n, 1, (double)(l - b)), 0, l - b);
    return jsv(jstrn(J, s + b, (size_t)c));
}
static jv m_str_case(js *J, jv self, int up) {
    char *o = jstr(J, jtostr(J, self));
    for (char *p = o; *p; p++) if (up ? (*p >= 'a' && *p <= 'z') : (*p >= 'A' && *p <= 'Z')) *p ^= 32;
    return jsv(o);
}
static jv m_str_lower(js *J, jv self, jv *a, int n) { (void)a; (void)n; return m_str_case(J, self, 0); }
static jv m_str_upper(js *J, jv self, jv *a, int n) { (void)a; (void)n; return m_str_case(J, self, 1); }
static jv m_str_charat(js *J, jv self, jv *a, int n) {
    const char *s = jtostr(J, self);
    double i = argn(J, a, n, 0, 0);
    return jsv(i >= 0 && i < (double)strlen(s) ? jstrn(J, s + (long)i, 1) : "");
}
static jv m_str_charcodeat(js *J, jv self, jv *a, int n) {
    const char *s = jtostr(J, self);
    double i = argn(J, a, n, 0, 0);
    return i >= 0 && i < (double)strlen(s) ? jnum((unsigned char)s[(long)i]) : jnum(NAN);
}
static jv m_str_split(js *J, jv self, jv *a, int n) {
    const char *s = jtostr(J, self);
    jo *r = jnewarr(J);
    if (n < 1 || a[0].t == JU) { jarr_push(J, r, jsv(s)); return jobjv(r); }
    const char *sep = jtostr(J, a[0]);
    size_t sl = strlen(sep);
    if (!sl) { for (const char *p = s; *p; p++) jarr_push(J, r, jsv(jstrn(J, p, 1))); return jobjv(r); }
    const char *p = s, *f;
    while ((f = strstr(p, sep))) { jarr_push(J, r, jsv(jstrn(J, p, (size_t)(f - p)))); p = f + sl; }
    jarr_push(J, r, jsv(jstr(J, p)));
    return jobjv(r);
}
static jv m_str_trim(js *J, jv self, jv *a, int n) {
    (void)a; (void)n;
    const char *s = jtostr(J, self), *e = s + strlen(s);
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) e--;
    return jsv(jstrn(J, s, (size_t)(e - s)));
}
static jv m_str_starts(js *J, jv self, jv *a, int n) { const char *s = jtostr(J, self), *q = args(J, a, n, 0, "undefined"); return jbool(!strncmp(s, q, strlen(q))); }
static jv m_str_ends(js *J, jv self, jv *a, int n) {
    const char *s = jtostr(J, self), *q = args(J, a, n, 0, "undefined");
    size_t l = strlen(s), ql = strlen(q);
    return jbool(ql <= l && !strcmp(s + l - ql, q));
}
static jv m_str_includes(js *J, jv self, jv *a, int n) { return jbool(strstr(jtostr(J, self), args(J, a, n, 0, "undefined")) != 0); }
static jv m_str_replace(js *J, jv self, jv *a, int n) {
    const char *s = jtostr(J, self), *q = args(J, a, n, 0, "undefined"), *w = args(J, a, n, 1, "undefined");
    const char *f = strstr(s, q);
    if (!f) return jsv(s);
    size_t ls = strlen(s), lq = strlen(q), lw = strlen(w);
    char *o = ja(J, ls - lq + lw + 1);
    memcpy(o, s, (size_t)(f - s)); memcpy(o + (f - s), w, lw); strcpy(o + (f - s) + lw, f + lq);
    return jsv(o);
}
static jv m_tostring(js *J, jv self, jv *a, int n) {
    if (self.t == JNUM && n > 0 && a[0].t != JU) {
        int base = (int)jtonum(J, a[0]);
        if (base >= 2 && base <= 36 && self.n == floor(self.n)) {
            char b[80]; int k = 79; b[k] = 0;
            long long v = (long long)fabs(self.n);
            do { int d = (int)(v % base); b[--k] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v /= base; } while (v && k > 1);
            if (self.n < 0) b[--k] = '-';
            return jsv(jstr(J, b + k));
        }
    }
    return jsv(jtostr(J, self));
}
static jv m_tofixed(js *J, jv self, jv *a, int n) { int d = (int)argn(J, a, n, 0, 0); if (d < 0) d = 0; if (d > 20) d = 20; return jsv(jfmt(J, "%.*f", d, jtonum(J, self))); }
static jv m_hasown(js *J, jv self, jv *a, int n) {
    if (self.t != JO) return jbool(0);
    const char *k = args(J, a, n, 0, "undefined");
    if (self.o->is_array) { char *e; long ix = strtol(k, &e, 10); if (!*e && *k) return jbool(ix >= 0 && ix < self.o->alen); }
    return jbool(jown(self.o, k) != 0);
}
static jv str_m(js *J, jv self, const char *k) {
    static const struct { const char *k; jnative f; } m[] = {
        {"indexOf", m_str_indexof}, {"lastIndexOf", m_str_lastindexof}, {"substring", m_str_substring}, {"substr", m_str_substr},
        {"slice", m_str_slice}, {"toLowerCase", m_str_lower}, {"toUpperCase", m_str_upper}, {"charAt", m_str_charat},
        {"charCodeAt", m_str_charcodeat}, {"split", m_str_split}, {"trim", m_str_trim}, {"startsWith", m_str_starts},
        {"endsWith", m_str_ends}, {"includes", m_str_includes}, {"replace", m_str_replace}, {"toString", m_tostring},
        {"toFixed", m_tofixed}, {"hasOwnProperty", m_hasown}, {0, 0},
    };
    for (int i = 0; m[i].k; i++) {
        if (strcmp(m[i].k, k)) continue;
        if (self.t != JS && strcmp(k, "toString") && strcmp(k, "toFixed") && strcmp(k, "hasOwnProperty")) break;
        return jobjv(jnative_fn(J, m[i].f));
    }
    return jundef();
}
static jv m_arr_push(js *J, jv self, jv *a, int n) { for (int i = 0; i < n; i++) jarr_push(J, self.o, a[i]); return jnum(self.o->alen); }
static jv m_arr_pop(js *J, jv self, jv *a, int n) { (void)J; (void)a; (void)n; return self.o->alen ? self.o->arr[--self.o->alen] : jundef(); }
static jv m_arr_shift(js *J, jv self, jv *a, int n) {
    (void)J; (void)a; (void)n;
    jo *o = self.o;
    if (!o->alen) return jundef();
    jv v = o->arr[0];
    memmove(o->arr, o->arr + 1, sizeof(jv) * (size_t)(o->alen - 1));
    o->alen--;
    return v;
}
static jv m_arr_indexof(js *J, jv self, jv *a, int n) {
    (void)J;
    jv q = n > 0 ? a[0] : jundef();
    for (int i = 0; i < self.o->alen; i++) if (jstrict_eq(self.o->arr[i], q)) return jnum(i);
    return jnum(-1);
}
static jv m_arr_includes(js *J, jv self, jv *a, int n) { jv r = m_arr_indexof(J, self, a, n); return jbool(r.n >= 0); }
static jv m_arr_join(js *J, jv self, jv *a, int n) {
    const char *sep = args(J, a, n, 0, ",");
    size_t tot = 1, sl = strlen(sep);
    const char **parts = ja(J, sizeof(char *) * (size_t)(self.o->alen + 1));
    for (int i = 0; i < self.o->alen; i++) {
        jv e = self.o->arr[i];
        parts[i] = (e.t == JU || e.t == JN0) ? "" : jtostr(J, e);
        tot += strlen(parts[i]) + sl;
    }
    char *o = ja(J, tot), *q = o;
    for (int i = 0; i < self.o->alen; i++) { if (i) { memcpy(q, sep, sl); q += sl; } size_t l = strlen(parts[i]); memcpy(q, parts[i], l); q += l; }
    *q = 0;
    return jsv(o);
}
static jv m_arr_slice(js *J, jv self, jv *a, int n) {
    jo *o = self.o, *r = jnewarr(J);
    long l = o->alen;
    double bd = argn(J, a, n, 0, 0), ed = argn(J, a, n, 1, (double)l);
    if (bd < 0) bd += l;
    if (ed < 0) ed += l;
    for (long i = clampl(bd, 0, l); i < clampl(ed, 0, l); i++) jarr_push(J, r, o->arr[i]);
    return jobjv(r);
}
static jv m_arr_concat(js *J, jv self, jv *a, int n) {
    jo *r = jnewarr(J);
    for (int i = 0; i < self.o->alen; i++) jarr_push(J, r, self.o->arr[i]);
    for (int k = 0; k < n; k++) {
        if (a[k].t == JO && a[k].o->is_array) for (int i = 0; i < a[k].o->alen; i++) jarr_push(J, r, a[k].o->arr[i]);
        else jarr_push(J, r, a[k]);
    }
    return jobjv(r);
}
static jv arr_m(js *J, jv self, const char *k) {
    static const struct { const char *k; jnative f; } m[] = {
        {"push", m_arr_push}, {"pop", m_arr_pop}, {"shift", m_arr_shift}, {"indexOf", m_arr_indexof}, {"includes", m_arr_includes},
        {"join", m_arr_join}, {"slice", m_arr_slice}, {"concat", m_arr_concat}, {"toString", m_arr_join}, {0, 0},
    };
    (void)self;
    for (int i = 0; m[i].k; i++) if (!strcmp(m[i].k, k)) return jobjv(jnative_fn(J, m[i].f));
    return jundef();
}
static jv g_parseint(js *J, jv self, jv *a, int n) {
    (void)self;
    const char *s = args(J, a, n, 0, "");
    int base = (int)argn(J, a, n, 1, 0);
    while (*s == ' ' || *s == '\t' || *s == '\n') s++;
    int neg = 0;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { s += 2; base = 16; }
    if (!base) base = 10;
    if (base < 2 || base > 36) return jnum(NAN);
    double v = 0; int any = 0;
    for (;; s++) {
        int c = *s, d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : 99;
        if (d >= base) break;
        v = v * base + d; any = 1;
    }
    return any ? jnum(neg ? -v : v) : jnum(NAN);
}
static jv g_parsefloat(js *J, jv self, jv *a, int n) {
    (void)self;
    const char *s = args(J, a, n, 0, "");
    char *e;
    double d = strtod(s, &e);
    return e == s ? jnum(NAN) : jnum(d);
}
static jv g_isnan(js *J, jv self, jv *a, int n) { (void)self; return jbool(isnan(argn(J, a, n, 0, NAN))); }
static jv g_string(js *J, jv self, jv *a, int n) { (void)self; return jsv(n ? jtostr(J, a[0]) : ""); }
static jv g_number(js *J, jv self, jv *a, int n) { (void)self; return jnum(n ? jtonum(J, a[0]) : 0); }
static jv g_boolean(js *J, jv self, jv *a, int n) { (void)J; (void)self; return jbool(n && jtruthy(a[0])); }
static jv g_isarray(js *J, jv self, jv *a, int n) { (void)J; (void)self; return jbool(n && a[0].t == JO && a[0].o->is_array); }
static jv g_keys(js *J, jv self, jv *a, int n) {
    (void)self;
    jo *r = jnewarr(J);
    if (n && a[0].t == JO) {
        if (a[0].o->is_array) for (int i = 0; i < a[0].o->alen; i++) jarr_push(J, r, jsv(jnumstr(J, i)));
        for (jprop *p = a[0].o->props; p; p = p->next) jarr_push(J, r, jsv(p->k));
    }
    return jobjv(r);
}
static jv g_math1(js *J, jv *a, int n, double (*f)(double)) { return jnum(f(argn(J, a, n, 0, NAN))); }
static double jround(double x) { return floor(x + 0.5); }
static jv g_floor(js *J, jv self, jv *a, int n) { (void)self; return g_math1(J, a, n, floor); }
static jv g_ceil(js *J, jv self, jv *a, int n) { (void)self; return g_math1(J, a, n, ceil); }
static jv g_round(js *J, jv self, jv *a, int n) { (void)self; return g_math1(J, a, n, jround); }
static jv g_abs(js *J, jv self, jv *a, int n) { (void)self; return g_math1(J, a, n, fabs); }
static jv g_minmax(js *J, jv *a, int n, int mx) {
    double r = mx ? -INFINITY : INFINITY;
    for (int i = 0; i < n; i++) { double v = jtonum(J, a[i]); if (isnan(v)) return jnum(NAN); if (mx ? v > r : v < r) r = v; }
    return jnum(r);
}
static jv g_max(js *J, jv self, jv *a, int n) { (void)self; return g_minmax(J, a, n, 1); }
static jv g_min(js *J, jv self, jv *a, int n) { (void)self; return g_minmax(J, a, n, 0); }
static jv g_pow(js *J, jv self, jv *a, int n) { (void)self; return jnum(pow(argn(J, a, n, 0, NAN), argn(J, a, n, 1, NAN))); }

static js *js_new(void) {
    js *J = calloc(1, sizeof *J);
    if (!J) return 0;
    J->global = jnewo(J);
    J->scope = J->global;
    J->exec = 1;
    jo *g = J->global;
    jset_fn(J, g, "parseInt", g_parseint);
    jset_fn(J, g, "parseFloat", g_parsefloat);
    jset_fn(J, g, "isNaN", g_isnan);
    jset_fn(J, g, "String", g_string);
    jset_fn(J, g, "Number", g_number);
    jset_fn(J, g, "Boolean", g_boolean);
    jset(J, g, "NaN", jnum(NAN));
    jset(J, g, "Infinity", jnum(INFINITY));
    jo *m = jnewo(J);
    jset_fn(J, m, "floor", g_floor); jset_fn(J, m, "ceil", g_ceil); jset_fn(J, m, "round", g_round); jset_fn(J, m, "abs", g_abs);
    jset_fn(J, m, "max", g_max); jset_fn(J, m, "min", g_min); jset_fn(J, m, "pow", g_pow);
    jset(J, g, "Math", jobjv(m));
    jo *ar = jnewo(J);
    jset_fn(J, ar, "isArray", g_isarray);
    jset(J, g, "Array", jobjv(ar));
    jo *ob = jnewo(J);
    jset_fn(J, ob, "keys", g_keys);
    jset(J, g, "Object", jobjv(ob));
    return J;
}
static void js_free(js *J) {
    if (!J) return;
    for (jarena *a = J->ar, *nx; a; a = nx) { nx = a->next; free(a); }
    free(J);
}
/* roda um script inteiro no escopo global. 0 = ok; -1 = erro (J->err) */
static int js_run(js *J, const char *src, size_t n) {
    jtok *tk; int nt;
    J->err[0] = 0;
    if (jlex(J, src, n, &tk, &nt) < 0) return -1;
    jtok *stk = J->tk; int sntk = J->ntk, sp = J->p;
    J->tk = tk; J->ntk = nt; J->p = 0; J->flow = 0; J->exec = 1; J->scope = J->global;
    /* declarações de função valem desde o começo do script (hoisting) */
    int depth = 0;
    for (int i = 0; i + 2 < nt; i++) {
        if (tk[i].t == TP && (tk[i].s[0] == '{' || tk[i].s[0] == '(' || tk[i].s[0] == '[')) depth++;
        else if (tk[i].t == TP && (tk[i].s[0] == '}' || tk[i].s[0] == ')' || tk[i].s[0] == ']')) depth--;
        if (!depth && tk[i].t == TID && !strcmp(tk[i].s, "function") && tk[i + 1].t == TID && tk[i + 2].t == TP && !strcmp(tk[i + 2].s, "(")) {
            J->p = i + 2;
            jo *f = func_lit(J);
            if (J->flow) break;
            jdeclare(J, tk[i + 1].s, jobjv(f));
        }
    }
    J->p = 0;
    while (cur(J)->t != TEOF && !J->flow) {
        int at = J->p;
        stmt(J);
        if (J->p == at && !J->flow) { jsyntax(J, "instrução inválida"); break; }
    }
    int r = 0;
    if (J->flow == JF_THROW || J->fatal) { if (!J->err[0]) snprintf(J->err, sizeof J->err, "exceção: %s", jtostr(J, J->rv)); r = -1; }
    J->flow = 0; J->exec = 1; J->fatal = 0;
    J->tk = stk; J->ntk = sntk; J->p = sp;
    return r;
}
/* avalia uma expressão (atributo da Distribution). 0 = ok, -1 = erro */
static int js_eval(js *J, const char *src, jv *out) {
    jtok *tk; int nt;
    J->err[0] = 0;
    *out = jundef();
    if (jlex(J, src, strlen(src), &tk, &nt) < 0) return -1;
    jtok *stk = J->tk; int sntk = J->ntk, sp = J->p;
    J->tk = tk; J->ntk = nt; J->p = 0; J->flow = 0; J->exec = 1; J->scope = J->global;
    jv v = expr(J);
    eat(J, ";");
    if (!J->flow && cur(J)->t != TEOF) jsyntax(J, "sobra depois da expressão");
    int r = 0;
    if (J->flow == JF_THROW || J->fatal) { if (!J->err[0]) snprintf(J->err, sizeof J->err, "exceção: %s", jtostr(J, J->rv)); r = -1; }
    else *out = v;
    J->flow = 0; J->exec = 1; J->fatal = 0;
    J->tk = stk; J->ntk = sntk; J->p = sp;
    return r;
}
#endif
