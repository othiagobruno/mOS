/*
 * mOS — BNNS (Accelerate), onda 12: operações diretas e utilitários. Otimizadores (BNNSOptimizerStep com SGD e as três
 * variantes de momento, Adam, AdamW, AMSGrad, RMSProp, com e sem recorte), recortes e normas, multiplicação de matrizes
 * (com broadcast), transposição, redução (camada e direta), quantização, redimensionamento, comparação, tile, top-k,
 * gather/scatter, shuffle de pixels, banda, gerador de números aleatórios, vizinhos mais próximos e as opções de
 * compilação do BNNSGraph. Fórmulas dos comentários de bnns.h/bnns_constants.h/bnns_structures.h. Código original (MIT).
 */
#include "bnns_onda12.h"

/* ---- índices lógicos ---- */
/* tensor carregado em float na ordem física; passo físico de cada dimensão lógica k */
typedef struct { int r; size_t sz[O12_MAXD]; size_t pas[O12_MAXD]; size_t n; } o12_lg;
static int o12_lg_de(const o12_nd *d, o12_lg *g) {
    int r = o12_rank(d->layout), fm = o12_primeiro_maior(d->layout);
    if (!r) return -1;
    size_t p[O12_MAXD], acc = 1;
    for (int m = 0; m < r; m++) { int k = fm ? r - 1 - m : m; p[m] = acc; acc *= d->size[k] ? d->size[k] : 1; }
    g->r = r; g->n = acc;
    for (int k = 0; k < r; k++) { int m = fm ? r - 1 - k : k; g->sz[k] = d->size[k] ? d->size[k] : 1; g->pas[k] = p[m]; }
    return 0;
}
static size_t o12_lg_off(const o12_lg *g, const size_t *idx) {
    size_t o = 0;
    for (int k = 0; k < g->r; k++) o += idx[k] * g->pas[k];
    return o;
}
/* e-ésimo índice lógico (size[0] mais rápido) */
static void o12_lg_idx(const o12_lg *g, size_t e, size_t *idx) {
    for (int k = 0; k < g->r; k++) { idx[k] = e % g->sz[k]; e /= g->sz[k]; }
}

/* ======================= redução ======================= */
static int o12_red_valida(uint32_t fn) { return fn <= 16 && fn != 15; }
static int o12_reduz(const o12_p_red *p, const void *in, void *out, const void *wdata) {
    o12_lg gi, go;
    if (o12_lg_de(&p->i, &gi) || o12_lg_de(&p->o, &go) || gi.r != go.r) return -1;
    for (int k = 0; k < gi.r; k++) if (go.sz[k] != gi.sz[k] && go.sz[k] != 1) return -1;
    float *x = o12_carrega(&p->i, in), *w = 0;
    if (!x) return -1;
    if (p->func == 5 && wdata) { w = o12_carrega(&p->w, wdata); if (!w) { free(x); return -1; } }
    double *acc = calloc(go.n, sizeof(double)), *aux = calloc(go.n, sizeof(double));
    size_t *cnt = calloc(go.n, sizeof(size_t));
    float *y = malloc(go.n * sizeof(float));
    int r = acc && aux && cnt && y ? 0 : -1;
    size_t idx[O12_MAXD], io[O12_MAXD];
    if (!r) {
        uint32_t fn = p->func;
        for (size_t e = 0; e < go.n; e++) {
            acc[e] = fn == 0 ? -1e300 : fn == 1 ? 1e300 : fn == 14 ? 1 : fn == 11 ? 1 : 0;
            aux[e] = -1e300;
        }
        if (fn == 13) {            /* logsumexp estável: primeiro o máximo */
            for (size_t e = 0; e < gi.n; e++) {
                o12_lg_idx(&gi, e, idx);
                for (int k = 0; k < gi.r; k++) io[k] = go.sz[k] == 1 ? 0 : idx[k];
                size_t q = o12_lg_off(&go, io); double v = x[o12_lg_off(&gi, idx)];
                if (v > aux[q]) aux[q] = v;
            }
        }
        for (size_t e = 0; e < gi.n; e++) {
            o12_lg_idx(&gi, e, idx);
            size_t pi = o12_lg_off(&gi, idx);
            for (int k = 0; k < gi.r; k++) io[k] = go.sz[k] == 1 ? 0 : idx[k];
            size_t q = o12_lg_off(&go, io), pos = 0, mul = 1;
            for (int k = 0; k < gi.r; k++) if (go.sz[k] == 1) { pos += idx[k] * mul; mul *= gi.sz[k]; }
            double v = x[pi];
            switch (fn) {
            case 0: if (v > acc[q]) acc[q] = v; break;
            case 1: if (v < acc[q]) acc[q] = v; break;
            case 2: if (cnt[q] == 0 || v > aux[q]) { aux[q] = v; acc[q] = (double)pos; } cnt[q] = 1; break;
            case 3: if (cnt[q] == 0 || v < aux[q]) { aux[q] = v; acc[q] = (double)pos; } cnt[q] = 1; break;
            case 4: acc[q] += v; cnt[q]++; break;
            case 5: if (!w || w[pi] != 0) { acc[q] += v; cnt[q]++; } break;
            case 6: acc[q] += v; break;
            case 7: acc[q] += v * v; break;
            case 8: acc[q] += log(v + p->epsilon); break;
            case 9: acc[q] += fabs(v); break;
            case 10: if (v != 0) acc[q] = 1; break;
            case 11: if (v == 0) acc[q] = 0; break;
            case 12: acc[q] += v * v; break;
            case 13: acc[q] += exp(v - aux[q]); break;
            case 14: acc[q] *= v; break;
            case 16: acc[q] += v; break;
            }
        }
        for (size_t e = 0; e < go.n; e++) {
            double v = acc[e];
            if (fn == 4 || fn == 5) v = cnt[e] ? v / (double)cnt[e] : 0;
            else if (fn == 12) v = sqrt(v);
            else if (fn == 13) v = log(v) + aux[e];
            else if (fn == 16) v = log(v);
            y[e] = (float)v;
        }
        /* argmax/argmin em saída inteira: índice cru */
        if ((fn == 2 || fn == 3) && (p->o.data_type & (O12_INTBIT | O12_UINTBIT))) {
            o12_vis vo; o12_vista(&p->o, &vo);
            for (size_t e = 0; e < go.n; e++) o12_es_int(&p->o, out, o12_pos(&vo, e), (int64_t)y[e]);
        } else r = o12_grava(&p->o, out, y, 0);
    }
    free(x); free(w); free(acc); free(aux); free(cnt); free(y);
    return r;
}
int BNNSDirectApplyReduction(const o12_p_red *p, const o12_fparams *fp) {
    (void)fp;
    if (!p || !o12_red_valida(p->func) || !p->i.data || !p->o.data) return -1;
    return o12_reduz(p, p->i.data, p->o.data, p->w.data);
}
typedef struct { o12_filtro f; o12_p_red p; } o12_f_red;
static int o12_red_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    o12_f_red *c = (o12_f_red *)f;
    if (!in || !out) return -1;
    for (size_t k = 0; k < lote; k++) {
        const void *w = c->p.w.data ? o12_desloca(c->p.w.data, c->p.w.data_type, 0) : 0;
        if (o12_reduz(&c->p, o12_desloca(in, c->p.i.data_type, k * is), (void *)o12_desloca(out, c->p.o.data_type, k * os), w))
            return -1;
    }
    return 0;
}
void *BNNSFilterCreateLayerReduction(const o12_p_red *p, const o12_fparams *fp) {
    (void)fp;
    if (!p || !o12_red_valida(p->func)) return 0;
    o12_lg gi, go;
    if (o12_lg_de(&p->i, &gi) || o12_lg_de(&p->o, &go) || gi.r != go.r) return 0;
    o12_f_red *c = (o12_f_red *)o12_novo_filtro(sizeof *c, O12_K_RED);
    if (!c) return 0;
    c->p = *p; c->f.ap = o12_red_ap; c->f.ent = &c->p.i; c->f.sai = &c->p.o;
    return &c->f;
}

