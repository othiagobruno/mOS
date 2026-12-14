/* mOS libSystem — MetalPerformanceShaders (onda 14): kernels de MPSMatrix das redes neurais e camadas recorrentes, na CPU.
 *
 * MPSMatrixFullyConnected (+ gradiente), MPSMatrixNeuron (+ gradiente), MPSMatrixBatchNormalization (+ gradiente),
 * MPSMatrixSum e MPSMatrixCopyToImage, com as origens, o lote (batchStart/batchSize) e o neurônio de cada kernel.
 * As camadas recorrentes de inferência (MPSRNNMatrixInferenceLayer e MPSRNNImageInferenceLayer) seguem as fórmulas
 * dos descritores de porta única, GRU e LSTM: os pesos saem das fontes de dados de convolução (W, U, V, viés e o
 * neurônio de cada porta), em pilha de camadas, nos dois sentidos e com o estado recorrente entre chamadas.
 */
#include "mps_onda14.h"

#define NT_NONE 0
static int nt_of(id k) { return (int)BU(k, "neuronType"); }
static float na_of(id k) { return BF(k, "neuronParameterA"); }
static float nb_of(id k) { return BF(k, "neuronParameterB"); }
static float nc_of(id k) { return BF(k, "neuronParameterC"); }
static float kneu(id k, int ch, float x) {
    int t = nt_of(k);
    if (t == NT_NONE) return x;
    u64 nd = 0;
    const float *d = fl_get(k, "_ndata", &nd);
    return neuron_f(t, na_of(k), nb_of(k), nc_of(k), d, nd, ch, x);
}
static float kdneu(id k, int ch, float x) {
    int t = nt_of(k);
    if (t == NT_NONE) return 1;
    u64 nd = 0;
    const float *d = fl_get(k, "_ndata", &nd);
    return neuron_df(t, na_of(k), nb_of(k), nc_of(k), d, nd, ch, x);
}
static void set_neuron(id s, SEL c, u32 t, float a, float b, float cc) {
    (void)c;
    SU(s, "neuronType", t); SF(s, "neuronParameterA", a); SF(s, "neuronParameterB", b); SF(s, "neuronParameterC", cc);
}
static u32 g_ntype(id s, SEL c) { (void)c; return (u32)nt_of(s); }
static float g_na(id s, SEL c) { (void)c; return na_of(s); }
static float g_nb(id s, SEL c) { (void)c; return nb_of(s); }
static float g_nc(id s, SEL c) { (void)c; return nc_of(s); }
static void set_prelu(id s, SEL c, id data) {
    (void)c;
    if (!data) return;
    u64 n = MSG0(u64, data, "length") / 4;
    fl_set(s, "_ndata", (const float *)MSG0(const void *, data, "bytes"), n);
    SU(s, "neuronType", 10);
}
static mtl_size_t org(id k, const char *key) { mtl_size_t o = {0, 0, 0}; if (bg_has(k, mk(key))) bg_get_b(k, mk(key), &o, sizeof o); return o; }
static void batch_rng(id k, const mx_t *m, u64 *b0, u64 *b1) {
    u64 s = BU(k, "batchStart"), n = BU(k, "batchSize");
    *b0 = s < m->mats ? s : m->mats;
    *b1 = n > m->mats - *b0 ? m->mats : *b0 + n;
}
static u64 dim_or(u64 v, u64 lim) { return v && v <= lim ? v : lim; }

/* ---------------------------------------------------------------- trabalhos agendados */
typedef struct { id k, a, b, c, d, e, f, g, h, i; int op; } mj_t;
static void mj_free(mj_t *J) {
    id *x[] = {&J->k, &J->a, &J->b, &J->c, &J->d, &J->e, &J->f, &J->g, &J->h, &J->i};
    for (int q = 0; q < 10; q++) if (*x[q]) objc_release(*x[q]);
    free(J);
}
static mj_t *mj_new(int op, id k) { mj_t *J = calloc(1, sizeof *J); J->op = op; J->k = objc_retain(k); return J; }
#define RET(x) ((x) ? objc_retain(x) : (id)0)

