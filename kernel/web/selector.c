/* mOS — seletores CSS (Selectors Level 4) para o DOM: querySelector, querySelectorAll, matches, closest.
 *
 * Feito a partir das especificações (CSS Syntax 3 para os tokens e o An+B, Selectors 4 para a gramática e o
 * casamento, HTML 4.16 para as pseudo-classes de formulário e a caixa dos atributos). Um seletor inválido devolve
 * NULL, e quem chama lança o SyntaxError do DOM.
 *
 *   tokens:    identificador com escapes (\41, \", \\), cadeia, hash, número, dimensão, delimitadores, comentários
 *   gramática: lista de complexos; combinadores ' ', >, +, ~; tipo e * com namespace (*|a, |a); #id; .classe;
 *              [ns|atr op valor i/s]; pseudo-classes, com :is/:where (lista tolerante), :not, :has (relativos),
 *              :nth-child(An+B of S) e as outras nth; pseudo-elementos (válidos, mas nunca casam no querySelector)
 */
#include "kernel.h"
#include "web.h"
#include "selector.h"

/* ============================================================ tokens (CSS Syntax 3, 4.3) */
enum { T_EOF, T_IDENT, T_FUNC, T_AT, T_HASH, T_STR, T_BADSTR, T_NUM, T_PCT, T_DIM, T_WS, T_DELIM, T_COLON, T_SEMI,
       T_COMMA, T_LBR, T_RBR, T_LPAR, T_RPAR, T_LBRC, T_RBRC, T_URL, T_BADURL, T_CDO, T_CDC };

typedef struct {
    u8 t;
    u8 idhash;        /* T_HASH: o valor é um identificador válido ("id") */
    u8 isint;         /* T_NUM/T_DIM: inteiro, sem ponto nem expoente */
    u8 sign;          /* T_NUM/T_DIM: o número veio com + ou - explícito */
    u32 c;            /* T_DELIM: o caractere */
    double num;
    const char *s;    /* valor decodificado (ident, função, hash, cadeia, unidade da dimensão), no arena */
} tok_t;

typedef struct {
    arena_t *a;
    const u8 *p, *e;
    tok_t *v;
    int n, cap;
    bool oom;
} lexer_t;

