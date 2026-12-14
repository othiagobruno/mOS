/* mOS libSystem — MetalPerformanceShaders (onda 14): kernels de rede de ida (na CPU, em float).
 *
 * Convolução (comum, em grupos, depthwise, dilatada, sub-pixel, transposta, binária), totalmente conectada, pooling
 * (máximo, média com zeroPad, L2, máximo dilatado), normalizações (espacial, contraste local, entre canais, batch,
 * instância, grupo), softmax e log-softmax, upsampling (vizinho e bilinear), aritmética com broadcast e comparação,
 * dropout, neurônios (todos os MPSCNNNeuronType), e as operações de MPSNN (pad, reshape, slice, resize bilinear, crop
 * and resize, grid sample, correlação local, matriz de Gram, reduções por linha, coluna e canal).
 * A convolução lê os pesos do MPSCNNConvolutionDataSource (load/descriptor/weights/biasTerms/dataType/purge) no layout
 * do macOS: [saída][altura][largura][entrada/grupos]; Float32, Float16 e UInt8 (rangesForUInt8Kernel ou
 * lookupTableForUInt8Kernel).
 */
#include "mps_onda14.h"

/* ================================================================ dados auxiliares */
void fl_set(id o, const char *k, const float *p, u64 n) {
    id d = MSG(id, MSG0(id, (id)mps_cls("NSMutableData"), "alloc"), "initWithLength:", n * 4);
    if (p && n) memcpy(MSG0(void *, d, "mutableBytes"), p, n * 4);
    bg_set_o(o, mk(k), d);
    objc_release(d);
}
const float *fl_get(id o, const char *k, u64 *n) {
    id d = bg_o(o, mk(k));
    if (n) *n = d ? MSG0(u64, d, "length") / 4 : 0;
    return d ? (const float *)MSG0(const void *, d, "bytes") : 0;
}
float *fl_mut(id o, const char *k, u64 *n) {
    id d = bg_o(o, mk(k));
    if (n) *n = d ? MSG0(u64, d, "length") / 4 : 0;
    return d ? (float *)MSG0(void *, d, "mutableBytes") : 0;
}
id mps_buf(id dev, const float *p, u64 n) {
    if (!dev) dev = MTLCreateSystemDefaultDevice();
    id b = MSG(id, dev, "newBufferWithLength:options:", (n ? n : 1) * 4, (u64)0);
    if (b && p && n) memcpy(MSG0(void *, b, "contents"), p, n * 4);
    return b;
}
float *buf_f(id buf, u64 off, u64 *n) {
    if (!buf) { if (n) *n = 0; return 0; }
    u64 len = MSG0(u64, buf, "length");
    if (n) *n = len > off ? (len - off) / 4 : 0;
    return (float *)((u8 *)MSG0(void *, buf, "contents") + off);
}
void geo_unary(mjob_t *j, geo_t *g) {
    id k = j->k;
    g->kw = (int)MSG0(u64, k, "kernelWidth");
    g->kh = (int)MSG0(u64, k, "kernelHeight");
    g->sx = (int)j->sx[0]; g->sy = (int)j->sy[0];
    g->dx = (int)BU(k, "dilationRateX"); g->dy = (int)BU(k, "dilationRateY");
    if (g->kw < 1) g->kw = 1;
    if (g->kh < 1) g->kh = 1;
    if (g->dx < 1) g->dx = 1;
    if (g->dy < 1) g->dy = 1;
    g->ox = j->off[0].x; g->oy = j->off[0].y;
    g->cx0 = j->clip.w == NOCLIP ? 0 : (i64)j->clip.x;
    g->cy0 = j->clip.h == NOCLIP ? 0 : (i64)j->clip.y;
}

/* ================================================================ neurônios */
float neuron_f(int t, float a, float b, float c, const float *data, u64 nd, int ch, float x) {
    switch (t) {
    case 0: return x;
    case 1: return x >= 0 ? x : a * x;
    case 2: return a * x + b;
    case 3: return 1.0f / (1.0f + expf(-x));
    case 4: { float v = a * x + b; return v < 0 ? 0 : v > 1 ? 1 : v; }
    case 5: return a * tanhf(b * x);
    case 6: return fabsf(x);
    case 7: return a * log1pf(expf(b * x));
    case 8: return x / (1.0f + fabsf(x));
    case 9: return x >= 0 ? x : a * (expf(x) - 1.0f);
    case 10: { float s = data && nd ? data[(u64)ch < nd ? (u64)ch : nd - 1] : 0; return x >= 0 ? x : s * x; }
    case 11: return x >= 0 ? (x < b ? x : b) : a * x;
    case 12: return powf(a * x + b, c);
    case 13: return c < 0 ? expf(a * x + b) : powf(c, a * x + b);
    case 14: { float v = logf(a * x + b); return c < 0 ? v : v / logf(c); }
    case 15: return 0.5f * x * (1.0f + erff(x * 0.70710678f));
    }
    return x;
}
float neuron_df(int t, float a, float b, float c, const float *data, u64 nd, int ch, float x) {
    switch (t) {
    case 0: return 1;
    case 1: return x >= 0 ? 1 : a;
    case 2: return a;
    case 3: { float s = 1.0f / (1.0f + expf(-x)); return s * (1 - s); }
    case 4: { float v = a * x + b; return v > 0 && v < 1 ? a : 0; }
    case 5: { float th = tanhf(b * x); return a * b * (1 - th * th); }
    case 6: return x > 0 ? 1 : x < 0 ? -1 : 0;
    case 7: { float e = expf(b * x); return a * b * e / (1 + e); }
    case 8: { float d = 1 + fabsf(x); return 1 / (d * d); }
    case 9: return x >= 0 ? 1 : a * expf(x);
    case 10: { float s = data && nd ? data[(u64)ch < nd ? (u64)ch : nd - 1] : 0; return x >= 0 ? 1 : s; }
    case 11: return x >= 0 ? (x < b ? 1 : 0) : a;
    case 12: return c * a * powf(a * x + b, c - 1);
    case 13: return c < 0 ? a * expf(a * x + b) : a * logf(c) * powf(c, a * x + b);
    case 14: { float v = a * x + b; float l = c < 0 ? 1 : logf(c); return a / (v * l); }
    case 15: return 0.5f * (1.0f + erff(x * 0.70710678f)) + x * 0.39894228f * expf(-0.5f * x * x);
    }
    return 1;
}
float mps_rand01(u64 *st) {
    u64 x = *st += 0x9e3779b97f4a7c15ull;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
    x ^= x >> 31;
    return (float)(x >> 40) / 16777216.0f;
}
/* parâmetros do neurônio de um kernel (MPSCNNNeuron*, ou o neurônio fundido de uma convolução) */
typedef struct { int t; float a, b, c; const float *d; u64 nd; } neu_t;
static void neu_of(id k, neu_t *n) {
    n->t = (int)BU(k, "neuronType");
    n->a = BF(k, "a"); n->b = BF(k, "b"); n->c = BF(k, "c");
    if (mps_isa(k, "MPSCNNConvolution") || mps_isa(k, "MPSCNNBatchNormalization") || mps_isa(k, "MPSCNNConvolutionTranspose")) {
        n->a = BF(k, "neuronParameterA"); n->b = BF(k, "neuronParameterB"); n->c = BF(k, "neuronParameterC");
    }
    n->d = fl_get(k, "_ndata", &n->nd);
}
static inline float neu(const neu_t *n, int ch, float x) { return n->t ? neuron_f(n->t, n->a, n->b, n->c, n->d, n->nd, ch, x) : x; }
id mps_neuron_desc_of(id k) {
    id d = mps_new("MPSNNNeuronDescriptor");
    neu_t n;
    neu_of(k, &n);
    SU(d, "neuronType", n.t); SF(d, "a", n.a); SF(d, "b", n.b); SF(d, "c", n.c);
    if (n.d) SO(d, "data", BO(k, "_ndata"));
    return objc_autorelease(d);
}
/* copia o neurônio de um MPSNNNeuronDescriptor (ou MPSCNNNeuron) para as chaves de convolução */
static void neu_from_desc(id k, id d) {
    if (!d) return;
    SU(k, "neuronType", BU(d, "neuronType"));
    SF(k, "neuronParameterA", BF(d, "a")); SF(k, "neuronParameterB", BF(d, "b")); SF(k, "neuronParameterC", BF(d, "c"));
    id data = BO(d, "data");
    if (!data) data = BO(d, "_ndata");
    if (data) SO(k, "_ndata", data);
}
static id hk_neudesc(id s, SEL sel) {
    const char *n = sel;
    if (!strcmp(n, "cnnNeuronPReLUDescriptorWithData:noCopy:")) {
        id d = BO(s, "data");
        if (!d) return 0;
        SU(s, "neuronType", 10);
        SO(s, "_ndata", d);
    }
    if (!strncmp(n, "cnnNeuronDescriptorWithType:", 28)) {
        /* sem os parâmetros, os padrões do macOS: ReLU a=0, Linear a=1, TanH a=b=1, SoftPlus a=b=1, ReLUN b=1... */
        u64 t = BU(s, "neuronType");
        int na = !!strstr(n, "a:"), nb = !!strstr(n, "b:"), nc = !!strstr(n, "c:");
        static const float DA[16] = {0, 0, 1, 0, 0.2f, 1, 0, 1, 0, 1, 0, 0, 1, 1, 1, 0};
        static const float DB[16] = {0, 0, 0, 0, 0.5f, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0};
        static const float DC[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, -1, -1, 0};
        if (t < 16) {
            if (!na) SF(s, "a", DA[t]);
            if (!nb) SF(s, "b", DB[t]);
            if (!nc) SF(s, "c", DC[t]);
        }
    }
    return s;
}
/* MPSCNNNeuron*: o tipo vem da classe; os inits com a:/b:/c: gravaram os parâmetros */
typedef struct { const char *cls; int t; float a, b, c; } neucls_t;
static const neucls_t NEUCLS[] = {
    {"MPSCNNNeuronReLU", 1, 0, 0, 0}, {"MPSCNNNeuronLinear", 2, 1, 0, 0}, {"MPSCNNNeuronSigmoid", 3, 0, 0, 0},
    {"MPSCNNNeuronHardSigmoid", 4, 0.2f, 0.5f, 0}, {"MPSCNNNeuronTanH", 5, 1, 1, 0}, {"MPSCNNNeuronAbsolute", 6, 0, 0, 0},
    {"MPSCNNNeuronSoftPlus", 7, 1, 1, 0}, {"MPSCNNNeuronSoftSign", 8, 0, 0, 0}, {"MPSCNNNeuronELU", 9, 1, 0, 0},
    {"MPSCNNNeuronPReLU", 10, 0, 0, 0}, {"MPSCNNNeuronReLUN", 11, 0, 1, 0}, {"MPSCNNNeuronPower", 12, 1, 0, 1},
    {"MPSCNNNeuronExponential", 13, 1, 0, -1}, {"MPSCNNNeuronLogarithm", 14, 1, 0, -1}, {0, 0, 0, 0, 0}};
static id hk_neuron(id s, SEL sel) {
    const char *n = sel;
    if (!strcmp(n, "initWithDevice:neuronDescriptor:")) {
        id d = BO(s, "neuronDescriptor");
        if (!d) return 0;
        SU(s, "neuronType", BU(d, "neuronType")); SF(s, "a", BF(d, "a")); SF(s, "b", BF(d, "b")); SF(s, "c", BF(d, "c"));
        if (BO(d, "data")) { SO(s, "data", BO(d, "data")); SO(s, "_ndata", BO(d, "data")); }
        return s;
    }
    for (int i = 0; NEUCLS[i].cls; i++) {
        if (!mps_isa(s, NEUCLS[i].cls)) continue;
        SU(s, "neuronType", NEUCLS[i].t);
        int na = !!strstr(n, "a:"), nb = !!strstr(n, "b:"), nc = !!strstr(n, "c:");
        if (!na) SF(s, "a", NEUCLS[i].a);
        if (!nb) SF(s, "b", NEUCLS[i].b);
        if (!nc) SF(s, "c", NEUCLS[i].c);
        if (NEUCLS[i].t == 10) {   /* PReLU: a é um vetor de count floats */
            const float *a = (const float *)BU(s, "a");
            u64 cnt = BU(s, "count");
            if (!strcmp(n, "initWithDevice:a:count:")) {
                fl_set(s, "_ndata", a, cnt);
                SO(s, "data", BO(s, "_ndata"));
                SF(s, "a", 0);
            }
        }
        break;
    }
    return s;
}
static void neuron_run(mjob_t *j) {
    neu_t n;
    neu_of(j->k, &n);
    tens_t *in = &j->in[0], *o = &j->out;
    geo_t g;
    geo_unary(j, &g);
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c; c++) {
                    float v = tens_px(in, b, (int)geo_y(&g, y, g.kh / 2), (int)geo_x(&g, x, g.kw / 2), c, j->edge[0]);
                    o->p[TI(o, b, y, x, c)] = neuron_f(n.t, n.a, n.b, n.c, n.d, n.nd, c, v);
                }
}