/* ================================================================ totalmente conectada e neurônio */
static void fc_run(mj_t *J) {   /* y = neuron(alpha * x W + b) */
    mx_t x, w, y;
    vec_t b;
    int hb = J->c && mps_vec(J->c, &b);
    if (!mps_mx(J->a, &x) || !mps_mx(J->b, &w) || !mps_mx(J->d, &y)) return;
    id k = J->k;
    mtl_size_t ox = org(k, "primarySourceMatrixOrigin"), ow = org(k, "secondarySourceMatrixOrigin"), oy = org(k, "resultMatrixOrigin");
    u64 nv = dim_or(BU(k, "sourceNumberOfFeatureVectors"), x.rows - ox.h), ic = dim_or(BU(k, "sourceInputFeatureChannels"), x.cols - ox.w);
    u64 oc = dim_or(BU(k, "sourceOutputFeatureChannels"), w.cols - ow.w);
    double al = BD(k, "alpha");
    u64 b0, b1;
    batch_rng(k, &x, &b0, &b1);
    for (u64 bt = b0; bt < b1; bt++) {
        u64 bw = bt < w.mats ? bt : 0, by = bt - b0 + oy.d;
        if (by >= y.mats) break;
        for (u64 r = 0; r < nv && r + oy.h < y.rows; r++)
            for (u64 o = 0; o < oc && o + oy.w < y.cols; o++) {
                double s = 0;
                for (u64 i = 0; i < ic && i + ow.h < w.rows; i++) s += (double)mx_get(&x, bt, r + ox.h, i + ox.w) * mx_get(&w, bw, i + ow.h, o + ow.w);
                float v = (float)(al * s) + (hb && o < b.n ? vec_get(&b, o) : 0);
                mx_set(&y, by, r + oy.h, o + oy.w, kneu(k, (int)o, v));
            }
    }
}
static void neu_run(mj_t *J) {   /* y = neuron(alpha * x + b) */
    mx_t x, y;
    vec_t b;
    int hb = J->b && mps_vec(J->b, &b);
    if (!mps_mx(J->a, &x) || !mps_mx(J->c, &y)) return;
    id k = J->k;
    mtl_size_t ox = org(k, "sourceMatrixOrigin"), oy = org(k, "resultMatrixOrigin");
    u64 nv = dim_or(BU(k, "sourceNumberOfFeatureVectors"), x.rows - ox.h), ic = dim_or(BU(k, "sourceInputFeatureChannels"), x.cols - ox.w);
    double al = BD(k, "alpha");
    u64 b0, b1;
    batch_rng(k, &x, &b0, &b1);
    for (u64 bt = b0; bt < b1 && bt - b0 + oy.d < y.mats; bt++)
        for (u64 r = 0; r < nv && r + oy.h < y.rows; r++)
            for (u64 i = 0; i < ic && i + oy.w < y.cols; i++) {
                float v = (float)(al * mx_get(&x, bt, r + ox.h, i + ox.w)) + (hb && i < b.n ? vec_get(&b, i) : 0);
                mx_set(&y, bt - b0 + oy.d, r + oy.h, i + oy.w, kneu(k, (int)i, v));
            }
}
/* gradiente do neurônio: dx = g f'(alpha x + b) alpha; db = soma das linhas de g f' */
static void neug_run(mj_t *J) {
    mx_t g, x, dx;
    vec_t b, db;
    int hb = J->c && mps_vec(J->c, &b), hdb = J->e && mps_vec(J->e, &db);
    if (!mps_mx(J->a, &g) || !mps_mx(J->b, &x) || !mps_mx(J->d, &dx)) return;
    id k = J->k;
    mtl_size_t og = org(k, "primarySourceMatrixOrigin"), ox = org(k, "secondarySourceMatrixOrigin"), od = org(k, "resultMatrixOrigin");
    u64 nv = dim_or(BU(k, "sourceNumberOfFeatureVectors"), x.rows - ox.h), ic = dim_or(BU(k, "sourceInputFeatureChannels"), x.cols - ox.w);
    double al = BD(k, "alpha");
    u64 b0, b1;
    batch_rng(k, &x, &b0, &b1);
    double *acc = calloc(ic ? ic : 1, sizeof(double));
    for (u64 bt = b0; bt < b1 && bt - b0 + od.d < dx.mats; bt++)
        for (u64 r = 0; r < nv; r++)
            for (u64 i = 0; i < ic; i++) {
                float z = (float)(al * mx_get(&x, bt, r + ox.h, i + ox.w)) + (hb && i < b.n ? vec_get(&b, i) : 0);
                float gd = mx_get(&g, bt < g.mats ? bt : 0, r + og.h, i + og.w) * kdneu(k, (int)i, z);
                acc[i] += gd;
                if (r + od.h < dx.rows && i + od.w < dx.cols) mx_set(&dx, bt - b0 + od.d, r + od.h, i + od.w, (float)(gd * al));
            }
    if (hdb) for (u64 i = 0; i < ic && i < db.n; i++) vec_set(&db, i, (float)acc[i]);
    free(acc);
}
/* gradientes da totalmente conectada: dados = alpha g W^T; pesos = alpha x^T g; viés = soma das linhas de g */
static void fcgd_run(mj_t *J) {
    mx_t g, w, dx;
    if (!mps_mx(J->a, &g) || !mps_mx(J->b, &w) || !mps_mx(J->c, &dx)) return;
    id k = J->k;
    mtl_size_t og = org(k, "primarySourceMatrixOrigin"), ow = org(k, "secondarySourceMatrixOrigin"), od = org(k, "resultMatrixOrigin");
    u64 nv = dim_or(BU(k, "sourceNumberOfFeatureVectors"), g.rows - og.h), oc = dim_or(BU(k, "sourceOutputFeatureChannels"), g.cols - og.w);
    u64 ic = dim_or(BU(k, "sourceInputFeatureChannels"), w.rows - ow.h);
    double al = BD(k, "alpha");
    u64 b0, b1;
    batch_rng(k, &g, &b0, &b1);
    for (u64 bt = b0; bt < b1 && bt - b0 + od.d < dx.mats; bt++)
        for (u64 r = 0; r < nv && r + od.h < dx.rows; r++)
            for (u64 i = 0; i < ic && i + od.w < dx.cols; i++) {
                double s = 0;
                for (u64 o = 0; o < oc; o++) s += (double)mx_get(&g, bt, r + og.h, o + og.w) * mx_get(&w, bt < w.mats ? bt : 0, i + ow.h, o + ow.w);
                mx_set(&dx, bt - b0 + od.d, r + od.h, i + od.w, (float)(al * s));
            }
}
static void fcgw_run(mj_t *J) {
    mx_t g, x, dw;
    vec_t db;
    int hdb = J->d && mps_vec(J->d, &db);
    if (!mps_mx(J->a, &g) || !mps_mx(J->b, &x) || !mps_mx(J->c, &dw)) return;
    id k = J->k;
    mtl_size_t og = org(k, "primarySourceMatrixOrigin"), ox = org(k, "secondarySourceMatrixOrigin"), od = org(k, "resultMatrixOrigin");
    u64 nv = dim_or(BU(k, "sourceNumberOfFeatureVectors"), g.rows - og.h), oc = dim_or(BU(k, "sourceOutputFeatureChannels"), g.cols - og.w);
    u64 ic = dim_or(BU(k, "sourceInputFeatureChannels"), x.cols - ox.w);
    double al = BD(k, "alpha");
    u64 b0, b1;
    batch_rng(k, &g, &b0, &b1);
    for (u64 i = 0; i < ic && i + od.h < dw.rows; i++)
        for (u64 o = 0; o < oc && o + od.w < dw.cols; o++) {
            double s = 0;
            for (u64 bt = b0; bt < b1; bt++)
                for (u64 r = 0; r < nv; r++) s += (double)mx_get(&x, bt, r + ox.h, i + ox.w) * mx_get(&g, bt, r + og.h, o + og.w);
            mx_set(&dw, od.d < dw.mats ? od.d : 0, i + od.h, o + od.w, (float)(al * s));
        }
    if (hdb)
        for (u64 o = 0; o < oc && o < db.n; o++) {
            double s = 0;
            for (u64 bt = b0; bt < b1; bt++) for (u64 r = 0; r < nv; r++) s += mx_get(&g, bt, r + og.h, o + og.w);
            vec_set(&db, o, (float)s);
        }
}

