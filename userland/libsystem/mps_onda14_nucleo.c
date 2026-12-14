/* mOS libSystem — MetalPerformanceShaders (onda 14): núcleo.
 *
 *  - a bolsa de propriedades (um objeto associado com as chaves gravadas) e os getters/setters genéricos, um por tipo
 *    do header, registrados a partir da tabela mps_onda14_tab.inc (gerada dos @interface do MacOSX.sdk: nome, super,
 *    propriedades e os inits/fábricas com os tipos e os nomes dos parâmetros). Um init genérico grava cada argumento
 *    na chave com o nome do parâmetro e chama o gancho da classe (mps_hook), que valida e deriva o resto;
 *  - MPSImage/MPSTemporaryImage/MPSImageDescriptor (as classes do classes_corpus.c ganham o comportamento): textura
 *    2D ou 2DArray no formato do canal (Unorm8/Unorm16/Float16/Float32), 4 canais por fatia, readBytes/writeBytes nos
 *    dois layouts (HxWxC e CxHxW), batchRepresentation, subImageWithFeatureChannelRange:, resourceSize;
 *  - a leitura e a escrita das imagens como tensores NHWC em float (img_load/img_store), com deslocamento de canal e
 *    clipRect do destino;
 *  - a execução na ordem do command buffer (mps_sched) e o encode genérico dos kernels unários, binários, de gradiente
 *    e múltiplos: o destino que o kernel devolve vem da política de padding (MPSNNDefaultPadding: centrado, resto em
 *    cima/à esquerda, tamanho "same"), como no macOS.
 * Registro: cx_mps_onda14_init (depois do cx_corpus_classes_init e do cx_metal_init).
 */
#include "mps_onda14.h"

extern char _NSConcreteGlobalBlock[];
void cx_metal_init(void);
id MTLCreateSystemDefaultDevice(void);

/* ================================================================ bolsa */
typedef struct { const char *k; char t; mv_t v; } bent_t;
typedef struct { cx_class_t *isa; bent_t *e; int n, cap; } bolsa_t;
cx_class_t MOSMPSBolsa_c __asm__("OBJC_CLASS_$_MOSMPSBolsa");
cx_class_t MOSMPSBolsa_m __asm__("OBJC_METACLASS_$_MOSMPSBolsa");
static char k_bolsa;

const char *mk(const char *s) { return sel_registerName(s); }
static bolsa_t *bolsa(id o, int make) {
    if (!o) return 0;
    bolsa_t *b = (bolsa_t *)objc_getAssociatedObject(o, &k_bolsa);
    if (!b && make) {
        b = (bolsa_t *)cx_alloc_instance(&MOSMPSBolsa_c);
        objc_setAssociatedObject(o, &k_bolsa, (id)b, 1);
        objc_release((id)b);
    }
    return b;
}
static void ent_drop(bent_t *e) {
    if (e->t == 'o' && e->v.o) objc_release(e->v.o);
    else if (e->t == 'K' && e->v.o) _Block_release(e->v.o);
    e->v.o = 0;
}
static void bolsa_dealloc(id s, SEL c) {
    (void)c;
    bolsa_t *b = (bolsa_t *)s;
    for (int i = 0; i < b->n; i++) ent_drop(&b->e[i]);
    free(b->e);
    b->e = 0;
    b->n = 0;
    IMP sup = cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));
    if (sup) sup(s, sel_registerName("dealloc"));
}
static bent_t *bfind(bolsa_t *b, const char *k) {
    if (!b) return 0;
    for (int i = 0; i < b->n; i++) if (b->e[i].k == k) return &b->e[i];
    return 0;
}

/* valores padrão documentados, procurados pela cadeia de classes quando a chave não foi gravada */
typedef struct { const char *cls, *key; char t; double v; } dflt_t;
static const dflt_t DFLT[] = {
    {"MPSCNNKernel", "strideInPixelsX", 'Q', 1}, {"MPSCNNKernel", "strideInPixelsY", 'Q', 1},
    {"MPSCNNKernel", "dilationRateX", 'Q', 1}, {"MPSCNNKernel", "dilationRateY", 'Q', 1},
    {"MPSCNNKernel", "kernelWidth", 'Q', 1}, {"MPSCNNKernel", "kernelHeight", 'Q', 1},
    {"MPSCNNKernel", "sourceFeatureChannelMaxCount", 'Q', -1},
    {"MPSCNNBinaryKernel", "primaryStrideInPixelsX", 'Q', 1}, {"MPSCNNBinaryKernel", "primaryStrideInPixelsY", 'Q', 1},
    {"MPSCNNBinaryKernel", "secondaryStrideInPixelsX", 'Q', 1}, {"MPSCNNBinaryKernel", "secondaryStrideInPixelsY", 'Q', 1},
    {"MPSCNNBinaryKernel", "primaryDilationRateX", 'Q', 1}, {"MPSCNNBinaryKernel", "primaryDilationRateY", 'Q', 1},
    {"MPSCNNBinaryKernel", "secondaryDilationRateX", 'Q', 1}, {"MPSCNNBinaryKernel", "secondaryDilationRateY", 'Q', 1},
    {"MPSCNNBinaryKernel", "primaryKernelWidth", 'Q', 1}, {"MPSCNNBinaryKernel", "primaryKernelHeight", 'Q', 1},
    {"MPSCNNBinaryKernel", "secondaryKernelWidth", 'Q', 1}, {"MPSCNNBinaryKernel", "secondaryKernelHeight", 'Q', 1},
    {"MPSCNNBinaryKernel", "primarySourceFeatureChannelMaxCount", 'Q', -1},
    {"MPSCNNBinaryKernel", "secondarySourceFeatureChannelMaxCount", 'Q', -1},
    {"MPSCNNConvolutionDescriptor", "strideInPixelsX", 'Q', 1}, {"MPSCNNConvolutionDescriptor", "strideInPixelsY", 'Q', 1},
    {"MPSCNNConvolutionDescriptor", "groups", 'Q', 1}, {"MPSCNNConvolutionDescriptor", "dilationRateX", 'Q', 1},
    {"MPSCNNConvolutionDescriptor", "dilationRateY", 'Q', 1},
    {"MPSCNNConvolution", "groups", 'Q', 1}, {"MPSCNNConvolution", "subPixelScaleFactor", 'Q', 1},
    {"MPSCNNConvolution", "channelMultiplier", 'Q', 1},
    {"MPSCNNConvolutionGradient", "groups", 'Q', 1}, {"MPSCNNConvolutionGradient", "channelMultiplier", 'Q', 1},
    {"MPSCNNConvolutionGradient", "gradientOption", 'Q', 3},
    {"MPSCNNArithmetic", "primaryScale", 'f', 1}, {"MPSCNNArithmetic", "secondaryScale", 'f', 1},
    {"MPSCNNArithmetic", "primaryStrideInFeatureChannels", 'Q', 1},
    {"MPSCNNArithmetic", "secondaryStrideInFeatureChannels", 'Q', 1},
    {"MPSCNNArithmetic", "minimumValue", 'f', -FLT_MAXV}, {"MPSCNNArithmetic", "maximumValue", 'f', FLT_MAXV},
    {"MPSCNNArithmeticGradient", "primaryScale", 'f', 1}, {"MPSCNNArithmeticGradient", "secondaryScale", 'f', 1},
    {"MPSCNNArithmeticGradient", "secondaryStrideInFeatureChannels", 'Q', 1},
    {"MPSCNNArithmeticGradient", "minimumValue", 'f', -FLT_MAXV}, {"MPSCNNArithmeticGradient", "maximumValue", 'f', FLT_MAXV},
    {"MPSCNNSpatialNormalization", "alpha", 'f', 1}, {"MPSCNNSpatialNormalization", "beta", 'f', 5},
    {"MPSCNNSpatialNormalization", "delta", 'f', 1},
    {"MPSCNNSpatialNormalizationGradient", "alpha", 'f', 1}, {"MPSCNNSpatialNormalizationGradient", "beta", 'f', 5},
    {"MPSCNNSpatialNormalizationGradient", "delta", 'f', 1},
    {"MPSCNNCrossChannelNormalization", "alpha", 'f', 1}, {"MPSCNNCrossChannelNormalization", "beta", 'f', 5},
    {"MPSCNNCrossChannelNormalization", "delta", 'f', 1},
    {"MPSCNNCrossChannelNormalizationGradient", "alpha", 'f', 1}, {"MPSCNNCrossChannelNormalizationGradient", "beta", 'f', 5},
    {"MPSCNNCrossChannelNormalizationGradient", "delta", 'f', 1},
    {"MPSCNNLocalContrastNormalization", "alpha", 'f', 1}, {"MPSCNNLocalContrastNormalization", "beta", 'f', 0.5},
    {"MPSCNNLocalContrastNormalization", "delta", 'f', 1.0 / 1024}, {"MPSCNNLocalContrastNormalization", "p0", 'f', 1},
    {"MPSCNNLocalContrastNormalization", "ps", 'f', 1},
    {"MPSCNNLocalContrastNormalizationGradient", "alpha", 'f', 1}, {"MPSCNNLocalContrastNormalizationGradient", "beta", 'f', 0.5},
    {"MPSCNNLocalContrastNormalizationGradient", "delta", 'f', 1.0 / 1024}, {"MPSCNNLocalContrastNormalizationGradient", "p0", 'f', 1},
    {"MPSCNNLocalContrastNormalizationGradient", "ps", 'f', 1},
    {"MPSCNNNormalizationNode", "alpha", 'f', 1}, {"MPSCNNNormalizationNode", "beta", 'f', 5},
    {"MPSCNNNormalizationNode", "delta", 'f', 1},
    {"MPSCNNLocalContrastNormalizationNode", "beta", 'f', 0.5}, {"MPSCNNLocalContrastNormalizationNode", "delta", 'f', 1.0 / 1024},
    {"MPSCNNLocalContrastNormalizationNode", "p0", 'f', 1}, {"MPSCNNLocalContrastNormalizationNode", "ps", 'f', 1},
    {"MPSCNNBatchNormalization", "epsilon", 'f', 0.001}, {"MPSCNNInstanceNormalization", "epsilon", 'f', 0.001},
    {"MPSCNNGroupNormalization", "epsilon", 'f', 0.001}, {"MPSCNNGroupNormalizationGradient", "epsilon", 'f', 0.001},
    {"MPSCNNInstanceNormalizationGradient", "epsilon", 'f', 0.001},
    {"MPSCNNDropout", "keepProbability", 'f', 1}, {"MPSCNNDropoutGradient", "keepProbability", 'f', 1},
    {"MPSCNNDropoutNode", "keepProbability", 'f', 1}, {"MPSCNNDropoutGradientNode", "keepProbability", 'f', 1},
    {"MPSNNReduceFeatureChannelsSum", "weight", 'f', 1}, {"MPSNNReductionFeatureChannelsSumNode", "weight", 'f', 1},
    {"MPSNNGramMatrixCalculation", "alpha", 'f', 1}, {"MPSNNGramMatrixCalculationGradient", "alpha", 'f', 1},
    {"MPSNNGramMatrixCalculationNode", "alpha", 'f', 1}, {"MPSNNGramMatrixCalculationGradientNode", "alpha", 'f', 1},
    {"MPSCNNLossDescriptor", "weight", 'f', 1}, {"MPSCNNLossDescriptor", "numberOfClasses", 'Q', 1},
    {"MPSCNNLossDescriptor", "epsilon", 'f', 1e-7}, {"MPSCNNLossDescriptor", "delta", 'f', 1},
    {"MPSCNNLossDescriptor", "reductionType", 'I', 0},
    {"MPSCNNYOLOLossDescriptor", "scaleSpatialPositionLoss", 'f', 1}, {"MPSCNNYOLOLossDescriptor", "scaleSpatialSizeLoss", 'f', 1},
    {"MPSCNNYOLOLossDescriptor", "scaleNoObjectLoss", 'f', 1}, {"MPSCNNYOLOLossDescriptor", "scaleObjectLoss", 'f', 1},
    {"MPSCNNYOLOLossDescriptor", "scaleClassLoss", 'f', 1}, {"MPSCNNYOLOLossDescriptor", "minIOUForObjectPresence", 'f', 0.7},
    {"MPSCNNYOLOLossDescriptor", "maxIOUForObjectAbsence", 'f', 0.3}, {"MPSCNNYOLOLossDescriptor", "numberOfAnchorBoxes", 'Q', 5},
    {"MPSCNNLoss", "weight", 'f', 1}, {"MPSCNNLoss", "epsilon", 'f', 1e-7}, {"MPSCNNLoss", "delta", 'f', 1},
    {"MPSNNForwardLoss", "weight", 'f', 1}, {"MPSNNForwardLoss", "epsilon", 'f', 1e-7}, {"MPSNNForwardLoss", "delta", 'f', 1},
    {"MPSNNLossGradient", "weight", 'f', 1}, {"MPSNNLossGradient", "epsilon", 'f', 1e-7}, {"MPSNNLossGradient", "delta", 'f', 1},
    {"MPSMatrixBatchNormalization", "epsilon", 'f', 0.001}, {"MPSMatrixBatchNormalizationGradient", "epsilon", 'f', 0.001},
    {"MPSMatrixFullyConnected", "alpha", 'd', 1}, {"MPSMatrixFullyConnectedGradient", "alpha", 'd', 1},
    {"MPSMatrixNeuron", "alpha", 'd', 1}, {"MPSMatrixNeuronGradient", "alpha", 'd', 1},
    {"MPSMatrixUnaryKernel", "batchSize", 'Q', -1}, {"MPSMatrixBinaryKernel", "batchSize", 'Q', -1},
    {"MPSGRUDescriptor", "gatePnormValue", 'f', 1}, {"MPSLSTMDescriptor", "cellToOutputNeuronType", 'I', 5},
    {"MPSLSTMDescriptor", "cellToOutputNeuronParamA", 'f', 1}, {"MPSLSTMDescriptor", "cellToOutputNeuronParamB", 'f', 1},
    {"MPSNNOptimizer", "learningRate", 'f', 0.001},
    {"MPSNNOptimizerDescriptor", "gradientRescale", 'f', 1}, {"MPSNNOptimizerDescriptor", "gradientClipMax", 'f', FLT_MAXV},
    {"MPSNNOptimizerDescriptor", "gradientClipMin", 'f', -FLT_MAXV},
    {"MPSNNOptimizer", "gradientRescale", 'f', 1}, {"MPSNNOptimizer", "gradientClipMax", 'f', FLT_MAXV},
    {"MPSNNOptimizer", "gradientClipMin", 'f', -FLT_MAXV},
    {"MPSNNOptimizerAdam", "beta1", 'd', 0.9}, {"MPSNNOptimizerAdam", "beta2", 'd', 0.999},
    {"MPSNNOptimizerAdam", "epsilon", 'f', 1e-8},
    {"MPSNNOptimizerRMSProp", "decay", 'd', 0.9}, {"MPSNNOptimizerRMSProp", "epsilon", 'f', 1e-8},
    {"MPSNNImageNode", "format", 'Q', 3}, {"MPSNNGraph", "format", 'Q', 3},
    {"MPSImageDescriptor", "numberOfImages", 'Q', 1}, {"MPSImageDescriptor", "usage", 'Q', 3},
    {"MPSImageDescriptor", "featureChannels", 'Q', 1}, {"MPSImageDescriptor", "width", 'Q', 1},
    {"MPSImageDescriptor", "height", 'Q', 1}, {"MPSImageDescriptor", "channelFormat", 'Q', 3},
    {"MPSTemporaryImage", "readCount", 'Q', 1},
    {"MPSCNNUpsampling", "scaleFactorX", 'd', 1}, {"MPSCNNUpsampling", "scaleFactorY", 'd', 1},
    {"MPSCNNUpsamplingGradient", "scaleFactorX", 'd', 1}, {"MPSCNNUpsamplingGradient", "scaleFactorY", 'd', 1},
    {"MPSRNNDescriptor", "layerSequenceDirection", 'Q', 0},
    {"MPSImageThresholdBinary", "maximumValue", 'f', 1}, {"MPSImageThresholdBinaryInverse", "maximumValue", 'f', 1},
    {"MPSImageArithmetic", "primaryScale", 'f', 1}, {"MPSImageArithmetic", "secondaryScale", 'f', 1},
    {"MPSImageArithmetic", "minimumValue", 'f', -FLT_MAXV}, {"MPSImageArithmetic", "maximumValue", 'f', FLT_MAXV},
    {"MPSImageLaplacianPyramid", "laplacianBias", 'f', 0}, {"MPSImageLaplacianPyramid", "laplacianScale", 'f', 1},
    {"MPSImageGuidedFilter", "epsilon", 'f', 0}, {"MPSImageGuidedFilter", "reconstructScale", 'f', 1},
    {"MPSImageCanny", "sigma", 'f', 1.4}, {"MPSImageCanny", "highThreshold", 'f', 0.4}, {"MPSImageCanny", "lowThreshold", 'f', 0.2},
    {"MPSImageCanny", "useFastMode", 'B', 0},
    {"MPSImageEuclideanDistanceTransform", "searchLimitRadius", 'f', FLT_MAXV},
    {0, 0, 0, 0}};