static bool is_hex(u32 c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
static int hexv(u32 c) { return c <= '9' ? (int)c - '0' : (c | 0x20) - 'a' + 10; }
static bool is_ws(u32 c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }
static bool name_start(u32 c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0x80; }
static bool name_char(u32 c) { return name_start(c) || (c >= '0' && c <= '9') || c == '-'; }

/* um ponto de código UTF-8 em p (sem passar de e); n = bytes lidos. Sequência inválida vira U+FFFD */
static u32 cp_at(const u8 *p, const u8 *e, int *n) {
    if (p >= e) { *n = 0; return 0xFFFFFFFFu; }
    u32 c = p[0];
    if (c < 0x80) { *n = 1; return c; }
    int k = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    if (k == 1 || p + k > e) { *n = 1; return 0xFFFD; }
    u32 v = k == 2 ? c & 0x1F : k == 3 ? c & 0x0F : c & 0x07;
    for (int i = 1; i < k; i++) { if ((p[i] & 0xC0) != 0x80) { *n = 1; return 0xFFFD; } v = (v << 6) | (p[i] & 0x3F); }
    *n = k;
    return v;
}

typedef struct { char *b; int n, cap; arena_t *a; bool oom; } sbuf8_t;

static void sb8_put(sbuf8_t *s, u32 c) {
    char t[4];
    int k;
    if (c < 0x80) { t[0] = (char)c; k = 1; }
    else if (c < 0x800) { t[0] = (char)(0xC0 | (c >> 6)); t[1] = (char)(0x80 | (c & 0x3F)); k = 2; }
    else if (c < 0x10000) { t[0] = (char)(0xE0 | (c >> 12)); t[1] = (char)(0x80 | ((c >> 6) & 0x3F)); t[2] = (char)(0x80 | (c & 0x3F)); k = 3; }
    else { t[0] = (char)(0xF0 | (c >> 18)); t[1] = (char)(0x80 | ((c >> 12) & 0x3F)); t[2] = (char)(0x80 | ((c >> 6) & 0x3F)); t[3] = (char)(0x80 | (c & 0x3F)); k = 4; }
    if (s->n + k + 1 > s->cap) {
        int nc = s->cap ? s->cap * 2 : 32;
        while (nc < s->n + k + 1) nc *= 2;
        char *nb = arena_alloc(s->a, (usize)nc);
        if (!nb) { s->oom = true; return; }
        if (s->b) memcpy(nb, s->b, (usize)s->n);
        s->b = nb;
        s->cap = nc;
    }
    for (int i = 0; i < k; i++) s->b[s->n++] = t[i];
    s->b[s->n] = 0;
}

static const char *sb8_str(sbuf8_t *s) { if (!s->b) { s->b = arena_alloc(s->a, 1); if (!s->b) { s->oom = true; return ""; } } return s->b; }

/* entrada pré-processada: CR, CRLF e FF viram LF; NUL vira U+FFFD (Syntax 3.3) */
static u32 lx_peek(lexer_t *L, int ahead, int *len) {
    const u8 *p = L->p;
    u32 c = 0;
    int n = 0;
    for (int i = 0; i <= ahead; i++) {
        c = cp_at(p, L->e, &n);
        if (c == 0xFFFFFFFFu) { if (len) *len = 0; return c; }
        if (c == '\r') { if (p + 1 < L->e && p[1] == '\n') n = 2; c = '\n'; }
        else if (c == '\f') c = '\n';
        else if (c == 0) c = 0xFFFD;
        if (i < ahead) p += n;
    }
    if (len) *len = n;
    return c;
}
static u32 lx_next(lexer_t *L) { int n; u32 c = lx_peek(L, 0, &n); L->p += n; return c; }
#define EOFC 0xFFFFFFFFu

/* "two code points are a valid escape" */
static bool valid_esc(u32 a, u32 b) { return a == '\\' && b != '\n'; }
static bool starts_ident(u32 a, u32 b, u32 c) {
    if (a == '-') return name_start(b) || b == '-' || valid_esc(b, c);
    if (name_start(a)) return true;
    return valid_esc(a, b);
}

/* "consume an escaped code point" (a barra já foi lida) */
static u32 lx_escape(lexer_t *L) {
    u32 c = lx_next(L);
    if (c == EOFC) return 0xFFFD;
    if (is_hex(c)) {
        u32 v = (u32)hexv(c);
        for (int i = 0; i < 5 && is_hex(lx_peek(L, 0, NULL)); i++) v = v * 16 + (u32)hexv(lx_next(L));
        if (is_ws(lx_peek(L, 0, NULL))) lx_next(L);
        if (v == 0 || (v >= 0xD800 && v <= 0xDFFF) || v > 0x10FFFF) v = 0xFFFD;
        return v;
    }
    return c;
}

static const char *lx_name(lexer_t *L) {
    sbuf8_t s = { .a = L->a };
    for (;;) {
        u32 c = lx_peek(L, 0, NULL), c2 = lx_peek(L, 1, NULL);
        if (c != EOFC && name_char(c)) { lx_next(L); sb8_put(&s, c); }
        else if (valid_esc(c, c2)) { lx_next(L); sb8_put(&s, lx_escape(L)); }
        else break;
    }
    if (s.oom) L->oom = true;
    return sb8_str(&s);
}

static void lx_number(lexer_t *L, tok_t *t) {
    double v = 0, frac = 0, scale = 1;
    int sign = 1, esign = 1, ex = 0;
    bool isint = true;
    u32 c = lx_peek(L, 0, NULL);
    t->sign = 0;
    if (c == '+' || c == '-') { if (c == '-') sign = -1; t->sign = 1; lx_next(L); }
    while ((c = lx_peek(L, 0, NULL)) >= '0' && c <= '9') { v = v * 10 + (c - '0'); lx_next(L); }
    if (c == '.' && lx_peek(L, 1, NULL) >= '0' && lx_peek(L, 1, NULL) <= '9') {
        isint = false;
        lx_next(L);
        while ((c = lx_peek(L, 0, NULL)) >= '0' && c <= '9') { scale /= 10; frac += (c - '0') * scale; lx_next(L); }
    }
    c = lx_peek(L, 0, NULL);
    if (c == 'e' || c == 'E') {
        u32 d = lx_peek(L, 1, NULL), d2 = lx_peek(L, 2, NULL);
        if ((d >= '0' && d <= '9') || ((d == '+' || d == '-') && d2 >= '0' && d2 <= '9')) {
            isint = false;
            lx_next(L);
            if (d == '+' || d == '-') { if (d == '-') esign = -1; lx_next(L); }
            while ((c = lx_peek(L, 0, NULL)) >= '0' && c <= '9') { if (ex < 400) ex = ex * 10 + (int)(c - '0'); lx_next(L); }
        }
    }
    v += frac;
    while (ex-- > 0) v = esign > 0 ? v * 10 : v / 10;
    t->num = sign * v;
    t->isint = isint;
}

static bool lx_push(lexer_t *L, tok_t *t) {
    if (L->n == L->cap) {
        int nc = L->cap ? L->cap * 2 : 32;
        tok_t *nv = arena_alloc(L->a, sizeof(tok_t) * (usize)nc);
        if (!nv) { L->oom = true; return false; }
        if (L->v) memcpy(nv, L->v, sizeof(tok_t) * (usize)L->n);
        L->v = nv;
        L->cap = nc;
    }
    L->v[L->n++] = *t;
    return true;
}

static void lex_all(lexer_t *L) {
    for (;;) {
        tok_t t = {0};
        u32 c = lx_peek(L, 0, NULL);
        if (c == EOFC) { t.t = T_EOF; lx_push(L, &t); return; }
        /* comentários */
        if (c == '/' && lx_peek(L, 1, NULL) == '*') {
            lx_next(L); lx_next(L);
            for (;;) {
                u32 d = lx_next(L);
                if (d == EOFC) break;
                if (d == '*' && lx_peek(L, 0, NULL) == '/') { lx_next(L); break; }
            }
            continue;
        }
        if (is_ws(c)) { while (is_ws(lx_peek(L, 0, NULL))) lx_next(L); t.t = T_WS; }
        else if (c == '"' || c == '\'') {
            lx_next(L);
            sbuf8_t s = { .a = L->a };
            t.t = T_STR;
            for (;;) {
                u32 d = lx_peek(L, 0, NULL);
                if (d == EOFC) break;
                if (d == c) { lx_next(L); break; }
                if (d == '\n') { t.t = T_BADSTR; break; }
                lx_next(L);
                if (d == '\\') {
                    u32 e = lx_peek(L, 0, NULL);
                    if (e == EOFC) continue;
                    if (e == '\n') { lx_next(L); continue; }
                    sb8_put(&s, lx_escape(L));
                } else sb8_put(&s, d);
            }
            t.s = sb8_str(&s);
            if (s.oom) L->oom = true;
        } else if (c == '#') {
            u32 a = lx_peek(L, 1, NULL), b = lx_peek(L, 2, NULL), d = lx_peek(L, 3, NULL);
            lx_next(L);
            if ((a != EOFC && name_char(a)) || valid_esc(a, b)) {
                t.t = T_HASH;
                t.idhash = starts_ident(a, b, d);
                t.s = lx_name(L);
            } else { t.t = T_DELIM; t.c = '#'; }
        } else if (c == '(' || c == ')' || c == '[' || c == ']' || c == '{' || c == '}' || c == ',' || c == ':' || c == ';') {
            lx_next(L);
            t.t = c == '(' ? T_LPAR : c == ')' ? T_RPAR : c == '[' ? T_LBR : c == ']' ? T_RBR : c == '{' ? T_LBRC :
                  c == '}' ? T_RBRC : c == ',' ? T_COMMA : c == ':' ? T_COLON : T_SEMI;
        } else if ((c >= '0' && c <= '9') ||
                   ((c == '+' || c == '-') && ((lx_peek(L, 1, NULL) >= '0' && lx_peek(L, 1, NULL) <= '9') ||
                                               (lx_peek(L, 1, NULL) == '.' && lx_peek(L, 2, NULL) >= '0' && lx_peek(L, 2, NULL) <= '9'))) ||
                   (c == '.' && lx_peek(L, 1, NULL) >= '0' && lx_peek(L, 1, NULL) <= '9')) {
            lx_number(L, &t);
            u32 a = lx_peek(L, 0, NULL), b = lx_peek(L, 1, NULL), d = lx_peek(L, 2, NULL);
            if (starts_ident(a, b, d)) { t.t = T_DIM; t.s = lx_name(L); }
            else if (a == '%') { lx_next(L); t.t = T_PCT; }
            else t.t = T_NUM;
        } else if (c == '-' && lx_peek(L, 1, NULL) == '-' && lx_peek(L, 2, NULL) == '>') {
            lx_next(L); lx_next(L); lx_next(L); t.t = T_CDC;
        } else if (c == '<' && lx_peek(L, 1, NULL) == '!' && lx_peek(L, 2, NULL) == '-' && lx_peek(L, 3, NULL) == '-') {
            for (int i = 0; i < 4; i++) lx_next(L);
            t.t = T_CDO;
        } else if (starts_ident(c, lx_peek(L, 1, NULL), lx_peek(L, 2, NULL))) {
            t.s = lx_name(L);
            if (lx_peek(L, 0, NULL) == '(') { lx_next(L); t.t = T_FUNC; }
            else t.t = T_IDENT;
        } else if (c == '@' && starts_ident(lx_peek(L, 1, NULL), lx_peek(L, 2, NULL), lx_peek(L, 3, NULL))) {
            lx_next(L); t.t = T_AT; t.s = lx_name(L);
        } else if (c == '\\') {   /* barra que não é escape válido: delimitador (erro de análise) */
            lx_next(L); t.t = T_DELIM; t.c = '\\';
        } else { lx_next(L); t.t = T_DELIM; t.c = c; }
        if (!lx_push(L, &t)) return;
    }
}

/* ============================================================ estrutura */
enum { K_TYPE, K_UNIV, K_ID, K_CLASS, K_ATTR, K_PSEUDO, K_PELEM };
enum { A_EXISTS, A_EQ, A_WORD, A_DASH, A_PREFIX, A_SUFFIX, A_SUBSTR };
enum {   /* pseudo-classes */
    P_NEVER = 1, P_ALWAYS, P_IS, P_NOT, P_HAS, P_NTH_CHILD, P_NTH_LAST_CHILD, P_NTH_OF_TYPE, P_NTH_LAST_OF_TYPE,
    P_FIRST_CHILD, P_LAST_CHILD, P_ONLY_CHILD, P_FIRST_OF_TYPE, P_LAST_OF_TYPE, P_ONLY_OF_TYPE, P_ROOT, P_SCOPE,
    P_EMPTY, P_LINK, P_CHECKED, P_DISABLED, P_ENABLED, P_REQUIRED, P_OPTIONAL, P_READ_ONLY, P_READ_WRITE,
    P_PLACEHOLDER_SHOWN, P_DEFAULT, P_INDETERMINATE, P_FOCUS, P_FOCUS_WITHIN, P_DEFINED, P_POPOVER_OPEN, P_OPEN,
    P_LANG, P_DIR, P_TARGET, P_HOST, P_MODAL, P_VALID, P_INVALID, P_HEADING
};

typedef struct sel_cx sel_cx;
struct sel_list { int n; sel_cx **v; bool forgiving; arena_t *a; };

typedef struct {
    u8 kind;
    u8 op;            /* K_ATTR: A_* */
    u8 ci;            /* K_ATTR: 0 padrão do HTML, 1 'i', 2 's' */
    u8 pc;            /* K_PSEUDO: P_* */
    u8 nsk;           /* namespace: 0 o padrão (qualquer um, sem @namespace), 1 qualquer (*|), 2 nenhum (|x) */
    const char *name; /* K_TYPE, K_ATTR: como escrito; K_ID, K_CLASS: o valor; K_PSEUDO P_LANG/P_DIR: argumento */
    const char *lname;/* K_TYPE, K_ATTR: em minúsculas ASCII (elementos HTML em documento HTML) */
    const char *val;  /* K_ATTR: o valor */
    int a, b;         /* nth */
    sel_list *sub;    /* :is/:where/:not/:has e o "of S" do nth-child */
} simple_t;

typedef struct { int n; simple_t *v; char comb; } cpd_t;   /* comb: combinador à esquerda deste composto */
struct sel_cx { int n; cpd_t *v; char rel; bool pelem; };     /* rel: :has, combinador relativo inicial */

/* ============================================================ parser */
typedef struct {
    arena_t *a;
    tok_t *t;
    int i, n;
    bool oom;
    int depth;
    bool in_has;      /* dentro de :has: outro :has e pseudo-elementos são inválidos */
    bool in_sub;      /* dentro de :is/:not/:where/:has: pseudo-elementos são inválidos */
} parser_t;

static tok_t *pk(parser_t *P) { return &P->t[P->i < P->n ? P->i : P->n - 1]; }
static tok_t *pk2(parser_t *P, int k) { int j = P->i + k; return &P->t[j < P->n ? j : P->n - 1]; }
static void skip_ws(parser_t *P) { while (pk(P)->t == T_WS) P->i++; }
static bool is_delim(tok_t *t, u32 c) { return t->t == T_DELIM && t->c == c; }
/* fecha ']' ou ')': o fim da entrada também fecha (CSS Syntax 3, 5.4.8: o bloco termina no EOF) */
static bool closes(parser_t *P, int tt) { if (pk(P)->t == tt) { P->i++; return true; } return pk(P)->t == T_EOF; }

static char *lower_dup(arena_t *a, const char *s) {
    int n = (int)strlen(s);
    char *d = arena_alloc(a, (usize)n + 1);
    if (!d) return NULL;
    for (int i = 0; i < n; i++) d[i] = (s[i] >= 'A' && s[i] <= 'Z') ? (char)(s[i] + 32) : s[i];
    d[n] = 0;
    return d;
}

static bool ascii_ieq(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
        if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
        if (x != y) return false;
    }
    return *a == *b;
}