/* ======================= quantização ======================= */
/* y = scale·x + bias (quantizar) ou (x − bias)/scale; scale e bias escalares ou por eixo (axis_mask) */
int o12_quantiza(const o12_p_quant *q, size_t lote, const void *in, size_t is, void *out, size_t os) {
    if (!q || q->func > 1 || !in || !out) return -1;
    o12_lg gi;
    if (o12_lg_de(&q->i, &gi) || o12_contagem(&q->o) != gi.n) return -1;
    float *S = q->scale.data ? o12_carrega(&q->scale, q->scale.data) : 0;
    float *B = q->bias.data ? o12_carrega(&q->bias, q->bias.data) : 0;
    size_t ns = q->scale.data ? o12_contagem(&q->scale) : 0, nb = q->bias.data ? o12_contagem(&q->bias) : 0;
    float *y = malloc(gi.n * sizeof(float));
    int r = y && (!q->scale.data || S) && (!q->bias.data || B) ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *x = o12_carrega(&q->i, o12_desloca(in, q->i.data_type, k * is));
        if (!x) { r = -1; break; }
        size_t idx[O12_MAXD];
        for (size_t e = 0; e < gi.n; e++) {
            o12_lg_idx(&gi, e, idx);
            size_t a = 0, mul = 1;   /* índice no vetor de escala: as dimensões marcadas em axis_mask */
            for (int d = 0; d < gi.r; d++) if ((q->axis_mask >> d) & 1) { a += idx[d] * mul; mul *= gi.sz[d]; }
            double s = ns ? S[ns == 1 ? 0 : a % ns] : 1, b = nb ? B[nb == 1 ? 0 : a % nb] : 0;
            size_t p = o12_lg_off(&gi, idx);
            y[p] = (float)(q->func == 0 ? s * x[p] + b : (x[p] - b) / s);
        }
        free(x);
        r = o12_grava(&q->o, (void *)o12_desloca(out, q->o.data_type, k * os), y, 0);
    }
    free(S); free(B); free(y);
    return r;
}
int BNNSDirectApplyQuantizer(const o12_p_quant *q, const o12_fparams *fp, size_t lote, size_t is, size_t os) {
    (void)fp;
    if (!q) return -1;
    return o12_quantiza(q, lote ? lote : 1, q->i.data, is, q->o.data, os);
}

/* ======================= redimensionamento ======================= */
typedef struct { o12_filtro f; o12_p_resize p; o12_lg gi, go; } o12_f_rs;
static double o12_rs_coord(const o12_f_rs *c, int k, size_t o) {
    size_t ni = c->gi.sz[k], no = c->go.sz[k];
    if (ni == no) return (double)o;
    if (c->p.align_corners) return no > 1 ? (double)o * (double)(ni - 1) / (double)(no - 1) : 0;
    double v = ((double)o + 0.5) * (double)ni / (double)no - 0.5;
    return v < 0 ? 0 : v;
}
static void o12_rs_amostra(const o12_f_rs *c, const float *x, float *y, float *gx, const float *dy) {
    size_t io[O12_MAXD], ii[O12_MAXD];
    for (size_t e = 0; e < c->go.n; e++) {
        o12_lg_idx(&c->go, e, io);
        size_t po = o12_lg_off(&c->go, io);
        if (c->p.method == 0) {
            for (int k = 0; k < c->gi.r; k++) {
                size_t ni = c->gi.sz[k], no = c->go.sz[k];
                size_t v = c->p.align_corners && no > 1 ? (size_t)floor(io[k] * (double)(ni - 1) / (no - 1))
                                                        : (size_t)floor((double)io[k] * ni / no);
                ii[k] = v < ni ? v : ni - 1;
            }
            size_t pi = o12_lg_off(&c->gi, ii);
            if (y) y[po] = x[pi]; else gx[pi] += dy[po];
            continue;
        }
        /* linear em cada dimensão que muda de tamanho */
        int dims[O12_MAXD], nd = 0; size_t lo[O12_MAXD], hi[O12_MAXD]; double fr[O12_MAXD];
        for (int k = 0; k < c->gi.r; k++) {
            if (c->gi.sz[k] == c->go.sz[k]) { ii[k] = io[k]; continue; }
            double v = o12_rs_coord(c, k, io[k]);
            size_t l = (size_t)floor(v); if (l >= c->gi.sz[k]) l = c->gi.sz[k] - 1;
            size_t h = l + 1 < c->gi.sz[k] ? l + 1 : l;
            lo[nd] = l; hi[nd] = h; fr[nd] = v - (double)l; dims[nd++] = k;
        }
        double s = 0;
        for (int m = 0; m < (1 << nd); m++) {
            double wgt = 1;
            for (int t = 0; t < nd; t++) {
                int b = (m >> t) & 1;
                ii[dims[t]] = b ? hi[t] : lo[t];
                wgt *= b ? fr[t] : 1 - fr[t];
            }
            size_t pi = o12_lg_off(&c->gi, ii);
            if (y) s += wgt * x[pi]; else gx[pi] += (float)(wgt * dy[po]);
        }
        if (y) y[po] = (float)s;
    }
}
static int o12_rs_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    o12_f_rs *c = (o12_f_rs *)f;
    if (!in || !out) return -1;
    float *y = malloc(c->go.n * sizeof(float));
    int r = y ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *x = o12_carrega(&c->p.i, o12_desloca(in, c->p.i.data_type, k * is));
        if (!x) { r = -1; break; }
        o12_rs_amostra(c, x, y, 0, 0); free(x);
        r = o12_grava(&c->p.o, (void *)o12_desloca(out, c->p.o.data_type, k * os), y, 0);
    }
    free(y);
    return r;
}
static int o12_rs_bk(o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                     const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    o12_f_rs *c = (o12_f_rs *)f;
    (void)in; (void)is; (void)out; (void)os; (void)wd; (void)bd;
    if (!ind || !ind->data || !outd || !outd->data) return -1;
    float *g = malloc(c->gi.n * sizeof(float));
    int r = g ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *dy = o12_carrega(outd, o12_desloca(outd->data, outd->data_type, k * ods));
        if (!dy) { r = -1; break; }
        memset(g, 0, c->gi.n * sizeof(float));
        o12_rs_amostra(c, 0, 0, g, dy); free(dy);
        r = o12_grava_delta(ind, (void *)o12_desloca(ind->data, ind->data_type, k * ids), g);
    }
    free(g);
    return r;
}
void *BNNSFilterCreateLayerResize(const o12_p_resize *p, const o12_fparams *fp) {
    (void)fp;
    if (!p || p->method > 1) return 0;
    o12_f_rs *c = (o12_f_rs *)o12_novo_filtro(sizeof *c, O12_K_RESIZE);
    if (!c) return 0;
    c->p = *p;
    if (o12_lg_de(&p->i, &c->gi) || o12_lg_de(&p->o, &c->go) || c->gi.r != c->go.r) { free(c); return 0; }
    c->f.ap = o12_rs_ap; c->f.bk = o12_rs_bk; c->f.ent = &c->p.i; c->f.sai = &c->p.o;
    return &c->f;
}