static mv_t dflt_tmp;
static const dflt_t *dflt_find(id o, const char *k) {
    for (cx_class_t *c = o ? o->isa : 0; c; c = c->super) {
        const char *cn = cx_class_name(c);
        if (!cn) continue;
        for (int i = 0; DFLT[i].cls; i++)
            if (!strcmp(DFLT[i].cls, cn) && mk(DFLT[i].key) == k) return &DFLT[i];
    }
    return 0;
}
static int region_key(const char *k) {
    u64 n = strlen(k);
    return n >= 8 && (!strcmp(k + n - 8, "clipRect") || !strcmp(k + n - 8, "ClipRect") || !strcmp(k, "clipRectSource"));
}
mv_t *bg_get(id o, const char *k) {
    bent_t *e = bfind(bolsa(o, 0), k);
    if (e) return &e->v;
    const dflt_t *d = dflt_find(o, k);
    if (d) {
        memset(&dflt_tmp, 0, sizeof dflt_tmp);
        if (d->t == 'f') dflt_tmp.f = (float)d->v;
        else if (d->t == 'd') dflt_tmp.d = d->v;
        else if (d->t == 'B') dflt_tmp.B = d->v != 0;
        else if (d->v < 0 && d->t == 'Q') dflt_tmp.u = ~(u64)0;
        else dflt_tmp.u = (u64)d->v;
        return &dflt_tmp;
    }
    if (region_key(k)) {   /* MPSRectNoClip */
        memset(&dflt_tmp, 0, sizeof dflt_tmp);
        mtl_region_t r = {0, 0, 0, NOCLIP, NOCLIP, NOCLIP};
        memcpy(dflt_tmp.b, &r, sizeof r);
        return &dflt_tmp;
    }
    return 0;
}
int bg_has(id o, const char *k) { return bfind(bolsa(o, 0), k) != 0; }
void bg_put(id o, const char *k, char t, const mv_t *v) {
    bolsa_t *b = bolsa(o, 1);
    if (!b) return;
    bent_t *e = bfind(b, k);
    mv_t nv = *v;
    if (t == 'o' && nv.o) objc_retain(nv.o);
    if (t == 'K' && nv.o) nv.o = (id)_Block_copy(nv.o);
    if (!e) {
        if (b->n == b->cap) { b->cap = b->cap ? b->cap * 2 : 8; b->e = realloc(b->e, (u64)b->cap * sizeof(bent_t)); }
        e = &b->e[b->n++];
        e->k = k;
        e->t = t;
        memset(&e->v, 0, sizeof e->v);
    } else ent_drop(e);
    e->t = t;
    e->v = nv;
}
u64 bg_u(id o, const char *k) { mv_t *v = bg_get(o, k); return v ? v->u : 0; }
float bg_f(id o, const char *k) { mv_t *v = bg_get(o, k); return v ? v->f : 0; }
double bg_d(id o, const char *k) { mv_t *v = bg_get(o, k); return v ? v->d : 0; }
id bg_o(id o, const char *k) { mv_t *v = bg_get(o, k); return v ? v->o : 0; }
void bg_set_u(id o, const char *k, u64 x) { mv_t v; memset(&v, 0, sizeof v); v.u = x; bg_put(o, k, 'Q', &v); }
void bg_set_f(id o, const char *k, float x) { mv_t v; memset(&v, 0, sizeof v); v.f = x; bg_put(o, k, 'f', &v); }
void bg_set_d(id o, const char *k, double x) { mv_t v; memset(&v, 0, sizeof v); v.d = x; bg_put(o, k, 'd', &v); }
void bg_set_o(id o, const char *k, id x) { mv_t v; memset(&v, 0, sizeof v); v.o = x; bg_put(o, k, 'o', &v); }
void bg_set_b(id o, const char *k, const void *p, int n) { mv_t v; memset(&v, 0, sizeof v); memcpy(v.b, p, (u64)n); bg_put(o, k, 'b', &v); }
void bg_get_b(id o, const char *k, void *p, int n) { mv_t *v = bg_get(o, k); if (v) memcpy(p, v->b, (u64)n); else memset(p, 0, (u64)n); }
void bg_copy_all(id from, id to) {
    bolsa_t *b = bolsa(from, 0);
    if (!b) return;
    for (int i = 0; i < b->n; i++) bg_put(to, b->e[i].k, b->e[i].t, &b->e[i].v);
}

/* ================================================================ seletor -> chave */
typedef struct { SEL s; const char *k; } kmap_t;
static kmap_t *kmap;
static u64 kmap_cap, kmap_n;
static u64 hptr(const void *p) { u64 x = (u64)p; x ^= x >> 33; x *= 0xff51afd7ed558ccdull; x ^= x >> 33; return x; }
static void kmap_put(SEL s, const char *k) {
    if (kmap_n * 2 >= kmap_cap) {
        u64 nc = kmap_cap ? kmap_cap * 2 : 4096;
        kmap_t *n = calloc(nc, sizeof *n);
        for (u64 i = 0; i < kmap_cap; i++)
            if (kmap[i].s) { u64 j = hptr(kmap[i].s) & (nc - 1); while (n[j].s) j = (j + 1) & (nc - 1); n[j] = kmap[i]; }
        free(kmap);
        kmap = n;
        kmap_cap = nc;
    }
    u64 j = hptr(s) & (kmap_cap - 1);
    while (kmap[j].s && kmap[j].s != s) j = (j + 1) & (kmap_cap - 1);
    if (!kmap[j].s) kmap_n++;
    kmap[j].s = s;
    kmap[j].k = k;
}
static const char *kmap_get(SEL s) {
    if (!kmap_cap) return s;
    u64 j = hptr(s) & (kmap_cap - 1);
    while (kmap[j].s) { if (kmap[j].s == s) return kmap[j].k; j = (j + 1) & (kmap_cap - 1); }
    return s;
}

/* ================================================================ getters e setters por tipo */
#define KEY(c) kmap_get(c)
static id G_o(id s, SEL c) { return bg_o(s, KEY(c)); }
static u64 G_Q(id s, SEL c) { return bg_u(s, KEY(c)); }
static u32 G_I(id s, SEL c) { return (u32)bg_u(s, KEY(c)); }
static u16 G_H(id s, SEL c) { return (u16)bg_u(s, KEY(c)); }
static BOOL G_B(id s, SEL c) { mv_t *v = bg_get(s, KEY(c)); return v ? v->B : NO; }
static float G_f(id s, SEL c) { return bg_f(s, KEY(c)); }
static double G_d(id s, SEL c) { return bg_d(s, KEY(c)); }
static void *G_p(id s, SEL c) { return (void *)bg_u(s, KEY(c)); }
static mps_off_t G_O(id s, SEL c) { mps_off_t r; bg_get_b(s, KEY(c), &r, sizeof r); return r; }
static mtl_size_t G_S(id s, SEL c) { mtl_size_t r; bg_get_b(s, KEY(c), &r, sizeof r); return r; }
static mtl_region_t G_R(id s, SEL c) { mtl_region_t r; bg_get_b(s, KEY(c), &r, sizeof r); return r; }
static mps_range_t G_N(id s, SEL c) { mps_range_t r; bg_get_b(s, KEY(c), &r, sizeof r); return r; }
static mps_hist_t G_h(id s, SEL c) { mps_hist_t r; bg_get_b(s, KEY(c), &r, sizeof r); return r; }
static mps_kpr_t G_k(id s, SEL c) { mps_kpr_t r; bg_get_b(s, KEY(c), &r, sizeof r); return r; }
static v4f G_v(id s, SEL c) { v4f r; bg_get_b(s, KEY(c), &r, sizeof r); return r; }
static void *G_K(id s, SEL c) { return (void *)bg_o(s, KEY(c)); }
static void S_o(id s, SEL c, id v) { bg_set_o(s, KEY(c), v); }
static void S_oc(id s, SEL c, id v) { id x = v ? MSG0(id, v, "copy") : 0; bg_set_o(s, KEY(c), x); if (x) objc_release(x); }
static void S_Q(id s, SEL c, u64 v) { bg_set_u(s, KEY(c), v); }
static void S_I(id s, SEL c, u32 v) { bg_set_u(s, KEY(c), v); }
static void S_H(id s, SEL c, u16 v) { bg_set_u(s, KEY(c), v); }
static void S_B(id s, SEL c, BOOL v) { mv_t x; memset(&x, 0, sizeof x); x.B = v ? YES : NO; bg_put(s, KEY(c), 'B', &x); }
static void S_f(id s, SEL c, float v) { bg_set_f(s, KEY(c), v); }
static void S_d(id s, SEL c, double v) { bg_set_d(s, KEY(c), v); }
static void S_p(id s, SEL c, void *v) { bg_set_u(s, KEY(c), (u64)v); }
static void S_O(id s, SEL c, mps_off_t v) { bg_set_b(s, KEY(c), &v, sizeof v); }
static void S_S(id s, SEL c, mtl_size_t v) { bg_set_b(s, KEY(c), &v, sizeof v); }
static void S_R(id s, SEL c, mtl_region_t v) { bg_set_b(s, KEY(c), &v, sizeof v); }
static void S_N(id s, SEL c, mps_range_t v) { bg_set_b(s, KEY(c), &v, sizeof v); }
static void S_h(id s, SEL c, mps_hist_t v) { bg_set_b(s, KEY(c), &v, sizeof v); }
static void S_k(id s, SEL c, mps_kpr_t v) { bg_set_b(s, KEY(c), &v, sizeof v); }
static void S_v(id s, SEL c, v4f v) { bg_set_b(s, KEY(c), &v, sizeof v); }
static void S_K(id s, SEL c, void *v) { mv_t x; memset(&x, 0, sizeof x); x.o = (id)v; bg_put(s, KEY(c), 'K', &x); }
static void *getter_for(char t) {
    switch (t) {
    case 'o': return (void *)G_o; case 'Q': return (void *)G_Q; case 'I': return (void *)G_I; case 'H': return (void *)G_H;
    case 'B': return (void *)G_B; case 'f': return (void *)G_f; case 'd': return (void *)G_d; case 'p': return (void *)G_p;
    case 'O': return (void *)G_O; case 'S': return (void *)G_S; case 'R': return (void *)G_R; case 'N': return (void *)G_N;
    case 'h': return (void *)G_h; case 'k': return (void *)G_k; case 'v': return (void *)G_v; case 'K': return (void *)G_K;
    }
    return 0;
}
static void *setter_for(char t, int copy) {
    switch (t) {
    case 'o': return copy ? (void *)S_oc : (void *)S_o; case 'Q': return (void *)S_Q; case 'I': return (void *)S_I;
    case 'H': return (void *)S_H; case 'B': return (void *)S_B; case 'f': return (void *)S_f; case 'd': return (void *)S_d;
    case 'p': return (void *)S_p; case 'O': return (void *)S_O; case 'S': return (void *)S_S; case 'R': return (void *)S_R;
    case 'N': return (void *)S_N; case 'h': return (void *)S_h; case 'k': return (void *)S_k; case 'v': return (void *)S_v;
    case 'K': return (void *)S_K;
    }
    return 0;
}