/* ================================================================ normalização em lote sobre as linhas */
static void bn_stats(const mx_t *x, u64 b0, u64 b1, mtl_size_t ox, u64 nv, u64 c, double *m, double *v) {
    double s = 0, s2 = 0, n = 0;
    for (u64 bt = b0; bt < b1; bt++)
        for (u64 r = 0; r < nv; r++) { double q = mx_get(x, bt, r + ox.h, c + ox.w); s += q; s2 += q * q; n++; }
    *m = n ? s / n : 0;
    *v = n ? s2 / n - *m * *m : 0;
    if (*v < 0) *v = 0;
}
static void mbn_run(mj_t *J) {   /* a = x, b = média, c = variância, d = gama, e = beta, f = resultado */
    mx_t x, y;
    vec_t mv, vv, gv, bv;
    if (!mps_mx(J->a, &x) || !mps_mx(J->f, &y) || !mps_vec(J->b, &mv) || !mps_vec(J->c, &vv)) return;
    int hg = J->d && mps_vec(J->d, &gv), hb = J->e && mps_vec(J->e, &bv);
    id k = J->k;
    mtl_size_t ox = org(k, "sourceMatrixOrigin"), oy = org(k, "resultMatrixOrigin");
    u64 nv = dim_or(BU(k, "sourceNumberOfFeatureVectors"), x.rows - ox.h), ic = dim_or(BU(k, "sourceInputFeatureChannels"), x.cols - ox.w);
    float eps = BF(k, "epsilon");
    int comp = (int)(BU(k, "computeStatistics") & 0xff);
    u64 b0, b1;
    batch_rng(k, &x, &b0, &b1);
    for (u64 c = 0; c < ic; c++) {
        double m, v;
        if (comp) {
            bn_stats(&x, b0, b1, ox, nv, c, &m, &v);
            if (c < mv.n) vec_set(&mv, c, (float)m);
            if (c < vv.n) vec_set(&vv, c, (float)v);
        } else { m = c < mv.n ? vec_get(&mv, c) : 0; v = c < vv.n ? vec_get(&vv, c) : 1; }
        double is = 1 / sqrt(v + eps), g = hg && c < gv.n ? vec_get(&gv, c) : 1, be = hb && c < bv.n ? vec_get(&bv, c) : 0;
        for (u64 bt = b0; bt < b1 && bt - b0 + oy.d < y.mats; bt++)
            for (u64 r = 0; r < nv && r + oy.h < y.rows; r++)
                if (c + oy.w < y.cols) {
                    float z = (float)(g * (mx_get(&x, bt, r + ox.h, c + ox.w) - m) * is + be);
                    mx_set(&y, bt - b0 + oy.d, r + oy.h, c + oy.w, kneu(k, (int)c, z));
                }
    }
}
/* a = gradiente, b = x, c = média, d = variância, e = gama, f = beta, g = dx, h = dgama, i = dbeta */
static void mbng_run(mj_t *J) {
    mx_t G, x, dx;
    vec_t mv, vv, gv, bv, dg, db;
    if (!mps_mx(J->a, &G) || !mps_mx(J->b, &x) || !mps_mx(J->g, &dx) || !mps_vec(J->c, &mv) || !mps_vec(J->d, &vv)) return;
    int hg = J->e && mps_vec(J->e, &gv), hb = J->f && mps_vec(J->f, &bv), hdg = J->h && mps_vec(J->h, &dg), hdb = J->i && mps_vec(J->i, &db);
    id k = J->k;
    mtl_size_t og = org(k, "primarySourceMatrixOrigin"), ox = org(k, "secondarySourceMatrixOrigin"), od = org(k, "resultMatrixOrigin");
    u64 nv = dim_or(BU(k, "sourceNumberOfFeatureVectors"), x.rows - ox.h), ic = dim_or(BU(k, "sourceInputFeatureChannels"), x.cols - ox.w);
    float eps = BF(k, "epsilon");
    u64 b0, b1;
    batch_rng(k, &x, &b0, &b1);
    double N = (double)(b1 - b0) * nv;
    for (u64 c = 0; c < ic; c++) {
        double m = c < mv.n ? vec_get(&mv, c) : 0, v = c < vv.n ? vec_get(&vv, c) : 1, is = 1 / sqrt(v + eps);
        double ga = hg && c < gv.n ? vec_get(&gv, c) : 1, be = hb && c < bv.n ? vec_get(&bv, c) : 0;
        double sdz = 0, sdzx = 0;
        for (u64 bt = b0; bt < b1; bt++)
            for (u64 r = 0; r < nv; r++) {
                double xh = (mx_get(&x, bt, r + ox.h, c + ox.w) - m) * is, z = ga * xh + be;
                double dz = mx_get(&G, bt < G.mats ? bt : 0, r + og.h, c + og.w) * kdneu(k, (int)c, (float)z);
                sdz += dz; sdzx += dz * xh;
            }
        for (u64 bt = b0; bt < b1 && bt - b0 + od.d < dx.mats; bt++)
            for (u64 r = 0; r < nv && r + od.h < dx.rows; r++) {
                if (c + od.w >= dx.cols) continue;
                double xh = (mx_get(&x, bt, r + ox.h, c + ox.w) - m) * is, z = ga * xh + be;
                double dz = mx_get(&G, bt < G.mats ? bt : 0, r + og.h, c + og.w) * kdneu(k, (int)c, (float)z);
                mx_set(&dx, bt - b0 + od.d, r + od.h, c + od.w, (float)(ga * is * (dz - sdz / N - xh * sdzx / N)));
            }
        if (hdg && c < dg.n) vec_set(&dg, c, (float)sdzx);
        if (hdb && c < db.n) vec_set(&db, c, (float)sdz);
    }
}

/* ================================================================ soma de matrizes */
static id hk_msum(id s, SEL sel) {
    if (!strcmp(sel, "initWithDevice:")) { SU(s, "count", 1); return s; }
    if (!BU(s, "count") || !BU(s, "rows") || !BU(s, "columns")) return 0;
    return s;
}
static void msum_run(mj_t *J) {   /* a = fontes, b = resultado, c = escala, d = deslocamento, e = viés; f guarda startIndex */
    mx_t r;
    if (!mps_mx(J->b, &r)) return;
    id k = J->k;
    u64 cnt = BU(k, "count"), rows = BU(k, "rows"), cols = BU(k, "columns"), start = BU(J->k, "_start");
    int tr = (int)(BU(k, "transpose") & 0xff);
    vec_t sv, ov, bv;
    int hs = J->c && mps_vec(J->c, &sv), ho = J->d && mps_vec(J->d, &ov), hb = J->e && mps_vec(J->e, &bv);
    mtl_size_t orr = org(k, "resultMatrixOrigin");
    float *acc = calloc(rows * cols ? rows * cols : 1, 4);
    for (u64 q = 0; q < cnt && q < arr_n(J->a); q++) {
        mx_t m;
        if (!mps_mx(arr_at(J->a, q), &m)) continue;
        float sc = hs && start + q < sv.n ? vec_get(&sv, start + q) : 1;
        u64 off = ho && start + q < ov.n ? (u64)vec_get(&ov, start + q) : 0;   /* deslocamento em elementos */
        u64 es = dt_size(m.dt);
        for (u64 i = 0; i < rows && i < m.rows; i++)
            for (u64 j = 0; j < cols && j < m.cols; j++) acc[i * cols + j] += sc * dt_get(m.p + off * es + i * m.rb + j * es, m.dt);
    }
    for (u64 i = 0; i < rows; i++)
        for (u64 j = 0; j < cols; j++) {
            float v = acc[i * cols + j] + (hb && j < bv.n ? vec_get(&bv, j) : 0);
            v = kneu(k, (int)j, v);
            u64 ri = tr ? j : i, ci = tr ? i : j;
            if (ri + orr.h < r.rows && ci + orr.w < r.cols) mx_set(&r, orr.d < r.mats ? orr.d : 0, ri + orr.h, ci + orr.w, v);
        }
    free(acc);
}

/* ================================================================ matriz para imagem */
static void m2i_run(mj_t *J) {   /* a = matriz, b = imagens (NSArray) */
    mx_t m;
    if (!mps_mx(J->a, &m)) return;
    id k = J->k;
    mtl_size_t o = org(k, "sourceMatrixOrigin");
    u64 bi = BU(k, "sourceMatrixBatchIndex"), row = o.h;
    int chw = BU(k, "dataLayout") == 1;
    for (u64 q = 0; q < arr_n(J->b); q++) {
        id img = arr_at(J->b, q);
        u64 w = img_w(img), h = img_h(img), c = img_c(img), n = img_n(img);
        tens_t t;
        if (!tens_alloc(&t, (int)n, (int)h, (int)w, (int)c)) continue;
        for (u64 b = 0; b < n; b++, row++) {
            if (row >= m.rows) break;
            for (u64 p = 0; p < h * w * c; p++) {
                u64 col = o.w + p;
                if (col >= m.cols) break;
                u64 cc, y, x;
                if (chw) { cc = p / (h * w); y = (p / w) % h; x = p % w; }
                else { y = p / (w * c); x = (p / c) % w; cc = p % c; }
                t.p[TI(&t, b, y, x, cc)] = mx_get(&m, bi < m.mats ? bi : 0, row, col);
            }
        }
        img_store(img, &t, 0, 0);
        tens_free(&t);
    }
}

