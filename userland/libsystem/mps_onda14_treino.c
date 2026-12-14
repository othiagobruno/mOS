/* mOS libSystem — MetalPerformanceShaders (onda 14): treino na CPU.
 *
 * Funções de perda (MPSCNNLoss, MPSNNForwardLoss, MPSNNLossGradient) com os rótulos de MPSCNNLossLabels, o gradiente
 * inicial (MPSNNInitialGradient) e os otimizadores (SGD com momento e Nesterov, Adam com e sem AMSGrad, RMSProp) sobre
 * MPSVector, MPSMatrix e os estados de convolução e batch norm. Tudo roda na ordem do command buffer.
 *
 * MPSVector e MPSMatrix: o buffer e o descritor vêm dos getters da classe; quando o objeto foi criado sem buffer
 * (initWithDevice:descriptor:) o buffer é alocado na primeira vez e fica associado ao objeto.
 */
#include "mps_onda14.h"

/* ================================================================ tipos de dado */
u64 dt_size(u64 dt) { u64 b = (dt & 0xffff) / 8; return b ? b : 4; }
float dt_get(const u8 *p, u64 dt) {
    switch (dt) {
    case 0x10000020: return *(const float *)p;
    case 0x10000010: return msl_h2f(*(const u16 *)p);
    case 0x20000008: return (float)*(const i8 *)p;
    case 0x20000010: return (float)*(const i16 *)p;
    case 0x20000020: return (float)*(const i32 *)p;
    case 8: return (float)*p;
    case 16: return (float)*(const u16 *)p;
    case 32: return (float)*(const u32 *)p;
    case 0x40000008: return (float)*p / 255.0f;
    }
    return *(const float *)p;
}
void dt_set(u8 *p, u64 dt, float v) {
    switch (dt) {
    case 0x10000010: *(u16 *)p = msl_f2h(v); return;
    case 0x20000008: *(i8 *)p = (i8)v; return;
    case 0x20000010: *(i16 *)p = (i16)v; return;
    case 0x20000020: *(i32 *)p = (i32)v; return;
    case 8: *p = (u8)(v < 0 ? 0 : v > 255 ? 255 : v); return;
    case 16: *(u16 *)p = (u16)v; return;
    case 32: *(u32 *)p = (u32)v; return;
    case 0x40000008: *p = (u8)(v <= 0 ? 0 : v >= 1 ? 255 : v * 255 + 0.5f); return;
    }
    *(float *)p = v;
}
/* valor guardado na classe pelo nome da chave: o getter de objeto da própria classe com o seletor da chave */
static id key_obj(id o, const char *key) {
    SEL s = sel_registerName(key);
    if (cx_responds(o->isa, s)) return MSG0(id, o, key);
    SEL d = sel_registerName("device");
    IMP g = cx_lookup(o->isa, d);
    return g ? ((id (*)(id, SEL))g)(o, s) : 0;
}
static u64 sz_of(id o, const char *k) { return o && cx_responds(o->isa, sel_registerName(k)) ? MSG0(u64, o, k) : 0; }
static u8 *buf_or_alloc(id o, u64 bytes) {
    id b = key_obj(o, "data");
    if (!b) b = key_obj(o, "buffer");
    if (!b) b = BO(o, "_mxbuf");
    if (!b) {
        id dev = key_obj(o, "device");
        if (!dev) dev = MTLCreateSystemDefaultDevice();
        b = MSG(id, dev, "newBufferWithLength:options:", bytes ? bytes : 4, (u64)0);
        if (!b) return 0;
        SO(o, "_mxbuf", b);
        objc_release(b);
    }
    return (u8 *)MSG0(void *, b, "contents") + sz_of(o, "offset");
}
int mps_vec(id v, vec_t *r) {
    memset(r, 0, sizeof *r);
    if (!v) return 0;
    id d = key_obj(v, "descriptor");
    r->n = sz_of(v, "length");
    if (!r->n && d) r->n = sz_of(d, "length");
    r->dt = sz_of(v, "dataType");
    if (!r->dt && d) r->dt = sz_of(d, "dataType");
    if (!r->dt) r->dt = 0x10000020;
    r->vecs = sz_of(v, "vectors");
    if (!r->vecs && d) r->vecs = sz_of(d, "vectors");
    if (!r->vecs) r->vecs = 1;
    r->vb = sz_of(v, "vectorBytes");
    if (!r->vb && d) r->vb = sz_of(d, "vectorBytes");
    if (!r->vb) r->vb = r->n * dt_size(r->dt);
    r->p = buf_or_alloc(v, r->vb * r->vecs);
    return r->p && r->n;
}
int mps_mx(id m, mx_t *r) {
    memset(r, 0, sizeof *r);
    if (!m) return 0;
    id d = key_obj(m, "descriptor");
    const char *k[5] = {"rows", "columns", "matrices", "rowBytes", "matrixBytes"};
    u64 v[5];
    for (int i = 0; i < 5; i++) { v[i] = sz_of(m, k[i]); if (!v[i] && d) v[i] = sz_of(d, k[i]); }
    r->rows = v[0]; r->cols = v[1]; r->mats = v[2] ? v[2] : 1;
    r->dt = sz_of(m, "dataType");
    if (!r->dt && d) r->dt = sz_of(d, "dataType");
    if (!r->dt) r->dt = 0x10000020;
    r->rb = v[3] ? v[3] : r->cols * dt_size(r->dt);
    r->mb = v[4] ? v[4] : r->rb * r->rows;
    r->p = buf_or_alloc(m, r->mb * r->mats);
    return r->p && r->rows && r->cols;
}