/* ================================================================ init genérico, fábricas e ganchos */
typedef struct { const char *sel; char kind; int tr; const char *sig, *keys; } mi_t;
typedef struct { cx_class_t *c, *m; const char *name, *super; const char *const *props; const mi_t *meths; int copyable; } mt_t;
static id gi_init(id s, SEL c, mv_t *vs, int n);
static id gi_fab(id cls, SEL c, mv_t *vs, int n);
#include "mps_onda14_tab.inc"
#define NMT (sizeof MTAB / sizeof MTAB[0])
static cx_class_t *mt_cls[NMT];

typedef struct { const char *cls; mps_hook_t h; } hook_t;
static hook_t hooks[256];
static int nhooks;
void mps_hook(const char *cls, mps_hook_t h) { if (nhooks < 256) { hooks[nhooks].cls = cls; hooks[nhooks].h = h; nhooks++; } }
static mps_hook_t hook_of(const char *cn) {
    for (int i = nhooks; i-- > 0;) if (!strcmp(hooks[i].cls, cn)) return hooks[i].h;
    return 0;
}
static id run_hooks_from(id s, SEL sel, cx_class_t *c) {
    for (; c; c = c->super) {
        const char *cn = cx_class_name(c);
        mps_hook_t h = cn ? hook_of(cn) : 0;
        if (h) return h(s, sel);
    }
    return s;
}
id mps_hook_super(id s, SEL sel, const char *cls) {
    cx_class_t *c = cx_class_named(cls);
    return c ? run_hooks_from(s, sel, c->super) : s;
}
cx_class_t *mps_cls(const char *n) { return cx_class_named(n); }
int mps_isa(id o, const char *cls) { cx_class_t *c = cx_class_named(cls); return o && c && cx_is_subclass(o->isa, c); }
void mps_kernel_init(id k, id dev) {
    cx_class_t *kc = cx_class_named("MPSKernel");
    if (!kc || !cx_is_subclass(k->isa, kc)) return;
    IMP f = cx_lookup(kc, sel_registerName("initWithDevice:"));
    if (f) ((id (*)(id, SEL, id))f)(k, sel_registerName("initWithDevice:"), dev);
}
id mps_new(const char *cls) {
    cx_class_t *c = cx_class_named(cls);
    if (!c) return 0;
    id o = MSG0(id, (id)c, "alloc");
    bolsa(o, 1);
    return o;
}
static const mi_t *mi_find(cx_class_t *c, SEL sel, char kind) {
    for (; c; c = c->super) {
        for (u64 i = 0; i < NMT; i++) {
            if (mt_cls[i] != c) continue;
            for (const mi_t *m = MTAB[i].meths; m->sel; m++)
                if (m->kind == kind && sel_registerName(m->sel) == sel) return m;
        }
    }
    return 0;
}
static void store_args(id s, const mi_t *m, mv_t *vs, int n) {
    const char *kp = m->keys;
    for (int i = 0; i < n && kp && *kp; i++) {
        char key[96];
        int l = 0;
        while (*kp && *kp != ',' && l < 95) key[l++] = *kp++;
        key[l] = 0;
        if (*kp == ',') kp++;
        char t = m->sig[i];
        if (t == 'o' || t == 'K') bg_put(s, mk(key), t, &vs[i]);
        else if (t == 'Q' || t == 'p') bg_set_u(s, mk(key), vs[i].u);
        else if (t == 'I') bg_set_u(s, mk(key), vs[i].I);
        else if (t == 'H') bg_set_u(s, mk(key), vs[i].H);
        else if (t == 'B') { mv_t x; memset(&x, 0, sizeof x); x.B = vs[i].B; bg_put(s, mk(key), 'B', &x); }
        else if (t == 'f') bg_set_f(s, mk(key), vs[i].f);
        else if (t == 'd') bg_set_d(s, mk(key), vs[i].d);
        else bg_put(s, mk(key), 'b', &vs[i]);
    }
}
static id gi_common(id s, SEL c, const mi_t *m, mv_t *vs, int n) {
    if (!s) return 0;
    bolsa(s, 1);
    if (m) store_args(s, m, vs, n);
    id dev = bg_has(s, mk("device")) ? BO(s, "device") : 0;
    if (dev) mps_kernel_init(s, dev);
    id r = run_hooks_from(s, c, s->isa);
    if (!r) { objc_release(s); return 0; }
    return r;
}
static id gi_init(id s, SEL c, mv_t *vs, int n) { return gi_common(s, c, s ? mi_find(s->isa, c, '-') : 0, vs, n); }
static id gi_fab(id cls, SEL c, mv_t *vs, int n) {
    id s = MSG0(id, cls, "alloc");
    const mi_t *m = mi_find((cx_class_t *)cls, c, '+');
    id r = gi_common(s, c, m, vs, n);
    return r ? objc_autorelease(r) : 0;
}
/* -copyWithZone: das classes NSCopying: outra instância da mesma classe com os mesmos valores */
static id g_copy(id s, SEL c, void *zone) {
    (void)c; (void)zone;
    id o = MSG0(id, (id)s->isa, "alloc");
    bolsa(o, 1);
    bg_copy_all(s, o);
    return o;
}
static id g_copy0(id s, SEL c) { return g_copy(s, c, 0); }

id mps_arr(void) { return MSG0(id, MSG0(id, (id)cx_class_named("NSMutableArray"), "alloc"), "init"); }
u64 arr_n(id a) { return a ? MSG0(u64, a, "count") : 0; }
id arr_at(id a, u64 i) { return a && i < arr_n(a) ? MSG(id, a, "objectAtIndex:", i) : 0; }
id mps_nsdata(const void *p, u64 n) { return MSG(id, (id)cx_class_named("NSData"), "dataWithBytes:length:", p, n); }

/* ================================================================ formatos de pixel das texturas */
enum { PK_UN8 = 1, PK_SN8, PK_UN16, PK_SN16, PK_F16, PK_F32, PK_U8, PK_S8, PK_U16, PK_S16, PK_U32, PK_S32 };
typedef struct { int fmt, bpp, nc, kind, bgra; } pfi_t;
static const pfi_t PFI[] = {
    {1, 1, 1, PK_UN8, 0}, {10, 1, 1, PK_UN8, 0}, {11, 1, 1, PK_UN8, 0}, {12, 1, 1, PK_SN8, 0}, {13, 1, 1, PK_U8, 0},
    {14, 1, 1, PK_S8, 0}, {20, 2, 1, PK_UN16, 0}, {22, 2, 1, PK_SN16, 0}, {23, 2, 1, PK_U16, 0}, {24, 2, 1, PK_S16, 0},
    {25, 2, 1, PK_F16, 0}, {30, 2, 2, PK_UN8, 0}, {32, 2, 2, PK_SN8, 0}, {33, 2, 2, PK_U8, 0}, {34, 2, 2, PK_S8, 0},
    {53, 4, 1, PK_U32, 0}, {54, 4, 1, PK_S32, 0}, {55, 4, 1, PK_F32, 0}, {60, 4, 2, PK_UN16, 0}, {62, 4, 2, PK_SN16, 0},
    {63, 4, 2, PK_U16, 0}, {64, 4, 2, PK_S16, 0}, {65, 4, 2, PK_F16, 0}, {70, 4, 4, PK_UN8, 0}, {71, 4, 4, PK_UN8, 0},
    {72, 4, 4, PK_SN8, 0}, {73, 4, 4, PK_U8, 0}, {74, 4, 4, PK_S8, 0}, {80, 4, 4, PK_UN8, 1}, {81, 4, 4, PK_UN8, 1},
    {103, 8, 2, PK_U32, 0}, {104, 8, 2, PK_S32, 0}, {105, 8, 2, PK_F32, 0}, {110, 8, 4, PK_UN16, 0}, {112, 8, 4, PK_SN16, 0},
    {113, 8, 4, PK_U16, 0}, {114, 8, 4, PK_S16, 0}, {115, 8, 4, PK_F16, 0}, {123, 16, 4, PK_U32, 0}, {124, 16, 4, PK_S32, 0},
    {125, 16, 4, PK_F32, 0}, {252, 4, 1, PK_F32, 0}, {0, 0, 0, 0, 0}};
static const pfi_t *pfi(u64 f) { for (int i = 0; PFI[i].fmt; i++) if ((u64)PFI[i].fmt == f) return &PFI[i]; return 0; }
static float cl01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float cl11(float v) { return v < -1 ? -1 : v > 1 ? 1 : v; }
static float comp_rd(const u8 *p, int kind) {
    switch (kind) {
    case PK_UN8: return p[0] / 255.0f;
    case PK_SN8: { float v = (i8)p[0] / 127.0f; return v < -1 ? -1 : v; }
    case PK_U8: return p[0];
    case PK_S8: return (i8)p[0];
    case PK_UN16: { u16 v; memcpy(&v, p, 2); return v / 65535.0f; }
    case PK_SN16: { i16 v; memcpy(&v, p, 2); float f = v / 32767.0f; return f < -1 ? -1 : f; }
    case PK_U16: { u16 v; memcpy(&v, p, 2); return v; }
    case PK_S16: { i16 v; memcpy(&v, p, 2); return v; }
    case PK_F16: { u16 v; memcpy(&v, p, 2); return msl_h2f(v); }
    case PK_F32: { float v; memcpy(&v, p, 4); return v; }
    case PK_U32: { u32 v; memcpy(&v, p, 4); return (float)v; }
    case PK_S32: { i32 v; memcpy(&v, p, 4); return (float)v; }
    }
    return 0;
}
static void comp_wr(u8 *p, int kind, float v) {
    switch (kind) {
    case PK_UN8: p[0] = (u8)(cl01(v) * 255.0f + 0.5f); break;
    case PK_SN8: { float f = cl11(v) * 127.0f; p[0] = (u8)(i8)(f < 0 ? f - 0.5f : f + 0.5f); break; }
    case PK_U8: p[0] = (u8)(v < 0 ? 0 : v > 255 ? 255 : v); break;
    case PK_S8: p[0] = (u8)(i8)(v < -128 ? -128 : v > 127 ? 127 : v); break;
    case PK_UN16: { u16 x = (u16)(cl01(v) * 65535.0f + 0.5f); memcpy(p, &x, 2); break; }
    case PK_SN16: { float f = cl11(v) * 32767.0f; i16 x = (i16)(f < 0 ? f - 0.5f : f + 0.5f); memcpy(p, &x, 2); break; }
    case PK_U16: { u16 x = (u16)(v < 0 ? 0 : v > 65535 ? 65535 : v); memcpy(p, &x, 2); break; }
    case PK_S16: { i16 x = (i16)(v < -32768 ? -32768 : v > 32767 ? 32767 : v); memcpy(p, &x, 2); break; }
    case PK_F16: { u16 x = msl_f2h(v); memcpy(p, &x, 2); break; }
    case PK_F32: memcpy(p, &v, 4); break;
    case PK_U32: { u32 x = (u32)(v < 0 ? 0 : v); memcpy(p, &x, 4); break; }
    case PK_S32: { i32 x = (i32)v; memcpy(p, &x, 4); break; }
    }
}
static int kind_bytes(int k) { return k == PK_F32 || k == PK_U32 || k == PK_S32 ? 4 : k == PK_UN8 || k == PK_SN8 || k == PK_U8 || k == PK_S8 ? 1 : 2; }

typedef void (*getbytes_t)(id, SEL, void *, u64, u64, mtl_region_t, u64, u64);
typedef void (*replace_t)(id, SEL, mtl_region_t, u64, u64, const void *, u64, u64);
static void tex_rdl(id tex, u64 lvl, u64 slice, void *buf, u64 w, u64 h, u64 bpr) {
    mtl_region_t r = {0, 0, 0, w, h, 1};
    ((getbytes_t)objc_msgSend)(tex, sel_registerName("getBytes:bytesPerRow:bytesPerImage:fromRegion:mipmapLevel:slice:"),
                               buf, bpr, bpr * h, r, lvl, slice);
}
static void tex_wrl(id tex, u64 lvl, u64 slice, const void *buf, u64 w, u64 h, u64 bpr) {
    mtl_region_t r = {0, 0, 0, w, h, 1};
    ((replace_t)objc_msgSend)(tex, sel_registerName("replaceRegion:mipmapLevel:slice:withBytes:bytesPerRow:bytesPerImage:"),
                              r, lvl, slice, buf, bpr, bpr * h);
}
static void tex_rd(id tex, u64 slice, void *buf, u64 w, u64 h, u64 bpr) { tex_rdl(tex, 0, slice, buf, w, h, bpr); }
static void tex_wr(id tex, u64 slice, const void *buf, u64 w, u64 h, u64 bpr) { tex_wrl(tex, 0, slice, buf, w, h, bpr); }
u64 tex_w(id t) { return t ? MSG0(u64, t, "width") : 0; }
int tex_nc(id t) { const pfi_t *p = t ? pfi(MSG0(u64, t, "pixelFormat")) : 0; return p ? p->nc : 0; }
u64 tex_h(id t) { return t ? MSG0(u64, t, "height") : 0; }

