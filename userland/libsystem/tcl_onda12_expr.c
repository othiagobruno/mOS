/*
 * mOS libSystem — Tcl 8.5 (onda 12): o expr. O texto é compilado numa árvore (guardada no próprio Tcl_Obj, tipo
 * "exprcode") e avaliado com inteiros de máquina que passam a bignum quando estouram, doubles com Inf/NaN e strings.
 * $var, [cmd] e "..." usam a API do interpretador; as funções matemáticas são os comandos ::tcl::mathfunc::*, como
 * no Tcl 8.5 (Tcl_CreateMathFunc cria um deles). Também: Tcl_ParseExpr e os Tcl_Expr*. Código original do mOS.
 */
#include "tcl_onda12_expr.h"

/* ================================================================== auxiliares comuns */
void mos_tcl12x_erro(Tcl_Interp *interp, const char *fmt, ...) {
    if (!interp) return;
    va_list ap, c;
    va_start(ap, fmt);
    va_copy(c, ap);
    char b[256];
    int n = vsnprintf(b, sizeof b, fmt, c);
    va_end(c);
    if (n < 0) n = 0;
    if (n < (int)sizeof b) { Tcl_SetObjResult(interp, Tcl_NewStringObj(b, n)); va_end(ap); return; }
    char *g = Tcl_Alloc((unsigned)n + 1);
    vsnprintf(g, (size_t)n + 1, fmt, ap);
    va_end(ap);
    Tcl_SetObjResult(interp, Tcl_NewStringObj(g, n));
    Tcl_Free(g);
}
int mos_tcl12x_opcao(Tcl_Interp *interp, Tcl_Obj *o, const char *const *tab, const char *oque, int *idx) {
    int len;
    const char *s = Tcl_GetStringFromObj(o, &len);
    int achou = -1, n = 0;
    for (int i = 0; tab[i]; i++) {
        if (!strcmp(tab[i], s)) { *idx = i; return TCL_OK; }
        if (len && !strncmp(tab[i], s, (size_t)len)) { achou = i; n++; }
    }
    if (n == 1) { *idx = achou; return TCL_OK; }
    if (!interp) return TCL_ERROR;
    Tcl_Obj *m = Tcl_NewObj();
    if (oque) {
        Tcl_AppendToObj(m, n > 1 ? "ambiguous " : "bad ", -1);
        Tcl_AppendToObj(m, oque, -1);
    } else Tcl_AppendToObj(m, "unknown or ambiguous subcommand", -1);
    Tcl_AppendToObj(m, " \"", 2);
    Tcl_AppendToObj(m, s, len);
    Tcl_AppendToObj(m, "\": must be ", -1);
    int total = 0;
    while (tab[total]) total++;
    for (int i = 0; i < total; i++) {
        if (i) Tcl_AppendToObj(m, total > 2 ? (i == total - 1 ? ", or " : ", ") : " or ", -1);
        Tcl_AppendToObj(m, tab[i], -1);
    }
    Tcl_SetObjResult(interp, m);
    Tcl_SetErrorCode(interp, "TCL", "LOOKUP", oque ? "INDEX" : "SUBCOMMAND", s, (char *)0);
    return TCL_ERROR;
}
int mos_tcl12x_booleano(Tcl_Obj *o, int *v) {
    mos_tcl12x_num n;
    if (mos_tcl12x_obj_num(o, &n)) {
        if (n.k == MOS_N_DBL) { if (n.d != n.d) return 0; *v = n.d != 0; }
        else if (n.k == MOS_N_BIG) { *v = n.b.used != 0; mos_tcl12x_num_livra(&n); }
        else *v = n.i != 0;
        return 1;
    }
    return Tcl_GetBoolean(0, Tcl_GetString(o), v) == TCL_OK;
}
static int ex_inteiro_txt(const char *s, const char **fim, long *v) {
    const char *p = s;
    int neg = 0;
    if (*p == '-' || *p == '+') { neg = *p == '-'; p++; }
    if (*p < '0' || *p > '9') return 0;
    long r = 0;
    while (*p >= '0' && *p <= '9') { r = r * 10 + (*p - '0'); if (r > 0x3fffffffffffL) return 0; p++; }
    *v = neg ? -r : r;
    *fim = p;
    return 1;
}
int mos_tcl12x_indice(Tcl_Interp *interp, Tcl_Obj *o, int fim, int *idx) {
    static Tcl_ObjType *ti;
    if (!ti) ti = Tcl_GetObjType("int");
    if (o->typePtr && o->typePtr == ti) {
        long l = o->internalRep.longValue;
        *idx = l > 0x7fffffff ? 0x7fffffff : l < -0x7fffffff ? -0x7fffffff : (int)l;
        return TCL_OK;
    }
    const char *s = Tcl_GetString(o), *p = s, *q;
    long base = 0, d;
    while (*p == ' ' || *p == '\t') p++;
    if (!strncmp(p, "end", 3)) {
        base = fim; p += 3;
        if (*p == '-' || *p == '+') {
            if (!ex_inteiro_txt(p + 1, &q, &d) || p[1] == '-' || p[1] == '+') goto ruim;
            base += *p == '-' ? -d : d;
            p = q;
        }
    } else {
        if (!ex_inteiro_txt(p, &q, &base)) goto ruim;
        p = q;
        if (*p == '-' || *p == '+') {
            if (!ex_inteiro_txt(p + 1, &q, &d) || p[1] == '-' || p[1] == '+') goto ruim;
            base += *p == '-' ? -d : d;
            p = q;
        }
    }
    while (*p == ' ' || *p == '\t') p++;
    if (*p) goto ruim;
    *idx = base > 0x7fffffff ? 0x7fffffff : base < -0x7fffffff ? -0x7fffffff : (int)base;
    return TCL_OK;
ruim:
    mos_tcl12x_erro(interp, "bad index \"%s\": must be integer?[+-]integer? or end?[+-]integer?", s);
    return TCL_ERROR;
}

/* ================================================================== a árvore */
enum {
    N_LIT = 1, N_VAR, N_CMD, N_QUOTE, N_FUNC,
    N_NEG, N_POS, N_BNOT, N_LNOT,
    N_POW, N_MUL, N_DIV, N_MOD, N_ADD, N_SUB, N_LSH, N_RSH, N_LT, N_GT, N_LE, N_GE, N_EQ, N_NE, N_SEQ, N_SNE,
    N_IN, N_NI, N_BAND, N_BXOR, N_BOR, N_LAND, N_LOR, N_TERN, N_PAREN
};
static const char *const g_nome_op[] = {
    "", "", "", "", "", "", "-", "+", "~", "!", "**", "*", "/", "%", "+", "-", "<<", ">>", "<", ">", "<=", ">=",
    "==", "!=", "eq", "ne", "in", "ni", "&", "^", "|", "&&", "||", "?", "("
};
typedef struct {
    int op;
    int a, b, c;            /* filhos */
    int ini, fim;           /* trecho do texto */
    int opini, oplen;       /* o operador (ou o nome da função) */
    Tcl_Obj *lit;           /* N_LIT; N_QUOTE: o texto entre aspas; N_CMD: o script; N_VAR: o nome */
    Tcl_Obj *idx;           /* N_VAR: índice literal (ou NULL) */
    int complexo;           /* N_VAR com substituições no índice: Tcl_SubstObj sobre o trecho */
    int numerico;           /* N_LIT escrito como número no texto */
    int nargs, *args;       /* N_FUNC */
} no_t;
typedef struct {
    int refs;
    char *src;
    int nsrc;
    no_t *nos;
    int nn, cap;
    int raiz;
} arvore_t;

typedef struct {
    Tcl_Interp *interp;
    arvore_t *t;
    const char *s;
    int n, p;
    const char *erro;       /* mensagem de sintaxe */
    int errpos;
    int erro_marca;         /* 1: com "_@_" */
} comp_t;

static void arv_livra(arvore_t *t) {
    if (--t->refs > 0) return;
    for (int i = 0; i < t->nn; i++) {
        if (t->nos[i].lit) Tcl_DecrRefCount(t->nos[i].lit);
        if (t->nos[i].idx) Tcl_DecrRefCount(t->nos[i].idx);
        if (t->nos[i].args) Tcl_Free((char *)t->nos[i].args);
    }
    Tcl_Free((char *)t->nos);
    Tcl_Free(t->src);
    Tcl_Free((char *)t);
}
static int novo_no(comp_t *c, int op, int ini) {
    arvore_t *t = c->t;
    if (t->nn == t->cap) {
        t->cap = t->cap ? t->cap * 2 : 16;
        t->nos = (no_t *)Tcl_Realloc((char *)t->nos, (unsigned)t->cap * sizeof(no_t));
    }
    no_t *n = &t->nos[t->nn];
    memset(n, 0, sizeof *n);
    n->op = op; n->ini = ini; n->fim = ini; n->a = n->b = n->c = -1;
    return t->nn++;
}
#define NO(c, i) (&(c)->t->nos[i])