/* ================================================================ descritores e rótulos */
static id hk_lossdesc(id s, SEL sel) {
    (void)sel;
    return s;
}
/* MPSCNNLossDataDescriptor: os padrões de bytesPerRow e bytesPerImage saem do tamanho e do layout */
static id hk_ldd(id s, SEL sel) {
    (void)sel;
    id d = BO(s, "data");
    if (!d) return 0;
    mtl_size_t z;
    bg_get_b(s, mk("size"), &z, sizeof z);
    if (!z.w || !z.h || !z.d) return 0;
    if (MSG0(u64, d, "length") < z.w * z.h * z.d * 4) return 0;
    if (BU(s, "layout") == 0) { SU(s, "bytesPerRow", z.w * z.d * 4); SU(s, "bytesPerImage", z.w * z.h * z.d * 4); }
    else { SU(s, "bytesPerRow", z.w * 4); SU(s, "bytesPerImage", z.w * z.h * 4); }
    return s;
}
/* tensor de um MPSCNNLossDataDescriptor (HWC = 0, CHW = 1) */
static int ldd_tens(id dd, tens_t *t) {
    id d = BO(dd, "data");
    mtl_size_t z;
    bg_get_b(dd, mk("size"), &z, sizeof z);
    if (!d || !tens_alloc(t, 1, (int)z.h, (int)z.w, (int)z.d)) return 0;
    const u8 *p = MSG0(const u8 *, d, "bytes");
    u64 len = MSG0(u64, d, "length"), bpr = BU(dd, "bytesPerRow"), bpi = BU(dd, "bytesPerImage");
    int chw = BU(dd, "layout") == 1;
    for (u64 y = 0; y < z.h; y++)
        for (u64 x = 0; x < z.w; x++)
            for (u64 c = 0; c < z.d; c++) {
                u64 o = chw ? c * bpi + y * bpr + x * 4 : y * bpr + (x * z.d + c) * 4;
                t->p[TI(t, 0, y, x, c)] = o + 4 <= len ? *(const float *)(p + o) : 0;
            }
    return 1;
}
static id img_from_tens(id dev, const tens_t *t) {
    id im = img_new(dev, 4, (u64)t->w, (u64)t->h, (u64)t->c, 1);
    if (im) img_store(im, t, 0, 0);
    return im;
}
static id hk_labels(id s, SEL sel) {
    const char *n = sel;
    id dev = BO(s, "device");
    if (!dev) return 0;
    mtl_size_t ls = {1, 1, 1};
    if (bg_has(s, mk("lossImageSize"))) bg_get_b(s, mk("lossImageSize"), &ls, sizeof ls);
    if (!ls.w) ls.w = 1;
    if (!ls.h) ls.h = 1;
    if (!ls.d) ls.d = 1;
    id lab = 0, wts = 0;
    if (strstr(n, "labelsImage:")) {
        lab = BO(s, "labelsImage");
        wts = BO(s, "weightsImage");
        if (!lab) return 0;
        objc_retain(lab);
        if (wts) objc_retain(wts);
    } else {
        tens_t t;
        if (!ldd_tens(BO(s, "labelsDescriptor"), &t)) return 0;
        lab = img_from_tens(dev, &t);
        tens_free(&t);
        id wd = BO(s, "weightsDescriptor");
        if (wd && ldd_tens(wd, &t)) { wts = img_from_tens(dev, &t); tens_free(&t); }
    }
    if (!lab) return 0;
    if (!wts) {   /* sem pesos: 1 em cada elemento */
        tens_t t;
        tens_alloc(&t, 1, (int)img_h(lab), (int)img_w(lab), (int)img_c(lab));
        for (u64 i = 0; i < (u64)t.h * t.w * t.c; i++) t.p[i] = 1;
        wts = img_from_tens(dev, &t);
        tens_free(&t);
    }
    id loss = img_new(dev, 4, ls.w, ls.h, ls.d, 1);
    SO(s, "_labels", lab); SO(s, "_weights", wts); SO(s, "_loss", loss);
    objc_release(lab); objc_release(wts); objc_release(loss);
    return s;
}
static id ll_loss(id s, SEL c) { (void)c; return BO(s, "_loss"); }
static id ll_labels(id s, SEL c) { (void)c; return BO(s, "_labels"); }
static id ll_weights(id s, SEL c) { (void)c; return BO(s, "_weights"); }
/* o kernel copia os campos do descritor */
static id hk_losskern(id s, SEL sel) {
    if (!strcmp(sel, "initWithDevice:lossDescriptor:")) {
        id d = BO(s, "lossDescriptor");
        if (!d) return 0;
        const char *ku[3] = {"lossType", "reductionType", "numberOfClasses"};
        const char *kf[4] = {"weight", "labelSmoothing", "epsilon", "delta"};
        for (int i = 0; i < 3; i++) SU(s, ku[i], BU(d, ku[i]));
        for (int i = 0; i < 4; i++) SF(s, kf[i], BF(d, kf[i]));
        SU(s, "reduceAcrossBatch", BU(d, "reduceAcrossBatch") & 0xff);
    }
    return s;
}