/* ================================================================ tensores */
int tens_alloc(tens_t *t, int n, int h, int w, int c) {
    t->n = n; t->h = h; t->w = w; t->c = c;
    u64 sz = (u64)(n > 0 ? n : 0) * (u64)(h > 0 ? h : 0) * (u64)(w > 0 ? w : 0) * (u64)(c > 0 ? c : 0);
    t->p = calloc(sz ? sz : 1, sizeof(float));
    return t->p != 0;
}
void tens_free(tens_t *t) { free(t->p); t->p = 0; }
static int refl(int x, int n, int with_edge) {
    if (n <= 1) return 0;
    if (with_edge) {
        int p = 2 * n;
        x %= p; if (x < 0) x += p;
        return x < n ? x : p - 1 - x;
    }
    int p = 2 * n - 2;
    x %= p; if (x < 0) x += p;
    return x < n ? x : p - x;
}
float tens_px(const tens_t *t, int b, int y, int x, int ch, u64 edge) {
    if (x < 0 || y < 0 || x >= t->w || y >= t->h) {
        if (edge == 1) { x = x < 0 ? 0 : x >= t->w ? t->w - 1 : x; y = y < 0 ? 0 : y >= t->h ? t->h - 1 : y; }
        else if (edge == 2 || edge == 3) { x = refl(x, t->w, edge == 3); y = refl(y, t->h, edge == 3); }
        else return 0;
    }
    if (ch < 0 || ch >= t->c || b < 0 || b >= t->n) return 0;
    return t->p[TI(t, b, y, x, ch)];
}

/* ================================================================ MPSImage */
u64 img_w(id i) { return BU(i, "width"); }
u64 img_h(id i) { return BU(i, "height"); }
u64 img_c(id i) { return BU(i, "featureChannels"); }
u64 img_n(id i) { u64 n = BU(i, "numberOfImages"); return n ? n : 1; }
u64 img_fmt(id i) { return BU(i, "featureChannelFormat"); }
id img_dev(id i) { return BO(i, "device"); }
static u64 fmt_pixel(u64 cf, u64 fc) {
    int k = fc <= 1 ? 0 : fc == 2 ? 1 : 2;
    static const u64 T[5][3] = {{70, 70, 70}, {10, 30, 70}, {20, 60, 110}, {25, 65, 115}, {55, 105, 125}};
    if (cf > 4) cf = 3;
    return T[cf][k];
}
static u64 fmt_from_pixel(u64 pf) {
    const pfi_t *p = pfi(pf);
    if (!p) return 1;
    return p->kind == PK_F32 ? 4 : p->kind == PK_F16 ? 3 : p->kind == PK_UN16 ? 2 : 1;
}
static u64 slices_per_image(id img) {
    u64 fc = img_c(img);
    return fc <= 4 ? 1 : (fc + 3) / 4;
}
static id mk_texture(id dev, u64 pf, u64 w, u64 h, u64 slices, u64 usage, u64 storage) {
    if (!dev) dev = MTLCreateSystemDefaultDevice();
    if (!dev || !w || !h) return 0;
    id td = MSG0(id, MSG0(id, (id)cx_class_named("MTLTextureDescriptor"), "alloc"), "init");
    MSG(void, td, "setTextureType:", (u64)(slices > 1 ? 3 : 2));
    MSG(void, td, "setPixelFormat:", pf);
    MSG(void, td, "setWidth:", w);
    MSG(void, td, "setHeight:", h);
    MSG(void, td, "setDepth:", (u64)1);
    MSG(void, td, "setArrayLength:", slices > 1 ? slices : (u64)1);
    MSG(void, td, "setUsage:", usage ? usage : (u64)3);
    MSG(void, td, "setStorageMode:", storage == 2 ? (u64)0 : storage);
    id t = MSG(id, dev, "newTextureWithDescriptor:", td);
    objc_release(td);
    return t;
}
static void img_set_common(id s, id dev, id tex, u64 cf, u64 w, u64 h, u64 fc, u64 n, u64 usage, u64 slice0) {
    SO(s, "device", dev);
    SO(s, "texture", tex);
    SU(s, "featureChannelFormat", cf);
    SU(s, "width", w);
    SU(s, "height", h);
    SU(s, "featureChannels", fc);
    SU(s, "numberOfImages", n);
    SU(s, "usage", usage);
    SU(s, "_slice0", slice0);
    u64 pf = tex ? MSG0(u64, tex, "pixelFormat") : fmt_pixel(cf, fc);
    SU(s, "pixelFormat", pf);
    SU(s, "textureType", tex ? MSG0(u64, tex, "textureType") : 2);
    const pfi_t *p = pfi(pf);
    SU(s, "pixelSize", p ? (u64)p->bpp : 4);
    SU(s, "precision", p ? (u64)kind_bytes(p->kind) * 8 : 8);
}
static id hk_image(id s, SEL sel) {
    const char *sn = sel;
    if (!strcmp(sn, "initWithDevice:imageDescriptor:") || !strcmp(sn, "temporaryImageWithCommandBuffer:imageDescriptor:")) {
        id d = BO(s, "imageDescriptor");
        id dev = BO(s, "device");
        if (!dev && bg_has(s, mk("commandBuffer"))) dev = mps_cb_dev(BO(s, "commandBuffer"));
        if (!d) return 0;
        u64 cf = BU(d, "channelFormat"), w = BU(d, "width"), h = BU(d, "height"), fc = BU(d, "featureChannels");
        u64 n = BU(d, "numberOfImages"), use = BU(d, "usage"), st = BU(d, "storageMode");
        if (!fc) fc = 1;
        if (!n) n = 1;
        u64 sps = fc <= 4 ? 1 : (fc + 3) / 4;
        id tex = mk_texture(dev, fmt_pixel(cf, fc), w, h, sps * n, use, st);
        if (!tex) return 0;
        img_set_common(s, dev ? dev : MSG0(id, tex, "device"), tex, cf, w, h, fc, n, use, 0);
        objc_release(tex);
        return s;
    }
    if (!strcmp(sn, "initWithTexture:featureChannels:") || !strcmp(sn, "temporaryImageWithCommandBuffer:textureDescriptor:") ||
        !strcmp(sn, "temporaryImageWithCommandBuffer:textureDescriptor:featureChannels:")) {
        id tex = BO(s, "texture");
        id own = 0;
        if (!tex) {
            id td = BO(s, "textureDescriptor");
            id cb = BO(s, "commandBuffer");
            id dev = mps_cb_dev(cb);
            if (!td || !dev) return 0;
            own = tex = MSG(id, dev, "newTextureWithDescriptor:", td);
            if (!tex) return 0;
        }
        u64 pf = MSG0(u64, tex, "pixelFormat");
        const pfi_t *p = pfi(pf);
        u64 fc = bg_has(s, mk("featureChannels")) ? BU(s, "featureChannels") : (p ? (u64)p->nc : 4);
        if (!fc) fc = 1;
        u64 al = MSG0(u64, tex, "arrayLength");
        if (!al) al = 1;
        u64 sps = fc <= 4 ? 1 : (fc + 3) / 4;
        u64 n = al / sps;
        if (!n) n = 1;
        img_set_common(s, MSG0(id, tex, "device"), tex, fmt_from_pixel(pf), MSG0(u64, tex, "width"), MSG0(u64, tex, "height"),
                       fc, n, MSG0(u64, tex, "usage"), 0);
        if (own) objc_release(own);
        return s;
    }
    if (!strcmp(sn, "initWithParentImage:sliceRange:featureChannels:")) {
        id par = BO(s, "parent");
        mps_range_t r;
        bg_get_b(s, mk("sliceRange"), &r, sizeof r);
        if (!par) return 0;
        u64 fc = BU(s, "featureChannels");
        if (!fc) fc = r.len * 4;
        u64 sps = fc <= 4 ? 1 : (fc + 3) / 4;
        img_set_common(s, img_dev(par), BO(par, "texture"), img_fmt(par), img_w(par), img_h(par), fc,
                       r.len >= sps && sps ? r.len / sps : 1, BU(par, "usage"), BU(par, "_slice0") + r.loc);
        return s;
    }
    return s;
}
static id hk_tmpimage(id s, SEL sel) {
    id r = hk_image(s, sel);
    if (r && !bg_has(r, mk("readCount"))) SU(r, "readCount", 1);
    return r;
}
static id img_init_plain(id s, SEL c) { (void)c; bolsa(s, 1); return s; }
id img_desc(u64 fmt, u64 w, u64 h, u64 c, u64 n) {
    id d = mps_new("MPSImageDescriptor");
    SU(d, "channelFormat", fmt);
    SU(d, "width", w);
    SU(d, "height", h);
    SU(d, "featureChannels", c);
    SU(d, "numberOfImages", n ? n : 1);
    SU(d, "usage", 3);
    return objc_autorelease(d);
}
id img_new_like(id dev, id desc) {
    id i = mps_new("MPSImage");
    SO(i, "device", dev);
    SO(i, "imageDescriptor", desc);
    if (!hk_image(i, sel_registerName("initWithDevice:imageDescriptor:"))) { objc_release(i); return 0; }
    return i;
}
id img_new(id dev, u64 fmt, u64 w, u64 h, u64 c, u64 n) { return img_new_like(dev, img_desc(fmt, w, h, c, n)); }
static id img_default_alloc(id cls, SEL c) {
    (void)c;
    static id a;
    if (!a) { a = MSG0(id, MSG0(id, (id)cx_class_named("MOSMPSImageAllocator"), "alloc"), "init"); bolsa(a, 1); }
    SO(a, "_tmp", (u64)(cls == (id)cx_class_named("MPSTemporaryImage")) ? (id)cls : 0);
    return a;
}
/* o alocador do mOS: imageForCommandBuffer:imageDescriptor:kernel: devolve uma imagem nova do descritor */
static id alloc_image(id s, SEL c, id cb, id desc, id kernel) {
    (void)s; (void)c; (void)kernel;
    id i = img_new_like(mps_cb_dev(cb), desc);
    return i ? objc_autorelease(i) : 0;
}
static id alloc_batch(id s, SEL c, id cb, id desc, id kernel, u64 count) {
    id a = mps_arr();
    for (u64 i = 0; i < count; i++) { id im = alloc_image(s, c, cb, desc, kernel); if (im) MSG(void, a, "addObject:", im); }
    return objc_autorelease(a);
}
static id img_batch_range(id s, SEL c, mps_range_t r) {
    (void)c;
    id a = mps_arr();
    u64 n = img_n(s), sps = slices_per_image(s);
    for (u64 i = r.loc; i < r.loc + r.len && i < n; i++) {
        id im = mps_new(cx_class_name(s->isa));
        img_set_common(im, img_dev(s), BO(s, "texture"), img_fmt(s), img_w(s), img_h(s), img_c(s), 1, BU(s, "usage"),
                       BU(s, "_slice0") + i * sps);
        SO(im, "parent", s);
        MSG(void, a, "addObject:", im);
        objc_release(im);
    }
    return objc_autorelease(a);
}
static id img_batch(id s, SEL c) { mps_range_t r = {0, img_n(s)}; return img_batch_range(s, c, r); }
static id img_sub(id s, SEL c, mps_range_t r) {
    (void)c;
    /* a subimagem começa numa fatia (múltiplo de 4 canais) e tem os canais pedidos */
    if (r.loc % 4 || r.loc + r.len > img_c(s) || !r.len) return 0;
    id im = mps_new(cx_class_name(s->isa));
    img_set_common(im, img_dev(s), BO(s, "texture"), img_fmt(s), img_w(s), img_h(s), r.len, 1, BU(s, "usage"),
                   BU(s, "_slice0") + r.loc / 4);
    SO(im, "parent", s);
    SU(im, "_fcoff", 0);
    return objc_autorelease(im);
}
static u64 img_res_size(id s, SEL c) {
    (void)c;
    u64 ps = BU(s, "pixelSize");
    return img_w(s) * img_h(s) * slices_per_image(s) * img_n(s) * (ps ? ps : 4);
}
static u64 img_purge(id s, SEL c, u64 st) { (void)s; (void)c; return st == 1 ? 2 : st; }   /* KeepCurrent -> NonVolatile */
static void img_sync(id s, SEL c, id cb) { (void)s; (void)c; (void)cb; }   /* memória compartilhada: nada a fazer */

/* leitura/escrita no formato do canal da imagem: tipo do elemento */
static int elem_kind(id img) {
    u64 f = img_fmt(img);
    return f == 4 ? PK_F32 : f == 3 ? PK_F16 : f == 2 ? PK_UN16 : PK_UN8;
}
static void img_rw(id s, void *bytes, u64 layout, u64 bpc, u64 bpr, u64 bpi, mtl_region_t r, mps_rw_t fi, u64 idx, int wr) {
    if (!bytes) return;
    tens_t t;
    if (!img_load(s, 0, ~(u64)0, &t)) return;
    int ek = elem_kind(s), eb = kind_bytes(ek);
    u64 nch = fi.n ? fi.n : (u64)t.c - fi.off;
    if (r.w == NOCLIP || !r.w) { r.x = 0; r.y = 0; r.w = (u64)t.w; r.h = (u64)t.h; }
    if (!bpc) bpc = layout == 0 ? nch * (u64)eb : (u64)eb;
    if (!bpr) bpr = layout == 0 ? r.w * nch * (u64)eb : r.w * (u64)eb;
    if (!bpi) bpi = bpr * r.h;
    u8 *b = bytes;
    for (u64 y = 0; y < r.h; y++)
        for (u64 x = 0; x < r.w; x++)
            for (u64 ch = 0; ch < nch; ch++) {
                u64 sx = r.x + x, sy = r.y + y, sc = fi.off + ch;
                if (sx >= (u64)t.w || sy >= (u64)t.h || sc >= (u64)t.c || idx >= (u64)t.n) continue;
                u8 *p = layout == 0 ? b + y * bpr + x * bpc + ch * (u64)eb : b + ch * bpi + y * bpr + x * (u64)eb;
                float *v = &t.p[TI(&t, idx, sy, sx, sc)];
                if (wr) *v = comp_rd(p, ek);
                else comp_wr(p, ek, *v);
            }
    if (wr) img_store(s, &t, 0, 0);
    tens_free(&t);
}
typedef struct { u64 off, n; } rwp_t;
static void im_read6(id s, SEL c, void *b, u64 l, u64 bpr, mtl_region_t r, mps_rw_t fi, u64 idx) { (void)c; img_rw(s, b, l, 0, bpr, 0, r, fi, idx, 0); }
static void im_write6(id s, SEL c, const void *b, u64 l, u64 bpr, mtl_region_t r, mps_rw_t fi, u64 idx) { (void)c; img_rw(s, (void *)b, l, 0, bpr, 0, r, fi, idx, 1); }
static void im_read7(id s, SEL c, void *b, u64 l, u64 bpr, u64 bpi, mtl_region_t r, mps_rw_t fi, u64 idx) { (void)c; img_rw(s, b, l, 0, bpr, bpi, r, fi, idx, 0); }
static void im_write7(id s, SEL c, const void *b, u64 l, u64 bpr, u64 bpi, mtl_region_t r, mps_rw_t fi, u64 idx) { (void)c; img_rw(s, (void *)b, l, 0, bpr, bpi, r, fi, idx, 1); }
static void im_write8(id s, SEL c, const void *b, u64 l, u64 bpc, u64 bpr, u64 bpi, mtl_region_t r, mps_rw_t fi, u64 idx) { (void)c; img_rw(s, (void *)b, l, bpc, bpr, bpi, r, fi, idx, 1); }
static void im_read3(id s, SEL c, void *b, u64 l, u64 idx) {
    (void)c;
    mtl_region_t r = {0, 0, 0, NOCLIP, NOCLIP, 1};
    mps_rw_t fi = {0, img_c(s)};
    img_rw(s, b, l, 0, 0, 0, r, fi, idx, 0);
}
static void im_write3(id s, SEL c, const void *b, u64 l, u64 idx) {
    (void)c;
    mtl_region_t r = {0, 0, 0, NOCLIP, NOCLIP, 1};
    mps_rw_t fi = {0, img_c(s)};
    img_rw(s, (void *)b, l, 0, 0, 0, r, fi, idx, 1);
}
/* pixelFormat do descritor: o da textura que o MPSImage criaria */
static u64 desc_pf(id s, SEL c) { (void)c; return fmt_pixel(BU(s, "channelFormat"), BU(s, "featureChannels")); }

