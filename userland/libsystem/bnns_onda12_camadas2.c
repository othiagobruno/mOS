/*
 * mOS — BNNS (Accelerate), onda 12: camadas sem pesos e as de perda. Aritmética (as 41 funções de
 * BNNSArithmeticFunction, unária/binária/ternária, com broadcast de dimensões de tamanho 1, entradas constantes,
 * amostras e parâmetros), perda (entropia cruzada com softmax e com sigmoide, erro quadrático, Huber, log, distância
 * do cosseno, hinge, erro absoluto, entropia cruzada categórica, com as cinco reduções), dropout (com agrupamento por
 * dimensão), embedding (padding_idx, max_norm), padding (constante, reflexão, simétrico), permutação, Gram e contração
 * de tensores (notação de Einstein), redimensionamento (vizinho e linear), redução (camada e direta) e quantização.
 * Avanço e retrocesso. Fórmulas dos comentários de bnns_constants.h e bnns_structures.h. Código original (MIT).
 */
#include "bnns_onda12.h"

static float *o12_ck(const o12_nd *d, const void *base, size_t k, size_t st) {
    return o12_carrega(d, o12_desloca(base, d->data_type, k * st));
}
static int o12_gk(const o12_nd *d, void *base, size_t k, size_t st, const float *v, int delta) {
    return o12_grava(d, (void *)o12_desloca(base, d->data_type, k * st), v, delta);
}
/* índice (no buffer contíguo da entrada) do elemento que a posição i da saída usa, com broadcast */
static size_t o12_bidx(const o12_vis *vi, size_t ni, const o12_vis *vo, size_t i) {
    if (ni == 1) return 0;
    if (vi->n != vo->n) return i % ni;
    size_t r = 0, st = 1;
    for (int m = 0; m < vo->n; m++) {
        size_t s = vo->sz[m] ? vo->sz[m] : 1, idx = i % s;
        i /= s;
        if (vi->sz[m] != 1) r += idx * st;
        st *= vi->sz[m] ? vi->sz[m] : 1;
    }
    return r;
}
static int o12_broadcast_ok(const o12_vis *vi, size_t ni, const o12_vis *vo, size_t no) {
    if (ni == 1 || ni == no) return 1;
    if (vi->n != vo->n) return 0;
    for (int m = 0; m < vo->n; m++) if (vi->sz[m] != vo->sz[m] && vi->sz[m] != 1) return 0;
    return 1;
}