/* ================================================================ funções de perda */
typedef struct {
    int type, red, ncls;
    float wt, ls, eps, delta;
} lossp_t;
static void lossp_of(id k, lossp_t *p) {
    p->type = (int)BU(k, "lossType"); p->red = (int)BU(k, "reductionType"); p->ncls = (int)BU(k, "numberOfClasses");
    p->wt = BF(k, "weight"); p->ls = BF(k, "labelSmoothing"); p->eps = BF(k, "epsilon"); p->delta = BF(k, "delta");
}
static int loss_is_vec(int t) { return t == 2 || t == 4 || t == 7 || t == 9; }   /* reduzem sobre os canais */
/* perda e gradiente (em relação à predição e ao rótulo) num pixel; w = peso por canal */
static float loss_px(const lossp_t *P, const float *x, const float *y, const float *w, int C, float *gx, float *gy) {
    float L = 0;
    int ncls = P->ncls > 0 ? P->ncls : C;
    switch (P->type) {
    case 2: {   /* softmax cross entropy */
        float mx = -FLT_MAXV;
        for (int c = 0; c < C; c++) if (x[c] > mx) mx = x[c];
        double s = 0;
        for (int c = 0; c < C; c++) s += expf(x[c] - mx);
        float ls = logf((float)s);
        for (int c = 0; c < C; c++) {
            float yy = y[c] * (1 - P->ls) + P->ls / ncls, lp = x[c] - mx - ls;
            L -= w[c] * yy * lp;
            if (gx) gx[c] = w[c] * (expf(lp) - yy);
            if (gy) gy[c] = -w[c] * (1 - P->ls) * lp;
        }
        return L;
    }
    case 4: case 9: {   /* categorical cross entropy e KL sobre probabilidades */
        for (int c = 0; c < C; c++) {
            float xx = x[c] > P->eps ? x[c] : (P->eps > 0 ? P->eps : 1e-12f);
            float lx = logf(xx);
            if (P->type == 4) { L -= w[c] * y[c] * lx; if (gx) gx[c] = -w[c] * y[c] / xx; if (gy) gy[c] = -w[c] * lx; }
            else {
                float ly = y[c] > 0 ? logf(y[c]) : 0;
                L += y[c] > 0 ? w[c] * y[c] * (ly - lx) : 0;
                if (gx) gx[c] = -w[c] * y[c] / xx;
                if (gy) gy[c] = y[c] > 0 ? w[c] * (ly + 1 - lx) : 0;
            }
        }
        return L;
    }
    case 7: {   /* cosine distance: 1 - soma(x*y) */
        double s = 0;
        for (int c = 0; c < C; c++) { s += (double)w[c] * x[c] * y[c]; if (gx) gx[c] = -w[c] * y[c]; if (gy) gy[c] = -w[c] * x[c]; }
        return 1 - (float)s;
    }
    }
    for (int c = 0; c < C; c++) {
        float d = x[c] - y[c], l = 0, g = 0, h = 0;
        switch (P->type) {
        case 0: l = fabsf(d); g = d > 0 ? 1 : d < 0 ? -1 : 0; h = -g; break;
        case 1: l = d * d; g = 2 * d; h = -g; break;
        case 3: {   /* sigmoid cross entropy em logits */
            float yy = y[c] * (1 - P->ls) + 0.5f * P->ls;
            l = (x[c] > 0 ? x[c] : 0) - x[c] * yy + log1pf(expf(-fabsf(x[c])));
            g = 1.0f / (1.0f + expf(-x[c])) - yy;
            h = -x[c] * (1 - P->ls);
            break;
        }
        case 5: { float m = 1 - y[c] * x[c]; l = m > 0 ? m : 0; g = m > 0 ? -y[c] : 0; h = m > 0 ? -x[c] : 0; break; }
        case 6: {
            float ad = fabsf(d), dl = P->delta > 0 ? P->delta : 1;
            if (ad <= dl) { l = 0.5f * d * d; g = d; } else { l = dl * (ad - 0.5f * dl); g = d > 0 ? dl : -dl; }
            h = -g;
            break;
        }
        case 8: {   /* log loss sobre probabilidades */
            float e = P->eps > 0 ? P->eps : 1e-7f;
            l = -(y[c] * logf(x[c] + e) + (1 - y[c]) * logf(1 - x[c] + e));
            g = -y[c] / (x[c] + e) + (1 - y[c]) / (1 - x[c] + e);
            h = -logf(x[c] + e) + logf(1 - x[c] + e);
            break;
        }
        }
        L += w[c] * l;
        if (gx) gx[c] = w[c] * g;
        if (gy) gy[c] = w[c] * h;
    }
    return L;
}
/* uma imagem: perda total, a contagem para a média e o gradiente (sem a escala da redução) */
typedef struct { double sum; double cnt, nz; } lsum_t;
static void loss_img(const lossp_t *P, const tens_t *x, const tens_t *y, const tens_t *w, tens_t *gx, tens_t *gy, tens_t *per, lsum_t *s) {
    int C = x->c;
    float *xv = calloc((u64)C * 5, 4);
    float *yv = xv + C, *wv = yv + C, *g1 = wv + C, *g2 = g1 + C;
    int vec = loss_is_vec(P->type);
    for (int b = 0; b < x->n; b++)
        for (int yy = 0; yy < x->h; yy++)
            for (int xx = 0; xx < x->w; xx++) {
                for (int c = 0; c < C; c++) {
                    xv[c] = x->p[TI(x, b, yy, xx, c)];
                    yv[c] = tens_px(y, y->n == 1 ? 0 : b, yy, xx, c, 1);
                    wv[c] = w && w->p ? tens_px(w, w->n == 1 ? 0 : b, yy, xx, w->c == 1 ? 0 : c, 1) : 1;
                    if (wv[c] != 0) s->nz += vec ? 0 : 1;
                }
                float L = loss_px(P, xv, yv, wv, C, gx ? g1 : 0, gy ? g2 : 0);
                if (vec) { int any = 0; for (int c = 0; c < C; c++) any |= wv[c] != 0; s->nz += any; }
                s->sum += L;
                s->cnt += vec ? 1 : C;
                if (per && per->p) {
                    if (vec || per->c == 1) per->p[TI(per, b, yy % per->h, xx % per->w, 0)] += L;
                    else for (int c = 0; c < C && c < per->c; c++) per->p[TI(per, b, yy, xx, c)] = wv[c] * 0 + L / C;
                }
                for (int c = 0; c < C; c++) {
                    if (gx) gx->p[TI(gx, b, yy, xx, c)] = g1[c];
                    if (gy) gy->p[TI(gy, b, yy, xx, c)] = g2[c];
                }
            }
    free(xv);
}
static float red_scale(const lossp_t *P, const lsum_t *s) {
    float k = P->wt;
    if (P->red == 2) k /= (float)(s->cnt > 0 ? s->cnt : 1);
    else if (P->red == 3) k /= (float)(s->nz > 0 ? s->nz : 1);
    return k;
}

/* MPSCNNLoss: o destino recebe o gradiente; o lossImage dos rótulos recebe a perda */
typedef struct { id k, srcs, labs, dsts; } lj_t;
static void cnnloss_run(void *a) {
    lj_t *J = a;
    lossp_t P;
    lossp_of(J->k, &P);
    int across = (int)(BU(J->k, "reduceAcrossBatch") & 1);
    u64 n = arr_n(J->srcs);
    tens_t *X = calloc(n ? n : 1, sizeof(tens_t)), *G = calloc(n ? n : 1, sizeof(tens_t));
    lsum_t *S = calloc(n ? n : 1, sizeof(lsum_t)), tot = {0, 0, 0};
    for (u64 i = 0; i < n; i++) {
        id lab = arr_at(J->labs, i);
        tens_t y, w;
        if (!img_load(arr_at(J->srcs, i), 0, ~(u64)0, &X[i])) continue;
        if (!lab || !img_load(BO(lab, "_labels"), 0, ~(u64)0, &y)) continue;
        if (!img_load(BO(lab, "_weights"), 0, ~(u64)0, &w)) memset(&w, 0, sizeof w);
        tens_alloc(&G[i], X[i].n, X[i].h, X[i].w, X[i].c);
        loss_img(&P, &X[i], &y, &w, &G[i], 0, 0, &S[i]);
        tot.sum += S[i].sum; tot.cnt += S[i].cnt; tot.nz += S[i].nz;
        tens_free(&y);
        tens_free(&w);
    }
    for (u64 i = 0; i < n; i++) {
        if (!G[i].p) continue;
        const lsum_t *s = across ? &tot : &S[i];
        float k = P.red == 0 ? P.wt : red_scale(&P, s);
        for (u64 q = 0; q < (u64)G[i].n * G[i].h * G[i].w * G[i].c; q++) G[i].p[q] *= k;
        id dst = arr_at(J->dsts, i);
        if (dst) img_store(dst, &G[i], 0, 0);
        id lab = arr_at(J->labs, i), li = lab ? BO(lab, "_loss") : 0;
        if (li) {
            tens_t L;
            tens_alloc(&L, 1, (int)img_h(li), (int)img_w(li), (int)img_c(li));
            if (P.red == 0 && L.w == X[i].w && L.h == X[i].h) {
                tens_t y, w;
                lsum_t d = {0, 0, 0};
                img_load(BO(lab, "_labels"), 0, ~(u64)0, &y);
                if (!img_load(BO(lab, "_weights"), 0, ~(u64)0, &w)) memset(&w, 0, sizeof w);
                tens_t per;
                tens_alloc(&per, X[i].n, L.h, L.w, L.c);
                loss_img(&P, &X[i], &y, &w, 0, 0, &per, &d);
                for (u64 q = 0; q < (u64)L.h * L.w * L.c; q++) L.p[q] = per.p[q] * P.wt;
                tens_free(&per); tens_free(&y); tens_free(&w);
            } else {
                float v = (float)s->sum * (P.red == 0 ? P.wt : red_scale(&P, s));
                for (u64 q = 0; q < (u64)L.h * L.w * L.c; q++) L.p[q] = v;
            }
            img_store(li, &L, 0, 0);
            tens_free(&L);
        }
    }
    for (u64 i = 0; i < n; i++) { tens_free(&X[i]); tens_free(&G[i]); }
    free(X); free(G); free(S);
    objc_release(J->k); objc_release(J->srcs); objc_release(J->labs); objc_release(J->dsts); free(J);
}
static void lj_sched(id k, id cb, id srcs, id labs, id dsts) {
    lj_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->srcs = objc_retain(srcs); J->labs = objc_retain(labs); J->dsts = objc_retain(dsts);
    mps_sched(cb, cnnloss_run, J);
}
static id one_arr(id o) { id a = mps_arr(); if (o) MSG(void, a, "addObject:", o); return objc_autorelease(a); }
static void cl_enc(id k, SEL c, id cb, id src, id lab, id dst) { (void)c; if (src && lab && dst) lj_sched(k, cb, one_arr(src), one_arr(lab), one_arr(dst)); }
static id cl_enc_ret(id k, SEL c, id cb, id src, id lab) {
    (void)c;
    if (!src || !lab) return 0;
    id s[1] = {src};
    id d = mps_dst_for(k, cb, s, 1, 0);
    if (!d) return 0;
    lj_sched(k, cb, one_arr(src), one_arr(lab), one_arr(d));
    return objc_autorelease(d);
}
static void cl_encb(id k, SEL c, id cb, id srcs, id labs, id dsts) { (void)c; if (srcs && labs && dsts) lj_sched(k, cb, srcs, labs, dsts); }
static id cl_encb_ret(id k, SEL c, id cb, id srcs, id labs) {
    (void)c;
    id a = mps_arr();
    for (u64 i = 0; i < arr_n(srcs); i++) {
        id s[1] = {arr_at(srcs, i)};
        id d = mps_dst_for(k, cb, s, 1, 0);
        if (d) { MSG(void, a, "addObject:", d); objc_release(d); }
    }
    lj_sched(k, cb, srcs, labs, a);
    return objc_autorelease(a);
}