/* ---- leitura e escrita dos tensores */
static int tex_slice_io(id img, u64 b, u64 sl, u8 *buf, u64 w, u64 h, u64 bpr, int wr) {
    id tex = BO(img, "texture");
    if (!tex) return 0;
    u64 sps = slices_per_image(img);
    u64 idx = BU(img, "_slice0") + b * sps + sl;
    if (MSG0(u64, tex, "textureType") == 2) idx = 0;
    if (wr) tex_wr(tex, idx, buf, w, h, bpr);
    else tex_rd(tex, idx, buf, w, h, bpr);
    return 1;
}
int img_load(id img, u64 choff, u64 chmax, tens_t *t) {
    memset(t, 0, sizeof *t);
    id tex = img ? BO(img, "texture") : 0;
    if (!tex) return 0;
    u64 w = img_w(img), h = img_h(img), fc = img_c(img), n = img_n(img);
    if (choff > fc) choff = fc;
    u64 nc = fc - choff;
    if (chmax < nc) nc = chmax;
    if (!tens_alloc(t, (int)n, (int)h, (int)w, (int)(nc ? nc : 1))) return 0;
    t->c = (int)nc;
    if (!nc) return 1;
    const pfi_t *p = pfi(MSG0(u64, tex, "pixelFormat"));
    if (!p) return 1;
    u64 bpr = w * (u64)p->bpp;
    u8 *buf = malloc(bpr * h);
    if (!buf) return 1;
    int cb = kind_bytes(p->kind);
    for (u64 b = 0; b < n; b++) {
        u64 s0 = choff / 4, s1 = (choff + nc + 3) / 4;
        for (u64 sl = s0; sl < s1; sl++) {
            tex_slice_io(img, b, sl, buf, w, h, bpr, 0);
            for (u64 y = 0; y < h; y++)
                for (u64 x = 0; x < w; x++)
                    for (int k = 0; k < p->nc; k++) {
                        u64 ch = sl * 4 + (u64)k;
                        if (ch < choff || ch >= choff + nc) continue;
                        int src = p->bgra && k < 3 ? 2 - k : k;
                        t->p[TI(t, b, y, x, ch - choff)] = comp_rd(buf + y * bpr + x * (u64)p->bpp + (u64)src * (u64)cb, p->kind);
                    }
        }
    }
    free(buf);
    return 1;
}
int img_store(id img, const tens_t *t, u64 dfo, const mtl_region_t *clip) {
    id tex = img ? BO(img, "texture") : 0;
    if (!tex || !t || !t->p) return 0;
    u64 w = img_w(img), h = img_h(img), fc = img_c(img), n = img_n(img);
    const pfi_t *p = pfi(MSG0(u64, tex, "pixelFormat"));
    if (!p) return 0;
    u64 bpr = w * (u64)p->bpp;
    u8 *buf = malloc(bpr * h);
    if (!buf) return 0;
    int cb = kind_bytes(p->kind);
    u64 x0 = 0, y0 = 0, x1 = w, y1 = h;
    if (clip && clip->w != NOCLIP) {
        x0 = clip->x; y0 = clip->y;
        x1 = clip->x + clip->w; y1 = clip->y + clip->h;
        if (x1 > w) x1 = w;
        if (y1 > h) y1 = h;
    }
    u64 nc = (u64)t->c;
    if (dfo + nc > fc) nc = dfo < fc ? fc - dfo : 0;
    for (u64 b = 0; b < n && b < (u64)t->n; b++) {
        u64 s0 = dfo / 4, s1 = (dfo + nc + 3) / 4;
        for (u64 sl = s0; sl < s1; sl++) {
            tex_slice_io(img, b, sl, buf, w, h, bpr, 0);
            for (u64 y = y0; y < y1; y++)
                for (u64 x = x0; x < x1; x++)
                    for (int k = 0; k < p->nc; k++) {
                        u64 ch = sl * 4 + (u64)k;
                        if (ch < dfo || ch >= dfo + nc || x >= (u64)t->w || y >= (u64)t->h) continue;
                        int dst = p->bgra && k < 3 ? 2 - k : k;
                        comp_wr(buf + y * bpr + x * (u64)p->bpp + (u64)dst * (u64)cb, p->kind, t->p[TI(t, b, y, x, ch - dfo)]);
                    }
            tex_slice_io(img, b, sl, buf, w, h, bpr, 1);
        }
    }
    free(buf);
    return 1;
}
/* textura crua: RGBA em float (um canal vira R, BGRA é reordenado) */
int tex_load_lvl(id tex, u64 lvl, tens_t *t) {
    memset(t, 0, sizeof *t);
    if (!tex) return 0;
    u64 w = tex_w(tex) >> lvl, h = tex_h(tex) >> lvl;
    if (!w) w = 1;
    if (!h) h = 1;
    const pfi_t *p = pfi(MSG0(u64, tex, "pixelFormat"));
    if (!p || !tens_alloc(t, 1, (int)h, (int)w, 4)) return 0;
    u64 bpr = w * (u64)p->bpp;
    u8 *buf = malloc(bpr * h);
    if (!buf) return 1;
    tex_rdl(tex, lvl, 0, buf, w, h, bpr);
    int cb = kind_bytes(p->kind);
    for (u64 y = 0; y < h; y++)
        for (u64 x = 0; x < w; x++) {
            float *o = &t->p[TI(t, 0, y, x, 0)];
            o[0] = o[1] = o[2] = 0; o[3] = 1;
            for (int k = 0; k < p->nc; k++) {
                int src = p->bgra && k < 3 ? 2 - k : k;
                o[k] = comp_rd(buf + y * bpr + x * (u64)p->bpp + (u64)src * (u64)cb, p->kind);
            }
        }
    free(buf);
    return 1;
}
int tex_store_lvl(id tex, u64 lvl, const tens_t *t, const mtl_region_t *clip) {
    if (!tex || !t || !t->p) return 0;
    u64 w = tex_w(tex) >> lvl, h = tex_h(tex) >> lvl;
    if (!w) w = 1;
    if (!h) h = 1;
    const pfi_t *p = pfi(MSG0(u64, tex, "pixelFormat"));
    if (!p) return 0;
    u64 bpr = w * (u64)p->bpp;
    u8 *buf = malloc(bpr * h);
    if (!buf) return 0;
    tex_rdl(tex, lvl, 0, buf, w, h, bpr);
    int cb = kind_bytes(p->kind);
    u64 x0 = 0, y0 = 0, x1 = w, y1 = h;
    if (clip && clip->w != NOCLIP) { x0 = clip->x; y0 = clip->y; x1 = clip->x + clip->w; y1 = clip->y + clip->h; }
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    for (u64 y = y0; y < y1 && y < (u64)t->h; y++)
        for (u64 x = x0; x < x1 && x < (u64)t->w; x++)
            for (int k = 0; k < p->nc; k++) {
                int dst = p->bgra && k < 3 ? 2 - k : k;
                float v = t->c == 1 ? t->p[TI(t, 0, y, x, 0)] : t->p[TI(t, 0, y, x, k < t->c ? k : t->c - 1)];
                comp_wr(buf + y * bpr + x * (u64)p->bpp + (u64)dst * (u64)cb, p->kind, v);
            }
    tex_wrl(tex, lvl, 0, buf, w, h, bpr);
    free(buf);
    return 1;
}

int tex_load(id tex, tens_t *t) { return tex_load_lvl(tex, 0, t); }
int tex_store(id tex, const tens_t *t, const mtl_region_t *clip) { return tex_store_lvl(tex, 0, t, clip); }

/* ================================================================ execução na ordem do command buffer */
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, id, u64); void *desc; void (*fn)(void *); void *arg; } jblk_t;
static struct { u64 reserved, size; } jblk_desc = {0, sizeof(jblk_t)};
static void jblk_invoke(void *b, id ev, u64 v) {
    (void)ev; (void)v;
    jblk_t *j = b;
    j->fn(j->arg);
    free(j);
}
static id real_cb(id cb) {
    if (!cb) return 0;
    if (!cx_responds(cb->isa, sel_registerName("encodeSignalEvent:value:")) &&
        cx_responds(cb->isa, sel_registerName("commandBuffer"))) {
        id r = MSG0(id, cb, "commandBuffer");
        if (r) return r;
    }
    return cb;
}
id mps_cb_dev(id cb) {
    id r = real_cb(cb);
    id d = r && cx_responds(r->isa, sel_registerName("device")) ? MSG0(id, r, "device") : 0;
    return d ? d : MTLCreateSystemDefaultDevice();
}
void mps_sched(id cb, void (*fn)(void *), void *arg) {
    id r = real_cb(cb);
    id dev = mps_cb_dev(cb);
    id ev = r && dev && cx_responds(r->isa, sel_registerName("encodeSignalEvent:value:")) ? MSG0(id, dev, "newSharedEvent") : 0;
    if (!ev) { fn(arg); return; }
    jblk_t *j = calloc(1, sizeof *j);
    if (!j) { objc_release(ev); fn(arg); return; }
    j->isa = _NSConcreteGlobalBlock;
    j->flags = 1 << 28;   /* BLOCK_IS_GLOBAL: o _Block_copy devolve o mesmo ponteiro; o invoke libera */
    j->invoke = jblk_invoke;
    j->desc = &jblk_desc;
    j->fn = fn;
    j->arg = arg;
    MSG(void, ev, "notifyListener:atValue:block:", (id)0, (u64)1, (void *)j);
    MSG(void, r, "encodeSignalEvent:value:", ev, (u64)1);
    objc_release(ev);
}

/* ================================================================ geometria e padding */
u64 pad_method(id k) {
    id p = BO(k, "padding");
    if (!p) p = BO(k, "paddingPolicy");
    if (!p) return 0x10;
    return cx_responds(p->isa, sel_registerName("paddingMethod")) ? MSG0(u64, p, "paddingMethod") : 0x10;
}
int pad_out(id k, int in, int ke, int s) {
    if (s < 1) s = 1;
    u64 m = pad_method(k) & 0x30;
    int o;
    if (m == 0x10) o = (in + s - 1) / s;
    else if (m == 0x20) o = (in + ke - 2) / s + 1;
    else o = in >= ke ? (in - ke) / s + 1 : 0;
    return o < 1 ? 1 : o;
}
void pad_offset(id k, int in, int out, int kw, int dil, int s, int axis, i64 *off) {
    u64 m = pad_method(k);
    if (dil < 1) dil = 1;
    if (kw < 1) kw = 1;
    int ke = (kw - 1) * dil + 1;
    i64 total = (i64)(out - 1) * s + ke - in;
    if (total < 0) total = 0;
    i64 left;
    u64 al = m & 3, rem = (m >> 2) & 3;
    if (al == 1) left = 0;
    else if (al == 2) left = total;
    else {
        int tl = axis == 0 ? (rem == 0 || rem == 2) : (rem == 0 || rem == 1);
        left = tl ? (total + 1) / 2 : total / 2;
    }
    *off = (i64)(kw / 2) * dil - left;
}