/* ======================= aritmética ======================= */
typedef struct {
    o12_filtro f;
    uint32_t fn; o12_act act;
    int nin;
    o12_nd in[3]; uint32_t tin[3];
    o12_nd out; uint32_t tout;
    o12_vis vi[3], vo; size_t ni[3], no;
    void *dono[3];
} o12_f_arit;
static int o12_arit_aridade(uint32_t fn) {
    if (fn <= 3 || fn == 21 || fn == 26 || fn == 27 || fn == 29 || fn == 30 || (fn >= 37 && fn <= 39)) return 2;
    if (fn == 28 || fn == 31) return 3;
    return fn <= 40 ? 1 : 0;
}
static double o12_arit1(uint32_t fn, double x) {
    switch (fn) {
    case 4: return sqrt(x);
    case 5: return 1.0 / sqrt(x);
    case 6: return ceil(x);
    case 7: return floor(x);
    case 8: return round(x);
    case 9: return sin(x);
    case 10: return cos(x);
    case 11: return tan(x);
    case 12: return asin(x);
    case 13: return acos(x);
    case 14: return atan(x);
    case 15: return sinh(x);
    case 16: return cosh(x);
    case 17: return tanh(x);
    case 18: return asinh(x);
    case 19: return acosh(x);
    case 20: return atanh(x);
    case 22: return exp(x);
    case 23: return exp2(x);
    case 24: return log(x);
    case 25: return log2(x);
    case 32: return fabs(x);
    case 33: return x > 0 ? 1 : x < 0 ? -1 : 0;
    case 34: return -x;
    case 35: return 1.0 / x;
    case 36: return x * x;
    case 40: return erf(x);
    }
    return x;
}
static double o12_d1(uint32_t fn, double x) {
    switch (fn) {
    case 4: return 0.5 / sqrt(x);
    case 5: return -0.5 / (x * sqrt(x));
    case 9: return cos(x);
    case 10: return -sin(x);
    case 11: { double t = tan(x); return 1 + t * t; }
    case 12: return 1 / sqrt(1 - x * x);
    case 13: return -1 / sqrt(1 - x * x);
    case 14: return 1 / (1 + x * x);
    case 15: return cosh(x);
    case 16: return sinh(x);
    case 17: { double t = tanh(x); return 1 - t * t; }
    case 18: return 1 / sqrt(x * x + 1);
    case 19: return 1 / sqrt(x * x - 1);
    case 20: return 1 / (1 - x * x);
    case 22: return exp(x);
    case 23: return exp2(x) * 0.69314718055994530942;
    case 24: return 1 / x;
    case 25: return 1 / (x * 0.69314718055994530942);
    case 32: return x > 0 ? 1 : x < 0 ? -1 : 0;
    case 34: return -1;
    case 35: return -1 / (x * x);
    case 36: return 2 * x;
    case 40: return 1.1283791670955126 * exp(-x * x);
    }
    return 0;
}
static double o12_arit2(uint32_t fn, double a, double b) {
    switch (fn) {
    case 0: return a + b;
    case 1: return a - b;
    case 2: return a * b;
    case 3: return a / b;
    case 21: return pow(a, b);
    case 26: return b == 0 ? 0 : a * b;
    case 27: return b == 0 ? 0 : a / b;
    case 29: return a < b ? a : b;
    case 30: return a > b ? a : b;
    case 37: return floor(a / b);
    case 38: return trunc(a / b);
    case 39: return fmod(a, b);
    }
    return 0;
}
/* derivadas parciais de f(a, b) */
static void o12_d2(uint32_t fn, double a, double b, double *da, double *db) {
    *da = *db = 0;
    switch (fn) {
    case 0: *da = 1; *db = 1; break;
    case 1: *da = 1; *db = -1; break;
    case 2: *da = b; *db = a; break;
    case 3: *da = 1 / b; *db = -a / (b * b); break;
    case 21: *da = b * pow(a, b - 1); *db = a > 0 ? pow(a, b) * log(a) : 0; break;
    case 26: if (b != 0) { *da = b; *db = a; } break;
    case 27: if (b != 0) { *da = 1 / b; *db = -a / (b * b); } break;
    case 29: if (a <= b) *da = 1; else *db = 1; break;
    case 30: if (a >= b) *da = 1; else *db = 1; break;
    case 39: *da = 1; *db = -trunc(a / b); break;
    }
}
/* entradas efetivas: Constant/Parameter usam os dados do descritor; Sample usa o ponteiro do lote */
static const void *o12_arit_fonte(o12_f_arit *c, int j, const void **in, const size_t *is, size_t k, size_t *st) {
    if (c->tin[j] != 1 && c->in[j].data) { *st = 0; return c->in[j].data; }
    *st = is ? is[j] : c->ni[j];
    (void)k;
    return in ? in[j] : 0;
}
int o12_arit_aplica(o12_filtro *f, size_t lote, size_t n, const void **in, const size_t *is, void *out, size_t os) {
    o12_f_arit *c = (o12_f_arit *)f;
    if ((int)n < c->nin && !(n == 0 && c->nin == 0)) {
        for (int j = (int)n; j < c->nin; j++) if (c->tin[j] == 1 || !c->in[j].data) return -1;
    }
    if (!out) return -1;
    float *z = malloc(c->no * sizeof(float));
    if (!z) return -1;
    int r = 0;
    for (size_t k = 0; !r && k < lote; k++) {
        float *x[3] = {0, 0, 0};
        for (int j = 0; j < c->nin; j++) {
            size_t st; const void *src = o12_arit_fonte(c, j, j < (int)n ? in : 0, j < (int)n ? is : 0, k, &st);
            if (!src) { r = -1; break; }
            x[j] = o12_ck(&c->in[j], src, st ? k : 0, st);
            if (!x[j]) { r = -1; break; }
        }
        if (!r) {
            for (size_t e = 0; e < c->no; e++) {
                double a = x[0][o12_bidx(&c->vi[0], c->ni[0], &c->vo, e)], v;
                if (c->nin == 1) v = o12_arit1(c->fn, a);
                else {
                    double b = x[1][o12_bidx(&c->vi[1], c->ni[1], &c->vo, e)];
                    if (c->nin == 2) v = o12_arit2(c->fn, a, b);
                    else {
                        double d = x[2][o12_bidx(&c->vi[2], c->ni[2], &c->vo, e)];
                        v = c->fn == 28 ? a * b + d : (a != 0 ? b : d);
                    }
                }
                z[e] = (float)v;
            }
            o12_act_vetor(&c->act, z, c->no, 0, 0);
            r = o12_gk(&c->out, out, k, os, z, 0);
        }
        for (int j = 0; j < 3; j++) free(x[j]);
    }
    free(z);
    return r;
}
int BNNSArithmeticFilterApplyBatch(void *p, size_t lote, size_t n, const void **in, const size_t *is, void *out, size_t os) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || f->tipo != O12_K_ARIT) return -1;
    return o12_arit_aplica(f, lote, n, in, is, out, os);
}
static int o12_arit_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    const void *v[1] = {in}; size_t s[1] = {is};
    return o12_arit_aplica(f, lote, 1, v, s, out, os);
}
static int o12_arit_ap2(o12_filtro *f, size_t lote, const void *a, size_t as, const void *b, size_t bs, void *out, size_t os) {
    const void *v[2] = {a, b}; size_t s[2] = {as, bs};
    return o12_arit_aplica(f, lote, 2, v, s, out, os);
}
int o12_arit_bk(o12_filtro *f, size_t lote, size_t n, const void **in, const size_t *is, o12_nd **ind,
                const size_t *ids, const void *out, size_t os, o12_nd *outd, size_t ods) {
    o12_f_arit *c = (o12_f_arit *)f;
    if (!outd || !ind) return -1;
    float *g[3] = {0, 0, 0}, *z = malloc(c->no * sizeof(float));
    int r = z ? 0 : -1;
    for (int j = 0; j < c->nin; j++) { g[j] = calloc(c->ni[j], sizeof(float)); if (!g[j]) r = -1; }
    for (size_t k = 0; !r && k < lote; k++) {
        float *x[3] = {0, 0, 0}, *dy = o12_ck(outd, outd->data, k, ods), *y = out ? o12_ck(&c->out, out, k, os) : 0;
        if (!dy) { free(y); r = -1; break; }
        for (int j = 0; j < c->nin && !r; j++) {
            size_t st; const void *src = o12_arit_fonte(c, j, j < (int)n ? in : 0, j < (int)n ? is : 0, k, &st);
            if (!src) { r = -1; break; }
            x[j] = o12_ck(&c->in[j], src, st ? k : 0, st);
            if (!x[j]) r = -1;
        }
        if (!r) {
            if (c->act.function) {
                for (size_t e = 0; e < c->no; e++) {   /* z pré-ativação recalculado */
                    double a = x[0][o12_bidx(&c->vi[0], c->ni[0], &c->vo, e)], v;
                    if (c->nin == 1) v = o12_arit1(c->fn, a);
                    else {
                        double b = x[1][o12_bidx(&c->vi[1], c->ni[1], &c->vo, e)];
                        if (c->nin == 2) v = o12_arit2(c->fn, a, b);
                        else { double d = x[2][o12_bidx(&c->vi[2], c->ni[2], &c->vo, e)]; v = c->fn == 28 ? a * b + d : (a != 0 ? b : d); }
                    }
                    z[e] = (float)v;
                }
                o12_act_dvetor(&c->act, z, dy, c->no, 0, 0);
            }
            /* amostras: o gradiente é por amostra; parâmetros: somado no lote */
            for (int j = 0; j < c->nin; j++) if (c->tin[j] == 1) memset(g[j], 0, c->ni[j] * sizeof(float));
            for (size_t e = 0; e < c->no; e++) {
                size_t i0 = o12_bidx(&c->vi[0], c->ni[0], &c->vo, e), i1 = 0, i2 = 0;
                double a = x[0][i0], d = dy[e];
                if (c->nin == 1) g[0][i0] += (float)(d * o12_d1(c->fn, a));
                else if (c->nin == 2) {
                    i1 = o12_bidx(&c->vi[1], c->ni[1], &c->vo, e);
                    double da, db; o12_d2(c->fn, a, x[1][i1], &da, &db);
                    g[0][i0] += (float)(d * da); g[1][i1] += (float)(d * db);
                } else {
                    i1 = o12_bidx(&c->vi[1], c->ni[1], &c->vo, e); i2 = o12_bidx(&c->vi[2], c->ni[2], &c->vo, e);
                    if (c->fn == 28) { g[0][i0] += (float)(d * x[1][i1]); g[1][i1] += (float)(d * a); g[2][i2] += (float)d; }
                    else if (a != 0) g[1][i1] += (float)d; else g[2][i2] += (float)d;
                }
            }
            for (int j = 0; j < c->nin && !r; j++)
                if (c->tin[j] == 1 && ind[j] && ind[j]->data) r = o12_gk(ind[j], ind[j]->data, k, ids ? ids[j] : c->ni[j], g[j], 1);
        }
        for (int j = 0; j < 3; j++) free(x[j]);
        free(dy); free(y);
    }
    for (int j = 0; j < c->nin && !r; j++)
        if (c->tin[j] == 2 && ind[j] && ind[j]->data) r = o12_grava_delta(ind[j], ind[j]->data, g[j]);
    for (int j = 0; j < 3; j++) free(g[j]);
    free(z);
    return r;
}
int BNNSArithmeticFilterApplyBackwardBatch(void *p, size_t lote, size_t n, const void **in, const size_t *is,
                                           o12_nd **ind, const size_t *ids, const void *out, size_t os,
                                           o12_nd *outd, size_t ods) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || f->tipo != O12_K_ARIT) return -1;
    return o12_arit_bk(f, lote, n, in, is, ind, ids, out, os, outd, ods);
}
static int o12_arit_bk1(o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                        const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    const void *v[1] = {in}; size_t s[1] = {is}, d[1] = {ids}; o12_nd *g[1] = {ind};
    (void)wd; (void)bd;
    return o12_arit_bk(f, lote, 1, v, s, g, d, out, os, (o12_nd *)outd, ods);
}
static int o12_arit_bk2(o12_filtro *f, size_t lote, const void *a, size_t as, o12_nd *ad, size_t ads, const void *b,
                        size_t bs, o12_nd *bd_, size_t bds, const void *out, size_t os, const o12_nd *outd, size_t ods,
                        o12_nd *wd, o12_nd *bd) {
    const void *v[2] = {a, b}; size_t s[2] = {as, bs}, d[2] = {ads, bds}; o12_nd *g[2] = {ad, bd_};
    (void)wd; (void)bd;
    return o12_arit_bk(f, lote, 2, v, s, g, d, out, os, (o12_nd *)outd, ods);
}
static void o12_arit_fim(o12_filtro *f) { o12_f_arit *c = (o12_f_arit *)f; for (int j = 0; j < 3; j++) free(c->dono[j]); }
o12_filtro *o12_cria_arit(const o12_p_arit *p, const o12_fparams *fp) {
    if (!p || !p->campos || !o12_act_elementar(p->act.function)) return 0;
    int na = o12_arit_aridade(p->func);
    if (!na) return 0;
    o12_f_arit *c = (o12_f_arit *)o12_novo_filtro(sizeof *c, O12_K_ARIT);
    if (!c) return 0;
    c->fn = p->func; c->act = p->act; c->nin = na;
    if (na == 1) { const o12_ar1 *a = p->campos; c->in[0] = a->in; c->tin[0] = a->in_t; c->out = a->out; c->tout = a->out_t; }
    else if (na == 2) {
        const o12_ar2 *a = p->campos;
        c->in[0] = a->in1; c->tin[0] = a->in1_t; c->in[1] = a->in2; c->tin[1] = a->in2_t; c->out = a->out; c->tout = a->out_t;
    } else {
        const o12_ar3 *a = p->campos;
        c->in[0] = a->in1; c->tin[0] = a->in1_t; c->in[1] = a->in2; c->tin[1] = a->in2_t; c->in[2] = a->in3; c->tin[2] = a->in3_t;
        c->out = a->out; c->tout = a->out_t;
    }
    if (o12_vista(&c->out, &c->vo)) { free(c); return 0; }
    c->no = o12_contagem(&c->out);
    for (int j = 0; j < na; j++) {
        if (o12_vista(&c->in[j], &c->vi[j])) { o12_arit_fim(&c->f); free(c); return 0; }
        c->ni[j] = o12_contagem(&c->in[j]);
        if (!o12_broadcast_ok(&c->vi[j], c->ni[j], &c->vo, c->no)) { o12_arit_fim(&c->f); free(c); return 0; }
        /* constantes são copiadas (salvo BNNSFlagsUseClientPtr); parâmetros ficam com o cliente, que os treina */
        if (c->tin[j] == 0 && c->in[j].data) {
            o12_nd t = c->in[j];
            if (o12_copia_param(&c->in[j], &t, fp, &c->dono[j])) { o12_arit_fim(&c->f); free(c); return 0; }
        }
    }
    c->f.ap = na == 1 ? o12_arit_ap : 0; c->f.ap2 = na == 2 ? o12_arit_ap2 : 0;
    c->f.bk = na == 1 ? o12_arit_bk1 : 0; c->f.bk2 = na == 2 ? o12_arit_bk2 : 0;
    c->f.fim = o12_arit_fim; c->f.ent = &c->in[0]; c->f.sai = &c->out;
    return &c->f;
}
void *BNNSFilterCreateLayerArithmetic(const o12_p_arit *p, const o12_fparams *fp) { return o12_cria_arit(p, fp); }