/* ======================= normas e recortes ======================= */
/* bit k de axis_flags = dimensão lógica k reduzida; a saída tem tamanho 1 nessas dimensões */
static int o12_norma_eixos(const o12_nd *src, uint32_t flags, const float *x, double *nq, const o12_lg *g, const o12_lg *go) {
    size_t idx[O12_MAXD], io[O12_MAXD];
    for (size_t e = 0; e < g->n; e++) {
        o12_lg_idx(g, e, idx);
        for (int k = 0; k < g->r; k++) io[k] = ((flags >> k) & 1) ? 0 : idx[k];
        double v = x[o12_lg_off(g, idx)];
        nq[o12_lg_off(go, io)] += v * v;
    }
    (void)src;
    return 0;
}
static void o12_lg_reduzido(const o12_lg *g, uint32_t flags, o12_lg *go) {
    size_t acc = 1;
    go->r = g->r;
    for (int k = 0; k < g->r; k++) { go->sz[k] = ((flags >> k) & 1) ? 1 : g->sz[k]; }
    /* passos contíguos no mesmo sentido que o original */
    int ordem[O12_MAXD];
    for (int k = 0; k < g->r; k++) ordem[k] = k;
    for (int a = 0; a < g->r; a++) for (int b = a + 1; b < g->r; b++)
        if (g->pas[ordem[b]] < g->pas[ordem[a]]) { int t = ordem[a]; ordem[a] = ordem[b]; ordem[b] = t; }
    for (int m = 0; m < g->r; m++) { go->pas[ordem[m]] = acc; acc *= go->sz[ordem[m]]; }
    go->n = acc;
}
/* axis_flags 0 = todas as dimensões */
static uint32_t o12_eixos(uint32_t f) { return f ? f : 0xFFu; }
int BNNSComputeNorm(o12_nd *dest, const o12_nd *src, uint32_t norm_type, uint32_t axis_flags) {
    axis_flags = o12_eixos(axis_flags);
    if (!dest || !src || norm_type != 1 || !dest->data || !src->data) return -1;
    o12_lg g, go;
    if (o12_lg_de(src, &g)) return -1;
    o12_lg_reduzido(&g, axis_flags, &go);
    if (o12_contagem(dest) != go.n) return -1;
    float *x = o12_carrega(src, src->data), *y = malloc(go.n * sizeof(float));
    double *nq = calloc(go.n, sizeof(double));
    int r = x && y && nq ? 0 : -1;
    if (!r) {
        o12_norma_eixos(src, axis_flags, x, nq, &g, &go);
        for (size_t e = 0; e < go.n; e++) y[e] = (float)sqrt(nq[e]);
        r = o12_grava(dest, dest->data, y, 0);
    }
    free(x); free(y); free(nq);
    return r;
}
int BNNSComputeNormBackward(const void *in, o12_nd *in_delta, const void *out, const o12_nd *out_delta,
                            uint32_t norm_type, uint32_t axis_flags) {
    axis_flags = o12_eixos(axis_flags);
    if (!in || !in_delta || !in_delta->data || !out_delta || !out_delta->data || norm_type != 1) return -1;
    o12_lg g, go;
    if (o12_lg_de(in_delta, &g)) return -1;
    o12_lg_reduzido(&g, axis_flags, &go);
    float *x = o12_carrega(in_delta, in), *dy = o12_carrega(out_delta, out_delta->data), *gx = malloc(g.n * sizeof(float));
    float *y = out ? o12_carrega(out_delta, out) : 0;
    double *nq = 0;
    int r = x && dy && gx ? 0 : -1;
    if (!r && !y) {                /* sem a saída: recalcula a norma */
        nq = calloc(go.n, sizeof(double));
        if (!nq) r = -1; else o12_norma_eixos(in_delta, axis_flags, x, nq, &g, &go);
    }
    if (!r) {
        size_t idx[O12_MAXD], io[O12_MAXD];
        for (size_t e = 0; e < g.n; e++) {
            o12_lg_idx(&g, e, idx);
            for (int k = 0; k < g.r; k++) io[k] = ((axis_flags >> k) & 1) ? 0 : idx[k];
            size_t q = o12_lg_off(&go, io), p = o12_lg_off(&g, idx);
            double n = y ? y[q] : sqrt(nq[q]);
            gx[p] = n > 0 ? (float)(dy[q] * x[p] / n) : 0.0f;
        }
        r = o12_grava_delta(in_delta, in_delta->data, gx);
    }
    free(x); free(dy); free(gx); free(y); free(nq);
    return r;
}
int BNNSClipByValue(o12_nd *dest, const o12_nd *src, float lo, float hi) {
    if (!dest || !src || !dest->data || !src->data || o12_contagem(dest) != o12_contagem(src) || lo > hi) return -1;
    size_t n = o12_contagem(src);
    float *x = o12_carrega(src, src->data);
    if (!x) return -1;
    for (size_t e = 0; e < n; e++) x[e] = x[e] < lo ? lo : x[e] > hi ? hi : x[e];
    int r = o12_grava(dest, dest->data, x, 0);
    free(x);
    return r;
}
int BNNSClipByNorm(o12_nd *dest, const o12_nd *src, float max_norm, uint32_t axis_flags) {
    axis_flags = o12_eixos(axis_flags);
    if (!dest || !src || !dest->data || !src->data || o12_contagem(dest) != o12_contagem(src) || max_norm < 0) return -1;
    o12_lg g, go;
    if (o12_lg_de(src, &g)) return -1;
    o12_lg_reduzido(&g, axis_flags, &go);
    float *x = o12_carrega(src, src->data);
    double *nq = calloc(go.n, sizeof(double));
    int r = x && nq ? 0 : -1;
    if (!r) {
        o12_norma_eixos(src, axis_flags, x, nq, &g, &go);
        size_t idx[O12_MAXD], io[O12_MAXD];
        for (size_t e = 0; e < g.n; e++) {
            o12_lg_idx(&g, e, idx);
            for (int k = 0; k < g.r; k++) io[k] = ((axis_flags >> k) & 1) ? 0 : idx[k];
            double n = sqrt(nq[o12_lg_off(&go, io)]);
            size_t p = o12_lg_off(&g, idx);
            if (n > max_norm) x[p] = (float)(x[p] * max_norm / n);
        }
        r = o12_grava(dest, dest->data, x, 0);
    }
    free(x); free(nq);
    return r;
}
static double o12_soma_quad(const o12_nd *d) {
    size_t n = o12_contagem(d);
    float *x = o12_carrega(d, d->data);
    double s = 0;
    if (!x) return -1;
    for (size_t e = 0; e < n; e++) s += (double)x[e] * x[e];
    free(x);
    return s;
}
int BNNSClipByGlobalNorm(o12_nd **dest, const o12_nd **src, size_t count, float max_norm, float use_norm) {
    if (!dest || !src || max_norm < 0) return -1;
    double gn = use_norm;
    if (gn == 0) {
        double s = 0;
        for (size_t i = 0; i < count; i++) { if (!src[i] || !src[i]->data) return -1; double q = o12_soma_quad(src[i]); if (q < 0) return -1; s += q; }
        gn = sqrt(s);
    }
    double esc = gn > max_norm ? max_norm / gn : 1;
    for (size_t i = 0; i < count; i++) {
        if (!dest[i] || !dest[i]->data || !src[i] || o12_contagem(dest[i]) != o12_contagem(src[i])) return -1;
        size_t n = o12_contagem(src[i]);
        float *x = o12_carrega(src[i], src[i]->data);
        if (!x) return -1;
        for (size_t e = 0; e < n; e++) x[e] = (float)(x[e] * esc);
        int r = o12_grava(dest[i], dest[i]->data, x, 0);
        free(x);
        if (r) return r;
    }
    return 0;
}