/* MPSNNForwardLoss: o destino recebe a perda (1x1 com redução, por pixel sem); os estados guardam o que o gradiente usa */
typedef struct { id k, srcs, labs, wts, dsts; } fl_t;
static void fwdloss_run(void *a) {
    fl_t *J = a;
    lossp_t P;
    lossp_of(J->k, &P);
    int across = (int)(BU(J->k, "reduceAcrossBatch") & 1);
    u64 n = arr_n(J->srcs);
    lsum_t *S = calloc(n ? n : 1, sizeof(lsum_t)), tot = {0, 0, 0};
    tens_t *PER = calloc(n ? n : 1, sizeof(tens_t));
    for (u64 i = 0; i < n; i++) {
        tens_t x, y, w;
        if (!img_load(arr_at(J->srcs, i), 0, ~(u64)0, &x)) continue;
        if (!img_load(arr_at(J->labs, i), 0, ~(u64)0, &y)) { tens_free(&x); continue; }
        id wi = J->wts ? arr_at(J->wts, i) : 0;
        if (!wi || !img_load(wi, 0, ~(u64)0, &w)) memset(&w, 0, sizeof w);
        id d = arr_at(J->dsts, i);
        if (P.red == 0 && d) tens_alloc(&PER[i], x.n, x.h, x.w, (int)img_c(d));
        loss_img(&P, &x, &y, &w, 0, 0, P.red == 0 ? &PER[i] : 0, &S[i]);
        tot.sum += S[i].sum; tot.cnt += S[i].cnt; tot.nz += S[i].nz;
        tens_free(&x); tens_free(&y); tens_free(&w);
    }
    for (u64 i = 0; i < n; i++) {
        id d = arr_at(J->dsts, i);
        if (!d) continue;
        tens_t L;
        if (P.red == 0 && PER[i].p) {
            for (u64 q = 0; q < (u64)PER[i].n * PER[i].h * PER[i].w * PER[i].c; q++) PER[i].p[q] *= P.wt;
            img_store(d, &PER[i], 0, 0);
            continue;
        }
        const lsum_t *s = across ? &tot : &S[i];
        tens_alloc(&L, (int)img_n(d), (int)img_h(d), (int)img_w(d), (int)img_c(d));
        float v = (float)s->sum * red_scale(&P, s);
        for (u64 q = 0; q < (u64)L.n * L.h * L.w * L.c; q++) L.p[q] = v;
        img_store(d, &L, 0, 0);
        tens_free(&L);
    }
    for (u64 i = 0; i < n; i++) tens_free(&PER[i]);
    free(PER); free(S);
    objc_release(J->k); objc_release(J->srcs); objc_release(J->labs); if (J->wts) objc_release(J->wts); objc_release(J->dsts); free(J);
}
static id fl_dst(id k, id cb, id src) {
    u64 red = BU(k, "reductionType");
    int vec = loss_is_vec((int)BU(k, "lossType"));
    id d = red ? img_desc(4, 1, 1, 1, img_n(src)) : img_desc(4, img_w(src), img_h(src), vec ? 1 : img_c(src), img_n(src));
    return img_new_like(mps_cb_dev(cb), d);
}
static void fl_states(id k, id srcs, id labs, id wts, id sts, id dsts) {
    for (u64 i = 0; i < arr_n(srcs) && sts; i++) {
        id st = arr_at(sts, i);
        if (!st) continue;
        SO(st, "_fwd", k); SO(st, "_s0", arr_at(srcs, i)); SO(st, "_s1", arr_at(labs, i));
        if (wts) SO(st, "_s2", arr_at(wts, i));
        if (dsts) SO(st, "_dst", arr_at(dsts, i));
    }
}
static void fl_sched(id k, id cb, id srcs, id labs, id wts, id dsts) {
    fl_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->srcs = objc_retain(srcs); J->labs = objc_retain(labs); J->wts = wts ? objc_retain(wts) : 0; J->dsts = objc_retain(dsts);
    mps_sched(cb, fwdloss_run, J);
}
static void fl_encb(id k, SEL c, id cb, id srcs, id labs, id wts, id sts, id dsts) {
    (void)c;
    if (!srcs || !labs || !dsts) return;
    fl_states(k, srcs, labs, wts, sts, dsts);
    fl_sched(k, cb, srcs, labs, wts, dsts);
}
static id fl_encb_ret(id k, SEL c, id cb, id srcs, id labs, id wts, id *outst, BOOL temp) {
    (void)c; (void)temp;
    if (!srcs || !labs) return 0;
    id a = mps_arr(), sa = outst ? mps_arr() : 0;
    for (u64 i = 0; i < arr_n(srcs); i++) {
        id d = fl_dst(k, cb, arr_at(srcs, i));
        if (d) { MSG(void, a, "addObject:", d); objc_release(d); }
        if (sa) { id st = mps_state_new("MPSNNGradientState", k, arr_at(srcs, i), d); if (st) { MSG(void, sa, "addObject:", st); objc_release(st); } }
    }
    fl_states(k, srcs, labs, wts, sa, a);
    fl_sched(k, cb, srcs, labs, wts, a);
    if (outst) *outst = objc_autorelease(sa);
    return objc_autorelease(a);
}
/* MPSNNLossGradient: gradiente da perda vezes o gradiente que chega (escalar 1x1 ou por pixel) */
typedef struct { id k, grads, srcs, labs, wts, dsts; } lg_t;
static void lossgrad_run(void *a) {
    lg_t *J = a;
    lossp_t P;
    lossp_of(J->k, &P);
    int across = (int)(BU(J->k, "reduceAcrossBatch") & 1), lab = (int)(BU(J->k, "computeLabelGradients") & 1);
    u64 n = arr_n(J->srcs);
    tens_t *G = calloc(n ? n : 1, sizeof(tens_t));
    lsum_t *S = calloc(n ? n : 1, sizeof(lsum_t)), tot = {0, 0, 0};
    for (u64 i = 0; i < n; i++) {
        tens_t x, y, w;
        if (!img_load(arr_at(J->srcs, i), 0, ~(u64)0, &x)) continue;
        if (!img_load(arr_at(J->labs, i), 0, ~(u64)0, &y)) { tens_free(&x); continue; }
        id wi = J->wts ? arr_at(J->wts, i) : 0;
        if (!wi || !img_load(wi, 0, ~(u64)0, &w)) memset(&w, 0, sizeof w);
        if (lab) tens_alloc(&G[i], y.n, y.h, y.w, y.c); else tens_alloc(&G[i], x.n, x.h, x.w, x.c);
        loss_img(&P, &x, &y, &w, lab ? 0 : &G[i], lab ? &G[i] : 0, 0, &S[i]);
        tot.sum += S[i].sum; tot.cnt += S[i].cnt; tot.nz += S[i].nz;
        tens_free(&x); tens_free(&y); tens_free(&w);
    }
    for (u64 i = 0; i < n; i++) {
        id d = arr_at(J->dsts, i);
        if (!d || !G[i].p) continue;
        float k = P.red == 0 ? P.wt : red_scale(&P, across ? &tot : &S[i]);
        tens_t up;
        int hu = img_load(arr_at(J->grads, i), 0, ~(u64)0, &up);
        for (int b = 0; b < G[i].n; b++)
            for (int y = 0; y < G[i].h; y++)
                for (int x = 0; x < G[i].w; x++)
                    for (int c = 0; c < G[i].c; c++) {
                        float u = hu ? tens_px(&up, up.n == 1 ? 0 : b, up.h == 1 ? 0 : y, up.w == 1 ? 0 : x, up.c == 1 ? 0 : c, 1) : 1;
                        G[i].p[TI(&G[i], b, y, x, c)] *= k * u;
                    }
        if (hu) tens_free(&up);
        img_store(d, &G[i], 0, 0);
    }
    for (u64 i = 0; i < n; i++) tens_free(&G[i]);
    free(G); free(S);
    objc_release(J->k); objc_release(J->grads); objc_release(J->srcs); objc_release(J->labs); if (J->wts) objc_release(J->wts);
    objc_release(J->dsts); free(J);
}
static void lg_sched(id k, id cb, id gr, id srcs, id labs, id wts, id dsts) {
    lg_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->grads = objc_retain(gr); J->srcs = objc_retain(srcs); J->labs = objc_retain(labs);
    J->wts = wts ? objc_retain(wts) : 0; J->dsts = objc_retain(dsts);
    mps_sched(cb, lossgrad_run, J);
}
static void lg_encb(id k, SEL c, id cb, id gr, id srcs, id labs, id wts, id sts, id dsts) {
    (void)c; (void)sts;
    if (gr && srcs && labs && dsts) lg_sched(k, cb, gr, srcs, labs, wts, dsts);
}
static id lg_encb_ret(id k, SEL c, id cb, id gr, id srcs, id labs, id wts, id sts) {
    (void)c; (void)sts;
    if (!gr || !srcs || !labs) return 0;
    int lab = (int)(BU(k, "computeLabelGradients") & 1);
    id a = mps_arr();
    for (u64 i = 0; i < arr_n(srcs); i++) {
        id ref = lab ? arr_at(labs, i) : arr_at(srcs, i);
        id d = img_new_like(mps_cb_dev(cb), img_desc(img_fmt(ref), img_w(ref), img_h(ref), img_c(ref), img_n(ref)));
        if (d) { MSG(void, a, "addObject:", d); objc_release(d); }
    }
    lg_sched(k, cb, gr, srcs, labs, wts, a);
    return objc_autorelease(a);
}
/* gradiente inicial: uns no tamanho da fonte */
static void ig_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) { (void)k; (void)nin; (void)st; *w = in[0].w; *h = in[0].h; *c = in[0].c; }
static void ig_run(mjob_t *j) { tens_t *o = &j->out; for (u64 i = 0; i < (u64)o->n * o->h * o->w * o->c; i++) o->p[i] = 1; }
static const mps_op_t OP_INITG = {OPK_UNARY, ig_shape, ig_run, 0};