/* ======================= perda ======================= */
typedef struct {
    o12_filtro f;
    uint32_t fn, red;
    float k;                       /* label_smooth ou huber_delta */
    o12_nd i, o;
    size_t n;                      /* elementos por amostra */
} o12_f_loss;
/* perda de cada elemento (ou da amostra, nas funções por amostra) e o gradiente dela em relação à entrada */
static void o12_loss_amostra(o12_f_loss *c, const float *x, const float *l, const float *w, int wpor, float *perda,
                             float *grad, double *peso_amostra) {
    size_t n = c->n;
    double s = c->k;
    switch (c->fn) {
    case 10: {                     /* categórica: a entrada já são probabilidades; perda por elemento −log(p)·l·w/numM */
        size_t nz = 0;               /* gradiente −l·w/(numM·p), medido no macOS (o comentário do header diz outra coisa) */
        for (size_t i = 0; i < n; i++) if (l[i] != 0) nz++;
        double sf = nz ? 1.0 / nz : 0;
        for (size_t i = 0; i < n; i++) {
            double wi = w ? (wpor ? w[i] : w[0]) : 1;
            if (l[i] != 0) { perda[i] = (float)(-log(x[i]) * l[i] * wi * sf); grad[i] = (float)(-l[i] * wi * sf / x[i]); }
            else { perda[i] = 0.0f; grad[i] = 0.0f; }
        }
        *peso_amostra = 1;
        return;
    }
    case 1: {                      /* softmax + entropia cruzada (com suavização) */
        double mx = -1e300, z = 0;
        for (size_t i = 0; i < n; i++) if (x[i] > mx) mx = x[i];
        for (size_t i = 0; i < n; i++) z += exp(x[i] - mx);
        double lz = log(z), ws = w ? w[0] : 1, tot = 0, tl = 0;
        for (size_t i = 0; i < n; i++) {
            double li = l[i] * (1 - s) + s / (double)n, lp = x[i] - mx - lz;
            tot += -li * lp; tl += li;
        }
        for (size_t i = 0; i < n; i++) {
            double li = l[i] * (1 - s) + s / (double)n, p = exp(x[i] - mx - lz);
            grad[i] = (float)(ws * (p * tl - li));
        }
        perda[0] = (float)(ws * tot);
        *peso_amostra = ws;
        return;
    }
    case 7: {                      /* distância do cosseno: 1 − Σ w·t·p */
        double t = 0;
        for (size_t i = 0; i < n; i++) t += (w ? (wpor ? w[i] : w[0]) : 1) * l[i] * x[i];
        perda[0] = (float)(1 - t);
        for (size_t i = 0; i < n; i++) grad[i] = (float)(-(w ? (wpor ? w[i] : w[0]) : 1) * l[i]);
        *peso_amostra = w ? w[0] : 1;
        return;
    }
    }
    for (size_t i = 0; i < n; i++) {
        double xi = x[i], li = l[i], wi = w ? (wpor ? w[i] : w[0]) : 1, v = 0, g = 0;
        switch (c->fn) {
        case 2: {                  /* sigmoide + entropia cruzada */
            li = li * (1 - s) + 0.5 * s;
            double lsig = xi >= 0 ? -log1p(exp(-xi)) : xi - log1p(exp(xi)), l1sig = lsig - xi, sg = exp(lsig);
            v = -li * lsig - (1 - li) * l1sig; g = sg - li; break;
        }
        case 3: { double e = xi - li; v = e * e; g = 2 * e; break; }
        case 4: { double e = xi - li, d = s; if (fabs(e) <= d) { v = 0.5 * e * e; g = e; } else { v = d * (fabs(e) - 0.5 * d); g = e > 0 ? d : -d; } break; }
        case 6: {
            const double eps = 1e-7;
            double p = xi + eps, pm = 1 - xi + eps;
            v = -li * log(p) - (1 - li) * log(pm); g = (p - li) / (p * pm); break;
        }
        case 8: { double t = 2 * li - 1, m = 1 - t * xi; v = m > 0 ? m : 0; g = m > 0 ? -t : 0; break; }
        case 9: { double e = xi - li; v = fabs(e); g = e >= 0 ? 1 : -1; break; }
        }
        perda[i] = (float)(wi * v); grad[i] = (float)(wi * g);
    }
    *peso_amostra = 1;
}
static int o12_loss_por_amostra(uint32_t fn) { return fn == 1 || fn == 7; }
/* calcula a perda reduzida em 'out' e, se ind, o gradiente (multiplicado por escala) */
static int o12_loss_calc(o12_f_loss *c, size_t lote, const void *in, size_t is, const void *lab, size_t ls,
                         const void *wts, size_t wsz, void *out, o12_nd *ind, size_t ids, const float *escala) {
    size_t n = c->n, npa = o12_loss_por_amostra(c->fn) ? 1 : n;
    float *perdas = malloc(lote * npa * sizeof(float)), *grads = malloc(lote * n * sizeof(float));
    double *pesos = malloc(lote * sizeof(double));
    int r = perdas && grads && pesos && in && lab ? 0 : -1;
    const float *W = wts;          /* pesos sempre em float32 */
    for (size_t k = 0; !r && k < lote; k++) {
        float *x = o12_ck(&c->i, in, k, is), *l = o12_ck(&c->i, lab, k, ls);
        if (!x || !l) { free(x); free(l); r = -1; break; }
        const float *w = 0; int wpor = 0;
        if (W && wsz == 1) w = W;
        else if (W && wsz == lote) w = W + k;
        else if (W && wsz >= lote * n) { w = W + k * n; wpor = 1; }
        else if (W && wsz == n) { w = W; wpor = 1; }
        o12_loss_amostra(c, x, l, w, wpor, perdas + k * npa, grads + k * n, &pesos[k]);
        free(x); free(l);
    }
    if (r) goto fim;
    /* redução */
    double soma = 0, sw = 0; size_t nzw = 0, tot = lote * npa;
    for (size_t e = 0; e < tot; e++) soma += perdas[e];
    if (W && wsz) {
        size_t m = wsz;
        for (size_t e = 0; e < m; e++) { sw += W[e]; if (W[e] != 0) nzw++; }
        if (m == 1) { sw *= (double)tot; nzw = W[0] != 0 ? tot : 0; }
    } else { sw = (double)tot; nzw = tot; }
    double div = 1;
    switch (c->red) {
    case 1: div = 1; break;
    case 2: div = sw; break;
    case 3: div = (double)tot; break;
    case 4: div = (double)nzw; break;
    }
    float *O = out;
    if (c->red == 0) { if (O) for (size_t e = 0; e < tot; e++) O[e] = perdas[e]; }
    else if (O) O[0] = div != 0 ? (float)(soma / div) : 0.0f;
    if (ind && ind->data) {
        float *g = malloc(n * sizeof(float));
        if (!g) { r = -1; goto fim; }
        for (size_t k = 0; !r && k < lote; k++) {
            for (size_t e = 0; e < n; e++) {
                double v = grads[k * n + e];
                if (c->red == 0) v *= escala ? escala[o12_loss_por_amostra(c->fn) ? k : k * n + e] : 1;
                else v = div != 0 ? v / div * (escala ? escala[0] : 1) : 0;
                g[e] = (float)v;
            }
            r = o12_gk(ind, ind->data, k, ids, g, 1);
        }
        free(g);
    }
fim:
    free(perdas); free(grads); free(pesos);
    return r;
}
int BNNSLossFilterApplyBatch(void *p, size_t lote, const void *in, size_t is, const void *lab, size_t ls,
                             const void *wts, size_t wsz, void *out, o12_nd *ind, size_t ids) {
    o12_f_loss *c = (o12_f_loss *)o12_filtro_de(p);
    if (!c || c->f.tipo != O12_K_LOSS || !lote || !out) return -1;
    return o12_loss_calc(c, lote, in, is, lab, ls, wts, wsz, out, ind, ids, 0);
}
int BNNSLossFilterApplyBackwardBatch(void *p, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                                     const void *lab, size_t ls, const void *wts, size_t wsz, const o12_nd *outd, size_t ods) {
    o12_f_loss *c = (o12_f_loss *)o12_filtro_de(p);
    if (!c || c->f.tipo != O12_K_LOSS || !lote || !ind || !outd || !outd->data) return -1;
    size_t ne = c->red ? 1 : lote * (o12_loss_por_amostra(c->fn) ? 1 : c->n);
    float *esc = malloc(ne * sizeof(float));
    if (!esc) return -1;
    o12_vis v;
    if (o12_vista(outd, &v)) { free(esc); return -1; }
    for (size_t e = 0; e < ne; e++) esc[e] = (float)o12_le(outd, outd->data, e * (ods ? 1 : 1));
    int r = o12_loss_calc(c, lote, in, is, lab, ls, wts, wsz, 0, ind, ids, esc);
    free(esc);
    return r;
}
void *BNNSFilterCreateLayerLoss(const void *lp, const o12_fparams *fp) {
    if (!lp) return 0;
    const o12_p_loss *b = lp;
    uint32_t fn = b->function;
    if (fn < 1 || fn > 10 || fn == 5 || b->reduction > 4) return 0;
    size_t n = o12_contagem(&b->i);
    if (!n) return 0;
    o12_f_loss *c = (o12_f_loss *)o12_novo_filtro(sizeof *c, O12_K_LOSS);
    if (!c) return 0;
    c->fn = fn; c->red = b->reduction; c->i = b->i; c->o = b->o; c->n = n;
    if (fn == 1 || fn == 2 || fn == 4) c->k = ((const o12_p_loss1 *)lp)->k;
    if (fn == 4 && c->k <= 0) c->k = 1;
    c->f.ent = &c->i; c->f.sai = &c->o;
    (void)fp;
    return &c->f;
}