static void mj_run(void *a) {
    mj_t *J = a;
    switch (J->op) {
    case 0: fc_run(J); break;
    case 1: neu_run(J); break;
    case 2: neug_run(J); break;
    case 3: fcgd_run(J); break;
    case 4: fcgw_run(J); break;
    case 5: mbn_run(J); break;
    case 6: mbng_run(J); break;
    case 7: msum_run(J); break;
    case 8: m2i_run(J); break;
    }
    mj_free(J);
}
static void e_fc(id k, SEL c, id cb, id x, id w, id b, id y) {
    (void)c;
    if (!cb || !x || !w || !y) return;
    mj_t *J = mj_new(0, k); J->a = RET(x); J->b = RET(w); J->c = RET(b); J->d = RET(y);
    mps_sched(cb, mj_run, J);
}
static void e_neu(id k, SEL c, id cb, id x, id b, id y) {
    (void)c;
    if (!cb || !x || !y) return;
    mj_t *J = mj_new(1, k); J->a = RET(x); J->b = RET(b); J->c = RET(y);
    mps_sched(cb, mj_run, J);
}
static void e_neug(id k, SEL c, id cb, id g, id x, id b, id dx, id db) {
    (void)c;
    if (!cb || !g || !x || !dx) return;
    mj_t *J = mj_new(2, k); J->a = RET(g); J->b = RET(x); J->c = RET(b); J->d = RET(dx); J->e = RET(db);
    mps_sched(cb, mj_run, J);
}
static void e_fcgd(id k, SEL c, id cb, id g, id w, id dx) {
    (void)c;
    if (!cb || !g || !w || !dx) return;
    mj_t *J = mj_new(3, k); J->a = RET(g); J->b = RET(w); J->c = RET(dx);
    mps_sched(cb, mj_run, J);
}
static void e_fcgw(id k, SEL c, id cb, id g, id x, id dw, id db) {
    (void)c;
    if (!cb || !g || !x || !dw) return;
    mj_t *J = mj_new(4, k); J->a = RET(g); J->b = RET(x); J->c = RET(dw); J->d = RET(db);
    mps_sched(cb, mj_run, J);
}
static void e_mbn(id k, SEL c, id cb, id x, id m, id v, id g, id b, id y) {
    (void)c;
    if (!cb || !x || !m || !v || !y) return;
    mj_t *J = mj_new(5, k); J->a = RET(x); J->b = RET(m); J->c = RET(v); J->d = RET(g); J->e = RET(b); J->f = RET(y);
    mps_sched(cb, mj_run, J);
}
static void e_mbng(id k, SEL c, id cb, id G, id x, id m, id v, id g, id b, id dx, id dg, id db) {
    (void)c;
    if (!cb || !G || !x || !m || !v || !dx) return;
    mj_t *J = mj_new(6, k); J->a = RET(G); J->b = RET(x); J->c = RET(m); J->d = RET(v); J->e = RET(g); J->f = RET(b);
    J->g = RET(dx); J->h = RET(dg); J->i = RET(db);
    mps_sched(cb, mj_run, J);
}
static void e_msum(id k, SEL c, id cb, id srcs, id r, id sc, id of, id bi, u64 start) {
    (void)c;
    if (!cb || !srcs || !r) return;
    id kc = MSG(id, k, "copyWithZone:", (void *)0);   /* a cópia guarda o startIndex deste encode */
    if (!kc) kc = objc_retain(k);
    SU(kc, "_start", start);
    mj_t *J = mj_new(7, kc); J->a = RET(srcs); J->b = RET(r); J->c = RET(sc); J->d = RET(of); J->e = RET(bi);
    objc_release(kc);
    mps_sched(cb, mj_run, J);
}
static id hk_m2i(id s, SEL sel) { (void)sel; return BU(s, "dataLayout") <= 1 ? s : 0; }
static void e_m2i(id k, SEL c, id cb, id m, id img) {
    (void)c;
    if (!cb || !m || !img) return;
    id a = mps_arr();
    MSG(void, a, "addObject:", img);
    mj_t *J = mj_new(8, k); J->a = RET(m); J->b = a;
    mps_sched(cb, mj_run, J);
}
static void e_m2ib(id k, SEL c, id cb, id m, id imgs) {
    (void)c;
    if (!cb || !m || !imgs) return;
    mj_t *J = mj_new(8, k); J->a = RET(m); J->b = RET(imgs);
    mps_sched(cb, mj_run, J);
}

/* ================================================================ camadas recorrentes de inferência */
/* uma porta: pesos [oc][kh][kw][ic] da fonte de dados, viés e neurônio */
typedef struct { const float *w, *b, *nd; u64 nw, nnd; int ic, oc, kw, kh, nt, ident, diag; float na, nb, nc; } gt_t;
static void gt_from(id h, gt_t *g, int ident, int diag) {
    memset(g, 0, sizeof *g);
    g->ident = ident; g->diag = diag;
    if (!h) return;
    g->w = fl_get(h, "_w", &g->nw);
    u64 nb = 0;
    g->b = fl_get(h, "_b", &nb);
    g->ic = (int)BU(h, "inputFeatureChannels"); g->oc = (int)BU(h, "outputFeatureChannels");
    g->kw = (int)BU(h, "kernelWidth"); g->kh = (int)BU(h, "kernelHeight");
    if (g->kw < 1) g->kw = 1;
    if (g->kh < 1) g->kh = 1;
    g->nt = (int)BU(h, "neuronType"); g->na = BF(h, "neuronParameterA"); g->nb = BF(h, "neuronParameterB"); g->nc = BF(h, "neuronParameterC");
    g->nd = fl_get(h, "_ndata", &g->nnd);
}
/* acc += porta * x (convolução "same" de passo 1; nas matrizes, h = w = 1) */
static void gt_lin(const gt_t *g, const tens_t *x, tens_t *acc, int rows) {
    int oc = acc->c;
    if (!g->w) {
        if (g->ident) for (int b = 0; b < rows; b++) for (int y = 0; y < acc->h; y++) for (int xx = 0; xx < acc->w; xx++)
            for (int o = 0; o < oc && o < x->c; o++) acc->p[TI(acc, b, y, xx, o)] += x->p[TI(x, b, y, xx, o)];
        return;
    }
    if (g->diag) {
        for (int b = 0; b < rows; b++) for (int y = 0; y < acc->h; y++) for (int xx = 0; xx < acc->w; xx++)
            for (int o = 0; o < oc && o < x->c && (u64)o < g->nw; o++) acc->p[TI(acc, b, y, xx, o)] += g->w[o] * x->p[TI(x, b, y, xx, o)];
        return;
    }
    int ic = g->ic < x->c ? g->ic : x->c, kw = g->kw, kh = g->kh;
    for (int b = 0; b < rows; b++)
        for (int y = 0; y < acc->h; y++)
            for (int xx = 0; xx < acc->w; xx++)
                for (int o = 0; o < oc && o < g->oc; o++) {
                    double s = 0;
                    for (int j = 0; j < kh; j++) {
                        int sy = y + j - (kh - 1) / 2;
                        if (sy < 0 || sy >= x->h) continue;
                        for (int i = 0; i < kw; i++) {
                            int sx = xx + i - (kw - 1) / 2;
                            if (sx < 0 || sx >= x->w) continue;
                            const float *wp = g->w + (((u64)o * kh + j) * kw + i) * g->ic;
                            const float *xp = x->p + TI(x, b, sy, sx, 0);
                            for (int c = 0; c < ic; c++) s += wp[c] * xp[c];
                        }
                    }
                    acc->p[TI(acc, b, y, xx, o)] += (float)s;
                }
}
static float gt_act(const gt_t *g, int ch, float v) {
    if (g->b && ch < g->oc) v += g->b[ch];
    return g->nt ? neuron_f(g->nt, g->na, g->nb, g->nc, g->nd, g->nnd, ch, v) : v;
}
/* chaves das fontes de dados por tipo de descritor */
static const char *const SG_K[] = {"inputWeights", "recurrentWeights", 0};
static const char *const GRU_K[] = {"inputGateInputWeights", "inputGateRecurrentWeights", "recurrentGateInputWeights", "recurrentGateRecurrentWeights",
                                    "outputGateInputWeights", "outputGateRecurrentWeights", "outputGateInputGateWeights", 0};
