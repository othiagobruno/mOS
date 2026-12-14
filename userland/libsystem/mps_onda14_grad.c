/* mOS libSystem — MetalPerformanceShaders (onda 14): kernels de gradiente (na CPU, em float).
 *
 * Os MPSCNNGradientKernel recebem o gradiente que chega (primário), a imagem de entrada da ida (secundária) e o estado
 * de gradiente que a ida devolveu (o kernel de ida, as imagens e o offset usado). O gradiente sai no tamanho da entrada
 * da ida. A geometria das janelas é a mesma da ida: o pixel do gradiente que chega espalha nas posições da janela.
 * Convolução e transposta também gravam os gradientes de pesos e viés no estado (gradientForWeights/ForBiases);
 * batch, instância e grupo gravam os de gama e beta.
 */
#include "mps_onda14.h"

/* ================================================================ geometria da ida */
typedef struct { int kw, kh, sx, sy, dx, dy; i64 ox, oy; } gg_t;
static void gg_of(mjob_t *j, gg_t *g) {
    id k = j->k;
    g->kw = (int)BU(k, "kernelWidth"); g->kh = (int)BU(k, "kernelHeight");
    g->sx = (int)BU(k, "strideInPixelsX"); g->sy = (int)BU(k, "strideInPixelsY");
    g->dx = (int)BU(k, "dilationRateX"); g->dy = (int)BU(k, "dilationRateY");
    if (g->kw < 1) g->kw = 1;
    if (g->kh < 1) g->kh = 1;
    if (g->sx < 1) g->sx = 1;
    if (g->sy < 1) g->sy = 1;
    if (g->dx < 1) g->dx = 1;
    if (g->dy < 1) g->dy = 1;
    if (j->state && bg_has(j->state, mk("_fwdoff"))) {
        mps_off_t o;
        bg_get_b(j->state, mk("_fwdoff"), &o, sizeof o);
        g->ox = o.x; g->oy = o.y;
    } else {
        pad_offset(k, j->in[1].w, j->in[0].w, g->kw, g->dx, g->sx, 0, &g->ox);
        pad_offset(k, j->in[1].h, j->in[0].h, g->kh, g->dy, g->sy, 1, &g->oy);
        g->ox += (i64)BU(k, "kernelOffsetX");
        g->oy += (i64)BU(k, "kernelOffsetY");
    }
}
static inline i64 gx(const gg_t *g, i64 x, int kx) { return g->ox + x * g->sx + (i64)(kx - g->kw / 2) * g->dx; }
static inline i64 gy(const gg_t *g, i64 y, int ky) { return g->oy + y * g->sy + (i64)(ky - g->kh / 2) * g->dy; }
static inline int inside(const tens_t *t, i64 y, i64 x) { return x >= 0 && y >= 0 && x < t->w && y < t->h; }
/* o kernel de ida guardado no estado */
static id fwd_of(mjob_t *j) { return j->state ? BO(j->state, "_fwd") : 0; }
/* tamanho do gradiente que sai: o da imagem de entrada da ida */
static void src_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    (void)k; (void)st;
    const tens_t *s = nin > 1 && in[1].w ? &in[1] : &in[0];
    *w = s->w; *h = s->h; *c = s->c;
}
/* buffer de floats num estado (criado no device da imagem, zerado) */
static float *st_buf(id st, const char *key, u64 n, id dev) {
    if (!st) return 0;
    id b = BO(st, key);
    u64 have = 0;
    float *p = b ? buf_f(b, 0, &have) : 0;
    if (!b || have < n) {
        b = mps_buf(dev, 0, n);
        SO(st, key, b);
        objc_release(b);
        p = buf_f(b, 0, 0);
    }
    return p;
}

/* ================================================================ neurônio */
static id hk_ngrad(id s, SEL sel) {
    if (!strcmp(sel, "initWithDevice:neuronDescriptor:")) {
        id d = BO(s, "neuronDescriptor");
        if (!d) return 0;
        SU(s, "neuronType", BU(d, "neuronType")); SF(s, "a", BF(d, "a")); SF(s, "b", BF(d, "b")); SF(s, "c", BF(d, "c"));
        if (BO(d, "data")) { SO(s, "data", BO(d, "data")); SO(s, "_ndata", BO(d, "data")); }
    }
    return s;
}
static void ngrad_run(mjob_t *j) {
    id k = j->k;
    tens_t *dy = &j->in[0], *x = &j->in[1], *o = &j->out;
    int t = (int)BU(k, "neuronType");
    float a = BF(k, "a"), b = BF(k, "b"), c = BF(k, "c");
    u64 nd;
    const float *d = fl_get(k, "_ndata", &nd);
    for (int n = 0; n < o->n; n++)
        for (int yy = 0; yy < o->h; yy++)
            for (int xx = 0; xx < o->w; xx++)
                for (int ch = 0; ch < o->c; ch++)
                    o->p[TI(o, n, yy, xx, ch)] = tens_px(dy, n, yy, xx, ch, 0) * neuron_df(t, a, b, c, d, nd, ch, tens_px(x, n, yy, xx, ch, 0));
}

