/*
 * mOS libSystem — resolvedor de restrições lineares do Auto Layout (appkit.c, autolayout_window).
 *
 * É o algoritmo Cassowary (Badros, Borning e Stuckey, 2001), o mesmo tipo de motor do Auto Layout do Cocoa: um simplex
 * em que cada restrição vira uma linha do tableau e cada restrição opcional ganha variáveis de erro, pesadas pela
 * prioridade na função objetivo. O ótimo satisfaz primeiro as de peso maior. Aqui toda restrição tem peso (a
 * "obrigatória" só tem um peso muito maior): assim uma linha nova sempre tem um sujeito (a variável de erro ou de
 * folga com coeficiente negativo, ou uma variável externa), e não há variável artificial nem restrição insatisfazível.
 * Duas obrigatórias em conflito dividem o erro, em vez de derrubar o layout.
 *
 * Forma de cada restrição: constante + Σ coef·var  (== | >= | <=)  0.
 * Variáveis externas (as das views) não têm sinal; folgas e erros são >= 0.
 * Implementação própria, sem código de terceiros.
 */
/* sem headers: o mesmo arquivo compila no libSystem e no teste de host (tools/layout_simplex_host.c) */
void *malloc(__SIZE_TYPE__ n);
void *realloc(void *p, __SIZE_TYPE__ n);
void free(void *p);
void *memset(void *d, int c, __SIZE_TYPE__ n);

enum { SY_INVALID, SY_EXT, SY_SLACK, SY_ERR };
#define CS_EPS 1e-9

typedef struct { int sym; double c; } cs_term;
typedef struct { double k; cs_term *t; int n, cap; } cs_row;

typedef struct lsx_solver {
    unsigned char *stype;   /* tipo de cada símbolo (1..nsym) */
    int *basic;             /* linha em que o símbolo é básico, ou -1 */
    int nsym, capsym;
    cs_row *rows;
    int *rsym;              /* símbolo básico de cada linha */
    int nrows, caprows;
    cs_row obj;
    int *var_sym;           /* variável externa -> símbolo */
    int nvar, capvar;
} lsx_solver;

static int near0(double x) { return x < CS_EPS && x > -CS_EPS; }

static void row_free(cs_row *r) { free(r->t); r->t = 0; r->n = r->cap = 0; r->k = 0; }
static double row_coef(const cs_row *r, int sym) {
    for (int i = 0; i < r->n; i++) if (r->t[i].sym == sym) return r->t[i].c;
    return 0;
}
static void row_add(cs_row *r, int sym, double c) {
    for (int i = 0; i < r->n; i++)
        if (r->t[i].sym == sym) {
            r->t[i].c += c;
            if (near0(r->t[i].c)) r->t[i] = r->t[--r->n];
            return;
        }
    if (near0(c)) return;
    if (r->n == r->cap) { r->cap = r->cap ? r->cap * 2 : 8; r->t = realloc(r->t, (__SIZE_TYPE__)r->cap * sizeof *r->t); }
    r->t[r->n].sym = sym;
    r->t[r->n].c = c;
    r->n++;
}
static void row_remove(cs_row *r, int sym) {
    for (int i = 0; i < r->n; i++) if (r->t[i].sym == sym) { r->t[i] = r->t[--r->n]; return; }
}
static void row_add_row(cs_row *d, const cs_row *s, double m) {
    d->k += s->k * m;
    for (int i = 0; i < s->n; i++) row_add(d, s->t[i].sym, s->t[i].c * m);
}
static void row_scale(cs_row *r, double m) {
    r->k *= m;
    for (int i = 0; i < r->n; i++) r->t[i].c *= m;
}
/* a linha "0 = k + Σ" passa a ser "sym = ..." */
static void row_solve_for(cs_row *r, int sym) {
    double a = row_coef(r, sym);
    row_remove(r, sym);
    row_scale(r, -1.0 / a);
}
/* troca o básico: a linha "lhs = ..." passa a ser "rhs = ..." */
static void row_solve_for2(cs_row *r, int lhs, int rhs) {
    row_add(r, lhs, -1.0);
    row_solve_for(r, rhs);
}
static void row_substitute(cs_row *r, int sym, const cs_row *s) {
    double c = row_coef(r, sym);
    if (c == 0) return;
    row_remove(r, sym);
    row_add_row(r, s, c);
}

static int new_sym(lsx_solver *s, int type) {
    if (s->nsym + 1 >= s->capsym) {
        s->capsym = s->capsym ? s->capsym * 2 : 256;
        s->stype = realloc(s->stype, (__SIZE_TYPE__)s->capsym);
        s->basic = realloc(s->basic, (__SIZE_TYPE__)s->capsym * sizeof(int));
    }
    int id = ++s->nsym;
    s->stype[id] = (unsigned char)type;
    s->basic[id] = -1;
    return id;
}