static const char *const LSTM_K[] = {"inputGateInputWeights", "inputGateRecurrentWeights", "inputGateMemoryWeights", "forgetGateInputWeights",
                                     "forgetGateRecurrentWeights", "forgetGateMemoryWeights", "outputGateInputWeights", "outputGateRecurrentWeights",
                                     "outputGateMemoryWeights", "cellGateInputWeights", "cellGateRecurrentWeights", "cellGateMemoryWeights", 0};
static int rnn_kind(id d) { return mps_isa(d, "MPSLSTMDescriptor") ? 2 : mps_isa(d, "MPSGRUDescriptor") ? 1 : 0; }
static const char *const *rnn_keys(int kind) { return kind == 2 ? LSTM_K : kind == 1 ? GRU_K : SG_K; }
static void lkey(char *buf, int l, int g) { char *p = buf; const char *a = "_L"; while (*a) *p++ = *a++; *p++ = (char)('0' + l / 10); *p++ = (char)('0' + l % 10); *p++ = '_'; *p++ = (char)('a' + g); *p = 0; }
/* pesos de memória diagonais do LSTM: um vetor de outputFeatureChannels elementos */
static int diag_load(id h, id ds) {
    if (cx_responds(ds->isa, sel_registerName("load"))) MSG0(BOOL, ds, "load");
    id d = cx_responds(ds->isa, sel_registerName("descriptor")) ? MSG0(id, ds, "descriptor") : 0;
    u64 oc = d ? BU(d, "outputFeatureChannels") : 0;
    const void *w = cx_responds(ds->isa, sel_registerName("weights")) ? MSG0(const void *, ds, "weights") : 0;
    u64 dt = cx_responds(ds->isa, sel_registerName("dataType")) ? MSG0(u64, ds, "dataType") : 0x10000020;
    if (!oc || !w) return 0;
    float *wf = calloc(oc, 4);
    for (u64 i = 0; i < oc; i++) wf[i] = dt == 0x10000010 ? msl_h2f(((const u16 *)w)[i]) : ((const float *)w)[i];
    fl_set(h, "_w", wf, oc);
    free(wf);
    SU(h, "inputFeatureChannels", oc); SU(h, "outputFeatureChannels", oc); SU(h, "kernelWidth", 1); SU(h, "kernelHeight", 1);
    if (cx_responds(ds->isa, sel_registerName("purge"))) MSG0(void, ds, "purge");
    return 1;
}
static id hk_rnn(id s, SEL sel) {
    id descs = mps_arr();
    if (strstr(sel, "rnnDescriptors:")) { id a = BO(s, "rnnDescriptors"); for (u64 i = 0; a && i < arr_n(a); i++) MSG(void, descs, "addObject:", arr_at(a, i)); }
    else if (BO(s, "rnnDescriptor")) MSG(void, descs, "addObject:", BO(s, "rnnDescriptor"));
    u64 n = arr_n(descs);
    if (!n && strcmp(sel, "initWithDevice:")) { objc_release(descs); return 0; }
    if (n > 99) n = 99;
    for (u64 l = 0; l < n; l++) {
        id d = arr_at(descs, l);
        const char *const *ks = rnn_keys(rnn_kind(d));
        for (int g = 0; ks[g]; g++) {
            id ds = BO(d, ks[g]);
            if (!ds) continue;
            id h = mps_new("NSObject");
            int diag = rnn_kind(d) == 2 && g % 3 == 2 && (MSG0(BOOL, d, "memoryWeightsAreDiagonal") & 1);
            if (h && (diag ? diag_load(h, ds) : mps_conv_load(h, ds, 0))) { char key[16]; lkey(key, (int)l, g); SO(s, key, h); }
            if (h) objc_release(h);
        }
    }
    SO(s, "_descs", descs);
    SU(s, "numberOfLayers", n);
    if (n) {
        SU(s, "inputFeatureChannels", MSG0(u64, arr_at(descs, 0), "inputFeatureChannels"));
        SU(s, "outputFeatureChannels", MSG0(u64, arr_at(descs, n - 1), "outputFeatureChannels"));
    }
    objc_release(descs);
    return s;
}
static void gate(id k, int l, int g, gt_t *o, int ident, int diag) {
    char key[16];
    lkey(key, l, g);
    gt_from(BO(k, key), o, ident, diag);
}
/* um passo de uma camada: x (rows x h x w x ic) -> h1 (e c1 no LSTM), a partir de h0/c0 */
static void rnn_step(id k, int l, id d, const tens_t *x, int rows, const tens_t *h0, const tens_t *c0, tens_t *h1, tens_t *c1) {
    int kind = rnn_kind(d), oc = h1->c, unit = (int)(MSG0(BOOL, d, "useLayerInputUnitTransformMode") & 1);
    u64 tot = (u64)rows * h1->h * h1->w;
    if (kind == 0) {
        gt_t W, U;
        gate(k, l, 0, &W, unit, 0); gate(k, l, 1, &U, 0, 0);
        tens_t a;
        tens_alloc(&a, h1->n, h1->h, h1->w, oc);
        gt_lin(&W, x, &a, rows); gt_lin(&U, h0, &a, rows);
        for (u64 p = 0; p < tot; p++) for (int o = 0; o < oc; o++) h1->p[p * oc + o] = gt_act(&W, o, a.p[p * oc + o]);
        tens_free(&a);
        return;
    }
    if (kind == 1) {   /* GRU */
        gt_t Wz, Uz, Wr, Ur, Wh, Uh, Vh;
        gate(k, l, 0, &Wz, unit, 0); gate(k, l, 1, &Uz, 0, 0); gate(k, l, 2, &Wr, unit, 0); gate(k, l, 3, &Ur, 0, 0);
        gate(k, l, 4, &Wh, unit, 0); gate(k, l, 5, &Uh, 0, 0); gate(k, l, 6, &Vh, 0, 0);
        float p = MSG0(float, d, "gatePnormValue");
        int flip = (int)(MSG0(BOOL, d, "flipOutputGates") & 1);
        if (p <= 0) p = 1;
        tens_t z, r, rh, zh, hh;
        tens_alloc(&z, h1->n, h1->h, h1->w, oc); tens_alloc(&r, h1->n, h1->h, h1->w, oc);
        tens_alloc(&rh, h1->n, h1->h, h1->w, oc); tens_alloc(&zh, h1->n, h1->h, h1->w, oc); tens_alloc(&hh, h1->n, h1->h, h1->w, oc);
        gt_lin(&Wz, x, &z, rows); gt_lin(&Uz, h0, &z, rows);
        gt_lin(&Wr, x, &r, rows); gt_lin(&Ur, h0, &r, rows);
        for (u64 q = 0; q < tot * oc; q++) {
            int o = (int)(q % oc);
            z.p[q] = gt_act(&Wz, o, z.p[q]); r.p[q] = gt_act(&Wr, o, r.p[q]);
            rh.p[q] = r.p[q] * h0->p[q]; zh.p[q] = z.p[q] * h0->p[q];
        }
        gt_lin(&Wh, x, &hh, rows); gt_lin(&Uh, &rh, &hh, rows); gt_lin(&Vh, &zh, &hh, rows);
        for (u64 q = 0; q < tot * oc; q++) {
            int o = (int)(q % oc);
            float hv = gt_act(&Wh, o, hh.p[q]), zv = z.p[q];
            float keep = p == 1 ? 1 - zv : powf(fabsf(1 - powf(zv, p)), 1 / p);
            h1->p[q] = flip ? keep * h0->p[q] + zv * hv : keep * hv + zv * h0->p[q];
        }
        tens_free(&z); tens_free(&r); tens_free(&rh); tens_free(&zh); tens_free(&hh);
        return;
    }
    /* LSTM */
    int diag = (int)(MSG0(BOOL, d, "memoryWeightsAreDiagonal") & 1);
    gt_t Wi, Ui, Vi, Wf, Uf, Vf, Wo, Uo, Vo, Wc, Uc, Vc;
    gate(k, l, 0, &Wi, unit, 0); gate(k, l, 1, &Ui, 0, 0); gate(k, l, 2, &Vi, 0, diag);
    gate(k, l, 3, &Wf, unit, 0); gate(k, l, 4, &Uf, 0, 0); gate(k, l, 5, &Vf, 0, diag);
    gate(k, l, 6, &Wo, unit, 0); gate(k, l, 7, &Uo, 0, 0); gate(k, l, 8, &Vo, 0, diag);
    gate(k, l, 9, &Wc, unit, 0); gate(k, l, 10, &Uc, 0, 0); gate(k, l, 11, &Vc, 0, diag);
    int ht = (int)MSG0(u32, d, "cellToOutputNeuronType");
    float ha = MSG0(float, d, "cellToOutputNeuronParamA"), hb = MSG0(float, d, "cellToOutputNeuronParamB"), hc = MSG0(float, d, "cellToOutputNeuronParamC");
    tens_t I, F, C, O;
    tens_alloc(&I, h1->n, h1->h, h1->w, oc); tens_alloc(&F, h1->n, h1->h, h1->w, oc);
    tens_alloc(&C, h1->n, h1->h, h1->w, oc); tens_alloc(&O, h1->n, h1->h, h1->w, oc);
    gt_lin(&Wi, x, &I, rows); gt_lin(&Ui, h0, &I, rows); gt_lin(&Vi, c0, &I, rows);
    gt_lin(&Wf, x, &F, rows); gt_lin(&Uf, h0, &F, rows); gt_lin(&Vf, c0, &F, rows);
    gt_lin(&Wc, x, &C, rows); gt_lin(&Uc, h0, &C, rows); gt_lin(&Vc, c0, &C, rows);
    for (u64 q = 0; q < tot * oc; q++) {
        int o = (int)(q % oc);
        float iv = gt_act(&Wi, o, I.p[q]), fv = gt_act(&Wf, o, F.p[q]), cv = gt_act(&Wc, o, C.p[q]);
        c1->p[q] = fv * c0->p[q] + iv * cv;
    }
    gt_lin(&Wo, x, &O, rows); gt_lin(&Uo, h0, &O, rows); gt_lin(&Vo, c1, &O, rows);
    for (u64 q = 0; q < tot * oc; q++) {
        int o = (int)(q % oc);
        float ov = gt_act(&Wo, o, O.p[q]);
        h1->p[q] = ov * (ht ? neuron_f(ht, ha, hb, hc, 0, 0, o, c1->p[q]) : c1->p[q]);
    }
    tens_free(&I); tens_free(&F); tens_free(&C); tens_free(&O);
}