/* ================================================================ convolução (dados, pesos e viés) */
static id hk_cgrad(id s, SEL sel) {
    if (!strcmp(sel, "initWithDevice:weights:")) {
        id ds = BO(s, "weights");
        if (!mps_conv_load(s, ds, mps_isa(s, "MPSCNNConvolutionTransposeGradient"))) return 0;
        SO(s, "dataSource", ds);
        int tr = mps_isa(s, "MPSCNNConvolutionTransposeGradient");
        SU(s, "sourceGradientFeatureChannels", BU(s, tr ? "inputFeatureChannels" : "outputFeatureChannels"));
        SU(s, "sourceImageFeatureChannels", BU(s, tr ? "outputFeatureChannels" : "inputFeatureChannels"));
        SU(s, "primaryKernelWidth", BU(s, "kernelWidth")); SU(s, "primaryKernelHeight", BU(s, "kernelHeight"));
        SU(s, "primaryStrideInPixelsX", BU(s, "strideInPixelsX")); SU(s, "primaryStrideInPixelsY", BU(s, "strideInPixelsY"));
        SU(s, "primaryDilationRateX", BU(s, "dilationRateX")); SU(s, "primaryDilationRateY", BU(s, "dilationRateY"));
    }
    return s;
}
static void cgrad_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    src_shape(k, in, nin, st, w, h, c);
    *c = (int)BU(k, "sourceImageFeatureChannels");
}
static int is_fcg(id k) { return mps_isa(k, "MPSCNNFullyConnectedGradient"); }
static void cgrad_run(mjob_t *j) {
    id k = j->k;
    tens_t *dy = &j->in[0], *x = &j->in[1], *o = &j->out;
    gg_t g;
    gg_of(j, &g);
    if (is_fcg(k)) { g.ox = g.kw / 2; g.oy = g.kh / 2; }
    int ic = (int)BU(k, "inputFeatureChannels"), oc = (int)BU(k, "outputFeatureChannels"), grp = (int)BU(k, "groups");
    if (grp < 1) grp = 1;
    int icg = ic / grp, ocg = oc / grp;
    u64 nw;
    const float *w = fl_get(k, "_w", &nw);
    id fwd = fwd_of(j);
    if (!w && fwd) w = fl_get(fwd, "_w", &nw);
    if (!w) return;
    u64 opt = BU(k, "gradientOption");
    id dev = img_dev(j->dst);
    float *dW = (opt & 2) ? st_buf(j->state, "gradientForWeights", nw, dev) : 0;
    float *dB = (opt & 2) ? st_buf(j->state, "gradientForBiases", (u64)oc, dev) : 0;
    if (dW) memset(dW, 0, nw * 4);
    if (dB) memset(dB, 0, (u64)oc * 4);
    for (int b = 0; b < dy->n; b++)
        for (int y = 0; y < dy->h; y++)
            for (int xx = 0; xx < dy->w; xx++)
                for (int oo = 0; oo < oc && oo < dy->c; oo++) {
                    float gv = dy->p[TI(dy, b, y, xx, oo)];
                    if (gv == 0) continue;
                    if (dB) dB[oo] += gv;
                    int gi = oo / ocg;
                    for (int ky = 0; ky < g.kh; ky++) {
                        i64 sy = gy(&g, y, ky);
                        for (int kx = 0; kx < g.kw; kx++) {
                            i64 sx = gx(&g, xx, kx);
                            if (!inside(x, sy, sx)) continue;
                            u64 wb = (((u64)oo * g.kh + ky) * g.kw + kx) * icg;
                            for (int ci = 0; ci < icg; ci++) {
                                int ch = gi * icg + ci;
                                if ((opt & 1) && ch < o->c) o->p[TI(o, b, sy, sx, ch)] += gv * w[wb + ci];
                                if (dW && ch < x->c) dW[wb + ci] += gv * x->p[TI(x, b, sy, sx, ch)];
                            }
                        }
                    }
                }
}
/* transposta: o gradiente dos dados é a convolução direta do gradiente com os mesmos pesos */
static void ctgrad_run(mjob_t *j) {
    id k = j->k;
    tens_t *dy = &j->in[0], *x = &j->in[1], *o = &j->out;
    int kw = (int)BU(k, "kernelWidth"), kh = (int)BU(k, "kernelHeight");
    int sx = (int)BU(k, "strideInPixelsX"), sy = (int)BU(k, "strideInPixelsY"), dx = (int)BU(k, "dilationRateX"), dyy = (int)BU(k, "dilationRateY");
    if (sx < 1) sx = 1;
    if (sy < 1) sy = 1;
    if (dx < 1) dx = 1;
    if (dyy < 1) dyy = 1;
    int ic = (int)BU(k, "inputFeatureChannels"), oc = (int)BU(k, "outputFeatureChannels"), grp = (int)BU(k, "groups");
    if (grp < 1) grp = 1;
    int icg = ic / grp, ocg = oc / grp;
    u64 nw;
    const float *w = fl_get(k, "_w", &nw);
    id fwd = fwd_of(j);
    if (!w && fwd) w = fl_get(fwd, "_w", &nw);
    if (!w) return;
    i64 px = (i64)((kw - 1) * dx + 1 - sx) / 2, py = (i64)((kh - 1) * dyy + 1 - sy) / 2;
    if ((pad_method(k) & 0x30) != 0x10) { px = 0; py = 0; }
    u64 opt = BU(k, "gradientOption");
    id dev = img_dev(j->dst);
    float *dW = (opt & 2) ? st_buf(j->state, "gradientForWeights", nw, dev) : 0;
    float *dB = (opt & 2) ? st_buf(j->state, "gradientForBiases", (u64)oc, dev) : 0;
    if (dW) memset(dW, 0, nw * 4);
    if (dB) memset(dB, 0, (u64)oc * 4);
    if (dB) for (u64 i = 0; i < (u64)dy->n * dy->h * dy->w; i++) for (int oo = 0; oo < oc && oo < dy->c; oo++) dB[oo] += dy->p[i * dy->c + oo];
    for (int b = 0; b < x->n; b++)
        for (int y = 0; y < x->h; y++)
            for (int xx = 0; xx < x->w; xx++)
                for (int ci = 0; ci < ic && ci < x->c; ci++) {
                    int gi = ci / icg;
                    double acc = 0;
                    float xv = x->p[TI(x, b, y, xx, ci)];
                    for (int ky = 0; ky < kh; ky++) {
                        int oy = y * sy + ky * dyy - (int)py;
                        if (oy < 0 || oy >= dy->h) continue;
                        for (int kx = 0; kx < kw; kx++) {
                            int ox = xx * sx + kx * dx - (int)px;
                            if (ox < 0 || ox >= dy->w) continue;
                            for (int oo = gi * ocg; oo < (gi + 1) * ocg && oo < dy->c; oo++) {
                                u64 wi = (((u64)oo * kh + ky) * kw + kx) * icg + (ci - gi * icg);
                                float gv = dy->p[TI(dy, b, oy, ox, oo)];
                                acc += gv * w[wi];
                                if (dW) dW[wi] += gv * xv;
                            }
                        }
                    }
                    if ((opt & 1) && ci < o->c) o->p[TI(o, b, y, xx, ci)] = (float)acc;
                }
}
static void cgrad_reload(id k, SEL c) { (void)c; mps_conv_load(k, BO(k, "dataSource"), mps_isa(k, "MPSCNNConvolutionTransposeGradient")); }
typedef struct { id k, st; } wbj_t;
static void cg_wb(void *a) {
    wbj_t *x = a;
    u64 nw, nb, have;
    fl_get(x->k, "_w", &nw);
    fl_get(x->k, "_b", &nb);
    float *w = buf_f(BO(x->st, "weights"), BU(x->st, "weightsOffset"), &have);
    if (w && have >= nw) fl_set(x->k, "_w", w, nw);
    float *b = buf_f(BO(x->st, "biases"), BU(x->st, "biasesOffset"), &have);
    u64 oc = BU(x->k, "outputFeatureChannels");
    if (b && have >= oc) fl_set(x->k, "_b", b, oc);
    objc_release(x->k); objc_release(x->st); free(x);
}
static void cgrad_reload_st(id k, SEL c, id cb, id st) {
    (void)c;
    if (!st) return;
    wbj_t *x = calloc(1, sizeof *x);
    x->k = objc_retain(k); x->st = objc_retain(st);
    mps_sched(cb, cg_wb, x);
}
/* estado de gradiente de convolução: buffers criados sob demanda no tamanho dos pesos da ida */
static id cgs_gw(id s, SEL c) {
    (void)c;
    id k = BO(s, "convolution");
    if (!k) k = BO(s, "convolutionTranspose");
    u64 n = 0;
    if (k) fl_get(k, "_w", &n);
    if (!BO(s, "gradientForWeights")) st_buf(s, "gradientForWeights", n ? n : 1, k ? MSG0(id, k, "device") : 0);
    return BO(s, "gradientForWeights");
}
static id cgs_gb(id s, SEL c) {
    (void)c;
    id k = BO(s, "convolution");
    if (!k) k = BO(s, "convolutionTranspose");
    u64 n = k ? BU(k, "outputFeatureChannels") : 1;
    if (!BO(s, "gradientForBiases")) st_buf(s, "gradientForBiases", n ? n : 1, k ? MSG0(id, k, "device") : 0);
    return BO(s, "gradientForBiases");
}