static int ex_branco(int ch) { return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\v' || ch == '\f'; }
static int ex_alnum(int ch) { return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_' || ch >= 0x80; }
static void pula_branco(comp_t *c) {
    for (;;) {
        while (c->p < c->n && ex_branco((unsigned char)c->s[c->p])) c->p++;
        if (c->p + 1 < c->n && c->s[c->p] == '\\' && c->s[c->p + 1] == '\n') { c->p += 2; continue; }
        break;
    }
}
static int sintaxe(comp_t *c, const char *msg, int pos, int marca) {
    if (!c->erro) { c->erro = msg; c->errpos = pos; c->erro_marca = marca; }
    return -1;
}

/* fim de [script] a partir do '[' em p: devolve a posição do ']' ou -1 */
static int acha_colchete(const char *s, int n, int p);
static int acha_chave(const char *s, int n, int p) {
    int d = 0;
    for (int i = p; i < n; i++) {
        if (s[i] == '\\' && i + 1 < n) { i++; continue; }
        if (s[i] == '{') d++;
        else if (s[i] == '}' && --d == 0) return i;
    }
    return -1;
}
static int acha_aspa(const char *s, int n, int p) {
    for (int i = p + 1; i < n; i++) {
        if (s[i] == '\\' && i + 1 < n) { i++; continue; }
        if (s[i] == '[') { int f = acha_colchete(s, n, i); if (f < 0) return -1; i = f; continue; }
        if (s[i] == '"') return i;
    }
    return -1;
}
static int acha_colchete(const char *s, int n, int p) {
    int inicio_palavra = 1;
    for (int i = p + 1; i < n; i++) {
        char ch = s[i];
        if (ch == '\\' && i + 1 < n) { i++; inicio_palavra = 0; continue; }
        if (ch == '[') { int f = acha_colchete(s, n, i); if (f < 0) return -1; i = f; inicio_palavra = 0; continue; }
        if (ch == ']') return i;
        if (inicio_palavra && ch == '{') { int f = acha_chave(s, n, i); if (f < 0) return -1; i = f; inicio_palavra = 0; continue; }
        if (inicio_palavra && ch == '"') { int f = acha_aspa(s, n, i); if (f < 0) return -1; i = f; inicio_palavra = 0; continue; }
        inicio_palavra = ex_branco((unsigned char)ch) || ch == ';';
    }
    return -1;
}
static int tem_subst(const char *s, int n) {
    for (int i = 0; i < n; i++) if (s[i] == '$' || s[i] == '[' || s[i] == '\\') return 1;
    return 0;
}

/* $nome, $nome(índice), ${nome} */
static int le_var(comp_t *c) {
    int ini = c->p, p = c->p + 1;
    int no = novo_no(c, N_VAR, ini);
    if (p < c->n && c->s[p] == '{') {
        int f = p + 1;
        while (f < c->n && c->s[f] != '}') f++;
        if (f >= c->n) return sintaxe(c, "missing close-brace for variable name", ini, 0);
        NO(c, no)->lit = Tcl_NewStringObj(c->s + p + 1, f - p - 1);
        Tcl_IncrRefCount(NO(c, no)->lit);
        c->p = f + 1;
        NO(c, no)->fim = c->p;
        return no;
    }
    int q = p;
    for (;;) {
        if (q < c->n && ex_alnum((unsigned char)c->s[q])) { q++; continue; }
        if (q + 1 < c->n && c->s[q] == ':' && c->s[q + 1] == ':') { q += 2; while (q < c->n && c->s[q] == ':') q++; continue; }
        break;
    }
    if (q == p) return sintaxe(c, "invalid character \"$\"", ini, 1);
    NO(c, no)->lit = Tcl_NewStringObj(c->s + p, q - p);
    Tcl_IncrRefCount(NO(c, no)->lit);
    if (q < c->n && c->s[q] == '(') {
        int f = q + 1;
        while (f < c->n && c->s[f] != ')') {
            if (c->s[f] == '\\' && f + 1 < c->n) { f += 2; continue; }
            if (c->s[f] == '[') { int g = acha_colchete(c->s, c->n, f); if (g < 0) return sintaxe(c, "missing close-bracket", f, 0); f = g + 1; continue; }
            f++;
        }
        if (f >= c->n) return sintaxe(c, "missing )", q, 0);
        if (tem_subst(c->s + q + 1, f - q - 1)) NO(c, no)->complexo = 1;
        else { NO(c, no)->idx = Tcl_NewStringObj(c->s + q + 1, f - q - 1); Tcl_IncrRefCount(NO(c, no)->idx); }
        q = f + 1;
    }
    c->p = q;
    NO(c, no)->fim = q;
    return no;
}

static int le_ternario(comp_t *c);
static int le_primario(comp_t *c) {
    pula_branco(c);
    if (c->p >= c->n) return sintaxe(c, "missing operand", c->p, 1);
    const char *s = c->s;
    int ini = c->p;
    char ch = s[ini];
    if (ch == '(') {
        c->p++;
        int no = novo_no(c, N_PAREN, ini);
        int e = le_ternario(c);
        if (e < 0) return -1;
        pula_branco(c);
        if (c->p >= c->n || s[c->p] != ')') return sintaxe(c, "unbalanced open paren", ini, 1);
        c->p++;
        NO(c, no)->a = e; NO(c, no)->fim = c->p;
        return no;
    }
    if (ch == '$') return le_var(c);
    if (ch == '[') {
        int f = acha_colchete(s, c->n, ini);
        if (f < 0) return sintaxe(c, "missing close-bracket", ini, 0);
        int no = novo_no(c, N_CMD, ini);
        NO(c, no)->lit = Tcl_NewStringObj(s + ini + 1, f - ini - 1);
        Tcl_IncrRefCount(NO(c, no)->lit);
        c->p = f + 1; NO(c, no)->fim = c->p;
        return no;
    }
    if (ch == '"') {
        int f = acha_aspa(s, c->n, ini);
        if (f < 0) return sintaxe(c, "missing \"", ini, 0);
        int no = novo_no(c, tem_subst(s + ini + 1, f - ini - 1) ? N_QUOTE : N_LIT, ini);
        NO(c, no)->lit = Tcl_NewStringObj(s + ini + 1, f - ini - 1);
        Tcl_IncrRefCount(NO(c, no)->lit);
        c->p = f + 1; NO(c, no)->fim = c->p;
        return no;
    }
    if (ch == '{') {
        int f = acha_chave(s, c->n, ini);
        if (f < 0) return sintaxe(c, "missing close-brace", ini, 0);
        int no = novo_no(c, N_LIT, ini);
        NO(c, no)->lit = Tcl_NewStringObj(s + ini + 1, f - ini - 1);
        Tcl_IncrRefCount(NO(c, no)->lit);
        c->p = f + 1; NO(c, no)->fim = c->p;
        return no;
    }
    if ((ch >= '0' && ch <= '9') || (ch == '.' && ini + 1 < c->n && s[ini + 1] >= '0' && s[ini + 1] <= '9')) {
        int q = ini;
        while (q < c->n && (ex_alnum((unsigned char)s[q]) || s[q] == '.')) {
            if ((s[q] == 'e' || s[q] == 'E') && q + 2 < c->n && (s[q + 1] == '+' || s[q + 1] == '-') && s[q + 2] >= '0' &&
                s[q + 2] <= '9' && !(s[ini] == '0' && (s[ini + 1] == 'x' || s[ini + 1] == 'X'))) { q += 2; continue; }
            q++;
        }
        mos_tcl12x_num num;
        if (!mos_tcl12x_le_num(s + ini, q - ini, &num)) {
            if (s[ini] == '0' && q - ini > 1 && s[ini + 1] >= '0' && s[ini + 1] <= '9') return sintaxe(c, "looks like invalid octal number", ini, 0);
            return sintaxe(c, "missing operator", ini, 1);
        }
        int no = novo_no(c, N_LIT, ini);
        NO(c, no)->lit = mos_tcl12x_num_obj(&num);
        Tcl_IncrRefCount(NO(c, no)->lit);
        NO(c, no)->numerico = 1;
        c->p = q; NO(c, no)->fim = q;
        return no;
    }
    if (ex_alnum((unsigned char)ch) || ch == ':') {
        int q = ini;
        while (q < c->n && (ex_alnum((unsigned char)s[q]) || s[q] == ':')) q++;
        int r = q;
        while (r < c->n && ex_branco((unsigned char)s[r])) r++;
        if (r < c->n && s[r] == '(') {
            int no = novo_no(c, N_FUNC, ini);
            NO(c, no)->opini = ini; NO(c, no)->oplen = q - ini;
            c->p = r + 1;
            pula_branco(c);
            int cap = 0;
            if (c->p < c->n && s[c->p] == ')') c->p++;
            else for (;;) {
                int e = le_ternario(c);
                if (e < 0) return -1;
                no_t *f = NO(c, no);
                if (f->nargs == cap) { cap = cap ? cap * 2 : 4; f->args = (int *)Tcl_Realloc((char *)f->args, (unsigned)cap * sizeof(int)); }
                f->args[f->nargs++] = e;
                pula_branco(c);
                if (c->p < c->n && s[c->p] == ',') { c->p++; continue; }
                if (c->p < c->n && s[c->p] == ')') { c->p++; break; }
                return sintaxe(c, c->p < c->n ? "missing close-parenthesis" : "missing close-parenthesis at end of function call", c->p, 1);
            }
            NO(c, no)->fim = c->p;
            return no;
        }
        mos_tcl12x_num num;
        int b, no;
        Tcl_Obj *w = Tcl_NewStringObj(s + ini, q - ini);
        Tcl_IncrRefCount(w);
        if (mos_tcl12x_le_num(s + ini, q - ini, &num)) {          /* Inf, NaN */
            no = novo_no(c, N_LIT, ini);
            NO(c, no)->lit = mos_tcl12x_num_obj(&num);
            NO(c, no)->numerico = 1;
        } else if (Tcl_GetBoolean(0, Tcl_GetString(w), &b) == TCL_OK) {
            no = novo_no(c, N_LIT, ini);
            NO(c, no)->lit = w;
            Tcl_IncrRefCount(w);
        } else {
            Tcl_DecrRefCount(w);
            return sintaxe(c, "invalid bareword", ini, 2);      /* a mensagem leva a palavra */
        }
        Tcl_DecrRefCount(w);
        Tcl_IncrRefCount(NO(c, no)->lit);
        c->p = q; NO(c, no)->fim = q;
        return no;
    }
    return sintaxe(c, "invalid character", ini, 3);
}

static int le_unario(comp_t *c) {
    pula_branco(c);
    if (c->p < c->n) {
        char ch = c->s[c->p];
        int op = ch == '-' ? N_NEG : ch == '+' ? N_POS : ch == '~' ? N_BNOT : ch == '!' ? N_LNOT : 0;
        if (op) {
            int no = novo_no(c, op, c->p);
            NO(c, no)->opini = c->p; NO(c, no)->oplen = 1;
            c->p++;
            int e = le_unario(c);
            if (e < 0) return -1;
            NO(c, no)->a = e; NO(c, no)->fim = NO(c, e)->fim;
            return no;
        }
    }
    return le_primario(c);
}

/* operador binário na posição atual: código, precedência e tamanho */
static int ve_binario(comp_t *c, int *prec, int *len) {
    pula_branco(c);
    if (c->p >= c->n) return 0;
    const char *s = c->s + c->p;
    int resta = c->n - c->p;
#define DOIS(a, b) (resta >= 2 && s[0] == (a) && s[1] == (b))
#define PALAVRA(w) (resta >= 2 && s[0] == (w)[0] && s[1] == (w)[1] && (resta == 2 || !ex_alnum((unsigned char)s[2])))
    *len = 2;
    if (DOIS('*', '*')) { *prec = 13; return N_POW; }
    if (DOIS('<', '<')) { *prec = 10; return N_LSH; }
    if (DOIS('>', '>')) { *prec = 10; return N_RSH; }
    if (DOIS('<', '=')) { *prec = 9; return N_LE; }
    if (DOIS('>', '=')) { *prec = 9; return N_GE; }
    if (DOIS('=', '=')) { *prec = 8; return N_EQ; }
    if (DOIS('!', '=')) { *prec = 8; return N_NE; }
    if (DOIS('&', '&')) { *prec = 2; return N_LAND; }
    if (DOIS('|', '|')) { *prec = 1; return N_LOR; }
    if (PALAVRA("eq")) { *prec = 7; return N_SEQ; }
    if (PALAVRA("ne")) { *prec = 7; return N_SNE; }
    if (PALAVRA("in")) { *prec = 6; return N_IN; }
    if (PALAVRA("ni")) { *prec = 6; return N_NI; }
    *len = 1;
    switch (s[0]) {
    case '*': *prec = 12; return N_MUL;
    case '/': *prec = 12; return N_DIV;
    case '%': *prec = 12; return N_MOD;
    case '+': *prec = 11; return N_ADD;
    case '-': *prec = 11; return N_SUB;
    case '<': *prec = 9; return N_LT;
    case '>': *prec = 9; return N_GT;
    case '&': *prec = 5; return N_BAND;
    case '^': *prec = 4; return N_BXOR;
    case '|': *prec = 3; return N_BOR;
    }
    return 0;
#undef DOIS
#undef PALAVRA
}
static int le_binario(comp_t *c, int minprec) {
    int esq = le_unario(c);
    if (esq < 0) return -1;
    for (;;) {
        int prec, len;
        int op = ve_binario(c, &prec, &len);
        if (!op || prec < minprec) break;
        int no = novo_no(c, op, NO(c, esq)->ini);
        NO(c, no)->opini = c->p; NO(c, no)->oplen = len;
        c->p += len;
        int dir = le_binario(c, op == N_POW ? prec : prec + 1);
        if (dir < 0) return -1;
        NO(c, no)->a = esq; NO(c, no)->b = dir; NO(c, no)->fim = NO(c, dir)->fim;
        esq = no;
    }
    return esq;
}
static int le_ternario(comp_t *c) {
    int cond = le_binario(c, 1);
    if (cond < 0) return -1;
    pula_branco(c);
    if (c->p < c->n && c->s[c->p] == '?') {
        int no = novo_no(c, N_TERN, NO(c, cond)->ini);
        NO(c, no)->opini = c->p; NO(c, no)->oplen = 1;
        c->p++;
        int a = le_ternario(c);
        if (a < 0) return -1;
        pula_branco(c);
        if (c->p >= c->n || c->s[c->p] != ':') return sintaxe(c, "missing operator \":\"", c->p, 1);
        c->p++;
        int b = le_ternario(c);
        if (b < 0) return -1;
        NO(c, no)->a = cond; NO(c, no)->b = a; NO(c, no)->c = b; NO(c, no)->fim = NO(c, b)->fim;
        return no;
    }
    return cond;
}

static void msg_sintaxe(comp_t *c) {
    Tcl_Interp *in = c->interp;
    if (!in) return;
    Tcl_Obj *m = Tcl_NewObj();
    if (c->erro_marca == 2) {
        int f = c->errpos;
        while (f < c->n && (ex_alnum((unsigned char)c->s[f]) || c->s[f] == ':')) f++;
        Tcl_AppendToObj(m, "invalid bareword \"", -1);
        Tcl_AppendToObj(m, c->s + c->errpos, f - c->errpos);
        Tcl_AppendToObj(m, "\"", 1);
    } else if (c->erro_marca == 3) {
        Tcl_AppendToObj(m, "invalid character \"", -1);
        Tcl_AppendToObj(m, c->s + c->errpos, 1);
        Tcl_AppendToObj(m, "\"", 1);
    } else Tcl_AppendToObj(m, c->erro, -1);
    if (c->erro_marca && c->erro_marca != 2) Tcl_AppendToObj(m, " at _@_", -1);
    Tcl_AppendToObj(m, "\nin expression \"", -1);
    if (c->erro_marca) {
        Tcl_AppendToObj(m, c->s, c->errpos);
        Tcl_AppendToObj(m, "_@_", 3);
        Tcl_AppendToObj(m, c->s + c->errpos, c->n - c->errpos);
    } else Tcl_AppendToObj(m, c->s, c->n);
    Tcl_AppendToObj(m, "\"", 1);
    if (c->erro_marca == 2) {
        /* a sugestão do 8.5 para a palavra solta */
        int f = c->errpos;
        while (f < c->n && (ex_alnum((unsigned char)c->s[f]) || c->s[f] == ':')) f++;
        Tcl_Obj *w = Tcl_NewStringObj(c->s + c->errpos, f - c->errpos);
        Tcl_IncrRefCount(w);
        const char *t = Tcl_GetString(w);
        Tcl_AppendStringsToObj(m, ";\nshould be \"$", t, "\" or \"{", t, "}\" or \"", t, "(...)\" or ...", (char *)0);
        Tcl_DecrRefCount(w);
    }
    Tcl_SetObjResult(in, m);
    Tcl_SetErrorCode(in, "TCL", "PARSE", "EXPR", (char *)0);
}

static arvore_t *compila(Tcl_Interp *interp, const char *s, int n) {
    arvore_t *t = (arvore_t *)Tcl_Alloc(sizeof *t);
    memset(t, 0, sizeof *t);
    t->refs = 1;
    t->src = Tcl_Alloc((unsigned)n + 1);
    memcpy(t->src, s, (size_t)n); t->src[n] = 0;
    t->nsrc = n;
    comp_t c = {interp, t, t->src, n, 0, 0, 0, 0};
    pula_branco(&c);
    if (c.p >= n) {
        if (interp) { Tcl_SetObjResult(interp, Tcl_NewStringObj("empty expression\nin expression \"", -1)); Tcl_AppendToObj(Tcl_GetObjResult(interp), s, n); Tcl_AppendToObj(Tcl_GetObjResult(interp), "\"", 1); }
        arv_livra(t);
        return 0;
    }
    t->raiz = le_ternario(&c);
    if (t->raiz >= 0) {
        pula_branco(&c);
        if (c.p < n) {
            if (c.s[c.p] == ')') sintaxe(&c, "unbalanced close paren", c.p, 1);
            else sintaxe(&c, "missing operator", c.p, 1);
            t->raiz = -1;
        }
    }
    if (t->raiz < 0) { msg_sintaxe(&c); arv_livra(t); return 0; }
    return t;
}

/* tipo "exprcode": o Tcl_Obj guarda a árvore compilada do próprio texto */
static void ec_livra(Tcl_Obj *o) { arv_livra((arvore_t *)o->internalRep.otherValuePtr); o->internalRep.otherValuePtr = 0; }
static void ec_dup(Tcl_Obj *s, Tcl_Obj *d) {
    arvore_t *t = (arvore_t *)s->internalRep.otherValuePtr;
    t->refs++;
    d->internalRep.otherValuePtr = t;
    d->typePtr = s->typePtr;
}
static int ec_de(Tcl_Interp *interp, Tcl_Obj *o) {
    mos_tcl12x_erro(interp, "can't convert value to type exprcode");
    (void)o;
    return TCL_ERROR;
}
static Tcl_ObjType g_tipo_ec = {"exprcode", ec_livra, ec_dup, 0, ec_de};
static arvore_t *arvore_de(Tcl_Interp *interp, Tcl_Obj *o) {
    if (o->typePtr == &g_tipo_ec) return (arvore_t *)o->internalRep.otherValuePtr;
    int n;
    const char *s = Tcl_GetStringFromObj(o, &n);
    arvore_t *t = compila(interp, s, n);
    if (!t) return 0;
    if (o->typePtr && o->typePtr->freeIntRepProc) o->typePtr->freeIntRepProc(o);
    o->internalRep.otherValuePtr = t;
    o->typePtr = &g_tipo_ec;
    return t;
}

/* ================================================================== valores */
enum { V_STR = 4 };
typedef struct {
    int k;                  /* MOS_N_INT, MOS_N_BIG, MOS_N_DBL ou V_STR */
    long i;
    double d;
    mp_int b;
    Tcl_Obj *o;             /* V_STR (com referência) */
} val_t;
typedef struct { Tcl_Interp *interp; arvore_t *t; int prof; } av_t;

static void v_livra(val_t *v) {
    if (v->k == MOS_N_BIG) TclBN_mp_clear(&v->b);
    else if (v->k == V_STR && v->o) Tcl_DecrRefCount(v->o);
    v->k = 0; v->o = 0;
}
static void v_obj(val_t *v, Tcl_Obj *o) { v->k = V_STR; v->o = o; Tcl_IncrRefCount(o); }
static void big_de_long(mp_int *m, long v) {
    TclBN_mp_init(m);
    unsigned long u = v < 0 ? 0UL - (unsigned long)v : (unsigned long)v;
    for (int i = 0; u; i++) { TclBN_mp_grow(m, i + 1); m->dp[i] = (mp_digit)(u & MP_MASK); u >>= DIGIT_BIT; m->used = i + 1; }
    if (v < 0 && m->used) m->sign = MP_NEG;
}
static int big_cabe(mp_int *m, long *v) {
    if (TclBN_mp_count_bits(m) > 64) return 0;
    unsigned long u = 0;
    for (int i = m->used - 1; i >= 0; i--) u = (u << DIGIT_BIT) | m->dp[i];
    if (m->sign == MP_NEG) { if (u > 0x8000000000000000UL) return 0; *v = (long)(0 - u); }
    else { if (u > 0x7fffffffffffffffUL) return 0; *v = (long)u; }
    return 1;
}
static double big_double(mp_int *m) {
    double d = 0;
    for (int i = m->used - 1; i >= 0; i--) d = d * (double)(1 << DIGIT_BIT) + m->dp[i];
    return m->sign == MP_NEG ? -d : d;
}
/* bignum de volta para long quando cabe */
static void v_normaliza(val_t *v) {
    long l;
    if (v->k == MOS_N_BIG && big_cabe(&v->b, &l)) { TclBN_mp_clear(&v->b); v->k = MOS_N_INT; v->i = l; }
}
static void v_big(val_t *v) { if (v->k == MOS_N_INT) { big_de_long(&v->b, v->i); v->k = MOS_N_BIG; } }
static double v_dbl(val_t *v) { return v->k == MOS_N_DBL ? v->d : v->k == MOS_N_INT ? (double)v->i : big_double(&v->b); }
static Tcl_Obj *v_para_obj(val_t *v) {
    Tcl_Obj *o;
    if (v->k == V_STR) { o = v->o; v->o = 0; v->k = 0; o->refCount--; return o; }   /* sem liberar: quem recebe segura */
    if (v->k == MOS_N_INT) o = Tcl_NewWideIntObj(v->i);
    else if (v->k == MOS_N_DBL) o = Tcl_NewDoubleObj(v->d);
    else { v_normaliza(v); if (v->k == MOS_N_INT) o = Tcl_NewWideIntObj(v->i); else { o = Tcl_NewBignumObj(&v->b); v->k = 0; } }
    v->k = 0;
    return o;
}
/* converte para número; msg de erro com o operador */
static int v_num(av_t *a, val_t *v, const char *op) {
    if (v->k != V_STR) return 1;
    mos_tcl12x_num n;
    if (mos_tcl12x_obj_num(v->o, &n)) {
        Tcl_DecrRefCount(v->o); v->o = 0;
        v->k = n.k; v->i = n.i; v->d = n.d;
        if (n.k == MOS_N_BIG) v->b = n.b;
        return 1;
    }
    int len;
    const char *s = Tcl_GetStringFromObj(v->o, &len);
    int b;
    (void)s; (void)b;
    if (len == 0) mos_tcl12x_erro(a->interp, "can't use empty string as operand of \"%s\"", op);
    else mos_tcl12x_erro(a->interp, "can't use non-numeric string as operand of \"%s\"", op);
    if (a->interp) Tcl_SetErrorCode(a->interp, "ARITH", "DOMAIN", "non-numeric string", (char *)0);
    return 0;
}
static int v_bool(av_t *a, val_t *v, int *r) {
    if (v->k == MOS_N_INT) { *r = v->i != 0; return 1; }
    if (v->k == MOS_N_BIG) { *r = v->b.used != 0; return 1; }
    if (v->k == MOS_N_DBL) { *r = v->d != 0; return 1; }
    if (mos_tcl12x_booleano(v->o, r)) return 1;
    mos_tcl12x_erro(a->interp, "expected boolean value but got \"%s\"", Tcl_GetString(v->o));
    return 0;
}
static int erro_dbl(av_t *a, double d, const char *op) {
    if (d != d) {
        mos_tcl12x_erro(a->interp, "can't use non-numeric floating-point value as operand of \"%s\"", op);
        if (a->interp) Tcl_SetErrorCode(a->interp, "ARITH", "DOMAIN", "non-numeric floating-point value", (char *)0);
        return 1;
    }
    return 0;
}
static int erro_inteiro(av_t *a, val_t *v, const char *op) {
    if (v->k == MOS_N_DBL) {
        mos_tcl12x_erro(a->interp, "can't use floating-point value as operand of \"%s\"", op);
        if (a->interp) Tcl_SetErrorCode(a->interp, "ARITH", "DOMAIN", "floating-point value", (char *)0);
        return 1;
    }
    return 0;
}
static void div_zero(av_t *a) {
    mos_tcl12x_erro(a->interp, "divide by zero");
    if (a->interp) Tcl_SetErrorCode(a->interp, "ARITH", "DIVZERO", "divide by zero", (char *)0);
}

/* bits com complemento de dois infinito (x negativo = ~x', x' = -x-1) */
static void big_andnot(mp_int *a, mp_int *b, mp_int *r) {           /* r = a & ~b, magnitudes */
    TclBN_mp_copy(a, r);
    for (int i = 0; i < r->used && i < b->used; i++) r->dp[i] &= ~b->dp[i] & MP_MASK;
    TclBN_mp_clamp(r);
}
static void big_bitop(int op, mp_int *x, mp_int *y, mp_int *r) {
    int nx = x->sign == MP_NEG, ny = y->sign == MP_NEG;
    mp_int a, b, t;
    TclBN_mp_init_multi(&a, &b, &t, (mp_int *)0);
    TclBN_mp_copy(x, &a); TclBN_mp_copy(y, &b);
    if (nx) { a.sign = MP_ZPOS; TclBN_mp_sub_d(&a, 1, &a); }
    if (ny) { b.sign = MP_ZPOS; TclBN_mp_sub_d(&b, 1, &b); }
    if (!nx && ny) { TclBN_mp_exch(&a, &b); nx = 1; ny = 0; }       /* o negativo fica em a */
    int neg = 0;
    a.sign = b.sign = MP_ZPOS;
    if (op == N_BAND) {
        if (!nx) TclBN_mp_and(&a, &b, &t);
        else if (!ny) big_andnot(&b, &a, &t);
        else { TclBN_mp_or(&a, &b, &t); neg = 1; }
    } else if (op == N_BOR) {
        if (!nx) TclBN_mp_or(&a, &b, &t);
        else if (!ny) { big_andnot(&a, &b, &t); neg = 1; }
        else { TclBN_mp_and(&a, &b, &t); neg = 1; }
    } else {
        TclBN_mp_xor(&a, &b, &t);
        t.sign = MP_ZPOS;
        neg = nx != ny;
    }
    t.sign = MP_ZPOS;
    if (neg) { TclBN_mp_add_d(&t, 1, &t); if (t.used) t.sign = MP_NEG; }
    TclBN_mp_exch(&t, r);
    TclBN_mp_clear_multi(&a, &b, &t, (mp_int *)0);
}

/* comparação numérica: -1, 0, 1 (2 se NaN) */
static int cmp_num(val_t *x, val_t *y) {
    if (x->k == MOS_N_DBL || y->k == MOS_N_DBL) {
        double a = v_dbl(x), b = v_dbl(y);
        if (a != a || b != b) return 2;
        return a < b ? -1 : a > b ? 1 : 0;
    }
    if (x->k == MOS_N_INT && y->k == MOS_N_INT) return x->i < y->i ? -1 : x->i > y->i;
    v_big(x); v_big(y);
    int r = TclBN_mp_cmp(&x->b, &y->b);
    return r;
}
static int cmp_str(Tcl_Obj *a, Tcl_Obj *b) {
    int la, lb;
    const char *sa = Tcl_GetStringFromObj(a, &la), *sb = Tcl_GetStringFromObj(b, &lb);
    int n = la < lb ? la : lb;
    int r = memcmp(sa, sb, (size_t)n);
    if (r) return r < 0 ? -1 : 1;
    return la < lb ? -1 : la > lb;
}

static int avalia(av_t *a, int i, val_t *r);
static int avalia_num(av_t *a, int i, val_t *r, const char *op) {
    if (avalia(a, i, r) != TCL_OK) return TCL_ERROR;
    if (!v_num(a, r, op)) { v_livra(r); return TCL_ERROR; }
    return TCL_OK;
}

static int faz_aritmetica(av_t *a, int op, val_t *x, val_t *y, val_t *r) {
    const char *nome = g_nome_op[op];
    memset(r, 0, sizeof *r);
    if (x->k == MOS_N_DBL || y->k == MOS_N_DBL) {
        if (op == N_MOD || op == N_LSH || op == N_RSH || op == N_BAND || op == N_BOR || op == N_BXOR) {
            if (erro_inteiro(a, x, nome) || erro_inteiro(a, y, nome)) return TCL_ERROR;
        }
        double p = v_dbl(x), q = v_dbl(y);
        if (erro_dbl(a, p, nome) || erro_dbl(a, q, nome)) return TCL_ERROR;
        r->k = MOS_N_DBL;
        switch (op) {
        case N_ADD: r->d = p + q; break;
        case N_SUB: r->d = p - q; break;
        case N_MUL: r->d = p * q; break;
        case N_DIV:
            r->d = p / q;
            break;
        case N_POW:
            if (p == 0.0 && q < 0) {
                mos_tcl12x_erro(a->interp, "exponentiation of zero by negative power");
                if (a->interp) Tcl_SetErrorCode(a->interp, "ARITH", "DOMAIN", "exponentiation of zero by negative power", (char *)0);
                return TCL_ERROR;
            }
            r->d = pow(p, q);
            if (r->d != r->d) {
                mos_tcl12x_erro(a->interp, "domain error: argument not in valid range");
                if (a->interp) Tcl_SetErrorCode(a->interp, "ARITH", "DOMAIN", "domain error: argument not in valid range", (char *)0);
                return TCL_ERROR;
            }
            break;
        }
        return TCL_OK;
    }
    /* inteiros */
    if (x->k == MOS_N_INT && y->k == MOS_N_INT) {
        long p = x->i, q = y->i, s;
        r->k = MOS_N_INT;
        switch (op) {
        case N_ADD: if (!__builtin_add_overflow(p, q, &s)) { r->i = s; return TCL_OK; } break;
        case N_SUB: if (!__builtin_sub_overflow(p, q, &s)) { r->i = s; return TCL_OK; } break;
        case N_MUL: if (!__builtin_mul_overflow(p, q, &s)) { r->i = s; return TCL_OK; } break;
        case N_DIV:
        case N_MOD:
            if (q == 0) { div_zero(a); return TCL_ERROR; }
            if (p == (long)0x8000000000000000L && q == -1) break;
            {
                long qq = p / q, rr = p % q;
                if (rr != 0 && ((rr < 0) != (q < 0))) { qq--; rr += q; }
                r->i = op == N_DIV ? qq : rr;
            }
            return TCL_OK;
        case N_BAND: r->i = p & q; return TCL_OK;
        case N_BOR: r->i = p | q; return TCL_OK;
        case N_BXOR: r->i = p ^ q; return TCL_OK;
        case N_RSH:
            if (q < 0) goto neg_shift;
            r->i = q >= 64 ? (p < 0 ? -1 : 0) : p >> q;
            return TCL_OK;
        case N_LSH:
            if (q < 0) goto neg_shift;
            if (p == 0) { r->i = 0; return TCL_OK; }
            if (q < 63) {
                long t = p << q;
                if ((t >> q) == p) { r->i = t; return TCL_OK; }
            }
            break;
        case N_POW: break;
        }
    }
    /* bignum */
    if (op == N_POW) {
        v_big(x); v_big(y);
        if (y->b.sign == MP_NEG) {
            long bl; int cabe = big_cabe(&x->b, &bl);
            r->k = MOS_N_INT;
            if (cabe && bl == 1) r->i = 1;
            else if (cabe && bl == -1) r->i = (y->b.used && (y->b.dp[0] & 1)) ? -1 : 1;
            else if (cabe && bl == 0) {
                mos_tcl12x_erro(a->interp, "exponentiation of zero by negative power");
                if (a->interp) Tcl_SetErrorCode(a->interp, "ARITH", "DOMAIN", "exponentiation of zero by negative power", (char *)0);
                return TCL_ERROR;
            } else r->i = 0;
            return TCL_OK;
        }
        long e;
        long bl;
        int cabe = big_cabe(&x->b, &bl);
        if (cabe && (bl == 0 || bl == 1)) { r->k = MOS_N_INT; r->i = bl; if (bl == 0 && y->b.used == 0) r->i = 1; return TCL_OK; }
        if (cabe && bl == -1) { r->k = MOS_N_INT; r->i = (y->b.used && (y->b.dp[0] & 1)) ? -1 : 1; return TCL_OK; }
        if (!big_cabe(&y->b, &e) || e > 0x7ffffffL * (long)1 ||
            (long)TclBN_mp_count_bits(&x->b) * e > 0x7fffffffL) {
            mos_tcl12x_erro(a->interp, "exponent too large");
            if (a->interp) Tcl_SetErrorCode(a->interp, "ARITH", "IOVERFLOW", "exponent too large", (char *)0);
            return TCL_ERROR;
        }
        r->k = MOS_N_BIG;
        TclBN_mp_init(&r->b);
        TclBN_mp_expt_d(&x->b, (mp_digit)e, &r->b);
        v_normaliza(r);
        return TCL_OK;
    }
    v_big(x); v_big(y);
    r->k = MOS_N_BIG;
    TclBN_mp_init(&r->b);
    switch (op) {
    case N_ADD: TclBN_mp_add(&x->b, &y->b, &r->b); break;
    case N_SUB: TclBN_mp_sub(&x->b, &y->b, &r->b); break;
    case N_MUL: TclBN_mp_mul(&x->b, &y->b, &r->b); break;
    case N_DIV:
    case N_MOD: {
        if (y->b.used == 0) { TclBN_mp_clear(&r->b); r->k = 0; div_zero(a); return TCL_ERROR; }
        mp_int q, m;
        TclBN_mp_init(&q); TclBN_mp_init(&m);
        TclBN_mp_div(&x->b, &y->b, &q, &m);
        if (m.used && m.sign != y->b.sign) { TclBN_mp_sub_d(&q, 1, &q); TclBN_mp_add(&m, &y->b, &m); }  /* piso */
        if (op == N_DIV) TclBN_mp_exch(&q, &r->b); else TclBN_mp_exch(&m, &r->b);
        TclBN_mp_clear(&q); TclBN_mp_clear(&m);
        break;
    }
    case N_BAND: case N_BOR: case N_BXOR: big_bitop(op, &x->b, &y->b, &r->b); break;
    case N_LSH: case N_RSH: {
        if (y->b.sign == MP_NEG) { TclBN_mp_clear(&r->b); r->k = 0; goto neg_shift; }
        long s;
        if (!big_cabe(&y->b, &s) || (op == N_LSH && s > 0x7ffffff && x->b.used)) {
            if (op == N_RSH) { TclBN_mp_set(&r->b, 0); if (x->b.sign == MP_NEG) { TclBN_mp_set(&r->b, 1); r->b.sign = MP_NEG; } break; }
            TclBN_mp_clear(&r->b); r->k = 0;
            mos_tcl12x_erro(a->interp, "integer value too large to represent");
            if (a->interp) Tcl_SetErrorCode(a->interp, "ARITH", "IOVERFLOW", "integer value too large to represent", (char *)0);
            return TCL_ERROR;
        }
        if (op == N_LSH) TclBN_mp_mul_2d(&x->b, (int)s, &r->b);
        else if (s > 0x7fffffff) { TclBN_mp_set(&r->b, 0); if (x->b.sign == MP_NEG) { TclBN_mp_set(&r->b, 1); r->b.sign = MP_NEG; } }
        else {
            /* deslocamento aritmético: piso da divisão por 2^s */
            mp_int rem;
            TclBN_mp_init(&rem);
            TclBN_mp_div_2d(&x->b, (int)s, &r->b, &rem);
            if (x->b.sign == MP_NEG && rem.used) TclBN_mp_sub_d(&r->b, 1, &r->b);
            TclBN_mp_clear(&rem);
        }
        break;
    }
    }
    v_normaliza(r);
    return TCL_OK;
neg_shift:
    mos_tcl12x_erro(a->interp, "negative shift argument");
    if (a->interp) Tcl_SetErrorCode(a->interp, "ARITH", "DOMAIN", "domain error: argument not in valid range", (char *)0);
    return TCL_ERROR;
}

/* chamada de função: ::tcl::mathfunc::nome com os argumentos já avaliados */
static int chama_func(av_t *a, no_t *f, val_t *r) {
    Tcl_Interp *in = a->interp;
    int nome_len = f->oplen;
    const char *nome = a->t->src + f->opini;
    if (!in) return TCL_ERROR;
    Tcl_Obj *cmd = Tcl_NewStringObj("tcl::mathfunc::", -1);   /* relativo: o namespace atual e depois o global */
    Tcl_AppendToObj(cmd, nome, nome_len);
    Tcl_IncrRefCount(cmd);
    if (!Tcl_FindCommand(in, Tcl_GetString(cmd), 0, 0)) {
        Tcl_Obj *m = Tcl_NewStringObj("unknown math function \"", -1);
        Tcl_AppendToObj(m, nome, nome_len);
        Tcl_AppendToObj(m, "\"", 1);
        Tcl_SetObjResult(in, m);
        Tcl_DecrRefCount(cmd);
        return TCL_ERROR;
    }
    int n = f->nargs + 1;
    Tcl_Obj *pilha[8], **ov = n <= 8 ? pilha : (Tcl_Obj **)Tcl_Alloc((unsigned)n * sizeof(Tcl_Obj *));
    ov[0] = cmd;
    int rc = TCL_OK, k = 1;
    for (; k < n; k++) {
        val_t v;
        if (avalia(a, f->args[k - 1], &v) != TCL_OK) { rc = TCL_ERROR; break; }
        ov[k] = v_para_obj(&v);
        Tcl_IncrRefCount(ov[k]);
    }
    if (rc == TCL_OK) {
        rc = Tcl_EvalObjv(in, n, ov, 0);
        if (rc == TCL_OK) v_obj(r, Tcl_GetObjResult(in));
    }
    for (int j = 0; j < k; j++) Tcl_DecrRefCount(ov[j]);
    if (ov != pilha) Tcl_Free((char *)ov);
    return rc;
}

static int avalia(av_t *a, int i, val_t *r) {
    no_t *n = &a->t->nos[i];
    Tcl_Interp *in = a->interp;
    memset(r, 0, sizeof *r);
    switch (n->op) {
    case N_PAREN: return avalia(a, n->a, r);
    case N_LIT: v_obj(r, n->lit); return TCL_OK;
    case N_VAR: {
        if (!in) return TCL_ERROR;
        Tcl_Obj *o;
        if (n->complexo) {
            Tcl_Obj *trecho = Tcl_NewStringObj(a->t->src + n->ini, n->fim - n->ini);
            Tcl_IncrRefCount(trecho);
            o = Tcl_SubstObj(in, trecho, TCL_SUBST_ALL);
            Tcl_DecrRefCount(trecho);
        } else o = Tcl_GetVar2Ex(in, Tcl_GetString(n->lit), n->idx ? Tcl_GetString(n->idx) : 0, TCL_LEAVE_ERR_MSG);
        if (!o) return TCL_ERROR;
        v_obj(r, o);
        return TCL_OK;
    }
    case N_CMD: {
        if (!in) return TCL_ERROR;
        int len;
        const char *s = Tcl_GetStringFromObj(n->lit, &len);
        int rc = Tcl_EvalEx(in, s, len, 0);
        if (rc != TCL_OK) return rc;
        v_obj(r, Tcl_GetObjResult(in));
        return TCL_OK;
    }
    case N_QUOTE: {
        if (!in) return TCL_ERROR;
        Tcl_Obj *o = Tcl_SubstObj(in, n->lit, TCL_SUBST_ALL);
        if (!o) return TCL_ERROR;
        v_obj(r, o);
        return TCL_OK;
    }
    case N_FUNC: return chama_func(a, n, r);
    case N_NEG: case N_POS: case N_BNOT: {
        if (avalia_num(a, n->a, r, g_nome_op[n->op]) != TCL_OK) return TCL_ERROR;
        if (n->op == N_POS) return TCL_OK;
        if (r->k == MOS_N_DBL) {
            if (n->op == N_BNOT) { erro_inteiro(a, r, "~"); v_livra(r); return TCL_ERROR; }
            r->d = -r->d;
            return TCL_OK;
        }
        if (n->op == N_NEG) {
            if (r->k == MOS_N_INT && r->i != (long)0x8000000000000000L) { r->i = -r->i; return TCL_OK; }
            v_big(r);
            TclBN_mp_neg(&r->b, &r->b);
        } else {
            if (r->k == MOS_N_INT) { r->i = ~r->i; return TCL_OK; }
            TclBN_mp_neg(&r->b, &r->b);
            TclBN_mp_sub_d(&r->b, 1, &r->b);
        }
        v_normaliza(r);
        return TCL_OK;
    }
    case N_LNOT: {
        if (avalia(a, n->a, r) != TCL_OK) return TCL_ERROR;
        int b;
        if (r->k == V_STR) {
            mos_tcl12x_num num;
            if (!mos_tcl12x_obj_num(r->o, &num)) {
                if (!mos_tcl12x_booleano(r->o, &b)) {
                    v_livra(r);
                    mos_tcl12x_erro(in, "can't use non-numeric string as operand of \"!\"");
                    return TCL_ERROR;
                }
                v_livra(r);
                r->k = MOS_N_INT; r->i = !b;
                return TCL_OK;
            }
            Tcl_DecrRefCount(r->o); r->o = 0;
            r->k = num.k; r->i = num.i; r->d = num.d;
            if (num.k == MOS_N_BIG) r->b = num.b;
        }
        if (r->k == MOS_N_DBL && erro_dbl(a, r->d, "!")) { v_livra(r); return TCL_ERROR; }
        v_bool(a, r, &b);
        v_livra(r);
        r->k = MOS_N_INT; r->i = !b;
        return TCL_OK;
    }
    case N_LAND: case N_LOR: {
        val_t x;
        int b;
        if (avalia(a, n->a, &x) != TCL_OK) return TCL_ERROR;
        if (!v_bool(a, &x, &b)) { v_livra(&x); return TCL_ERROR; }
        v_livra(&x);
        if (n->op == N_LAND ? !b : b) { r->k = MOS_N_INT; r->i = b; return TCL_OK; }
        if (avalia(a, n->b, &x) != TCL_OK) return TCL_ERROR;
        if (!v_bool(a, &x, &b)) { v_livra(&x); return TCL_ERROR; }
        v_livra(&x);
        r->k = MOS_N_INT; r->i = b;
        return TCL_OK;
    }
    case N_TERN: {
        val_t x;
        int b;
        if (avalia(a, n->a, &x) != TCL_OK) return TCL_ERROR;
        if (!v_bool(a, &x, &b)) { v_livra(&x); return TCL_ERROR; }
        v_livra(&x);
        return avalia(a, b ? n->b : n->c, r);
    }
    case N_SEQ: case N_SNE: case N_IN: case N_NI: {
        val_t x, y;
        if (avalia(a, n->a, &x) != TCL_OK) return TCL_ERROR;
        if (avalia(a, n->b, &y) != TCL_OK) { v_livra(&x); return TCL_ERROR; }
        Tcl_Obj *ox = v_para_obj(&x), *oy = v_para_obj(&y);
        Tcl_IncrRefCount(ox); Tcl_IncrRefCount(oy);
        int rc = TCL_OK, res = 0;
        if (n->op == N_SEQ || n->op == N_SNE) res = (cmp_str(ox, oy) == 0) == (n->op == N_SEQ);
        else {
            int cnt;
            Tcl_Obj **el;
            if (Tcl_ListObjGetElements(in, oy, &cnt, &el) != TCL_OK) {
                mos_tcl12x_erro(in, "unmatched open brace in list");
                rc = TCL_ERROR;
            } else {
                int achou = 0;
                for (int k = 0; k < cnt && !achou; k++) achou = cmp_str(ox, el[k]) == 0;
                res = achou == (n->op == N_IN);
            }
        }
        Tcl_DecrRefCount(ox); Tcl_DecrRefCount(oy);
        if (rc == TCL_OK) { r->k = MOS_N_INT; r->i = res; }
        return rc;
    }
    case N_EQ: case N_NE: case N_LT: case N_GT: case N_LE: case N_GE: {
        val_t x, y;
        if (avalia(a, n->a, &x) != TCL_OK) return TCL_ERROR;
        if (avalia(a, n->b, &y) != TCL_OK) { v_livra(&x); return TCL_ERROR; }
        int c;
        mos_tcl12x_num nx, ny;
        int numx = x.k != V_STR, numy = y.k != V_STR;
        if (!numx) { numx = mos_tcl12x_obj_num(x.o, &nx); if (numx) { Tcl_DecrRefCount(x.o); x.o = 0; x.k = nx.k; x.i = nx.i; x.d = nx.d; if (nx.k == MOS_N_BIG) x.b = nx.b; } }
        if (!numy) { numy = mos_tcl12x_obj_num(y.o, &ny); if (numy) { Tcl_DecrRefCount(y.o); y.o = 0; y.k = ny.k; y.i = ny.i; y.d = ny.d; if (ny.k == MOS_N_BIG) y.b = ny.b; } }
        if (numx && numy) c = cmp_num(&x, &y);
        else {
            Tcl_Obj *ox = v_para_obj(&x), *oy = v_para_obj(&y);
            Tcl_IncrRefCount(ox); Tcl_IncrRefCount(oy);
            c = cmp_str(ox, oy);
            Tcl_DecrRefCount(ox); Tcl_DecrRefCount(oy);
        }
        v_livra(&x); v_livra(&y);
        int res;
        if (c == 2) res = n->op == N_NE;
        else switch (n->op) {
            case N_EQ: res = c == 0; break;
            case N_NE: res = c != 0; break;
            case N_LT: res = c < 0; break;
            case N_GT: res = c > 0; break;
            case N_LE: res = c <= 0; break;
            default: res = c >= 0; break;
            }
        r->k = MOS_N_INT; r->i = res;
        return TCL_OK;
    }
    default: {
        val_t x, y;
        const char *nome = g_nome_op[n->op];
        if (avalia_num(a, n->a, &x, nome) != TCL_OK) return TCL_ERROR;
        if (avalia_num(a, n->b, &y, nome) != TCL_OK) { v_livra(&x); return TCL_ERROR; }
        int rc = faz_aritmetica(a, n->op, &x, &y, r);
        v_livra(&x); v_livra(&y);
        return rc;
    }
    }
}

/* ================================================================== API */
static Tcl_ObjType *g_ti, *g_td;
static void tipos(void) {
    if (!g_ti) { g_ti = Tcl_GetObjType("int"); g_td = Tcl_GetObjType("double"); mos_tcl12x_tipo_bignum(); Tcl_RegisterObjType(&g_tipo_ec); }
}
int Tcl_ExprObj(Tcl_Interp *interp, Tcl_Obj *obj, Tcl_Obj **res) {
    tipos();
    if (obj->typePtr && (obj->typePtr == g_ti || obj->typePtr == g_td || obj->typePtr == mos_tcl12x_tipo_bignum())) {
        *res = obj;
        Tcl_IncrRefCount(obj);
        return TCL_OK;
    }
    Tcl_IncrRefCount(obj);
    arvore_t *t = arvore_de(interp, obj);
    if (!t) { Tcl_DecrRefCount(obj); return TCL_ERROR; }
    t->refs++;
    av_t a = {interp, t, 0};
    val_t v;
    int rc = avalia(&a, t->raiz, &v);
    if (rc == TCL_OK) {
        /* uma folha devolve o próprio valor; o resto sai com o número canônico */
        *res = v_para_obj(&v);
        Tcl_IncrRefCount(*res);
    }
    arv_livra(t);
    Tcl_DecrRefCount(obj);
    return rc;
}
static int ex_num_resultado(Tcl_Interp *interp, Tcl_Obj *o, mos_tcl12x_num *n) {
    if (mos_tcl12x_obj_num(o, n)) {
        if (n->k == MOS_N_DBL && n->d != n->d) {
            mos_tcl12x_erro(interp, "floating point value is Not a Number");
            mos_tcl12x_num_livra(n);
            return TCL_ERROR;
        }
        return TCL_OK;
    }
    mos_tcl12x_erro(interp, "expected number but got \"%s\"", Tcl_GetString(o));
    return TCL_ERROR;
}
int Tcl_ExprLongObj(Tcl_Interp *interp, Tcl_Obj *obj, long *ptr) {
    Tcl_Obj *r;
    if (Tcl_ExprObj(interp, obj, &r) != TCL_OK) return TCL_ERROR;
    mos_tcl12x_num n;
    int rc = ex_num_resultado(interp, r, &n);
    Tcl_DecrRefCount(r);
    if (rc != TCL_OK) return rc;
    if (n.k == MOS_N_DBL) {
        mp_int m;
        if (Tcl_InitBignumFromDouble(interp, n.d, &m) != TCL_OK) return TCL_ERROR;
        n.k = MOS_N_BIG; n.b = m;
    }
    if (n.k == MOS_N_BIG) {
        long l;
        int cabe = big_cabe(&n.b, &l);
        if (!cabe && TclBN_mp_count_bits(&n.b) <= 64 && n.b.sign == MP_ZPOS) {
            unsigned long u = 0;
            for (int i = n.b.used - 1; i >= 0; i--) u = (u << DIGIT_BIT) | n.b.dp[i];
            l = (long)u; cabe = 1;                          /* o Tcl aceita até ULONG_MAX */
        }
        mos_tcl12x_num_livra(&n);
        if (!cabe) {
            mos_tcl12x_erro(interp, "integer value too large to represent");
            if (interp) Tcl_SetErrorCode(interp, "ARITH", "IOVERFLOW", "integer value too large to represent", (char *)0);
            return TCL_ERROR;
        }
        *ptr = l;
        return TCL_OK;
    }
    *ptr = n.i;
    return TCL_OK;
}
int Tcl_ExprDoubleObj(Tcl_Interp *interp, Tcl_Obj *obj, double *ptr) {
    Tcl_Obj *r;
    if (Tcl_ExprObj(interp, obj, &r) != TCL_OK) return TCL_ERROR;
    mos_tcl12x_num n;
    int rc = mos_tcl12x_obj_num(r, &n) ? TCL_OK : TCL_ERROR;
    if (rc != TCL_OK) mos_tcl12x_erro(interp, "expected number but got \"%s\"", Tcl_GetString(r));
    Tcl_DecrRefCount(r);
    if (rc != TCL_OK) return rc;
    *ptr = n.k == MOS_N_DBL ? n.d : n.k == MOS_N_INT ? (double)n.i : big_double(&n.b);
    mos_tcl12x_num_livra(&n);
    return TCL_OK;
}
int Tcl_ExprBooleanObj(Tcl_Interp *interp, Tcl_Obj *obj, int *ptr) {
    Tcl_Obj *r;
    if (Tcl_ExprObj(interp, obj, &r) != TCL_OK) return TCL_ERROR;
    int rc = TCL_OK;
    if (!mos_tcl12x_booleano(r, ptr)) {
        mos_tcl12x_erro(interp, "expected boolean value but got \"%s\"", Tcl_GetString(r));
        rc = TCL_ERROR;
    }
    Tcl_DecrRefCount(r);
    return rc;
}
/* as versões de texto: expressão vazia vale 0 */
int Tcl_ExprLong(Tcl_Interp *interp, const char *e, long *ptr) {
    if (!*e) { *ptr = 0; return TCL_OK; }
    Tcl_Obj *o = Tcl_NewStringObj(e, -1);
    Tcl_IncrRefCount(o);
    int rc = Tcl_ExprLongObj(interp, o, ptr);
    Tcl_DecrRefCount(o);
    if (rc == TCL_OK && interp) { Tcl_ResetResult(interp); Tcl_SetObjResult(interp, Tcl_NewLongObj(*ptr)); }
    return rc;
}
int Tcl_ExprDouble(Tcl_Interp *interp, const char *e, double *ptr) {
    if (!*e) { *ptr = 0.0; return TCL_OK; }
    Tcl_Obj *o = Tcl_NewStringObj(e, -1);
    Tcl_IncrRefCount(o);
    int rc = Tcl_ExprDoubleObj(interp, o, ptr);
    Tcl_DecrRefCount(o);
    if (rc == TCL_OK && interp) Tcl_SetObjResult(interp, Tcl_NewDoubleObj(*ptr));
    return rc;
}
int Tcl_ExprBoolean(Tcl_Interp *interp, const char *e, int *ptr) {
    if (!*e) { *ptr = 0; return TCL_OK; }
    Tcl_Obj *o = Tcl_NewStringObj(e, -1);
    Tcl_IncrRefCount(o);
    int rc = Tcl_ExprBooleanObj(interp, o, ptr);
    Tcl_DecrRefCount(o);
    if (rc == TCL_OK && interp) Tcl_SetObjResult(interp, Tcl_NewIntObj(*ptr));
    return rc;
}
int Tcl_ExprString(Tcl_Interp *interp, const char *e) {
    if (!*e) { Tcl_SetObjResult(interp, Tcl_NewIntObj(0)); return TCL_OK; }
    Tcl_Obj *o = Tcl_NewStringObj(e, -1), *r;
    Tcl_IncrRefCount(o);
    int rc = Tcl_ExprObj(interp, o, &r);
    Tcl_DecrRefCount(o);
    if (rc == TCL_OK) { Tcl_SetObjResult(interp, r); Tcl_DecrRefCount(r); }
    return rc;
}

/* ------------------------------------------------------------------ Tcl_ParseExpr: tokens como o Tcl */
static Tcl_Token *tk_novo(Tcl_Parse *p) {
    if (p->numTokens == p->tokensAvailable) {
        int n = p->tokensAvailable * 2;
        Tcl_Token *t = (Tcl_Token *)Tcl_Alloc((unsigned)n * sizeof(Tcl_Token));
        memcpy(t, p->tokenPtr, (size_t)p->numTokens * sizeof(Tcl_Token));
        if (p->tokenPtr != p->staticTokens) Tcl_Free((char *)p->tokenPtr);
        p->tokenPtr = t;
        p->tokensAvailable = n;
    }
    return &p->tokenPtr[p->numTokens++];
}
static int emite(Tcl_Interp *interp, arvore_t *t, const char *base, int i, Tcl_Parse *p) {
    no_t *n = &t->nos[i];
    if (n->op == N_PAREN) return emite(interp, t, base, n->a, p);
    int me = p->numTokens;
    Tcl_Token *s = tk_novo(p);
    s->type = TCL_TOKEN_SUB_EXPR; s->start = base + n->ini; s->size = n->fim - n->ini; s->numComponents = 0;
    switch (n->op) {
    case N_LIT: {
        Tcl_Token *x = tk_novo(p);
        x->type = TCL_TOKEN_TEXT; x->numComponents = 0;
        int ini = n->ini, fim = n->fim;
        if (base[ini] == '{' || base[ini] == '"') { ini++; fim--; }
        x->start = base + ini; x->size = fim - ini;
        break;
    }
    case N_QUOTE: {
        const char *term;
        if (Tcl_ParseQuotedString(interp, base + n->ini, n->fim - n->ini, p, 1, &term) != TCL_OK) return TCL_ERROR;
        break;
    }
    case N_VAR:
        if (Tcl_ParseVarName(interp, base + n->ini, n->fim - n->ini, p, 1) != TCL_OK) return TCL_ERROR;
        break;
    case N_CMD: {
        Tcl_Token *x = tk_novo(p);
        x->type = TCL_TOKEN_COMMAND; x->start = base + n->ini; x->size = n->fim - n->ini; x->numComponents = 0;
        break;
    }
    case N_FUNC: {
        Tcl_Token *x = tk_novo(p);
        x->type = TCL_TOKEN_OPERATOR; x->start = base + n->opini; x->size = n->oplen; x->numComponents = 0;
        for (int k = 0; k < n->nargs; k++) if (emite(interp, t, base, n->args[k], p) != TCL_OK) return TCL_ERROR;
        break;
    }
    default: {
        Tcl_Token *x = tk_novo(p);
        x->type = TCL_TOKEN_OPERATOR; x->start = base + n->opini; x->size = n->oplen; x->numComponents = 0;
        if (n->a >= 0 && emite(interp, t, base, n->a, p) != TCL_OK) return TCL_ERROR;
        if (n->b >= 0 && emite(interp, t, base, n->b, p) != TCL_OK) return TCL_ERROR;
        if (n->c >= 0 && emite(interp, t, base, n->c, p) != TCL_OK) return TCL_ERROR;
        break;
    }
    }
    p->tokenPtr[me].numComponents = p->numTokens - me - 1;
    return TCL_OK;
}
int Tcl_ParseExpr(Tcl_Interp *interp, const char *start, int numBytes, Tcl_Parse *p) {
    if (numBytes < 0) numBytes = start ? (int)strlen(start) : 0;
    p->commentStart = 0; p->commentSize = 0; p->commandStart = 0; p->commandSize = 0; p->numWords = 0;
    p->tokenPtr = p->staticTokens; p->numTokens = 0; p->tokensAvailable = 20;
    p->errorType = TCL_PARSE_SUCCESS; p->string = start; p->end = start + numBytes; p->interp = interp;
    p->term = start + numBytes; p->incomplete = 0;
    arvore_t *t = compila(interp, start, numBytes);
    if (!t) { p->errorType = TCL_PARSE_SYNTAX; p->term = start; return TCL_ERROR; }
    int rc = emite(interp, t, start, t->raiz, p);
    arv_livra(t);
    if (rc != TCL_OK) {
        if (p->tokenPtr != p->staticTokens) Tcl_Free((char *)p->tokenPtr);
        p->tokenPtr = p->staticTokens;
        p->numTokens = 0;
    }
    return rc;
}

/* ================================================================== funções matemáticas (::tcl::mathfunc) */
enum {
    F_ABS, F_ACOS, F_ASIN, F_ATAN, F_ATAN2, F_BOOL, F_CEIL, F_COS, F_COSH, F_DOUBLE, F_ENTIER, F_EXP, F_FLOOR, F_FMOD,
    F_HYPOT, F_INT, F_ISQRT, F_LOG, F_LOG10, F_MAX, F_MIN, F_POW, F_RAND, F_ROUND, F_SIN, F_SINH, F_SQRT, F_SRAND,
    F_TAN, F_TANH, F_WIDE, F_N
};
static const struct { const char *nome; int nargs; } g_funcs[F_N] = {
    {"abs", 1}, {"acos", 1}, {"asin", 1}, {"atan", 1}, {"atan2", 2}, {"bool", 1}, {"ceil", 1}, {"cos", 1},
    {"cosh", 1}, {"double", 1}, {"entier", 1}, {"exp", 1}, {"floor", 1}, {"fmod", 2}, {"hypot", 2}, {"int", 1},
    {"isqrt", 1}, {"log", 1}, {"log10", 1}, {"max", -1}, {"min", -1}, {"pow", 2}, {"rand", 0}, {"round", 1},
    {"sin", 1}, {"sinh", 1}, {"sqrt", 1}, {"srand", 1}, {"tan", 1}, {"tanh", 1}, {"wide", 1},
};
typedef mos_tcl12x_estado rand_t;
mos_tcl12x_estado *mos_tcl12x_estado_de(Tcl_Interp *interp) {
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_EXPR);
    if (!v) return 0;
    if (!*v) { *v = Tcl_Alloc(sizeof(mos_tcl12x_estado)); memset(*v, 0, sizeof(mos_tcl12x_estado)); }
    return (mos_tcl12x_estado *)*v;
}
static rand_t *estado_rand(Tcl_Interp *interp) { return mos_tcl12x_estado_de(interp); }
static void livra_estado(ClientData cd, Tcl_Interp *interp) {
    (void)cd;
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_EXPR);
    if (!v || !*v) return;
    mos_tcl12x_estado *e = (mos_tcl12x_estado *)*v;
    for (int i = 0; i < MOS_RE_CACHE; i++) {
        if (e->re_pat[i]) Tcl_Free(e->re_pat[i]);
        if (e->re_re[i]) mos_tcl12x_re_solta(e->re_re[i]);
    }
    Tcl_Free((char *)e);
    *v = 0;
}
#define RAND_IA 16807
#define RAND_IM 2147483647
#define RAND_IQ 127773
#define RAND_IR 2836
static double proximo_rand(rand_t *r) {
    long tmp = r->semente / RAND_IQ;
    r->semente = RAND_IA * (r->semente - tmp * RAND_IQ) - RAND_IR * tmp;
    if (r->semente < 0) r->semente += RAND_IM;
    return (double)r->semente * (1.0 / RAND_IM);
}
static void semeia(rand_t *r, long s) {
    r->rand_iniciado = 1;
    r->semente = s & 0x7fffffffL;
    if (r->semente == 0 || r->semente == 0x7fffffffL) r->semente ^= 123459876;
}
static int mf_dbl_arg(Tcl_Interp *in, Tcl_Obj *o, double *d) {
    mos_tcl12x_num n;
    if (!mos_tcl12x_obj_num(o, &n)) { mos_tcl12x_erro(in, "expected floating-point number but got \"%s\"", Tcl_GetString(o)); return 0; }
    *d = n.k == MOS_N_DBL ? n.d : n.k == MOS_N_INT ? (double)n.i : big_double(&n.b);
    mos_tcl12x_num_livra(&n);
    return 1;
}
static int mf_resultado_dbl(Tcl_Interp *in, double r, int checa_inf) {
    if (r != r) {
        mos_tcl12x_erro(in, "domain error: argument not in valid range");
        Tcl_SetErrorCode(in, "ARITH", "DOMAIN", "domain error: argument not in valid range", (char *)0);
        return TCL_ERROR;
    }
    if (checa_inf && (r - r) != 0) {
        mos_tcl12x_erro(in, "floating-point value too large to represent");
        Tcl_SetErrorCode(in, "ARITH", "OVERFLOW", "floating-point value too large to represent", (char *)0);
        return TCL_ERROR;
    }
    Tcl_SetObjResult(in, Tcl_NewDoubleObj(r));
    return TCL_OK;
}
/* inteiro de um número (double truncado) */
static int mf_inteiro(Tcl_Interp *in, mos_tcl12x_num *n) {
    if (n->k == MOS_N_DBL) {
        mp_int m;
        if (Tcl_InitBignumFromDouble(in, n->d, &m) != TCL_OK) return 0;
        n->k = MOS_N_BIG; n->b = m;
        long l;
        if (big_cabe(&n->b, &l)) { TclBN_mp_clear(&n->b); n->k = MOS_N_INT; n->i = l; }
    }
    return 1;
}
static int mf_cmd(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    int f = (int)(intptr_t)cd;
    int na = g_funcs[f].nargs, dados = objc - 1;
    if (na >= 0 && dados != na) {
        mos_tcl12x_erro(in, "%s arguments for math function \"%s\"", dados < na ? "too few" : "too many", g_funcs[f].nome);
        Tcl_SetErrorCode(in, "TCL", "WRONGARGS", (char *)0);
        return TCL_ERROR;
    }
    if (na < 0 && dados < 1) {
        mos_tcl12x_erro(in, "too few arguments to math function \"%s\"", g_funcs[f].nome);
        Tcl_SetErrorCode(in, "TCL", "WRONGARGS", (char *)0);
        return TCL_ERROR;
    }
    double x = 0, y = 0;
    mos_tcl12x_num n;
    switch (f) {
    case F_RAND: {
        rand_t *r = estado_rand(in);
        if (!r) return TCL_ERROR;
        if (!r->rand_iniciado) { Tcl_Time t; Tcl_GetTime(&t); semeia(r, t.sec * 1000003L + t.usec + ((long)(intptr_t)in << 12)); }
        Tcl_SetObjResult(in, Tcl_NewDoubleObj(proximo_rand(r)));
        return TCL_OK;
    }
    case F_SRAND: {
        if (!mos_tcl12x_obj_num(objv[1], &n) || n.k == MOS_N_DBL) {
            if (n.k == MOS_N_DBL) mos_tcl12x_erro(in, "can't use floating-point value as argument to srand");
            else mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(objv[1]));
            return TCL_ERROR;
        }
        long s = n.k == MOS_N_INT ? n.i : (long)(n.b.used ? n.b.dp[0] : 0);
        mos_tcl12x_num_livra(&n);
        rand_t *r = estado_rand(in);
        if (!r) return TCL_ERROR;
        semeia(r, s);
        Tcl_SetObjResult(in, Tcl_NewDoubleObj(proximo_rand(r)));
        return TCL_OK;
    }
    case F_MAX: case F_MIN: {
        int melhor = 1;
        val_t vm;
        memset(&vm, 0, sizeof vm);
        for (int k = 1; k < objc; k++) {
            if (!mos_tcl12x_obj_num(objv[k], &n)) {
                if (vm.k == MOS_N_BIG) TclBN_mp_clear(&vm.b);
                mos_tcl12x_erro(in, "expected floating-point number but got \"%s\"", Tcl_GetString(objv[k]));
                return TCL_ERROR;
            }
            if (n.k == MOS_N_DBL && n.d != n.d) {
                if (vm.k == MOS_N_BIG) TclBN_mp_clear(&vm.b);
                mos_tcl12x_erro(in, "expected floating-point number but got \"%s\"", Tcl_GetString(objv[k]));
                return TCL_ERROR;
            }
            val_t v = {n.k, n.i, n.d, n.b, 0};
            if (k == 1) { vm = v; continue; }
            int c = cmp_num(&v, &vm);
            if ((f == F_MAX && c > 0) || (f == F_MIN && c < 0)) { if (vm.k == MOS_N_BIG) TclBN_mp_clear(&vm.b); vm = v; melhor = k; }
            else if (v.k == MOS_N_BIG) TclBN_mp_clear(&v.b);
        }
        if (vm.k == MOS_N_BIG) TclBN_mp_clear(&vm.b);
        Tcl_SetObjResult(in, objv[melhor]);
        return TCL_OK;
    }
    case F_BOOL: {
        int b;
        if (!mos_tcl12x_booleano(objv[1], &b)) { mos_tcl12x_erro(in, "expected boolean value but got \"%s\"", Tcl_GetString(objv[1])); return TCL_ERROR; }
        Tcl_SetObjResult(in, Tcl_NewIntObj(b));
        return TCL_OK;
    }
    case F_ABS: case F_DOUBLE: case F_ENTIER: case F_INT: case F_WIDE: case F_ROUND: case F_ISQRT: case F_SQRT: {
        if (!mos_tcl12x_obj_num(objv[1], &n)) {
            mos_tcl12x_erro(in, "expected %s but got \"%s\"", f == F_ENTIER || f == F_INT || f == F_WIDE ? "number" : "floating-point number", Tcl_GetString(objv[1]));
            return TCL_ERROR;
        }
        if (n.k == MOS_N_DBL && n.d != n.d && f != F_DOUBLE && f != F_ABS && f != F_SQRT) {
            mos_tcl12x_erro(in, "expected number but got \"%s\"", Tcl_GetString(objv[1]));
            return TCL_ERROR;
        }
        if (f == F_DOUBLE) { double d = n.k == MOS_N_DBL ? n.d : n.k == MOS_N_INT ? (double)n.i : big_double(&n.b); mos_tcl12x_num_livra(&n); Tcl_SetObjResult(in, Tcl_NewDoubleObj(d)); return TCL_OK; }
        if (f == F_ABS) {
            if (n.k == MOS_N_DBL) { Tcl_SetObjResult(in, Tcl_NewDoubleObj(fabs(n.d))); return TCL_OK; }
            if (n.k == MOS_N_INT && n.i >= 0) { Tcl_SetObjResult(in, objv[1]); return TCL_OK; }
            if (n.k == MOS_N_INT && n.i != (long)0x8000000000000000L) { Tcl_SetObjResult(in, Tcl_NewWideIntObj(-n.i)); return TCL_OK; }
            if (n.k == MOS_N_INT) { big_de_long(&n.b, n.i); n.k = MOS_N_BIG; }
            n.b.sign = MP_ZPOS;
            Tcl_SetObjResult(in, mos_tcl12x_num_obj(&n));
            return TCL_OK;
        }
        if (f == F_SQRT) {
            double d;
            if (n.k == MOS_N_BIG && n.b.sign == MP_ZPOS && TclBN_mp_count_bits(&n.b) > 52) {
                /* raiz de inteiro grande: a parte inteira exata guia o double */
                mp_int r;
                TclBN_mp_init(&r);
                TclBN_mp_sqrt(&n.b, &r);
                d = big_double(&r);
                TclBN_mp_clear(&r);
                mos_tcl12x_num_livra(&n);
                Tcl_SetObjResult(in, Tcl_NewDoubleObj(d));
                return TCL_OK;
            }
            d = n.k == MOS_N_DBL ? n.d : n.k == MOS_N_INT ? (double)n.i : big_double(&n.b);
            mos_tcl12x_num_livra(&n);
            return mf_resultado_dbl(in, sqrt(d), 0);
        }
        if (f == F_ISQRT) {
            int neg = n.k == MOS_N_DBL ? n.d < 0 : n.k == MOS_N_INT ? n.i < 0 : n.b.sign == MP_NEG;
            if (neg) {
                mos_tcl12x_num_livra(&n);
                mos_tcl12x_erro(in, "square root of negative argument");
                Tcl_SetErrorCode(in, "ARITH", "DOMAIN", "domain error: argument not in valid range", (char *)0);
                return TCL_ERROR;
            }
            if (!mf_inteiro(in, &n)) return TCL_ERROR;
            if (n.k == MOS_N_INT) { big_de_long(&n.b, n.i); n.k = MOS_N_BIG; }
            mp_int r;
            TclBN_mp_init(&r);
            TclBN_mp_sqrt(&n.b, &r);
            TclBN_mp_exch(&r, &n.b);
            TclBN_mp_clear(&r);
            Tcl_SetObjResult(in, mos_tcl12x_num_obj(&n));
            return TCL_OK;
        }
        if (f == F_ROUND && n.k == MOS_N_DBL) {
            double d = n.d, fr = d < 0 ? -floor(-d + 0.5) : floor(d + 0.5);
            /* meio caminho se afasta do zero; floor(x+0.5) erra em 0.49999999999999994 */
            if (fabs(fr - d) > 0.5) fr = d < 0 ? fr + 1 : fr - 1;
            n.d = fr;
        }
        if (!mf_inteiro(in, &n)) return TCL_ERROR;
        if (f == F_INT || f == F_WIDE) {
            if (n.k == MOS_N_BIG) {
                /* os 64 bits de baixo em complemento de dois */
                mp_int m;
                TclBN_mp_init(&m);
                int neg = n.b.sign == MP_NEG;
                n.b.sign = MP_ZPOS;
                TclBN_mp_mod_2d(&n.b, 64, &m);
                unsigned long u = 0;
                for (int i = m.used - 1; i >= 0; i--) u = (u << DIGIT_BIT) | m.dp[i];
                TclBN_mp_clear(&m);
                mos_tcl12x_num_livra(&n);
                n.k = MOS_N_INT; n.i = neg ? (long)(0 - u) : (long)u;
            }
        }
        Tcl_SetObjResult(in, mos_tcl12x_num_obj(&n));
        return TCL_OK;
    }
    default:
        break;
    }
    if (!mf_dbl_arg(in, objv[1], &x)) return TCL_ERROR;
    if (na == 2 && !mf_dbl_arg(in, objv[2], &y)) return TCL_ERROR;
    if (x != x || (na == 2 && y != y)) {
        mos_tcl12x_erro(in, "domain error: argument not in valid range");
        Tcl_SetErrorCode(in, "ARITH", "DOMAIN", "domain error: argument not in valid range", (char *)0);
        return TCL_ERROR;
    }
    switch (f) {
    case F_ACOS: return mf_resultado_dbl(in, acos(x), 0);
    case F_ASIN: return mf_resultado_dbl(in, asin(x), 0);
    case F_ATAN: return mf_resultado_dbl(in, atan(x), 0);
    case F_ATAN2: return mf_resultado_dbl(in, atan2(x, y), 0);
    case F_CEIL: return mf_resultado_dbl(in, ceil(x), 0);
    case F_FLOOR: return mf_resultado_dbl(in, floor(x), 0);
    case F_COS: return mf_resultado_dbl(in, cos(x), 0);
    case F_SIN: return mf_resultado_dbl(in, sin(x), 0);
    case F_TAN: return mf_resultado_dbl(in, tan(x), 0);
    case F_COSH: return mf_resultado_dbl(in, cosh(x), (x - x) == 0);
    case F_SINH: return mf_resultado_dbl(in, sinh(x), (x - x) == 0);
    case F_TANH: return mf_resultado_dbl(in, tanh(x), 0);
    case F_EXP: return mf_resultado_dbl(in, exp(x), (x - x) == 0);
    case F_LOG: return mf_resultado_dbl(in, log(x), 0);
    case F_LOG10: return mf_resultado_dbl(in, log10(x), 0);
    case F_FMOD: return mf_resultado_dbl(in, fmod(x, y), 0);
    case F_HYPOT: return mf_resultado_dbl(in, hypot(x, y), (x - x) == 0 && (y - y) == 0);
    case F_POW: return mf_resultado_dbl(in, pow(x, y), (x - x) == 0 && (y - y) == 0);
    }
    return TCL_ERROR;
}