/* estado recorrente: por camada um h e um c (tensores) guardados em NSData no próprio estado */
static void st_put(id st, const char *pre, int l, const tens_t *t) {
    char key[24];
    lkey(key, l, 0);
    key[0] = pre[0];
    SU(st, key, 0);
    char dk[24];
    memcpy(dk, key, sizeof key);
    dk[1] = 'D';
    fl_set(st, dk, t->p, (u64)t->n * t->h * t->w * t->c);
    u64 shp[4] = {(u64)t->n, (u64)t->h, (u64)t->w, (u64)t->c};
    dk[1] = 'S';
    bg_set_b(st, mk(dk), shp, sizeof shp);
}
static int st_get(id st, const char *pre, int l, tens_t *t) {
    if (!st) return 0;
    char key[24];
    lkey(key, l, 0);
    key[0] = pre[0];
    char dk[24];
    memcpy(dk, key, sizeof key);
    dk[1] = 'S';
    if (!bg_has(st, mk(dk))) return 0;
    u64 shp[4];
    bg_get_b(st, mk(dk), shp, sizeof shp);
    dk[1] = 'D';
    u64 n;
    const float *p = fl_get(st, dk, &n);
    if (!p || !tens_alloc(t, (int)shp[0], (int)shp[1], (int)shp[2], (int)shp[3])) return 0;
    memcpy(t->p, p, (n < (u64)t->n * t->h * t->w * t->c ? n : (u64)t->n * t->h * t->w * t->c) * 4);
    return 1;
}
/* matriz/imagem do estado, para os getters */
static id st_obj(id st, int l, int cell, int img) {
    tens_t t;
    if (!st_get(st, cell ? "c" : "h", l, &t)) return 0;
    char key[24];
    lkey(key, l, 0);
    key[0] = cell ? 'C' : 'H';
    key[1] = img ? 'I' : 'M';
    id o = BO(st, key);
    if (!o) {
        id dev = BO(st, "_dev");
        if (img) o = img_new(dev, BU(st, "_fmt"), (u64)t.w, (u64)t.h, (u64)t.c, (u64)t.n);
        else {
            u64 rb = (u64)t.c * 4;
            id buf = MSG(id, dev, "newBufferWithLength:options:", rb * t.n, (u64)0);
            id d = MSG(id, (id)mps_cls("MPSMatrixDescriptor"), "matrixDescriptorWithRows:columns:rowBytes:dataType:", (u64)t.n, (u64)t.c, rb, (u32)0x10000020);
            o = buf && d ? MSG(id, MSG0(id, (id)mps_cls("MPSMatrix"), "alloc"), "initWithBuffer:descriptor:", buf, d) : 0;
            if (buf) objc_release(buf);
        }
        if (!o) { tens_free(&t); return 0; }
        SO(st, key, o);
        objc_release(o);
    }
    if (img) img_store(o, &t, 0, 0);
    else {
        mx_t m;
        if (mps_mx(o, &m)) for (int r = 0; r < t.n && (u64)r < m.rows; r++) for (int c = 0; c < t.c && (u64)c < m.cols; c++) mx_set(&m, 0, r, c, t.p[(u64)r * t.c + c]);
    }
    tens_free(&t);
    return o;
}
static id rs_mh(id s, SEL c, u64 l) { (void)c; return st_obj(s, (int)l, 0, 0); }
static id rs_mc(id s, SEL c, u64 l) { (void)c; return st_obj(s, (int)l, 1, 0); }
static id rs_ih(id s, SEL c, u64 l) { (void)c; return st_obj(s, (int)l, 0, 1); }
static id rs_ic(id s, SEL c, u64 l) { (void)c; return st_obj(s, (int)l, 1, 1); }