/* ================================================================ pooling */
static id hk_pgrad(id s, SEL sel) {
    (void)sel;
    SU(s, "primaryKernelWidth", BU(s, "kernelWidth")); SU(s, "primaryKernelHeight", BU(s, "kernelHeight"));
    SU(s, "primaryStrideInPixelsX", BU(s, "strideInPixelsX")); SU(s, "primaryStrideInPixelsY", BU(s, "strideInPixelsY"));
    SU(s, "primaryDilationRateX", BU(s, "dilationRateX")); SU(s, "primaryDilationRateY", BU(s, "dilationRateY"));
    return s;
}
static void pgrad_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    src_shape(k, in, nin, st, w, h, c);
    mtl_size_t ss;
    bg_get_b(k, mk("sourceSize"), &ss, sizeof ss);
    if (ss.w && ss.h) { *w = (int)ss.w; *h = (int)ss.h; }
}
static void pgrad_run(mjob_t *j) {
    id k = j->k;
    tens_t *dy = &j->in[0], *x = &j->in[1], *o = &j->out;
    gg_t g;
    gg_of(j, &g);
    int mode = mps_isa(k, "MPSCNNPoolingAverageGradient") ? 1 : mps_isa(k, "MPSCNNPoolingL2NormGradient") ? 2 : 0;
    int zpx = (int)BU(k, "zeroPadSizeX"), zpy = (int)BU(k, "zeroPadSizeY");
    for (int b = 0; b < dy->n; b++)
        for (int y = 0; y < dy->h; y++)
            for (int xx = 0; xx < dy->w; xx++)
                for (int c = 0; c < dy->c && c < o->c; c++) {
                    float gv = dy->p[TI(dy, b, y, xx, c)];
                    i64 by = -1, bx = -1;
                    float best = -3.4e38f;
                    int cnt = 0;
                    double l2 = 0;
                    for (int ky = 0; ky < g.kh; ky++)
                        for (int kx = 0; kx < g.kw; kx++) {
                            i64 sy = gy(&g, y, ky), sx = gx(&g, xx, kx);
                            if (!inside(o, sy, sx)) { if (mode == 1 && sx >= -zpx && sy >= -zpy && sx < o->w + zpx && sy < o->h + zpy) cnt++; continue; }
                            cnt++;
                            float v = x->p && inside(x, sy, sx) ? x->p[TI(x, b, sy, sx, c)] : 0;
                            if (v > best) { best = v; by = sy; bx = sx; }
                            l2 += (double)v * v;
                        }
                    if (mode == 0) { if (by >= 0) o->p[TI(o, b, by, bx, c)] += gv; continue; }
                    float nrm = sqrtf((float)l2);
                    for (int ky = 0; ky < g.kh; ky++)
                        for (int kx = 0; kx < g.kw; kx++) {
                            i64 sy = gy(&g, y, ky), sx = gx(&g, xx, kx);
                            if (!inside(o, sy, sx)) continue;
                            if (mode == 1) o->p[TI(o, b, sy, sx, c)] += cnt ? gv / cnt : 0;
                            else { float v = inside(x, sy, sx) ? x->p[TI(x, b, sy, sx, c)] : 0; o->p[TI(o, b, sy, sx, c)] += nrm > 0 ? gv * v / nrm : 0; }
                        }
                }
}