/* ================================================================ estados de resultado */
typedef struct { const char *fwd, *state, *key; } stmap_t;
static const stmap_t STMAP[] = {
    {"MPSCNNConvolutionTranspose", "MPSCNNConvolutionTransposeGradientState", "convolutionTranspose"},
    {"MPSCNNConvolution", "MPSCNNConvolutionGradientState", "convolution"},
    {"MPSCNNBatchNormalization", "MPSCNNBatchNormalizationState", "batchNormalization"},
    {"MPSCNNInstanceNormalization", "MPSCNNInstanceNormalizationGradientState", "instanceNormalization"},
    {"MPSCNNGroupNormalization", "MPSCNNGroupNormalizationGradientState", "groupNormalization"},
    {"MPSCNNDropout", "MPSCNNDropoutGradientState", 0},
    {"MPSCNNArithmetic", "MPSCNNArithmeticGradientState", 0},
    {"MPSCNNBinaryKernel", "MPSNNBinaryGradientState", 0},
    {"MPSCNNMultiaryKernel", "MPSNNMultiaryGradientState", 0},
    {"MPSCNNKernel", "MPSNNGradientState", 0},
    {0, 0, 0}};
static id st_make(id k, id *src, int n, id dst) {
    for (int i = 0; STMAP[i].fwd; i++) {
        if (!mps_isa(k, STMAP[i].fwd)) continue;
        id st = mps_state_new(STMAP[i].state, k, n ? src[0] : 0, dst);
        if (!st) return 0;
        if (STMAP[i].key) SO(st, STMAP[i].key, k);
        if (n > 1 && src[1]) SO(st, "_src2", src[1]);
        for (int q = 0; q < n && q < MAXSRC; q++) if (src[q]) { char kb[16]; snprintf(kb, sizeof kb, "_s%d", q); SO(st, kb, src[q]); }
        SU(st, "_nsrc", n);
        /* o estado guarda os parâmetros de ida que o gradiente precisa */
        if (mps_isa(k, "MPSCNNKernel") || mps_isa(k, "MPSCNNBinaryKernel")) {
            mps_off_t o;
            bg_get_b(k, mk(mps_isa(k, "MPSCNNKernel") ? "offset" : "primaryOffset"), &o, sizeof o);
            bg_set_b(st, mk("_fwdoff"), &o, sizeof o);
        }
        return st;
    }
    return 0;
}