/* ======================= dropout ======================= */
typedef struct {
    o12_filtro f;
    o12_p_drop p;
    o12_vis v; size_t n;
    uint64_t estado;
    uint8_t *mascara; size_t lote_m;
} o12_f_drop;
static int o12_drop_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    o12_f_drop *c = (o12_f_drop *)f;
    if (!in || !out) return -1;
    size_t n = c->n;
    free(c->mascara);
    c->mascara = malloc(lote * n); c->lote_m = c->mascara ? lote : 0;
    float *z = malloc(n * sizeof(float));
    int r = c->mascara && z ? 0 : -1;
    double esc = 1.0 / (1.0 - c->p.rate);
    for (size_t k = 0; !r && k < lote; k++) {
        float *x = o12_ck(&c->p.i, in, k, is);
        if (!x) { r = -1; break; }
        /* uma decisão por grupo: as dimensões marcadas em control repetem a decisão */
        for (size_t e = 0; e < n; e++) {
            size_t idx = e, rep = 0, st = 1; int grupo = 0;
            for (int m = 0; m < c->v.n; m++) {
                size_t s = c->v.sz[m], q = idx % s; idx /= s;
                if (m < 4 && ((c->p.control >> m) & 1)) { if (q) grupo = 1; }
                else { rep += q * st; }
                st *= (m < 4 && ((c->p.control >> m) & 1)) ? 1 : s;
            }
            uint8_t keep;
            if (!grupo) keep = o12_uniforme(&c->estado) >= c->p.rate;
            else {
                /* recupera a decisão do primeiro elemento do grupo */
                size_t e0 = 0, mul = 1, id2 = e;
                for (int m = 0; m < c->v.n; m++) {
                    size_t s = c->v.sz[m], q = id2 % s; id2 /= s;
                    if (!(m < 4 && ((c->p.control >> m) & 1))) e0 += q * mul;
                    mul *= s;
                }
                keep = c->mascara[k * n + e0];
            }
            (void)rep;
            c->mascara[k * n + e] = keep;
            z[e] = keep ? (float)(x[e] * esc) : 0.0f;
        }
        free(x);
        r = o12_gk(&c->p.o, out, k, os, z, 0);
    }
    free(z);
    return r;
}
static int o12_drop_bk(o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                       const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    o12_f_drop *c = (o12_f_drop *)f;
    if (!ind || !ind->data || !c->mascara || c->lote_m != lote) return -1;
    double esc = 1.0 / (1.0 - c->p.rate);
    int r = 0;
    for (size_t k = 0; !r && k < lote; k++) {
        float *dy = o12_ck(outd, outd->data, k, ods);
        if (!dy) return -1;
        for (size_t e = 0; e < c->n; e++) dy[e] = c->mascara[k * c->n + e] ? (float)(dy[e] * esc) : 0.0f;
        r = o12_gk(ind, ind->data, k, ids, dy, 1);
        free(dy);
    }
    (void)in; (void)is; (void)out; (void)os; (void)wd; (void)bd;
    return r;
}
static void o12_drop_fim(o12_filtro *f) { free(((o12_f_drop *)f)->mascara); }
void *BNNSFilterCreateLayerDropout(const o12_p_drop *p, const o12_fparams *fp) {
    if (!p || p->rate < 0 || p->rate >= 1 || o12_contagem(&p->i) != o12_contagem(&p->o) || !o12_contagem(&p->i)) return 0;
    o12_f_drop *c = (o12_f_drop *)o12_novo_filtro(sizeof *c, O12_K_DROP);
    if (!c) return 0;
    c->p = *p; o12_vista(&p->i, &c->v); c->n = o12_contagem(&p->i);
    c->estado = p->seed ? p->seed : 0x243F6A8885A308D3ull ^ (uint64_t)(uintptr_t)c;
    c->f.ap = o12_drop_ap; c->f.bk = o12_drop_bk; c->f.fim = o12_drop_fim; c->f.ent = &c->p.i; c->f.sai = &c->p.o;
    (void)fp;
    return &c->f;
}