static sel_list *parse_list(parser_t *P, int endtok, bool relative, bool forgiving);

typedef struct { simple_t *v; int n, cap; } svec_t;

static simple_t *sv_add(parser_t *P, svec_t *s) {
    if (s->n == s->cap) {
        int nc = s->cap ? s->cap * 2 : 4;
        simple_t *nv = arena_alloc(P->a, sizeof(simple_t) * (usize)nc);
        if (!nv) { P->oom = true; return NULL; }
        if (s->v) memcpy(nv, s->v, sizeof(simple_t) * (usize)s->n);
        s->v = nv;
        s->cap = nc;
    }
    simple_t *r = &s->v[s->n++];
    memset(r, 0, sizeof *r);
    return r;
}

/* An+B (Syntax 3, 6.2) nos tokens até o ')' ou o "of"; devolve false se mal formado */
static bool parse_anb(parser_t *P, int *A, int *B) {
    skip_ws(P);
    tok_t *t = pk(P);
    int a = 0, b = 0;
    bool need_b = false;   /* "n-" ou "-n-" seguido de inteiro sem sinal */
    int bsign = 0;         /* sinal que veio como delimitador antes do b */
    if (t->t == T_IDENT && ascii_ieq(t->s, "odd")) { P->i++; *A = 2; *B = 1; return true; }
    if (t->t == T_IDENT && ascii_ieq(t->s, "even")) { P->i++; *A = 2; *B = 0; return true; }
    if (t->t == T_NUM) { if (!t->isint) return false; P->i++; *A = 0; *B = (int)t->num; return true; }
    /* forma com n: <n-dimension>, <ndash-dimension>, <ndashdigit-dimension>, ident n, -n, n-, -n-, n-3, -n-3, +n... */
    const char *unit = NULL;
    bool plus = false;
    if (is_delim(t, '+')) {
        tok_t *u = pk2(P, 1);
        if (u->t != T_IDENT) return false;   /* "+ n" não vale: o + tem de estar colado */
        P->i++;
        t = pk(P);
        plus = true;
    }
    if (t->t == T_DIM) {
        if (!t->isint) return false;
        a = (int)t->num;
        unit = t->s;
    } else if (t->t == T_IDENT) {
        const char *s = t->s;
        if (!plus && (s[0] == '-')) { a = -1; unit = s + 1; }
        else { a = 1; unit = s; }
        if (plus && s[0] == '-') return false;
    } else return false;
    P->i++;
    /* unit começa com n: "n", "n-", "n-123" */
    if (!(unit[0] == 'n' || unit[0] == 'N')) return false;
    const char *rest = unit + 1;
    if (!*rest) {
        /* a n, depois opcionalmente: ws* ['+'|'-'] ws* <inteiro sem sinal>  ou  ws* <inteiro com sinal> */
        int save = P->i;
        skip_ws(P);
        tok_t *u = pk(P);
        if (is_delim(u, '+') || is_delim(u, '-')) {
            bsign = is_delim(u, '-') ? -1 : 1;
            P->i++;
            skip_ws(P);
            tok_t *w = pk(P);
            if (w->t != T_NUM || !w->isint || w->sign) return false;
            P->i++;
            b = bsign * (int)w->num;
        } else if (u->t == T_NUM && u->isint && u->sign) { P->i++; b = (int)u->num; }
        else P->i = save;
    } else if (rest[0] == '-' && !rest[1]) {
        need_b = true;
    } else if (rest[0] == '-') {
        /* n-<dígitos> */
        int v = 0;
        for (const char *q = rest + 1; *q; q++) { if (*q < '0' || *q > '9') return false; v = v * 10 + (*q - '0'); }
        b = -v;
    } else return false;
    if (need_b) {
        skip_ws(P);
        tok_t *w = pk(P);
        if (w->t != T_NUM || !w->isint || w->sign) return false;
        P->i++;
        b = -(int)w->num;
    }
    *A = a;
    *B = b;
    return true;
}

/* nomes de pseudo-classes sem argumento */
static const struct { const char *n; u8 pc; } pclass[] = {
    {"first-child", P_FIRST_CHILD}, {"last-child", P_LAST_CHILD}, {"only-child", P_ONLY_CHILD},
    {"first-of-type", P_FIRST_OF_TYPE}, {"last-of-type", P_LAST_OF_TYPE}, {"only-of-type", P_ONLY_OF_TYPE},
    {"root", P_ROOT}, {"scope", P_SCOPE}, {"empty", P_EMPTY}, {"link", P_LINK}, {"any-link", P_LINK},
    {"visited", P_NEVER}, {"local-link", P_NEVER}, {"checked", P_CHECKED}, {"disabled", P_DISABLED},
    {"enabled", P_ENABLED}, {"required", P_REQUIRED}, {"optional", P_OPTIONAL}, {"read-only", P_READ_ONLY},
    {"read-write", P_READ_WRITE}, {"placeholder-shown", P_PLACEHOLDER_SHOWN}, {"default", P_DEFAULT},
    {"indeterminate", P_INDETERMINATE}, {"focus", P_FOCUS}, {"focus-visible", P_FOCUS},
    {"focus-within", P_FOCUS_WITHIN}, {"defined", P_DEFINED}, {"popover-open", P_POPOVER_OPEN}, {"open", P_OPEN},
    {"target", P_TARGET}, {"target-within", P_NEVER}, {"host", P_HOST}, {"modal", P_MODAL},
    {"heading", P_HEADING}, {"hover", P_NEVER}, {"active", P_NEVER}, {"fullscreen", P_NEVER}, {"picture-in-picture", P_NEVER},
    {"valid", P_VALID}, {"invalid", P_INVALID}, {"user-valid", P_NEVER}, {"user-invalid", P_NEVER},
    {"in-range", P_NEVER}, {"out-of-range", P_NEVER}, {"autofill", P_NEVER}, {"-webkit-autofill", P_NEVER},
    {"playing", P_NEVER}, {"paused", P_NEVER}, {"seeking", P_NEVER}, {"buffering", P_NEVER}, {"stalled", P_NEVER},
    {"muted", P_NEVER}, {"volume-locked", P_NEVER}, {"current", P_NEVER}, {"past", P_NEVER}, {"future", P_NEVER},
    {"blank", P_NEVER}, {"closed", P_NEVER},
};
/* pseudo-elementos (::x); os quatro do CSS 2 também com um ':' só */
static const char *pelems[] = {
    "before", "after", "first-line", "first-letter", "marker", "placeholder", "selection", "backdrop",
    "file-selector-button", "grammar-error", "spelling-error", "target-text", "cue", "cue-region", "details-content",
    "view-transition", "checkmark", "picker-icon", "column", "scroll-marker", "scroll-marker-group", NULL
};