/* ======================= otimizadores ======================= */
typedef struct {
    float lr, gscale, rscale; uint32_t reg;
    uint32_t clip; float cmin, cmax, cnorm, cuse;
} o12_opt_comum;
static void o12_opt_grad(const o12_opt_comum *o, const float *w, float *g, size_t n, double esc_norma) {
    for (size_t e = 0; e < n; e++) {
        double v = g[e] * (double)o->gscale;
        if (o->clip == 1) v = v < o->cmin ? o->cmin : v > o->cmax ? o->cmax : v;
        else if (o->clip == 2 || o->clip == 3) v *= esc_norma;
        g[e] = (float)v;
    }
    (void)w;
}
static void o12_opt_reg(const o12_opt_comum *o, const float *w, float *g, size_t n) {
    for (size_t e = 0; e < n; e++) {
        if (o->reg == 1) g[e] += o->rscale * (w[e] > 0 ? 1.0f : w[e] < 0 ? -1.0f : 0.0f);
        else if (o->reg == 2) g[e] += o->rscale * w[e];
    }
}
static int o12_opt_le(const o12_nd *d, float **v, size_t n) {
    if (!d || !d->data || o12_contagem(d) != n) return -1;
    *v = o12_carrega(d, d->data);
    return *v ? 0 : -1;
}
int BNNSOptimizerStep(uint32_t fn, const void *campos, size_t np, o12_nd **par, const o12_nd **grad,
                      o12_nd **acum, const o12_fparams *fp) {
    (void)fp;
    if (!campos || !par || !grad || fn < 1 || fn > 12) return -1;
    int clipv = fn >= 7, base = clipv ? (int)fn - 6 : (int)fn;   /* 1 SGD, 2 Adam, 3 RMSProp, 4 AdamW, 5/6 AMSGrad */
    o12_opt_comum o; memset(&o, 0, sizeof o);
    float mom = 0, b1 = 0, b2 = 0, ts = 1, eps = 0, alpha = 0; bool nest = false, cent = false; uint32_t var = 0;
    if (base == 1) {
        if (!clipv) {
            const struct { float lr, m, gs, rs; bool clip; float cmin, cmax; bool nest; uint32_t reg, var; } *s = campos;
            o.lr = s->lr; mom = s->m; o.gscale = s->gs; o.rscale = s->rs; o.clip = s->clip ? 1 : 0; o.cmin = s->cmin;
            o.cmax = s->cmax; nest = s->nest; o.reg = s->reg; var = s->var;
        } else {
            const struct { float lr, m, gs, rs; bool nest; uint32_t reg, var, clip; float cmin, cmax, cn, cu; } *s = campos;
            o.lr = s->lr; mom = s->m; o.gscale = s->gs; o.rscale = s->rs; nest = s->nest; o.reg = s->reg; var = s->var;
            o.clip = s->clip; o.cmin = s->cmin; o.cmax = s->cmax; o.cnorm = s->cn; o.cuse = s->cu;
        }
    } else if (base == 3) {
        if (!clipv) {
            const struct { float lr, a, eps; bool cent; float m, gs, rs; bool clip; float cmin, cmax; uint32_t reg; } *s = campos;
            o.lr = s->lr; alpha = s->a; eps = s->eps; cent = s->cent; mom = s->m; o.gscale = s->gs; o.rscale = s->rs;
            o.clip = s->clip ? 1 : 0; o.cmin = s->cmin; o.cmax = s->cmax; o.reg = s->reg;
        } else {
            const struct { float lr, a, eps; bool cent; float m, gs, rs; uint32_t reg, clip; float cmin, cmax, cn, cu; } *s = campos;
            o.lr = s->lr; alpha = s->a; eps = s->eps; cent = s->cent; mom = s->m; o.gscale = s->gs; o.rscale = s->rs;
            o.reg = s->reg; o.clip = s->clip; o.cmin = s->cmin; o.cmax = s->cmax; o.cnorm = s->cn; o.cuse = s->cu;
        }
    } else {
        if (!clipv) {
            const struct { float lr, b1, b2, ts, eps, gs, rs; bool clip; float cmin, cmax; uint32_t reg; } *s = campos;
            o.lr = s->lr; b1 = s->b1; b2 = s->b2; ts = s->ts; eps = s->eps; o.gscale = s->gs; o.rscale = s->rs;
            o.clip = s->clip ? 1 : 0; o.cmin = s->cmin; o.cmax = s->cmax; o.reg = s->reg;
        } else {
            const struct { float lr, b1, b2, ts, eps, gs, rs; uint32_t reg, clip; float cmin, cmax, cn, cu; } *s = campos;
            o.lr = s->lr; b1 = s->b1; b2 = s->b2; ts = s->ts; eps = s->eps; o.gscale = s->gs; o.rscale = s->rs;
            o.reg = s->reg; o.clip = s->clip; o.cmin = s->cmin; o.cmax = s->cmax; o.cnorm = s->cn; o.cuse = s->cu;
        }
        if (b1 < 0 || b1 >= 1 || b2 < 0 || b2 >= 1 || ts < 1) return -1;
    }
    if (o.clip > 3) return -1;
    int adamw = base == 4 || base == 6, ams = base == 5 || base == 6;
    /* norma global (recorte por norma global) */
    double gn = 0;
    if (o.clip == 3) {
        if (o.cuse != 0) gn = o.cuse;
        else {
            double s = 0;
            for (size_t i = 0; i < np; i++) { if (!grad[i] || !grad[i]->data) return -1; double q = o12_soma_quad(grad[i]); if (q < 0) return -1; s += q * o.gscale * o.gscale; }
            gn = sqrt(s);
        }
    }
    for (size_t i = 0; i < np; i++) {
        size_t n = par[i] ? o12_contagem(par[i]) : 0;
        float *w = 0, *g = 0, *a1 = 0, *a2 = 0, *a3 = 0;
        int r = n && !o12_opt_le(par[i], &w, n) && !o12_opt_le(grad[i], &g, n) ? 0 : -1;
        double escn = 1;
        if (!r && o.clip == 2) {
            double s = 0; for (size_t e = 0; e < n; e++) s += (double)g[e] * g[e] * o.gscale * o.gscale;
            s = sqrt(s); if (s > o.cnorm) escn = o.cnorm / s;
        } else if (o.clip == 3 && gn > o.cnorm) escn = o.cnorm / gn;
        if (!r) { o12_opt_grad(&o, w, g, n, escn); if (!adamw) o12_opt_reg(&o, w, g, n); }
        if (!r) switch (base) {
        case 1: {
            if (mom == 0) { for (size_t e = 0; e < n; e++) w[e] -= o.lr * g[e]; break; }
            if (!acum || o12_opt_le(acum[i], &a1, n)) { r = -1; break; }
            for (size_t e = 0; e < n; e++) {
                double v0 = a1[e], v1;
                if (var == 0) { v1 = mom * v0 - g[e] * o.lr; w[e] += (float)(nest ? v1 + mom * (v1 - v0) : v1); }
                else if (var == 1) { v1 = mom * v0 + g[e]; w[e] -= (float)((nest ? mom * v1 + g[e] : v1) * o.lr); }
                else if (!nest) { v1 = mom * v0 + o.lr * g[e]; w[e] -= (float)v1; }
                else { v1 = mom * v0 + g[e]; w[e] -= (float)(o.lr * (g[e] + v1 * mom)); }
                a1[e] = (float)v1;
            }
            r = o12_grava(acum[i], acum[i]->data, a1, 0);
            break;
        }
        case 3: {
            int k = 0;
            if (!acum || o12_opt_le(acum[i], &a1, n)) { r = -1; break; }
            k = 1;
            if (cent && o12_opt_le(acum[i + np * k++], &a2, n)) { r = -1; break; }
            if (mom != 0 && o12_opt_le(acum[i + np * k], &a3, n)) { r = -1; break; }
            for (size_t e = 0; e < n; e++) {
                double gg = g[e];
                a1[e] = (float)(alpha * a1[e] + (1 - alpha) * gg * gg);
                double den = a1[e];
                if (cent) { a2[e] = (float)(alpha * a2[e] + (1 - alpha) * gg); den -= (double)a2[e] * a2[e]; }
                double d = -o.lr * gg / (sqrt(den > 0 ? den : 0) + eps);
                if (mom != 0) { d += mom * a3[e]; a3[e] = (float)d; }
                w[e] += (float)d;
            }
            r = o12_grava(acum[i], acum[i]->data, a1, 0);
            if (!r && cent) r = o12_grava(acum[i + np], acum[i + np]->data, a2, 0);
            if (!r && mom != 0) { o12_nd *d3 = acum[i + np * (cent ? 2 : 1)]; r = o12_grava(d3, d3->data, a3, 0); }
            break;
        }
        default: {                 /* Adam, AdamW e as variantes AMSGrad */
            if (!acum || o12_opt_le(acum[i], &a1, n) || o12_opt_le(acum[i + np], &a2, n) ||
                (ams && o12_opt_le(acum[i + 2 * np], &a3, n))) { r = -1; break; }
            double c1 = 1 - pow(b1, ts), c2 = 1 - pow(b2, ts), lrt = o.lr * sqrt(c2) / c1;
            for (size_t e = 0; e < n; e++) {
                double gg = g[e];
                a1[e] = (float)(b1 * a1[e] + (1 - b1) * gg);
                a2[e] = (float)(b2 * a2[e] + (1 - b2) * gg * gg);
                double v = a2[e];
                if (ams) { if (a2[e] > a3[e]) a3[e] = a2[e]; v = a3[e]; }
                if (adamw) w[e] -= (float)(o.lr * o.rscale * w[e]);
                w[e] -= (float)(lrt * a1[e] / (sqrt(v) + eps));
            }
            r = o12_grava(acum[i], acum[i]->data, a1, 0);
            if (!r) r = o12_grava(acum[i + np], acum[i + np]->data, a2, 0);
            if (!r && ams) r = o12_grava(acum[i + 2 * np], acum[i + 2 * np]->data, a3, 0);
        }
        }
        if (!r) r = o12_grava(par[i], par[i]->data, w, 0);
        free(w); free(g); free(a1); free(a2); free(a3);
        if (r) return r;
    }
    return 0;
}

/* ======================= multiplicação de matrizes ======================= */
/* matriz = as duas dimensões físicas mais rápidas (coluna, linha); as demais são lote, com broadcast */
typedef struct { size_t lin, col, lote; size_t bsz[O12_MAXD]; int nb; } o12_mt;
static int o12_mt_de(const o12_nd *d, o12_mt *m) {
    o12_vis v;
    if (o12_vista(d, &v) || v.n < 1) return -1;
    m->col = v.sz[0]; m->lin = v.n > 1 ? v.sz[1] : 1; m->lote = 1; m->nb = v.n > 2 ? v.n - 2 : 0;
    for (int k = 0; k < m->nb; k++) { m->bsz[k] = v.sz[k + 2]; m->lote *= v.sz[k + 2]; }
    return 0;
}
static size_t o12_mt_bidx(const o12_mt *src, const o12_mt *dst, size_t b) {
    size_t r = 0, st = 1;
    for (int k = 0; k < dst->nb; k++) {
        size_t q = b % dst->bsz[k]; b /= dst->bsz[k];
        if (k < src->nb) { if (src->bsz[k] != 1) r += q * st; st *= src->bsz[k]; }
    }
    return r;
}
static int o12_matmul(bool ta, bool tb, float alpha, const o12_nd *A, const o12_nd *B, const o12_nd *C) {
    if (!A || !B || !C || !A->data || !B->data || !C->data) return -1;
    o12_mt ma, mb, mc;
    if (o12_mt_de(A, &ma) || o12_mt_de(B, &mb) || o12_mt_de(C, &mc)) return -1;
    size_t M = ta ? ma.col : ma.lin, K = ta ? ma.lin : ma.col, Kb = tb ? mb.col : mb.lin, N = tb ? mb.lin : mb.col;
    if (K != Kb || mc.lin != M || mc.col != N) return -1;
    for (int k = 0; k < mc.nb; k++) {
        if (k < ma.nb && ma.bsz[k] != 1 && ma.bsz[k] != mc.bsz[k]) return -1;
        if (k < mb.nb && mb.bsz[k] != 1 && mb.bsz[k] != mc.bsz[k]) return -1;
    }
    float *a = o12_carrega(A, A->data), *b = o12_carrega(B, B->data), *c = malloc(o12_contagem(C) * sizeof(float));
    int r = a && b && c ? 0 : -1;
    for (size_t l = 0; !r && l < mc.lote; l++) {
        const float *pa = a + o12_mt_bidx(&ma, &mc, l) * ma.lin * ma.col, *pb = b + o12_mt_bidx(&mb, &mc, l) * mb.lin * mb.col;
        float *pc = c + l * M * N;
        for (size_t i = 0; i < M; i++)
            for (size_t j = 0; j < N; j++) {
                double s = 0;
                for (size_t k = 0; k < K; k++)
                    s += (double)(ta ? pa[k * ma.col + i] : pa[i * ma.col + k]) * (tb ? pb[j * mb.col + k] : pb[k * mb.col + j]);
                pc[i * N + j] = (float)(alpha * s);
            }
    }
    if (!r) r = o12_grava(C, C->data, c, 0);
    free(a); free(b); free(c);
    return r;
}
long BNNSMatMulWorkspaceSize(bool ta, bool tb, float alpha, const o12_nd *A, const o12_nd *B, const o12_nd *C,
                             const o12_fparams *fp) {
    (void)alpha; (void)fp;
    o12_mt ma, mb, mc;
    if (!A || !B || !C || o12_mt_de(A, &ma) || o12_mt_de(B, &mb) || o12_mt_de(C, &mc)) return -1;
    if ((ta ? ma.lin : ma.col) != (tb ? mb.col : mb.lin)) return -1;
    return 0;                      /* este motor não usa área de trabalho do cliente */
}
int BNNSMatMul(bool ta, bool tb, float alpha, const o12_nd *A, const o12_nd *B, const o12_nd *C, void *ws, const o12_fparams *fp) {
    (void)ws; (void)fp;
    return o12_matmul(ta, tb, alpha, A, B, C);
}
void BNNSDirectApplyBroadcastMatMul(bool ta, bool tb, float alpha, const o12_nd *A, const o12_nd *B, const o12_nd *C,
                                    const o12_fparams *fp) {
    (void)fp;
    (void)o12_matmul(ta, tb, alpha, A, B, C);
}