/* ======================= embedding ======================= */
typedef struct {
    o12_filtro f;
    o12_p_emb p;
    size_t item, nemb, nin;
    void *dono;
} o12_f_emb;
static int o12_emb_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    o12_f_emb *c = (o12_f_emb *)f;
    if (!in || !out) return -1;
    float *D = o12_carrega(&c->p.dict, c->p.dict.data), *z = malloc(c->item * c->nin * sizeof(float));
    o12_vis vi; o12_vista(&c->p.i, &vi);
    int r = D && z ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        const void *bi = o12_desloca(in, c->p.i.data_type, k * is);
        for (size_t j = 0; j < c->nin; j++) {
            int64_t q = o12_le_int(&c->p.i, bi, o12_pos(&vi, j));
            float *dst = z + j * c->item;
            if (q < 0 || (size_t)q >= c->nemb || (size_t)q == c->p.padding_idx) { memset(dst, 0, c->item * sizeof(float)); continue; }
            const float *src = D + (size_t)q * c->item;
            double esc = 1;
            if (c->p.max_norm > 0) {
                double pn = c->p.norm_type > 0 ? c->p.norm_type : 2, s = 0;
                for (size_t e = 0; e < c->item; e++) s += pow(fabs(src[e]), pn);
                double nn = pow(s, 1 / pn);
                if (nn > c->p.max_norm) esc = c->p.max_norm / (nn + 1e-7);
            }
            for (size_t e = 0; e < c->item; e++) dst[e] = (float)(src[e] * esc);
        }
        r = o12_gk(&c->p.o, out, k, os, z, 0);
    }
    free(D); free(z);
    return r;
}
/* retrocesso: o gradiente vai para o dicionário (weights_delta) */
static int o12_emb_bk(o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                      const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    o12_f_emb *c = (o12_f_emb *)f;
    if (!in || !wd || !wd->data) return -1;
    float *g = calloc(c->item * c->nemb, sizeof(float));
    size_t *freq = calloc(c->nemb, sizeof(size_t));
    o12_vis vi; o12_vista(&c->p.i, &vi);
    int r = g && freq ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        const void *bi = o12_desloca(in, c->p.i.data_type, k * is);
        for (size_t j = 0; j < c->nin; j++) {
            int64_t q = o12_le_int(&c->p.i, bi, o12_pos(&vi, j));
            if (q >= 0 && (size_t)q < c->nemb) freq[q]++;
        }
    }
    for (size_t k = 0; !r && k < lote; k++) {
        float *dy = o12_ck(outd, outd->data, k, ods);
        if (!dy) { r = -1; break; }
        const void *bi = o12_desloca(in, c->p.i.data_type, k * is);
        for (size_t j = 0; j < c->nin; j++) {
            int64_t q = o12_le_int(&c->p.i, bi, o12_pos(&vi, j));
            if (q < 0 || (size_t)q >= c->nemb || (size_t)q == c->p.padding_idx) continue;
            double esc = (c->p.flags & 1) && freq[q] ? 1.0 / freq[q] : 1;
            for (size_t e = 0; e < c->item; e++) g[(size_t)q * c->item + e] += (float)(dy[j * c->item + e] * esc);
        }
        free(dy);
    }
    if (!r) r = o12_grava_delta(wd, wd->data, g);
    free(g); free(freq);
    (void)ind; (void)ids; (void)out; (void)os; (void)bd;
    return r;
}
static void o12_emb_fim(o12_filtro *f) { free(((o12_f_emb *)f)->dono); }
static o12_nd *o12_emb_ptr(o12_filtro *f, uint32_t alvo) { return alvo == 0 ? &((o12_f_emb *)f)->p.dict : 0; }
void *BNNSFilterCreateLayerEmbedding(const o12_p_emb *p, const o12_fparams *fp) {
    if (!p || !p->dict.data || !(p->i.data_type & (O12_INTBIT | O12_UINTBIT))) return 0;
    o12_vis vd;
    if (o12_vista(&p->dict, &vd)) return 0;
    size_t nemb = vd.sz[vd.n - 1], tot = o12_contagem(&p->dict), item = nemb ? tot / nemb : 0, nin = o12_contagem(&p->i);
    if (!item || !nin || o12_contagem(&p->o) != item * nin) return 0;
    o12_f_emb *c = (o12_f_emb *)o12_novo_filtro(sizeof *c, O12_K_EMB);
    if (!c) return 0;
    c->p = *p; c->item = item; c->nemb = nemb; c->nin = nin;
    if (o12_copia_param(&c->p.dict, &p->dict, fp, &c->dono)) { free(c); return 0; }
    c->f.ap = o12_emb_ap; c->f.bk = o12_emb_bk; c->f.fim = o12_emb_fim; c->f.ponteiro = o12_emb_ptr;
    c->f.ent = &c->p.i; c->f.sai = &c->p.o;
    return &c->f;
}