static bool parse_pseudo(parser_t *P, svec_t *sv, bool *pelem) {
    /* P->i aponta para o ':' */
    P->i++;
    bool el = false;
    if (pk(P)->t == T_COLON) { el = true; P->i++; }
    tok_t *t = pk(P);
    if (t->t != T_IDENT && t->t != T_FUNC) return false;
    const char *nm = t->s;
    bool fn = t->t == T_FUNC;
    P->i++;
    if (!el && !fn && (ascii_ieq(nm, "before") || ascii_ieq(nm, "after") || ascii_ieq(nm, "first-line") || ascii_ieq(nm, "first-letter")))
        el = true;
    if (el) {
        if (P->in_sub) return false;
        bool ok = false;
        if (!fn) {
            for (int i = 0; pelems[i]; i++) if (ascii_ieq(nm, pelems[i])) ok = true;
            if (!strncmp(nm, "-webkit-", 8) || !strncmp(nm, "-moz-", 5)) ok = true;
        } else {
            /* ::slotted(composto), ::part(idents), ::highlight(ident), ::view-transition-*(...) */
            int depth = 1;
            if (ascii_ieq(nm, "slotted") || ascii_ieq(nm, "part") || ascii_ieq(nm, "highlight") || ascii_ieq(nm, "cue") ||
                ascii_ieq(nm, "picker") || !strncmp(nm, "view-transition", 15) || ascii_ieq(nm, "scroll-button")) ok = true;
            while (depth && pk(P)->t != T_EOF) {
                int tt = pk(P)->t;
                if (tt == T_LPAR || tt == T_FUNC) depth++;
                else if (tt == T_RPAR) depth--;
                P->i++;
            }
        }
        if (!ok) return false;
        simple_t *s = sv_add(P, sv);
        if (!s) return false;
        s->kind = K_PELEM;
        *pelem = true;
        return true;
    }
    simple_t *s = sv_add(P, sv);
    if (!s) return false;
    s->kind = K_PSEUDO;
    if (!fn) {
        for (u32 i = 0; i < ARRAY_LEN(pclass); i++) if (ascii_ieq(nm, pclass[i].n)) { s->pc = pclass[i].pc; return true; }
        return false;
    }
    /* funções */
    if (ascii_ieq(nm, "is") || ascii_ieq(nm, "where") || ascii_ieq(nm, "matches") || ascii_ieq(nm, "-webkit-any")) {
        bool os = P->in_sub;
        P->in_sub = true;
        s->pc = P_IS;
        s->a = ascii_ieq(nm, "where");   /* :where: especificidade zero */
        s->sub = parse_list(P, T_RPAR, false, true);
        P->in_sub = os;
        if (!s->sub) return false;
        return closes(P, T_RPAR);
    }
    if (ascii_ieq(nm, "not")) {
        bool os = P->in_sub;
        P->in_sub = true;
        s->pc = P_NOT;
        s->sub = parse_list(P, T_RPAR, false, false);
        P->in_sub = os;
        if (!s->sub) return false;
        return closes(P, T_RPAR);
    }
    if (ascii_ieq(nm, "has")) {
        if (P->in_has) return false;
        bool os = P->in_sub, oh = P->in_has;
        P->in_sub = P->in_has = true;
        s->pc = P_HAS;
        s->sub = parse_list(P, T_RPAR, true, false);
        P->in_sub = os;
        P->in_has = oh;
        if (!s->sub) return false;
        return closes(P, T_RPAR);
    }
    if (ascii_ieq(nm, "nth-child") || ascii_ieq(nm, "nth-last-child") || ascii_ieq(nm, "nth-of-type") || ascii_ieq(nm, "nth-last-of-type")) {
        bool child = ascii_ieq(nm, "nth-child") || ascii_ieq(nm, "nth-last-child");
        s->pc = ascii_ieq(nm, "nth-child") ? P_NTH_CHILD : ascii_ieq(nm, "nth-last-child") ? P_NTH_LAST_CHILD :
                ascii_ieq(nm, "nth-of-type") ? P_NTH_OF_TYPE : P_NTH_LAST_OF_TYPE;
        if (!parse_anb(P, &s->a, &s->b)) return false;
        skip_ws(P);
        if (child && pk(P)->t == T_IDENT && ascii_ieq(pk(P)->s, "of")) {
            P->i++;
            bool os = P->in_sub;
            P->in_sub = true;
            s->sub = parse_list(P, T_RPAR, false, false);
            P->in_sub = os;
            if (!s->sub) return false;
        }
        skip_ws(P);
        return closes(P, T_RPAR);
    }
    if (ascii_ieq(nm, "lang")) {
        /* :lang(idents ou cadeias, separados por vírgula): guarda a lista como "a,b,c" */
        sbuf8_t b = { .a = P->a };
        int n = 0;
        for (;;) {
            skip_ws(P);
            tok_t *u = pk(P);
            if (u->t != T_IDENT && u->t != T_STR) return false;
            if (n++) sb8_put(&b, ',');
            for (const char *q = u->s; *q; q++) sb8_put(&b, (u8)*q);
            P->i++;
            skip_ws(P);
            if (pk(P)->t == T_COMMA) { P->i++; continue; }
            break;
        }
        if (!closes(P, T_RPAR)) return false;
        s->pc = P_LANG;
        s->name = sb8_str(&b);
        return true;
    }
    if (ascii_ieq(nm, "heading")) {
        /* :heading(inteiros): os níveis aceitos viram bits em a (Selectors 5, 14.1) */
        s->pc = P_HEADING;
        s->a = 1;   /* bit 0: tem lista (mesmo que nenhum nível exista, como :heading(7)) */
        for (;;) {
            skip_ws(P);
            tok_t *u = pk(P);
            if (u->t != T_NUM || !u->isint || u->sign) return false;
            if (u->num >= 1 && u->num <= 6) s->a |= 1 << (int)u->num;
            P->i++;
            skip_ws(P);
            if (pk(P)->t == T_COMMA) { P->i++; continue; }
            break;
        }
        return closes(P, T_RPAR);
    }
    if (ascii_ieq(nm, "dir")) {
        skip_ws(P);
        tok_t *u = pk(P);
        if (u->t != T_IDENT) return false;
        P->i++;
        skip_ws(P);
        if (!closes(P, T_RPAR)) return false;
        s->pc = P_DIR;
        s->name = lower_dup(P->a, u->s);
        return true;
    }
    if (ascii_ieq(nm, "host") || ascii_ieq(nm, "host-context") || ascii_ieq(nm, "state") || ascii_ieq(nm, "active-view-transition-type")) {
        /* fora da sombra não casam; o argumento só precisa estar balanceado */
        int depth = 1;
        while (depth && pk(P)->t != T_EOF) {
            int tt = pk(P)->t;
            if (tt == T_LPAR || tt == T_FUNC) depth++;
            else if (tt == T_RPAR) depth--;
            P->i++;
        }
        s->pc = P_NEVER;
        return true;
    }
    return false;
}

/* [ ws* wq-name ws* (matcher ws* (ident|string) ws* modificador? ws*)? ] */
static bool parse_attr(parser_t *P, svec_t *sv) {
    P->i++;   /* [ */
    skip_ws(P);
    simple_t *s = sv_add(P, sv);
    if (!s) return false;
    s->kind = K_ATTR;
    tok_t *t = pk(P);
    /* namespace: *|x, |x, ns|x (ns sem @namespace é inválido) */
    if (is_delim(t, '*') && is_delim(pk2(P, 1), '|') && pk2(P, 2)->t == T_IDENT) { s->nsk = 1; P->i += 2; t = pk(P); }
    else if (is_delim(t, '|') && pk2(P, 1)->t == T_IDENT) { s->nsk = 2; P->i++; t = pk(P); }
    else if (t->t == T_IDENT && is_delim(pk2(P, 1), '|') && pk2(P, 2)->t == T_IDENT) return false;
    if (t->t != T_IDENT) return false;
    s->name = t->s;
    s->lname = lower_dup(P->a, t->s);
    P->i++;
    skip_ws(P);
    t = pk(P);
    if (t->t == T_RBR || t->t == T_EOF) { if (t->t == T_RBR) P->i++; s->op = A_EXISTS; return true; }
    if (is_delim(t, '=')) { s->op = A_EQ; P->i++; }
    else if (t->t == T_DELIM && is_delim(pk2(P, 1), '=') &&
             (t->c == '~' || t->c == '|' || t->c == '^' || t->c == '$' || t->c == '*')) {
        s->op = t->c == '~' ? A_WORD : t->c == '|' ? A_DASH : t->c == '^' ? A_PREFIX : t->c == '$' ? A_SUFFIX : A_SUBSTR;
        P->i += 2;
    } else return false;
    skip_ws(P);
    t = pk(P);
    if (t->t != T_IDENT && t->t != T_STR) return false;
    s->val = t->s;
    P->i++;
    skip_ws(P);
    t = pk(P);
    if (t->t == T_IDENT) {
        if (ascii_ieq(t->s, "i")) s->ci = 1;
        else if (ascii_ieq(t->s, "s")) s->ci = 2;
        else return false;
        P->i++;
        skip_ws(P);
    }
    return closes(P, T_RBR);
}

/* composto: [tipo] subclasses* [pseudo-elemento pseudo-classes*]* ; termina sem consumir espaço */
static bool parse_compound(parser_t *P, cpd_t *c, bool *pelem) {
    svec_t sv = {0};
    tok_t *t = pk(P);
    /* tipo ou universal, com namespace */
    int nsk = 0;
    bool have_ns = false;
    if ((t->t == T_IDENT || is_delim(t, '*')) && is_delim(pk2(P, 1), '|') && (pk2(P, 2)->t == T_IDENT || is_delim(pk2(P, 2), '*'))) {
        if (t->t == T_IDENT) return false;   /* prefixo sem @namespace: "Undeclared namespace" */
        nsk = 1;
        have_ns = true;
        P->i += 2;
        t = pk(P);
    } else if (is_delim(t, '|') && (pk2(P, 1)->t == T_IDENT || is_delim(pk2(P, 1), '*'))) {
        nsk = 2;
        have_ns = true;
        P->i++;
        t = pk(P);
    }
    if (t->t == T_IDENT) {
        simple_t *s = sv_add(P, &sv);
        if (!s) return false;
        s->kind = K_TYPE;
        s->nsk = (u8)nsk;
        s->name = t->s;
        s->lname = lower_dup(P->a, t->s);
        P->i++;
    } else if (is_delim(t, '*')) {
        simple_t *s = sv_add(P, &sv);
        if (!s) return false;
        s->kind = K_UNIV;
        s->nsk = (u8)nsk;
        P->i++;
    } else if (have_ns) return false;
    bool after_pel = false;
    for (;;) {
        t = pk(P);
        if (t->t == T_HASH) {
            if (!t->idhash || after_pel) return false;
            simple_t *s = sv_add(P, &sv);
            if (!s) return false;
            s->kind = K_ID;
            s->name = t->s;
            P->i++;
        } else if (is_delim(t, '.')) {
            if (pk2(P, 1)->t != T_IDENT || after_pel) return false;
            simple_t *s = sv_add(P, &sv);
            if (!s) return false;
            s->kind = K_CLASS;
            s->name = pk2(P, 1)->s;
            P->i += 2;
        } else if (t->t == T_LBR) {
            if (after_pel || !parse_attr(P, &sv)) return false;
        } else if (t->t == T_COLON) {
            bool pe = false;
            int before = sv.n;
            if (!parse_pseudo(P, &sv, &pe)) return false;
            if (pe) after_pel = true;
            else if (after_pel) {
                /* depois de um pseudo-elemento só valem as pseudo-classes de ação do usuário */
                simple_t *s = &sv.v[before];
                if (s->kind != K_PSEUDO || (s->pc != P_NEVER && s->pc != P_FOCUS && s->pc != P_FOCUS_WITHIN)) return false;
            }
        } else break;
    }
    if (!sv.n) return false;
    c->v = sv.v;
    c->n = sv.n;
    if (after_pel) *pelem = true;
    return true;
}