/* ================================================================ convolução */
static u64 dtype_bytes(u64 t) { return (t & 0xffff) / 8 ? (t & 0xffff) / 8 : 1; }
/* lê os pesos e o viés de um MPSCNNConvolutionDataSource para as chaves _w e _b */
int mps_conv_load(id k, id ds, int transpose) {
    if (!ds) return 0;
    if (cx_responds(ds->isa, sel_registerName("load"))) MSG0(BOOL, ds, "load");
    id d = cx_responds(ds->isa, sel_registerName("descriptor")) ? MSG0(id, ds, "descriptor") : 0;
    if (!d) return 0;
    u64 kw = BU(d, "kernelWidth"), kh = BU(d, "kernelHeight"), ic = BU(d, "inputFeatureChannels"), oc = BU(d, "outputFeatureChannels");
    u64 g = BU(d, "groups");
    if (mps_isa(d, "MPSCNNDepthWiseConvolutionDescriptor")) g = ic;
    if (!g) g = 1;
    if (!kw || !kh || !ic || !oc || ic % g || oc % g) return 0;
    SO(k, "_desc", d);
    SU(k, "kernelWidth", kw); SU(k, "kernelHeight", kh);
    SU(k, "inputFeatureChannels", ic); SU(k, "outputFeatureChannels", oc); SU(k, "groups", g);
    SU(k, "strideInPixelsX", BU(d, "strideInPixelsX")); SU(k, "strideInPixelsY", BU(d, "strideInPixelsY"));
    SU(k, "dilationRateX", BU(d, "dilationRateX")); SU(k, "dilationRateY", BU(d, "dilationRateY"));
    SU(k, "channelMultiplier", g == ic ? oc / ic : 1);
    if (mps_isa(d, "MPSCNNSubPixelConvolutionDescriptor")) SU(k, "subPixelScaleFactor", BU(d, "subPixelScaleFactor") ? BU(d, "subPixelScaleFactor") : 1);
    id nd = BO(d, "fusedNeuronDescriptor");
    if (!nd && BO(d, "neuron")) nd = BO(d, "neuron");
    if (nd) { neu_from_desc(k, nd); SO(k, "fusedNeuronDescriptor", mps_neuron_desc_of(k)); }
    u64 n = oc * kh * kw * (transpose ? ic / g : ic / g);
    const void *w = cx_responds(ds->isa, sel_registerName("weights")) ? MSG0(const void *, ds, "weights") : 0;
    u64 dt = cx_responds(ds->isa, sel_registerName("dataType")) ? MSG0(u64, ds, "dataType") : 0x10000020;
    float *wf = calloc(n ? n : 1, 4);
    if (w && wf) {
        if (dt == 0x10000020) memcpy(wf, w, n * 4);
        else if (dt == 0x10000010) for (u64 i = 0; i < n; i++) wf[i] = msl_h2f(((const u16 *)w)[i]);
        else if (dt == 8) {
            const u8 *u = w;
            const float *lut = cx_responds(ds->isa, sel_registerName("lookupTableForUInt8Kernel")) ? MSG0(const float *, ds, "lookupTableForUInt8Kernel") : 0;
            const float *rg = cx_responds(ds->isa, sel_registerName("rangesForUInt8Kernel")) ? MSG0(const float *, ds, "rangesForUInt8Kernel") : 0;
            u64 per = n / oc;
            for (u64 i = 0; i < n; i++) {
                if (lut) wf[i] = lut[u[i]];
                else if (rg) { const float *r = rg + 2 * (i / per); wf[i] = r[0] + (r[1] - r[0]) * (float)u[i] / 255.0f; }
                else wf[i] = (float)u[i];
            }
        } else {
            for (u64 i = 0; i < n; i++) {
                const u8 *p = (const u8 *)w + i * dtype_bytes(dt);
                wf[i] = dt & 0x20000000 ? (float)(i8)p[0] : (float)p[0];
            }
        }
    }
    fl_set(k, "_w", wf, n);
    free(wf);
    const float *bias = cx_responds(ds->isa, sel_registerName("biasTerms")) ? MSG0(const float *, ds, "biasTerms") : 0;
    if (bias) fl_set(k, "_b", bias, oc); else bg_put(k, mk("_b"), 'o', &(mv_t){.o = 0});
    /* parâmetros de batch norm do descritor, fundidos depois da convolução */
    if (bg_has(d, mk("_bnm"))) { SO(k, "_bnm", BO(d, "_bnm")); SO(k, "_bnv", BO(d, "_bnv")); SO(k, "_bng", BO(d, "_bng")); SO(k, "_bnb", BO(d, "_bnb")); SF(k, "_bne", BF(d, "_bne")); }
    if (cx_responds(ds->isa, sel_registerName("purge"))) MSG0(void, ds, "purge");
    return 1;
}
static id hk_conv(id s, SEL sel) {
    const char *n = sel;
    int tr = mps_isa(s, "MPSCNNConvolutionTranspose");
    if (!strcmp(n, "initWithDevice:weights:") || !strcmp(n, "initWithDevice:convolutionData:scaleValue:type:flags:") ||
        !strcmp(n, "initWithDevice:convolutionData:outputBiasTerms:outputScaleTerms:inputBiasTerms:inputScaleTerms:type:flags:")) {
        id ds = bg_has(s, mk("weights")) ? BO(s, "weights") : BO(s, "convolutionData");
        if (!mps_conv_load(s, ds, tr)) return 0;
        SO(s, "dataSource", ds);
        if (strstr(n, "outputBiasTerms:")) {
            u64 oc = BU(s, "outputFeatureChannels"), ic = BU(s, "inputFeatureChannels");
            const float *ob = (const float *)BU(s, "outputBiasTerms"), *os = (const float *)BU(s, "outputScaleTerms");
            const float *ib = (const float *)BU(s, "inputBiasTerms"), *is = (const float *)BU(s, "inputScaleTerms");
            if (ob) fl_set(s, "_ob", ob, oc);
            if (os) fl_set(s, "_os", os, oc);
            if (ib) fl_set(s, "_ib", ib, ic);
            if (is) fl_set(s, "_is", is, ic);
        }
        return s;
    }
    if (!strcmp(n, "initWithDevice:convolutionDescriptor:kernelWeights:biasTerms:flags:")) {
        id d = BO(s, "convolutionDescriptor");
        const float *w = (const float *)BU(s, "kernelWeights"), *b = (const float *)BU(s, "biasTerms");
        if (!d || !w) return 0;
        u64 kw = BU(d, "kernelWidth"), kh = BU(d, "kernelHeight"), ic = BU(d, "inputFeatureChannels"), oc = BU(d, "outputFeatureChannels");
        u64 g = BU(d, "groups");
        if (mps_isa(d, "MPSCNNDepthWiseConvolutionDescriptor")) g = ic;
        if (!g) g = 1;
        if (!kw || !kh || !ic || !oc || ic % g || oc % g) return 0;
        SO(s, "_desc", d);
        SU(s, "kernelWidth", kw); SU(s, "kernelHeight", kh);
        SU(s, "inputFeatureChannels", ic); SU(s, "outputFeatureChannels", oc); SU(s, "groups", g);
        SU(s, "strideInPixelsX", BU(d, "strideInPixelsX")); SU(s, "strideInPixelsY", BU(d, "strideInPixelsY"));
        SU(s, "dilationRateX", BU(d, "dilationRateX")); SU(s, "dilationRateY", BU(d, "dilationRateY"));
        if (mps_isa(d, "MPSCNNSubPixelConvolutionDescriptor")) SU(s, "subPixelScaleFactor", BU(d, "subPixelScaleFactor") ? BU(d, "subPixelScaleFactor") : 1);
        id nd = BO(d, "fusedNeuronDescriptor");
        if (!nd && BO(d, "neuron")) nd = BO(d, "neuron");
        if (nd) { neu_from_desc(s, nd); SO(s, "fusedNeuronDescriptor", mps_neuron_desc_of(s)); }
        fl_set(s, "_w", w, oc * kh * kw * (ic / g));
        if (b) fl_set(s, "_b", b, oc);
        if (bg_has(d, mk("_bnm"))) { SO(s, "_bnm", BO(d, "_bnm")); SO(s, "_bnv", BO(d, "_bnv")); SO(s, "_bng", BO(d, "_bng")); SO(s, "_bnb", BO(d, "_bnb")); SF(s, "_bne", BF(d, "_bne")); }
        return s;
    }
    return s;   /* initWithDevice: sozinho: o kernel fica sem pesos, como no macOS (não pode ser usado) */
}
/* totalmente conectada: a janela cobre a imagem de entrada e começa em (0,0) */
static int is_fc(id k) { return mps_isa(k, "MPSCNNFullyConnected") || mps_isa(k, "MPSCNNBinaryFullyConnected"); }
static void conv_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    (void)nin; (void)st;
    int oc = (int)BU(k, "outputFeatureChannels");
    if (is_fc(k)) { *w = 1; *h = 1; *c = oc; return; }
    int kw = (int)BU(k, "kernelWidth"), kh = (int)BU(k, "kernelHeight");
    int dx = (int)BU(k, "dilationRateX"), dy = (int)BU(k, "dilationRateY"), sx = (int)BU(k, "strideInPixelsX"), sy = (int)BU(k, "strideInPixelsY");
    int r = (int)BU(k, "subPixelScaleFactor");
    if (r < 1) r = 1;
    *w = pad_out(k, in[0].w, (kw - 1) * (dx ? dx : 1) + 1, sx) * r;
    *h = pad_out(k, in[0].h, (kh - 1) * (dy ? dy : 1) + 1, sy) * r;
    *c = oc / (r * r);
}
typedef struct { const float *m, *v, *g, *b; float e; } bnf_t;
static void conv_core(mjob_t *j, tens_t *o, int binmode) {
    id k = j->k;
    tens_t *in = &j->in[0];
    geo_t g;
    geo_unary(j, &g);
    int fc = is_fc(k);
    if (fc) { g.ox = g.kw / 2; g.oy = g.kh / 2; g.cx0 = 0; g.cy0 = 0; }
    int ic = (int)BU(k, "inputFeatureChannels"), oc = (int)BU(k, "outputFeatureChannels"), grp = (int)BU(k, "groups");
    if (grp < 1) grp = 1;
    int icg = ic / grp, ocg = oc / grp;
    u64 nw, nb;
    const float *w = fl_get(k, "_w", &nw), *bias = fl_get(k, "_b", &nb);
    if (!w || nw < (u64)oc * g.kh * g.kw * icg) return;
    neu_t ne;
    neu_of(k, &ne);
    bnf_t bn = {fl_get(k, "_bnm", 0), fl_get(k, "_bnv", 0), fl_get(k, "_bng", 0), fl_get(k, "_bnb", 0), BF(k, "_bne")};
    const float *ob = fl_get(k, "_ob", 0), *os = fl_get(k, "_os", 0), *ib = fl_get(k, "_ib", 0), *is = fl_get(k, "_is", 0);
    float scale = BF(k, "scaleValue");
    int btype = (int)BU(k, "type"), beta = (int)(BU(k, "flags") & 1);
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int oo = 0; oo < o->c && oo < oc; oo++) {
                    int gi = oo / ocg;
                    double acc = 0, absum = 0;
                    int cnt = 0;
                    for (int ky = 0; ky < g.kh; ky++) {
                        i64 sy = geo_y(&g, y, ky);
                        for (int kx = 0; kx < g.kw; kx++) {
                            i64 sx = geo_x(&g, x, kx);
                            const float *wr = w + (((u64)oo * g.kh + ky) * g.kw + kx) * icg;
                            for (int ci = 0; ci < icg; ci++) {
                                int ch = gi * icg + ci;
                                float v = tens_px(in, b, (int)sy, (int)sx, ch, j->edge[0]);
                                float wv = wr[ci];
                                if (binmode) {
                                    if (is) v *= is[ch];
                                    if (ib) v += ib[ch];
                                    absum += fabsf(v);
                                    cnt++;
                                    if (btype == 1) { v = v >= 0 ? 1 : -1; wv = wv >= 0 ? 1 : -1; }
                                    else if (btype == 2) { v = v > 0 ? 1 : 0; wv = wv > 0 ? 1 : 0; }
                                    else wv = wv >= 0 ? 1 : -1;
                                }
                                acc += (double)wv * v;
                            }
                        }
                    }
                    float r = (float)acc;
                    if (binmode) {
                        if (beta && cnt) r *= (float)(absum / cnt);
                        r *= os ? os[oo] : (scale != 0 ? scale : 1);
                        if (ob) r += ob[oo];
                    }
                    if (bias && (u64)oo < nb) r += bias[oo];
                    if (bn.m) r = bn.g[oo] * (r - bn.m[oo]) / sqrtf(bn.v[oo] + bn.e) + bn.b[oo];
                    o->p[TI(o, b, y, x, oo)] = neu(&ne, oo, r);
                }
}
static void conv_run(mjob_t *j) {
    id k = j->k;
    int r = (int)BU(k, "subPixelScaleFactor");
    int binm = mps_isa(k, "MPSCNNBinaryConvolution");
    if (r <= 1) { conv_core(j, &j->out, binm); return; }
    tens_t t;
    int oc = (int)BU(k, "outputFeatureChannels");
    tens_alloc(&t, j->out.n, j->out.h / r, j->out.w / r, oc);
    conv_core(j, &t, binm);
    int C = oc / (r * r);
    for (int b = 0; b < t.n; b++)
        for (int y = 0; y < t.h; y++)
            for (int x = 0; x < t.w; x++)
                for (int iy = 0; iy < r; iy++)
                    for (int ix = 0; ix < r; ix++)
                        for (int c = 0; c < C && c < j->out.c; c++)
                            j->out.p[TI(&j->out, b, y * r + iy, x * r + ix, c)] = t.p[TI(&t, b, y, x, (iy * r + ix) * C + c)];
    tens_free(&t);
}
/* transposta: espalha cada pixel da entrada pela janela na saída */
static void convt_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    (void)nin; (void)st;
    int kw = (int)BU(k, "kernelWidth"), kh = (int)BU(k, "kernelHeight");
    int sx = (int)BU(k, "strideInPixelsX"), sy = (int)BU(k, "strideInPixelsY");
    if (sx < 1) sx = 1;
    if (sy < 1) sy = 1;
    u64 m = pad_method(k) & 0x30;
    if (m == 0x10) { *w = in[0].w * sx; *h = in[0].h * sy; }
    else if (m == 0x20) { *w = (in[0].w - 1) * sx + 1; *h = (in[0].h - 1) * sy + 1; }
    else { *w = (in[0].w - 1) * sx + kw; *h = (in[0].h - 1) * sy + kh; }
    *c = (int)BU(k, "outputFeatureChannels");
}
static void convt_run(mjob_t *j) {
    id k = j->k;
    tens_t *in = &j->in[0], *o = &j->out;
    int kw = (int)BU(k, "kernelWidth"), kh = (int)BU(k, "kernelHeight");
    int sx = (int)BU(k, "strideInPixelsX"), sy = (int)BU(k, "strideInPixelsY"), dx = (int)BU(k, "dilationRateX"), dy = (int)BU(k, "dilationRateY");
    if (sx < 1) sx = 1;
    if (sy < 1) sy = 1;
    if (dx < 1) dx = 1;
    if (dy < 1) dy = 1;
    int ic = (int)BU(k, "inputFeatureChannels"), oc = (int)BU(k, "outputFeatureChannels"), grp = (int)BU(k, "groups");
    if (grp < 1) grp = 1;
    int icg = ic / grp, ocg = oc / grp;
    u64 nw, nb;
    const float *w = fl_get(k, "_w", &nw), *bias = fl_get(k, "_b", &nb);
    if (!w) return;
    i64 kox = (i64)BU(k, "kernelOffsetX"), koy = (i64)BU(k, "kernelOffsetY");
    /* deslocamento da janela pela política de padding: o centro da janela cai no pixel x*stride */
    i64 px = (i64)((kw - 1) * dx + 1 - sx) / 2, py = (i64)((kh - 1) * dy + 1 - sy) / 2;
    if ((pad_method(k) & 0x30) != 0x10) { px = 0; py = 0; }
    px -= kox; py -= koy;
    neu_t ne;
    neu_of(k, &ne);
    for (int b = 0; b < o->n && b < in->n; b++)
        for (int y = 0; y < in->h; y++)
            for (int x = 0; x < in->w; x++)
                for (int ci = 0; ci < in->c && ci < ic; ci++) {
                    float v = in->p[TI(in, b, y, x, ci)];
                    int gi = ci / icg;
                    for (int ky = 0; ky < kh; ky++) {
                        int oy = y * sy + ky * dy - (int)py;
                        if (oy < 0 || oy >= o->h) continue;
                        for (int kx = 0; kx < kw; kx++) {
                            int ox = x * sx + kx * dx - (int)px;
                            if (ox < 0 || ox >= o->w) continue;
                            for (int oo = gi * ocg; oo < (gi + 1) * ocg && oo < o->c; oo++)
                                o->p[TI(o, b, oy, ox, oo)] += v * w[(((u64)oo * kh + ky) * kw + kx) * icg + (ci - gi * icg)];
                        }
                    }
                }
    for (u64 i = 0; i < (u64)o->n * o->h * o->w; i++)
        for (int oo = 0; oo < o->c; oo++) {
            float r = o->p[i * (u64)o->c + (u64)oo] + (bias && (u64)oo < nb ? bias[oo] : 0);
            o->p[i * (u64)o->c + (u64)oo] = neu(&ne, oo, r);
        }
}
/* -[MPSCNNConvolutionTranspose encodeToCommandBuffer:sourceImage:convolutionGradientState:...] */
static id ct_enc_ret(id k, SEL c, id cb, id src, id st) {
    (void)c;
    id s[1] = {src};
    id d = mps_dst_for(k, cb, s, 1, st);
    if (!d) return 0;
    mps_encode_unary(k, cb, src, 0, d);
    return objc_autorelease(d);
}
static void ct_enc(id k, SEL c, id cb, id src, id st, id dst) { (void)c; (void)st; mps_encode_unary(k, cb, src, 0, dst); }
static id ct_enc_ret_st(id k, SEL c, id cb, id src, id gst, id *outst, BOOL temp) {
    (void)temp;
    id d = ct_enc_ret(k, c, cb, src, gst);
    if (outst) { id s[1] = {src}; id r = st_make(k, s, 1, d); *outst = r ? objc_autorelease(r) : 0; }
    return d;
}
static id ct_encb_ret(id k, SEL c, id cb, id srcs, id sts) {
    id a = mps_arr();
    for (u64 i = 0; i < arr_n(srcs); i++) { id d = ct_enc_ret(k, c, cb, arr_at(srcs, i), arr_at(sts, i)); if (d) MSG(void, a, "addObject:", d); }
    return objc_autorelease(a);
}
static void ct_encb(id k, SEL c, id cb, id srcs, id sts, id dsts) {
    (void)c; (void)sts;
    for (u64 i = 0; i < arr_n(srcs) && i < arr_n(dsts); i++) mps_encode_unary(k, cb, arr_at(srcs, i), 0, arr_at(dsts, i));
}
static id ct_encb_ret_st(id k, SEL c, id cb, id srcs, id sts, id *outst, BOOL temp) {
    id a = mps_arr(), sa = outst ? mps_arr() : 0;
    for (u64 i = 0; i < arr_n(srcs); i++) {
        id st = 0;
        id d = ct_enc_ret_st(k, c, cb, arr_at(srcs, i), arr_at(sts, i), sa ? &st : 0, temp);
        if (d) MSG(void, a, "addObject:", d);
        if (sa && st) MSG(void, sa, "addObject:", st);
    }
    if (outst) *outst = objc_autorelease(sa);
    return objc_autorelease(a);
}
/* recarga e exportação dos pesos */
static void conv_reload_ds(id k, SEL c, id ds) { (void)c; if (mps_conv_load(k, ds, mps_isa(k, "MPSCNNConvolutionTranspose"))) SO(k, "dataSource", ds); }
static void conv_reload(id k, SEL c) { conv_reload_ds(k, c, BO(k, "dataSource")); }
typedef struct { id k, st; } wbjob_t;
static void wb_load(void *a) {
    wbjob_t *x = a;
    u64 nw = 0, nb = 0;
    id wbuf = BO(x->st, "weights"), bbuf = BO(x->st, "biases");
    float *w = buf_f(wbuf, BU(x->st, "weightsOffset"), &nw), *b = buf_f(bbuf, BU(x->st, "biasesOffset"), &nb);
    u64 need = BU(x->k, "outputFeatureChannels") * BU(x->k, "kernelHeight") * BU(x->k, "kernelWidth") *
               (BU(x->k, "inputFeatureChannels") / (BU(x->k, "groups") ? BU(x->k, "groups") : 1));
    u64 oc = BU(x->k, "outputFeatureChannels");
    if (w && nw >= need) fl_set(x->k, "_w", w, need);
    if (b && nb >= oc) fl_set(x->k, "_b", b, oc);
    objc_release(x->k); objc_release(x->st); free(x);
}
static void conv_reload_st(id k, SEL c, id cb, id st) {
    (void)c;
    if (!st) return;
    wbjob_t *x = calloc(1, sizeof *x);
    x->k = objc_retain(k); x->st = objc_retain(st);
    mps_sched(cb, wb_load, x);
}
static void wb_export(void *a) {
    wbjob_t *x = a;
    u64 nw, nb, cw, cb;
    const float *w = fl_get(x->k, "_w", &nw), *b = fl_get(x->k, "_b", &nb);
    float *dw = buf_f(BO(x->st, "weights"), 0, &cw), *db = buf_f(BO(x->st, "biases"), 0, &cb);
    if (w && dw) memcpy(dw, w, (nw < cw ? nw : cw) * 4);
    if (b && db) memcpy(db, b, (nb < cb ? nb : cb) * 4);
    objc_release(x->k); objc_release(x->st); free(x);
}
static id conv_export(id k, SEL c, id cb, BOOL temp) {
    (void)c; (void)temp;
    id dev = mps_cb_dev(cb);
    id st = mps_new("MPSCNNConvolutionWeightsAndBiasesState");
    u64 nw, nb;
    fl_get(k, "_w", &nw);
    fl_get(k, "_b", &nb);
    id wb = mps_buf(dev, 0, nw), bb = mps_buf(dev, 0, nb ? nb : BU(k, "outputFeatureChannels"));
    SO(st, "weights", wb); SO(st, "biases", bb);
    objc_release(wb); objc_release(bb);
    wbjob_t *x = calloc(1, sizeof *x);
    x->k = objc_retain(k); x->st = objc_retain(st);
    mps_sched(cb, wb_export, x);
    return objc_autorelease(st);
}
static id hk_wbstate(id s, SEL sel) {
    const char *n = sel;
    id d = BO(s, "descriptor");
    if (!strcmp(n, "initWithDevice:cnnConvolutionDescriptor:") || !strcmp(n, "temporaryCNNConvolutionWeightsAndBiasesStateWithCommandBuffer:cnnConvolutionDescriptor:")) {
        if (!d) return 0;
        id dev = bg_has(s, mk("device")) ? BO(s, "device") : mps_cb_dev(BO(s, "commandBuffer"));
        u64 g = BU(d, "groups") ? BU(d, "groups") : 1;
        u64 nw = BU(d, "outputFeatureChannels") * BU(d, "kernelHeight") * BU(d, "kernelWidth") * (BU(d, "inputFeatureChannels") / g);
        id wb = mps_buf(dev, 0, nw), bb = mps_buf(dev, 0, BU(d, "outputFeatureChannels"));
        SO(s, "weights", wb); SO(s, "biases", bb);
        objc_release(wb); objc_release(bb);
    }
    return s;
}
/* descritor: neurônio e batch norm */
static void cd_set_neuron(id d, SEL c, u64 t, float a, float b) {
    (void)c;
    id nd = mps_new("MPSNNNeuronDescriptor");
    SU(nd, "neuronType", t); SF(nd, "a", a); SF(nd, "b", b);
    SO(d, "fusedNeuronDescriptor", nd);
    objc_release(nd);
}
static u64 cd_ntype(id d, SEL c) { (void)c; id n = BO(d, "fusedNeuronDescriptor"); return n ? BU(n, "neuronType") : (BO(d, "neuron") ? BU(BO(d, "neuron"), "neuronType") : 0); }
static float cd_na(id d, SEL c) { (void)c; id n = BO(d, "fusedNeuronDescriptor"); if (!n) n = BO(d, "neuron"); return n ? BF(n, "a") : 0; }
static float cd_nb(id d, SEL c) { (void)c; id n = BO(d, "fusedNeuronDescriptor"); if (!n) n = BO(d, "neuron"); return n ? BF(n, "b") : 0; }
static void cd_prelu(id d, SEL c, id data) {
    (void)c;
    id nd = mps_new("MPSNNNeuronDescriptor");
    SU(nd, "neuronType", 10);
    SO(nd, "data", data);
    SO(d, "fusedNeuronDescriptor", nd);
    objc_release(nd);
}
static void cd_bn(id d, SEL c, const float *m, const float *v, const float *g, const float *b, float e) {
    (void)c;
    u64 n = BU(d, "outputFeatureChannels");
    float *one = calloc(n ? n : 1, 4), *zero = calloc(n ? n : 1, 4);
    for (u64 i = 0; i < n; i++) one[i] = 1;
    fl_set(d, "_bnm", m ? m : zero, n);
    fl_set(d, "_bnv", v ? v : one, n);
    fl_set(d, "_bng", g ? g : one, n);
    fl_set(d, "_bnb", b ? b : zero, n);
    SF(d, "_bne", e);
    free(one); free(zero);
}
static id hk_convdesc(id s, SEL sel) {
    const char *n = sel;
    if (strstr(n, "neuronFilter:") && BO(s, "neuronFilter")) { SO(s, "neuron", BO(s, "neuronFilter")); }
    return s;
}
static id hk_dwdesc(id s, SEL sel) {
    id r = mps_hook_super(s, sel, "MPSCNNDepthWiseConvolutionDescriptor");
    if (!r) return 0;
    u64 ic = BU(r, "inputFeatureChannels"), oc = BU(r, "outputFeatureChannels");
    if (ic && oc % ic) return 0;   /* a saída precisa ser múltipla da entrada */
    SU(r, "channelMultiplier", ic ? oc / ic : 1);
    return r;
}