/* carga e escrita de uma entrada da sequência (matriz: linhas = sequências, colunas = canais; imagem: tensor) */
static int seq_load(id o, int img, u64 off, tens_t *t) {
    if (img) return img_load(o, 0, ~(u64)0, t);
    mx_t m;
    if (!mps_mx(o, &m)) return 0;
    u64 es = dt_size(m.dt), cols = m.cols - (off / es < m.cols ? off / es : m.cols);
    if (!tens_alloc(t, (int)m.rows, 1, 1, (int)cols)) return 0;
    for (u64 r = 0; r < m.rows; r++) for (u64 c = 0; c < cols; c++) t->p[r * cols + c] = dt_get(m.p + off + r * m.rb + c * es, m.dt);
    return 1;
}
static void seq_store(id o, int img, u64 off, const tens_t *t, u64 choff, int rows) {
    if (img) { img_store(o, t, choff, 0); return; }
    mx_t m;
    if (!mps_mx(o, &m)) return;
    u64 es = dt_size(m.dt);
    for (int r = 0; r < rows && (u64)r < m.rows; r++)
        for (int c = 0; c < t->c; c++) {
            u64 cc = choff + c;
            if (cc * es + off >= m.rb) break;
            dt_set(m.p + off + r * m.rb + cc * es, m.dt, t->p[(u64)r * t->c + c]);
        }
}
typedef struct { id k, srcs, dsts, dsts2, in_st, out_arr; u64 *so, *dof; int img, bidir; } rj_t;
/* roda as camadas de um sentido sobre a sequência; out[t] recebe a saída da última camada */
static void rnn_dir(rj_t *J, int dirb, tens_t *outs, id st_in, id st_out_all, int keep_all) {
    id k = J->k, descs = BO(k, "_descs");
    u64 nl = arr_n(descs), T = arr_n(J->srcs);
    tens_t *h = calloc(nl, sizeof(tens_t)), *c = calloc(nl, sizeof(tens_t));
    int *have = calloc(nl, sizeof(int));
    for (u64 l = 0; l < nl; l++) {
        if (st_get(st_in, "h", (int)l, &h[l])) { have[l] = 1; st_get(st_in, "c", (int)l, &c[l]); }
    }
    for (u64 s = 0; s < T; s++) {
        u64 t = dirb ? T - 1 - s : s;
        tens_t x;
        if (!seq_load(arr_at(J->srcs, t), J->img, J->so ? J->so[t] : 0, &x)) continue;
        int rows = x.n;
        tens_t cur = x;
        for (u64 l = 0; l < nl; l++) {
            id d = arr_at(descs, l);
            if (J->bidir && (int)(MSG0(u64, d, "layerSequenceDirection") & 1) != dirb) continue;
            int oc = (int)MSG0(u64, d, "outputFeatureChannels");
            if (!have[l]) {
                tens_alloc(&h[l], cur.n, cur.h, cur.w, oc); tens_alloc(&c[l], cur.n, cur.h, cur.w, oc);
                have[l] = 1;
            }
            if (!c[l].p) tens_alloc(&c[l], h[l].n, h[l].h, h[l].w, oc);
            tens_t h1, c1;
            tens_alloc(&h1, h[l].n, h[l].h, h[l].w, oc); tens_alloc(&c1, h[l].n, h[l].h, h[l].w, oc);
            memcpy(h1.p, h[l].p, (u64)h1.n * h1.h * h1.w * oc * 4);   /* as linhas sem entrada mantêm o estado */
            memcpy(c1.p, c[l].p, (u64)c1.n * c1.h * c1.w * oc * 4);
            int rr = rows < h1.n ? rows : h1.n;
            rnn_step(k, (int)l, d, &cur, rr, &h[l], &c[l], &h1, &c1);
            tens_free(&h[l]); tens_free(&c[l]);
            h[l] = h1; c[l] = c1;
            if (cur.p != x.p) tens_free(&cur);
            tens_alloc(&cur, rows, h1.h, h1.w, oc);
            memcpy(cur.p, h1.p, (u64)rr * h1.h * h1.w * oc * 4);
        }
        tens_free(&outs[t]);
        outs[t] = cur;
        if (cur.p != x.p) tens_free(&x);
        if (st_out_all && (keep_all || s + 1 == T)) {   /* os estados já foram entregues ao chamador no encode */
            id st = arr_at(st_out_all, keep_all ? s : 0);
            for (u64 l = 0; st && l < nl; l++) if (have[l]) { st_put(st, "h", (int)l, &h[l]); st_put(st, "c", (int)l, &c[l]); }
        }
    }
    for (u64 l = 0; l < nl; l++) { tens_free(&h[l]); tens_free(&c[l]); }
    free(h); free(c); free(have);
}
static void rj_run(void *a) {
    rj_t *J = a;
    u64 T = arr_n(J->srcs);
    tens_t *f = calloc(T ? T : 1, sizeof(tens_t)), *b = calloc(T ? T : 1, sizeof(tens_t));
    int keep = (int)(BU(J->k, "storeAllIntermediateStates") & 0xff);
    rnn_dir(J, 0, f, J->in_st, J->out_arr, keep);
    if (J->bidir) {
        rnn_dir(J, 1, b, 0, 0, 0);
        u64 mode = BU(J->k, "bidirectionalCombineMode");
        for (u64 t = 0; t < T; t++) {
            if (!f[t].p && !b[t].p) continue;
            id df = arr_at(J->dsts, t);
            if (mode == 1 && f[t].p && b[t].p) {   /* soma */
                for (u64 q = 0; q < (u64)f[t].n * f[t].h * f[t].w * f[t].c && q < (u64)b[t].n * b[t].h * b[t].w * b[t].c; q++) f[t].p[q] += b[t].p[q];
                seq_store(df, J->img, J->dof ? J->dof[t] : 0, &f[t], 0, f[t].n);
            } else if (mode == 2) {   /* concatenação nos canais */
                if (f[t].p) seq_store(df, J->img, J->dof ? J->dof[t] : 0, &f[t], 0, f[t].n);
                if (b[t].p) seq_store(df, J->img, J->dof ? J->dof[t] : 0, &b[t], f[t].p ? (u64)f[t].c : 0, b[t].n);
            } else {
                if (f[t].p) seq_store(df, J->img, 0, &f[t], 0, f[t].n);
                if (b[t].p && J->dsts2 && t < arr_n(J->dsts2)) seq_store(arr_at(J->dsts2, t), J->img, 0, &b[t], 0, b[t].n);
            }
        }
    } else
        for (u64 t = 0; t < T && t < arr_n(J->dsts); t++)
            if (f[t].p) seq_store(arr_at(J->dsts, t), J->img, J->dof ? J->dof[t] : 0, &f[t], 0, f[t].n);
    for (u64 t = 0; t < T; t++) { tens_free(&f[t]); tens_free(&b[t]); }
    free(f); free(b); free(J->so); free(J->dof);
    objc_release(J->k); objc_release(J->srcs); objc_release(J->dsts);
    if (J->dsts2) objc_release(J->dsts2);
    if (J->in_st) objc_release(J->in_st);
    if (J->out_arr) objc_release(J->out_arr);
    free(J);
}
static u64 *cp_offs(const u64 *p, u64 n) { if (!p || !n) return 0; u64 *r = malloc(n * 8); memcpy(r, p, n * 8); return r; }
static void rj_sched(id k, id cb, id srcs, const u64 *so, id dsts, const u64 *dof, id in_st, id out_arr, int img, int bidir, id dsts2) {
    if (!cb || !srcs || !dsts || !arr_n(srcs)) return;
    rj_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->srcs = objc_retain(srcs); J->dsts = objc_retain(dsts); J->dsts2 = dsts2 ? objc_retain(dsts2) : 0;
    J->in_st = in_st ? objc_retain(in_st) : 0; J->img = img; J->bidir = bidir;
    J->so = cp_offs(so, arr_n(srcs)); J->dof = cp_offs(dof, arr_n(srcs));
    if (out_arr) {
        /* os estados de saída entram no array do chamador já no encode; o trabalho preenche o conteúdo na ordem do buffer */
        int keep = (int)(BU(k, "storeAllIntermediateStates") & 0xff);
        u64 n = keep ? arr_n(srcs) : 1;
        J->out_arr = mps_arr();
        for (u64 i = 0; i < n; i++) {
            id st = mps_new(img ? "MPSRNNRecurrentImageState" : "MPSRNNRecurrentMatrixState");
            SO(st, "_dev", BO(k, "device"));
            SU(st, "_fmt", img ? img_fmt(arr_at(srcs, 0)) : 0);
            MSG(void, J->out_arr, "addObject:", st);
            MSG(void, out_arr, "addObject:", st);
            objc_release(st);
        }
    }
    mps_sched(cb, rj_run, J);
}
static void e_rnn_m7(id k, SEL c, id cb, id srcs, const u64 *so, id dsts, const u64 *dof, id in_st, id out) { (void)c; rj_sched(k, cb, srcs, so, dsts, dof, in_st, out, 0, 0, 0); }
static void e_rnn_m5(id k, SEL c, id cb, id srcs, id dsts, id in_st, id out) { (void)c; rj_sched(k, cb, srcs, 0, dsts, 0, in_st, out, 0, 0, 0); }
static void e_rnn_mb(id k, SEL c, id cb, id srcs, id df, id db) { (void)c; rj_sched(k, cb, srcs, 0, df, 0, 0, 0, 0, 1, db); }
static void e_rnn_i5(id k, SEL c, id cb, id srcs, id dsts, id in_st, id out) { (void)c; rj_sched(k, cb, srcs, 0, dsts, 0, in_st, out, 1, 0, 0); }
static void e_rnn_ib(id k, SEL c, id cb, id srcs, id df, id db) { (void)c; rj_sched(k, cb, srcs, 0, df, 0, 0, 0, 1, 1, db); }