lsx_solver *lsx_new(void) {
    lsx_solver *s = malloc(sizeof *s);
    memset(s, 0, sizeof *s);
    return s;
}
void lsx_free(lsx_solver *s) {
    if (!s) return;
    for (int i = 0; i < s->nrows; i++) row_free(&s->rows[i]);
    row_free(&s->obj);
    free(s->rows); free(s->rsym); free(s->stype); free(s->basic); free(s->var_sym);
    free(s);
}
int lsx_new_var(lsx_solver *s) {
    if (s->nvar == s->capvar) { s->capvar = s->capvar ? s->capvar * 2 : 64; s->var_sym = realloc(s->var_sym, (__SIZE_TYPE__)s->capvar * sizeof(int)); }
    s->var_sym[s->nvar] = new_sym(s, SY_EXT);
    return s->nvar++;
}

static void substitute_all(lsx_solver *s, int sym, const cs_row *r) {
    for (int i = 0; i < s->nrows; i++) row_substitute(&s->rows[i], sym, r);
    row_substitute(&s->obj, sym, r);
}
static void install(lsx_solver *s, int sym, cs_row *r) {
    if (s->nrows == s->caprows) {
        s->caprows = s->caprows ? s->caprows * 2 : 64;
        s->rows = realloc(s->rows, (__SIZE_TYPE__)s->caprows * sizeof *s->rows);
        s->rsym = realloc(s->rsym, (__SIZE_TYPE__)s->caprows * sizeof(int));
    }
    s->rows[s->nrows] = *r;
    s->rsym[s->nrows] = sym;
    s->basic[sym] = s->nrows++;
}
static cs_row uninstall(lsx_solver *s, int sym) {
    int i = s->basic[sym];
    cs_row r = s->rows[i];
    s->basic[sym] = -1;
    s->nrows--;
    if (i != s->nrows) {
        s->rows[i] = s->rows[s->nrows];
        s->rsym[i] = s->rsym[s->nrows];
        s->basic[s->rsym[i]] = i;
    }
    return r;
}

/* simplex primal sobre a função objetivo; regra de Bland (menor símbolo) contra ciclagem */
static void optimize(lsx_solver *s) {
    for (int iter = 0; iter < 100000; iter++) {
        int enter = 0;
        for (int i = 0; i < s->obj.n; i++) {
            const cs_term *t = &s->obj.t[i];
            if (t->c < -CS_EPS && (!enter || t->sym < enter)) enter = t->sym;
        }
        if (!enter) return;
        int leave = 0;
        double best = 0;
        for (int i = 0; i < s->nrows; i++) {
            int b = s->rsym[i];
            if (s->stype[b] == SY_EXT) continue;          /* externas não têm sinal: não limitam o passo */
            double c = row_coef(&s->rows[i], enter);
            if (c >= -CS_EPS) continue;
            double ratio = -s->rows[i].k / c;
            if (!leave || ratio < best - CS_EPS || (ratio < best + CS_EPS && b < leave)) { leave = b; best = ratio; }
        }
        if (!leave) return;                                /* ilimitado: não acontece com os pesos positivos */
        cs_row r = uninstall(s, leave);
        row_solve_for2(&r, leave, enter);
        substitute_all(s, enter, &r);
        install(s, enter, &r);
    }
}

/* const + Σ coef·var  rel 0;  rel: 0 (==), 1 (>=), -1 (<=);  weight > 0 */
void lsx_add(lsx_solver *s, const int *vars, const double *coefs, int n, double constant, int rel, double weight) {
    cs_row r = {0};
    r.k = constant;
    for (int i = 0; i < n; i++) {
        int sym = s->var_sym[vars[i]];
        if (s->basic[sym] >= 0) row_add_row(&r, &s->rows[s->basic[sym]], coefs[i]);
        else row_add(&r, sym, coefs[i]);
    }
    int marker, other;
    if (rel != 0) {
        /* expr <= 0  ->  expr + folga = 0 ;  expr >= 0  ->  expr - folga = 0 ; o erro deixa a folga "ficar negativa" */
        double coeff = rel < 0 ? 1.0 : -1.0;
        marker = new_sym(s, SY_SLACK);
        other = new_sym(s, SY_ERR);
        row_add(&r, marker, coeff);
        row_add(&r, other, -coeff);
        row_add(&s->obj, other, weight);
    } else {
        marker = new_sym(s, SY_ERR);
        other = new_sym(s, SY_ERR);
        row_add(&r, marker, -1.0);
        row_add(&r, other, 1.0);
        row_add(&s->obj, marker, weight);
        row_add(&s->obj, other, weight);
    }
    if (r.k < 0) row_scale(&r, -1.0);
    /* sujeito: uma externa; senão a folga/erro com coeficiente negativo (sempre há uma: marker e other têm sinais opostos) */
    int subj = 0;
    for (int i = 0; i < r.n; i++) if (s->stype[r.t[i].sym] == SY_EXT) { subj = r.t[i].sym; break; }
    if (!subj) subj = row_coef(&r, marker) < 0 ? marker : other;
    row_solve_for(&r, subj);
    substitute_all(s, subj, &r);
    install(s, subj, &r);
    optimize(s);
}

double lsx_value(lsx_solver *s, int var) {
    int sym = s->var_sym[var];
    return s->basic[sym] >= 0 ? s->rows[s->basic[sym]].k : 0;
}