/* ================================================================ pooling */
static void pool_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    (void)nin; (void)st;
    int kw = (int)BU(k, "kernelWidth"), kh = (int)BU(k, "kernelHeight"), dx = (int)BU(k, "dilationRateX"), dy = (int)BU(k, "dilationRateY");
    *w = pad_out(k, in[0].w, (kw - 1) * (dx ? dx : 1) + 1, (int)BU(k, "strideInPixelsX"));
    *h = pad_out(k, in[0].h, (kh - 1) * (dy ? dy : 1) + 1, (int)BU(k, "strideInPixelsY"));
    *c = in[0].c;
}
static void pool_run(mjob_t *j) {
    id k = j->k;
    tens_t *in = &j->in[0], *o = &j->out;
    geo_t g;
    geo_unary(j, &g);
    int mode = mps_isa(k, "MPSCNNPoolingAverage") ? 1 : mps_isa(k, "MPSCNNPoolingL2Norm") ? 2 : 0;
    int zpx = (int)BU(k, "zeroPadSizeX"), zpy = (int)BU(k, "zeroPadSizeY");
    int excl = (pad_method(k) & (1u << 15)) != 0;
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c; c++) {
                    double acc = mode == 0 ? -3.4e38 : 0;
                    int cnt = 0;
                    for (int ky = 0; ky < g.kh; ky++) {
                        i64 sy = geo_y(&g, y, ky);
                        for (int kx = 0; kx < g.kw; kx++) {
                            i64 sx = geo_x(&g, x, kx);
                            int inside = sx >= 0 && sy >= 0 && sx < in->w && sy < in->h;
                            if (!inside) {
                                if (mode == 1 && !excl && sx >= -zpx && sy >= -zpy && sx < in->w + zpx && sy < in->h + zpy) cnt++;
                                continue;
                            }
                            float v = in->p[TI(in, b, sy, sx, c)];
                            if (mode == 0) { if (v > acc) acc = v; }
                            else if (mode == 1) acc += v;
                            else acc += (double)v * v;
                            cnt++;
                        }
                    }
                    float r = mode == 0 ? (cnt ? (float)acc : 0) : mode == 1 ? (cnt ? (float)(acc / cnt) : 0) : sqrtf((float)acc);
                    o->p[TI(o, b, y, x, c)] = r;
                }
}

