/*
 * mOS — expressões regulares do JavaScript para o interpretador da Distribution (userland/pkg/minijs.c).
 *
 * Sintaxe do ECMAScript que os scripts de pacote usam: literais, '.', classes [...] com faixas e negação,
 * \d \D \w \W \s \S \b \B, âncoras ^ e $, grupos com e sem captura, grupos nomeados (?<nome>...),
 * alternância, quantificadores * + ? {n} {n,} {n,m} gulosos e preguiçosos, referência para trás \1 e \k<nome>,
 * lookahead (?=...) e (?!...), escapes \n \t \r \f \v \0 \xHH \uHHHH \cX. Flags g, i, m, s, y (u é aceita).
 * Fora: lookbehind, classes Unicode (\p{...}) e o modo u de verdade: o casamento é por byte, então '.' casa
 * um byte de um caractere UTF-8 de vários bytes.
 *
 * Casamento por retrocesso com continuações. Há limite de passos e de profundidade (cerca de um nível por
 * byte casado dentro de um laço): passando dele, re_exec devolve 0 com M->over, e o minijs lança RangeError
 * em vez de travar o installer ou responder errado.
 * Incluído por minijs.c; a memória vem de uma função de alocação do chamador (a arena do interpretador).
 */
#ifndef MINIRE_C
#define MINIRE_C
#include <string.h>

enum { RE_CHAR, RE_ANY, RE_CLASS, RE_BOL, RE_EOL, RE_WORDB, RE_NWORDB, RE_GROUP, RE_ALT, RE_REP, RE_BACKREF, RE_LOOK };
#define RE_MAXGRP 32
#define RE_MAXSTEPS 4000000
#define RE_MAXDEPTH 6000                        /* recursão: ~1 nível por byte casado num laço; texto de pacote é curto */

typedef struct rn {
    int op;
    int c;                                      /* RE_CHAR: o byte; RE_BACKREF: o grupo; RE_LOOK: 1 positivo, 0 negativo */
    int grp;                                    /* RE_GROUP: número da captura (0 = sem captura) */
    int min, max, greedy;                       /* RE_REP; max -1 = sem limite */
    int neg, nr;                                /* RE_CLASS */
    unsigned char *rg;                          /* RE_CLASS: pares (lo, hi); hi 0 com lo 'd','w','s','D','W','S' = atalho */
    struct rn *body;                            /* RE_GROUP, RE_REP, RE_LOOK */
    struct rn **br; int nbr;                    /* RE_ALT */
    struct rn *next;
} rn;

typedef struct {
    rn *root;
    int ngrp;                                   /* capturas, sem contar o 0 */
    const char *names[RE_MAXGRP];               /* nome de cada grupo (ou 0) */
    int icase, multi, dotall, global, sticky;
} re_t;

typedef struct {
    const re_t *R;
    const char *s; int n;
    int cap[RE_MAXGRP][2];
    int end;
    long steps; int depth;
    int over;                                   /* passou do limite de passos ou de profundidade: o resultado é "não casou" */
} rm_t;

typedef void *(*re_alloc_fn)(void *ud, size_t n);
typedef struct { const char *p; int i, n; re_t *R; re_alloc_fn al; void *ud; const char *err; } rp_t;