/* ======================= padding ======================= */
typedef struct { o12_filtro f; o12_p_padding p; o12_vis vi, vo; size_t ni, no; size_t antes[O12_MAXD]; } o12_f_pad;
/* índice de entrada (contíguo) da posição e da saída; -1 = área de padding constante */
static long o12_pad_src(const o12_f_pad *c, size_t e) {
    size_t r = 0, st = 1;
    for (int m = 0; m < c->vo.n; m++) {
        size_t s = c->vo.sz[m], q = e % s; e /= s;
        long n = (long)c->vi.sz[m], x = (long)q - (long)c->antes[m];
        if (x < 0 || x >= n) {
            if (c->p.mode == 0) return -1;
            if (c->p.mode == 1) {      /* reflexão (sem repetir a borda) */
                long per = 2 * (n - 1); if (per <= 0) x = 0;
                else { x %= per; if (x < 0) x += per; if (x >= n) x = per - x; }
            } else {                   /* simétrico (repete a borda) */
                long per = 2 * n; x %= per; if (x < 0) x += per; if (x >= n) x = per - 1 - x;
            }
        }
        r += (size_t)x * st; st *= (size_t)n;
    }
    return (long)r;
}
static int o12_pad_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    o12_f_pad *c = (o12_f_pad *)f;
    if (!in || !out) return -1;
    /* o valor constante: os primeiros bytes de padding_value no tipo da saída */
    o12_nd t = c->p.o; uint32_t pv = c->p.value;
    double cval = o12_le(&t, &pv, 0);
    float *z = malloc(c->no * sizeof(float));
    int r = z ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *x = o12_ck(&c->p.i, in, k, is);
        if (!x) { r = -1; break; }
        for (size_t e = 0; e < c->no; e++) { long s = o12_pad_src(c, e); z[e] = s < 0 ? (float)cval : x[s]; }
        free(x);
        r = o12_gk(&c->p.o, out, k, os, z, 0);
    }
    free(z);
    return r;
}
static int o12_pad_bk(o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                      const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    o12_f_pad *c = (o12_f_pad *)f;
    if (!ind || !ind->data) return -1;
    float *g = malloc(c->ni * sizeof(float));
    int r = g ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *dy = o12_ck(outd, outd->data, k, ods);
        if (!dy) { r = -1; break; }
        memset(g, 0, c->ni * sizeof(float));
        for (size_t e = 0; e < c->no; e++) { long s = o12_pad_src(c, e); if (s >= 0) g[s] += dy[e]; }
        free(dy);
        r = o12_gk(ind, ind->data, k, ids, g, 1);
    }
    free(g);
    (void)in; (void)is; (void)out; (void)os; (void)wd; (void)bd;
    return r;
}
void *BNNSFilterCreateLayerPadding(const o12_p_padding *p, const o12_fparams *fp) {
    if (!p || p->mode > 2 || p->i.data_type != p->o.data_type) return 0;
    o12_f_pad *c = (o12_f_pad *)o12_novo_filtro(sizeof *c, O12_K_PAD);
    if (!c) return 0;
    c->p = *p;
    if (o12_vista(&p->i, &c->vi) || o12_vista(&p->o, &c->vo) || c->vi.n != c->vo.n) { free(c); return 0; }
    int r = c->vi.n, fm = o12_primeiro_maior(p->i.layout);
    for (int k = 0; k < r; k++) {
        int m = fm ? r - 1 - k : k;
        if (p->i.size[k] + p->pad[k][0] + p->pad[k][1] != p->o.size[k]) { free(c); return 0; }
        if (p->mode == 1 && (p->pad[k][0] >= p->i.size[k] || p->pad[k][1] >= p->i.size[k])) { free(c); return 0; }
        if (p->mode == 2 && (p->pad[k][0] > p->i.size[k] || p->pad[k][1] > p->i.size[k])) { free(c); return 0; }
        c->antes[m] = p->pad[k][0];
    }
    c->ni = o12_contagem(&p->i); c->no = o12_contagem(&p->o);
    c->f.ap = o12_pad_ap; c->f.bk = o12_pad_bk; c->f.ent = &c->p.i; c->f.sai = &c->p.o;
    (void)fp;
    return &c->f;
}