/* ================================================================ softmax, upsampling, dropout */
static void smg_run(mjob_t *j) {
    tens_t *dy = &j->in[0], *s = &j->in[1], *o = &j->out;
    int lg = mps_isa(j->k, "MPSCNNLogSoftMaxGradient");
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++) {
                double dot = 0, sum = 0;
                for (int c = 0; c < s->c; c++) { float g = tens_px(dy, b, y, x, c, 0); dot += g * tens_px(s, b, y, x, c, 0); sum += g; }
                for (int c = 0; c < o->c; c++) {
                    float g = tens_px(dy, b, y, x, c, 0), v = tens_px(s, b, y, x, c, 0);
                    o->p[TI(o, b, y, x, c)] = lg ? g - expf(v) * (float)sum : v * (g - (float)dot);
                }
            }
}
static id hk_upg(id s, SEL sel) {
    (void)sel;
    u64 sx = BU(s, "integerScaleFactorX"), sy = BU(s, "integerScaleFactorY");
    if (bg_has(s, mk("integerScaleFactorX"))) { if (!sx || !sy) return 0; SD(s, "scaleFactorX", (double)sx); SD(s, "scaleFactorY", (double)sy); }
    return s;
}
static void upg_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    if (nin > 1 && in[1].w) { src_shape(k, in, nin, st, w, h, c); return; }
    double fx = BD(k, "scaleFactorX"), fy = BD(k, "scaleFactorY");
    *w = (int)(in[0].w / (fx > 0 ? fx : 1)); *h = (int)(in[0].h / (fy > 0 ? fy : 1)); *c = in[0].c;
}
static float rsc(int x, int in, int out, int al) {
    if (al) return out > 1 ? (float)x * (in - 1) / (out - 1) : 0;
    float f = ((float)x + 0.5f) * in / out - 0.5f;
    return f < 0 ? 0 : f;
}
static void upg_run(mjob_t *j) {
    tens_t *dy = &j->in[0], *o = &j->out;
    int bil = mps_isa(j->k, "MPSCNNUpsamplingBilinearGradient");
    int al = (int)(BU(j->k, "alignCorners") & 0xff);
    for (int b = 0; b < dy->n && b < o->n; b++)
        for (int y = 0; y < dy->h; y++)
            for (int x = 0; x < dy->w; x++)
                for (int c = 0; c < dy->c && c < o->c; c++) {
                    float g = dy->p[TI(dy, b, y, x, c)];
                    if (!bil) {
                        int sy = (int)((i64)y * o->h / dy->h), sx = (int)((i64)x * o->w / dy->w);
                        if (sy < o->h && sx < o->w) o->p[TI(o, b, sy, sx, c)] += g;
                        continue;
                    }
                    float fy = rsc(y, o->h, dy->h, al), fx = rsc(x, o->w, dy->w, al);
                    int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
                    float ax = fx - x0, ay = fy - y0;
                    int x1 = x0 + 1 < o->w ? x0 + 1 : o->w - 1, y1 = y0 + 1 < o->h ? y0 + 1 : o->h - 1;
                    if (x0 >= o->w) x0 = o->w - 1;
                    if (y0 >= o->h) y0 = o->h - 1;
                    o->p[TI(o, b, y0, x0, c)] += g * (1 - ax) * (1 - ay);
                    o->p[TI(o, b, y0, x1, c)] += g * ax * (1 - ay);
                    o->p[TI(o, b, y1, x0, c)] += g * (1 - ax) * ay;
                    o->p[TI(o, b, y1, x1, c)] += g * ax * ay;
                }
}
static id hk_dropg(id s, SEL sel) {
    (void)sel;
    if (!bg_has(s, mk("maskStrideInPixels"))) { mtl_size_t m = {1, 1, 1}; bg_set_b(s, mk("maskStrideInPixels"), &m, sizeof m); }
    return s;
}
static void dropg_run(mjob_t *j) {
    tens_t *dy = &j->in[0], *o = &j->out;
    id mk_ = fwd_of(j);
    if (!mk_) mk_ = j->k;
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c; c++) o->p[TI(o, b, y, x, c)] = tens_px(dy, b, y, x, c, 0) * mps_drop_mask(mk_, b, y, x, c);
}