/* ================================================================ normalizações */
static void norm_run(mjob_t *j) {
    id k = j->k;
    tens_t *in = &j->in[0], *o = &j->out;
    geo_t g;
    geo_unary(j, &g);
    float al = BF(k, "alpha"), be = BF(k, "beta"), de = BF(k, "delta");
    int lcn = mps_isa(k, "MPSCNNLocalContrastNormalization"), cc = mps_isa(k, "MPSCNNCrossChannelNormalization");
    float p0 = BF(k, "p0"), pm = BF(k, "pm"), ps = BF(k, "ps");
    int ks = (int)BU(k, "kernelSize");
    if (ks < 1) ks = 5;
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++) {
                i64 cy = geo_y(&g, y, g.kh / 2), cx = geo_x(&g, x, g.kw / 2);
                for (int c = 0; c < o->c; c++) {
                    float v = tens_px(in, b, (int)cy, (int)cx, c, j->edge[0]);
                    double s = 0, s2 = 0;
                    int n = 0;
                    if (cc) {
                        for (int q = c - ks / 2; q <= c + (ks - 1) / 2; q++) if (q >= 0 && q < in->c) { float u = tens_px(in, b, (int)cy, (int)cx, q, 0); s2 += (double)u * u; }
                        o->p[TI(o, b, y, x, c)] = v / powf(de + al / ks * (float)s2, be);
                        continue;
                    }
                    for (int ky = 0; ky < g.kh; ky++)
                        for (int kx = 0; kx < g.kw; kx++) {
                            float u = tens_px(in, b, (int)geo_y(&g, y, ky), (int)geo_x(&g, x, kx), c, j->edge[0]);
                            s += u; s2 += (double)u * u; n++;
                        }
                    if (!n) n = 1;
                    if (lcn) {
                        float mean = (float)(s / n), var = (float)(s2 / n - (s / n) * (s / n));
                        if (var < 0) var = 0;
                        o->p[TI(o, b, y, x, c)] = pm + ps * (v - p0 * mean) / powf(de + al * var, be);
                    } else
                        o->p[TI(o, b, y, x, c)] = v / powf(de + al / n * (float)s2, be);
                }
            }
}
/* batch norm: gama, beta, média e variância do data source (ou do MPSCNNBatchNormalizationState do encode) */
static int bn_load(id k, id ds) {
    if (!ds) return 0;
    if (cx_responds(ds->isa, sel_registerName("load"))) MSG0(BOOL, ds, "load");
    u64 n = MSG0(u64, ds, "numberOfFeatureChannels");
    if (!n) return 0;
    SU(k, "numberOfFeatureChannels", n);
    const char *ks[4] = {"gamma", "beta", "mean", "variance"};
    const char *dk[4] = {"_gamma", "_beta", "_mean", "_var"};
    for (int i = 0; i < 4; i++) {
        const float *p = cx_responds(ds->isa, sel_registerName(ks[i])) ? MSG0(const float *, ds, ks[i]) : 0;
        if (p) fl_set(k, dk[i], p, n);
        else if (i == 0 || i == 3) { float *one = calloc(n, 4); for (u64 q = 0; q < n; q++) one[q] = 1; fl_set(k, dk[i], one, n); free(one); }
        else fl_set(k, dk[i], 0, n);
    }
    if (cx_responds(ds->isa, sel_registerName("epsilon"))) { float (*fe)(id, SEL) = (float (*)(id, SEL))objc_msgSend; SF(k, "epsilon", fe(ds, sel_registerName("epsilon"))); }
    if (cx_responds(ds->isa, sel_registerName("purge"))) MSG0(void, ds, "purge");
    return 1;
}
static id hk_bn(id s, SEL sel) {
    const char *n = sel;
    if (strstr(n, "dataSource:")) {
        if (!bn_load(s, BO(s, "dataSource"))) return 0;
        if (BO(s, "fusedNeuronDescriptor")) neu_from_desc(s, BO(s, "fusedNeuronDescriptor"));
    }
    return s;
}
static void bn_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) { (void)k; (void)nin; (void)st; *w = in[0].w; *h = in[0].h; *c = in[0].c; }
static void bn_run(mjob_t *j) {
    id k = j->k;
    tens_t *in = &j->in[0], *o = &j->out;
    u64 n;
    const float *ga = fl_get(k, "_gamma", &n), *bt = fl_get(k, "_beta", 0), *me = fl_get(k, "_mean", 0), *va = fl_get(k, "_var", 0);
    id st = j->dstate && mps_isa(j->dstate, "MPSCNNBatchNormalizationState") ? j->dstate : 0;
    if (!st && j->state && mps_isa(j->state, "MPSCNNBatchNormalizationState")) st = j->state;
    if (st) {   /* estatísticas e parâmetros do estado, se preenchidos */
        u64 q;
        float *sm = buf_f(BO(st, "_mean"), 0, &q), *sv = buf_f(BO(st, "_variance"), 0, 0);
        float *sg = buf_f(BO(st, "_gamma"), 0, 0), *sb = buf_f(BO(st, "_beta"), 0, 0);
        if (sm && BU(st, "_hasstats")) { me = sm; va = sv; }
        if (sg) { ga = sg; bt = sb; }
    }
    float eps = BF(k, "epsilon");
    neu_t ne;
    neu_of(k, &ne);
    if (!ga) return;
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c && (u64)c < n; c++) {
                    float v = tens_px(in, b, y, x, c, 0);
                    float r = ga[c] * (v - me[c]) / sqrtf(va[c] + eps) + bt[c];
                    o->p[TI(o, b, y, x, c)] = neu(&ne, c, r);
                }
}
static void bn_enc_st(id k, SEL c, id cb, id src, id st, id dst) { (void)c; mps_encode_unary(k, cb, src, st, dst); }
static void bn_encb_st(id k, SEL c, id cb, id srcs, id st, id dsts) { (void)c; for (u64 i = 0; i < arr_n(srcs) && i < arr_n(dsts); i++) mps_encode_unary(k, cb, arr_at(srcs, i), st, arr_at(dsts, i)); }
static void bn_reload_ds(id k, SEL c, id ds) { (void)c; if (bn_load(k, ds)) SO(k, "dataSource", ds); }
static void bn_reload(id k, SEL c) { (void)c; bn_load(k, BO(k, "dataSource")); }
typedef struct { id k, st; int what; } gbjob_t;
static void gb_load(void *a) {
    gbjob_t *x = a;
    u64 n = BU(x->k, "numberOfFeatureChannels");
    if (!n) n = MSG0(u64, x->k, "numberOfFeatureChannels");
    if (x->what == 0) {
        float *g = buf_f(BO(x->st, "gamma"), 0, 0), *b = buf_f(BO(x->st, "beta"), 0, 0);
        if (g) fl_set(x->k, "_gamma", g, n);
        if (b) fl_set(x->k, "_beta", b, n);
    } else {
        float *m = buf_f(BO(x->st, "mean"), 0, 0), *v = buf_f(BO(x->st, "variance"), 0, 0);
        if (m) fl_set(x->k, "_mean", m, n);
        if (v) fl_set(x->k, "_var", v, n);
    }
    objc_release(x->k); objc_release(x->st); free(x);
}
static void gb_sched(id k, id cb, id st, int what) {
    if (!st) return;
    gbjob_t *x = calloc(1, sizeof *x);
    x->k = objc_retain(k); x->st = objc_retain(st); x->what = what;
    mps_sched(cb, gb_load, x);
}
static void bn_reload_gb(id k, SEL c, id cb, id st) { (void)c; gb_sched(k, cb, st, 0); }
static void bn_reload_mv(id k, SEL c, id cb, id st) { (void)c; gb_sched(k, cb, st, 1); }
/* estados de gama/beta e média/variância */
static id hk_gbstate(id s, SEL sel) {
    const char *n = sel;
    if (!strcmp(n, "temporaryStateWithCommandBuffer:numberOfFeatureChannels:")) {
        id dev = mps_cb_dev(BO(s, "commandBuffer"));
        u64 c = BU(s, "numberOfFeatureChannels");
        int mv = mps_isa(s, "MPSCNNNormalizationMeanAndVarianceState");
        id a = mps_buf(dev, 0, c), b = mps_buf(dev, 0, c);
        SO(s, mv ? "mean" : "gamma", a); SO(s, mv ? "variance" : "beta", b);
        objc_release(a); objc_release(b);
    }
    return s;
}
/* instância e grupo */
static int ig_load(id k, id ds, int group) {
    if (!ds) return 0;
    if (cx_responds(ds->isa, sel_registerName("load"))) MSG0(BOOL, ds, "load");
    u64 n = MSG0(u64, ds, "numberOfFeatureChannels");
    if (!n) return 0;
    SU(k, "numberOfFeatureChannels", n);
    if (group) { u64 g = MSG0(u64, ds, "numberOfGroups"); SU(k, "_groups", g ? g : 1); }
    const float *g = MSG0(const float *, ds, "gamma"), *b = MSG0(const float *, ds, "beta");
    float *one = calloc(n, 4);
    for (u64 q = 0; q < n; q++) one[q] = 1;
    fl_set(k, "_gamma", g ? g : one, n);
    fl_set(k, "_beta", b, n);
    free(one);
    if (cx_responds(ds->isa, sel_registerName("epsilon"))) { float (*fe)(id, SEL) = (float (*)(id, SEL))objc_msgSend; SF(k, "epsilon", fe(ds, sel_registerName("epsilon"))); }
    if (cx_responds(ds->isa, sel_registerName("purge"))) MSG0(void, ds, "purge");
    return 1;
}
static id hk_in(id s, SEL sel) { if (strstr(sel, "dataSource:") && !ig_load(s, BO(s, "dataSource"), 0)) return 0; return s; }
static id hk_gn(id s, SEL sel) { if (strstr(sel, "dataSource:") && !ig_load(s, BO(s, "dataSource"), 1)) return 0; return s; }
static void in_reload_ds(id k, SEL c, id ds) { (void)c; if (ig_load(k, ds, mps_isa(k, "MPSCNNGroupNormalization"))) SO(k, "dataSource", ds); }
static void in_reload(id k, SEL c) { in_reload_ds(k, c, BO(k, "dataSource")); }
static void ig_run(mjob_t *j) {
    id k = j->k;
    tens_t *in = &j->in[0], *o = &j->out;
    int G = mps_isa(k, "MPSCNNGroupNormalization") ? (int)BU(k, "_groups") : in->c;
    if (G < 1) G = 1;
    int cpg = (in->c + G - 1) / G;
    u64 n;
    const float *ga = fl_get(k, "_gamma", &n), *bt = fl_get(k, "_beta", 0);
    float eps = BF(k, "epsilon");
    if (!ga) return;
    float *stats = calloc((u64)in->n * G * 2, 4);
    for (int b = 0; b < in->n; b++)
        for (int gi = 0; gi < G; gi++) {
            double s = 0, s2 = 0;
            u64 cnt = 0;
            for (int y = 0; y < in->h; y++)
                for (int x = 0; x < in->w; x++)
                    for (int c = gi * cpg; c < (gi + 1) * cpg && c < in->c; c++) { float v = in->p[TI(in, b, y, x, c)]; s += v; s2 += (double)v * v; cnt++; }
            double m = cnt ? s / cnt : 0, var = cnt ? s2 / cnt - m * m : 0;
            stats[(b * G + gi) * 2] = (float)m;
            stats[(b * G + gi) * 2 + 1] = (float)(var < 0 ? 0 : var);
        }
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c && c < in->c; c++) {
                    int gi = c / cpg;
                    float m = stats[(b * G + gi) * 2], v = stats[(b * G + gi) * 2 + 1];
                    o->p[TI(o, b, y, x, c)] = ga[(u64)c < n ? c : 0] * (in->p[TI(in, b, y, x, c)] - m) / sqrtf(v + eps) + (bt ? bt[c] : 0);
                }
    if (j->dstate) fl_set(j->dstate, "_stats", stats, (u64)in->n * G * 2);
    free(stats);
}
/* estatísticas de batch: média e variância de todas as imagens do lote, gravadas no estado */
typedef struct { id k, st, srcs; } bsjob_t;
static void bs_run(void *a) {
    bsjob_t *x = a;
    u64 nimg = arr_n(x->srcs);
    u64 C = nimg ? img_c(arr_at(x->srcs, 0)) : 0;
    double *s = calloc(C ? C : 1, 8), *s2 = calloc(C ? C : 1, 8);
    u64 cnt = 0;
    for (u64 i = 0; i < nimg; i++) {
        tens_t t;
        if (!img_load(arr_at(x->srcs, i), 0, ~(u64)0, &t)) continue;
        for (u64 p = 0; p < (u64)t.n * t.h * t.w; p++)
            for (u64 c = 0; c < C && c < (u64)t.c; c++) { float v = t.p[p * (u64)t.c + c]; s[c] += v; s2[c] += (double)v * v; }
        cnt += (u64)t.n * t.h * t.w;
        tens_free(&t);
    }
    id dev = img_dev(arr_at(x->srcs, 0));
    id mb = BO(x->st, "_mean"), vb = BO(x->st, "_variance");
    if (!mb) { mb = mps_buf(dev, 0, C); SO(x->st, "_mean", mb); objc_release(mb); }
    if (!vb) { vb = mps_buf(dev, 0, C); SO(x->st, "_variance", vb); objc_release(vb); }
    float *m = buf_f(mb, 0, 0), *v = buf_f(vb, 0, 0);
    for (u64 c = 0; c < C; c++) { double mm = cnt ? s[c] / cnt : 0; m[c] = (float)mm; v[c] = (float)(cnt ? s2[c] / cnt - mm * mm : 0); }
    SU(x->st, "_hasstats", 1);
    SU(x->st, "_count", cnt);
    free(s); free(s2);
    objc_release(x->k); objc_release(x->st); objc_release(x->srcs); free(x);
}
static void bs_encb_st(id k, SEL c, id cb, id srcs, id st) {
    (void)c;
    if (!srcs || !st) return;
    bsjob_t *x = calloc(1, sizeof *x);
    x->k = objc_retain(k); x->st = objc_retain(st); x->srcs = objc_retain(srcs);
    mps_sched(cb, bs_run, x);
}
/* sem estado, a estatística vai para uma imagem 1x1 por canal (média e variância em dois canais por canal) */
static void bss_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) { (void)k; (void)nin; (void)st; *w = 1; *h = 1; *c = in[0].c * 2; }
static void bss_run(mjob_t *j) {
    tens_t *in = &j->in[0], *o = &j->out;
    for (int b = 0; b < o->n; b++)
        for (int c = 0; c < in->c && 2 * c + 1 < o->c; c++) {
            double s = 0, s2 = 0;
            u64 n = 0;
            for (int y = 0; y < in->h; y++) for (int x = 0; x < in->w; x++) { float v = in->p[TI(in, b, y, x, c)]; s += v; s2 += (double)v * v; n++; }
            double m = n ? s / n : 0;
            o->p[TI(o, b, 0, 0, 2 * c)] = (float)m;
            o->p[TI(o, b, 0, 0, 2 * c + 1)] = (float)(n ? s2 / n - m * m : 0);
        }
}
/* estado de batch norm: buffers de gama, beta, média, variância e os gradientes */
static id bns_buf(id s, const char *key, int fill_one) {
    id b = BO(s, key);
    if (b) return b;
    id k = BO(s, "batchNormalization");
    if (!k) return 0;
    u64 n = BU(k, "numberOfFeatureChannels");
    const float *src = 0;
    if (!strcmp(key, "_gamma")) src = fl_get(k, "_gamma", 0);
    else if (!strcmp(key, "_beta")) src = fl_get(k, "_beta", 0);
    else if (!strcmp(key, "_mean")) src = fl_get(k, "_mean", 0);
    else if (!strcmp(key, "_variance")) src = fl_get(k, "_var", 0);
    b = mps_buf(MSG0(id, k, "device"), src, n);
    if (fill_one && !src) { float *f = buf_f(b, 0, 0); for (u64 i = 0; i < n; i++) f[i] = 1; }
    SO(s, key, b);
    objc_release(b);
    return b;
}
static id bns_gamma(id s, SEL c) { (void)c; return bns_buf(s, "_gamma", 1); }
static id bns_beta(id s, SEL c) { (void)c; return bns_buf(s, "_beta", 0); }
static id bns_mean(id s, SEL c) { (void)c; return BU(s, "_hasstats") ? BO(s, "_mean") : bns_buf(s, "_mean", 0); }
static id bns_var(id s, SEL c) { (void)c; return BU(s, "_hasstats") ? BO(s, "_variance") : bns_buf(s, "_variance", 1); }
static id bns_ggamma(id s, SEL c) { (void)c; return BO(s, "_ggamma"); }
static id bns_gbeta(id s, SEL c) { (void)c; return BO(s, "_gbeta"); }
static void bns_reset(id s, SEL c) {
    (void)c;
    const char *ks[2] = {"_ggamma", "_gbeta"};
    for (int i = 0; i < 2; i++) { u64 n; float *f = buf_f(BO(s, ks[i]), 0, &n); if (f) memset(f, 0, n * 4); }
    SU(s, "_hasstats", 0);
}