/* ================================================================ ops e encode genérico */
typedef struct { const char *cls; const mps_op_t *op; } opreg_t;
static opreg_t opregs[400];
static int nops;
void mps_op(const char *cls, const mps_op_t *op) { if (nops < 400) { opregs[nops].cls = cls; opregs[nops].op = op; nops++; } }
const mps_op_t *mps_op_of(id k) {
    for (cx_class_t *c = k ? k->isa : 0; c; c = c->super) {
        const char *cn = cx_class_name(c);
        if (!cn) continue;
        for (int i = nops; i-- > 0;) if (!strcmp(opregs[i].cls, cn)) return opregs[i].op;
    }
    return 0;
}
static void job_free(mjob_t *j) {
    for (int i = 0; i < j->nsrc; i++) { tens_free(&j->in[i]); if (j->src[i]) objc_release(j->src[i]); }
    tens_free(&j->out);
    if (j->k) objc_release(j->k);
    if (j->dst) objc_release(j->dst);
    if (j->state) objc_release(j->state);
    if (j->dstate) objc_release(j->dstate);
    if (j->labels) objc_release(j->labels);
    if (j->cbuf) objc_release(j->cbuf);
    free(j);
}
static void job_run(void *a) {
    mjob_t *j = a;
    u64 so[MAXSRC], sm[MAXSRC];
    for (int i = 0; i < j->nsrc; i++) { so[i] = 0; sm[i] = ~(u64)0; }
    if (j->op->kind == OPK_UNARY) {
        so[0] = BU(j->k, "sourceFeatureChannelOffset");
        sm[0] = BU(j->k, "sourceFeatureChannelMaxCount");
    } else if (j->op->kind == OPK_BINARY || j->op->kind == OPK_GRAD) {
        so[0] = BU(j->k, "primarySourceFeatureChannelOffset");
        sm[0] = BU(j->k, "primarySourceFeatureChannelMaxCount");
        if (j->nsrc > 1) { so[1] = BU(j->k, "secondarySourceFeatureChannelOffset"); sm[1] = BU(j->k, "secondarySourceFeatureChannelMaxCount"); }
    } else if (j->op->kind == OPK_MULTI) {
        for (int i = 0; i < j->nsrc; i++) {
            char k1[48], k2[48];
            snprintf(k1, sizeof k1, "_sfo%d", i);
            snprintf(k2, sizeof k2, "_smax%d", i);
            so[i] = BU(j->k, k1);
            sm[i] = bg_has(j->k, mk(k2)) ? BU(j->k, k2) : ~(u64)0;
        }
    }
    for (int i = 0; i < j->nsrc; i++) if (j->src[i]) img_load(j->src[i], so[i], sm[i] ? sm[i] : ~(u64)0, &j->in[i]);
    int w = (int)img_w(j->dst), h = (int)img_h(j->dst), c = (int)img_c(j->dst), ow, oh, oc;
    ow = w; oh = h; oc = c - (int)j->dfo;
    if (j->op->shape) { j->op->shape(j->k, j->in, j->nsrc, j->state, &ow, &oh, &oc); }
    if (oc > c - (int)j->dfo) oc = c - (int)j->dfo;
    if (oc < 1) oc = 1;
    int n = (int)img_n(j->dst);
    tens_alloc(&j->out, n, h, w, oc);
    j->op->run(j);
    if (!j->skip_store) img_store(j->dst, &j->out, j->dfo, &j->clip);
    job_free(j);
}
static mjob_t *job_new(id k, id cb, id dst) {
    mjob_t *j = calloc(1, sizeof *j);
    j->k = objc_retain(k);
    j->dst = dst ? objc_retain(dst) : 0;
    j->cbuf = cb ? objc_retain(cb) : 0;
    j->op = mps_op_of(k);
    bg_get_b(k, mk("clipRect"), &j->clip, sizeof j->clip);
    j->dfo = BU(k, "destinationFeatureChannelOffset");
    return j;
}
static void job_add_src(mjob_t *j, id s, const char *offk, const char *edgek, const char *sxk, const char *syk) {
    int i = j->nsrc++;
    j->src[i] = s ? objc_retain(s) : 0;
    if (offk) bg_get_b(j->k, mk(offk), &j->off[i], sizeof j->off[i]);
    j->edge[i] = edgek ? BU(j->k, edgek) : 0;
    j->sx[i] = sxk ? BU(j->k, sxk) : 1;
    j->sy[i] = syk ? BU(j->k, syk) : 1;
    if (!j->sx[i]) j->sx[i] = 1;
    if (!j->sy[i]) j->sy[i] = 1;
}
void mps_encode_unary(id k, id cb, id src, id state, id dst) {
    const mps_op_t *op = mps_op_of(k);
    if (!op || !src || !dst) return;
    mjob_t *j = job_new(k, cb, dst);
    job_add_src(j, src, "offset", "edgeMode", "strideInPixelsX", "strideInPixelsY");
    j->dstate = state ? objc_retain(state) : 0;
    mps_sched(cb, job_run, j);
}
void mps_encode_binary(id k, id cb, id a, id b, id state, id dst) {
    const mps_op_t *op = mps_op_of(k);
    if (!op || !a || !dst) return;
    mjob_t *j = job_new(k, cb, dst);
    job_add_src(j, a, "primaryOffset", "primaryEdgeMode", "primaryStrideInPixelsX", "primaryStrideInPixelsY");
    job_add_src(j, b, "secondaryOffset", "secondaryEdgeMode", "secondaryStrideInPixelsX", "secondaryStrideInPixelsY");
    j->dstate = state ? objc_retain(state) : 0;
    mps_sched(cb, job_run, j);
}
void mps_encode_grad(id k, id cb, id grad, id src, id state, id dst) {
    const mps_op_t *op = mps_op_of(k);
    if (!op || !grad || !dst) return;
    mjob_t *j = job_new(k, cb, dst);
    job_add_src(j, grad, "primaryOffset", "primaryEdgeMode", "primaryStrideInPixelsX", "primaryStrideInPixelsY");
    job_add_src(j, src, "secondaryOffset", "secondaryEdgeMode", "secondaryStrideInPixelsX", "secondaryStrideInPixelsY");
    j->state = state ? objc_retain(state) : 0;
    mps_sched(cb, job_run, j);
}
void mps_encode_multi(id k, id cb, id srcs, id dst) {
    const mps_op_t *op = mps_op_of(k);
    if (!op || !srcs || !dst) return;
    mjob_t *j = job_new(k, cb, dst);
    for (u64 i = 0; i < arr_n(srcs) && i < MAXSRC; i++) {
        char ko[32], ke[32];
        snprintf(ko, sizeof ko, "_off%d", (int)i);
        snprintf(ke, sizeof ke, "_edge%d", (int)i);
        job_add_src(j, arr_at(srcs, i), ko, ke, 0, 0);
    }
    mps_sched(cb, job_run, j);
}
/* tamanho do destino que o kernel produz para estas entradas */
static void dst_dims(id k, id *src, int nsrc, id state, u64 *w, u64 *h, u64 *c, u64 *n, u64 *fmt) {
    const mps_op_t *op = mps_op_of(k);
    tens_t in[MAXSRC];
    memset(in, 0, sizeof in);
    for (int i = 0; i < nsrc && i < MAXSRC; i++) {
        if (!src[i]) continue;
        in[i].n = (int)img_n(src[i]); in[i].h = (int)img_h(src[i]); in[i].w = (int)img_w(src[i]); in[i].c = (int)img_c(src[i]);
        if (op && op->kind == OPK_UNARY && i == 0) {
            u64 so = BU(k, "sourceFeatureChannelOffset"), sm = BU(k, "sourceFeatureChannelMaxCount");
            int cc = in[i].c - (int)so;
            if (sm && (u64)cc > sm) cc = (int)sm;
            in[i].c = cc > 0 ? cc : 0;
        }
    }
    int ow = in[0].w, oh = in[0].h, oc = in[0].c;
    if (op && op->shape) op->shape(k, in, nsrc, state, &ow, &oh, &oc);
    *w = (u64)(ow > 0 ? ow : 1); *h = (u64)(oh > 0 ? oh : 1); *c = (u64)(oc > 0 ? oc : 1);
    *n = src[0] ? img_n(src[0]) : 1;
    *fmt = src[0] ? img_fmt(src[0]) : 3;
    if (*fmt == 1 || *fmt == 2) *fmt = 3;   /* resultados de rede: Float16 */
}
static id desc_for(id k, id *src, int nsrc, id state) {
    u64 w, h, c, n, f;
    dst_dims(k, src, nsrc, state, &w, &h, &c, &n, &f);
    c += BU(k, "destinationFeatureChannelOffset");
    id d = img_desc(f, w, h, c, n);
    id p = BO(k, "padding");
    if (p && (pad_method(k) & (1u << 14)) &&
        cx_responds(p->isa, sel_registerName("destinationImageDescriptorForSourceImages:sourceStates:forKernel:suggestedDescriptor:"))) {
        id a = mps_arr();
        for (int i = 0; i < nsrc; i++) if (src[i]) MSG(void, a, "addObject:", src[i]);
        id st = state ? MSG(id, (id)cx_class_named("NSArray"), "arrayWithObject:", state) : 0;
        id r = MSG(id, p, "destinationImageDescriptorForSourceImages:sourceStates:forKernel:suggestedDescriptor:", a, st, k, d);
        objc_release(a);
        if (r) d = r;
    }
    return d;
}
id mps_dst_for(id k, id cb, id *src, int nsrc, id state) {
    id d = desc_for(k, src, nsrc, state);
    id al = BO(k, "destinationImageAllocator");
    if (al && cx_responds(al->isa, sel_registerName("imageForCommandBuffer:imageDescriptor:kernel:"))) {
        id i = MSG(id, al, "imageForCommandBuffer:imageDescriptor:kernel:", cb, d, k);
        if (i) return objc_retain(i);
    }
    return img_new_like(mps_cb_dev(cb), d);
}
/* o encode que devolve a imagem calcula o offset pela política de padding */
static void auto_offset_unary(id k, id src) {
    if (bg_has(k, mk("_offset_set"))) return;
    int kw = (int)MSG0(u64, k, "kernelWidth"), kh = (int)MSG0(u64, k, "kernelHeight");
    int dx = (int)BU(k, "dilationRateX"), dy = (int)BU(k, "dilationRateY");
    int sx = (int)BU(k, "strideInPixelsX"), sy = (int)BU(k, "strideInPixelsY");
    u64 w, h, c, n, f;
    id s[1] = {src};
    dst_dims(k, s, 1, 0, &w, &h, &c, &n, &f);
    mps_off_t o = {0, 0, 0};
    pad_offset(k, (int)img_w(src), (int)w, kw, dx, sx, 0, &o.x);
    pad_offset(k, (int)img_h(src), (int)h, kh, dy, sy, 1, &o.y);
    bg_set_b(k, mk("offset"), &o, sizeof o);
}
static void S_offset(id s, SEL c, mps_off_t v) { (void)c; bg_set_b(s, mk("offset"), &v, sizeof v); SU(s, "_offset_set", 1); }
static void S_poffset(id s, SEL c, mps_off_t v) { (void)c; bg_set_b(s, mk("primaryOffset"), &v, sizeof v); SU(s, "_poffset_set", 1); }

id mps_state_new(const char *cls, id fwd, id src, id dst) {
    id s = mps_new(cls);
    if (!s) return 0;
    if (fwd) SO(s, "_fwd", fwd);
    if (src) SO(s, "_src", src);
    if (dst) SO(s, "_dst", dst);
    return s;
}
static id result_state(id k, id *src, int nsrc, id dst) {
    const mps_op_t *op = mps_op_of(k);
    return op && op->mkstate ? op->mkstate(k, src, nsrc, dst) : 0;
}

/* ---- MPSCNNKernel */
static void ck_enc(id k, SEL c, id cb, id src, id dst) { (void)c; mps_encode_unary(k, cb, src, 0, dst); }
static void ck_enc_st(id k, SEL c, id cb, id src, id st, id dst) { (void)c; mps_encode_unary(k, cb, src, st, dst); }
static void ck_encb(id k, SEL c, id cb, id srcs, id dsts) {
    (void)c;
    for (u64 i = 0; i < arr_n(srcs) && i < arr_n(dsts); i++) mps_encode_unary(k, cb, arr_at(srcs, i), 0, arr_at(dsts, i));
}
static void ck_encb_st(id k, SEL c, id cb, id srcs, id sts, id dsts) {
    (void)c;
    for (u64 i = 0; i < arr_n(srcs) && i < arr_n(dsts); i++) mps_encode_unary(k, cb, arr_at(srcs, i), arr_at(sts, i), arr_at(dsts, i));
}
static id ck_enc_ret_st(id k, SEL c, id cb, id src, id *outst, BOOL temp) {
    (void)c; (void)temp;
    if (!src) return 0;
    auto_offset_unary(k, src);
    id s[1] = {src};
    id d = mps_dst_for(k, cb, s, 1, 0);
    if (!d) return 0;
    id st = outst ? result_state(k, s, 1, d) : 0;
    mps_encode_unary(k, cb, src, st, d);
    if (outst) *outst = st ? objc_autorelease(st) : 0;
    return objc_autorelease(d);
}
static id ck_enc_ret(id k, SEL c, id cb, id src) { return ck_enc_ret_st(k, c, cb, src, 0, NO); }
static id ck_encb_ret_st(id k, SEL c, id cb, id srcs, id *outst, BOOL temp) {
    id a = mps_arr(), sa = outst ? mps_arr() : 0;
    for (u64 i = 0; i < arr_n(srcs); i++) {
        id st = 0;
        id d = ck_enc_ret_st(k, c, cb, arr_at(srcs, i), sa ? &st : 0, temp);
        if (d) MSG(void, a, "addObject:", d);
        if (sa && st) MSG(void, sa, "addObject:", st);
    }
    if (outst) *outst = objc_autorelease(sa);
    return objc_autorelease(a);
}
static id ck_encb_ret(id k, SEL c, id cb, id srcs) { return ck_encb_ret_st(k, c, cb, srcs, 0, NO); }
static id ck_rstate(id k, SEL c, id src, id states, id dst) { (void)c; (void)states; id s[1] = {src}; id r = result_state(k, s, 1, dst); return r ? objc_autorelease(r) : 0; }
static id ck_rstate_b(id k, SEL c, id srcs, id states, id dsts) {
    if (!mps_op_of(k) || !mps_op_of(k)->mkstate) return 0;
    id a = mps_arr();
    for (u64 i = 0; i < arr_n(srcs); i++) { id r = ck_rstate(k, c, arr_at(srcs, i), arr_at(states, i), arr_at(dsts, i)); if (r) MSG(void, a, "addObject:", r); }
    return objc_autorelease(a);
}
static id ck_trstate(id k, SEL c, id cb, id src, id states, id dst) { (void)cb; id r = ck_rstate(k, c, src, states, dst); if (r) SU(r, "isTemporary", 1); return r; }
static id ck_trstate_b(id k, SEL c, id cb, id srcs, id states, id dsts) { (void)cb; return ck_rstate_b(k, c, srcs, states, dsts); }
static BOOL ret_no2(id k, SEL c) { (void)k; (void)c; return NO; }
static id ck_desc(id k, SEL c, id srcs, id states) {
    (void)c;
    id s[MAXSRC] = {0};
    int n = 0;
    for (u64 i = 0; i < arr_n(srcs) && n < MAXSRC; i++) s[n++] = arr_at(srcs, i);
    if (!n) return 0;
    return desc_for(k, s, n, arr_at(states, 0));
}
static u64 ck_storage(id k, SEL c, id src, id states, id dst) {
    (void)c; (void)states;
    if (dst) return img_w(dst) * img_h(dst) * img_c(dst) * img_n(dst) * 4;
    u64 w, h, cc, n, f;
    id s[1] = {src};
    if (!src) return 0;
    dst_dims(k, s, 1, 0, &w, &h, &cc, &n, &f);
    return w * h * cc * n * 4;
}
static u64 ck_storage_b(id k, SEL c, id srcs, id states, id dsts) {
    u64 t = 0;
    for (u64 i = 0; i < arr_n(srcs); i++) t += ck_storage(k, c, arr_at(srcs, i), arr_at(states, i), arr_at(dsts, i));
    return t;
}
static BOOL ck_backwards(id k, SEL c) { (void)c; return mps_op_of(k) && mps_op_of(k)->kind == OPK_GRAD; }

