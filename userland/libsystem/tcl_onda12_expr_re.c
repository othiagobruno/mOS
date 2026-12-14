/*
 * mOS libSystem — Tcl 8.5 (onda 12): expressões regulares. Motor próprio do mOS sobre Tcl_UniChar (índices em
 * caracteres, como o Tcl): sintaxe ARE (\d \w \s, classes, (?: ), (?= ), (?! ), quantificadores gulosos e
 * preguiçosos, {m,n}, retro-referências, \m \M \y \Y \A \Z, opções embutidas, ***= e o modo expandido), além de
 * ERE e BRE. Casa por retrocesso; quando a expressão prefere o mais longo, procura o casamento mais longo na
 * posição mais à esquerda, como o Tcl. Tcl_RegExp*, o tipo "regexp" e os comandos regexp e regsub.
 */
#include "tcl_onda12_expr.h"

/* ------------------------------------------------------------------ árvore */
enum {
    X_CHAR = 1, X_ANY, X_SET, X_BOL, X_EOL, X_CAT, X_ALT, X_REP, X_GRP, X_LOOK, X_BREF, X_EMPTY,
    X_PAL, X_NPAL, X_IPAL, X_FPAL, X_INI, X_FIM
};
enum {
    C_DIG = 1, C_ESP = 2, C_PAL = 4, C_ALFA = 8, C_MAI = 16, C_MIN = 32, C_ALNUM = 64, C_PONT = 128, C_HEX = 256,
    C_CTRL = 512, C_IMPR = 1024, C_GRAF = 2048, C_BRANCO = 4096
};
typedef struct {
    int *faixas, nf, capf;      /* pares [de, até] */
    int classes, nclasses;      /* nclasses: as negadas (\D dentro de colchetes) */
    int neg;
} xset_t;
typedef struct xno {
    int k, c, min, max, guloso, g, neg;
    struct xno *a, *b;
    xset_t *set;
    struct xno *prox_aloc;
} xno_t;
typedef struct {
    int refs;
    xno_t *raiz, *alocados;
    int nsub, flags, longo, ancorado;
    Tcl_RegExpIndices *m;       /* último casamento: nsub + 1 */
    const char *texto;          /* do Tcl_RegExpExec, para o Tcl_RegExpRange */
    int fim_ext;
} re_t;

typedef struct {
    const Tcl_UniChar *p;
    int n, i;
    int icase, expandido, nlstop, nlanch, sintaxe;   /* sintaxe: 3 ARE, 1 ERE, 0 BRE */
    int ngrupos;
    const char *erro;
    re_t *re;
    int pref;                   /* preferência do primeiro quantificador: 1 guloso, 0 preguiçoso, -1 nenhum */
} xp_t;

static xno_t *xno(xp_t *P, int k) {
    xno_t *n = (xno_t *)Tcl_Alloc(sizeof *n);
    memset(n, 0, sizeof *n);
    n->k = k;
    n->prox_aloc = P->re->alocados;
    P->re->alocados = n;
    return n;
}
static void set_faixa(xset_t *s, int de, int ate) {
    if (s->nf == s->capf) {
        s->capf = s->capf ? s->capf * 2 : 8;
        s->faixas = (int *)Tcl_Realloc((char *)s->faixas, (unsigned)s->capf * 2 * sizeof(int));
    }
    s->faixas[2 * s->nf] = de; s->faixas[2 * s->nf + 1] = ate;
    s->nf++;
}
static xset_t *novo_set(void) { xset_t *s = (xset_t *)Tcl_Alloc(sizeof *s); memset(s, 0, sizeof *s); return s; }