/* ================================================================ softmax */
static void sm_run(mjob_t *j) {
    tens_t *in = &j->in[0], *o = &j->out;
    int lg = mps_isa(j->k, "MPSCNNLogSoftMax");
    geo_t g;
    geo_unary(j, &g);
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++) {
                int sy = (int)geo_y(&g, y, g.kh / 2), sx = (int)geo_x(&g, x, g.kw / 2);
                float mx = -3.4e38f;
                for (int c = 0; c < in->c; c++) { float v = tens_px(in, b, sy, sx, c, j->edge[0]); if (v > mx) mx = v; }
                double s = 0;
                for (int c = 0; c < in->c; c++) s += expf(tens_px(in, b, sy, sx, c, j->edge[0]) - mx);
                float ls = logf((float)s);
                for (int c = 0; c < o->c && c < in->c; c++) {
                    float v = tens_px(in, b, sy, sx, c, j->edge[0]) - mx;
                    o->p[TI(o, b, y, x, c)] = lg ? v - ls : expf(v) / (float)s;
                }
            }
}

/* ================================================================ upsampling */
static id hk_up(id s, SEL sel) {
    (void)sel;
    u64 sx = BU(s, "integerScaleFactorX"), sy = BU(s, "integerScaleFactorY");
    if (bg_has(s, mk("integerScaleFactorX"))) {
        if (!sx || !sy) return 0;
        SD(s, "scaleFactorX", (double)sx); SD(s, "scaleFactorY", (double)sy);
    }
    return s;
}
static void up_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    (void)nin; (void)st;
    *w = (int)(in[0].w * BD(k, "scaleFactorX") + 0.5);
    *h = (int)(in[0].h * BD(k, "scaleFactorY") + 0.5);
    *c = in[0].c;
}
float mps_bilin(const tens_t *t, int b, float fy, float fx, int c) {
    int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
    float ax = fx - x0, ay = fy - y0;
    float v00 = tens_px(t, b, y0, x0, c, 1), v01 = tens_px(t, b, y0, x0 + 1, c, 1);
    float v10 = tens_px(t, b, y0 + 1, x0, c, 1), v11 = tens_px(t, b, y0 + 1, x0 + 1, c, 1);
    return (v00 * (1 - ax) + v01 * ax) * (1 - ay) + (v10 * (1 - ax) + v11 * ax) * ay;
}
static float rs_coord(int x, int in, int out, int align) {
    if (align) return out > 1 ? (float)x * (in - 1) / (out - 1) : 0;
    float f = ((float)x + 0.5f) * in / out - 0.5f;
    return f < 0 ? 0 : f;
}
static void up_run(mjob_t *j) {
    tens_t *in = &j->in[0], *o = &j->out;
    int bil = mps_isa(j->k, "MPSCNNUpsamplingBilinear");
    int al = (int)(BU(j->k, "alignCorners") & 0xff);
    double fx = BD(j->k, "scaleFactorX"), fy = BD(j->k, "scaleFactorY");
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c && c < in->c; c++)
                    o->p[TI(o, b, y, x, c)] = bil ? mps_bilin(in, b, rs_coord(y, in->h, o->h, al), rs_coord(x, in->w, o->w, al), c)
                                                  : tens_px(in, b, (int)(y / fy), (int)(x / fx), c, 1);
}

/* ================================================================ aritmética e comparação */
static void ar_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    (void)k; (void)st;
    *w = in[0].w; *h = in[0].h; *c = in[0].c;
    if (nin > 1) { if (in[1].w > *w) *w = in[1].w; if (in[1].h > *h) *h = in[1].h; if (in[1].c > *c) *c = in[1].c; }
}
/* posição com broadcast: dimensão 1 repete */
static float bc(const tens_t *t, int b, int y, int x, int c, u64 sx, u64 sy, u64 sc) {
    int yy = t->h == 1 ? 0 : (int)(y * sy), xx = t->w == 1 ? 0 : (int)(x * sx), cc = t->c == 1 ? 0 : (int)(c * sc);
    int bb = t->n == 1 ? 0 : b;
    return tens_px(t, bb, yy, xx, cc, 1);
}
static int ar_op(id k) {
    if (mps_isa(k, "MPSCNNAdd")) return 0;
    if (mps_isa(k, "MPSCNNSubtract")) return 1;
    if (mps_isa(k, "MPSCNNMultiply")) return 2;
    if (mps_isa(k, "MPSCNNDivide")) return 3;
    if (mps_isa(k, "MPSNNCompare")) return 4;
    return 0;
}
static void ar_run(mjob_t *j) {
    id k = j->k;
    tens_t *a = &j->in[0], *bt = &j->in[1], *o = &j->out;
    float ps = BF(k, "primaryScale"), ss = BF(k, "secondaryScale"), bias = BF(k, "bias");
    float mn = BF(k, "minimumValue"), mx = BF(k, "maximumValue");
    u64 pcs = BU(k, "primaryStrideInFeatureChannels"), scs = BU(k, "secondaryStrideInFeatureChannels");
    int op = ar_op(k);
    int ct = (int)BU(k, "comparisonType");
    float thr = BF(k, "threshold");
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c; c++) {
                    float va = ps * bc(a, b, y, x, c, j->sx[0], j->sy[0], pcs);
                    float vb = ss * bc(bt, b, y, x, c, j->sx[1], j->sy[1], scs);
                    float r;
                    if (op == 4) {
                        float d = va - vb;
                        switch (ct) {
                        case 0: r = fabsf(d) <= thr; break;
                        case 1: r = fabsf(d) > thr; break;
                        case 2: r = va < vb; break;
                        case 3: r = va <= vb; break;
                        case 4: r = va > vb; break;
                        default: r = va >= vb; break;
                        }
                    } else {
                        r = op == 0 ? va + vb : op == 1 ? va - vb : op == 2 ? va * vb : va / vb;
                        r += bias;
                        if (r < mn) r = mn;
                        if (r > mx) r = mx;
                    }
                    o->p[TI(o, b, y, x, c)] = r;
                }
}
/* encode com estado de gradiente (MPSCNNArithmetic) */
static void ar_enc_st(id k, SEL c, id cb, id a, id b, id st, id dst) {
    (void)c;
    if (st) { SO(st, "_fwd", k); SO(st, "_s0", a); SO(st, "_s1", b); SO(st, "_dst", dst); SU(st, "_nsrc", 2); }
    mps_encode_binary(k, cb, a, b, st, dst);
}
static void ar_encb_st(id k, SEL c, id cb, id as, id bs, id sts, id ds) {
    for (u64 i = 0; i < arr_n(as) && i < arr_n(ds); i++) ar_enc_st(k, c, cb, arr_at(as, i), arr_at(bs, i), arr_at(sts, i), arr_at(ds, i));
}

/* ================================================================ dropout */
float mps_drop_mask(id k, int b, int y, int x, int c) {
    float keep = BF(k, "keepProbability");
    mtl_size_t ms;
    bg_get_b(k, mk("maskStrideInPixels"), &ms, sizeof ms);
    u64 st = BU(k, "seed") * 0x100000001b3ull + (u64)b * 0x9e3779b1ull;
    st ^= (u64)(ms.w ? x : 0) * 0x85ebca6bull + (u64)(ms.h ? y : 0) * 0xc2b2ae35ull + (u64)(ms.d ? c : 0) * 0x27d4eb2full;
    if (!ms.w && !ms.h && !ms.d) st ^= (u64)x * 0x85ebca6bull + (u64)y * 0xc2b2ae35ull + (u64)c * 0x27d4eb2full;
    float r = mps_rand01(&st);
    return r < keep ? 1.0f / (keep > 0 ? keep : 1) : 0;
}
static id hk_dropout(id s, SEL sel) {
    (void)sel;
    float kp = BF(s, "keepProbability");
    if (bg_has(s, mk("keepProbability")) && (kp <= 0 || kp > 1)) return 0;
    if (!bg_has(s, mk("maskStrideInPixels"))) { mtl_size_t m = {1, 1, 1}; bg_set_b(s, mk("maskStrideInPixels"), &m, sizeof m); }
    return s;
}
static void drop_run(mjob_t *j) {
    tens_t *in = &j->in[0], *o = &j->out;
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c && c < in->c; c++)
                    o->p[TI(o, b, y, x, c)] = tens_px(in, b, y, x, c, 0) * mps_drop_mask(j->k, b, y, x, c);
}