/* complexo: composto (combinador composto)* ; relative: pode começar com combinador (:has) */
static sel_cx *parse_complex(parser_t *P, bool relative, int endtok) {
    sel_cx *x = arena_alloc(P->a, sizeof(sel_cx));
    if (!x) { P->oom = true; return NULL; }
    int cap = 4;
    x->v = arena_alloc(P->a, sizeof(cpd_t) * (usize)cap);
    if (!x->v) { P->oom = true; return NULL; }
    skip_ws(P);
    char comb = 0;
    if (relative) {
        tok_t *t = pk(P);
        if (is_delim(t, '>') || is_delim(t, '+') || is_delim(t, '~')) { x->rel = (char)t->c; P->i++; skip_ws(P); }
        else x->rel = ' ';
    }
    for (;;) {
        if (x->n == cap) {
            cpd_t *nv = arena_alloc(P->a, sizeof(cpd_t) * (usize)cap * 2);
            if (!nv) { P->oom = true; return NULL; }
            memcpy(nv, x->v, sizeof(cpd_t) * (usize)cap);
            x->v = nv;
            cap *= 2;
        }
        cpd_t *c = &x->v[x->n];
        memset(c, 0, sizeof *c);
        bool pe = false;
        if (x->pelem) return NULL;   /* nada vem depois do composto com pseudo-elemento */
        if (!parse_compound(P, c, &pe)) return NULL;
        c->comb = comb;
        x->n++;
        if (pe) x->pelem = true;
        /* combinador */
        bool ws = pk(P)->t == T_WS;
        skip_ws(P);
        tok_t *t = pk(P);
        if (t->t == T_EOF || t->t == T_COMMA || t->t == endtok) break;
        if (is_delim(t, '>') || is_delim(t, '+') || is_delim(t, '~')) {
            comb = (char)t->c;
            P->i++;
            skip_ws(P);
            t = pk(P);
            if (is_delim(t, '>') || is_delim(t, '+') || is_delim(t, '~') || t->t == T_EOF || t->t == T_COMMA || t->t == endtok) return NULL;
        } else if (ws) comb = ' ';
        else return NULL;
    }
    return x;
}

/* lista separada por vírgula até endtok (T_EOF no nível de cima, T_RPAR nas funções). forgiving: itens inválidos
   somem (Selectors 4, 3.6, para :is/:where) */
static sel_list *parse_list(parser_t *P, int endtok, bool relative, bool forgiving) {
    if (++P->depth > 32) return NULL;
    sel_list *l = arena_alloc(P->a, sizeof(sel_list));
    if (!l) { P->oom = true; return NULL; }
    l->forgiving = forgiving;
    int cap = 4;
    l->v = arena_alloc(P->a, sizeof(sel_cx *) * (usize)cap);
    if (!l->v) { P->oom = true; return NULL; }
    for (;;) {
        int start = P->i;
        sel_cx *x = parse_complex(P, relative, endtok);
        skip_ws(P);
        int tt = pk(P)->t;
        if (x && (tt == T_COMMA || tt == endtok || tt == T_EOF)) {
            if (l->n == cap) {
                sel_cx **nv = arena_alloc(P->a, sizeof(sel_cx *) * (usize)cap * 2);
                if (!nv) { P->oom = true; return NULL; }
                memcpy(nv, l->v, sizeof(sel_cx *) * (usize)cap);
                l->v = nv;
                cap *= 2;
            }
            l->v[l->n++] = x;
        } else {
            if (!forgiving || P->oom) return NULL;
            /* pula até a próxima vírgula de nível zero ou o fim desta lista */
            P->i = start;
            int depth = 0;
            for (;;) {
                int k = pk(P)->t;
                if (k == T_EOF) break;
                if (depth == 0 && (k == T_COMMA || k == endtok)) break;
                if (k == T_LPAR || k == T_FUNC || k == T_LBR) depth++;
                else if (k == T_RPAR || k == T_RBR) { if (depth == 0) break; depth--; }
                P->i++;
            }
        }
        tt = pk(P)->t;
        if (tt == T_COMMA) { P->i++; continue; }
        break;
    }
    P->depth--;
    if (!l->n && !forgiving) return NULL;
    return l;
}

sel_list *sel_parse(const char *src, int len) {
    arena_t *a = kcalloc(1, sizeof(arena_t));
    if (!a) return NULL;
    lexer_t L = { .a = a, .p = (const u8 *)src, .e = (const u8 *)src + (len < 0 ? (int)strlen(src) : len) };
    lex_all(&L);
    if (L.oom || !L.n) { arena_free(a); kfree(a); return NULL; }
    parser_t P = { .a = a, .t = L.v, .n = L.n };
    sel_list *l = parse_list(&P, T_EOF, false, false);
    if (l) { skip_ws(&P); if (pk(&P)->t != T_EOF) l = NULL; }
    if (!l || P.oom) { arena_free(a); kfree(a); return NULL; }
    l->a = a;
    return l;
}

/* especificidade (Selectors 4, 17) na escala da cascata do css.c: id 10000, classe/atributo/pseudo-classe 100,
   tipo/pseudo-elemento 1. :is/:not/:has valem o maior argumento, :where zero, :nth-child(... of S) uma classe + S */
static int spec_list(const sel_list *l);
static int spec_cx(const sel_cx *x) {
    int sp = 0;
    for (int i = 0; i < x->n; i++)
        for (int j = 0; j < x->v[i].n; j++) {
            const simple_t *s = &x->v[i].v[j];
            switch (s->kind) {
            case K_ID: sp += 10000; break;
            case K_CLASS: case K_ATTR: sp += 100; break;
            case K_TYPE: case K_PELEM: sp += 1; break;
            case K_PSEUDO:
                if (s->pc == P_IS) sp += s->a ? 0 : spec_list(s->sub);
                else if (s->pc == P_NOT || s->pc == P_HAS) sp += spec_list(s->sub);
                else sp += 100 + (s->sub ? spec_list(s->sub) : 0);
                break;
            default: break;
            }
        }
    return sp;
}
static int spec_list(const sel_list *l) {
    int m = 0;
    for (int i = 0; l && i < l->n; i++) { int v = spec_cx(l->v[i]); if (v > m) m = v; }
    return m;
}

void sel_info(const sel_list *l, int *spec, const char **id, const char **cls, bool *pelem) {
    *spec = spec_list(l);
    *id = *cls = NULL;
    *pelem = false;
    for (int i = 0; l && i < l->n; i++) if (l->v[i]->pelem) *pelem = true;
    if (!l || l->n != 1 || !l->v[0]->n) return;
    const cpd_t *c = &l->v[0]->v[l->v[0]->n - 1];   /* o composto mais à direita: a chave do índice da cascata */
    for (int j = 0; j < c->n; j++) {
        if (c->v[j].kind == K_ID && !*id) *id = c->v[j].name;
        if (c->v[j].kind == K_CLASS && !*cls) *cls = c->v[j].name;
    }
}

void sel_free(sel_list *l) {
    if (!l) return;
    arena_t *a = l->a;
    arena_free(a);
    kfree(a);
}

/* ============================================================ casamento */
static bool is_frag_node(node_t *n) { return n && n->type == N_ELEM && n->tag == T_UNKNOWN && n->name && !strcmp(n->name, "#fragment"); }
static bool is_el(node_t *n) { return n && n->type == N_ELEM && !is_frag_node(n); }
static node_t *el_parent(node_t *n) { node_t *p = n->parent; return is_el(p) ? p : NULL; }
static node_t *prev_el(node_t *n) { for (n = n->prev; n; n = n->prev) if (n->type == N_ELEM) return n; return NULL; }
static node_t *next_el(node_t *n) { for (n = n->next; n; n = n->next) if (n->type == N_ELEM) return n; return NULL; }

/* elemento HTML num documento HTML: tipo e nomes de atributo sem caixa */
static bool html_el(node_t *n) { return n->ns == 0 && !(n->odoc && n->odoc->xml); }

static const char *el_nsuri(node_t *n) {
    if (n->ns == 0) return "http://www.w3.org/1999/xhtml";
    if (n->ns == 1) return n->nsuri && *n->nsuri ? n->nsuri : "http://www.w3.org/2000/svg";
    return n->nsuri ? n->nsuri : "";
}

static bool ws_ascii(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }

static bool streq_ci(const char *a, const char *b, bool ci) { return ci ? ascii_ieq(a, b) : !strcmp(a, b); }