/* ================================================================ aritmética */
static id hk_arg(id s, SEL sel) { (void)sel; return s; }
static int arg_sec(id k) { return (int)(BU(k, "isSecondarySourceFilter") & 0xff); }
static void arg_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    (void)nin;
    id other = st ? BO(st, arg_sec(k) ? "_s1" : "_s0") : 0;
    if (other) { *w = (int)img_w(other); *h = (int)img_h(other); *c = (int)img_c(other); return; }
    *w = in[0].w; *h = in[0].h; *c = in[0].c;
}
static void arg_run(mjob_t *j) {
    id k = j->k;
    tens_t *dy = &j->in[0], *o = &j->out;
    int sec = arg_sec(k);
    float ps = BF(k, "primaryScale"), ss = BF(k, "secondaryScale"), bias = BF(k, "bias");
    float mn = BF(k, "minimumValue"), mx = BF(k, "maximumValue");
    int op = mps_isa(k, "MPSCNNSubtractGradient") ? 1 : mps_isa(k, "MPSCNNMultiplyGradient") ? 2 : 0;
    tens_t a = {0}, b = {0};
    if (j->state) {
        id ia = BO(j->state, "_s0"), ib = BO(j->state, "_s1");
        if (ia) img_load(ia, 0, ~(u64)0, &a);
        if (ib) img_load(ib, 0, ~(u64)0, &b);
    }
    for (int n = 0; n < dy->n; n++)
        for (int y = 0; y < dy->h; y++)
            for (int x = 0; x < dy->w; x++)
                for (int c = 0; c < dy->c; c++) {
                    float g = dy->p[TI(dy, n, y, x, c)];
                    float va = a.p ? ps * tens_px(&a, a.n == 1 ? 0 : n, a.h == 1 ? 0 : y, a.w == 1 ? 0 : x, a.c == 1 ? 0 : c, 1) : 0;
                    float vb = b.p ? ss * tens_px(&b, b.n == 1 ? 0 : n, b.h == 1 ? 0 : y, b.w == 1 ? 0 : x, b.c == 1 ? 0 : c, 1) : 0;
                    float r = (op == 0 ? va + vb : op == 1 ? va - vb : va * vb) + bias;
                    if ((a.p || b.p) && (r < mn || r > mx)) g = 0;   /* o clamp da ida corta o gradiente */
                    float d;
                    if (!sec) d = op == 2 ? g * ps * (b.p ? vb : 0) : g * ps;
                    else d = op == 2 ? g * ss * (a.p ? va : 0) : op == 1 ? -g * ss : g * ss;
                    /* broadcast: soma nas dimensões de tamanho 1 */
                    int oy = o->h == 1 ? 0 : y, ox = o->w == 1 ? 0 : x, oc = o->c == 1 ? 0 : c, on = o->n == 1 ? 0 : n;
                    if (oy < o->h && ox < o->w && oc < o->c) o->p[TI(o, on, oy, ox, oc)] += d;
                }
    tens_free(&a);
    tens_free(&b);
}