/* ================================================================ operações de MPSNN */
static void same_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) { (void)k; (void)nin; (void)st; *w = in[0].w; *h = in[0].h; *c = in[0].c; }
/* pad */
static id hk_pad(id s, SEL sel) {
    (void)sel;
    id fv = BO(s, "fillValueArray");
    if (fv) { u64 n = MSG0(u64, fv, "length") / 4; fl_set(s, "_fill", MSG0(const float *, fv, "bytes"), n); }
    return s;
}
static void pad_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    (void)nin; (void)st;
    mtl_size_t b, a;
    bg_get_b(k, mk("paddingSizeBefore"), &b, sizeof b);
    bg_get_b(k, mk("paddingSizeAfter"), &a, sizeof a);
    *w = in[0].w + (int)b.w + (int)a.w;
    *h = in[0].h + (int)b.h + (int)a.h;
    *c = in[0].c + (int)b.d + (int)a.d;
}
static void pad_run(mjob_t *j) {
    id k = j->k;
    tens_t *in = &j->in[0], *o = &j->out;
    mtl_size_t bf;
    bg_get_b(k, mk("paddingSizeBefore"), &bf, sizeof bf);
    u64 nf;
    const float *fill = fl_get(k, "_fill", &nf);
    float fv = BF(k, "fillValue");
    u64 em = BU(k, "edgeMode");
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c; c++) {
                    int sy = y - (int)bf.h, sx = x - (int)bf.w, sc = c - (int)bf.d;
                    int out = sy < 0 || sx < 0 || sy >= in->h || sx >= in->w || sc < 0 || sc >= in->c;
                    float v;
                    if (!out) v = in->p[TI(in, b, sy, sx, sc)];
                    else if ((em == 1 || em == 2 || em == 3) && sc >= 0 && sc < in->c) v = tens_px(in, b, sy, sx, sc, em);
                    else v = fill && (u64)c < nf ? fill[c] : (em == 0 ? fv : fv);
                    o->p[TI(o, b, y, x, c)] = v;
                }
}
/* reshape: os elementos na ordem altura, largura, canal */
static void rsh_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    (void)nin; (void)st;
    *w = bg_has(k, mk("_rw")) ? (int)BU(k, "_rw") : in[0].w;
    *h = bg_has(k, mk("_rh")) ? (int)BU(k, "_rh") : in[0].h;
    *c = bg_has(k, mk("_rc")) ? (int)BU(k, "_rc") : in[0].c;
}
static void rsh_run(mjob_t *j) {
    tens_t *in = &j->in[0], *o = &j->out;
    u64 per_in = (u64)in->h * in->w * in->c, per_out = (u64)o->h * o->w * o->c;
    for (int b = 0; b < o->n && b < in->n; b++)
        for (u64 i = 0; i < per_out && i < per_in; i++) o->p[b * per_out + i] = in->p[b * per_in + i];
}
static id rsh_enc_ret(id k, SEL c, id cb, id src, u64 w, u64 h, u64 ch) {
    (void)c;
    if (!src || w * h * ch != img_w(src) * img_h(src) * img_c(src)) return 0;
    SU(k, "_rw", w); SU(k, "_rh", h); SU(k, "_rc", ch);
    id s[1] = {src};
    id d = mps_dst_for(k, cb, s, 1, 0);
    if (!d) return 0;
    mps_encode_unary(k, cb, src, 0, d);
    return objc_autorelease(d);
}
static id rsh_enc_ret_st(id k, SEL c, id cb, id src, id *outst, BOOL temp, u64 w, u64 h, u64 ch) {
    (void)temp;
    id d = rsh_enc_ret(k, c, cb, src, w, h, ch);
    if (outst) { id s[1] = {src}; id r = d ? st_make(k, s, 1, d) : 0; *outst = r ? objc_autorelease(r) : 0; }
    return d;
}
static id rsh_encb_ret(id k, SEL c, id cb, id srcs, u64 w, u64 h, u64 ch) {
    id a = mps_arr();
    for (u64 i = 0; i < arr_n(srcs); i++) { id d = rsh_enc_ret(k, c, cb, arr_at(srcs, i), w, h, ch); if (d) MSG(void, a, "addObject:", d); }
    return objc_autorelease(a);
}
static id rsh_encb_ret_st(id k, SEL c, id cb, id srcs, id *outst, BOOL temp, u64 w, u64 h, u64 ch) {
    id a = mps_arr(), sa = outst ? mps_arr() : 0;
    for (u64 i = 0; i < arr_n(srcs); i++) {
        id st = 0;
        id d = rsh_enc_ret_st(k, c, cb, arr_at(srcs, i), sa ? &st : 0, temp, w, h, ch);
        if (d) MSG(void, a, "addObject:", d);
        if (st) MSG(void, sa, "addObject:", st);
    }
    if (outst) *outst = objc_autorelease(sa);
    return objc_autorelease(a);
}
/* slice: cópia a partir do offset e do sourceFeatureChannelOffset; o tamanho vem do destino */
static void slice_run(mjob_t *j) {
    tens_t *in = &j->in[0], *o = &j->out;
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c; c++)
                    o->p[TI(o, b, y, x, c)] = tens_px(in, b, y + (int)j->off[0].y, x + (int)j->off[0].x, c, 0);
}
/* resize bilinear */
static void rsz_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    (void)nin; (void)st;
    *w = (int)BU(k, "resizeWidth"); *h = (int)BU(k, "resizeHeight"); *c = in[0].c;
}
static void rsz_run(mjob_t *j) {
    tens_t *in = &j->in[0], *o = &j->out;
    int al = (int)(BU(j->k, "alignCorners") & 0xff);
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c && c < in->c; c++)
                    o->p[TI(o, b, y, x, c)] = mps_bilin(in, b, rs_coord(y, in->h, o->h, al), rs_coord(x, in->w, o->w, al), c);
}
static id hk_rsz(id s, SEL sel) {
    if (strstr(sel, "resizeWidth:") && (!BU(s, "resizeWidth") || !BU(s, "resizeHeight"))) return 0;
    return s;
}
/* crop and resize: uma imagem de saída por região (coordenadas normalizadas; origin.z é a imagem de origem) */
static id hk_crop(id s, SEL sel) {
    if (!strstr(sel, "regions:")) return s;
    u64 n = BU(s, "numberOfRegions");
    const mps_region_t *r = (const mps_region_t *)BU(s, "regions");
    if (!n || !r || !BU(s, "resizeWidth") || !BU(s, "resizeHeight")) return 0;
    id d = mps_nsdata(r, n * sizeof *r);
    SO(s, "_regions", d);
    SU(s, "regions", (u64)MSG0(const void *, d, "bytes"));
    return s;
}
static void crop_run(mjob_t *j) {
    tens_t *in = &j->in[0], *o = &j->out;
    u64 n = BU(j->k, "numberOfRegions");
    id rd = BO(j->k, "_regions");
    const mps_region_t *r = rd ? MSG0(const mps_region_t *, rd, "bytes") : 0;
    if (!r) return;
    for (int b = 0; b < o->n && (u64)b < n; b++) {
        int sb = (int)r[b].z;
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++) {
                float fy = (float)((r[b].y + (o->h > 1 ? r[b].h * y / (o->h - 1) : r[b].h * 0.5)) * (in->h - 1));
                float fx = (float)((r[b].x + (o->w > 1 ? r[b].w * x / (o->w - 1) : r[b].w * 0.5)) * (in->w - 1));
                for (int c = 0; c < o->c && c < in->c; c++) o->p[TI(o, b, y, x, c)] = mps_bilin(in, sb, fy, fx, c);
            }
    }
}
static id crop_dst_desc_fix(id k, id cb, id src) {
    id d = img_desc(img_fmt(src) == 4 ? 4 : 3, BU(k, "resizeWidth"), BU(k, "resizeHeight"), img_c(src), BU(k, "numberOfRegions"));
    return img_new_like(mps_cb_dev(cb), d);
}
static id crop_enc_ret(id k, SEL c, id cb, id src) {
    (void)c;
    if (!src) return 0;
    id d = crop_dst_desc_fix(k, cb, src);
    if (!d) return 0;
    mps_encode_unary(k, cb, src, 0, d);
    return objc_autorelease(d);
}
/* grid sample */
static void gs_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) { (void)k; (void)st; *w = nin > 1 ? in[1].w : in[0].w; *h = nin > 1 ? in[1].h : in[0].h; *c = in[0].c; }
static void gs_run(mjob_t *j) {
    tens_t *in = &j->in[0], *g = &j->in[1], *o = &j->out;
    int pix = (int)(BU(j->k, "useGridValueAsInputCoordinate") & 0xff);
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++) {
                float gx = tens_px(g, g->n == 1 ? 0 : b, y, x, 0, 1), gy = tens_px(g, g->n == 1 ? 0 : b, y, x, 1, 1);
                float fx = pix ? gx : ((gx + 1) * in->w - 1) * 0.5f, fy = pix ? gy : ((gy + 1) * in->h - 1) * 0.5f;
                int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
                float ax = fx - x0, ay = fy - y0;
                for (int c = 0; c < o->c && c < in->c; c++) {
                    float v = (tens_px(in, b, y0, x0, c, 0) * (1 - ax) + tens_px(in, b, y0, x0 + 1, c, 0) * ax) * (1 - ay) +
                              (tens_px(in, b, y0 + 1, x0, c, 0) * (1 - ax) + tens_px(in, b, y0 + 1, x0 + 1, c, 0) * ax) * ay;
                    o->p[TI(o, b, y, x, c)] = v;
                }
            }
}
/* correlação local */
static void lc_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    (void)nin; (void)st;
    *w = in[0].w; *h = in[0].h;
    *c = (int)((2 * BU(k, "windowInX") + 1) * (2 * BU(k, "windowInY") + 1));
}
static void lc_run(mjob_t *j) {
    tens_t *a = &j->in[0], *bb = &j->in[1], *o = &j->out;
    int wx = (int)BU(j->k, "windowInX"), wy = (int)BU(j->k, "windowInY"), sx = (int)BU(j->k, "strideInX"), sy = (int)BU(j->k, "strideInY");
    if (sx < 1) sx = 1;
    if (sy < 1) sy = 1;
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++) {
                int oc = 0;
                for (int dy = -wy; dy <= wy; dy++)
                    for (int dx = -wx; dx <= wx; dx++, oc++) {
                        double s = 0;
                        for (int c = 0; c < a->c; c++) s += (double)tens_px(a, b, y, x, c, 0) * tens_px(bb, b, y + dy * sy, x + dx * sx, c, 0);
                        if (oc < o->c) o->p[TI(o, b, y, x, oc)] = (float)(a->c ? s / a->c : 0);
                    }
            }
}
/* matriz de Gram: 1x1 com C*C canais */
static void gram_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) { (void)k; (void)nin; (void)st; *w = 1; *h = 1; *c = in[0].c * in[0].c; }
static void gram_run(mjob_t *j) {
    tens_t *in = &j->in[0], *o = &j->out;
    float al = BF(j->k, "alpha");
    int C = in->c;
    for (int b = 0; b < o->n; b++)
        for (int p = 0; p < C; p++)
            for (int q = 0; q < C; q++) {
                double s = 0;
                for (int y = 0; y < in->h; y++) for (int x = 0; x < in->w; x++) s += (double)in->p[TI(in, b, y, x, p)] * in->p[TI(in, b, y, x, q)];
                if (p * C + q < o->c) o->p[TI(o, b, 0, 0, p * C + q)] = (float)(al * s);
            }
}
/* reduções */
enum { RD_MIN, RD_MAX, RD_MEAN, RD_SUM, RD_AMAX, RD_AMIN };
typedef struct { const char *cls; int axis, op; } rd_t;   /* axis 0 linha (x), 1 coluna (y), 2 canal */
static const rd_t RD[] = {
    {"MPSNNReduceRowMin", 0, RD_MIN}, {"MPSNNReduceRowMax", 0, RD_MAX}, {"MPSNNReduceRowMean", 0, RD_MEAN}, {"MPSNNReduceRowSum", 0, RD_SUM},
    {"MPSNNReduceColumnMin", 1, RD_MIN}, {"MPSNNReduceColumnMax", 1, RD_MAX}, {"MPSNNReduceColumnMean", 1, RD_MEAN}, {"MPSNNReduceColumnSum", 1, RD_SUM},
    {"MPSNNReduceFeatureChannelsMin", 2, RD_MIN}, {"MPSNNReduceFeatureChannelsMax", 2, RD_MAX}, {"MPSNNReduceFeatureChannelsMean", 2, RD_MEAN},
    {"MPSNNReduceFeatureChannelsSum", 2, RD_SUM}, {"MPSNNReduceFeatureChannelsArgumentMax", 2, RD_AMAX},
    {"MPSNNReduceFeatureChannelsArgumentMin", 2, RD_AMIN}, {0, 0, 0}};
static const rd_t *rd_of(id k) { for (int i = 0; RD[i].cls; i++) if (mps_isa(k, RD[i].cls)) return &RD[i]; return 0; }
static void rd_region(id k, const tens_t *in, int *x0, int *y0, int *x1, int *y1) {
    mtl_region_t r;
    bg_get_b(k, mk("clipRectSource"), &r, sizeof r);
    *x0 = 0; *y0 = 0; *x1 = in->w; *y1 = in->h;
    if (r.w != NOCLIP) { *x0 = (int)r.x; *x1 = (int)(r.x + r.w); }
    if (r.h != NOCLIP) { *y0 = (int)r.y; *y1 = (int)(r.y + r.h); }
    if (*x1 > in->w) *x1 = in->w;
    if (*y1 > in->h) *y1 = in->h;
}
static void rd_shape(id k, const tens_t *in, int nin, id st, int *w, int *h, int *c) {
    (void)nin; (void)st;
    const rd_t *r = rd_of(k);
    int x0, y0, x1, y1;
    rd_region(k, in, &x0, &y0, &x1, &y1);
    *w = x1 - x0; *h = y1 - y0; *c = in[0].c;
    if (r && r->axis == 0) *w = 1;
    if (r && r->axis == 1) *h = 1;
    if ((r && r->axis == 2) || mps_isa(k, "MPSNNReduceBinary")) *c = 1;
}
static void rd_run(mjob_t *j) {
    const rd_t *r = rd_of(j->k);
    tens_t *in = &j->in[0], *o = &j->out;
    if (!r) return;
    int x0, y0, x1, y1;
    rd_region(j->k, in, &x0, &y0, &x1, &y1);
    float wgt = r->op == RD_SUM && r->axis == 2 ? BF(j->k, "weight") : 1;
    int nX = r->axis == 0 ? x1 - x0 : 1, nY = r->axis == 1 ? y1 - y0 : 1, nC = r->axis == 2 ? in->c : 1;
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++)
                for (int c = 0; c < o->c; c++) {
                    double acc = r->op == RD_MIN || r->op == RD_AMIN ? 3.4e38 : r->op == RD_MAX || r->op == RD_AMAX ? -3.4e38 : 0;
                    int arg = 0, idx = 0;
                    for (int qy = 0; qy < nY; qy++)
                        for (int qx = 0; qx < nX; qx++)
                            for (int qc = 0; qc < nC; qc++, idx++) {
                                int sy = r->axis == 1 ? y0 + qy : y0 + y, sx = r->axis == 0 ? x0 + qx : x0 + x, sc = r->axis == 2 ? qc : c;
                                float v = tens_px(in, b, sy, sx, sc, 0);
                                if (r->op == RD_MIN || r->op == RD_AMIN) { if (v < acc) { acc = v; arg = idx; } }
                                else if (r->op == RD_MAX || r->op == RD_AMAX) { if (v > acc) { acc = v; arg = idx; } }
                                else acc += v;
                            }
                    int n = nX * nY * nC;
                    float res = r->op == RD_MEAN ? (float)(acc / (n ? n : 1)) : r->op == RD_AMAX || r->op == RD_AMIN ? (float)arg : (float)acc * wgt;
                    o->p[TI(o, b, y, x, c)] = res;
                }
}
/* reduções binárias: canais ponderados pela segunda imagem */
static void rdw_run(mjob_t *j) {
    tens_t *a = &j->in[0], *wt = &j->in[1], *o = &j->out;
    int mean = mps_isa(j->k, "MPSNNReduceFeatureChannelsAndWeightsMean");
    int nz = (int)(BU(j->k, "doWeightedSumByNonZeroWeights") & 0xff);
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++) {
                double s = 0;
                int cnt = 0;
                for (int c = 0; c < a->c; c++) {
                    float w = bc(wt, b, y, x, c, 1, 1, 1);
                    s += (double)tens_px(a, b, y, x, c, 0) * w;
                    if (w != 0) cnt++;
                }
                float r = mean ? (float)(a->c ? s / a->c : 0) : (nz ? (float)(cnt ? s / cnt : 0) : (float)s);
                o->p[TI(o, b, y, x, 0)] = r;
            }
}