/* ======================= permutação ======================= */
typedef struct { o12_filtro f; o12_p_perm p; int r; size_t n; } o12_f_perm;
/* índice lógico (size[]) -> deslocamento contíguo na ordem física */
static size_t o12_log_para_fis(const o12_nd *d, const size_t *idx, int r) {
    int fm = o12_primeiro_maior(d->layout);
    size_t off = 0, st = 1;
    for (int m = 0; m < r; m++) { int k = fm ? r - 1 - m : m; off += idx[k] * st; st *= d->size[k]; }
    return off;
}
static void o12_perm_copia(const o12_f_perm *c, const float *x, float *y, int inverso) {
    size_t idx_o[O12_MAXD], idx_i[O12_MAXD];
    for (size_t e = 0; e < c->n; e++) {
        size_t t = e;   /* e percorre a saída em ordem lógica, size[0] mais rápido */
        for (int k = 0; k < c->r; k++) { idx_o[k] = t % c->p.o.size[k]; t /= c->p.o.size[k]; }
        for (int k = 0; k < c->r; k++) idx_i[c->p.perm[k]] = idx_o[k];
        size_t po = o12_log_para_fis(&c->p.o, idx_o, c->r), pi = o12_log_para_fis(&c->p.i, idx_i, c->r);
        if (!inverso) y[po] = x[pi]; else y[pi] += x[po];
    }
}
static int o12_perm_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    o12_f_perm *c = (o12_f_perm *)f;
    if (!in || !out) return -1;
    float *y = malloc(c->n * sizeof(float));
    int r = y ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *x = o12_ck(&c->p.i, in, k, is);
        if (!x) { r = -1; break; }
        o12_perm_copia(c, x, y, 0); free(x);
        r = o12_gk(&c->p.o, out, k, os, y, 0);
    }
    free(y);
    return r;
}
int BNNSPermuteFilterApplyBackwardBatch(void *p, size_t lote, o12_nd *ind, size_t ids, const o12_nd *outd, size_t ods) {
    o12_f_perm *c = (o12_f_perm *)o12_filtro_de(p);
    if (!c || c->f.tipo != O12_K_PERM || !ind || !ind->data || !outd || !outd->data) return -1;
    float *g = malloc(c->n * sizeof(float));
    int r = g ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *dy = o12_ck(outd, outd->data, k, ods);
        if (!dy) { r = -1; break; }
        memset(g, 0, c->n * sizeof(float));
        o12_perm_copia(c, dy, g, 1); free(dy);
        r = o12_gk(ind, ind->data, k, ids, g, 1);
    }
    free(g);
    return r;
}
static int o12_perm_bk(o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                       const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    (void)in; (void)is; (void)out; (void)os; (void)wd; (void)bd;
    return BNNSPermuteFilterApplyBackwardBatch(f, lote, ind, ids, outd, ods);
}
void *BNNSFilterCreateLayerPermute(const o12_p_perm *p, const o12_fparams *fp) {
    if (!p) return 0;
    int r = o12_rank(p->i.layout);
    if (!r || r != o12_rank(p->o.layout) || p->i.data_type != p->o.data_type) return 0;
    int visto[O12_MAXD] = {0};
    for (int k = 0; k < r; k++) {
        if (p->perm[k] >= (size_t)r || visto[p->perm[k]]) return 0;
        visto[p->perm[k]] = 1;
        if (p->o.size[k] != p->i.size[p->perm[k]]) return 0;
    }
    o12_f_perm *c = (o12_f_perm *)o12_novo_filtro(sizeof *c, O12_K_PERM);
    if (!c) return 0;
    c->p = *p; c->r = r; c->n = o12_contagem(&p->i);
    c->f.ap = o12_perm_ap; c->f.bk = o12_perm_bk; c->f.ent = &c->p.i; c->f.sai = &c->p.o;
    (void)fp;
    return &c->f;
}