/* ======================= manipulação de tensores ======================= */
int BNNSTranspose(o12_nd *dest, const o12_nd *src, size_t a0, size_t a1, const o12_fparams *fp) {
    (void)fp;
    o12_lg gs, gd;
    if (!dest || !src || !dest->data || !src->data || dest->data == src->data) return -1;
    if (o12_lg_de(src, &gs) || o12_lg_de(dest, &gd) || gs.r != gd.r || a0 >= (size_t)gs.r || a1 >= (size_t)gs.r) return -1;
    for (int k = 0; k < gs.r; k++) {
        size_t ks = (size_t)k == a0 ? a1 : (size_t)k == a1 ? a0 : (size_t)k;
        if (gd.sz[k] != gs.sz[ks]) return -1;
    }
    float *x = o12_carrega(src, src->data), *y = malloc(gd.n * sizeof(float));
    int r = x && y ? 0 : -1;
    if (!r) {
        size_t id[O12_MAXD], is_[O12_MAXD];
        for (size_t e = 0; e < gd.n; e++) {
            o12_lg_idx(&gd, e, id);
            for (int k = 0; k < gs.r; k++) is_[k] = id[k];
            is_[a0] = id[a1]; is_[a1] = id[a0];
            y[o12_lg_off(&gd, id)] = x[o12_lg_off(&gs, is_)];
        }
        r = o12_grava(dest, dest->data, y, 0);
    }
    free(x); free(y);
    return r;
}
int BNNSCompareTensor(const o12_nd *in0, const o12_nd *in1, uint32_t op, o12_nd *out) {
    if (!in0 || !out || !in0->data || !out->data || op > 11) return -1;
    if (op != 8 && (!in1 || !in1->data)) return -1;
    size_t n = o12_contagem(in0);
    if (!n || o12_contagem(out) != n || (op != 8 && o12_contagem(in1) != n)) return -1;
    float *a = o12_carrega(in0, in0->data), *b = op != 8 ? o12_carrega(in1, in1->data) : 0;
    o12_vis vo; o12_vista(out, &vo);
    int r = a && (op == 8 || b) ? 0 : -1;
    for (size_t e = 0; !r && e < n; e++) {
        double x = a[e], y = b ? b[e] : 0; bool p = x != 0, q = y != 0, z = false;
        switch (op) {
        case 0: z = x == y; break;   case 1: z = x < y; break;   case 2: z = x <= y; break;
        case 3: z = x > y; break;    case 4: z = x >= y; break;  case 5: z = x != y; break;
        case 6: z = p && q; break;   case 7: z = p || q; break;  case 8: z = !p; break;
        case 9: z = !(p && q); break; case 10: z = !(p || q); break; case 11: z = p != q; break;
        }
        o12_es(out, out->data, o12_pos(&vo, e), z ? 1 : 0);
    }
    free(a); free(b);
    return r;
}
int BNNSTile(const o12_nd *in, o12_nd *out, const o12_fparams *fp) {
    (void)fp;
    o12_lg gi, go;
    if (!in || !out || !in->data || !out->data || o12_lg_de(in, &gi) || o12_lg_de(out, &go) || gi.r != go.r) return -1;
    for (int k = 0; k < gi.r; k++) if (go.sz[k] % gi.sz[k]) return -1;
    float *x = o12_carrega(in, in->data), *y = malloc(go.n * sizeof(float));
    int r = x && y ? 0 : -1;
    if (!r) {
        size_t io[O12_MAXD], ii[O12_MAXD];
        for (size_t e = 0; e < go.n; e++) {
            o12_lg_idx(&go, e, io);
            for (int k = 0; k < gi.r; k++) ii[k] = io[k] % gi.sz[k];
            y[o12_lg_off(&go, io)] = x[o12_lg_off(&gi, ii)];
        }
        r = o12_grava(out, out->data, y, 0);
    }
    free(x); free(y);
    return r;
}
int BNNSTileBackward(o12_nd *in_delta, const o12_nd *out_delta, const o12_fparams *fp) {
    (void)fp;
    o12_lg gi, go;
    if (!in_delta || !out_delta || !in_delta->data || !out_delta->data || o12_lg_de(in_delta, &gi) ||
        o12_lg_de(out_delta, &go) || gi.r != go.r) return -1;
    for (int k = 0; k < gi.r; k++) if (go.sz[k] % gi.sz[k]) return -1;
    float *dy = o12_carrega(out_delta, out_delta->data), *g = calloc(gi.n, sizeof(float));
    int r = dy && g ? 0 : -1;
    if (!r) {
        size_t io[O12_MAXD], ii[O12_MAXD];
        for (size_t e = 0; e < go.n; e++) {
            o12_lg_idx(&go, e, io);
            for (int k = 0; k < gi.r; k++) ii[k] = io[k] % gi.sz[k];
            g[o12_lg_off(&gi, ii)] += dy[o12_lg_off(&go, io)];
        }
        r = o12_grava_delta(in_delta, in_delta->data, g);
    }
    free(dy); free(g);
    return r;
}
/* top-k ao longo de 'axis'; empates: o primeiro índice vence */
int BNNSDirectApplyTopK(size_t K, size_t axis, size_t lote, const o12_nd *in, size_t is, o12_nd *bv, size_t bvs,
                        o12_nd *bi, size_t bis, const o12_fparams *fp) {
    (void)fp;
    o12_lg gi, gv;
    if (!in || !bv || !in->data || !bv->data || !K || o12_lg_de(in, &gi) || o12_lg_de(bv, &gv) || gi.r != gv.r ||
        axis >= (size_t)gi.r || gv.sz[axis] != K || K > gi.sz[axis]) return -1;
    if (bi && !bi->data) bi = 0;
    size_t nax = gi.sz[axis], nfora = gi.n / nax;
    float *y = malloc(gv.n * sizeof(float));
    size_t *sel = malloc(K * sizeof(size_t));
    unsigned char *usado = malloc(nax);
    int r = y && sel && usado ? 0 : -1;
    o12_vis vbi; if (bi) o12_vista(bi, &vbi);
    for (size_t k = 0; !r && k < lote; k++) {
        float *x = o12_carrega(in, o12_desloca(in->data, in->data_type, k * is));
        if (!x) { r = -1; break; }
        size_t idx[O12_MAXD], io[O12_MAXD];
        for (size_t f = 0; f < nfora; f++) {
            size_t t = f;          /* índice das dimensões que não são o eixo */
            for (int d = 0; d < gi.r; d++) { if ((size_t)d == axis) { idx[d] = 0; continue; } idx[d] = t % gi.sz[d]; t /= gi.sz[d]; }
            memset(usado, 0, nax);
            for (size_t j = 0; j < K; j++) {
                size_t best = 0; float bvv = 0; int tem = 0;
                for (size_t q = 0; q < nax; q++) {
                    if (usado[q]) continue;
                    idx[axis] = q; float v = x[o12_lg_off(&gi, idx)];
                    if (!tem || v > bvv) { best = q; bvv = v; tem = 1; }
                }
                usado[best] = 1; sel[j] = best;
                for (int d = 0; d < gi.r; d++) io[d] = idx[d];
                io[axis] = j;
                y[o12_lg_off(&gv, io)] = bvv;
                if (bi) {
                    o12_lg gb; o12_lg_de(bi, &gb);
                    size_t pb = o12_lg_off(&gb, io);
                    void *base = (void *)o12_desloca(bi->data, bi->data_type, k * bis);
                    if (bi->data_type & (O12_INTBIT | O12_UINTBIT)) o12_es_int(bi, base, o12_pos(&vbi, pb), (int64_t)best);
                    else o12_es(bi, base, o12_pos(&vbi, pb), (double)best);
                }
            }
        }
        free(x);
        r = o12_grava(bv, (void *)o12_desloca(bv->data, bv->data_type, k * bvs), y, 0);
    }
    free(y); free(sel); free(usado);
    return r;
}
int BNNSDirectApplyInTopK(size_t K, size_t axis, size_t lote, const o12_nd *in, size_t is, const o12_nd *ti, size_t tis,
                          o12_nd *out, size_t os, const o12_fparams *fp) {
    (void)fp;
    o12_lg gi;
    if (!in || !ti || !out || !in->data || !ti->data || !out->data || o12_lg_de(in, &gi) || axis >= (size_t)gi.r) return -1;
    size_t nax = gi.sz[axis], nfora = gi.n / nax;
    if (o12_contagem(ti) != nfora || o12_contagem(out) != nfora) return -1;
    o12_vis vt, vo; o12_vista(ti, &vt); o12_vista(out, &vo);
    for (size_t k = 0; k < lote; k++) {
        float *x = o12_carrega(in, o12_desloca(in->data, in->data_type, k * is));
        if (!x) return -1;
        const void *bt = o12_desloca(ti->data, ti->data_type, k * tis);
        void *bo = (void *)o12_desloca(out->data, out->data_type, k * os);
        size_t idx[O12_MAXD];
        for (size_t f = 0; f < nfora; f++) {
            size_t t = f;
            for (int d = 0; d < gi.r; d++) { if ((size_t)d == axis) { idx[d] = 0; continue; } idx[d] = t % gi.sz[d]; t /= gi.sz[d]; }
            int64_t alvo = (ti->data_type & (O12_INTBIT | O12_UINTBIT)) ? o12_le_int(ti, bt, o12_pos(&vt, f)) : (int64_t)o12_le(ti, bt, o12_pos(&vt, f));
            int dentro = 0;
            if (alvo >= 0 && (size_t)alvo < nax) {
                idx[axis] = (size_t)alvo; float v = x[o12_lg_off(&gi, idx)];
                size_t maiores = 0;    /* empates entram todos no top-k */
                for (size_t q = 0; q < nax; q++) { idx[axis] = q; if (x[o12_lg_off(&gi, idx)] > v) maiores++; }
                dentro = maiores < K;
            }
            o12_es(out, bo, o12_pos(&vo, f), dentro ? 1 : 0);
        }
        free(x);
    }
    return 0;
}
static int64_t o12_idx_le(const o12_nd *d, const float *f, const o12_vis *v, size_t e) {
    if (d->data_type & (O12_INTBIT | O12_UINTBIT)) return o12_le_int(d, d->data, o12_pos(v, e));
    return (int64_t)f[e];
}
/* gather e scatter num eixo; os índices são um vetor (eixo) ou têm a forma da saída/entrada */
static int o12_gs(int scatter, size_t axis, uint32_t op, const o12_nd *in, const o12_nd *ind, o12_nd *out) {
    o12_lg gi, go, gx;
    if (!in || !ind || !out || !in->data || !ind->data || !out->data) return -1;
    if (o12_lg_de(in, &gi) || o12_lg_de(out, &go) || o12_lg_de(ind, &gx) || gi.r != go.r || axis >= (size_t)gi.r) return -1;
    if (scatter && op != 15 && op != 6) return -1;
    const o12_lg *gp = scatter ? &gi : &go;        /* tensor percorrido */
    int vetor = gx.r == 1 && gx.n == gp->sz[axis] && gp->r > 1;
    if (!vetor && gx.n != gp->n) { if (!(gx.r == 1 && gx.n == gp->sz[axis])) return -1; vetor = 1; }
    float *x = o12_carrega(in, in->data), *fi = (ind->data_type & (O12_INTBIT | O12_UINTBIT)) ? 0 : o12_carrega(ind, ind->data);
    float *y = scatter ? o12_carrega(out, out->data) : malloc(go.n * sizeof(float));
    o12_vis vi; o12_vista(ind, &vi);
    int r = x && y && ((ind->data_type & (O12_INTBIT | O12_UINTBIT)) || fi) ? 0 : -1;
    size_t ip[O12_MAXD], iq[O12_MAXD];
    for (size_t e = 0; !r && e < gp->n; e++) {
        o12_lg_idx(gp, e, ip);
        size_t pos = vetor ? ip[axis] : o12_lg_off(&gx, ip);
        int64_t q = o12_idx_le(ind, fi, &vi, pos);
        const o12_lg *go2 = scatter ? &go : &gi;
        if (q < 0) q += (int64_t)go2->sz[axis];
        if (q < 0 || (size_t)q >= go2->sz[axis]) { r = -1; break; }
        for (int k = 0; k < gi.r; k++) iq[k] = ip[k];
        iq[axis] = (size_t)q;
        if (!scatter) y[o12_lg_off(&go, ip)] = x[o12_lg_off(&gi, iq)];
        else { size_t po = o12_lg_off(&go, iq); float v = x[o12_lg_off(&gi, ip)]; y[po] = op == 6 ? y[po] + v : v; }
    }
    if (!r) r = o12_grava(out, out->data, y, 0);
    free(x); free(fi); free(y);
    return r;
}
int BNNSGather(size_t axis, const o12_nd *in, const o12_nd *ind, o12_nd *out, const o12_fparams *fp) {
    (void)fp; return o12_gs(0, axis, 0, in, ind, out);
}
int BNNSScatter(size_t axis, uint32_t op, const o12_nd *in, const o12_nd *ind, o12_nd *out, const o12_fparams *fp) {
    (void)fp; return o12_gs(1, axis, op, in, ind, out);
}
/* ND: o último eixo dos índices (size[r-1] na ordem lógica) é o vetor de busca nas primeiras dimensões do tensor */
static int o12_gsnd(int scatter, uint32_t op, const o12_nd *in, const o12_nd *ind, o12_nd *out) {
    if (!in || !ind || !out || !in->data || !ind->data || !out->data) return -1;
    if (scatter && op != 15 && op != 6) return -1;
    const o12_nd *T = scatter ? out : in, *S = scatter ? in : out;   /* T: tensor indexado; S: o das fatias */
    o12_lg gt, gs, gx;
    if (o12_lg_de(T, &gt) || o12_lg_de(S, &gs) || o12_lg_de(ind, &gx)) return -1;
    int kq = (int)gx.sz[gx.r - 1], nlk = gx.r - 1;
    if (kq < 1 || kq > gt.r) return -1;
    size_t nbusca = gx.n / (size_t)kq, fatia = 1;
    for (int d = kq; d < gt.r; d++) fatia *= gt.sz[d];
    if (gs.n != nbusca * fatia) return -1;
    (void)nlk;
    float *x = o12_carrega(in, in->data), *fi = (ind->data_type & (O12_INTBIT | O12_UINTBIT)) ? 0 : o12_carrega(ind, ind->data);
    float *y = scatter ? o12_carrega(out, out->data) : malloc(gs.n * sizeof(float));
    o12_vis vi; o12_vista(ind, &vi);
    int r = x && y && ((ind->data_type & (O12_INTBIT | O12_UINTBIT)) || fi) ? 0 : -1;
    size_t ix[O12_MAXD], it[O12_MAXD], is_[O12_MAXD];
    for (size_t b = 0; !r && b < nbusca; b++) {
        /* índice lógico b nas dimensões dos índices sem a última */
        size_t t = b;
        for (int d = 0; d < gx.r - 1; d++) { ix[d] = t % gx.sz[d]; t /= gx.sz[d]; }
        for (int j = 0; j < kq; j++) {
            ix[gx.r - 1] = (size_t)j;
            int64_t q = o12_idx_le(ind, fi, &vi, o12_lg_off(&gx, ix));
            if (q < 0) q += (int64_t)gt.sz[j];
            if (q < 0 || (size_t)q >= gt.sz[j]) { r = -1; break; }
            it[j] = (size_t)q;
        }
        for (size_t s = 0; !r && s < fatia; s++) {
            size_t u = s;
            for (int d = kq; d < gt.r; d++) { it[d] = u % gt.sz[d]; u /= gt.sz[d]; }
            size_t e = b * fatia + s;
            o12_lg_idx(&gs, e, is_);
            size_t pt = o12_lg_off(&gt, it), ps = o12_lg_off(&gs, is_);
            if (!scatter) y[ps] = x[pt];
            else y[pt] = op == 6 ? y[pt] + x[ps] : x[ps];
        }
    }
    if (!r) r = o12_grava(out, out->data, y, 0);
    free(x); free(fi); free(y);
    return r;
}
int BNNSGatherND(const o12_nd *in, const o12_nd *ind, o12_nd *out, const o12_fparams *fp) { (void)fp; return o12_gsnd(0, 0, in, ind, out); }
int BNNSScatterND(uint32_t op, const o12_nd *in, const o12_nd *ind, o12_nd *out, const o12_fparams *fp) { (void)fp; return o12_gsnd(1, op, in, ind, out); }
/* NCHW: size lógico (W, H, C, N) nos layouts de 4 dimensões de BNNS */
int BNNSShuffle(uint32_t tipo, const o12_nd *in, o12_nd *out, const o12_fparams *fp) {
    (void)fp;
    o12_lg gi, go;
    if (!in || !out || !in->data || !out->data || tipo > 3 || o12_lg_de(in, &gi) || o12_lg_de(out, &go) || gi.r < 3 || gi.r != go.r) return -1;
    size_t Wi = gi.sz[0], Hi = gi.sz[1], Ci = gi.sz[2], Wo = go.sz[0], Ho = go.sz[1], Co = go.sz[2];
    int para_espaco = tipo == 0 || tipo == 2;
    size_t b = para_espaco ? Wo / (Wi ? Wi : 1) : Wi / (Wo ? Wo : 1);
    if (!b || (para_espaco ? (Wo != Wi * b || Ho != Hi * b || Ci != Co * b * b) : (Wi != Wo * b || Hi != Ho * b || Co != Ci * b * b))) return -1;
    if (go.n != gi.n) return -1;
    float *x = o12_carrega(in, in->data), *y = malloc(go.n * sizeof(float));
    int r = x && y ? 0 : -1;
    size_t io[O12_MAXD], ii[O12_MAXD];
    for (size_t e = 0; !r && e < go.n; e++) {
        o12_lg_idx(&go, e, io);
        for (int k = 3; k < gi.r; k++) ii[k] = io[k];
        if (para_espaco) {
            size_t ox = io[0], oy = io[1], oc = io[2], dx = ox % b, dy = oy % b;
            /* pixel shuffle: c = oc·b² + dy·b + dx; depth-to-space (DCR): c = (dy·b + dx)·Co + oc */
            size_t c = tipo == 0 ? oc * b * b + dy * b + dx : (dy * b + dx) * Co + oc;
            ii[0] = ox / b; ii[1] = oy / b; ii[2] = c;
            y[o12_lg_off(&go, io)] = x[o12_lg_off(&gi, ii)];
        } else {
            size_t oc = io[2], c, dx, dy;
            if (tipo == 1) { c = oc / (b * b); dy = (oc / b) % b; dx = oc % b; }
            else { c = oc % Ci; dy = (oc / Ci) / b; dx = (oc / Ci) % b; }
            ii[0] = io[0] * b + dx; ii[1] = io[1] * b + dy; ii[2] = c;
            y[o12_lg_off(&go, io)] = x[o12_lg_off(&gi, ii)];
        }
    }
    if (!r) r = o12_grava(out, out->data, y, 0);
    free(x); free(y);
    return r;
}
int BNNSBandPart(int nl, int nu, const o12_nd *in, o12_nd *out, const o12_fparams *fp) {
    (void)fp;
    o12_vis v;
    if (!in || !out || !in->data || !out->data || o12_vista(in, &v) || v.n < 2 || o12_contagem(out) != o12_contagem(in)) return -1;
    size_t n = o12_contagem(in), C = v.sz[0], L = v.sz[1];
    float *x = o12_carrega(in, in->data);
    if (!x) return -1;
    for (size_t e = 0; e < n; e++) {
        long j = (long)(e % C), i = (long)((e / C) % L);
        int fora = (nl >= 0 && i - j > nl) || (nu >= 0 && j - i > nu);
        if (fora) x[e] = 0;
    }
    int r = o12_grava(out, out->data, x, 0);
    free(x);
    return r;
}