/* ================================================================ normalizações */
/* batch: o kernel de estatística acumula os gradientes de gama e beta no estado; o de gradiente usa os dois */
typedef struct { id k, st, grads, srcs; } bsg_t;
static void bn_stats_of(id st, u64 C, const float **m, const float **v, const float **g, float *eps, u64 *cnt) {
    id bnk = BO(st, "batchNormalization");
    *eps = bnk ? BF(bnk, "epsilon") : 0.001f;
    *m = BU(st, "_hasstats") ? buf_f(BO(st, "_mean"), 0, 0) : (bnk ? fl_get(bnk, "_mean", 0) : 0);
    *v = BU(st, "_hasstats") ? buf_f(BO(st, "_variance"), 0, 0) : (bnk ? fl_get(bnk, "_var", 0) : 0);
    *g = BO(st, "_gamma") ? buf_f(BO(st, "_gamma"), 0, 0) : (bnk ? fl_get(bnk, "_gamma", 0) : 0);
    *cnt = BU(st, "_count");
    (void)C;
}
static void bsg_run(void *a) {
    bsg_t *x = a;
    u64 nimg = arr_n(x->srcs);
    u64 C = nimg ? img_c(arr_at(x->srcs, 0)) : 0;
    const float *m, *v, *g;
    float eps;
    u64 cnt;
    bn_stats_of(x->st, C, &m, &v, &g, &eps, &cnt);
    id dev = img_dev(arr_at(x->srcs, 0));
    float *gg = st_buf(x->st, "_ggamma", C, dev), *gb = st_buf(x->st, "_gbeta", C, dev);
    if (gg) memset(gg, 0, C * 4);
    if (gb) memset(gb, 0, C * 4);
    u64 total = 0;
    for (u64 i = 0; i < nimg && m && v && gg; i++) {
        tens_t dy, xs;
        if (!img_load(arr_at(x->grads, i), 0, ~(u64)0, &dy)) continue;
        if (!img_load(arr_at(x->srcs, i), 0, ~(u64)0, &xs)) { tens_free(&dy); continue; }
        for (u64 p = 0; p < (u64)xs.n * xs.h * xs.w; p++)
            for (u64 c = 0; c < C && c < (u64)xs.c && c < (u64)dy.c; c++) {
                float d = dy.p[p * dy.c + c], xh = (xs.p[p * xs.c + c] - m[c]) / sqrtf(v[c] + eps);
                gg[c] += d * xh;
                gb[c] += d;
            }
        total += (u64)xs.n * xs.h * xs.w;
        tens_free(&dy); tens_free(&xs);
    }
    if (!cnt) SU(x->st, "_count", total);
    objc_release(x->k); objc_release(x->st); objc_release(x->grads); objc_release(x->srcs); free(x);
}
static void bsg_encb(id k, SEL c, id cb, id grads, id srcs, id st) {
    (void)c;
    if (!grads || !srcs || !st) return;
    bsg_t *x = calloc(1, sizeof *x);
    x->k = objc_retain(k); x->st = objc_retain(st); x->grads = objc_retain(grads); x->srcs = objc_retain(srcs);
    mps_sched(cb, bsg_run, x);
}
static void bng_run(mjob_t *j) {
    tens_t *dy = &j->in[0], *x = &j->in[1], *o = &j->out;
    id st = j->state;
    if (!st) return;
    const float *m, *v, *g;
    float eps;
    u64 cnt;
    bn_stats_of(st, (u64)x->c, &m, &v, &g, &eps, &cnt);
    const float *gg = BO(st, "_ggamma") ? buf_f(BO(st, "_ggamma"), 0, 0) : 0, *gb = BO(st, "_gbeta") ? buf_f(BO(st, "_gbeta"), 0, 0) : 0;
    if (!m || !v) return;
    u64 M = cnt ? cnt : (u64)x->n * x->h * x->w;
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int xx = 0; xx < o->w; xx++)
                for (int c = 0; c < o->c; c++) {
                    float is = 1.0f / sqrtf(v[c] + eps), xh = (tens_px(x, b, y, xx, c, 0) - m[c]) * is;
                    float d = tens_px(dy, b, y, xx, c, 0);
                    float r = (g ? g[c] : 1) * is * (d - (gb ? gb[c] : 0) / M - xh * (gg ? gg[c] : 0) / M);
                    o->p[TI(o, b, y, xx, c)] = r;
                }
}
static void bng_enc(id k, SEL c, id cb, id g, id s, id st, id dst) { (void)c; mps_encode_grad(k, cb, g, s, st, dst); }
static id bng_enc_ret(id k, SEL c, id cb, id g, id s, id st) {
    (void)c;
    id src[2] = {g, s};
    id d = mps_dst_for(k, cb, src, 2, st);
    if (!d) return 0;
    mps_encode_grad(k, cb, g, s, st, d);
    return objc_autorelease(d);
}
static void bng_encb(id k, SEL c, id cb, id gs, id ss, id st, id ds) { for (u64 i = 0; i < arr_n(gs) && i < arr_n(ds); i++) bng_enc(k, c, cb, arr_at(gs, i), arr_at(ss, i), st, arr_at(ds, i)); }
static id bng_encb_ret(id k, SEL c, id cb, id gs, id ss, id st) {
    id a = mps_arr();
    for (u64 i = 0; i < arr_n(gs); i++) { id d = bng_enc_ret(k, c, cb, arr_at(gs, i), arr_at(ss, i), st); if (d) MSG(void, a, "addObject:", d); }
    return objc_autorelease(a);
}
/* instância e grupo: refaz a média e a variância da entrada da ida */
static void igg_run(mjob_t *j) {
    tens_t *dy = &j->in[0], *x = &j->in[1], *o = &j->out;
    id st = j->state;
    id fk = st ? (BO(st, "instanceNormalization") ? BO(st, "instanceNormalization") : BO(st, "groupNormalization")) : 0;
    if (!fk) fk = fwd_of(j);
    if (!fk) return;
    int grp = mps_isa(fk, "MPSCNNGroupNormalization");
    int G = grp ? (int)BU(fk, "_groups") : x->c;
    if (G < 1) G = 1;
    int cpg = (x->c + G - 1) / G;
    const float *gam = fl_get(fk, "_gamma", 0);
    float eps = BF(fk, "epsilon");
    id dev = img_dev(j->dst);
    float *dg = st_buf(st, "gradientForGamma", (u64)x->c, dev), *db = st_buf(st, "gradientForBeta", (u64)x->c, dev);
    if (dg) memset(dg, 0, (u64)x->c * 4);
    if (db) memset(db, 0, (u64)x->c * 4);
    for (int b = 0; b < x->n; b++)
        for (int gi = 0; gi < G; gi++) {
            int c0 = gi * cpg, c1 = c0 + cpg < x->c ? c0 + cpg : x->c;
            double s = 0, s2 = 0;
            u64 M = 0;
            for (int y = 0; y < x->h; y++) for (int xx = 0; xx < x->w; xx++) for (int c = c0; c < c1; c++) { float v = x->p[TI(x, b, y, xx, c)]; s += v; s2 += (double)v * v; M++; }
            if (!M) continue;
            float mu = (float)(s / M), var = (float)(s2 / M - (s / M) * (s / M));
            float is = 1.0f / sqrtf((var < 0 ? 0 : var) + eps);
            double sd = 0, sdx = 0;
            for (int y = 0; y < x->h; y++)
                for (int xx = 0; xx < x->w; xx++)
                    for (int c = c0; c < c1; c++) {
                        float xh = (x->p[TI(x, b, y, xx, c)] - mu) * is, d = tens_px(dy, b, y, xx, c, 0) * (gam ? gam[c] : 1);
                        sd += d; sdx += d * xh;
                        if (dg) dg[c] += tens_px(dy, b, y, xx, c, 0) * xh;
                        if (db) db[c] += tens_px(dy, b, y, xx, c, 0);
                    }
            for (int y = 0; y < x->h; y++)
                for (int xx = 0; xx < x->w; xx++)
                    for (int c = c0; c < c1 && c < o->c; c++) {
                        float xh = (x->p[TI(x, b, y, xx, c)] - mu) * is, d = tens_px(dy, b, y, xx, c, 0) * (gam ? gam[c] : 1);
                        o->p[TI(o, b, y, xx, c)] = is * (d - (float)(sd / M) - xh * (float)(sdx / M));
                    }
        }
}
/* estados de instância e grupo: gama e beta do kernel de ida */
static id igs_buf(id s, const char *pub, const char *key) {
    if (BO(s, pub)) return BO(s, pub);
    id fk = BO(s, "instanceNormalization") ? BO(s, "instanceNormalization") : BO(s, "groupNormalization");
    if (!fk) return 0;
    u64 n;
    const float *p = fl_get(fk, key, &n);
    id b = mps_buf(MSG0(id, fk, "device"), p, n);
    SO(s, pub, b);
    objc_release(b);
    return b;
}
static id igs_gamma(id s, SEL c) { (void)c; return igs_buf(s, "_pgamma", "_gamma"); }
static id igs_beta(id s, SEL c) { (void)c; return igs_buf(s, "_pbeta", "_beta"); }
static id igs_gg(id s, SEL c) {
    (void)c;
    id fk = BO(s, "instanceNormalization") ? BO(s, "instanceNormalization") : BO(s, "groupNormalization");
    if (!BO(s, "gradientForGamma")) st_buf(s, "gradientForGamma", fk ? BU(fk, "numberOfFeatureChannels") : 1, fk ? MSG0(id, fk, "device") : 0);
    return BO(s, "gradientForGamma");
}
static id igs_gb(id s, SEL c) {
    (void)c;
    id fk = BO(s, "instanceNormalization") ? BO(s, "instanceNormalization") : BO(s, "groupNormalization");
    if (!BO(s, "gradientForBeta")) st_buf(s, "gradientForBeta", fk ? BU(fk, "numberOfFeatureChannels") : 1, fk ? MSG0(id, fk, "device") : 0);
    return BO(s, "gradientForBeta");
}
/* espacial, entre canais e contraste local: derivada analítica da ida */
static void nrmg_run(mjob_t *j) {
    id k = j->k;
    tens_t *dy = &j->in[0], *x = &j->in[1], *o = &j->out;
    float al = BF(k, "alpha"), be = BF(k, "beta"), de = BF(k, "delta");
    int cc = mps_isa(k, "MPSCNNCrossChannelNormalizationGradient"), lcn = mps_isa(k, "MPSCNNLocalContrastNormalizationGradient");
    int kw = (int)BU(k, "kernelWidth"), kh = (int)BU(k, "kernelHeight"), ks = (int)BU(k, "kernelSize");
    if (kw < 1) kw = 1;
    if (kh < 1) kh = 1;
    if (ks < 1) ks = 5;
    float p0 = BF(k, "p0"), ps = BF(k, "ps");
    for (int b = 0; b < x->n; b++)
        for (int y = 0; y < x->h; y++)
            for (int xx = 0; xx < x->w; xx++)
                for (int c = 0; c < x->c; c++) {
                    /* janela centrada em (y, xx, c) na ida; o pixel j=(y,xx,c) espalha nos vizinhos i */
                    float g = tens_px(dy, b, y, xx, c, 0), xv = x->p[TI(x, b, y, xx, c)];
                    if (cc) {
                        double s2 = 0;
                        for (int q = c - ks / 2; q <= c + (ks - 1) / 2; q++) if (q >= 0 && q < x->c) { float u = x->p[TI(x, b, y, xx, q)]; s2 += (double)u * u; }
                        float D = de + al / ks * (float)s2, Db = powf(D, -be);
                        o->p[TI(o, b, y, xx, c)] += g * Db;
                        float coef = g * xv * (-be) * powf(D, -be - 1) * (al / ks) * 2;
                        for (int q = c - ks / 2; q <= c + (ks - 1) / 2; q++) if (q >= 0 && q < x->c) o->p[TI(o, b, y, xx, q)] += coef * x->p[TI(x, b, y, xx, q)];
                        continue;
                    }
                    double s = 0, s2 = 0;
                    int n = 0;
                    for (int ky = 0; ky < kh; ky++)
                        for (int kx = 0; kx < kw; kx++) {
                            int sy = y + ky - kh / 2, sx = xx + kx - kw / 2;
                            float u = tens_px(x, b, sy, sx, c, 0);
                            s += u; s2 += (double)u * u; n++;
                        }
                    if (!n) n = 1;
                    if (!lcn) {
                        float D = de + al / n * (float)s2, Db = powf(D, -be);
                        o->p[TI(o, b, y, xx, c)] += g * Db;
                        float coef = g * xv * (-be) * powf(D, -be - 1) * (al / n) * 2;
                        for (int ky = 0; ky < kh; ky++)
                            for (int kx = 0; kx < kw; kx++) {
                                int sy = y + ky - kh / 2, sx = xx + kx - kw / 2;
                                if (inside(x, sy, sx)) o->p[TI(o, b, sy, sx, c)] += coef * x->p[TI(x, b, sy, sx, c)];
                            }
                        continue;
                    }
                    float mu = (float)(s / n), var = (float)(s2 / n) - mu * mu;
                    if (var < 0) var = 0;
                    float D = de + al * var, Db = powf(D, -be), num = xv - p0 * mu;
                    o->p[TI(o, b, y, xx, c)] += g * ps * Db;
                    for (int ky = 0; ky < kh; ky++)
                        for (int kx = 0; kx < kw; kx++) {
                            int sy = y + ky - kh / 2, sx = xx + kx - kw / 2;
                            if (!inside(x, sy, sx)) continue;
                            float xi = x->p[TI(x, b, sy, sx, c)];
                            float dvar = 2 * (xi - mu) / n;
                            float d = ps * (-p0 / n * Db + num * (-be) * powf(D, -be - 1) * al * dvar);
                            o->p[TI(o, b, sy, sx, c)] += g * d;
                        }
                }
}