/* ================================================================ registro */
#define A(cls, sel, f) do { cx_class_t *_k = mps_cls(cls); if (_k) cx_add_method(_k, sel, (void *)(f)); } while (0)
static void neuron_api(const char *c) {
    A(c, "setNeuronType:parameterA:parameterB:parameterC:", set_neuron);
    A(c, "neuronType", g_ntype);
    A(c, "neuronParameterA", g_na);
    A(c, "neuronParameterB", g_nb);
    A(c, "neuronParameterC", g_nc);
    A(c, "setNeuronToPReLUWithParametersA:", set_prelu);
}
void cx_mps_onda14_mat_init(void) {
    const char *nc[] = {"MPSMatrixFullyConnected", "MPSMatrixFullyConnectedGradient", "MPSMatrixNeuron", "MPSMatrixNeuronGradient",
                        "MPSMatrixBatchNormalization", "MPSMatrixBatchNormalizationGradient", "MPSMatrixSum", 0};
    for (int i = 0; nc[i]; i++) neuron_api(nc[i]);
    A("MPSMatrixFullyConnected", "encodeToCommandBuffer:inputMatrix:weightMatrix:biasVector:resultMatrix:", e_fc);
    A("MPSMatrixNeuron", "encodeToCommandBuffer:inputMatrix:biasVector:resultMatrix:", e_neu);
    A("MPSMatrixNeuronGradient", "encodeToCommandBuffer:gradientMatrix:inputMatrix:biasVector:resultGradientForDataMatrix:resultGradientForBiasVector:", e_neug);
    A("MPSMatrixFullyConnectedGradient", "encodeGradientForDataToCommandBuffer:gradientMatrix:weightMatrix:resultGradientForDataMatrix:", e_fcgd);
    A("MPSMatrixFullyConnectedGradient", "encodeGradientForWeightsAndBiasToCommandBuffer:gradientMatrix:inputMatrix:resultGradientForWeightMatrix:resultGradientForBiasVector:", e_fcgw);
    A("MPSMatrixBatchNormalization", "encodeToCommandBuffer:inputMatrix:meanVector:varianceVector:gammaVector:betaVector:resultMatrix:", e_mbn);
    A("MPSMatrixBatchNormalizationGradient",
      "encodeToCommandBuffer:gradientMatrix:inputMatrix:meanVector:varianceVector:gammaVector:betaVector:resultGradientForDataMatrix:resultGradientForGammaVector:resultGradientForBetaVector:", e_mbng);
    mps_hook("MPSMatrixSum", hk_msum);
    A("MPSMatrixSum", "encodeToCommandBuffer:sourceMatrices:resultMatrix:scaleVector:offsetVector:biasVector:startIndex:", e_msum);
    mps_hook("MPSMatrixCopyToImage", hk_m2i);
    A("MPSMatrixCopyToImage", "encodeToCommandBuffer:sourceMatrix:destinationImage:", e_m2i);
    A("MPSMatrixCopyToImage", "encodeBatchToCommandBuffer:sourceMatrix:destinationImages:", e_m2ib);
    mps_hook("MPSRNNMatrixInferenceLayer", hk_rnn);
    mps_hook("MPSRNNImageInferenceLayer", hk_rnn);
    A("MPSRNNMatrixInferenceLayer", "encodeSequenceToCommandBuffer:sourceMatrices:sourceOffsets:destinationMatrices:destinationOffsets:recurrentInputState:recurrentOutputStates:", e_rnn_m7);
    A("MPSRNNMatrixInferenceLayer", "encodeSequenceToCommandBuffer:sourceMatrices:destinationMatrices:recurrentInputState:recurrentOutputStates:", e_rnn_m5);
    A("MPSRNNMatrixInferenceLayer", "encodeBidirectionalSequenceToCommandBuffer:sourceSequence:destinationForwardMatrices:destinationBackwardMatrices:", e_rnn_mb);
    A("MPSRNNImageInferenceLayer", "encodeSequenceToCommandBuffer:sourceImages:destinationImages:recurrentInputState:recurrentOutputStates:", e_rnn_i5);
    A("MPSRNNImageInferenceLayer", "encodeBidirectionalSequenceToCommandBuffer:sourceSequence:destinationForwardImages:destinationBackwardImages:", e_rnn_ib);
    A("MPSRNNRecurrentMatrixState", "getRecurrentOutputMatrixForLayerIndex:", rs_mh);
    A("MPSRNNRecurrentMatrixState", "getMemoryCellMatrixForLayerIndex:", rs_mc);
    A("MPSRNNRecurrentImageState", "getRecurrentOutputImageForLayerIndex:", rs_ih);
    A("MPSRNNRecurrentImageState", "getMemoryCellImageForLayerIndex:", rs_ic);
}