/* ======================= gerador aleatório ======================= */
/* xoshiro256** com semente expandida por splitmix64. O BNNS do macOS usa AES-CTR (o único método da enumeração): a
 * sequência daqui é outra, com a mesma interface (estado, reprodutibilidade por semente, distribuições). */
typedef struct { uint32_t magic; uint32_t metodo; uint64_t s[4]; } o12_rng;
#define O12_RNG_MAGIC 0x474E5242u
static uint64_t o12_sm(uint64_t *x) {
    uint64_t z = (*x += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
static uint64_t o12_rot(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
static uint64_t o12_rng_u64(o12_rng *g) {
    uint64_t *s = g->s, r = o12_rot(s[1] * 5, 7) * 9, t = s[1] << 17;
    s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3]; s[2] ^= t; s[3] = o12_rot(s[3], 45);
    return r;
}
static double o12_rng_d(o12_rng *g) { return (double)((o12_rng_u64(g) >> 11) + 1) * (1.0 / 9007199254740994.0); }
static o12_rng *o12_rng_de(void *p) { o12_rng *g = p; return g && g->magic == O12_RNG_MAGIC ? g : 0; }
void *BNNSCreateRandomGeneratorWithSeed(uint32_t metodo, uint64_t semente, const o12_fparams *fp) {
    (void)fp;
    if (metodo != 0) return 0;
    o12_rng *g = malloc(sizeof *g);
    if (!g) return 0;
    g->magic = O12_RNG_MAGIC; g->metodo = metodo;
    uint64_t x = semente;
    for (int i = 0; i < 4; i++) g->s[i] = o12_sm(&x);
    return g;
}
void arc4random_buf(void *buf, size_t n);
void *BNNSCreateRandomGenerator(uint32_t metodo, const o12_fparams *fp) {
    uint64_t semente;              /* semente interna que muda a cada chamada, como no macOS */
    arc4random_buf(&semente, sizeof semente);
    return BNNSCreateRandomGeneratorWithSeed(metodo, semente, fp);
}
void BNNSDestroyRandomGenerator(void *p) { o12_rng *g = o12_rng_de(p); if (g) { g->magic = 0; free(g); } }
size_t BNNSRandomGeneratorStateSize(void *p) { return o12_rng_de(p) ? sizeof(uint64_t) * 4 + 8 : 0; }
int BNNSRandomGeneratorGetState(void *p, size_t tam, void *estado) {
    o12_rng *g = o12_rng_de(p);
    if (!g || !estado || tam < sizeof(uint64_t) * 4 + 8) return -1;
    uint8_t *e = estado; uint32_t cab[2] = {O12_RNG_MAGIC, g->metodo};
    memcpy(e, cab, 8); memcpy(e + 8, g->s, sizeof g->s);
    return 0;
}
int BNNSRandomGeneratorSetState(void *p, size_t tam, void *estado) {
    o12_rng *g = o12_rng_de(p);
    if (!g || !estado || tam < sizeof(uint64_t) * 4 + 8) return -1;
    const uint8_t *e = estado; uint32_t cab[2];
    memcpy(cab, e, 8);
    if (cab[0] != O12_RNG_MAGIC) return -1;
    g->metodo = cab[1]; memcpy(g->s, e + 8, sizeof g->s);
    return 0;
}
static int o12_rng_enche(o12_nd *d, const double *v, size_t n) {
    float *f = malloc(n * sizeof(float));
    if (!f) return -1;
    for (size_t e = 0; e < n; e++) f[e] = (float)v[e];
    int r = o12_grava(d, d->data, f, 0);
    free(f);
    return r;
}
int BNNSRandomFillUniformFloat(void *p, o12_nd *d, float a, float b) {
    o12_rng *g = o12_rng_de(p);
    if (!g || !d || !d->data || !(d->data_type & O12_FLOATBIT) || a > b) return -1;
    size_t n = o12_contagem(d);
    double *v = malloc(n * sizeof(double));
    if (!v) return -1;
    for (size_t e = 0; e < n; e++) v[e] = a + (b - a) * o12_rng_d(g);
    int r = o12_rng_enche(d, v, n);
    free(v);
    return r;
}
int BNNSRandomFillUniformInt(void *p, o12_nd *d, int64_t a, int64_t b) {
    o12_rng *g = o12_rng_de(p);
    if (!g || !d || !d->data || !(d->data_type & (O12_INTBIT | O12_UINTBIT)) || a > b) return -1;
    size_t n = o12_contagem(d);
    o12_vis v; o12_vista(d, &v);
    uint64_t faixa = (uint64_t)(b - a) + 1;
    for (size_t e = 0; e < n; e++) {
        uint64_t u = faixa ? o12_rng_u64(g) % faixa : o12_rng_u64(g);
        o12_es_int(d, d->data, o12_pos(&v, e), a + (int64_t)u);
    }
    return 0;
}
int BNNSRandomFillNormalFloat(void *p, o12_nd *d, float media, float dp) {
    o12_rng *g = o12_rng_de(p);
    if (!g || !d || !d->data || !(d->data_type & O12_FLOATBIT) || dp < 0) return -1;
    size_t n = o12_contagem(d);
    double *v = malloc((n + 1) * sizeof(double));
    if (!v) return -1;
    for (size_t e = 0; e < n; e += 2) {      /* Box-Muller */
        double u1 = o12_rng_d(g), u2 = o12_rng_d(g), raio = sqrt(-2 * log(u1));
        v[e] = media + dp * raio * cos(6.283185307179586 * u2);
        v[e + 1] = media + dp * raio * sin(6.283185307179586 * u2);
    }
    int r = o12_rng_enche(d, v, n);
    free(v);
    return r;
}
int BNNSRandomFillCategoricalFloat(void *p, o12_nd *d, const o12_nd *prob, bool logp) {
    o12_rng *g = o12_rng_de(p);
    o12_lg gd, gp;
    if (!g || !d || !prob || !d->data || !prob->data || o12_lg_de(d, &gd) || o12_lg_de(prob, &gp) || gd.r != gp.r) return -1;
    int r = gd.r, ki = r - 1;
    for (int k = 0; k < ki; k++) if (gd.sz[k] != gp.sz[k]) return -1;
    size_t K = gp.sz[ki];
    float *pr = o12_carrega(prob, prob->data), *y = malloc(gd.n * sizeof(float));
    double *c = malloc(K * sizeof(double));
    int res = pr && y && c ? 0 : -1;
    size_t id[O12_MAXD], ip[O12_MAXD];
    for (size_t e = 0; !res && e < gd.n; e++) {
        o12_lg_idx(&gd, e, id);
        for (int k = 0; k < ki; k++) ip[k] = id[k];
        double mx = -1e300, tot = 0;
        if (logp) for (size_t q = 0; q < K; q++) { ip[ki] = q; double v = pr[o12_lg_off(&gp, ip)]; if (v > mx) mx = v; }
        for (size_t q = 0; q < K; q++) {
            ip[ki] = q; double v = pr[o12_lg_off(&gp, ip)];
            v = logp ? exp(v - mx) : (v > 0 ? v : 0);
            tot += v; c[q] = tot;
        }
        if (tot <= 0) { res = -1; break; }
        double u = o12_rng_d(g) * tot; size_t q = 0;
        while (q + 1 < K && c[q] < u) q++;
        y[o12_lg_off(&gd, id)] = (float)q;
    }
    if (!res) res = o12_grava(d, d->data, y, 0);
    free(pr); free(y); free(c);
    return res;
}

/* ======================= vizinhos mais próximos ======================= */
typedef struct { uint32_t magic; uint32_t dt; unsigned max, nf, k, n; float *dados; } o12_knn;
#define O12_KNN_MAGIC 0x4E4E4B42u
static o12_knn *o12_knn_de(const void *p) { o12_knn *g = (o12_knn *)p; return g && g->magic == O12_KNN_MAGIC ? g : 0; }
void *BNNSCreateNearestNeighbors(unsigned max, unsigned nf, unsigned k, uint32_t dt, const o12_fparams *fp) {
    (void)fp;
    if (!max || !nf || !k || (dt != O12_F32 && dt != O12_F16)) return 0;
    o12_knn *g = calloc(1, sizeof *g);
    if (!g) return 0;
    g->dados = malloc((size_t)max * nf * sizeof(float));
    if (!g->dados) { free(g); return 0; }
    g->magic = O12_KNN_MAGIC; g->dt = dt; g->max = max; g->nf = nf; g->k = k;
    return g;
}
void BNNSDestroyNearestNeighbors(void *p) { o12_knn *g = o12_knn_de(p); if (g) { g->magic = 0; free(g->dados); free(g); } }
int BNNSNearestNeighborsLoad(void *p, unsigned n, const void *dados) {
    o12_knn *g = o12_knn_de(p);
    if (!g || !dados || g->n + (size_t)n > g->max) return -1;
    o12_nd d; memset(&d, 0, sizeof d);
    d.layout = O12_L_VECTOR; d.size[0] = (size_t)n * g->nf; d.data_type = g->dt;
    float *f = o12_carrega(&d, dados);
    if (!f) return -1;
    memcpy(g->dados + (size_t)g->n * g->nf, f, (size_t)n * g->nf * sizeof(float));
    g->n += n; free(f);
    return 0;
}
static void o12_knn_um(const o12_knn *g, unsigned s, int *ind, void *dist) {
    unsigned K = g->k;
    double *bd = malloc(K * sizeof(double)); int *bi = malloc(K * sizeof(int));
    if (!bd || !bi) { free(bd); free(bi); return; }
    for (unsigned j = 0; j < K; j++) { bd[j] = 1e300; bi[j] = -1; }
    const float *a = g->dados + (size_t)s * g->nf;
    for (unsigned t = 0; t < g->n; t++) {
        if (t == s) continue;
        const float *b = g->dados + (size_t)t * g->nf; double q = 0;
        for (unsigned f = 0; f < g->nf; f++) { double e = (double)a[f] - b[f]; q += e * e; }
        if (q >= bd[K - 1]) continue;
        unsigned j = K - 1;
        while (j > 0 && bd[j - 1] > q) { bd[j] = bd[j - 1]; bi[j] = bi[j - 1]; j--; }
        bd[j] = q; bi[j] = (int)t;
    }
    for (unsigned j = 0; j < K; j++) {
        if (ind) ind[j] = bi[j];
        if (dist) {
            double v = bi[j] < 0 ? 1.0 / 0.0 : sqrt(bd[j]);
            if (g->dt == O12_F32) ((float *)dist)[j] = (float)v;
            else { o12_nd d; memset(&d, 0, sizeof d); d.layout = O12_L_VECTOR; d.size[0] = K; d.data_type = O12_F16; o12_es(&d, dist, j, v); }
        }
    }
    free(bd); free(bi);
}
int BNNSNearestNeighborsGetInfo(const void *p, int s, int *ind, void *dist) {
    const o12_knn *g = o12_knn_de(p);
    if (!g || (s >= 0 && (unsigned)s >= g->n)) return -1;
    size_t bytes = g->dt == O12_F32 ? 4 : 2;
    if (s >= 0) { o12_knn_um(g, (unsigned)s, ind, dist); return 0; }
    for (unsigned t = 0; t < g->n; t++)
        o12_knn_um(g, t, ind ? ind + (size_t)t * g->k : 0, dist ? (char *)dist + (size_t)t * g->k * bytes : 0);
    return 0;
}

/* ======================= opções de compilação do BNNSGraph ======================= */
/* o objeto existe e guarda as opções; sem compilador de grafos no mOS, só a função de compilação as usaria */
typedef struct { void *data; size_t size; } o12_gopt_t;
typedef struct {
    uint32_t magic; bool single, debug; uint32_t pref, mask; void *cb, *cbdados; char *caminho; int fd;
} o12_gopt;
#define O12_GOPT_MAGIC 0x504F4742u
static o12_gopt *o12_gopt_de(o12_gopt_t o) {
    o12_gopt *g = o.data;
    return g && o.size == sizeof *g && g->magic == O12_GOPT_MAGIC ? g : 0;
}
o12_gopt_t BNNSGraphCompileOptionsMakeDefault(void) {
    o12_gopt_t r = {0, 0};
    o12_gopt *g = calloc(1, sizeof *g);
    if (!g) return r;
    g->magic = O12_GOPT_MAGIC; g->fd = -1; g->mask = 0xFFFFFFFFu;
    r.data = g; r.size = sizeof *g;
    return r;
}
void BNNSGraphCompileOptionsDestroy(o12_gopt_t o) {
    o12_gopt *g = o12_gopt_de(o);
    if (!g) return;
    free(g->caminho); g->magic = 0; free(g);
}
void BNNSGraphCompileOptionsSetTargetSingleThread(o12_gopt_t o, bool v) { o12_gopt *g = o12_gopt_de(o); if (g) g->single = v; }
bool BNNSGraphCompileOptionsGetTargetSingleThread(const o12_gopt_t o) { o12_gopt *g = o12_gopt_de(o); return g ? g->single : false; }
void BNNSGraphCompileOptionsSetGenerateDebugInfo(o12_gopt_t o, bool v) { o12_gopt *g = o12_gopt_de(o); if (g) g->debug = v; }
bool BNNSGraphCompileOptionsGetGenerateDebugInfo(const o12_gopt_t o) { o12_gopt *g = o12_gopt_de(o); return g ? g->debug : false; }
void BNNSGraphCompileOptionsSetOptimizationPreference(o12_gopt_t o, uint32_t p) { o12_gopt *g = o12_gopt_de(o); if (g && p <= 1) g->pref = p; }
uint32_t BNNSGraphCompileOptionsGetOptimizationPreference(o12_gopt_t o) { o12_gopt *g = o12_gopt_de(o); return g ? g->pref : 0; }
void BNNSGraphCompileOptionsSetMessageLogCallback(o12_gopt_t o, void *cb, void *dados) {
    o12_gopt *g = o12_gopt_de(o); if (g) { g->cb = cb; g->cbdados = dados; }
}
void BNNSGraphCompileOptionsSetMessageLogMask(o12_gopt_t o, uint32_t m) { o12_gopt *g = o12_gopt_de(o); if (g) g->mask = m; }
void BNNSGraphCompileOptionsSetOutputPath(o12_gopt_t o, const char *p) {
    o12_gopt *g = o12_gopt_de(o);
    if (!g) return;
    free(g->caminho); g->caminho = 0;
    if (p) { size_t n = strlen(p); g->caminho = malloc(n + 1); if (g->caminho) memcpy(g->caminho, p, n + 1); }
}
const char *BNNSGraphCompileOptionsGetOutputPath(o12_gopt_t o) { o12_gopt *g = o12_gopt_de(o); return g ? g->caminho : 0; }
void BNNSGraphCompileOptionsSetOutputFD(o12_gopt_t o, int fd) { o12_gopt *g = o12_gopt_de(o); if (g) g->fd = fd; }
int BNNSGraphCompileOptionsGetOutputFD(o12_gopt_t o) { o12_gopt *g = o12_gopt_de(o); return g ? g->fd : -1; }