/* ================================================================ registro */
#define OPD(nome, k, sh, rn, ms) static const mps_op_t nome = {k, sh, rn, ms};
OPD(OP_NEURON, OPK_UNARY, same_shape, neuron_run, st_make)
OPD(OP_CONV, OPK_UNARY, conv_shape, conv_run, st_make)
OPD(OP_CONVT, OPK_UNARY, convt_shape, convt_run, st_make)
OPD(OP_POOL, OPK_UNARY, pool_shape, pool_run, st_make)
OPD(OP_NORM, OPK_UNARY, same_shape, norm_run, st_make)
OPD(OP_BN, OPK_UNARY, bn_shape, bn_run, st_make)
OPD(OP_BNS, OPK_UNARY, bss_shape, bss_run, 0)
OPD(OP_IG, OPK_UNARY, same_shape, ig_run, st_make)
OPD(OP_SM, OPK_UNARY, same_shape, sm_run, st_make)
OPD(OP_UP, OPK_UNARY, up_shape, up_run, st_make)
OPD(OP_AR, OPK_BINARY, ar_shape, ar_run, st_make)
OPD(OP_DROP, OPK_UNARY, same_shape, drop_run, st_make)
OPD(OP_PAD, OPK_UNARY, pad_shape, pad_run, st_make)
OPD(OP_RSH, OPK_UNARY, rsh_shape, rsh_run, st_make)
OPD(OP_SLICE, OPK_UNARY, same_shape, slice_run, st_make)
OPD(OP_RSZ, OPK_UNARY, rsz_shape, rsz_run, st_make)
OPD(OP_CROP, OPK_UNARY, rsz_shape, crop_run, st_make)
OPD(OP_GS, OPK_BINARY, gs_shape, gs_run, st_make)
OPD(OP_LC, OPK_BINARY, lc_shape, lc_run, st_make)
OPD(OP_GRAM, OPK_UNARY, gram_shape, gram_run, st_make)
OPD(OP_RD, OPK_UNARY, rd_shape, rd_run, st_make)
OPD(OP_RDW, OPK_BINARY, rd_shape, rdw_run, st_make)
#define A(cls, sel, f) do { cx_class_t *_k = mps_cls(cls); if (_k) cx_add_method(_k, sel, (void *)(f)); } while (0)
void cx_mps_onda14_ops_init(void) {
    mps_hook("MPSNNNeuronDescriptor", hk_neudesc);
    mps_hook("MPSCNNNeuron", hk_neuron);
    mps_op("MPSCNNNeuron", &OP_NEURON);
    mps_hook("MPSCNNConvolutionDescriptor", hk_convdesc);
    mps_hook("MPSCNNDepthWiseConvolutionDescriptor", hk_dwdesc);
    A("MPSCNNConvolutionDescriptor", "setNeuronType:parameterA:parameterB:", cd_set_neuron);
    A("MPSCNNConvolutionDescriptor", "neuronType", cd_ntype);
    A("MPSCNNConvolutionDescriptor", "neuronParameterA", cd_na);
    A("MPSCNNConvolutionDescriptor", "neuronParameterB", cd_nb);
    A("MPSCNNConvolutionDescriptor", "setNeuronToPReLUWithParametersA:", cd_prelu);
    A("MPSCNNConvolutionDescriptor", "setBatchNormalizationParametersForInferenceWithMean:variance:gamma:beta:epsilon:", cd_bn);
    mps_hook("MPSCNNConvolution", hk_conv);
    mps_hook("MPSCNNConvolutionTranspose", hk_conv);
    mps_hook("MPSCNNBinaryConvolution", hk_conv);
    mps_op("MPSCNNConvolution", &OP_CONV);
    mps_op("MPSCNNBinaryConvolution", &OP_CONV);
    mps_op("MPSCNNConvolutionTranspose", &OP_CONVT);
    const char *cv[2] = {"MPSCNNConvolution", "MPSCNNConvolutionTranspose"};
    for (int i = 0; i < 2; i++) {
        A(cv[i], "reloadWeightsAndBiasesFromDataSource", conv_reload);
        A(cv[i], "reloadWeightsAndBiasesWithCommandBuffer:state:", conv_reload_st);
        A(cv[i], "exportWeightsAndBiasesWithCommandBuffer:resultStateCanBeTemporary:", conv_export);
    }
    A("MPSCNNConvolution", "reloadWeightsAndBiasesWithDataSource:", conv_reload_ds);
    const char *ct = "MPSCNNConvolutionTranspose";
    A(ct, "encodeToCommandBuffer:sourceImage:convolutionGradientState:", ct_enc_ret);
    A(ct, "encodeToCommandBuffer:sourceImage:convolutionGradientState:destinationImage:", ct_enc);
    A(ct, "encodeBatchToCommandBuffer:sourceImages:convolutionGradientStates:", ct_encb_ret);
    A(ct, "encodeBatchToCommandBuffer:sourceImages:convolutionGradientStates:destinationImages:", ct_encb);
    A(ct, "encodeToCommandBuffer:sourceImage:convolutionGradientState:destinationState:destinationStateIsTemporary:", ct_enc_ret_st);
    A(ct, "encodeBatchToCommandBuffer:sourceImages:convolutionGradientStates:destinationStates:destinationStateIsTemporary:", ct_encb_ret_st);
    mps_hook("MPSCNNConvolutionWeightsAndBiasesState", hk_wbstate);
    mps_op("MPSCNNPooling", &OP_POOL);
    mps_op("MPSCNNSpatialNormalization", &OP_NORM);
    mps_op("MPSCNNLocalContrastNormalization", &OP_NORM);
    mps_op("MPSCNNCrossChannelNormalization", &OP_NORM);
    mps_hook("MPSCNNBatchNormalization", hk_bn);
    mps_op("MPSCNNBatchNormalization", &OP_BN);
    A("MPSCNNBatchNormalization", "encodeToCommandBuffer:sourceImage:batchNormalizationState:destinationImage:", bn_enc_st);
    A("MPSCNNBatchNormalization", "encodeBatchToCommandBuffer:sourceImages:batchNormalizationState:destinationImages:", bn_encb_st);
    A("MPSCNNBatchNormalization", "reloadDataSource:", bn_reload_ds);
    A("MPSCNNBatchNormalization", "reloadGammaAndBetaFromDataSource", bn_reload);
    A("MPSCNNBatchNormalization", "reloadMeanAndVarianceFromDataSource", bn_reload);
    A("MPSCNNBatchNormalization", "reloadGammaAndBetaWithCommandBuffer:gammaAndBetaState:", bn_reload_gb);
    A("MPSCNNBatchNormalization", "reloadMeanAndVarianceWithCommandBuffer:meanAndVarianceState:", bn_reload_mv);
    mps_op("MPSCNNBatchNormalizationStatistics", &OP_BNS);
    A("MPSCNNBatchNormalizationStatistics", "encodeBatchToCommandBuffer:sourceImages:batchNormalizationState:", bs_encb_st);
    const char *bns = "MPSCNNBatchNormalizationState";
    A(bns, "gamma", bns_gamma); A(bns, "beta", bns_beta); A(bns, "mean", bns_mean); A(bns, "variance", bns_var);
    A(bns, "gradientForGamma", bns_ggamma); A(bns, "gradientForBeta", bns_gbeta); A(bns, "reset", bns_reset);
    mps_hook("MPSCNNNormalizationGammaAndBetaState", hk_gbstate);
    mps_hook("MPSCNNNormalizationMeanAndVarianceState", hk_gbstate);
    mps_hook("MPSCNNInstanceNormalization", hk_in);
    mps_hook("MPSCNNGroupNormalization", hk_gn);
    mps_op("MPSCNNInstanceNormalization", &OP_IG);
    mps_op("MPSCNNGroupNormalization", &OP_IG);
    A("MPSCNNInstanceNormalization", "reloadDataSource:", in_reload_ds);
    A("MPSCNNInstanceNormalization", "reloadGammaAndBetaFromDataSource", in_reload);
    A("MPSCNNInstanceNormalization", "reloadGammaAndBetaWithCommandBuffer:gammaAndBetaState:", bn_reload_gb);
    A("MPSCNNGroupNormalization", "reloadGammaAndBetaFromDataSource", in_reload);
    A("MPSCNNGroupNormalization", "reloadGammaAndBetaWithCommandBuffer:gammaAndBetaState:", bn_reload_gb);
    mps_op("MPSCNNSoftMax", &OP_SM);
    mps_op("MPSCNNLogSoftMax", &OP_SM);
    mps_hook("MPSCNNUpsampling", hk_up);
    mps_op("MPSCNNUpsampling", &OP_UP);
    mps_op("MPSCNNArithmetic", &OP_AR);
    A("MPSCNNArithmetic", "encodeToCommandBuffer:primaryImage:secondaryImage:destinationState:destinationImage:", ar_enc_st);
    A("MPSCNNArithmetic", "encodeBatchToCommandBuffer:primaryImages:secondaryImages:destinationStates:destinationImages:", ar_encb_st);
    mps_hook("MPSCNNDropout", hk_dropout);
    mps_op("MPSCNNDropout", &OP_DROP);
    mps_hook("MPSNNPad", hk_pad);
    mps_op("MPSNNPad", &OP_PAD);
    mps_op("MPSNNReshape", &OP_RSH);
    A("MPSNNReshape", "encodeToCommandBuffer:sourceImage:reshapedWidth:reshapedHeight:reshapedFeatureChannels:", rsh_enc_ret);
    A("MPSNNReshape", "encodeToCommandBuffer:sourceImage:destinationState:destinationStateIsTemporary:reshapedWidth:reshapedHeight:reshapedFeatureChannels:", rsh_enc_ret_st);
    A("MPSNNReshape", "encodeBatchToCommandBuffer:sourceImages:reshapedWidth:reshapedHeight:reshapedFeatureChannels:", rsh_encb_ret);
    A("MPSNNReshape", "encodeBatchToCommandBuffer:sourceImages:destinationStates:destinationStateIsTemporary:reshapedWidth:reshapedHeight:reshapedFeatureChannels:", rsh_encb_ret_st);
    mps_op("MPSNNSlice", &OP_SLICE);
    mps_hook("MPSNNResizeBilinear", hk_rsz);
    mps_op("MPSNNResizeBilinear", &OP_RSZ);
    mps_hook("MPSNNCropAndResizeBilinear", hk_crop);
    mps_op("MPSNNCropAndResizeBilinear", &OP_CROP);
    A("MPSNNCropAndResizeBilinear", "encodeToCommandBuffer:sourceImage:", crop_enc_ret);
    mps_op("MPSNNGridSample", &OP_GS);
    mps_op("MPSNNLocalCorrelation", &OP_LC);
    mps_op("MPSNNGramMatrixCalculation", &OP_GRAM);
    mps_op("MPSNNReduceUnary", &OP_RD);
    mps_op("MPSNNReduceFeatureChannelsAndWeightsMean", &OP_RDW);
    mps_op("MPSNNReduceFeatureChannelsAndWeightsSum", &OP_RDW);
}