static int eh_palavra(int c) { return c == '_' || Tcl_UniCharIsAlnum(c); }
static int tem_classe(int cl, int c) {
    if ((cl & C_DIG) && Tcl_UniCharIsDigit(c)) return 1;
    if ((cl & C_ESP) && Tcl_UniCharIsSpace(c)) return 1;
    if ((cl & C_PAL) && eh_palavra(c)) return 1;
    if ((cl & C_ALFA) && Tcl_UniCharIsAlpha(c)) return 1;
    if ((cl & C_MAI) && Tcl_UniCharIsUpper(c)) return 1;
    if ((cl & C_MIN) && Tcl_UniCharIsLower(c)) return 1;
    if ((cl & C_ALNUM) && Tcl_UniCharIsAlnum(c)) return 1;
    if ((cl & C_PONT) && Tcl_UniCharIsPunct(c)) return 1;
    if ((cl & C_HEX) && ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return 1;
    if ((cl & C_CTRL) && Tcl_UniCharIsControl(c)) return 1;
    if ((cl & C_IMPR) && Tcl_UniCharIsPrint(c)) return 1;
    if ((cl & C_GRAF) && Tcl_UniCharIsGraph(c)) return 1;
    if ((cl & C_BRANCO) && (c == ' ' || c == '\t')) return 1;
    return 0;
}
static int set_tem1(xset_t *s, int c) {
    for (int i = 0; i < s->nf; i++) if (c >= s->faixas[2 * i] && c <= s->faixas[2 * i + 1]) return 1;
    if (s->classes && tem_classe(s->classes, c)) return 1;
    for (int b = 1; b <= C_BRANCO; b <<= 1) if ((s->nclasses & b) && !tem_classe(b, c)) return 1;
    return 0;
}
static int set_tem(xset_t *s, int c, int icase, int nlstop) {
    int r = set_tem1(s, c);
    if (!r && icase) r = set_tem1(s, Tcl_UniCharToLower(c)) || set_tem1(s, Tcl_UniCharToUpper(c));
    if (s->neg) { r = !r; if (nlstop && c == '\n') r = 0; }
    return r;
}

/* ------------------------------------------------------------------ análise */
static int fim(xp_t *P) { return P->i >= P->n; }
static int cur(xp_t *P) { return P->i < P->n ? P->p[P->i] : -1; }
static void pula_expandido(xp_t *P) {
    if (!P->expandido) return;
    for (;;) {
        while (!fim(P) && (cur(P) == ' ' || cur(P) == '\t' || cur(P) == '\n' || cur(P) == '\r')) P->i++;
        if (cur(P) == '#') { while (!fim(P) && cur(P) != '\n') P->i++; continue; }
        break;
    }
}
static int hexval(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static int le_hex(xp_t *P, int max) {
    int v = 0, k = 0;
    while (k < max && !fim(P) && hexval(cur(P)) >= 0) { v = v * 16 + hexval(cur(P)); P->i++; k++; }
    return k ? v : -1;
}
/* escape de caractere (fora e dentro de colchetes); -2 se não é um */
static int esc_char(xp_t *P, int c) {
    switch (c) {
    case 'a': return 7;
    case 'b': return 8;
    case 'B': return '\\';
    case 'e': return 27;
    case 'f': return 12;
    case 'n': return '\n';
    case 'r': return '\r';
    case 't': return '\t';
    case 'v': return 11;
    case '0': return 0;
    case 'x': { int v = le_hex(P, 8); return v < 0 ? -3 : v & 0xffff; }
    case 'u': { int v = le_hex(P, 4); return v < 0 ? -3 : v; }
    case 'U': { int v = le_hex(P, 8); return v < 0 ? -3 : v & 0xffff; }
    case 'c': if (fim(P)) return -3; { int x = cur(P); P->i++; return x & 31; }
    }
    return -2;
}
static int esc_classe(int c, int *neg) {
    *neg = c == 'D' || c == 'S' || c == 'W';
    switch (c) {
    case 'd': case 'D': return C_DIG;
    case 's': case 'S': return C_ESP;
    case 'w': case 'W': return C_PAL;
    }
    return 0;
}
static int nome_classe(const Tcl_UniChar *p, int n) {
    static const struct { const char *nome; int c; } t[] = {
        {"alpha", C_ALFA}, {"upper", C_MAI}, {"lower", C_MIN}, {"digit", C_DIG}, {"xdigit", C_HEX}, {"alnum", C_ALNUM},
        {"space", C_ESP}, {"blank", C_BRANCO}, {"punct", C_PONT}, {"cntrl", C_CTRL}, {"print", C_IMPR}, {"graph", C_GRAF},
        {"word", C_PAL}, {0, 0}};
    for (int i = 0; t[i].nome; i++) {
        int k = (int)strlen(t[i].nome);
        if (k != n) continue;
        int ok = 1;
        for (int j = 0; j < k && ok; j++) ok = p[j] == (Tcl_UniChar)t[i].nome[j];
        if (ok) return t[i].c;
    }
    return 0;
}
static xno_t *le_colchetes(xp_t *P) {
    xno_t *no = xno(P, X_SET);
    xset_t *s = no->set = novo_set();
    if (cur(P) == '^') { s->neg = 1; P->i++; }
    int primeiro = 1;
    for (;;) {
        if (fim(P)) { P->erro = "brackets [] not balanced"; return 0; }
        int c = cur(P);
        if (c == ']' && !primeiro) { P->i++; break; }
        primeiro = 0;
        int de;
        if (c == '[' && P->i + 1 < P->n && (P->p[P->i + 1] == ':' || P->p[P->i + 1] == '.' || P->p[P->i + 1] == '=')) {
            int tipo = P->p[P->i + 1], ini = P->i + 2, j = ini;
            while (j + 1 < P->n && !(P->p[j] == tipo && P->p[j + 1] == ']')) j++;
            if (j + 1 >= P->n) { P->erro = "brackets [] not balanced"; return 0; }
            P->i = j + 2;
            if (tipo == ':') {
                int cl = nome_classe(P->p + ini, j - ini);
                if (!cl) { P->erro = "invalid character class"; return 0; }
                s->classes |= cl;
                continue;
            }
            if (j - ini != 1) { P->erro = "invalid collating element"; return 0; }
            de = P->p[ini];
        } else if (c == '\\' && P->sintaxe == 3) {
            P->i++;
            if (fim(P)) { P->erro = "invalid escape \\ sequence"; return 0; }
            int e = cur(P), neg;
            P->i++;
            int cl = esc_classe(e, &neg);
            if (cl) { if (neg) s->nclasses |= cl; else s->classes |= cl; continue; }
            de = esc_char(P, e);
            if (de == -3) { P->erro = "invalid escape \\ sequence"; return 0; }
            if (de == -2) {
                if (Tcl_UniCharIsAlnum(e)) { P->erro = "invalid escape \\ sequence"; return 0; }
                de = e;
            }
        } else { de = c; P->i++; }
        int ate = de;
        if (cur(P) == '-' && P->i + 1 < P->n && P->p[P->i + 1] != ']') {
            P->i++;
            ate = cur(P);
            P->i++;
            if (ate == '\\' && P->sintaxe == 3 && !fim(P)) {
                int e = cur(P);
                P->i++;
                ate = esc_char(P, e);
                if (ate < 0) ate = e;
            } else if (ate == '[' && cur(P) == '.' ) {
                int ini = P->i + 1;
                if (ini + 1 < P->n && P->p[ini + 1] == '.' && ini + 2 < P->n && P->p[ini + 2] == ']') { ate = P->p[ini]; P->i = ini + 3; }
            }
            if (ate < de) { P->erro = "invalid character range"; return 0; }
        }
        set_faixa(s, de, ate);
        if (P->icase)
            for (int x = de; x <= ate && x - de < 512; x++) {
                int l = Tcl_UniCharToLower(x), u = Tcl_UniCharToUpper(x);
                if (l != x) set_faixa(s, l, l);
                if (u != x) set_faixa(s, u, u);
            }
    }
    return no;
}
static xno_t *le_alt(xp_t *P, int prof);
static xno_t *char_no(xp_t *P, int c) { xno_t *n = xno(P, X_CHAR); n->c = c; return n; }
static xno_t *classe_no(xp_t *P, int cl, int neg) {
    xno_t *n = xno(P, X_SET);
    n->set = novo_set();
    n->set->classes = cl;
    n->set->neg = neg;
    return n;
}
static xno_t *le_atomo(xp_t *P, int prof) {
    int c = cur(P);
    if (P->sintaxe == 0) {                       /* BRE: \( \) e \{ \} são os operadores */
        if (c == '\\' && P->i + 1 < P->n && P->p[P->i + 1] == '(') {
            P->i += 2;
            int g = ++P->ngrupos;
            xno_t *in = le_alt(P, prof + 1);
            if (!in) return 0;
            if (!(cur(P) == '\\' && P->i + 1 < P->n && P->p[P->i + 1] == ')')) { P->erro = "parentheses () not balanced"; return 0; }
            P->i += 2;
            xno_t *n = xno(P, X_GRP); n->g = g; n->a = in;
            return n;
        }
        if (c == '\\' && P->i + 1 < P->n && P->p[P->i + 1] >= '1' && P->p[P->i + 1] <= '9') {
            int g = P->p[P->i + 1] - '0';
            P->i += 2;
            if (g > P->ngrupos) { P->erro = "invalid backreference number"; return 0; }
            xno_t *n = xno(P, X_BREF); n->g = g;
            return n;
        }
        if (c == '\\' && P->i + 1 < P->n) { P->i += 2; return char_no(P, P->p[P->i - 1]); }
        P->i++;
        if (c == '.') return xno(P, X_ANY);
        if (c == '[') return le_colchetes(P);
        if (c == '^') return xno(P, X_BOL);
        if (c == '$') return xno(P, X_EOL);
        return char_no(P, c);
    }
    if (c == '(') {
        P->i++;
        int tipo = 0;                             /* 0 captura, 1 sem captura, 2 lookahead, 3 lookahead negado */
        if (P->sintaxe == 3 && cur(P) == '?') {
            int d = P->i + 1 < P->n ? P->p[P->i + 1] : -1;
            if (d == ':') tipo = 1; else if (d == '=') tipo = 2; else if (d == '!') tipo = 3;
            else { P->erro = "invalid embedded option"; return 0; }
            P->i += 2;
        }
        int g = tipo == 0 ? ++P->ngrupos : 0;
        xno_t *in = le_alt(P, prof + 1);
        if (!in) return 0;
        if (cur(P) != ')') { P->erro = "parentheses () not balanced"; return 0; }
        P->i++;
        if (tipo == 1) {
            xno_t *n = xno(P, X_CAT);                /* invólucro: o quantificador pega o grupo inteiro */
            n->a = in; n->b = xno(P, X_EMPTY);
            return n;
        }
        if (tipo >= 2) { xno_t *n = xno(P, X_LOOK); n->a = in; n->neg = tipo == 3; return n; }
        xno_t *n = xno(P, X_GRP); n->g = g; n->a = in;
        return n;
    }
    if (c == '*' || c == '+' || c == '?' || (c == '{' && P->sintaxe == 3)) { P->erro = "quantifier operand invalid"; return 0; }
    P->i++;
    if (c == '.') return xno(P, X_ANY);
    if (c == '[') return le_colchetes(P);
    if (c == '^') return xno(P, X_BOL);
    if (c == '$') return xno(P, X_EOL);
    if (c == '\\') {
        if (fim(P)) { P->erro = "invalid escape \\ sequence"; return 0; }
        int e = cur(P), neg;
        P->i++;
        if (P->sintaxe == 3) {
            int cl = esc_classe(e, &neg);
            if (cl) return classe_no(P, cl, neg);
            switch (e) {
            case 'm': return xno(P, X_IPAL);
            case 'M': return xno(P, X_FPAL);
            case 'y': return xno(P, X_PAL);
            case 'Y': return xno(P, X_NPAL);
            case 'A': return xno(P, X_INI);
            case 'Z': return xno(P, X_FIM);
            }
        }
        if (e >= '1' && e <= '9') {
            int g = e - '0';
            while (!fim(P) && cur(P) >= '0' && cur(P) <= '9' && g * 10 + (cur(P) - '0') <= P->ngrupos) { g = g * 10 + (cur(P) - '0'); P->i++; }
            if (g > P->ngrupos) { P->erro = "invalid backreference number"; return 0; }
            xno_t *n = xno(P, X_BREF); n->g = g;
            return n;
        }
        int v = P->sintaxe == 3 ? esc_char(P, e) : -2;
        if (v == -3) { P->erro = "invalid escape \\ sequence"; return 0; }
        if (v == -2) {
            if (P->sintaxe == 3 && Tcl_UniCharIsAlnum(e)) { P->erro = "invalid escape \\ sequence"; return 0; }
            v = e;
        }
        return char_no(P, v);
    }
    return char_no(P, c);
}
static int le_numero(xp_t *P) {
    int v = -1;
    while (!fim(P) && cur(P) >= '0' && cur(P) <= '9') { v = (v < 0 ? 0 : v * 10) + (cur(P) - '0'); if (v > 100000) v = 100000; P->i++; }
    return v;
}
static xno_t *le_peca(xp_t *P, int prof) {
    xno_t *a = le_atomo(P, prof);
    if (!a) return 0;
    pula_expandido(P);
    int c = cur(P), mn, mx;
    int bre_chave = P->sintaxe == 0 && c == '\\' && P->i + 1 < P->n && P->p[P->i + 1] == '{';
    if (c == '*') { mn = 0; mx = -1; P->i++; }
    else if (P->sintaxe && c == '+') { mn = 1; mx = -1; P->i++; }
    else if (P->sintaxe && c == '?') { mn = 0; mx = 1; P->i++; }
    else if ((P->sintaxe && c == '{') || bre_chave) {
        P->i += bre_chave ? 2 : 1;
        mn = le_numero(P);
        if (mn < 0) { P->erro = "invalid repetition count(s)"; return 0; }
        mx = mn;
        if (cur(P) == ',') { P->i++; mx = le_numero(P); }
        if (bre_chave) { if (cur(P) != '\\') { P->erro = "braces {} not balanced"; return 0; } P->i++; }
        if (cur(P) != '}') { P->erro = "braces {} not balanced"; return 0; }
        P->i++;
        if (mn > 255 || mx > 255 || (mx >= 0 && mx < mn)) { P->erro = "invalid repetition count(s)"; return 0; }
    } else return a;
    int guloso = 1;
    if (P->sintaxe == 3 && cur(P) == '?') { guloso = 0; P->i++; }
    if (P->pref < 0) P->pref = guloso;
    if (a->k == X_LOOK || a->k == X_BOL || a->k == X_EOL) { P->erro = "quantifier operand invalid"; return 0; }
    pula_expandido(P);
    c = cur(P);
    if (c == '*' || (P->sintaxe && (c == '+' || c == '?' || c == '{'))) { P->erro = "quantifier operand invalid"; return 0; }
    xno_t *r = xno(P, X_REP);
    r->a = a; r->min = mn; r->max = mx; r->guloso = guloso;
    return r;
}
static int fim_ramo(xp_t *P) {
    if (fim(P)) return 1;
    int c = cur(P);
    if (P->sintaxe == 0) return c == '\\' && P->i + 1 < P->n && P->p[P->i + 1] == ')';
    return c == '|' || c == ')';
}
static xno_t *le_ramo(xp_t *P, int prof) {
    xno_t *seq = 0;
    pula_expandido(P);
    while (!fim_ramo(P)) {
        xno_t *x = le_peca(P, prof);
        if (!x) return 0;
        if (!seq) seq = x;
        else { xno_t *c = xno(P, X_CAT); c->a = seq; c->b = x; seq = c; }
        pula_expandido(P);
    }
    return seq ? seq : xno(P, X_EMPTY);
}
static xno_t *le_alt(xp_t *P, int prof) {
    if (prof > 200) { P->erro = "expression too complex"; return 0; }
    xno_t *a = le_ramo(P, prof);
    if (!a) return 0;
    while (P->sintaxe && cur(P) == '|') {
        P->i++;
        xno_t *b = le_ramo(P, prof);
        if (!b) return 0;
        xno_t *n = xno(P, X_ALT); n->a = a; n->b = b;
        a = n;
    }
    if (prof == 0 && !fim(P)) { P->erro = "parentheses () not balanced"; return 0; }
    return a;
}

static void re_livra(re_t *re) {
    for (xno_t *n = re->alocados, *p; n; n = p) {
        p = n->prox_aloc;
        if (n->set) { if (n->set->faixas) Tcl_Free((char *)n->set->faixas); Tcl_Free((char *)n->set); }
        Tcl_Free((char *)n);
    }
    if (re->m) Tcl_Free((char *)re->m);
    Tcl_Free((char *)re);
}
void mos_tcl12x_re_solta(void *p) { re_t *re = (re_t *)p; if (re && --re->refs <= 0) re_livra(re); }

static int ancora_inicio(xno_t *n) {
    while (n && (n->k == X_CAT || n->k == X_GRP)) n = n->a;
    return n && (n->k == X_INI);
}
/* compila o padrão (texto UTF-8 de n bytes) */
static re_t *compila(Tcl_Interp *interp, const char *pat, int n, int flags) {
    int nc = Tcl_NumUtfChars(pat, n);
    Tcl_UniChar *u = (Tcl_UniChar *)Tcl_Alloc((unsigned)(nc + 1) * sizeof(Tcl_UniChar));
    const char *q = pat;
    for (int i = 0; i < nc; i++) q += Tcl_UtfToUniChar(q, &u[i]);
    re_t *re = (re_t *)Tcl_Alloc(sizeof *re);
    memset(re, 0, sizeof *re);
    re->refs = 1;
    re->flags = flags;
    xp_t P;
    memset(&P, 0, sizeof P);
    P.p = u; P.n = nc; P.re = re; P.pref = -1;
    P.sintaxe = (flags & TCL_REG_ADVANCED) == TCL_REG_ADVANCED ? 3 : (flags & TCL_REG_EXTENDED) ? 1 : 0;
    P.icase = (flags & TCL_REG_NOCASE) != 0;
    P.expandido = (flags & TCL_REG_EXPANDED) != 0;
    P.nlstop = (flags & TCL_REG_NLSTOP) != 0;
    P.nlanch = (flags & TCL_REG_NLANCH) != 0;
    int literal = (flags & TCL_REG_QUOTE) != 0;
    /* diretores ***= e ***: e as opções embutidas (?xyz) */
    if (nc >= 4 && u[0] == '*' && u[1] == '*' && u[2] == '*') {
        if (u[3] == '=') { literal = 1; P.i = 4; }
        else if (u[3] == ':') { P.sintaxe = 3; P.i = 4; }
    }
    if (!literal && P.sintaxe == 3 && P.i + 1 < nc && u[P.i] == '(' && u[P.i + 1] == '?') {
        int j = P.i + 2, ok = 1;
        int salva_icase = P.icase, salva_exp = P.expandido;
        for (; j < nc && u[j] != ')'; j++) {
            switch (u[j]) {
            case 'b': P.sintaxe = 0; break;
            case 'c': P.icase = 0; break;
            case 'e': P.sintaxe = 1; break;
            case 'i': P.icase = 1; break;
            case 'm': case 'n': P.nlstop = P.nlanch = 1; break;
            case 'p': P.nlstop = 1; P.nlanch = 0; break;
            case 'q': literal = 1; break;
            case 's': P.nlstop = P.nlanch = 0; break;
            case 't': P.expandido = 0; break;
            case 'w': P.nlanch = 1; P.nlstop = 0; break;
            case 'x': P.expandido = 1; break;
            default: ok = 0; break;
            }
            if (!ok) break;
        }
        if (ok && j < nc) P.i = j + 1;                /* (?:...), (?=...) etc. não entram aqui: ':' não é opção */
        else { P.icase = salva_icase; P.expandido = salva_exp; }
    }
    xno_t *raiz;
    if (literal) {
        raiz = xno(&P, X_EMPTY);
        for (int i = P.i; i < nc; i++) { xno_t *c = xno(&P, X_CAT); c->a = raiz; c->b = char_no(&P, u[i]); raiz = c; }
        P.i = nc;
    } else raiz = le_alt(&P, 0);
    Tcl_Free((char *)u);
    if (!raiz) {
        if (interp) {
            Tcl_Obj *m = Tcl_NewStringObj("couldn't compile regular expression pattern: ", -1);
            Tcl_AppendToObj(m, P.erro ? P.erro : "invalid argument to regex routine", -1);
            Tcl_SetObjResult(interp, m);
            Tcl_SetErrorCode(interp, "REGEXP", "COMPILE", P.erro ? P.erro : "invalid", (char *)0);
        }
        re_livra(re);
        return 0;
    }
    re->raiz = raiz;
    re->nsub = P.ngrupos;
    re->longo = P.pref != 0;
    re->ancorado = ancora_inicio(raiz);
    re->flags = (flags & ~(TCL_REG_NOCASE | TCL_REG_NLSTOP | TCL_REG_NLANCH)) | (P.icase ? TCL_REG_NOCASE : 0) |
                (P.nlstop ? TCL_REG_NLSTOP : 0) | (P.nlanch ? TCL_REG_NLANCH : 0);
    re->m = (Tcl_RegExpIndices *)Tcl_Alloc((unsigned)(re->nsub + 1) * sizeof(Tcl_RegExpIndices));
    for (int i = 0; i <= re->nsub; i++) re->m[i].start = re->m[i].end = -1;
    return re;
}

/* ------------------------------------------------------------------ casamento */
typedef struct mt {
    const Tcl_UniChar *s;
    int n, icase, nlstop, nlanch, notbol, noteol;
    int *cap, ncap;
    long passos, teto;
    int longo, melhor, *melhor_cap, estourou;
} mt_t;
typedef int (*kont)(mt_t *M, int pos, void *ctx);
static int casa(mt_t *M, xno_t *n, int pos, kont k, void *ctx);
static int igual(mt_t *M, int a, int b) {
    if (a == b) return 1;
    return M->icase && Tcl_UniCharToLower(a) == Tcl_UniCharToLower(b);
}
static int um_char(mt_t *M, xno_t *n, int pos) {
    if (pos >= M->n) return 0;
    int c = M->s[pos];
    switch (n->k) {
    case X_CHAR: return igual(M, c, n->c);
    case X_ANY: return !(M->nlstop && c == '\n');
    case X_SET: return set_tem(n->set, c, M->icase, M->nlstop);
    }
    return 0;
}
typedef struct { xno_t *n; kont k; void *ctx; } kcat_t;
static int k_cat(mt_t *M, int pos, void *c) { kcat_t *x = (kcat_t *)c; return casa(M, x->n, pos, x->k, x->ctx); }
typedef struct { xno_t *n; int cont, ultimo; kont k; void *ctx; } krep_t;
static int rep_tenta(mt_t *M, krep_t *x, int pos);
static int k_rep(mt_t *M, int pos, void *c) {
    krep_t *x = (krep_t *)c;
    if (pos == x->ultimo && x->cont >= x->n->min) return 0;      /* volta vazia: não repete */
    krep_t y = *x;
    y.cont++; y.ultimo = pos;
    return rep_tenta(M, &y, pos);
}
static int rep_tenta(mt_t *M, krep_t *x, int pos) {
    int pode_mais = x->n->max < 0 || x->cont < x->n->max;
    if (x->n->guloso) {
        if (pode_mais && casa(M, x->n->a, pos, k_rep, x)) return 1;
        return x->cont >= x->n->min && x->k(M, pos, x->ctx);
    }
    if (x->cont >= x->n->min && x->k(M, pos, x->ctx)) return 1;
    return pode_mais && casa(M, x->n->a, pos, k_rep, x);
}
typedef struct { int g, ini; kont k; void *ctx; } kgrp_t;
static int k_grp(mt_t *M, int pos, void *c) {
    kgrp_t *x = (kgrp_t *)c;
    int a = -1, b = -1;
    if (x->g < M->ncap) { a = M->cap[2 * x->g]; b = M->cap[2 * x->g + 1]; M->cap[2 * x->g] = x->ini; M->cap[2 * x->g + 1] = pos; }
    if (x->k(M, pos, x->ctx)) return 1;
    if (x->g < M->ncap) { M->cap[2 * x->g] = a; M->cap[2 * x->g + 1] = b; }
    return 0;
}
static int k_sim(mt_t *M, int pos, void *c) { (void)M; (void)pos; (void)c; return 1; }
static int palavra_em(mt_t *M, int pos) { return pos >= 0 && pos < M->n && eh_palavra(M->s[pos]); }

static int casa(mt_t *M, xno_t *n, int pos, kont k, void *ctx) {
    if (++M->passos > M->teto) { M->estourou = 1; return 0; }
    if (M->estourou) return 0;
    switch (n->k) {
    case X_EMPTY: return k(M, pos, ctx);
    case X_CHAR: case X_ANY: case X_SET: return um_char(M, n, pos) && k(M, pos + 1, ctx);
    case X_BOL: return ((pos == 0 && !M->notbol) || (M->nlanch && pos > 0 && M->s[pos - 1] == '\n')) && k(M, pos, ctx);
    case X_EOL: return ((pos == M->n && !M->noteol) || (M->nlanch && pos < M->n && M->s[pos] == '\n')) && k(M, pos, ctx);
    case X_INI: return pos == 0 && k(M, pos, ctx);
    case X_FIM: return pos == M->n && k(M, pos, ctx);
    case X_PAL: return palavra_em(M, pos - 1) != palavra_em(M, pos) && k(M, pos, ctx);
    case X_NPAL: return palavra_em(M, pos - 1) == palavra_em(M, pos) && k(M, pos, ctx);
    case X_IPAL: return !palavra_em(M, pos - 1) && palavra_em(M, pos) && k(M, pos, ctx);
    case X_FPAL: return palavra_em(M, pos - 1) && !palavra_em(M, pos) && k(M, pos, ctx);
    case X_CAT: { kcat_t x = {n->b, k, ctx}; return casa(M, n->a, pos, k_cat, &x); }
    case X_ALT: return casa(M, n->a, pos, k, ctx) || casa(M, n->b, pos, k, ctx);
    case X_GRP: { kgrp_t x = {n->g, pos, k, ctx}; return casa(M, n->a, pos, k_grp, &x); }
    case X_LOOK: {
        int r = casa(M, n->a, pos, k_sim, 0);
        return r != n->neg && k(M, pos, ctx);
    }
    case X_BREF: {
        int a = n->g < M->ncap ? M->cap[2 * n->g] : -1, b = n->g < M->ncap ? M->cap[2 * n->g + 1] : -1;
        if (a < 0) return 0;
        int len = b - a;
        if (M->n - pos < len) return 0;
        for (int i = 0; i < len; i++) if (!igual(M, M->s[pos + i], M->s[a + i])) return 0;
        return k(M, pos + len, ctx);
    }
    case X_REP: {
        xno_t *a = n->a;
        if (a->k == X_CHAR || a->k == X_ANY || a->k == X_SET) {
            /* um caractere por volta: conta de uma vez, sem recursão por caractere */
            int lim = n->max < 0 ? M->n - pos : n->max, j = 0;
            while (j < lim && um_char(M, a, pos + j)) j++;
            if (j < n->min) return 0;
            if (n->guloso) { for (int t = j; t >= n->min; t--) { if (k(M, pos + t, ctx)) return 1; if (M->estourou) return 0; } }
            else for (int t = n->min; t <= j; t++) { if (k(M, pos + t, ctx)) return 1; if (M->estourou) return 0; }
            return 0;
        }
        krep_t x = {n, 0, -1, k, ctx};
        return rep_tenta(M, &x, pos);
    }
    }
    return 0;
}
static int k_final(mt_t *M, int pos, void *c) {
    (void)c;
    if (!M->longo) { M->melhor = pos; memcpy(M->melhor_cap, M->cap, (size_t)M->ncap * 2 * sizeof(int)); return 1; }
    if (pos > M->melhor) { M->melhor = pos; memcpy(M->melhor_cap, M->cap, (size_t)M->ncap * 2 * sizeof(int)); }
    if (pos == M->n) return 1;                       /* não há como ser mais longo */
    if (M->passos > 200000) return 1;                /* busca exaustiva cara: fica com o melhor até aqui */
    return 0;
}
/* procura em s[0..n) a partir de "de"; devolve 1 e preenche re->m com índices relativos a s */
static int executa(re_t *re, const Tcl_UniChar *s, int n, int de, int eflags) {
    int ncap = re->nsub + 1;
    int pilha[64], *cap = ncap * 4 <= 64 ? pilha : (int *)Tcl_Alloc((unsigned)ncap * 4 * sizeof(int));
    mt_t M;
    memset(&M, 0, sizeof M);
    M.s = s; M.n = n;
    M.icase = (re->flags & TCL_REG_NOCASE) != 0;
    M.nlstop = (re->flags & TCL_REG_NLSTOP) != 0;
    M.nlanch = (re->flags & TCL_REG_NLANCH) != 0;
    M.notbol = (eflags & TCL_REG_NOTBOL) != 0;
    M.noteol = (eflags & TCL_REG_NOTEOL) != 0;
    M.cap = cap; M.melhor_cap = cap + ncap * 2; M.ncap = ncap;
    M.longo = re->longo;
    int achou = 0;
    for (int ini = de; ini <= n; ini++) {
        for (int i = 0; i < ncap * 2; i++) cap[i] = -1;
        M.melhor = -1; M.passos = 0; M.teto = 4000000; M.estourou = 0;
        casa(&M, re->raiz, ini, k_final, 0);
        if (M.melhor >= 0) {
            achou = 1;
            M.melhor_cap[0] = ini; M.melhor_cap[1] = M.melhor;
            break;
        }
        if (re->ancorado) break;
    }
    if (achou)
        for (int i = 0; i < ncap; i++) {
            re->m[i].start = M.melhor_cap[2 * i];
            re->m[i].end = M.melhor_cap[2 * i + 1];
            if (re->m[i].start < 0) re->m[i].end = -1;
        }
    else for (int i = 0; i < ncap; i++) re->m[i].start = re->m[i].end = -1;
    re->fim_ext = n;
    if (cap != pilha) Tcl_Free((char *)cap);
    return achou;
}

/* ------------------------------------------------------------------ tipo "regexp" */
static void rt_livra(Tcl_Obj *o) { mos_tcl12x_re_solta(o->internalRep.otherValuePtr); o->internalRep.otherValuePtr = 0; }
static void rt_dup(Tcl_Obj *s, Tcl_Obj *d) {
    re_t *re = (re_t *)s->internalRep.otherValuePtr;
    re->refs++;
    d->internalRep.otherValuePtr = re;
    d->typePtr = s->typePtr;
}
static int rt_de(Tcl_Interp *interp, Tcl_Obj *o) { return Tcl_GetRegExpFromObj(interp, o, TCL_REG_ADVANCED) ? TCL_OK : TCL_ERROR; }
static Tcl_ObjType g_tipo_re = {"regexp", rt_livra, rt_dup, 0, rt_de};
static int g_re_reg;
static void tipo_re(void) { if (!g_re_reg) { g_re_reg = 1; Tcl_RegisterObjType(&g_tipo_re); } }

Tcl_RegExp Tcl_GetRegExpFromObj(Tcl_Interp *interp, Tcl_Obj *o, int flags) {
    tipo_re();
    if (o->typePtr == &g_tipo_re) {
        re_t *re = (re_t *)o->internalRep.otherValuePtr;
        if ((re->flags & ~(TCL_REG_NOCASE | TCL_REG_NLSTOP | TCL_REG_NLANCH)) == (flags & ~(TCL_REG_NOCASE | TCL_REG_NLSTOP | TCL_REG_NLANCH)) &&
            (re->flags & (TCL_REG_NOCASE | TCL_REG_NLSTOP | TCL_REG_NLANCH)) == (flags & (TCL_REG_NOCASE | TCL_REG_NLSTOP | TCL_REG_NLANCH)))
            return (Tcl_RegExp)re;
    }
    int n;
    const char *s = Tcl_GetStringFromObj(o, &n);
    re_t *re = compila(interp, s, n, flags);
    if (!re) return 0;
    if (o->typePtr && o->typePtr->freeIntRepProc) o->typePtr->freeIntRepProc(o);
    o->internalRep.otherValuePtr = re;
    o->typePtr = &g_tipo_re;
    return (Tcl_RegExp)re;
}
Tcl_RegExp Tcl_RegExpCompile(Tcl_Interp *interp, const char *pat) {
    mos_tcl12x_estado *e = interp ? mos_tcl12x_estado_de(interp) : 0;
    if (e)
        for (int i = 0; i < MOS_RE_CACHE; i++)
            if (e->re_pat[i] && !strcmp(e->re_pat[i], pat)) {
                /* sobe para a frente do cache */
                char *p = e->re_pat[i];
                void *r = e->re_re[i];
                for (int j = i; j > 0; j--) { e->re_pat[j] = e->re_pat[j - 1]; e->re_re[j] = e->re_re[j - 1]; }
                e->re_pat[0] = p; e->re_re[0] = r;
                return (Tcl_RegExp)r;
            }
    re_t *re = compila(interp, pat, (int)strlen(pat), TCL_REG_ADVANCED);
    if (!re || !e) return (Tcl_RegExp)re;
    if (e->re_pat[MOS_RE_CACHE - 1]) { Tcl_Free(e->re_pat[MOS_RE_CACHE - 1]); mos_tcl12x_re_solta(e->re_re[MOS_RE_CACHE - 1]); }
    for (int j = MOS_RE_CACHE - 1; j > 0; j--) { e->re_pat[j] = e->re_pat[j - 1]; e->re_re[j] = e->re_re[j - 1]; }
    size_t n = strlen(pat);
    e->re_pat[0] = Tcl_Alloc((unsigned)n + 1);
    memcpy(e->re_pat[0], pat, n + 1);
    e->re_re[0] = re;
    return (Tcl_RegExp)re;
}
/* texto UTF-8 para Tcl_UniChar */
static Tcl_UniChar *para_uni(const char *s, int nbytes, int *n) {
    int nc = Tcl_NumUtfChars(s, nbytes);
    Tcl_UniChar *u = (Tcl_UniChar *)Tcl_Alloc((unsigned)(nc + 1) * sizeof(Tcl_UniChar));
    for (int i = 0; i < nc; i++) s += Tcl_UtfToUniChar(s, &u[i]);
    u[nc] = 0;
    *n = nc;
    return u;
}
int Tcl_RegExpExec(Tcl_Interp *interp, Tcl_RegExp r, const char *text, const char *start) {
    (void)interp;
    re_t *re = (re_t *)r;
    int n;
    Tcl_UniChar *u = para_uni(text, -1, &n);
    int ok = executa(re, u, n, 0, text > start ? TCL_REG_NOTBOL : 0);
    Tcl_Free((char *)u);
    re->texto = text;
    return ok;
}
void Tcl_RegExpRange(Tcl_RegExp r, int index, const char **ini, const char **fimp) {
    re_t *re = (re_t *)r;
    if (index < 0 || index > re->nsub || !re->texto || re->m[index].start < 0) { *ini = *fimp = 0; return; }
    *ini = Tcl_UtfAtIndex(re->texto, re->m[index].start);
    *fimp = Tcl_UtfAtIndex(re->texto, re->m[index].end);
}
int Tcl_RegExpMatch(Tcl_Interp *interp, const char *text, const char *pat) {
    Tcl_RegExp re = Tcl_RegExpCompile(interp, pat);
    if (!re) return -1;
    return Tcl_RegExpExec(interp, re, text, text);
}
int Tcl_RegExpExecObj(Tcl_Interp *interp, Tcl_RegExp r, Tcl_Obj *texto, int offset, int nmatches, int flags) {
    (void)interp; (void)nmatches;
    re_t *re = (re_t *)r;
    re->refs++;                                       /* o texto pode ser o próprio objeto do padrão */
    int n;
    Tcl_UniChar *u = Tcl_GetUnicodeFromObj(texto, &n);
    if (offset > n) offset = n;
    if (offset < 0) offset = 0;
    int ok = executa(re, u + offset, n - offset, 0, flags);
    re->texto = 0;
    if (re->refs == 1) { re->refs = 0; re_livra(re); return ok; }
    re->refs--;
    return ok;
}
void Tcl_RegExpGetInfo(Tcl_RegExp r, Tcl_RegExpInfo *info) {
    re_t *re = (re_t *)r;
    info->nsubs = re->nsub;
    info->matches = re->m;
    info->extendStart = re->m[0].start >= 0 ? re->m[0].start : re->fim_ext;
}
int Tcl_RegExpMatchObj(Tcl_Interp *interp, Tcl_Obj *texto, Tcl_Obj *pat) {
    Tcl_RegExp re = Tcl_GetRegExpFromObj(interp, pat, TCL_REG_ADVANCED | TCL_REG_NOSUB);
    if (!re) return -1;
    return Tcl_RegExpExecObj(interp, re, texto, 0, 0, 0);
}

/* ================================================================== regexp e regsub */
static int indice_start(Tcl_Interp *in, Tcl_Obj *o, int n, int *r) {
    int i;
    if (mos_tcl12x_indice(in, o, n, &i) != TCL_OK) return TCL_ERROR;   /* "end" = comprimento */
    if (i < 0) i = 0;
    if (i > n) i = n;
    *r = i;
    return TCL_OK;
}
static const char *const g_op_regexp[] = {
    "-all", "-about", "-indices", "-inline", "-expanded", "-line", "-linestop", "-lineanchor", "-nocase", "-start", "--", 0
};
enum { R_ALL, R_ABOUT, R_INDICES, R_INLINE, R_EXPANDED, R_LINE, R_LINESTOP, R_LINEANCHOR, R_NOCASE, R_START, R_FIM };

static int cmd_regexp(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    int todos = 0, sobre = 0, indices = 0, inline_ = 0, flags = TCL_REG_ADVANCED, i = 1;
    Tcl_Obj *start = 0;
    for (; i < objc; i++) {
        const char *s = Tcl_GetString(objv[i]);
        if (s[0] != '-') break;
        int op;
        if (mos_tcl12x_opcao(in, objv[i], g_op_regexp, "switch", &op) != TCL_OK) return TCL_ERROR;
        if (op == R_FIM) { i++; break; }
        switch (op) {
        case R_ALL: todos = 1; break;
        case R_ABOUT: sobre = 1; break;
        case R_INDICES: indices = 1; break;
        case R_INLINE: inline_ = 1; break;
        case R_EXPANDED: flags |= TCL_REG_EXPANDED; break;
        case R_LINE: flags |= TCL_REG_NEWLINE; break;
        case R_LINESTOP: flags |= TCL_REG_NLSTOP; break;
        case R_LINEANCHOR: flags |= TCL_REG_NLANCH; break;
        case R_NOCASE: flags |= TCL_REG_NOCASE; break;
        case R_START:
            if (++i >= objc) goto uso;
            start = objv[i];
            break;
        }
    }
    if (sobre) {
        if (objc - i < 1) goto uso;
        Tcl_RegExp r = Tcl_GetRegExpFromObj(in, objv[i], flags);
        if (!r) return TCL_ERROR;
        Tcl_Obj *l = Tcl_NewListObj(0, 0);
        Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(((re_t *)r)->nsub));
        Tcl_ListObjAppendElement(0, l, Tcl_NewObj());
        Tcl_SetObjResult(in, l);
        return TCL_OK;
    }
    if (objc - i < 2) goto uso;
    if (inline_ && objc - i > 2) {
        mos_tcl12x_erro(in, "regexp match variables not allowed when using -inline");
        return TCL_ERROR;
    }
    Tcl_Obj *pat = objv[i], *texto = objv[i + 1];
    int nvars = objc - i - 2;
    Tcl_Obj *const *vars = objv + i + 2;
    re_t *re = (re_t *)Tcl_GetRegExpFromObj(in, pat, flags);
    if (!re) return TCL_ERROR;
    re->refs++;
    Tcl_IncrRefCount(texto);
    int n;
    Tcl_UniChar *u = Tcl_GetUnicodeFromObj(texto, &n);
    int off = 0, rc = TCL_OK, conta = 0;
    if (start && indice_start(in, start, n, &off) != TCL_OK) rc = TCL_ERROR;
    Tcl_Obj *lista = inline_ ? Tcl_NewListObj(0, 0) : 0;
    if (lista) Tcl_IncrRefCount(lista);
    int nsub = re->nsub, ult_fim = -1;
    while (rc == TCL_OK) {
        int eflags = off > 0 && !(off > 0 && (re->flags & TCL_REG_NLANCH) && u[off - 1] == '\n') ? TCL_REG_NOTBOL : 0;
        if (!executa(re, u + off, n - off, 0, eflags)) break;
        int ms = re->m[0].start + off, me = re->m[0].end + off;
        /* vazio colado no fim do casamento anterior não conta */
        if (ms == me && ms == ult_fim) { off = ms + 1; if (off > n) break; continue; }
        conta++;
        if (me > ms) ult_fim = me;
        if (inline_) {
            int lim = nvars ? nvars : nsub + 1;
            for (int g = 0; g <= nsub && g < lim; g++) {
                int a = re->m[g].start, b = re->m[g].end;
                Tcl_Obj *v;
                if (indices) {
                    v = Tcl_NewListObj(0, 0);
                    Tcl_ListObjAppendElement(0, v, Tcl_NewIntObj(a < 0 ? -1 : a + off));
                    Tcl_ListObjAppendElement(0, v, Tcl_NewIntObj(a < 0 ? -1 : b + off - 1));
                } else v = a < 0 ? Tcl_NewObj() : Tcl_NewUnicodeObj(u + off + a, b - a);
                Tcl_ListObjAppendElement(0, lista, v);
            }
        } else {
            for (int g = 0; g < nvars; g++) {
                Tcl_Obj *v;
                int a = g <= nsub ? re->m[g].start : -1, b = g <= nsub ? re->m[g].end : -1;
                if (indices) {
                    v = Tcl_NewListObj(0, 0);
                    Tcl_ListObjAppendElement(0, v, Tcl_NewIntObj(a < 0 ? -1 : a + off));
                    Tcl_ListObjAppendElement(0, v, Tcl_NewIntObj(a < 0 ? -1 : b + off - 1));
                } else v = a < 0 ? Tcl_NewObj() : Tcl_NewUnicodeObj(u + off + a, b - a);
                if (!Tcl_ObjSetVar2(in, vars[g], 0, v, TCL_LEAVE_ERR_MSG)) { rc = TCL_ERROR; break; }
            }
        }
        if (!todos) break;
        off = me > ms ? me : me + 1;
        if (off > n) break;
        u = Tcl_GetUnicodeFromObj(texto, &n);          /* uma variável pode ter mudado a representação */
    }
    if (rc == TCL_OK) {
        if (inline_) Tcl_SetObjResult(in, lista);
        else Tcl_SetObjResult(in, Tcl_NewIntObj(todos ? conta : conta > 0));
    }
    if (lista) Tcl_DecrRefCount(lista);
    Tcl_DecrRefCount(texto);
    mos_tcl12x_re_solta(re);
    return rc;
uso:
    Tcl_WrongNumArgs(in, 1, objv, "?switches? exp string ?matchVar? ?subMatchVar subMatchVar ...?");
    return TCL_ERROR;
}

static const char *const g_op_regsub[] = {"-all", "-nocase", "-expanded", "-line", "-linestop", "-lineanchor", "-start", "--", 0};
static int cmd_regsub(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    int todos = 0, flags = TCL_REG_ADVANCED, i = 1;
    Tcl_Obj *start = 0;
    for (; i < objc; i++) {
        const char *s = Tcl_GetString(objv[i]);
        if (s[0] != '-') break;
        int op;
        if (mos_tcl12x_opcao(in, objv[i], g_op_regsub, "switch", &op) != TCL_OK) return TCL_ERROR;
        if (op == 7) { i++; break; }
        switch (op) {
        case 0: todos = 1; break;
        case 1: flags |= TCL_REG_NOCASE; break;
        case 2: flags |= TCL_REG_EXPANDED; break;
        case 3: flags |= TCL_REG_NEWLINE; break;
        case 4: flags |= TCL_REG_NLSTOP; break;
        case 5: flags |= TCL_REG_NLANCH; break;
        case 6: if (++i >= objc) goto uso; start = objv[i]; break;
        }
    }
    if (objc - i != 3 && objc - i != 4) goto uso;
    Tcl_Obj *pat = objv[i], *texto = objv[i + 1], *subst = objv[i + 2], *var = objc - i == 4 ? objv[i + 3] : 0;
    re_t *re = (re_t *)Tcl_GetRegExpFromObj(in, pat, flags);
    if (!re) return TCL_ERROR;
    re->refs++;
    Tcl_IncrRefCount(texto); Tcl_IncrRefCount(subst);
    int n, ns;
    Tcl_UniChar *u = Tcl_GetUnicodeFromObj(texto, &n);
    int off = 0, rc = TCL_OK, conta = 0;
    if (start && indice_start(in, start, n, &off) != TCL_OK) rc = TCL_ERROR;
    Tcl_UniChar *sp = rc == TCL_OK ? Tcl_GetUnicodeFromObj(subst, &ns) : 0;
    /* a substituição em Tcl_UniChar própria: o texto e ela podem ser o mesmo objeto */
    Tcl_UniChar *sub = 0;
    if (sp) { sub = (Tcl_UniChar *)Tcl_Alloc((unsigned)(ns + 1) * sizeof(Tcl_UniChar)); memcpy(sub, sp, (size_t)ns * sizeof(Tcl_UniChar)); }
    u = Tcl_GetUnicodeFromObj(texto, &n);
    Tcl_Obj *r = Tcl_NewObj();
    Tcl_IncrRefCount(r);
    if (rc == TCL_OK) Tcl_AppendUnicodeToObj(r, u, off);
    int copiado = off, ult_fim = -1;
    while (rc == TCL_OK && off <= n) {
        int eflags = off > 0 && !((re->flags & TCL_REG_NLANCH) && u[off - 1] == '\n') ? TCL_REG_NOTBOL : 0;
        if (!executa(re, u + off, n - off, 0, eflags)) break;
        int ms = re->m[0].start + off, me = re->m[0].end + off;
        if (ms == me && ms == ult_fim) { if (ms >= n) break; off = ms + 1; continue; }   /* como no regexp -all */
        conta++;
        if (me > ms) ult_fim = me;
        Tcl_AppendUnicodeToObj(r, u + copiado, ms - copiado);
        for (int k = 0; k < ns; k++) {
            int c = sub[k], g = -1;
            if (c == '&') g = 0;
            else if (c == '\\' && k + 1 < ns) {
                int d = sub[k + 1];
                if (d >= '0' && d <= '9') { g = d - '0'; k++; }
                else if (d == '\\' || d == '&') { Tcl_AppendUnicodeToObj(r, &sub[k + 1], 1); k++; continue; }
            }
            if (g < 0) { Tcl_AppendUnicodeToObj(r, &sub[k], 1); continue; }
            if (g <= re->nsub && re->m[g].start >= 0)
                Tcl_AppendUnicodeToObj(r, u + off + re->m[g].start, re->m[g].end - re->m[g].start);
        }
        copiado = me;
        if (!todos) break;
        if (me == ms) {
            if (me >= n) break;
            Tcl_AppendUnicodeToObj(r, u + me, 1);       /* casamento vazio: anda um caractere */
            copiado = me + 1;
            off = me + 1;
        } else off = me;
    }
    if (rc == TCL_OK && copiado < n) Tcl_AppendUnicodeToObj(r, u + copiado, n - copiado);
    if (sub) Tcl_Free((char *)sub);
    if (rc == TCL_OK) {
        if (var) {
            if (!Tcl_ObjSetVar2(in, var, 0, r, TCL_LEAVE_ERR_MSG)) rc = TCL_ERROR;
            else Tcl_SetObjResult(in, Tcl_NewIntObj(conta));
        } else Tcl_SetObjResult(in, r);
    }
    Tcl_DecrRefCount(r);
    Tcl_DecrRefCount(texto); Tcl_DecrRefCount(subst);
    mos_tcl12x_re_solta(re);
    return rc;
uso:
    Tcl_WrongNumArgs(in, 1, objv, "?switches? exp string subSpec ?varName?");
    return TCL_ERROR;
}
void mos_tcl12x_cmds_re(Tcl_Interp *interp) {
    tipo_re();
    Tcl_CreateObjCommand(interp, "regexp", cmd_regexp, 0, 0);
    Tcl_CreateObjCommand(interp, "regsub", cmd_regsub, 0, 0);
}