static bool has_class_v(node_t *n, const char *c, bool ci) {
    const char *v = node_attr(n, "class");
    if (!v) return false;
    int l = (int)strlen(c);
    while (*v) {
        while (*v && ws_ascii(*v)) v++;
        const char *st = v;
        while (*v && !ws_ascii(*v)) v++;
        if (v - st == l && l) {
            bool eq = true;
            for (int i = 0; i < l && eq; i++) {
                char x = st[i], y = c[i];
                if (ci) { if (x >= 'A' && x <= 'Z') x = (char)(x + 32); if (y >= 'A' && y <= 'Z') y = (char)(y + 32); }
                eq = x == y;
            }
            if (eq) return true;
        }
    }
    return false;
}

/* HTML 4.16.2: atributos cujos valores casam sem caixa nos elementos HTML */
static const char *ci_attrs[] = {
    "accept", "accept-charset", "align", "alink", "axis", "bgcolor", "charset", "checked", "clear", "codetype", "color",
    "compact", "declare", "defer", "dir", "direction", "disabled", "enctype", "face", "frame", "hreflang", "http-equiv",
    "lang", "language", "link", "media", "method", "multiple", "nohref", "noresize", "noshade", "nowrap", "readonly",
    "rel", "rev", "rules", "scope", "scrolling", "selected", "shape", "target", "text", "type", "valign", "valuetype",
    "vlink", NULL
};

static bool sub_ci(const char *h, const char *nd, bool ci) {
    int hl = (int)strlen(h), nl = (int)strlen(nd);
    for (int i = 0; i + nl <= hl; i++) {
        bool eq = true;
        for (int j = 0; j < nl && eq; j++) {
            char x = h[i + j], y = nd[j];
            if (ci) { if (x >= 'A' && x <= 'Z') x = (char)(x + 32); if (y >= 'A' && y <= 'Z') y = (char)(y + 32); }
            eq = x == y;
        }
        if (eq) return true;
    }
    return false;
}

static bool prefix_ci(const char *h, const char *p, int pl, bool ci) {
    for (int i = 0; i < pl; i++) {
        char x = h[i], y = p[i];
        if (!x) return false;
        if (ci) { if (x >= 'A' && x <= 'Z') x = (char)(x + 32); if (y >= 'A' && y <= 'Z') y = (char)(y + 32); }
        if (x != y) return false;
    }
    return true;
}

static bool attr_value_match(const simple_t *s, const char *v, bool ci) {
    const char *w = s->val ? s->val : "";
    int vl = (int)strlen(v), wl = (int)strlen(w);
    switch (s->op) {
    case A_EXISTS: return true;
    case A_EQ: return streq_ci(v, w, ci);
    case A_PREFIX: return wl && vl >= wl && prefix_ci(v, w, wl, ci);
    case A_SUFFIX: return wl && vl >= wl && prefix_ci(v + vl - wl, w, wl, ci);
    case A_SUBSTR: return wl && sub_ci(v, w, ci);
    case A_DASH: return streq_ci(v, w, ci) || (vl > wl && prefix_ci(v, w, wl, ci) && v[wl] == '-');
    case A_WORD: {
        if (!wl) return false;
        for (const char *q = w; *q; q++) if (ws_ascii(*q)) return false;
        const char *q = v;
        while (*q) {
            while (*q && ws_ascii(*q)) q++;
            const char *st = q;
            while (*q && !ws_ascii(*q)) q++;
            if (q - st == wl && prefix_ci(st, w, wl, ci)) return true;
        }
        return false;
    }
    }
    return false;
}

static bool attr_match(const simple_t *s, node_t *n) {
    bool hel = html_el(n);
    const char *want = hel ? s->lname : s->name;
    for (int i = 0; i < n->nattrs; i++) {
        const attr_t *at = &n->attrs[i];
        /* [x] e [|x]: só atributos sem namespace (sem @namespace não há padrão); [*|x]: qualquer namespace.
           Compara o localName; em elemento HTML de documento HTML, sem caixa */
        if (s->nsk != 1 && at->ns) continue;
        const char *local = at->pfx ? at->name + strlen(at->pfx) + 1 : at->name;
        if (hel ? !ascii_ieq(local, want) : strcmp(local, want)) continue;
        bool ci = s->ci == 1;
        if (!s->ci && hel) for (int k = 0; ci_attrs[k]; k++) if (!strcmp(s->lname, ci_attrs[k])) { ci = true; break; }
        if (attr_value_match(s, n->attrs[i].value ? n->attrs[i].value : "", ci)) return true;
    }
    return false;
}

static bool same_type(node_t *a, node_t *b) {
    return a->type == N_ELEM && a->ns == b->ns && a->name && b->name && !strcmp(a->name, b->name) &&
           !strcmp(el_nsuri(a), el_nsuri(b));
}

static bool match_list(const sel_list *l, node_t *n, const sel_ctx *c);

static bool nth_ok(int a, int b, int idx) {
    int k = idx - b;
    if (a == 0) return k == 0;
    if (k % a) return false;
    return k / a >= 0;
}

/* HTML 4.10.18.5: "actually disabled" e o fieldset desativado (fora do primeiro <legend> dele) */
static bool in_disabled_fieldset(node_t *n) {
    node_t *child = n;
    for (node_t *f = n->parent; f; child = f, f = f->parent) {
        if (f->type != N_ELEM || f->ns) continue;
        if (f->tag == T_FIELDSET && node_attr(f, "disabled")) {
            node_t *lg = NULL;
            for (node_t *k = f->first; k; k = k->next) if (k->type == N_ELEM && k->tag == T_LEGEND) { lg = k; break; }
            if (child != lg) return true;
        }
    }
    return false;
}

static bool form_ctrl(node_t *n) {
    return !n->ns && (n->tag == T_BUTTON || n->tag == T_INPUT || n->tag == T_SELECT || n->tag == T_TEXTAREA);
}

static bool actually_disabled(node_t *n) {
    if (n->ns) return false;
    if (form_ctrl(n)) return node_attr(n, "disabled") || in_disabled_fieldset(n);
    if (n->tag == T_OPTGROUP) return node_attr(n, "disabled") != NULL;
    if (n->tag == T_OPTION) return node_attr(n, "disabled") || (n->parent && n->parent->type == N_ELEM && n->parent->tag == T_OPTGROUP && node_attr(n->parent, "disabled"));
    if (n->tag == T_FIELDSET) return node_attr(n, "disabled") || in_disabled_fieldset(n);
    return false;
}

static bool can_be_disabled(node_t *n) {
    return !n->ns && (form_ctrl(n) || n->tag == T_OPTGROUP || n->tag == T_OPTION || n->tag == T_FIELDSET);
}

static const char *input_type(node_t *n) { const char *t = node_attr(n, "type"); return t ? t : "text"; }

static bool input_is(node_t *n, const char *ty) { return !n->ns && n->tag == T_INPUT && ascii_ieq(input_type(n), ty); }

static bool checkedness(node_t *n) {
    if (input_is(n, "checkbox") || input_is(n, "radio")) return n->ctrl ? n->ctrl->checked : node_attr(n, "checked") != NULL;
    if (!n->ns && n->tag == T_OPTION) {
        node_t *s = n->parent;
        if (s && s->type == N_ELEM && s->tag == T_OPTGROUP) s = s->parent;
        if (s && s->type == N_ELEM && s->tag == T_SELECT && s->ctrl && s->ctrl->nopts) {
            int i = 0;
            for (node_t *o = s->first; o; o = o->next) {
                node_t *opts[1] = { o };
                if (o->type == N_ELEM && o->tag == T_OPTGROUP) {
                    for (node_t *q = o->first; q; q = q->next) if (q->type == N_ELEM && q->tag == T_OPTION) { if (q == n) return i == s->ctrl->sel; i++; }
                    continue;
                }
                if (opts[0]->type == N_ELEM && opts[0]->tag == T_OPTION) { if (opts[0] == n) return i == s->ctrl->sel; i++; }
            }
        }
        return node_attr(n, "selected") != NULL;
    }
    return false;
}

/* tipos de <input> em que readonly e required valem (HTML 4.10.5.1) */
static bool input_text_like(node_t *n) {
    static const char *t[] = { "text", "search", "url", "tel", "email", "password", "date", "month", "week", "time",
                               "datetime-local", "number", NULL };
    const char *ty = input_type(n);
    for (int i = 0; t[i]; i++) if (ascii_ieq(ty, t[i])) return true;
    /* tipo desconhecido é text */
    static const char *known[] = { "hidden", "checkbox", "radio", "file", "submit", "image", "reset", "button", "range", "color", NULL };
    for (int i = 0; known[i]; i++) if (ascii_ieq(ty, known[i])) return false;
    return true;
}