/* ================================================================ pad, reshape, matriz de Gram */
static void padg_run(mjob_t *j) {
    tens_t *dy = &j->in[0], *o = &j->out;
    id fk = fwd_of(j);
    mtl_size_t bf = {0, 0, 0};
    if (fk) bg_get_b(fk, mk("paddingSizeBefore"), &bf, sizeof bf);
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c; c++)
                    o->p[TI(o, b, y, x, c)] = tens_px(dy, b, y + (int)bf.h, x + (int)bf.w, c + (int)bf.d, 0);
}
static void rshg_run(mjob_t *j) {
    tens_t *dy = &j->in[0], *o = &j->out;
    u64 pi = (u64)dy->h * dy->w * dy->c, po = (u64)o->h * o->w * o->c;
    for (int b = 0; b < o->n && b < dy->n; b++)
        for (u64 i = 0; i < po && i < pi; i++) o->p[b * po + i] = dy->p[b * pi + i];
}
static void gramg_run(mjob_t *j) {
    tens_t *dg = &j->in[0], *x = &j->in[1], *o = &j->out;
    float al = BF(j->k, "alpha");
    int C = x->c;
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int xx = 0; xx < o->w; xx++)
                for (int p = 0; p < C && p < o->c; p++) {
                    double s = 0;
                    for (int q = 0; q < C; q++) s += (double)(tens_px(dg, b, 0, 0, p * C + q, 0) + tens_px(dg, b, 0, 0, q * C + p, 0)) * x->p[TI(x, b, y, xx, q)];
                    o->p[TI(o, b, y, xx, p)] = al * (float)s;
                }
}