/* ================================================================ otimizadores */
typedef struct { float lr, rescale, cmax, cmin, rscale; int clip, rtype; } optp_t;
static void optp_of(id k, optp_t *p) {
    p->lr = BF(k, "learningRate"); p->rescale = BF(k, "gradientRescale");
    p->clip = (int)(BU(k, "applyGradientClipping") & 1); p->cmax = BF(k, "gradientClipMax"); p->cmin = BF(k, "gradientClipMin");
    p->rscale = BF(k, "regularizationScale"); p->rtype = (int)BU(k, "regularizationType");
}
static float opt_g(const optp_t *p, float g, float v) {
    g *= p->rescale;
    if (p->clip) { if (g > p->cmax) g = p->cmax; if (g < p->cmin) g = p->cmin; }
    if (p->rtype == 1) g += p->rscale * (v > 0 ? 1.0f : v < 0 ? -1.0f : 0.0f);
    else if (p->rtype == 2) g += p->rscale * v;
    return g;
}
/* o descritor passa os campos comuns ao otimizador */
static id hk_opt(id s, SEL sel) {
    id d = BO(s, "optimizerDescriptor");
    if (strstr(sel, "optimizerDescriptor:")) {
        if (!d) return 0;
        const char *kf[5] = {"learningRate", "gradientRescale", "gradientClipMax", "gradientClipMin", "regularizationScale"};
        for (int i = 0; i < 5; i++) SF(s, kf[i], BF(d, kf[i]));
        SU(s, "applyGradientClipping", BU(d, "applyGradientClipping") & 1);
        SU(s, "regularizationType", BU(d, "regularizationType"));
    }
    if (bg_has(s, mk("useNestrovMomentum")) && !bg_has(s, mk("useNesterovMomentum"))) SU(s, "useNesterovMomentum", BU(s, "useNestrovMomentum") & 1);
    if (bg_has(s, mk("useNesterovMomentum"))) SU(s, "useNestrovMomentum", BU(s, "useNesterovMomentum") & 1);
    return s;
}
static void opt_set_lr(id s, SEL c, float lr) { (void)c; SF(s, "learningRate", lr); }
/* uma atualização: arrays de floats de mesmo tamanho; m, v e vmax podem ser nulos */
enum { OPT_SGD, OPT_ADAM, OPT_RMS };
typedef struct { int kind; optp_t p; float mom, b1, b2, eps, decay; int nest; u64 t; } optrun_t;
static void opt_step(const optrun_t *o, u64 n, float (*rd)(void *, u64), void (*wr)(void *, u64, float), void *g, void *x, void *m, void *v, void *vmax, void *out) {
    for (u64 i = 0; i < n; i++) {
        float xv = rd(x, i), gv = opt_g(&o->p, rd(g, i), xv), r;
        if (o->kind == OPT_SGD) {
            if (m) {
                float mt = o->mom * rd(m, i) + o->p.lr * gv;
                wr(m, i, mt);
                r = o->nest ? xv - (o->mom * mt + o->p.lr * gv) : xv - mt;
            } else r = xv - o->p.lr * gv;
        } else if (o->kind == OPT_ADAM) {
            float mt = o->b1 * (m ? rd(m, i) : 0) + (1 - o->b1) * gv;
            float vt = o->b2 * (v ? rd(v, i) : 0) + (1 - o->b2) * gv * gv;
            if (m) wr(m, i, mt);
            if (v) wr(v, i, vt);
            float vu = vt;
            if (vmax) { float vm = rd(vmax, i); if (vt > vm) vm = vt; wr(vmax, i, vm); vu = vm; }
            float t = (float)(o->t ? o->t : 1);
            float lrt = o->p.lr * sqrtf(1 - powf(o->b2, t)) / (1 - powf(o->b1, t));
            r = xv - lrt * mt / (sqrtf(vu) + o->eps);
        } else {
            float st = o->decay * (m ? rd(m, i) : 0) + (1 - o->decay) * gv * gv;
            if (m) wr(m, i, st);
            r = xv - o->p.lr * gv / (sqrtf(st) + o->eps);
        }
        wr(out, i, r);
    }
}
static float rd_v(void *a, u64 i) { return vec_get((const vec_t *)a, i); }
static void wr_v(void *a, u64 i, float x) { vec_set((const vec_t *)a, i, x); }
static float rd_f(void *a, u64 i) { return ((const float *)a)[i]; }
static void wr_f(void *a, u64 i, float x) { ((float *)a)[i] = x; }
/* matriz vista como vetor linear de rows*cols*mats, respeitando rowBytes */
typedef struct { mx_t m; } mxv_t;
static float rd_m(void *a, u64 i) { mx_t *m = &((mxv_t *)a)->m; u64 per = m->rows * m->cols; return mx_get(m, i / per, (i % per) / m->cols, i % m->cols); }
static void wr_m(void *a, u64 i, float x) { mx_t *m = &((mxv_t *)a)->m; u64 per = m->rows * m->cols; mx_set(m, i / per, (i % per) / m->cols, i % m->cols, x); }
static void optrun_of(id k, optrun_t *o) {
    memset(o, 0, sizeof *o);
    optp_of(k, &o->p);
    if (mps_isa(k, "MPSNNOptimizerAdam")) {
        o->kind = OPT_ADAM; o->b1 = (float)BD(k, "beta1"); o->b2 = (float)BD(k, "beta2"); o->eps = BF(k, "epsilon");
        u64 t = BU(k, "timeStep") + 1;   /* o passo avança a cada encode */
        SU(k, "timeStep", t);
        o->t = t;
    } else if (mps_isa(k, "MPSNNOptimizerRMSProp")) { o->kind = OPT_RMS; o->decay = (float)BD(k, "decay"); o->eps = BF(k, "epsilon"); }
    else { o->kind = OPT_SGD; o->mom = BF(k, "momentumScale"); o->nest = (int)(BU(k, "useNesterovMomentum") & 1); }
}
/* trabalho agendado: os objetos ficam retidos até o commit */
typedef struct { optrun_t o; int ismx; id g, x, m, v, vm, r; } oj_t;
static void oj_run(void *a) {
    oj_t *J = a;
    if (J->ismx) {
        mxv_t g, x, m, v, vm, r;
        if (mps_mx(J->g, &g.m) && mps_mx(J->x, &x.m) && mps_mx(J->r, &r.m)) {
            int hm = J->m && mps_mx(J->m, &m.m), hv = J->v && mps_mx(J->v, &v.m), hx = J->vm && mps_mx(J->vm, &vm.m);
            opt_step(&J->o, x.m.rows * x.m.cols * x.m.mats, rd_m, wr_m, &g, &x, hm ? &m : 0, hv ? &v : 0, hx ? &vm : 0, &r);
        }
    } else {
        vec_t g, x, m, v, vm, r;
        if (mps_vec(J->g, &g) && mps_vec(J->x, &x) && mps_vec(J->r, &r)) {
            int hm = J->m && mps_vec(J->m, &m), hv = J->v && mps_vec(J->v, &v), hx = J->vm && mps_vec(J->vm, &vm);
            u64 n = x.n * x.vecs;
            opt_step(&J->o, n, rd_v, wr_v, &g, &x, hm ? &m : 0, hv ? &v : 0, hx ? &vm : 0, &r);
        }
    }
    id *ob[6] = {&J->g, &J->x, &J->m, &J->v, &J->vm, &J->r};
    for (int i = 0; i < 6; i++) if (*ob[i]) objc_release(*ob[i]);
    free(J);
}
static void oj_sched(id k, id cb, int ismx, id g, id x, id m, id v, id vm, id r) {
    if (!g || !x || !r) return;
    oj_t *J = calloc(1, sizeof *J);
    optrun_of(k, &J->o);
    J->ismx = ismx;
    J->g = objc_retain(g); J->x = objc_retain(x); J->r = objc_retain(r);
    J->m = m ? objc_retain(m) : 0; J->v = v ? objc_retain(v) : 0; J->vm = vm ? objc_retain(vm) : 0;
    mps_sched(cb, oj_run, J);
}
/* SGD e RMSProp: (gradiente, valores, momento/soma dos quadrados, resultado) */
static void op_v4(id k, SEL c, id cb, id g, id x, id m, id r) { (void)c; oj_sched(k, cb, 0, g, x, m, 0, 0, r); }
static void op_m4(id k, SEL c, id cb, id g, id x, id m, id r) { (void)c; oj_sched(k, cb, 1, g, x, m, 0, 0, r); }
/* Adam: (gradiente, valores, momento, velocidade[, velocidade máxima], resultado) */
static void ad_v5(id k, SEL c, id cb, id g, id x, id m, id v, id r) { (void)c; oj_sched(k, cb, 0, g, x, m, v, 0, r); }
static void ad_m5(id k, SEL c, id cb, id g, id x, id m, id v, id r) { (void)c; oj_sched(k, cb, 1, g, x, m, v, 0, r); }
static void ad_v6(id k, SEL c, id cb, id g, id x, id m, id v, id vm, id r) { (void)c; oj_sched(k, cb, 0, g, x, m, v, vm, r); }
static void ad_m6(id k, SEL c, id cb, id g, id x, id m, id v, id vm, id r) { (void)c; oj_sched(k, cb, 1, g, x, m, v, vm, r); }
/* estados: buffers de floats (pesos e viés; gama e beta) com vetores de momento opcionais */
typedef struct { optrun_t o; id gw, gb, xw, xb, rw, rb, m[2], v[2], vm[2]; u64 xwo, xbo; } sj_t;
/* opt_step lê o momento com a mesma função dos dados: para os estados, momento e dados usam leitores diferentes */
static void sj_part2(const optrun_t *o, id g, id x, u64 xo, id r, id m, id v, id vm) {
    u64 ng, nx, nr;
    float *gp = buf_f(g, 0, &ng), *xp = buf_f(x, xo, &nx), *rp = buf_f(r, 0, &nr);
    if (!gp || !xp || !rp) return;
    u64 n = ng < nx ? ng : nx;
    if (nr < n) n = nr;
    vec_t mv, vv, xv;
    int hm = m && mps_vec(m, &mv), hv = v && mps_vec(v, &vv), hx = vm && mps_vec(vm, &xv);
    /* cópias float dos vetores de estado, atualizadas e devolvidas */
    float *fm = hm ? calloc(n, 4) : 0, *fv = hv ? calloc(n, 4) : 0, *fx = hx ? calloc(n, 4) : 0;
    for (u64 i = 0; i < n; i++) {
        if (fm) fm[i] = i < mv.n * mv.vecs ? vec_get(&mv, i) : 0;
        if (fv) fv[i] = i < vv.n * vv.vecs ? vec_get(&vv, i) : 0;
        if (fx) fx[i] = i < xv.n * xv.vecs ? vec_get(&xv, i) : 0;
    }
    opt_step(o, n, rd_f, wr_f, gp, xp, fm, fv, fx, rp);
    for (u64 i = 0; i < n; i++) {
        if (fm && i < mv.n * mv.vecs) vec_set(&mv, i, fm[i]);
        if (fv && i < vv.n * vv.vecs) vec_set(&vv, i, fv[i]);
        if (fx && i < xv.n * xv.vecs) vec_set(&xv, i, fx[i]);
    }
    free(fm); free(fv); free(fx);
}
static void sj_run(void *a) {
    sj_t *J = a;
    sj_part2(&J->o, J->gw, J->xw, J->xwo, J->rw, J->m[0], J->v[0], J->vm[0]);
    sj_part2(&J->o, J->gb, J->xb, J->xbo, J->rb, J->m[1], J->v[1], J->vm[1]);
    id *ob[12] = {&J->gw, &J->gb, &J->xw, &J->xb, &J->rw, &J->rb, &J->m[0], &J->m[1], &J->v[0], &J->v[1], &J->vm[0], &J->vm[1]};
    for (int i = 0; i < 12; i++) if (*ob[i]) objc_release(*ob[i]);
    free(J);
}
static id ret(id o) { return o ? objc_retain(o) : 0; }
static void sj_sched(id k, id cb, id gw, id gb, id xw, u64 xwo, id xb, u64 xbo, id rw, id rb, id ms, id vs, id vms) {
    sj_t *J = calloc(1, sizeof *J);
    optrun_of(k, &J->o);
    J->gw = ret(gw); J->gb = ret(gb); J->xw = ret(xw); J->xb = ret(xb); J->rw = ret(rw); J->rb = ret(rb);
    J->xwo = xwo; J->xbo = xbo;
    for (int i = 0; i < 2; i++) {
        J->m[i] = ms && arr_n(ms) > (u64)i ? ret(arr_at(ms, i)) : 0;
        J->v[i] = vs && arr_n(vs) > (u64)i ? ret(arr_at(vs, i)) : 0;
        J->vm[i] = vms && arr_n(vms) > (u64)i ? ret(arr_at(vms, i)) : 0;
    }
    mps_sched(cb, sj_run, J);
}
static id gs_w(id st) { return MSG0(id, st, "gradientForWeights"); }
static id gs_b(id st) { return MSG0(id, st, "gradientForBiases"); }
static void conv_st(id k, id cb, id gst, id src, id ms, id vs, id vms, id res) {
    if (!gst || !src || !res) return;
    sj_sched(k, cb, gs_w(gst), gs_b(gst), BO(src, "weights"), BU(src, "weightsOffset"), BO(src, "biases"), BU(src, "biasesOffset"),
             BO(res, "weights"), BO(res, "biases"), ms, vs, vms);
}
static void bn_st(id k, id cb, id gst, id src, id ms, id vs, id vms, id res) {
    if (!gst || !src || !res) return;
    sj_sched(k, cb, MSG0(id, gst, "gradientForGamma"), MSG0(id, gst, "gradientForBeta"), MSG0(id, src, "gamma"), 0,
             MSG0(id, src, "beta"), 0, BO(res, "gamma"), BO(res, "beta"), ms, vs, vms);
}
/* SGD e RMSProp */
static void o_conv(id k, SEL c, id cb, id g, id s, id ms, id r) { (void)c; conv_st(k, cb, g, s, ms, 0, 0, r); }
static void o_bn(id k, SEL c, id cb, id st, id ms, id r) { (void)c; bn_st(k, cb, st, st, ms, 0, 0, r); }
static void o_bng(id k, SEL c, id cb, id g, id s, id ms, id r) { (void)c; bn_st(k, cb, g, s, ms, 0, 0, r); }
/* Adam */
static void a_conv(id k, SEL c, id cb, id g, id s, id ms, id vs, id r) { (void)c; conv_st(k, cb, g, s, ms, vs, 0, r); }
static void a_conv_m(id k, SEL c, id cb, id g, id s, id ms, id vs, id vms, id r) { (void)c; conv_st(k, cb, g, s, ms, vs, vms, r); }
static void a_bn(id k, SEL c, id cb, id st, id ms, id vs, id r) { (void)c; bn_st(k, cb, st, st, ms, vs, 0, r); }
static void a_bn_m(id k, SEL c, id cb, id st, id ms, id vs, id vms, id r) { (void)c; bn_st(k, cb, st, st, ms, vs, vms, r); }
static void a_bng(id k, SEL c, id cb, id g, id s, id ms, id vs, id r) { (void)c; bn_st(k, cb, g, s, ms, vs, 0, r); }
static void a_bng_m(id k, SEL c, id cb, id g, id s, id ms, id vs, id vms, id r) { (void)c; bn_st(k, cb, g, s, ms, vs, vms, r); }