static rn *rp_node(rp_t *P, int op) { rn *x = P->al(P->ud, sizeof *x); memset(x, 0, sizeof *x); x->op = op; return x; }
static int rp_peek(rp_t *P) { return P->i < P->n ? (unsigned char)P->p[P->i] : -1; }
static int re_hex(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static int re_isword(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
static int re_isspace(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }
static int re_lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

/* escape depois da barra (P->i já passou da '\\'): devolve o byte, ou -2 com *cls = letra do atalho */
static int rp_escape(rp_t *P, int *cls) {
    int c = rp_peek(P);
    *cls = 0;
    if (c < 0) { P->err = "barra no fim do padrão"; return -1; }
    P->i++;
    switch (c) {
    case 'd': case 'D': case 'w': case 'W': case 's': case 'S': *cls = c; return -2;
    case 'n': return '\n';
    case 't': return '\t';
    case 'r': return '\r';
    case 'f': return '\f';
    case 'v': return '\v';
    case '0': return 0;
    case 'c': { int l = rp_peek(P); if ((l >= 'a' && l <= 'z') || (l >= 'A' && l <= 'Z')) { P->i++; return l & 31; } return '\\'; }
    case 'x': {
        int h1 = P->i < P->n ? re_hex((unsigned char)P->p[P->i]) : -1, h2 = P->i + 1 < P->n ? re_hex((unsigned char)P->p[P->i + 1]) : -1;
        if (h1 < 0 || h2 < 0) return 'x';
        P->i += 2;
        return h1 * 16 + h2;
    }
    case 'u': {
        int v = 0;
        for (int k = 0; k < 4; k++) { int h = P->i + k < P->n ? re_hex((unsigned char)P->p[P->i + k]) : -1; if (h < 0) return 'u'; v = v * 16 + h; }
        P->i += 4;
        return v < 256 ? v : '?';               /* casamento por byte: fora do Latin-1 não casa nada útil */
    }
    default: return c;
    }
}

static rn *rp_alt(rp_t *P);
static void rp_class_add(rp_t *P, rn *x, int *cap, int lo, int hi) {
    if (x->nr + 1 > *cap) {
        unsigned char *nr = P->al(P->ud, (size_t)*cap * 4);
        memcpy(nr, x->rg, (size_t)x->nr * 2);
        x->rg = nr; *cap *= 2;
    }
    x->rg[x->nr * 2] = (unsigned char)lo; x->rg[x->nr * 2 + 1] = (unsigned char)hi; x->nr++;
}
/* [...] do JavaScript: [] não casa nada e [^] casa qualquer byte */
static rn *rp_class(rp_t *P) {
    rn *x = rp_node(P, RE_CLASS);
    int cap = 8;
    x->rg = P->al(P->ud, (size_t)cap * 2);
    if (rp_peek(P) == '^') { x->neg = 1; P->i++; }
    for (;;) {
        int c = rp_peek(P);
        if (c < 0) { P->err = "classe [ sem ]"; return 0; }
        P->i++;
        if (c == ']') break;
        int lo = c, cls = 0;
        if (c == '\\') {
            if (rp_peek(P) == 'b') { P->i++; lo = '\b'; }
            else { lo = rp_escape(P, &cls); if (P->err) return 0; }
        }
        if (cls) { rp_class_add(P, x, &cap, cls, 0); continue; }
        int hi = lo;
        if (rp_peek(P) == '-' && P->i + 1 < P->n && P->p[P->i + 1] != ']') {
            int save = P->i, c2 = 0;
            P->i++;
            int d = (unsigned char)P->p[P->i++];
            if (d == '\\') {
                if (rp_peek(P) == 'b') { P->i++; d = '\b'; }
                else { d = rp_escape(P, &c2); if (P->err) return 0; }
            }
            if (c2) P->i = save;                   /* [a-\d]: o '-' é literal e vem na volta seguinte */
            else if (d < lo) { P->err = "faixa fora de ordem na classe"; return 0; }
            else hi = d;
        }
        rp_class_add(P, x, &cap, lo, hi);
    }
    return x;
}

static int rp_int(rp_t *P, int *out) {
    int v = 0, any = 0;
    while (rp_peek(P) >= '0' && rp_peek(P) <= '9') { v = v * 10 + (P->p[P->i++] - '0'); if (v > 100000) v = 100000; any = 1; }
    *out = v;
    return any;
}

static rn *rp_atom(rp_t *P) {
    int c = rp_peek(P);
    P->i++;
    switch (c) {
    case '.': return rp_node(P, RE_ANY);
    case '^': return rp_node(P, RE_BOL);
    case '$': return rp_node(P, RE_EOL);
    case '[': return rp_class(P);
    case '(': {
        rn *g = rp_node(P, RE_GROUP);
        if (rp_peek(P) == '?') {
            P->i++;
            int k = rp_peek(P);
            if (k == ':') P->i++;
            else if (k == '=' || k == '!') { P->i++; g->op = RE_LOOK; g->c = k == '='; }
            else if (k == '<' && P->i + 1 < P->n && P->p[P->i + 1] != '=' && P->p[P->i + 1] != '!') {
                P->i++;
                int st = P->i;
                while (P->i < P->n && P->p[P->i] != '>') P->i++;
                if (P->i >= P->n || P->i == st) { P->err = "nome de grupo inválido"; return 0; }
                if (P->R->ngrp + 1 >= RE_MAXGRP) { P->err = "grupos demais"; return 0; }
                g->grp = ++P->R->ngrp;
                char *nm = P->al(P->ud, (size_t)(P->i - st + 1));
                memcpy(nm, P->p + st, (size_t)(P->i - st)); nm[P->i - st] = 0;
                P->R->names[g->grp] = nm;
                P->i++;
            } else { P->err = "grupo (? não suportado (lookbehind?)"; return 0; }
        } else {
            if (P->R->ngrp + 1 >= RE_MAXGRP) { P->err = "grupos demais"; return 0; }
            g->grp = ++P->R->ngrp;
        }
        g->body = rp_alt(P);
        if (P->err) return 0;
        if (rp_peek(P) != ')') { P->err = "( sem )"; return 0; }
        P->i++;
        return g;
    }
    case '\\': {
        int k = rp_peek(P);
        if (k == 'b' || k == 'B') { P->i++; return rp_node(P, k == 'b' ? RE_WORDB : RE_NWORDB); }
        if (k >= '1' && k <= '9') { int v; rp_int(P, &v); rn *b = rp_node(P, RE_BACKREF); b->c = v; return b; }
        if (k == 'k' && P->i + 1 < P->n && P->p[P->i + 1] == '<') {
            P->i += 2;
            int st = P->i;
            while (P->i < P->n && P->p[P->i] != '>') P->i++;
            if (P->i >= P->n) { P->err = "\\k sem >"; return 0; }
            rn *b = rp_node(P, RE_BACKREF);
            b->c = -1;
            for (int g = 1; g <= P->R->ngrp; g++)
                if (P->R->names[g] && (int)strlen(P->R->names[g]) == P->i - st && !memcmp(P->R->names[g], P->p + st, (size_t)(P->i - st))) b->c = g;
            P->i++;
            if (b->c < 0) { P->err = "\\k de grupo inexistente"; return 0; }
            return b;
        }
        int cls;
        int v = rp_escape(P, &cls);
        if (P->err) return 0;
        if (cls) { rn *x = rp_node(P, RE_CLASS); x->rg = P->al(P->ud, 2); x->rg[0] = (unsigned char)cls; x->rg[1] = 0; x->nr = 1; return x; }
        rn *x = rp_node(P, RE_CHAR); x->c = v; return x;
    }
    case '*': case '+': case '?': P->err = "quantificador sem nada antes"; return 0;
    default: { rn *x = rp_node(P, RE_CHAR); x->c = c; return x; }
    }
}

/* quantificador depois de um átomo; 0 = não há (P->i intacto) */
static int rp_quant(rp_t *P, int *mn, int *mx) {
    int c = rp_peek(P);
    if (c == '*') { P->i++; *mn = 0; *mx = -1; return 1; }
    if (c == '+') { P->i++; *mn = 1; *mx = -1; return 1; }
    if (c == '?') { P->i++; *mn = 0; *mx = 1; return 1; }
    if (c == '{') {
        int save = P->i, a, b;
        P->i++;
        if (!rp_int(P, &a)) { P->i = save; return 0; }
        if (rp_peek(P) == '}') { P->i++; *mn = *mx = a; return 1; }
        if (rp_peek(P) != ',') { P->i = save; return 0; }
        P->i++;
        if (rp_peek(P) == '}') { P->i++; *mn = a; *mx = -1; return 1; }
        if (!rp_int(P, &b) || rp_peek(P) != '}') { P->i = save; return 0; }
        P->i++;
        if (b < a) { P->err = "quantificador {n,m} com m < n"; return 0; }
        *mn = a; *mx = b;
        return 1;
    }
    return 0;
}

static rn *rp_seq(rp_t *P) {
    rn *head = 0, *tail = 0;
    while (P->i < P->n && P->p[P->i] != '|' && P->p[P->i] != ')') {
        rn *a = rp_atom(P);
        if (P->err) return 0;
        int mn, mx;
        if (rp_quant(P, &mn, &mx)) {
            if (a->op == RE_BOL || a->op == RE_EOL || a->op == RE_WORDB || a->op == RE_NWORDB) { P->err = "quantificador numa âncora"; return 0; }
            rn *r = rp_node(P, RE_REP);
            r->body = a; r->min = mn; r->max = mx; r->greedy = 1;
            if (rp_peek(P) == '?') { P->i++; r->greedy = 0; }
            a = r;
        } else if (P->err) return 0;
        if (tail) tail->next = a; else head = a;
        tail = a;
    }
    return head;
}

static rn *rp_alt(rp_t *P) {
    rn *first = rp_seq(P);
    if (P->err || rp_peek(P) != '|') return first;
    rn *alt = rp_node(P, RE_ALT);
    int cap = 4;
    alt->br = P->al(P->ud, sizeof(rn *) * (size_t)cap);
    alt->br[alt->nbr++] = first;
    while (rp_peek(P) == '|') {
        P->i++;
        rn *b = rp_seq(P);
        if (P->err) return 0;
        if (alt->nbr == cap) {
            rn **nb = P->al(P->ud, sizeof(rn *) * (size_t)cap * 2);
            memcpy(nb, alt->br, sizeof(rn *) * (size_t)alt->nbr);
            alt->br = nb; cap *= 2;
        }
        alt->br[alt->nbr++] = b;
    }
    return alt;
}

/* compila; devolve 0 com *err em erro */
static re_t *re_compile(const char *pat, const char *flags, re_alloc_fn al, void *ud, const char **err) {
    re_t *R = al(ud, sizeof *R);
    memset(R, 0, sizeof *R);
    for (const char *f = flags ? flags : ""; *f; f++) {
        switch (*f) {
        case 'i': R->icase = 1; break;
        case 'm': R->multi = 1; break;
        case 's': R->dotall = 1; break;
        case 'g': R->global = 1; break;
        case 'y': R->sticky = 1; break;
        case 'u': case 'd': break;
        default: *err = "flag de regex inválida"; return 0;
        }
    }
    rp_t P = {pat, 0, (int)strlen(pat), R, al, ud, 0};
    R->root = rp_alt(&P);
    if (!P.err && P.i < P.n) P.err = ") sem (";
    if (P.err) { *err = P.err; return 0; }
    return R;
}

/* ------------------------------------------------------------------ casamento */
typedef struct rc { int kind; rn *n; struct rc *up; int count, start; } rc;   /* 0 seguir n; 1 fim do grupo n; 2 volta da repetição; 3 fim do lookahead */
static int rm_node(rm_t *M, rn *n, int i, rc *k);
static int rm_look(rm_t *M, rn *n, int i, rc *k);
static int rm_cont(rm_t *M, int i, rc *k) {
    if (!k) { M->end = i; return 1; }
    switch (k->kind) {
    case 0: return rm_node(M, k->n, i, k->up);
    case 1: {
        int g = k->n->grp, old = M->cap[g][1];
        if (g) M->cap[g][1] = i;
        if (rm_node(M, k->n->next, i, k->up)) return 1;
        if (g) M->cap[g][1] = old;
        return 0;
    }
    case 2: {
        rn *r = k->n;
        if (i == k->start && k->count > r->min) return 0;   /* volta vazia: não repete para sempre */
        int c = k->count;
        rc nk = {2, r, k->up, c + 1, i};
        if (r->max >= 0 && c >= r->max) return rm_node(M, r->next, i, k->up);
        if (c < r->min) return rm_node(M, r->body, i, &nk);
        if (r->greedy) { if (rm_node(M, r->body, i, &nk)) return 1; return rm_node(M, r->next, i, k->up); }
        if (rm_node(M, r->next, i, k->up)) return 1;
        return rm_node(M, r->body, i, &nk);
    }
    default: M->end = i; return 1;
    }
}
static int rm_class(const re_t *R, const rn *x, int c) {
    int hit = 0;
    for (int k = 0; k < x->nr && !hit; k++) {
        int lo = x->rg[k * 2], hi = x->rg[k * 2 + 1];
        if (!hi && (lo == 'd' || lo == 'D' || lo == 'w' || lo == 'W' || lo == 's' || lo == 'S')) {
            int v = lo == 'd' || lo == 'D' ? (c >= '0' && c <= '9') : lo == 'w' || lo == 'W' ? re_isword(c) : re_isspace(c);
            if (lo == 'D' || lo == 'W' || lo == 'S') v = !v;
            hit = v;
        } else if (c >= lo && c <= hi) hit = 1;
        else if (R->icase) {
            int u = c >= 'a' && c <= 'z' ? c - 32 : c >= 'A' && c <= 'Z' ? c + 32 : c;
            if (u >= lo && u <= hi) hit = 1;
        }
    }
    return x->neg ? !hit : hit;
}
/* (?=...) e (?!...): fora do rm_node para o quadro dele ficar pequeno (a recursão vai a um quadro por byte) */
static int rm_look(rm_t *M, rn *n, int i, rc *k) {
    int save[RE_MAXGRP][2], end = M->end, r = 0;
    memcpy(save, M->cap, sizeof save);
    rc nk = {3, 0, 0, 0, 0};
    int hit = rm_node(M, n->body, i, &nk);
    M->end = end;
    if (!n->c) memcpy(M->cap, save, sizeof save);
    if (hit == n->c) r = rm_node(M, n->next, i, k);
    if (!r) memcpy(M->cap, save, sizeof save);
    return r;
}
static int rm_node(rm_t *M, rn *n, int i, rc *k) {
    if (++M->steps > RE_MAXSTEPS || M->depth > RE_MAXDEPTH) { M->over = 1; return 0; }
    if (!n) return rm_cont(M, i, k);
    const re_t *R = M->R;
    M->depth++;
    int r = 0;
    switch (n->op) {
    case RE_CHAR:
        if (i < M->n && ((unsigned char)M->s[i] == n->c || (R->icase && re_lower((unsigned char)M->s[i]) == re_lower(n->c)))) r = rm_node(M, n->next, i + 1, k);
        break;
    case RE_ANY:
        if (i < M->n && (R->dotall || (M->s[i] != '\n' && M->s[i] != '\r'))) r = rm_node(M, n->next, i + 1, k);
        break;
    case RE_CLASS:
        if (i < M->n && rm_class(R, n, (unsigned char)M->s[i])) r = rm_node(M, n->next, i + 1, k);
        break;
    case RE_BOL:
        if (i == 0 || (R->multi && (M->s[i - 1] == '\n' || M->s[i - 1] == '\r'))) r = rm_node(M, n->next, i, k);
        break;
    case RE_EOL:
        if (i == M->n || (R->multi && (M->s[i] == '\n' || M->s[i] == '\r'))) r = rm_node(M, n->next, i, k);
        break;
    case RE_WORDB: case RE_NWORDB: {
        int a = i > 0 && re_isword((unsigned char)M->s[i - 1]), b = i < M->n && re_isword((unsigned char)M->s[i]);
        if ((a != b) == (n->op == RE_WORDB)) r = rm_node(M, n->next, i, k);
        break;
    }
    case RE_GROUP: {
        int g = n->grp, o0 = M->cap[g][0], o1 = M->cap[g][1];
        if (g) M->cap[g][0] = i;
        rc nk = {1, n, k, 0, 0};
        r = rm_node(M, n->body, i, &nk);
        if (!r && g) { M->cap[g][0] = o0; M->cap[g][1] = o1; }
        break;
    }
    case RE_ALT: {
        rc nk = {0, n->next, k, 0, 0};
        for (int b = 0; b < n->nbr && !r; b++) r = rm_node(M, n->br[b], i, &nk);
        break;
    }
    case RE_REP: {
        rc nk = {2, n, k, 0, -1};
        r = rm_cont(M, i, &nk);
        break;
    }
    case RE_BACKREF: {
        int g = n->c;
        if (g > R->ngrp) break;
        int a = M->cap[g][0], b = M->cap[g][1];
        if (a < 0 || b < a) { r = rm_node(M, n->next, i, k); break; }   /* grupo não casou: casa vazio */
        int l = b - a, ok = i + l <= M->n;
        for (int q = 0; ok && q < l; q++) {
            int x = (unsigned char)M->s[a + q], y = (unsigned char)M->s[i + q];
            if (x != y && !(R->icase && re_lower(x) == re_lower(y))) ok = 0;
        }
        if (ok) r = rm_node(M, n->next, i + l, k);
        break;
    }
    case RE_LOOK: r = rm_look(M, n, i, k); break;
    }
    M->depth--;
    return r;
}

/* procura a partir de 'from' (só em 'from' se sticky). 1 = casou: cap[0] e os grupos ficam em M */
static int re_exec(const re_t *R, const char *s, int n, int from, rm_t *M) {
    memset(M, 0, sizeof *M);
    M->R = R; M->s = s; M->n = n;
    for (int st = from; st <= n; st++) {
        for (int g = 0; g < RE_MAXGRP; g++) M->cap[g][0] = M->cap[g][1] = -1;
        M->depth = 0;
        if (rm_node(M, R->root, st, 0)) { M->cap[0][0] = st; M->cap[0][1] = M->end; return 1; }
        if (R->sticky || M->over) break;
    }
    return 0;
}
#endif