/* ---- MPSCNNBinaryKernel */
static void bk_enc(id k, SEL c, id cb, id a, id b, id dst) {
    (void)c;
    if (mps_op_of(k) && mps_op_of(k)->kind == OPK_GRAD) mps_encode_grad(k, cb, a, b, 0, dst);
    else mps_encode_binary(k, cb, a, b, 0, dst);
}
static void bk_encb(id k, SEL c, id cb, id as, id bs, id ds) { for (u64 i = 0; i < arr_n(as) && i < arr_n(ds); i++) bk_enc(k, c, cb, arr_at(as, i), arr_at(bs, i), arr_at(ds, i)); }
static void auto_offset_binary(id k, id a, id b) {
    if (bg_has(k, mk("_poffset_set"))) return;
    int kw = (int)BU(k, "primaryKernelWidth"), kh = (int)BU(k, "primaryKernelHeight");
    int dx = (int)BU(k, "primaryDilationRateX"), dy = (int)BU(k, "primaryDilationRateY");
    u64 w, h, c, n, f;
    id s[2] = {a, b};
    dst_dims(k, s, 2, 0, &w, &h, &c, &n, &f);
    mps_off_t o = {0, 0, 0};
    pad_offset(k, (int)img_w(a), (int)w, kw, dx, (int)BU(k, "primaryStrideInPixelsX"), 0, &o.x);
    pad_offset(k, (int)img_h(a), (int)h, kh, dy, (int)BU(k, "primaryStrideInPixelsY"), 1, &o.y);
    bg_set_b(k, mk("primaryOffset"), &o, sizeof o);
}
static id bk_enc_ret_st(id k, SEL c, id cb, id a, id b, id *outst, BOOL temp) {
    (void)c; (void)temp;
    if (!a) return 0;
    auto_offset_binary(k, a, b);
    id s[2] = {a, b};
    id d = mps_dst_for(k, cb, s, 2, 0);
    if (!d) return 0;
    id st = outst ? result_state(k, s, 2, d) : 0;
    mps_encode_binary(k, cb, a, b, st, d);
    if (outst) *outst = st ? objc_autorelease(st) : 0;
    return objc_autorelease(d);
}
static id bk_enc_ret(id k, SEL c, id cb, id a, id b) { return bk_enc_ret_st(k, c, cb, a, b, 0, NO); }
static id bk_encb_ret_st(id k, SEL c, id cb, id as, id bs, id *outst, BOOL temp) {
    id r = mps_arr(), sa = outst ? mps_arr() : 0;
    for (u64 i = 0; i < arr_n(as); i++) {
        id st = 0;
        id d = bk_enc_ret_st(k, c, cb, arr_at(as, i), arr_at(bs, i), sa ? &st : 0, temp);
        if (d) MSG(void, r, "addObject:", d);
        if (sa && st) MSG(void, sa, "addObject:", st);
    }
    if (outst) *outst = objc_autorelease(sa);
    return objc_autorelease(r);
}
static id bk_encb_ret(id k, SEL c, id cb, id as, id bs) { return bk_encb_ret_st(k, c, cb, as, bs, 0, NO); }
static id bk_rstate(id k, SEL c, id a, id b, id states, id dst) { (void)c; (void)states; id s[2] = {a, b}; id r = result_state(k, s, 2, dst); return r ? objc_autorelease(r) : 0; }
static id bk_rstate_b(id k, SEL c, id as, id bs, id states, id ds) {
    if (!mps_op_of(k) || !mps_op_of(k)->mkstate) return 0;
    id r = mps_arr();
    for (u64 i = 0; i < arr_n(as); i++) { id x = bk_rstate(k, c, arr_at(as, i), arr_at(bs, i), states, arr_at(ds, i)); if (x) MSG(void, r, "addObject:", x); }
    return objc_autorelease(r);
}
static id bk_trstate(id k, SEL c, id cb, id a, id b, id states, id dst) { (void)cb; return bk_rstate(k, c, a, b, states, dst); }
static id bk_trstate_b(id k, SEL c, id cb, id as, id bs, id states, id ds) { (void)cb; return bk_rstate_b(k, c, as, bs, states, ds); }
static u64 bk_storage(id k, SEL c, id a, id b, id states, id dst) {
    (void)c; (void)states;
    if (dst) return img_w(dst) * img_h(dst) * img_c(dst) * img_n(dst) * 4;
    u64 w, h, cc, n, f;
    id s[2] = {a, b};
    if (!a) return 0;
    dst_dims(k, s, 2, 0, &w, &h, &cc, &n, &f);
    return w * h * cc * n * 4;
}
static u64 bk_storage_b(id k, SEL c, id as, id bs, id states, id ds) {
    u64 t = 0;
    for (u64 i = 0; i < arr_n(as); i++) t += bk_storage(k, c, arr_at(as, i), arr_at(bs, i), states, arr_at(ds, i));
    return t;
}

/* ---- MPSCNNGradientKernel */
static id gk_enc_ret(id k, SEL c, id cb, id grad, id src, id st) {
    (void)c;
    if (!grad) return 0;
    id s[2] = {grad, src};
    id d = mps_dst_for(k, cb, s, 2, st);
    if (!d) return 0;
    mps_encode_grad(k, cb, grad, src, st, d);
    return objc_autorelease(d);
}
static void gk_enc(id k, SEL c, id cb, id grad, id src, id st, id dst) { (void)c; mps_encode_grad(k, cb, grad, src, st, dst); }
static id gk_encb_ret(id k, SEL c, id cb, id grads, id srcs, id sts) {
    id r = mps_arr();
    for (u64 i = 0; i < arr_n(grads); i++) { id d = gk_enc_ret(k, c, cb, arr_at(grads, i), arr_at(srcs, i), arr_at(sts, i)); if (d) MSG(void, r, "addObject:", d); }
    return objc_autorelease(r);
}
static void gk_encb(id k, SEL c, id cb, id grads, id srcs, id sts, id dsts) {
    (void)c;
    for (u64 i = 0; i < arr_n(grads) && i < arr_n(dsts); i++) mps_encode_grad(k, cb, arr_at(grads, i), arr_at(srcs, i), arr_at(sts, i), arr_at(dsts, i));
}

/* ---- MPSCNNMultiaryKernel: parâmetros por índice */
static const char *mkey(const char *p, u64 i) { char b[48]; snprintf(b, sizeof b, "%s%d", p, (int)i); return mk(b); }
static mps_off_t mk_off_at(id k, SEL c, u64 i) { (void)c; mps_off_t o; bg_get_b(k, mkey("_off", i), &o, sizeof o); return o; }
static void mk_set_off(id k, SEL c, mps_off_t o, u64 i) { (void)c; bg_set_b(k, mkey("_off", i), &o, sizeof o); }
#define MKIDX(nome, pref, def) \
    static u64 mk_##nome(id k, SEL c, u64 i) { (void)c; return bg_has(k, mkey(pref, i)) ? bg_u(k, mkey(pref, i)) : (def); } \
    static void mk_set_##nome(id k, SEL c, u64 v, u64 i) { (void)c; bg_set_u(k, mkey(pref, i), v); }
MKIDX(sfo, "_sfo", 0)
MKIDX(smax, "_smax", ~(u64)0)
MKIDX(edge, "_edge", 0)
MKIDX(kw, "_kw", 1)
MKIDX(kh, "_kh", 1)
MKIDX(sx, "_sx", 1)
MKIDX(sy, "_sy", 1)
MKIDX(dx, "_dx", 1)
MKIDX(dy, "_dy", 1)
static void mk_enc(id k, SEL c, id cb, id srcs, id dst) { (void)c; mps_encode_multi(k, cb, srcs, dst); }
static void mk_encb(id k, SEL c, id cb, id batches, id dsts) {
    (void)c;
    for (u64 i = 0; i < arr_n(dsts); i++) {
        id a = mps_arr();
        for (u64 s = 0; s < arr_n(batches); s++) { id im = arr_at(arr_at(batches, s), i); if (im) MSG(void, a, "addObject:", im); }
        mps_encode_multi(k, cb, a, arr_at(dsts, i));
        objc_release(a);
    }
}
static id mk_enc_ret_st(id k, SEL c, id cb, id srcs, id *outst, BOOL temp) {
    (void)c; (void)temp;
    id s[MAXSRC] = {0};
    int n = 0;
    for (u64 i = 0; i < arr_n(srcs) && n < MAXSRC; i++) s[n++] = arr_at(srcs, i);
    if (!n) return 0;
    id d = mps_dst_for(k, cb, s, n, 0);
    if (!d) return 0;
    if (outst) { id st = result_state(k, s, n, d); *outst = st ? objc_autorelease(st) : 0; }
    mps_encode_multi(k, cb, srcs, d);
    return objc_autorelease(d);
}
static id mk_enc_ret(id k, SEL c, id cb, id srcs) { return mk_enc_ret_st(k, c, cb, srcs, 0, NO); }
static id mk_encb_ret_st(id k, SEL c, id cb, id batches, id *outst, BOOL temp) {
    id r = mps_arr(), sa = outst ? mps_arr() : 0;
    u64 n = arr_n(arr_at(batches, 0));
    for (u64 i = 0; i < n; i++) {
        id a = mps_arr();
        for (u64 s = 0; s < arr_n(batches); s++) { id im = arr_at(arr_at(batches, s), i); if (im) MSG(void, a, "addObject:", im); }
        id st = 0;
        id d = mk_enc_ret_st(k, c, cb, a, sa ? &st : 0, temp);
        if (d) MSG(void, r, "addObject:", d);
        if (sa && st) MSG(void, sa, "addObject:", st);
        objc_release(a);
    }
    if (outst) *outst = objc_autorelease(sa);
    return objc_autorelease(r);
}
static id mk_encb_ret(id k, SEL c, id cb, id batches) { return mk_encb_ret_st(k, c, cb, batches, 0, NO); }
static id mk_rstate(id k, SEL c, id srcs, id states, id dst) {
    (void)c; (void)states;
    id s[MAXSRC] = {0};
    int n = 0;
    for (u64 i = 0; i < arr_n(srcs) && n < MAXSRC; i++) s[n++] = arr_at(srcs, i);
    id r = result_state(k, s, n, dst);
    return r ? objc_autorelease(r) : 0;
}
static id mk_rstate_b(id k, SEL c, id batches, id states, id dsts) { (void)k; (void)c; (void)batches; (void)states; (void)dsts; return 0; }
static id mk_trstate(id k, SEL c, id cb, id srcs, id states, id dst) { (void)cb; return mk_rstate(k, c, srcs, states, dst); }
static id mk_trstate_b(id k, SEL c, id cb, id b, id st, id d) { (void)cb; return mk_rstate_b(k, c, b, st, d); }
static id mk_init_n(id k, SEL c, id dev, u64 n) { (void)c; bolsa(k, 1); mps_kernel_init(k, dev); SO(k, "device", dev); SU(k, "sourceCount", n); return k; }

/* ---- MPSNNDefaultPadding */
static u64 dp_method(id s, SEL c) { (void)c; return BU(s, "method"); }
static id dp_label(id s, SEL c) {
    (void)c;
    char b[96];
    u64 m = BU(s, "method");
    snprintf(b, sizeof b, "MPSNNDefaultPadding(0x%llx)", (unsigned long long)m);
    return objc_autorelease(cx_str(b));
}
static id dp_tf_avg(id cls, SEL c) {
    (void)c;
    id p = MSG0(id, cls, "alloc");
    bolsa(p, 1);
    SU(p, "method", 0x10 | (1u << 14) | (1u << 15));   /* "same" e as bordas excluídas da média */
    return objc_autorelease(p);
}
static id dp_tf_avg_valid(id cls, SEL c) {
    (void)c;
    id p = MSG0(id, cls, "alloc");
    bolsa(p, 1);
    SU(p, "method", 0x00 | (1u << 14) | (1u << 15));
    return objc_autorelease(p);
}
static id dp_desc(id s, SEL c, id srcs, id states, id k, id sug) { (void)s; (void)c; (void)srcs; (void)states; (void)k; return sug; }
static BOOL ret_yes2(id s, SEL c) { (void)s; (void)c; return YES; }