/* ================================================================ registro */
#define A(cls, sel, f) do { cx_class_t *_k = mps_cls(cls); if (_k) cx_add_method(_k, sel, (void *)(f)); } while (0)
void cx_mps_onda14_treino_init(void) {
    mps_hook("MPSCNNLossDescriptor", hk_lossdesc);
    mps_hook("MPSCNNLossDataDescriptor", hk_ldd);
    mps_hook("MPSCNNLossLabels", hk_labels);
    A("MPSCNNLossLabels", "lossImage", ll_loss);
    A("MPSCNNLossLabels", "labelsImage", ll_labels);
    A("MPSCNNLossLabels", "weightsImage", ll_weights);
    const char *lk[3] = {"MPSCNNLoss", "MPSNNForwardLoss", "MPSNNLossGradient"};
    for (int i = 0; i < 3; i++) mps_hook(lk[i], hk_losskern);
    A("MPSCNNLoss", "encodeToCommandBuffer:sourceImage:labels:destinationImage:", cl_enc);
    A("MPSCNNLoss", "encodeToCommandBuffer:sourceImage:labels:", cl_enc_ret);
    A("MPSCNNLoss", "encodeBatchToCommandBuffer:sourceImages:labels:destinationImages:", cl_encb);
    A("MPSCNNLoss", "encodeBatchToCommandBuffer:sourceImages:labels:", cl_encb_ret);
    A("MPSNNForwardLoss", "encodeBatchToCommandBuffer:sourceImages:labels:weights:destinationStates:destinationImages:", fl_encb);
    A("MPSNNForwardLoss", "encodeBatchToCommandBuffer:sourceImages:labels:weights:destinationStates:destinationStateIsTemporary:", fl_encb_ret);
    A("MPSNNLossGradient", "encodeBatchToCommandBuffer:sourceGradients:sourceImages:labels:weights:sourceStates:destinationGradients:", lg_encb);
    A("MPSNNLossGradient", "encodeBatchToCommandBuffer:sourceGradients:sourceImages:labels:weights:sourceStates:", lg_encb_ret);
    mps_op("MPSNNInitialGradient", &OP_INITG);
    mps_hook("MPSNNOptimizer", hk_opt);
    A("MPSNNOptimizer", "setLearningRate:", opt_set_lr);
    const char *sg = "MPSNNOptimizerStochasticGradientDescent", *rm = "MPSNNOptimizerRMSProp", *ad = "MPSNNOptimizerAdam";
    A(sg, "encodeToCommandBuffer:inputGradientVector:inputValuesVector:inputMomentumVector:resultValuesVector:", op_v4);
    A(sg, "encodeToCommandBuffer:inputGradientMatrix:inputValuesMatrix:inputMomentumMatrix:resultValuesMatrix:", op_m4);
    A(sg, "encodeToCommandBuffer:convolutionGradientState:convolutionSourceState:inputMomentumVectors:resultState:", o_conv);
    A(sg, "encodeToCommandBuffer:batchNormalizationState:inputMomentumVectors:resultState:", o_bn);
    A(sg, "encodeToCommandBuffer:batchNormalizationGradientState:batchNormalizationSourceState:inputMomentumVectors:resultState:", o_bng);
    A(rm, "encodeToCommandBuffer:inputGradientVector:inputValuesVector:inputSumOfSquaresVector:resultValuesVector:", op_v4);
    A(rm, "encodeToCommandBuffer:inputGradientMatrix:inputValuesMatrix:inputSumOfSquaresMatrix:resultValuesMatrix:", op_m4);
    A(rm, "encodeToCommandBuffer:convolutionGradientState:convolutionSourceState:inputSumOfSquaresVectors:resultState:", o_conv);
    A(rm, "encodeToCommandBuffer:batchNormalizationState:inputSumOfSquaresVectors:resultState:", o_bn);
    A(rm, "encodeToCommandBuffer:batchNormalizationGradientState:batchNormalizationSourceState:inputSumOfSquaresVectors:resultState:", o_bng);
    A(ad, "encodeToCommandBuffer:inputGradientVector:inputValuesVector:inputMomentumVector:inputVelocityVector:resultValuesVector:", ad_v5);
    A(ad, "encodeToCommandBuffer:inputGradientMatrix:inputValuesMatrix:inputMomentumMatrix:inputVelocityMatrix:resultValuesMatrix:", ad_m5);
    A(ad, "encodeToCommandBuffer:inputGradientVector:inputValuesVector:inputMomentumVector:inputVelocityVector:maximumVelocityVector:resultValuesVector:", ad_v6);
    A(ad, "encodeToCommandBuffer:inputGradientMatrix:inputValuesMatrix:inputMomentumMatrix:inputVelocityMatrix:maximumVelocityMatrix:resultValuesMatrix:", ad_m6);
    A(ad, "encodeToCommandBuffer:convolutionGradientState:convolutionSourceState:inputMomentumVectors:inputVelocityVectors:resultState:", a_conv);
    A(ad, "encodeToCommandBuffer:convolutionGradientState:convolutionSourceState:inputMomentumVectors:inputVelocityVectors:maximumVelocityVectors:resultState:", a_conv_m);
    A(ad, "encodeToCommandBuffer:batchNormalizationState:inputMomentumVectors:inputVelocityVectors:resultState:", a_bn);
    A(ad, "encodeToCommandBuffer:batchNormalizationState:inputMomentumVectors:inputVelocityVectors:maximumVelocityVectors:resultState:", a_bn_m);
    A(ad, "encodeToCommandBuffer:batchNormalizationGradientState:batchNormalizationSourceState:inputMomentumVectors:inputVelocityVectors:resultState:", a_bng);
    A(ad, "encodeToCommandBuffer:batchNormalizationGradientState:batchNormalizationSourceState:inputMomentumVectors:inputVelocityVectors:maximumVelocityVectors:resultState:", a_bng_m);
}