/* ======================= contração de tensores (e Gram) ======================= */
/* operandos: letras de índice em ordem (a k-ésima letra é size[k]); '*' no começo ou no fim casa as dimensões extras */
typedef struct { char nome; char idx[O12_MAXD]; int n; int curinga; /* 0 nenhum, 1 começo, 2 fim */ } o12_op;
typedef struct {
    o12_filtro f;
    o12_p_tc p;
    o12_op op[3]; int nops;        /* op[0], op[1] entradas (op[1] pode faltar), op[2] saída */
    int a_peso, b_peso, mesmo;
    char letras[26 + O12_MAXD]; size_t tam[26 + O12_MAXD]; int nl;
    int lmap[3][O12_MAXD];         /* letra (índice em letras) de cada dimensão de cada operando */
    void *dono_a, *dono_b;
} o12_f_tc;
static const char *o12_tc_op(const char *s, o12_op *o) {
    while (*s == ' ') s++;
    if (!*s || s[1] != '_') return 0;
    o->nome = s[0]; s += 2; o->n = 0; o->curinga = 0;
    while (*s && *s != ',' && *s != ' ' && *s != '-') {
        if (*s == '*') o->curinga = o->n ? 2 : 1;
        else if (*s >= 'a' && *s <= 'z' && o->n < O12_MAXD) o->idx[o->n++] = *s;
        else return 0;
        s++;
    }
    while (*s == ' ') s++;
    return s;
}
static int o12_tc_prepara(o12_f_tc *c) {
    const char *s = c->p.op;
    if (!s) return -1;
    s = o12_tc_op(s, &c->op[0]); if (!s) return -1;
    c->nops = 1;
    if (*s == ',') { s = o12_tc_op(s + 1, &c->op[1]); if (!s) return -1; c->nops = 2; }
    if (s[0] != '-' || s[1] != '>') return -1;
    s = o12_tc_op(s + 2, &c->op[2]); if (!s) return -1;
    const o12_nd *d[3] = {&c->p.a, c->nops == 2 ? &c->p.b : 0, &c->p.o};
    int ext = -1;                  /* número de dimensões do curinga */
    c->nl = 0;
    for (int j = 0; j < 3; j++) {
        if (j == 1 && c->nops < 2) continue;
        int r = o12_rank(d[j]->layout);
        if (!r) return -1;
        int ne = r - c->op[j].n;
        if (c->op[j].curinga) { if (ne < 0 || (ext >= 0 && ext != ne)) return -1; ext = ne; }
        else if (ne) return -1;
        for (int k = 0; k < r; k++) {
            char L; int li;
            int pos = c->op[j].curinga == 1 ? k - ne : k;
            if (c->op[j].curinga && ((c->op[j].curinga == 1 && k < ne) || (c->op[j].curinga == 2 && k >= c->op[j].n)))
                L = (char)('A' + (c->op[j].curinga == 1 ? k : k - c->op[j].n));
            else L = c->op[j].idx[pos];
            for (li = 0; li < c->nl; li++) if (c->letras[li] == L) break;
            size_t sz = d[j]->size[k];
            if (li == c->nl) { c->letras[c->nl] = L; c->tam[c->nl++] = sz; }
            else if (c->tam[li] != sz) { if (c->tam[li] == 1) c->tam[li] = sz; else if (sz != 1) return -1; }
            c->lmap[j][k] = li;
        }
    }
    c->a_peso = c->op[0].nome == 'w'; c->b_peso = c->nops == 2 && c->op[1].nome == 'w';
    c->mesmo = c->nops == 2 && c->op[0].nome == c->op[1].nome;
    if (c->a_peso && c->b_peso) return -1;
    return 0;
}
static size_t o12_tc_off(const o12_f_tc *c, int j, const o12_nd *d, const size_t *val) {
    int r = o12_rank(d->layout), fm = o12_primeiro_maior(d->layout);
    size_t off = 0, st = 1;
    for (int m = 0; m < r; m++) {
        int k = fm ? r - 1 - m : m;
        size_t v = d->size[k] == 1 ? 0 : val[c->lmap[j][k]];
        off += v * st; st *= d->size[k];
    }
    return off;
}
static void o12_tc_calc(const o12_f_tc *c, const float *A, const float *B, float *O, int modo, float *gA, float *gB,
                        const float *dO) {
    /* percorre todas as combinações de letras */
    size_t tot = 1, val[26 + O12_MAXD];
    for (int l = 0; l < c->nl; l++) tot *= c->tam[l];
    if (modo == 0) { size_t no = o12_contagem(&c->p.o); for (size_t e = 0; e < no; e++) O[e] = 0; }
    for (size_t t = 0; t < tot; t++) {
        size_t u = t;
        for (int l = 0; l < c->nl; l++) { val[l] = u % c->tam[l]; u /= c->tam[l]; }
        size_t pa = o12_tc_off(c, 0, &c->p.a, val), po = o12_tc_off(c, 2, &c->p.o, val), pb = 0;
        double a = A[pa], b = 1;
        if (c->nops == 2) { pb = o12_tc_off(c, 1, &c->p.b, val); b = B[pb]; }
        if (modo == 0) O[po] += (float)(c->p.alpha * a * b);
        else {
            double d = dO[po] * c->p.alpha;
            if (gA) gA[pa] += (float)(d * b);
            if (gB && c->nops == 2) gB[pb] += (float)(d * a);
        }
    }
}
static int o12_tc_ap2(o12_filtro *f, size_t lote, const void *a, size_t as, const void *b, size_t bs, void *out, size_t os) {
    o12_f_tc *c = (o12_f_tc *)f;
    if (!out) return -1;
    size_t no = o12_contagem(&c->p.o);
    float *O = malloc(no * sizeof(float));
    int r = O ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *A = c->a_peso ? o12_carrega(&c->p.a, c->p.a.data) : a ? o12_ck(&c->p.a, a, k, as) : 0;
        float *B = 0;
        if (c->nops == 2) B = c->b_peso ? o12_carrega(&c->p.b, c->p.b.data) : c->mesmo ? 0 : b ? o12_ck(&c->p.b, b, k, bs) : 0;
        if (c->mesmo && A) { B = malloc(o12_contagem(&c->p.a) * sizeof(float)); if (B) memcpy(B, A, o12_contagem(&c->p.a) * sizeof(float)); }
        if (!A || (c->nops == 2 && !B)) { free(A); free(B); r = -1; break; }
        o12_tc_calc(c, A, B, O, 0, 0, 0, 0);
        if (c->p.beta == 1.0f) {
            float *old = o12_ck(&c->p.o, out, k, os);
            if (old) { for (size_t e = 0; e < no; e++) O[e] += old[e]; free(old); }
        }
        free(A); free(B);
        r = o12_gk(&c->p.o, out, k, os, O, 0);
    }
    free(O);
    return r;
}
static int o12_tc_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    o12_f_tc *c = (o12_f_tc *)f;
    if (c->nops == 2 && !c->a_peso && !c->b_peso && !c->mesmo) return -1;
    if (c->a_peso) return o12_tc_ap2(f, lote, 0, 0, in, is, out, os);
    return o12_tc_ap2(f, lote, in, is, in, is, out, os);
}
static int o12_tc_bk2(o12_filtro *f, size_t lote, const void *a, size_t as, o12_nd *ad, size_t ads, const void *b,
                      size_t bs, o12_nd *bd_, size_t bds, const void *out, size_t os, const o12_nd *outd, size_t ods,
                      o12_nd *wd, o12_nd *bd) {
    o12_f_tc *c = (o12_f_tc *)f;
    size_t na = o12_contagem(&c->p.a), nb = c->nops == 2 ? o12_contagem(&c->p.b) : 0;
    float *gA = calloc(na, sizeof(float)), *gB = calloc(nb ? nb : 1, sizeof(float));
    float *gW = calloc((c->a_peso ? na : nb) ? (c->a_peso ? na : nb) : 1, sizeof(float));
    int r = gA && gB && gW ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *A = c->a_peso ? o12_carrega(&c->p.a, c->p.a.data) : a ? o12_ck(&c->p.a, a, k, as) : 0;
        float *B = 0, *dO = o12_ck(outd, outd->data, k, ods);
        if (c->nops == 2) B = c->b_peso ? o12_carrega(&c->p.b, c->p.b.data) : c->mesmo ? 0 : b ? o12_ck(&c->p.b, b, k, bs) : 0;
        if (c->mesmo && A) { B = malloc(na * sizeof(float)); if (B) memcpy(B, A, na * sizeof(float)); }
        if (!A || !dO || (c->nops == 2 && !B)) { free(A); free(B); free(dO); r = -1; break; }
        float *ga = c->a_peso ? gW : gA, *gb = c->b_peso ? gW : gB;
        if (!c->a_peso) memset(gA, 0, na * sizeof(float));
        if (!c->b_peso && nb) memset(gB, 0, nb * sizeof(float));
        o12_tc_calc(c, A, B, 0, 1, ga, gb, dO);
        if (c->mesmo) for (size_t e = 0; e < na; e++) gA[e] += gB[e];
        if (!c->a_peso && ad && ad->data) r = o12_gk(ad, ad->data, k, ads, gA, 1);
        if (!r && !c->b_peso && !c->mesmo && nb && bd_ && bd_->data) r = o12_gk(bd_, bd_->data, k, bds, gB, 1);
        free(A); free(B); free(dO);
    }
    if (!r && (c->a_peso || c->b_peso) && wd && wd->data) r = o12_grava_delta(wd, wd->data, gW);
    free(gA); free(gB); free(gW);
    (void)out; (void)os; (void)bd;
    return r;
}
static int o12_tc_bk(o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                     const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    o12_f_tc *c = (o12_f_tc *)f;
    if (c->a_peso) return o12_tc_bk2(f, lote, 0, 0, 0, 0, in, is, ind, ids, out, os, outd, ods, wd, bd);
    return o12_tc_bk2(f, lote, in, is, ind, ids, in, is, 0, 0, out, os, outd, ods, wd, bd);
}
static void o12_tc_fim(o12_filtro *f) { o12_f_tc *c = (o12_f_tc *)f; free(c->dono_a); free(c->dono_b); }
static o12_filtro *o12_cria_tc(const o12_p_tc *p, const o12_fparams *fp, int tipo) {
    if (!p || (p->beta != 0.0f && p->beta != 1.0f)) return 0;
    o12_f_tc *c = (o12_f_tc *)o12_novo_filtro(sizeof *c, tipo);
    if (!c) return 0;
    c->p = *p;
    if (o12_tc_prepara(c)) { free(c); return 0; }
    if ((c->a_peso && o12_copia_param(&c->p.a, &p->a, fp, &c->dono_a)) || (c->b_peso && o12_copia_param(&c->p.b, &p->b, fp, &c->dono_b))) {
        o12_tc_fim(&c->f); free(c); return 0;
    }
    c->f.ap = o12_tc_ap; c->f.ap2 = o12_tc_ap2; c->f.bk = o12_tc_bk; c->f.bk2 = o12_tc_bk2; c->f.fim = o12_tc_fim;
    c->f.ent = c->a_peso ? &c->p.b : &c->p.a; c->f.sai = &c->p.o;
    return &c->f;
}
void *BNNSFilterCreateLayerTensorContraction(const o12_p_tc *p, const o12_fparams *fp) { return o12_cria_tc(p, fp, O12_K_TC); }
void *BNNSFilterCreateLayerGram(const o12_p_gram *p, const o12_fparams *fp) {
    if (!p) return 0;
    o12_p_tc t; memset(&t, 0, sizeof t);
    t.op = "x_*ijf, x_*ijc -> G_*fc"; t.alpha = p->alpha; t.beta = 0; t.a = p->i; t.b = p->i; t.o = p->o;
    o12_filtro *f = o12_cria_tc(&t, fp, O12_K_GRAM);
    return f;
}