/* ================================================================ registro */
#define OPG(nome, sh, rn) static const mps_op_t nome = {OPK_GRAD, sh, rn, 0};
OPG(OG_NEURON, src_shape, ngrad_run)
OPG(OG_CONV, cgrad_shape, cgrad_run)
OPG(OG_CONVT, cgrad_shape, ctgrad_run)
OPG(OG_POOL, pgrad_shape, pgrad_run)
OPG(OG_SM, src_shape, smg_run)
OPG(OG_UP, upg_shape, upg_run)
OPG(OG_DROP, src_shape, dropg_run)
OPG(OG_AR, arg_shape, arg_run)
OPG(OG_BN, src_shape, bng_run)
OPG(OG_IG, src_shape, igg_run)
OPG(OG_NRM, src_shape, nrmg_run)
OPG(OG_PAD, src_shape, padg_run)
OPG(OG_RSH, src_shape, rshg_run)
OPG(OG_GRAM, src_shape, gramg_run)
#define A(cls, sel, f) do { cx_class_t *_k = mps_cls(cls); if (_k) cx_add_method(_k, sel, (void *)(f)); } while (0)
void cx_mps_onda14_treino_init(void);
void cx_mps_onda14_grad_init(void) {
    mps_hook("MPSCNNNeuronGradient", hk_ngrad);
    mps_op("MPSCNNNeuronGradient", &OG_NEURON);
    mps_hook("MPSCNNConvolutionGradient", hk_cgrad);
    mps_hook("MPSCNNConvolutionTransposeGradient", hk_cgrad);
    mps_op("MPSCNNConvolutionGradient", &OG_CONV);
    mps_op("MPSCNNConvolutionTransposeGradient", &OG_CONVT);
    const char *cg[2] = {"MPSCNNConvolutionGradient", "MPSCNNConvolutionTransposeGradient"};
    for (int i = 0; i < 2; i++) {
        A(cg[i], "reloadWeightsAndBiasesFromDataSource", cgrad_reload);
        A(cg[i], "reloadWeightsAndBiasesWithCommandBuffer:state:", cgrad_reload_st);
    }
    A("MPSCNNConvolutionGradientState", "gradientForWeights", cgs_gw);
    A("MPSCNNConvolutionGradientState", "gradientForBiases", cgs_gb);
    mps_hook("MPSCNNPoolingGradient", hk_pgrad);
    mps_op("MPSCNNPoolingGradient", &OG_POOL);
    mps_op("MPSCNNSoftMaxGradient", &OG_SM);
    mps_op("MPSCNNLogSoftMaxGradient", &OG_SM);
    mps_hook("MPSCNNUpsamplingGradient", hk_upg);
    mps_op("MPSCNNUpsamplingGradient", &OG_UP);
    mps_hook("MPSCNNDropoutGradient", hk_dropg);
    mps_op("MPSCNNDropoutGradient", &OG_DROP);
    mps_hook("MPSCNNArithmeticGradient", hk_arg);
    mps_op("MPSCNNArithmeticGradient", &OG_AR);
    mps_op("MPSCNNBatchNormalizationGradient", &OG_BN);
    const char *bg = "MPSCNNBatchNormalizationGradient";
    A(bg, "encodeToCommandBuffer:sourceGradient:sourceImage:batchNormalizationState:destinationGradient:", bng_enc);
    A(bg, "encodeToCommandBuffer:sourceGradient:sourceImage:batchNormalizationState:", bng_enc_ret);
    A(bg, "encodeBatchToCommandBuffer:sourceGradients:sourceImages:batchNormalizationState:destinationGradients:", bng_encb);
    A(bg, "encodeBatchToCommandBuffer:sourceGradients:sourceImages:batchNormalizationState:", bng_encb_ret);
    A("MPSCNNBatchNormalizationStatisticsGradient", "encodeBatchToCommandBuffer:sourceGradients:sourceImages:batchNormalizationState:", bsg_encb);
    mps_op("MPSCNNInstanceNormalizationGradient", &OG_IG);
    mps_op("MPSCNNGroupNormalizationGradient", &OG_IG);
    const char *igs[2] = {"MPSCNNInstanceNormalizationGradientState", "MPSCNNGroupNormalizationGradientState"};
    for (int i = 0; i < 2; i++) {
        A(igs[i], "gamma", igs_gamma); A(igs[i], "beta", igs_beta);
        A(igs[i], "gradientForGamma", igs_gg); A(igs[i], "gradientForBeta", igs_gb);
    }
    mps_op("MPSCNNSpatialNormalizationGradient", &OG_NRM);
    mps_op("MPSCNNCrossChannelNormalizationGradient", &OG_NRM);
    mps_op("MPSCNNLocalContrastNormalizationGradient", &OG_NRM);
    mps_op("MPSNNPadGradient", &OG_PAD);
    mps_op("MPSNNReshapeGradient", &OG_RSH);
    mps_op("MPSNNGramMatrixCalculationGradient", &OG_GRAM);
    cx_mps_onda14_treino_init();
}