static bool read_write(node_t *n) {
    if (n->ns) return false;
    if (n->tag == T_INPUT) return input_text_like(n) && !node_attr(n, "readonly") && !actually_disabled(n);
    if (n->tag == T_TEXTAREA) return !node_attr(n, "readonly") && !actually_disabled(n);
    for (node_t *q = n; q; q = q->parent) {   /* contenteditable herdado */
        if (q->type != N_ELEM) break;
        const char *ce = node_attr(q, "contenteditable");
        if (ce) return ascii_ieq(ce, "") || ascii_ieq(ce, "true") || ascii_ieq(ce, "plaintext-only");
    }
    return false;
}

static bool lang_match(node_t *n, const char *list) {
    const char *l = NULL;
    for (node_t *q = n; q && !l; q = q->parent) {
        if (q->type != N_ELEM) continue;
        l = node_attr(q, "xml:lang");
        if (!l) l = node_attr(q, "lang");
    }
    if (!l) return false;
    const char *p = list;
    while (*p) {
        const char *e = p;
        while (*e && *e != ',') e++;
        int rl = (int)(e - p);
        bool ok;
        if (rl == 1 && *p == '*') ok = *l != 0;
        else if (rl == 0) ok = *l == 0;
        else {
            /* "extended filtering" simples: prefixo por subtags; "*-" no começo casa qualquer primeira subtag */
            const char *r = p, *re = e;
            ok = false;
            if (rl >= 2 && r[0] == '*' && r[1] == '-') {
                const char *dash = strchr(l, '-');
                if (dash) { r += 2; ok = (int)strlen(dash + 1) >= (int)(re - r) && prefix_ci(dash + 1, r, (int)(re - r), true) &&
                                          (dash[1 + (re - r)] == 0 || dash[1 + (re - r)] == '-'); }
            } else ok = (int)strlen(l) >= rl && prefix_ci(l, r, rl, true) && (l[rl] == 0 || l[rl] == '-');
        }
        if (ok) return true;
        p = *e ? e + 1 : e;
    }
    return false;
}

static const char *ctrl_value(node_t *n);
/* classe bidi forte de um ponto de código: 1 R/AL, -1 L, 0 fraco/neutro (aproximação dos blocos do Unicode) */
static int bidi_strong(u32 c) {
    if ((c >= 0x0590 && c <= 0x08FF) || (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFF) ||
        (c >= 0x10800 && c <= 0x10FFF) || (c >= 0x1E800 && c <= 0x1EFFF)) return 1;
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return -1;
    if (c < 0xC0 || c == 0xD7 || c == 0xF7) return 0;
    if ((c >= 0x2000 && c <= 0x2BFF) || (c >= 0x3000 && c <= 0x303F) || (c >= 0xFE00 && c <= 0xFE6F) ||
        (c >= 0xFF00 && c <= 0xFF20) || (c >= 0x0300 && c <= 0x036F) || (c >= 0x1F000 && c <= 0x1FAFF)) return 0;
    return -1;
}
/* a primeira letra forte de um texto UTF-8: 1 rtl, -1 ltr, 0 nenhuma */
static int text_dir(const char *t) {
    const u8 *p = (const u8 *)t;
    while (p && *p) {
        u32 c = *p++;
        if (c >= 0xC0) {
            int k = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
            c &= 0x3F >> k;
            while (k-- && (*p & 0xC0) == 0x80) c = (c << 6) | (*p++ & 0x3F);
        }
        int d = bidi_strong(c);
        if (d) return d;
    }
    return 0;
}
/* direcionalidade automática (HTML 3.2.6.4): o primeiro caractere forte dos textos descendentes, pulando bdi,
   script, style, textarea e os elementos com dir próprio */
static int auto_dir(node_t *n) {
    if (!n->ns && n->tag == T_TEXTAREA) return text_dir(ctrl_value(n));
    if (!n->ns && n->tag == T_INPUT) {
        /* só os tipos cujo valor é texto usam o valor; os outros (date, number, radio...) ficam ltr */
        static const char *const vt[] = { "text", "search", "tel", "url", "email", "password", "submit", "reset", "button", "hidden" };
        const char *t = node_attr(n, "type");
        bool txt = !t || !*t;
        for (u32 i = 0; !txt && i < ARRAY_LEN(vt); i++) txt = ascii_ieq(t, vt[i]);
        if (!txt) { bool known = false; static const char *const ot[] = { "date", "time", "number", "range", "color", "checkbox",
            "radio", "image", "file", "month", "week", "datetime-local" };
            for (u32 i = 0; i < ARRAY_LEN(ot); i++) known |= ascii_ieq(t, ot[i]);
            txt = !known;   /* tipo inválido vale text */ }
        return txt ? text_dir(ctrl_value(n)) : -1;
    }
    for (node_t *q = n->first; q;) {
        bool skip = false;
        if (q->type == N_TEXT) { int d = text_dir(q->text); if (d) return d; }
        else if (q->type == N_ELEM)
            skip = (!q->ns && (q->tag == T_SCRIPT || q->tag == T_STYLE || q->tag == T_TEXTAREA || !strcmp(q->name, "bdi"))) ||
                   node_attr(q, "dir");
        if (q->type == N_ELEM && !skip && q->first) { q = q->first; continue; }
        while (q && q != n && !q->next) q = q->parent;
        if (!q || q == n) break;
        q = q->next;
    }
    return 0;
}
static bool is_rtl(node_t *n) {
    for (node_t *a = n; a; a = a->parent) {
        if (a->type != N_ELEM) return false;
        const char *d = node_attr(a, "dir");
        if (d && ascii_ieq(d, "rtl")) return true;
        if (d && ascii_ieq(d, "ltr")) return false;
        bool bdi = !a->ns && a->name && !strcmp(a->name, "bdi");
        if ((d && ascii_ieq(d, "auto")) || (!d && bdi) || (d && bdi && !ascii_ieq(d, "ltr") && !ascii_ieq(d, "rtl")))
            return auto_dir(a) > 0;
        if (!d && !a->ns && a->tag == T_INPUT) { const char *t = node_attr(a, "type"); if (t && ascii_ieq(t, "tel")) return false; }
    }
    return false;
}

static bool match_cx(const sel_cx *x, int i, node_t *n, const sel_ctx *c, node_t *anchor);

static const char *ctrl_value(node_t *n) {
    if (n->tag == T_TEXTAREA) return n->ctrl && n->ctrl->buf ? n->ctrl->buf : n->first && n->first->type == N_TEXT ? "x" : "";
    const char *v = n->ctrl && n->ctrl->buf ? n->ctrl->buf : node_attr(n, "value");
    return v ? v : "";
}

/* validação de restrições (HTML 4.10.21), o essencial: required sem valor. -1: não é candidato; 0 válido; 1 inválido.
   <form> e <fieldset> são inválidos se algum controle de dentro for */
static int validity(node_t *n) {
    if (n->ns) return -1;
    if (n->tag == T_FORM || n->tag == T_FIELDSET) {
        node_t *q = n->first;
        while (q) {
            if (q->type == N_ELEM && q != n && validity(q) == 1 && q->tag != T_FORM && q->tag != T_FIELDSET) return 1;
            if (q->first && q->type == N_ELEM) { q = q->first; continue; }
            while (q && q != n && !q->next) q = q->parent;
            if (!q || q == n) break;
            q = q->next;
        }
        return 0;
    }
    bool cand = n->tag == T_INPUT || n->tag == T_SELECT || n->tag == T_TEXTAREA || n->tag == T_BUTTON;
    if (!cand) return -1;
    if (n->tag == T_INPUT && (input_is(n, "hidden") || input_is(n, "reset") || input_is(n, "button"))) return -1;
    if (n->tag == T_BUTTON) { const char *t = node_attr(n, "type"); if (t && (ascii_ieq(t, "reset") || ascii_ieq(t, "button"))) return -1; return 0; }
    if (actually_disabled(n) || (n->tag != T_SELECT && node_attr(n, "readonly"))) return -1;
    if (!node_attr(n, "required")) return 0;
    if (input_is(n, "checkbox") || input_is(n, "radio")) return checkedness(n) ? 0 : 1;
    if (n->tag == T_SELECT) {
        for (node_t *o = n->first; o; o = o->next)
            if (o->type == N_ELEM && o->tag == T_OPTION && checkedness(o)) { const char *v = node_attr(o, "value"); return (v ? *v : o->first != NULL) ? 0 : 1; }
        return 1;
    }
    return *ctrl_value(n) ? 0 : 1;
}

/* :has(rel): algum nó relativo ao âncora casa o complexo */
static bool has_rel(const sel_cx *x, node_t *anchor, const sel_ctx *c) {
    /* candidatos: descendentes (para ' ' e '>') ou irmãos seguintes e os descendentes deles (para '+' e '~') */
    if (x->rel == ' ' || x->rel == '>') {
        node_t *q = anchor->first;
        while (q) {
            if (q->type == N_ELEM && match_cx(x, x->n - 1, q, c, anchor)) return true;
            if (q->first && q->type == N_ELEM) { q = q->first; continue; }
            while (q && q != anchor && !q->next) q = q->parent;
            if (!q || q == anchor) break;
            q = q->next;
        }
        return false;
    }
    for (node_t *s = anchor->next; s; s = s->next) {
        if (s->type != N_ELEM) continue;
        if (match_cx(x, x->n - 1, s, c, anchor)) return true;
        if (x->n > 1) {
            node_t *q = s->first;
            while (q) {
                if (q->type == N_ELEM && match_cx(x, x->n - 1, q, c, anchor)) return true;
                if (q->first && q->type == N_ELEM) { q = q->first; continue; }
                while (q && q != s && !q->next) q = q->parent;
                if (!q || q == s) break;
                q = q->next;
            }
        }
        if (x->rel == '+' && x->n == 1) break;
    }
    return false;
}