/* ================================================================ registro */
static void reg_table(void) {
    cx_class_t *bc = cx_class_named("MOSMPSBolsa");
    (void)bc;
    for (u64 i = 0; i < NMT; i++) {
        const mt_t *t = &MTAB[i];
        cx_class_t *k = t->c ? t->c : cx_class_named(t->name);
        if (t->c && !cx_class_named(t->name)) {
            cx_class_t *sup = cx_class_named(t->super);
            if (!sup) { cx_fdprintf(2, "mps_onda14: sem a superclasse %s de %s\n", t->super, t->name); continue; }
            cx_define_class(t->c, t->m, t->name, sup, 0);
        }
        if (!k) continue;
        mt_cls[i] = k;
        for (const char *const *p = t->props; *p; p++) {
            const char *s = *p;
            char ty = s[0], ro = s[1], cp = s[2];
            const char *a = s + 4, *b = strchr(a, ':');
            if (!b) continue;
            char name[96], getter[96];
            u64 l = (u64)(b - a);
            if (l >= sizeof name) continue;
            memcpy(name, a, l); name[l] = 0;
            snprintf(getter, sizeof getter, "%s", b + 1);
            const char *key = mk(name);
            void *g = getter_for(ty);
            if (!g) continue;
            kmap_put(mk(getter), key);
            cx_add_method(k, getter, g);
            if (ro == 'w') {
                char set[112];
                snprintf(set, sizeof set, "set%c%s:", name[0] >= 'a' && name[0] <= 'z' ? name[0] - 32 : name[0], name + 1);
                kmap_put(mk(set), key);
                cx_add_method(k, set, setter_for(ty, cp == 'c'));
            }
        }
        for (const mi_t *m = t->meths; m->sel; m++) {
            if (m->kind == '-') cx_add_method(k, m->sel, TR_INIT[m->tr]);
            else cx_add_cmethod(k, m->sel, TR_FAB[m->tr]);
        }
        if (t->copyable) { cx_add_method(k, "copyWithZone:", (void *)g_copy); cx_add_method(k, "copy", (void *)g_copy0); }
    }
}
#define A(cls, sel, f) do { cx_class_t *_k = cx_class_named(cls); if (_k) cx_add_method(_k, sel, (void *)(f)); } while (0)
#define AC(cls, sel, f) do { cx_class_t *_k = cx_class_named(cls); if (_k) cx_add_cmethod(_k, sel, (void *)(f)); } while (0)
cx_class_t MOSMPSImageAllocator_c __asm__("OBJC_CLASS_$_MOSMPSImageAllocator");
cx_class_t MOSMPSImageAllocator_m __asm__("OBJC_METACLASS_$_MOSMPSImageAllocator");
void cx_mps_onda14_ops_init(void);
void cx_mps_onda14_grad_init(void);
void cx_mps_onda14_img_init(void);
void cx_mps_onda14_grafo_init(void);
void cx_mps_onda14_mat_init(void);
void cx_mps_onda14_init(void) {
    static int done;
    if (done) return;
    done = 1;
    cx_metal_init();
    cx_class_t *ob = cx_class_named("NSObject");
    if (!cx_class_named("MPSKernel") || !cx_class_named("MPSImage")) {
        cx_fdprintf(2, "mps_onda14: MPSKernel/MPSImage ainda não existem; registre depois do cx_corpus_classes_init\n");
        return;
    }
    cx_define_class(&MOSMPSBolsa_c, &MOSMPSBolsa_m, "MOSMPSBolsa", ob, (u32)(sizeof(bolsa_t) - sizeof(cx_class_t *)));
    cx_add_method(&MOSMPSBolsa_c, "dealloc", (void *)bolsa_dealloc);
    cx_define_class(&MOSMPSImageAllocator_c, &MOSMPSImageAllocator_m, "MOSMPSImageAllocator", ob, 0);
    cx_add_method(&MOSMPSImageAllocator_c, "imageForCommandBuffer:imageDescriptor:kernel:", (void *)alloc_image);
    cx_add_method(&MOSMPSImageAllocator_c, "imageBatchForCommandBuffer:imageDescriptor:kernel:count:", (void *)alloc_batch);
    reg_table();

    /* imagens */
    mps_hook("MPSImage", hk_image);
    mps_hook("MPSTemporaryImage", hk_tmpimage);
    A("MPSImage", "init", img_init_plain);
    AC("MPSImage", "defaultAllocator", img_default_alloc);
    AC("MPSTemporaryImage", "defaultAllocator", img_default_alloc);
    A("MPSImage", "batchRepresentation", img_batch);
    A("MPSImage", "batchRepresentationWithSubRange:", img_batch_range);
    A("MPSImage", "subImageWithFeatureChannelRange:", img_sub);
    A("MPSImage", "resourceSize", img_res_size);
    A("MPSImage", "setPurgeableState:", img_purge);
    A("MPSImage", "synchronizeOnCommandBuffer:", img_sync);
    A("MPSImage", "readBytes:dataLayout:imageIndex:", im_read3);
    A("MPSImage", "writeBytes:dataLayout:imageIndex:", im_write3);
    A("MPSImage", "readBytes:dataLayout:bytesPerRow:region:featureChannelInfo:imageIndex:", im_read6);
    A("MPSImage", "writeBytes:dataLayout:bytesPerRow:region:featureChannelInfo:imageIndex:", im_write6);
    A("MPSImage", "readBytes:dataLayout:bytesPerRow:bytesPerImage:region:featureChannelInfo:imageIndex:", im_read7);
    A("MPSImage", "writeBytes:dataLayout:bytesPerRow:bytesPerImage:region:featureChannelInfo:imageIndex:", im_write7);
    A("MPSImage", "writeBytes:dataLayout:bytesPerColumn:bytesPerRow:bytesPerImage:region:featureChannelInfo:imageIndex:", im_write8);
    A("MPSImageDescriptor", "pixelFormat", desc_pf);

    /* kernels de rede */
    const char *ck = "MPSCNNKernel";
    A(ck, "encodeToCommandBuffer:sourceImage:destinationImage:", ck_enc);
    A(ck, "encodeToCommandBuffer:sourceImage:destinationState:destinationImage:", ck_enc_st);
    A(ck, "encodeBatchToCommandBuffer:sourceImages:destinationImages:", ck_encb);
    A(ck, "encodeBatchToCommandBuffer:sourceImages:destinationStates:destinationImages:", ck_encb_st);
    A(ck, "encodeToCommandBuffer:sourceImage:", ck_enc_ret);
    A(ck, "encodeToCommandBuffer:sourceImage:destinationState:destinationStateIsTemporary:", ck_enc_ret_st);
    A(ck, "encodeBatchToCommandBuffer:sourceImages:", ck_encb_ret);
    A(ck, "encodeBatchToCommandBuffer:sourceImages:destinationStates:destinationStateIsTemporary:", ck_encb_ret_st);
    A(ck, "resultStateForSourceImage:sourceStates:destinationImage:", ck_rstate);
    A(ck, "resultStateBatchForSourceImage:sourceStates:destinationImage:", ck_rstate_b);
    A(ck, "temporaryResultStateForCommandBuffer:sourceImage:sourceStates:destinationImage:", ck_trstate);
    A(ck, "temporaryResultStateBatchForCommandBuffer:sourceImage:sourceStates:destinationImage:", ck_trstate_b);
    A(ck, "isResultStateReusedAcrossBatch", ret_no2);
    A(ck, "appendBatchBarrier", ret_no2);
    A(ck, "destinationImageDescriptorForSourceImages:sourceStates:", ck_desc);
    A(ck, "encodingStorageSizeForSourceImage:sourceStates:destinationImage:", ck_storage);
    A(ck, "batchEncodingStorageSizeForSourceImage:sourceStates:destinationImage:", ck_storage_b);
    A(ck, "isBackwards", ck_backwards);
    A(ck, "setOffset:", S_offset);
    const char *bk = "MPSCNNBinaryKernel";
    A(bk, "encodeToCommandBuffer:primaryImage:secondaryImage:destinationImage:", bk_enc);
    A(bk, "encodeBatchToCommandBuffer:primaryImages:secondaryImages:destinationImages:", bk_encb);
    A(bk, "encodeToCommandBuffer:primaryImage:secondaryImage:", bk_enc_ret);
    A(bk, "encodeBatchToCommandBuffer:primaryImages:secondaryImages:", bk_encb_ret);
    A(bk, "encodeToCommandBuffer:primaryImage:secondaryImage:destinationState:destinationStateIsTemporary:", bk_enc_ret_st);
    A(bk, "encodeBatchToCommandBuffer:primaryImages:secondaryImages:destinationStates:destinationStateIsTemporary:", bk_encb_ret_st);
    A(bk, "resultStateForPrimaryImage:secondaryImage:sourceStates:destinationImage:", bk_rstate);
    A(bk, "resultStateBatchForPrimaryImage:secondaryImage:sourceStates:destinationImage:", bk_rstate_b);
    A(bk, "temporaryResultStateForCommandBuffer:primaryImage:secondaryImage:sourceStates:destinationImage:", bk_trstate);
    A(bk, "temporaryResultStateBatchForCommandBuffer:primaryImage:secondaryImage:sourceStates:destinationImage:", bk_trstate_b);
    A(bk, "isResultStateReusedAcrossBatch", ret_no2);
    A(bk, "appendBatchBarrier", ret_no2);
    A(bk, "destinationImageDescriptorForSourceImages:sourceStates:", ck_desc);
    A(bk, "encodingStorageSizeForPrimaryImage:secondaryImage:sourceStates:destinationImage:", bk_storage);
    A(bk, "batchEncodingStorageSizeForPrimaryImage:secondaryImage:sourceStates:destinationImage:", bk_storage_b);
    A(bk, "isBackwards", ck_backwards);
    A(bk, "setPrimaryOffset:", S_poffset);
    const char *gk = "MPSCNNGradientKernel";
    A(gk, "encodeToCommandBuffer:sourceGradient:sourceImage:gradientState:", gk_enc_ret);
    A(gk, "encodeToCommandBuffer:sourceGradient:sourceImage:gradientState:destinationGradient:", gk_enc);
    A(gk, "encodeBatchToCommandBuffer:sourceGradients:sourceImages:gradientStates:", gk_encb_ret);
    A(gk, "encodeBatchToCommandBuffer:sourceGradients:sourceImages:gradientStates:destinationGradients:", gk_encb);
    const char *mu = "MPSCNNMultiaryKernel";
    A(mu, "initWithDevice:sourceCount:", mk_init_n);
    A(mu, "offsetAtIndex:", mk_off_at); A(mu, "setOffset:atIndex:", mk_set_off);
    A(mu, "sourceFeatureChannelOffsetAtIndex:", mk_sfo); A(mu, "setSourceFeatureChannelOffset:atIndex:", mk_set_sfo);
    A(mu, "sourceFeatureChannelMaxCountAtIndex:", mk_smax); A(mu, "setSourceFeatureChannelMaxCount:atIndex:", mk_set_smax);
    A(mu, "edgeModeAtIndex:", mk_edge); A(mu, "setEdgeMode:atIndex:", mk_set_edge);
    A(mu, "kernelWidthAtIndex:", mk_kw); A(mu, "setKernelWidth:atIndex:", mk_set_kw);
    A(mu, "kernelHeightAtIndex:", mk_kh); A(mu, "setKernelHeight:atIndex:", mk_set_kh);
    A(mu, "strideInPixelsXatIndex:", mk_sx); A(mu, "setStrideInPixelsX:atIndex:", mk_set_sx);
    A(mu, "strideInPixelsYatIndex:", mk_sy); A(mu, "setStrideInPixelsY:atIndex:", mk_set_sy);
    A(mu, "dilationRateXatIndex:", mk_dx); A(mu, "setDilationRateX:atIndex:", mk_set_dx);
    A(mu, "dilationRateYatIndex:", mk_dy); A(mu, "setDilationRateY:atIndex:", mk_set_dy);
    A(mu, "encodeToCommandBuffer:sourceImages:destinationImage:", mk_enc);
    A(mu, "encodeBatchToCommandBuffer:sourceImages:destinationImages:", mk_encb);
    A(mu, "encodeToCommandBuffer:sourceImages:", mk_enc_ret);
    A(mu, "encodeBatchToCommandBuffer:sourceImages:", mk_encb_ret);
    A(mu, "encodeToCommandBuffer:sourceImages:destinationState:destinationStateIsTemporary:", mk_enc_ret_st);
    A(mu, "encodeBatchToCommandBuffer:sourceImages:destinationStates:destinationStateIsTemporary:", mk_encb_ret_st);
    A(mu, "isResultStateReusedAcrossBatch", ret_no2);
    A(mu, "appendBatchBarrier", ret_no2);
    A(mu, "resultStateForSourceImages:sourceStates:destinationImage:", mk_rstate);
    A(mu, "resultStateBatchForSourceImages:sourceStates:destinationImage:", mk_rstate_b);
    A(mu, "temporaryResultStateForCommandBuffer:sourceImages:sourceStates:destinationImage:", mk_trstate);
    A(mu, "temporaryResultStateBatchForCommandBuffer:sourceImages:sourceStates:destinationImage:", mk_trstate_b);
    A(mu, "destinationImageDescriptorForSourceImages:sourceStates:", ck_desc);
    A(mu, "isBackwards", ret_no2);

    /* padding */
    A("MPSNNDefaultPadding", "paddingMethod", dp_method);
    A("MPSNNDefaultPadding", "label", dp_label);
    AC("MPSNNDefaultPadding", "paddingForTensorflowAveragePooling", dp_tf_avg);
    AC("MPSNNDefaultPadding", "paddingForTensorflowAveragePoolingValidOnly", dp_tf_avg_valid);
    A("MPSNNDefaultPadding", "destinationImageDescriptorForSourceImages:sourceStates:forKernel:suggestedDescriptor:", dp_desc);
    AC("MPSNNDefaultPadding", "supportsSecureCoding", ret_yes2);

    cx_mps_onda14_ops_init();
    cx_mps_onda14_grad_init();
    cx_mps_onda14_img_init();
    cx_mps_onda14_grafo_init();
    cx_mps_onda14_mat_init();
}