/* ------------------------------------------------------------------ Tcl_CreateMathFunc (funções antigas com Tcl_Value) */
typedef struct { int nargs; Tcl_ValueType *tipos; Tcl_MathProc *proc; ClientData cd; } velha_t;
static void velha_livra(ClientData cd) { velha_t *v = (velha_t *)cd; Tcl_Free((char *)v->tipos); Tcl_Free((char *)v); }
static int velha_cmd(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    velha_t *v = (velha_t *)cd;
    const char *nome = Tcl_GetString(objv[0]);
    const char *c = strrchr(nome, ':');
    if (c) nome = c + 1;
    if (objc - 1 != v->nargs) {
        mos_tcl12x_erro(in, "%s arguments for math function \"%s\"", objc - 1 < v->nargs ? "too few" : "too many", nome);
        Tcl_SetErrorCode(in, "TCL", "WRONGARGS", (char *)0);
        return TCL_ERROR;
    }
    Tcl_Value pilha[8], *args = v->nargs <= 8 ? pilha : (Tcl_Value *)Tcl_Alloc((unsigned)v->nargs * sizeof(Tcl_Value));
    int rc = TCL_OK;
    for (int k = 0; k < v->nargs && rc == TCL_OK; k++) {
        mos_tcl12x_num n;
        if (!mos_tcl12x_obj_num(objv[k + 1], &n)) {
            mos_tcl12x_erro(in, "expected floating-point number but got \"%s\"", Tcl_GetString(objv[k + 1]));
            rc = TCL_ERROR;
            break;
        }
        double d = n.k == MOS_N_DBL ? n.d : n.k == MOS_N_INT ? (double)n.i : big_double(&n.b);
        long l = n.k == MOS_N_INT ? n.i : (long)d;
        if (n.k == MOS_N_BIG) { long t; l = big_cabe(&n.b, &t) ? t : (long)d; }
        mos_tcl12x_num_livra(&n);
        Tcl_Value *a = &args[k];
        memset(a, 0, sizeof *a);
        switch (v->tipos[k]) {
        case TCL_INT: a->type = TCL_INT; a->intValue = l; break;
        case TCL_WIDE_INT: a->type = TCL_WIDE_INT; a->wideValue = l; break;
        case TCL_DOUBLE: a->type = TCL_DOUBLE; a->doubleValue = d; break;
        default:
            if (n.k == MOS_N_DBL) { a->type = TCL_DOUBLE; a->doubleValue = d; }
            else { a->type = TCL_INT; a->intValue = l; a->wideValue = l; }
        }
    }
    if (rc == TCL_OK) {
        Tcl_Value r;
        memset(&r, 0, sizeof r);
        rc = v->proc(v->cd, in, args, &r);
        if (rc == TCL_OK) {
            if (r.type == TCL_DOUBLE) rc = mf_resultado_dbl(in, r.doubleValue, 1);
            else if (r.type == TCL_WIDE_INT) Tcl_SetObjResult(in, Tcl_NewWideIntObj(r.wideValue));
            else Tcl_SetObjResult(in, Tcl_NewLongObj(r.intValue));
        }
    }
    if (args != pilha) Tcl_Free((char *)args);
    return rc;
}
static void garante_ns(Tcl_Interp *in) {
    if (!Tcl_FindNamespace(in, "::tcl::mathfunc", 0, 0)) {
        if (!Tcl_FindNamespace(in, "::tcl", 0, 0)) Tcl_CreateNamespace(in, "::tcl", 0, 0);
        Tcl_CreateNamespace(in, "::tcl::mathfunc", 0, 0);
    }
}
void Tcl_CreateMathFunc(Tcl_Interp *interp, const char *name, int numArgs, Tcl_ValueType *argTypes, Tcl_MathProc *proc,
                        ClientData clientData) {
    velha_t *v = (velha_t *)Tcl_Alloc(sizeof *v);
    v->nargs = numArgs < 0 ? 0 : numArgs;
    v->tipos = (Tcl_ValueType *)Tcl_Alloc((unsigned)(v->nargs ? v->nargs : 1) * sizeof(Tcl_ValueType));
    for (int k = 0; k < v->nargs; k++) v->tipos[k] = argTypes ? argTypes[k] : TCL_EITHER;
    v->proc = proc; v->cd = clientData;
    garante_ns(interp);
    Tcl_Obj *n = Tcl_NewStringObj("::tcl::mathfunc::", -1);
    Tcl_AppendToObj(n, name, -1);
    Tcl_IncrRefCount(n);
    Tcl_CreateObjCommand(interp, Tcl_GetString(n), velha_cmd, v, velha_livra);
    Tcl_DecrRefCount(n);
}
int Tcl_GetMathFuncInfo(Tcl_Interp *interp, const char *name, int *numArgsPtr, Tcl_ValueType **argTypesPtr,
                        Tcl_MathProc **procPtr, ClientData *clientDataPtr) {
    Tcl_Obj *n = Tcl_NewStringObj("::tcl::mathfunc::", -1);
    Tcl_AppendToObj(n, name, -1);
    Tcl_IncrRefCount(n);
    Tcl_CmdInfo ci;
    int ok = Tcl_GetCommandInfo(interp, Tcl_GetString(n), &ci);
    Tcl_DecrRefCount(n);
    if (!ok) {
        mos_tcl12x_erro(interp, "unknown math function \"%s\"", name);
        Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "MATHFUNC", name, (char *)0);
        *numArgsPtr = -1; *argTypesPtr = 0; *procPtr = 0; *clientDataPtr = 0;
        return TCL_ERROR;
    }
    if (ci.objProc == velha_cmd) {
        velha_t *v = (velha_t *)ci.objClientData;
        *numArgsPtr = v->nargs;
        *argTypesPtr = (Tcl_ValueType *)Tcl_Alloc((unsigned)(v->nargs ? v->nargs : 1) * sizeof(Tcl_ValueType));
        memcpy(*argTypesPtr, v->tipos, (size_t)v->nargs * sizeof(Tcl_ValueType));
        *procPtr = v->proc; *clientDataPtr = v->cd;
    } else { *numArgsPtr = -1; *argTypesPtr = 0; *procPtr = 0; *clientDataPtr = 0; }
    return TCL_OK;
}
Tcl_Obj *Tcl_ListMathFuncs(Tcl_Interp *interp, const char *pattern) {
    Tcl_Obj *r = Tcl_NewObj();
    Tcl_InterpState st = Tcl_SaveInterpState(interp, TCL_OK);
    Tcl_Obj *cmd = Tcl_NewStringObj("::info commands ::tcl::mathfunc::", -1);
    Tcl_AppendToObj(cmd, pattern ? pattern : "*", -1);
    Tcl_IncrRefCount(cmd);
    if (Tcl_EvalObjEx(interp, cmd, TCL_EVAL_GLOBAL) == TCL_OK) {
        int n;
        Tcl_Obj **el;
        Tcl_Obj *res = Tcl_GetObjResult(interp);
        Tcl_IncrRefCount(res);
        if (Tcl_ListObjGetElements(0, res, &n, &el) == TCL_OK)
            for (int k = 0; k < n; k++) {
                const char *s = Tcl_GetString(el[k]), *c = strrchr(s, ':');
                Tcl_ListObjAppendElement(0, r, Tcl_NewStringObj(c ? c + 1 : s, -1));
            }
        Tcl_DecrRefCount(res);
    }
    Tcl_DecrRefCount(cmd);
    Tcl_RestoreInterpState(interp, st);
    return r;
}