static bool match_simple(const simple_t *s, node_t *n, const sel_ctx *c) {
    switch (s->kind) {
    case K_TYPE: {
        if (s->nsk == 2 && !(n->ns == 2 && (!n->nsuri || !*n->nsuri))) return false;
        if (!n->name) return false;
        /* compara o localName: num elemento XML com prefixo o nome guardado é o qualificado */
        const char *local = n->name;
        if (!n->pfx && n->ns == 2 && !n->noprefix) { const char *cc = strchr(n->name, ':'); if (cc) local = cc + 1; }
        return html_el(n) ? !strcmp(local, s->lname) : !strcmp(local, s->name);
    }
    case K_UNIV:
        if (s->nsk == 2 && !(n->ns == 2 && (!n->nsuri || !*n->nsuri))) return false;
        return true;
    case K_ID: {
        const char *v = node_attr(n, "id");
        return v && streq_ci(v, s->name, c->quirks);
    }
    case K_CLASS: return has_class_v(n, s->name, c->quirks);
    case K_ATTR: return attr_match(s, n);
    case K_PELEM: return false;   /* pseudo-elementos não são elementos: o querySelector não os acha */
    case K_PSEUDO: break;
    }
    switch (s->pc) {
    case P_NEVER: return false;
    case P_ALWAYS: return true;
    case P_IS: return match_list(s->sub, n, c);
    case P_NOT: return !match_list(s->sub, n, c);
    case P_HAS:
        for (int i = 0; i < s->sub->n; i++) if (has_rel(s->sub->v[i], n, c)) return true;
        return false;
    case P_NTH_CHILD: case P_NTH_LAST_CHILD: case P_NTH_OF_TYPE: case P_NTH_LAST_OF_TYPE: {
        bool last = s->pc == P_NTH_LAST_CHILD || s->pc == P_NTH_LAST_OF_TYPE;
        bool oftype = s->pc == P_NTH_OF_TYPE || s->pc == P_NTH_LAST_OF_TYPE;
        if (s->sub && !match_list(s->sub, n, c)) return false;
        int idx = 1;
        for (node_t *q = last ? next_el(n) : prev_el(n); q; q = last ? next_el(q) : prev_el(q)) {
            if (oftype && !same_type(q, n)) continue;
            if (s->sub && !match_list(s->sub, q, c)) continue;
            idx++;
        }
        return nth_ok(s->a, s->b, idx);
    }
    case P_FIRST_CHILD: return !prev_el(n);
    case P_LAST_CHILD: return !next_el(n);
    case P_ONLY_CHILD: return !prev_el(n) && !next_el(n);
    case P_FIRST_OF_TYPE: case P_LAST_OF_TYPE: case P_ONLY_OF_TYPE: {
        if (s->pc != P_LAST_OF_TYPE) for (node_t *q = prev_el(n); q; q = prev_el(q)) if (same_type(q, n)) return false;
        if (s->pc != P_FIRST_OF_TYPE) for (node_t *q = next_el(n); q; q = next_el(q)) if (same_type(q, n)) return false;
        return true;
    }
    case P_ROOT: return n->parent && n->parent->type == N_DOC;
    case P_SCOPE: return c->scope && is_el(c->scope) ? n == c->scope : n->parent && n->parent->type == N_DOC;
    case P_EMPTY:
        for (node_t *k = n->first; k; k = k->next) if (k->type == N_ELEM || k->type == N_TEXT) return false;
        return true;
    case P_LINK: return !n->ns && (n->tag == T_A || n->tag == T_AREA) && node_attr(n, "href");
    case P_CHECKED: return checkedness(n);
    case P_DISABLED: return actually_disabled(n);
    case P_ENABLED: return can_be_disabled(n) && !actually_disabled(n);
    case P_REQUIRED: case P_OPTIONAL: {
        bool can = !n->ns && ((n->tag == T_INPUT && !input_is(n, "hidden") && !input_is(n, "range") && !input_is(n, "color") &&
                              !input_is(n, "submit") && !input_is(n, "image") && !input_is(n, "reset") && !input_is(n, "button")) ||
                              n->tag == T_SELECT || n->tag == T_TEXTAREA);
        if (!can) return false;
        bool req = node_attr(n, "required") != NULL;
        return s->pc == P_REQUIRED ? req : !req;
    }
    case P_READ_WRITE: return read_write(n);
    case P_READ_ONLY: return !read_write(n);
    case P_PLACEHOLDER_SHOWN: {
        if (n->ns || !(n->tag == T_TEXTAREA || (n->tag == T_INPUT && input_text_like(n)))) return false;
        if (!node_attr(n, "placeholder")) return false;
        if (n->tag == T_TEXTAREA) return !n->first;
        const char *v = n->ctrl ? n->ctrl->buf : node_attr(n, "value");
        return !v || !*v;
    }
    case P_DEFAULT:
        if (input_is(n, "checkbox") || input_is(n, "radio")) return node_attr(n, "checked") != NULL;
        if (!n->ns && n->tag == T_OPTION) return node_attr(n, "selected") != NULL;
        return false;
    case P_INDETERMINATE:
        if (!n->ns && n->tag == T_UNKNOWN && n->name && !strcmp(n->name, "progress")) return !node_attr(n, "value");
        return false;
    case P_FOCUS: return n->focus == 1;
    case P_FOCUS_WITHIN: return n->focus != 0;
    case P_DEFINED: return web_node_defined(n);
    case P_POPOVER_OPEN: return n->popopen;
    case P_OPEN: return !n->ns && (n->tag == T_DETAILS || n->tag == T_DIALOG) && node_attr(n, "open");
    case P_MODAL: return false;
    case P_LANG: return lang_match(n, s->name);
    case P_HEADING: {
        if (n->ns || !n->name || (n->name[0] != 'h' && n->name[0] != 'H') || n->name[1] < '1' || n->name[1] > '6' || n->name[2]) return false;
        return !s->a || (s->a & (1 << (n->name[1] - '0')));
    }
    case P_DIR: return !strcmp(s->name, "rtl") ? is_rtl(n) : !strcmp(s->name, "ltr") ? !is_rtl(n) : false;
    case P_TARGET: return c->target && n == c->target;
    case P_VALID: case P_INVALID: {
        int v = validity(n);
        return v >= 0 && (s->pc == P_VALID ? v == 0 : v == 1);
    }
    case P_HOST: return false;
    }
    return false;
}

static bool match_cpd(const cpd_t *p, node_t *n, const sel_ctx *c) {
    if (!is_el(n)) return false;
    for (int i = 0; i < p->n; i++) if (!match_simple(&p->v[i], n, c)) return false;
    return true;
}

/* da direita para a esquerda; anchor != NULL: complexo relativo de :has (o composto 0 se liga ao âncora por x->rel) */
static bool match_cx(const sel_cx *x, int i, node_t *n, const sel_ctx *c, node_t *anchor) {
    if (!match_cpd(&x->v[i], n, c)) return false;
    if (i == 0) {
        if (!anchor) return true;
        switch (x->rel) {
        case '>': return n->parent == anchor;
        case ' ': for (node_t *q = n->parent; q; q = q->parent) if (q == anchor) return true; return false;
        case '+': return prev_el(n) == anchor;
        case '~': for (node_t *q = prev_el(n); q; q = prev_el(q)) if (q == anchor) return true; return false;
        }
        return false;
    }
    char comb = x->v[i].comb;
    if (comb == '>') { node_t *p = el_parent(n); return p && match_cx(x, i - 1, p, c, anchor); }
    if (comb == '+') { node_t *p = prev_el(n); return p && match_cx(x, i - 1, p, c, anchor); }
    if (comb == '~') { for (node_t *p = prev_el(n); p; p = prev_el(p)) if (match_cx(x, i - 1, p, c, anchor)) return true; return false; }
    for (node_t *p = el_parent(n); p; p = el_parent(p)) if (match_cx(x, i - 1, p, c, anchor)) return true;
    return false;
}

static bool match_list(const sel_list *l, node_t *n, const sel_ctx *c) {
    for (int i = 0; i < l->n; i++) if (!l->v[i]->pelem && match_cx(l->v[i], l->v[i]->n - 1, n, c, NULL)) return true;
    return false;
}

bool sel_match(const sel_list *l, node_t *n, const sel_ctx *c) {
    if (!l || !is_el(n)) return false;
    sel_ctx dflt = {0};
    return match_list(l, n, c ? c : &dflt);
}

bool sel_quirks(doc_t *d) {
    if (!d || d->xml || !d->root) return false;
    for (node_t *k = d->root->first; k; k = k->next) if (k->type == N_DOCTYPE) return false;
    return d->root->first != NULL;
}