/* ------------------------------------------------------------------ o comando expr e o registro */
static int cmd_expr(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2) { Tcl_WrongNumArgs(in, 1, objv, "arg ?arg ...?"); return TCL_ERROR; }
    Tcl_Obj *e, *r;
    if (objc == 2) e = objv[1];
    else e = Tcl_ConcatObj(objc - 1, objv + 1);
    Tcl_IncrRefCount(e);
    int rc = Tcl_ExprObj(in, e, &r);
    Tcl_DecrRefCount(e);
    if (rc == TCL_OK) { Tcl_SetObjResult(in, r); Tcl_DecrRefCount(r); }
    return rc;
}
void mos_tcl12_cmds_expr(Tcl_Interp *interp) {
    tipos();
    Tcl_CreateObjCommand(interp, "expr", cmd_expr, 0, 0);
    garante_ns(interp);
    for (int f = 0; f < F_N; f++) {
        char nome[64];
        snprintf(nome, sizeof nome, "::tcl::mathfunc::%s", g_funcs[f].nome);
        Tcl_CreateObjCommand(interp, nome, mf_cmd, (ClientData)(intptr_t)f, 0);
    }
    Tcl_CallWhenDeleted(interp, livra_estado, 0);
    mos_tcl12x_cmds_string(interp);
    mos_tcl12x_cmds_lista(interp);
    mos_tcl12x_cmds_dict(interp);
    mos_tcl12x_cmds_re(interp);
    mos_tcl12x_cmds_fmt(interp);
    mos_tcl12x_cmds_bin(interp);
}
