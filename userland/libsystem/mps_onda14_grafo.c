/* mOS libSystem — MetalPerformanceShaders (onda 14): nós do MPSNNGraph e o grafo que os executa, na CPU.
 *
 * Cada nó de filtro guarda as imagens de entrada (_srcs), os estados que consome (_sst), a imagem de resultado
 * (um MPSNNImageNode cujo _prod é o próprio nó) e, nos nós de ida, um nó de estado para o gradiente. O grafo
 * percorre os nós a partir das imagens de resultado, monta a ordem topológica, cria um kernel por nó e, no encode,
 * passa as imagens de nó em nó pelos encodes que devolvem imagem dos kernels (a mesma ordem do command buffer).
 *
 * O grafo de treino (trainingGraphWithSourceGradient:nodeHandler:) cria os nós de gradiente de trás para a frente
 * e soma os gradientes de uma imagem lida por mais de um filtro. Depois do gradiente de uma convolução ou de uma
 * normalização em lote, o grafo chama a fonte de dados (update...) e recarrega os pesos nos kernels, conforme o
 * trainingStyle do nó. A normalização em lote dentro do grafo usa a média e a variância guardadas.
 *
 * Os nós formam ciclos de retenção (o nó de filtro retém a imagem de resultado, que retém o produtor): um grafo de
 * nós montado uma vez fica vivo até o fim do processo.
 */
#include "mps_onda14.h"

typedef struct { double sx, sy, tx, ty; } sct_t;   /* MPSScaleTransform */

static id ns_null(void) { return MSG0(id, (id)mps_cls("NSNull"), "null"); }
static void setB(id o, const char *k, int v) { mv_t x; memset(&x, 0, sizeof x); x.B = (BOOL)(v != 0); bg_put(o, mk(k), 'B', &x); }
static int getB(id o, const char *k) { return (int)(BU(o, k) & 0xff); }
static void defF(id o, const char *k, float v) { if (!bg_has(o, mk(k))) SF(o, k, v); }
static void defU(id o, const char *k, u64 v) { if (!bg_has(o, mk(k))) SU(o, k, v); }
static void cpU(id f, id t, const char *k) { if (bg_has(f, mk(k))) SU(t, k, BU(f, k)); }
static void cpF(id f, id t, const char *k) { if (bg_has(f, mk(k))) SF(t, k, BF(f, k)); }
static void cpBl(id f, id t, const char *k, int n) {
    if (!bg_has(f, mk(k))) return;
    u8 b[48];
    bg_get_b(f, mk(k), b, n);
    bg_set_b(t, mk(k), b, n);
}
static void arr_add(id a, id x) { if (a && x) MSG(void, a, "addObject:", x); }
static id kalloc(const char *cls) { cx_class_t *c = mps_cls(cls); return c ? MSG0(id, (id)c, "alloc") : 0; }
static id kinit(const char *cls, id dev) { id k = kalloc(cls); return k ? MSG(id, k, "initWithDevice:", dev) : 0; }
static const char *cname(id o) { return o ? cx_class_name(o->isa) : ""; }
static id prod_of(id node) { return node ? BO(node, "_prod") : 0; }

/* ================================================================ nós de imagem e de estado */
static id hk_imgnode(id s, SEL sel) {
    if (!strcmp(sel, "exportedNodeWithHandle:")) setB(s, "exportFromGraph", 1);
    if (!BO(s, "imageAllocator")) {
        id a = MSG0(id, (id)mps_cls("MPSTemporaryImage"), "defaultAllocator");
        if (a) SO(s, "imageAllocator", a);
    }
    return s;
}
static id new_imgnode(id prod) {
    id n = mps_new("MPSNNImageNode");
    hk_imgnode(n, "init");
    SO(n, "_prod", prod);
    return n;
}

/* ================================================================ nós de filtro */
typedef struct { const char *cls; int t; float a, b, c; } nnode_t;
static const nnode_t NNODE[] = {
    {"MPSCNNNeuronReLUNode", 1, 0, 0, 0}, {"MPSCNNNeuronLinearNode", 2, 1, 0, 0}, {"MPSCNNNeuronSigmoidNode", 3, 0, 0, 0},
    {"MPSCNNNeuronHardSigmoidNode", 4, 0.2f, 0.5f, 0}, {"MPSCNNNeuronTanHNode", 5, 1, 1, 0}, {"MPSCNNNeuronAbsoluteNode", 6, 0, 0, 0},
    {"MPSCNNNeuronSoftPlusNode", 7, 1, 1, 0}, {"MPSCNNNeuronSoftSignNode", 8, 0, 0, 0}, {"MPSCNNNeuronELUNode", 9, 1, 0, 0},
    {"MPSCNNNeuronPReLUNode", 10, 0, 0, 0}, {"MPSCNNNeuronReLUNNode", 11, 0, 1, 0}, {"MPSCNNNeuronPowerNode", 12, 1, 0, 1},
    {"MPSCNNNeuronExponentialNode", 13, 1, 0, -1}, {"MPSCNNNeuronLogarithmNode", 14, 1, 0, -1}, {"MPSCNNNeuronGeLUNode", 15, 0, 0, 0},
    {0, 0, 0, 0, 0}};
/* classe do nó de estado que cada nó de ida produz (0: nenhum) */
static const char *state_cls(id s) {
    if (mps_isa(s, "MPSNNGradientFilterNode") || mps_isa(s, "MPSCNNLossNode") || mps_isa(s, "MPSNNScaleNode") ||
        mps_isa(s, "MPSNNInitialGradientNode") || mps_isa(s, "MPSNNComparisonNode") || mps_isa(s, "MPSNNDivisionNode") ||
        mps_isa(s, "MPSCNNYOLOLossNode"))
        return 0;
    if (mps_isa(s, "MPSCNNConvolutionTransposeNode")) return "MPSCNNConvolutionTransposeGradientStateNode";
    if (mps_isa(s, "MPSCNNConvolutionNode")) return "MPSCNNConvolutionGradientStateNode";
    if (mps_isa(s, "MPSNNBinaryArithmeticNode")) return "MPSNNArithmeticGradientStateNode";
    if (mps_isa(s, "MPSNNConcatenationNode")) return "MPSNNMultiaryGradientStateNode";
    return "MPSNNGradientStateNode";
}
static void loss_fields(id s, id d) {
    if (!d) return;
    SU(s, "lossType", MSG0(u32, d, "lossType")); SU(s, "reductionType", MSG0(u32, d, "reductionType"));
    SU(s, "numberOfClasses", MSG0(u64, d, "numberOfClasses")); setB(s, "reduceAcrossBatch", MSG0(BOOL, d, "reduceAcrossBatch"));
    SF(s, "weight", MSG0(float, d, "weight")); SF(s, "labelSmoothing", MSG0(float, d, "labelSmoothing"));
    SF(s, "epsilon", MSG0(float, d, "epsilon")); SF(s, "delta", MSG0(float, d, "delta"));
}
static void node_params(id s, SEL sel) {
    const char *n = sel;
    for (int i = 0; NNODE[i].cls; i++) {
        if (!mps_isa(s, NNODE[i].cls)) continue;
        SU(s, "neuronType", NNODE[i].t);
        if (!bg_has(s, mk("a"))) SF(s, "a", NNODE[i].a);
        if (!bg_has(s, mk("b"))) SF(s, "b", NNODE[i].b);
        if (!bg_has(s, mk("c"))) SF(s, "c", NNODE[i].c);
        if (BO(s, "aData")) SO(s, "_ndata", BO(s, "aData"));
        return;
    }
    if (mps_isa(s, "MPSCNNNeuronNode") && BO(s, "descriptor") && !mps_isa(s, "MPSCNNNeuronGradientNode")) {
        id d = BO(s, "descriptor");
        SU(s, "neuronType", MSG0(u32, d, "neuronType"));
        SF(s, "a", MSG0(float, d, "a")); SF(s, "b", MSG0(float, d, "b")); SF(s, "c", MSG0(float, d, "c"));
        if (BO(d, "data")) SO(s, "_ndata", BO(d, "data"));
        return;
    }
    if (mps_isa(s, "MPSCNNPoolingNode") || mps_isa(s, "MPSCNNDilatedPoolingMaxNode")) {
        if (strstr(n, "filterSize:")) {
            u64 sz = BU(s, "size"), st = strstr(n, "stride:") ? BU(s, "stride") : sz;
            SU(s, "kernelWidth", sz); SU(s, "kernelHeight", sz); SU(s, "strideInPixelsX", st); SU(s, "strideInPixelsY", st);
            if (mps_isa(s, "MPSCNNDilatedPoolingMaxNode")) {
                u64 dr = strstr(n, "dilationRate:") ? BU(s, "dilationRate") : sz;
                SU(s, "dilationRateX", dr); SU(s, "dilationRateY", dr);
            }
        }
        defU(s, "dilationRateX", 1); defU(s, "dilationRateY", 1);
        return;
    }
    if (mps_isa(s, "MPSCNNSpatialNormalizationNode") || mps_isa(s, "MPSCNNLocalContrastNormalizationNode")) {
        u64 ks = strstr(n, "kernelSize:") ? BU(s, "kernelSize") : 5;
        defU(s, "kernelWidth", ks); defU(s, "kernelHeight", ks);
        if (mps_isa(s, "MPSCNNLocalContrastNormalizationNode")) {
            defF(s, "alpha", 0); defF(s, "beta", 0.5f); defF(s, "delta", 1.0f / 1024); defF(s, "p0", 1); defF(s, "pm", 0); defF(s, "ps", 1);
        } else { defF(s, "alpha", 1); defF(s, "beta", 5); defF(s, "delta", 1); }
        return;
    }
    if (mps_isa(s, "MPSCNNCrossChannelNormalizationNode")) {
        defU(s, "kernelSizeInFeatureChannels", strstr(n, "kernelSize:") ? BU(s, "kernelSize") : 5);
        defF(s, "alpha", 1); defF(s, "beta", 5); defF(s, "delta", 1);
        return;
    }
    if (mps_isa(s, "MPSCNNUpsamplingNearestNode") || mps_isa(s, "MPSCNNUpsamplingBilinearNode")) {
        if (bg_has(s, mk("integerScaleFactorX"))) { SD(s, "scaleFactorX", (double)BU(s, "integerScaleFactorX")); SD(s, "scaleFactorY", (double)BU(s, "integerScaleFactorY")); }
        return;
    }
    if (mps_isa(s, "MPSCNNDropoutNode") || mps_isa(s, "MPSCNNDropoutGradientNode")) {
        defF(s, "keepProbability", 0.5f);
        defU(s, "seed", 0);
        if (!bg_has(s, mk("maskStrideInPixels"))) { mtl_size_t m = {1, 1, 1}; bg_set_b(s, mk("maskStrideInPixels"), &m, sizeof m); }
        return;
    }
    if (mps_isa(s, "MPSNNBinaryArithmeticNode") || mps_isa(s, "MPSNNArithmeticGradientNode")) {
        defF(s, "primaryScale", 1); defF(s, "secondaryScale", 1); defF(s, "bias", 0);
        defF(s, "minimumValue", -FLT_MAXV); defF(s, "maximumValue", FLT_MAXV);
        const char *st[6] = {"primaryStrideInPixelsX", "primaryStrideInPixelsY", "primaryStrideInFeatureChannels",
                             "secondaryStrideInPixelsX", "secondaryStrideInPixelsY", "secondaryStrideInFeatureChannels"};
        for (int i = 0; i < 6; i++) defU(s, st[i], 1);
        return;
    }
    if (mps_isa(s, "MPSNNGramMatrixCalculationNode") || mps_isa(s, "MPSNNGramMatrixCalculationGradientNode")) { defF(s, "alpha", 1); return; }
    if (mps_isa(s, "MPSNNReductionFeatureChannelsSumNode")) { defF(s, "weight", 1); return; }
    if (mps_isa(s, "MPSCNNConvolutionNode") || mps_isa(s, "MPSCNNBatchNormalizationNode") || mps_isa(s, "MPSCNNInstanceNormalizationNode") ||
        mps_isa(s, "MPSCNNGroupNormalizationNode")) {
        defU(s, "trainingStyle", 2);   /* MPSNNTrainingStyleUpdateDeviceGPU */
        return;
    }
    if (mps_isa(s, "MPSCNNLossNode") || mps_isa(s, "MPSNNForwardLossNode") || mps_isa(s, "MPSNNLossGradientNode")) {
        loss_fields(s, BO(s, "descriptor"));
        return;
    }
}
static id hk_fnode(id s, SEL sel) {
    id srcs = mps_arr(), sst = mps_arr();
    if (!strcmp(sel, "initWithGradientImages:forwardFilter:isSecondarySourceFilter:")) {
        id gi = BO(s, "gradientImages"), ff = BO(s, "filter");
        if (!gi || !arr_n(gi) || !ff) { objc_release(srcs); objc_release(sst); return 0; }
        int sec = getB(s, "isSecondarySourceFilter");
        id fs = BO(ff, "_srcs");
        SO(s, "sourceGradient", arr_at(gi, 0));
        if (fs && arr_n(fs) > (u64)sec) SO(s, "sourceImage", arr_at(fs, sec));
        SO(s, "gradientState", BO(ff, "resultState"));
        SO(s, "_fwdnode", ff);
        bg_copy_all(ff, s);   /* escalas e passos do nó de ida */
        SO(s, "sourceGradient", arr_at(gi, 0));
        setB(s, "isSecondarySourceFilter", sec);
    }
    if (mps_isa(s, "MPSNNGradientFilterNode")) {
        id ns = BO(s, "sourceNodes");
        if (ns) for (u64 i = 0; i < arr_n(ns); i++) arr_add(srcs, arr_at(ns, i));
        else {
            id g = BO(s, "sourceGradient");
            if (!g) g = BO(s, "gradientSourceNode");
            arr_add(srcs, g);
            arr_add(srcs, BO(s, "sourceImage"));
            if (mps_isa(s, "MPSNNLossGradientNode")) { arr_add(srcs, BO(s, "labels")); arr_add(srcs, BO(s, "weights")); }
        }
        arr_add(sst, BO(s, "gradientState"));
    } else {
        id ns = BO(s, "sourceNodes");
        if (ns) for (u64 i = 0; i < arr_n(ns); i++) arr_add(srcs, arr_at(ns, i));
        else if (BO(s, "left")) { arr_add(srcs, BO(s, "left")); arr_add(srcs, BO(s, "right")); }
        else {
            id x = BO(s, "sourceNode");
            arr_add(srcs, x ? x : BO(s, "source"));
            if (mps_isa(s, "MPSNNForwardLossNode")) { arr_add(srcs, BO(s, "labels")); arr_add(srcs, BO(s, "weights")); }
        }
        if (mps_isa(s, "MPSCNNConvolutionTransposeNode") && BO(s, "convolutionGradientState") && !BO(s, "_ctstate")) {
            SO(s, "_ctstate", BO(s, "convolutionGradientState"));
            arr_add(sst, BO(s, "_ctstate"));
        }
        if (mps_isa(s, "MPSCNNLossNode")) {
            id l = mps_new("MPSNNLabelsNode");
            SO(s, "inputLabels", l);
            arr_add(sst, l);
            objc_release(l);
        }
    }
    if (!arr_n(srcs)) { objc_release(srcs); objc_release(sst); return 0; }
    SO(s, "_srcs", srcs); SO(s, "_sst", sst);
    objc_release(srcs); objc_release(sst);
    id ri = new_imgnode(s);
    SO(s, "resultImage", ri);
    objc_release(ri);
    const char *sc = state_cls(s);
    if (sc && mps_cls(sc)) {
        id st = mps_new(sc), a = mps_arr();
        SO(st, "_prod", s);
        SO(s, "resultState", st);
        arr_add(a, st);
        SO(s, "resultStates", a);
        if (mps_isa(s, "MPSCNNConvolutionNode")) SO(s, "convolutionGradientState", st);
        objc_release(st); objc_release(a);
    }
    node_params(s, sel);
    return s;
}

/* ================================================================ nós de gradiente a partir dos de ida */
static const char *grad_cls_of(id f) {
    static char buf[128];
    if (mps_isa(f, "MPSNNGradientFilterNode")) return 0;
    if (mps_isa(f, "MPSCNNNeuronNode")) return "MPSCNNNeuronGradientNode";
    if (mps_isa(f, "MPSNNForwardLossNode")) return "MPSNNLossGradientNode";
    if (mps_isa(f, "MPSCNNBinaryConvolutionNode")) return 0;
    const char *n = cname(f);
    u64 l = strlen(n);
    if (l < 5 || l > 100 || strcmp(n + l - 4, "Node")) return 0;
    memcpy(buf, n, l - 4);
    strcpy(buf + l - 4, "GradientNode");
    return mps_cls(buf) ? buf : 0;
}
static const char *const STRUCT_KEYS[] = {"_srcs", "_sst", "resultImage", "resultState", "resultStates", "convolutionGradientState",
                                         "_ctstate", "inputLabels", "sourceNodes", "sourceNode", "source", "left", "right", "labels",
                                         "label", 0};
static id mk_grad(id f, id g, u64 idx) {
    const char *gc = grad_cls_of(f);
    id fs = BO(f, "_srcs");
    if (!gc || !g || !fs || idx >= arr_n(fs)) return 0;
    id n = mps_new(gc);
    bg_copy_all(f, n);
    for (int i = 0; STRUCT_KEYS[i]; i++) if (BO(n, STRUCT_KEYS[i])) SO(n, STRUCT_KEYS[i], 0);
    SO(n, "sourceGradient", g);
    SO(n, "sourceImage", arr_at(fs, idx));
    SO(n, "gradientState", BO(f, "resultState"));
    SO(n, "_fwdnode", f);
    SU(n, "_srcidx", idx);
    if (mps_isa(f, "MPSNNForwardLossNode")) {
        if (mps_isa(n, "MPSNNLossGradientNode")) {
            SO(n, "labels", arr_n(fs) > 1 ? arr_at(fs, 1) : 0);
            SO(n, "weights", arr_n(fs) > 2 ? arr_at(fs, 2) : 0);
            setB(n, "isLabelsGradientFilter", 0);
        }
    } else if (mps_isa(f, "MPSCNNConvolutionNode") || mps_isa(f, "MPSCNNConvolutionTransposeNode")) {
        /* os pesos ficam na chave weights do nó de ida, a mesma do gradiente */
    } else if (BO(n, "weights") && !mps_isa(n, "MPSCNNConvolutionGradientNode")) SO(n, "weights", 0);
    if (mps_isa(n, "MPSNNArithmeticGradientNode")) setB(n, "isSecondarySourceFilter", idx == 1);
    if (mps_isa(n, "MPSCNNNeuronGradientNode")) SO(n, "descriptor", mps_neuron_desc_of(f));
    id r = hk_fnode(n, "initWithSourceGradient:sourceImage:gradientState:");
    if (!r) { objc_release(n); return 0; }
    return n;
}
static u64 n_img_srcs(id f) {
    id fs = BO(f, "_srcs");
    u64 n = fs ? arr_n(fs) : 0;
    if (mps_isa(f, "MPSNNForwardLossNode") && n > 1) n = 1;   /* rótulos e pesos não recebem gradiente */
    return n;
}
static id fn_grad1(id s, SEL c, id g) { (void)c; id n = mk_grad(s, g, 0); return n ? objc_autorelease(n) : 0; }
static id fn_grad1s(id s, SEL c, id gs) { (void)c; return gs && arr_n(gs) ? fn_grad1(s, c, arr_at(gs, 0)) : 0; }
static id fn_gradn(id s, SEL c, id g) {
    (void)c;
    id a = mps_arr();
    for (u64 i = 0; i < n_img_srcs(s); i++) { id n = mk_grad(s, g, i); if (n) { arr_add(a, n); objc_release(n); } }
    return objc_autorelease(a);
}
static id fn_gradns(id s, SEL c, id gs) { return gs && arr_n(gs) ? fn_gradn(s, c, arr_at(gs, 0)) : objc_autorelease(mps_arr()); }

/* ---------------------------------------------------------------- conjuntos simples de ids */
typedef struct { id *k, *v; u64 n, cap; } idmap_t;
static id map_get(idmap_t *m, id k) { for (u64 i = 0; i < m->n; i++) if (m->k[i] == k) return m->v[i]; return 0; }
static int map_has(idmap_t *m, id k) { for (u64 i = 0; i < m->n; i++) if (m->k[i] == k) return 1; return 0; }
static void map_put(idmap_t *m, id k, id v) {
    if (v) objc_retain(v);
    for (u64 i = 0; i < m->n; i++) if (m->k[i] == k) { if (m->v[i]) objc_release(m->v[i]); m->v[i] = v; return; }
    if (m->n == m->cap) {
        m->cap = m->cap ? m->cap * 2 : 32;
        m->k = realloc(m->k, m->cap * sizeof(id)); m->v = realloc(m->v, m->cap * sizeof(id));
    }
    m->k[m->n] = k; m->v[m->n] = v; m->n++;
}
static void map_free(idmap_t *m) { for (u64 i = 0; i < m->n; i++) if (m->v[i]) objc_release(m->v[i]); free(m->k); free(m->v); memset(m, 0, sizeof *m); }

/* ordem topológica dos filtros que levam às imagens dadas; as fontes sem produtor vão para si e ss */
static void topo_visit(id f, idmap_t *seen, id order, id si, id ss) {
    if (!f || map_has(seen, f)) return;
    map_put(seen, f, 0);
    id fs = BO(f, "_srcs"), st = BO(f, "_sst");
    for (u64 i = 0; fs && i < arr_n(fs); i++) {
        id in = arr_at(fs, i), p = prod_of(in);
        if (p) topo_visit(p, seen, order, si, ss);
        else if (si && !map_has(seen, in)) { map_put(seen, in, 0); arr_add(si, in); }
    }
    for (u64 i = 0; st && i < arr_n(st); i++) {
        id in = arr_at(st, i), p = prod_of(in);
        if (p) topo_visit(p, seen, order, si, ss);
        else if (ss && !map_has(seen, in)) { map_put(seen, in, 0); arr_add(ss, in); }
    }
    arr_add(order, f);
}

/* grafo de treino: os gradientes de trás para a frente a partir deste nó */
typedef void (*nh_inv_t)(void *, id, id, id, id);
static void call_handler(void *blk, id gn, id fn, id src, id gsrc) {
    if (blk) ((nh_inv_t)(((void **)blk)[2]))(blk, gn, fn, src, gsrc);
}
static id fn_training(id s, SEL c, id sg, void *blk) {
    (void)c;
    idmap_t seen = {0}, grad = {0};
    id order = mps_arr(), out = mps_arr();
    topo_visit(s, &seen, order, 0, 0);
    map_free(&seen);
    u64 n = arr_n(order);
    for (u64 ii = n; ii-- > 0;) {
        id f = arr_at(order, ii);
        if (mps_isa(f, "MPSNNInitialGradientNode")) continue;
        id G = 0;
        if (f == s) {
            if (mps_isa(f, "MPSCNNLossNode")) {   /* a saída do MPSCNNLoss já é o gradiente da fonte */
                id fs = BO(f, "_srcs");
                map_put(&grad, arr_at(fs, 0), BO(f, "resultImage"));
                continue;
            }
            G = sg;
            if (!G) {
                id ig = MSG(id, (id)mps_cls("MPSNNInitialGradientNode"), "nodeWithSource:", BO(f, "resultImage"));
                G = ig ? BO(ig, "resultImage") : 0;
            }
        } else G = map_get(&grad, BO(f, "resultImage"));
        if (!G) continue;
        id fs = BO(f, "_srcs");
        for (u64 i = 0; i < n_img_srcs(f); i++) {
            id src = arr_at(fs, i);
            if (getB(src, "stopGradient")) continue;
            id gn = mk_grad(f, G, i);
            if (!gn) continue;
            call_handler(blk, gn, f, src, G);
            id gr = BO(gn, "resultImage"), prev = map_get(&grad, src);
            if (prev) {
                id add = MSG(id, (id)mps_cls("MPSNNAdditionNode"), "nodeWithLeftSource:rightSource:", prev, gr);
                if (add) gr = BO(add, "resultImage");
            }
            map_put(&grad, src, gr);
            if (!prod_of(src)) arr_add(out, gn);
            objc_release(gn);
        }
    }
    map_free(&grad);
    objc_release(order);
    if (!arr_n(out)) { objc_release(out); return 0; }
    return objc_autorelease(out);
}

/* ================================================================ o grafo */
static id handles_of(id nodes) {
    id a = mps_arr();
    for (u64 i = 0; i < arr_n(nodes); i++) { id h = BO(arr_at(nodes, i), "handle"); arr_add(a, h ? h : ns_null()); }
    return a;
}
static id build_kernel(id f, id dev);
static id hk_graph(id s, SEL sel) {
    id res = mps_arr();
    u64 need = 0;
    if (BO(s, "resultImage")) {
        arr_add(res, BO(s, "resultImage"));
        need = !strstr(sel, "resultImageIsNeeded:") || getB(s, "resultIsNeeded") ? 1 : 0;
    } else if (BO(s, "resultImages")) {
        id ri = BO(s, "resultImages");
        const BOOL *an = (const BOOL *)BU(s, "areResultsNeeded");
        for (u64 i = 0; i < arr_n(ri); i++) { arr_add(res, arr_at(ri, i)); if (!an || an[i]) need |= (i < 64 ? 1ull << i : 0); }
    }
    idmap_t seen = {0};
    id order = mps_arr(), si = mps_arr(), ss = mps_arr();
    for (u64 i = 0; i < arr_n(res); i++) {
        id p = prod_of(arr_at(res, i));
        if (p) topo_visit(p, &seen, order, si, ss);
    }
    map_free(&seen);
    if (arr_n(res) && !arr_n(order)) { objc_release(res); objc_release(order); objc_release(si); objc_release(ss); return 0; }
    id dev = BO(s, "device"), ks = mps_arr(), inter = mps_arr(), rst = mps_arr();
    for (u64 i = 0; i < arr_n(order); i++) {
        id f = arr_at(order, i), k = build_kernel(f, dev);
        arr_add(ks, k ? k : ns_null());
        if (k) objc_release(k);
        id ri = BO(f, "resultImage"), rs = BO(f, "resultState");
        int is_res = 0;
        for (u64 j = 0; j < arr_n(res); j++) if (arr_at(res, j) == ri) is_res = 1;
        if (!is_res && getB(ri, "exportFromGraph")) arr_add(inter, ri);
        if (rs && getB(rs, "exportFromGraph")) arr_add(rst, rs);
    }
    SO(s, "_order", order); SO(s, "_kern", ks); SO(s, "_srcn", si); SO(s, "_ssn", ss); SO(s, "_res", res);
    SO(s, "_inter", inter); SO(s, "_rst", rst);
    SU(s, "_need", need);
    setB(s, "resultImageIsNeeded", need & 1);
    id h;
    h = handles_of(si); SO(s, "sourceImageHandles", h); objc_release(h);
    h = handles_of(ss); SO(s, "sourceStateHandles", h); objc_release(h);
    h = handles_of(inter); SO(s, "intermediateImageHandles", h); objc_release(h);
    h = handles_of(rst); SO(s, "resultStateHandles", h); objc_release(h);
    if (arr_n(res)) SO(s, "resultHandle", BO(arr_at(res, 0), "handle"));
    objc_release(order); objc_release(si); objc_release(ss); objc_release(res); objc_release(ks); objc_release(inter); objc_release(rst);
    return s;
}

/* ---------------------------------------------------------------- um kernel por nó */
static id neuron_kernel(id f, id dev, const char *cls) {
    id k = kinit(cls, dev);
    if (!k) return 0;
    SU(k, "neuronType", BU(f, "neuronType"));
    SF(k, "a", BF(f, "a")); SF(k, "b", BF(f, "b")); SF(k, "c", BF(f, "c"));
    if (BO(f, "_ndata")) { SO(k, "_ndata", BO(f, "_ndata")); SO(k, "data", BO(f, "_ndata")); }
    return k;
}
static void copy_arith(id f, id k) {
    const char *fk[] = {"primaryScale", "secondaryScale", "bias", "minimumValue", "maximumValue", 0};
    const char *uk[] = {"primaryStrideInPixelsX", "primaryStrideInPixelsY", "primaryStrideInFeatureChannels",
                        "secondaryStrideInPixelsX", "secondaryStrideInPixelsY", "secondaryStrideInFeatureChannels", "comparisonType", 0};
    for (int i = 0; fk[i]; i++) cpF(f, k, fk[i]);
    for (int i = 0; uk[i]; i++) cpU(f, k, uk[i]);
}
static id build_kernel(id f, id dev) {
    id k = 0;
    if (mps_isa(f, "MPSNNConcatenationNode") || mps_isa(f, "MPSNNConcatenationGradientNode") || mps_isa(f, "MPSNNScaleNode")) return 0;
    if (mps_isa(f, "MPSNNGradientFilterNode")) {
        id fw = BO(f, "_fwdnode");
        if (!fw) fw = prod_of(BO(f, "gradientState"));
        if (mps_isa(f, "MPSCNNConvolutionGradientNode")) {
            id w = BO(f, "weights");
            if (!w && fw) w = BO(fw, "weights");
            const char *kc = mps_isa(f, "MPSCNNConvolutionTransposeGradientNode") ? "MPSCNNConvolutionTransposeGradient"
                             : mps_isa(f, "MPSCNNFullyConnectedGradientNode")      ? "MPSCNNFullyConnectedGradient"
                                                                                   : "MPSCNNConvolutionGradient";
            id a = kalloc(kc);
            k = a && w ? MSG(id, a, "initWithDevice:weights:", dev, w) : 0;
        } else if (mps_isa(f, "MPSCNNNeuronGradientNode")) {
            id d = BO(f, "descriptor");
            id a = kalloc("MPSCNNNeuronGradient");
            k = a ? (d ? MSG(id, a, "initWithDevice:neuronDescriptor:", dev, d) : MSG(id, a, "initWithDevice:", dev)) : 0;
        } else if (mps_isa(f, "MPSCNNDilatedPoolingMaxGradientNode")) {
            id a = kalloc("MPSCNNDilatedPoolingMaxGradient");
            if (a) k = MSG(id, a, "initWithDevice:kernelWidth:kernelHeight:dilationRateX:dilationRateY:strideInPixelsX:strideInPixelsY:", dev,
                           BU(f, "kernelWidth"), BU(f, "kernelHeight"), BU(f, "dilationRateX"), BU(f, "dilationRateY"),
                           BU(f, "strideInPixelsX"), BU(f, "strideInPixelsY"));
        } else if (mps_isa(f, "MPSCNNPoolingGradientNode")) {
            const char *kc = mps_isa(f, "MPSCNNPoolingAverageGradientNode") ? "MPSCNNPoolingAverageGradient" : "MPSCNNPoolingMaxGradient";
            id a = kalloc(kc);
            if (a) k = MSG(id, a, "initWithDevice:kernelWidth:kernelHeight:strideInPixelsX:strideInPixelsY:", dev, BU(f, "kernelWidth"),
                           BU(f, "kernelHeight"), BU(f, "strideInPixelsX"), BU(f, "strideInPixelsY"));
            if (k && fw) { cpU(fw, k, "zeroPadSizeX"); cpU(fw, k, "zeroPadSizeY"); }
        } else if (mps_isa(f, "MPSCNNSoftMaxGradientNode")) k = kinit("MPSCNNSoftMaxGradient", dev);
        else if (mps_isa(f, "MPSCNNLogSoftMaxGradientNode")) k = kinit("MPSCNNLogSoftMaxGradient", dev);
        else if (mps_isa(f, "MPSCNNUpsamplingNearestGradientNode") || mps_isa(f, "MPSCNNUpsamplingBilinearGradientNode")) {
            int bil = mps_isa(f, "MPSCNNUpsamplingBilinearGradientNode");
            id a = kalloc(bil ? "MPSCNNUpsamplingBilinearGradient" : "MPSCNNUpsamplingNearestGradient");
            if (a) k = MSG(id, a, "initWithDevice:integerScaleFactorX:integerScaleFactorY:", dev, (u64)BD(f, "scaleFactorX"), (u64)BD(f, "scaleFactorY"));
            if (k && bil && fw) cpU(fw, k, "alignCorners");
        } else if (mps_isa(f, "MPSCNNDropoutGradientNode")) {
            id a = kalloc("MPSCNNDropoutGradient");
            mtl_size_t ms = {1, 1, 1};
            bg_get_b(f, mk("maskStrideInPixels"), &ms, sizeof ms);
            if (a) k = ((id (*)(id, SEL, id, float, u64, mtl_size_t))objc_msgSend)(a, sel_registerName("initWithDevice:keepProbability:seed:maskStrideInPixels:"),
                                                                                 dev, BF(f, "keepProbability"), BU(f, "seed"), ms);
        } else if (mps_isa(f, "MPSNNArithmeticGradientNode")) {
            const char *kc = mps_isa(f, "MPSNNSubtractionGradientNode") ? "MPSCNNSubtractGradient"
                             : mps_isa(f, "MPSNNMultiplicationGradientNode") ? "MPSCNNMultiplyGradient"
                                                                              : "MPSCNNAddGradient";
            id a = kalloc(kc);
            if (a) k = MSG(id, a, "initWithDevice:isSecondarySourceFilter:", dev, (BOOL)getB(f, "isSecondarySourceFilter"));
            if (k) copy_arith(f, k);
        } else if (mps_isa(f, "MPSCNNBatchNormalizationGradientNode")) {
            id a = kalloc("MPSCNNBatchNormalizationGradient");
            if (a) k = MSG(id, a, "initWithDevice:fusedNeuronDescriptor:", dev, (id)0);
        } else if (mps_isa(f, "MPSCNNInstanceNormalizationGradientNode")) k = kinit("MPSCNNInstanceNormalizationGradient", dev);
        else if (mps_isa(f, "MPSCNNGroupNormalizationGradientNode")) k = kinit("MPSCNNGroupNormalizationGradient", dev);
        else if (mps_isa(f, "MPSCNNSpatialNormalizationGradientNode") || mps_isa(f, "MPSCNNLocalContrastNormalizationGradientNode")) {
            int lcn = mps_isa(f, "MPSCNNLocalContrastNormalizationGradientNode");
            id a = kalloc(lcn ? "MPSCNNLocalContrastNormalizationGradient" : "MPSCNNSpatialNormalizationGradient");
            id src = fw ? fw : f;
            if (a) k = MSG(id, a, "initWithDevice:kernelWidth:kernelHeight:", dev, BU(src, "kernelWidth"), BU(src, "kernelHeight"));
            const char *fk[] = {"alpha", "beta", "delta", "p0", "pm", "ps", 0};
            if (k) for (int i = 0; fk[i]; i++) cpF(src, k, fk[i]);
            if (k && lcn && BF(k, "alpha") == 0) SF(k, "alpha", 1);
        } else if (mps_isa(f, "MPSCNNCrossChannelNormalizationGradientNode")) {
            id a = kalloc("MPSCNNCrossChannelNormalizationGradient");
            id src = fw ? fw : f;
            u64 ks = bg_has(src, mk("kernelSizeInFeatureChannels")) ? BU(src, "kernelSizeInFeatureChannels") : BU(f, "kernelSize");
            if (a) k = MSG(id, a, "initWithDevice:kernelSize:", dev, ks);
            if (k) { cpF(src, k, "alpha"); cpF(src, k, "beta"); cpF(src, k, "delta"); }
        } else if (mps_isa(f, "MPSNNPadGradientNode")) k = kinit("MPSNNPadGradient", dev);
        else if (mps_isa(f, "MPSNNReshapeGradientNode")) k = kinit("MPSNNReshapeGradient", dev);
        else if (mps_isa(f, "MPSNNGramMatrixCalculationGradientNode")) {
            id a = kalloc("MPSNNGramMatrixCalculationGradient");
            if (a) k = ((id (*)(id, SEL, id, float))objc_msgSend)(a, sel_registerName("initWithDevice:alpha:"), dev, BF(f, "alpha"));
        } else if (mps_isa(f, "MPSNNLossGradientNode")) {
            id a = kalloc("MPSNNLossGradient"), d = BO(f, "descriptor");
            if (a && d) k = MSG(id, a, "initWithDevice:lossDescriptor:", dev, d);
            if (k) SU(k, "computeLabelGradients", getB(f, "isLabelsGradientFilter"));
        } else if (mps_isa(f, "MPSNNReductionSpatialMeanGradientNode")) k = kinit("MPSNNReductionSpatialMeanGradient", dev);
        if (k && BO(f, "paddingPolicy")) SO(k, "padding", BO(f, "paddingPolicy"));
        return k;
    }
    if (mps_isa(f, "MPSCNNBinaryConvolutionNode")) {
        const char *kc = mps_isa(f, "MPSCNNBinaryFullyConnectedNode") ? "MPSCNNBinaryFullyConnected" : "MPSCNNBinaryConvolution";
        id a = kalloc(kc);
        if (a && bg_has(f, mk("outputBiasTerms")))
            k = MSG(id, a, "initWithDevice:convolutionData:outputBiasTerms:outputScaleTerms:inputBiasTerms:inputScaleTerms:type:flags:", dev,
                    BO(f, "weights"), (void *)BU(f, "outputBiasTerms"), (void *)BU(f, "outputScaleTerms"), (void *)BU(f, "inputBiasTerms"),
                    (void *)BU(f, "inputScaleTerms"), BU(f, "type"), BU(f, "flags"));
        else if (a)
            k = ((id (*)(id, SEL, id, id, float, u64, u64))objc_msgSend)(a, sel_registerName("initWithDevice:convolutionData:scaleValue:type:flags:"), dev,
                                                                        BO(f, "weights"), BF(f, "scaleValue"), BU(f, "type"), BU(f, "flags"));
    } else if (mps_isa(f, "MPSCNNConvolutionNode")) {
        const char *kc = mps_isa(f, "MPSCNNConvolutionTransposeNode") ? "MPSCNNConvolutionTranspose"
                         : mps_isa(f, "MPSCNNFullyConnectedNode")      ? "MPSCNNFullyConnected"
                                                                       : "MPSCNNConvolution";
        id a = kalloc(kc);
        if (a && BO(f, "weights")) k = MSG(id, a, "initWithDevice:weights:", dev, BO(f, "weights"));
        if (k) cpU(f, k, "accumulatorPrecisionOption");
    } else if (mps_isa(f, "MPSCNNBatchNormalizationNode") || mps_isa(f, "MPSCNNInstanceNormalizationNode") || mps_isa(f, "MPSCNNGroupNormalizationNode")) {
        const char *kc = mps_isa(f, "MPSCNNBatchNormalizationNode") ? "MPSCNNBatchNormalization"
                         : mps_isa(f, "MPSCNNInstanceNormalizationNode") ? "MPSCNNInstanceNormalization"
                                                                          : "MPSCNNGroupNormalization";
        id a = kalloc(kc);
        if (a && BO(f, "dataSource")) k = MSG(id, a, "initWithDevice:dataSource:", dev, BO(f, "dataSource"));
    } else if (mps_isa(f, "MPSCNNNeuronNode")) k = neuron_kernel(f, dev, "MPSCNNNeuron");
    else if (mps_isa(f, "MPSCNNDilatedPoolingMaxNode")) {
        id a = kalloc("MPSCNNDilatedPoolingMax");
        if (a) k = MSG(id, a, "initWithDevice:kernelWidth:kernelHeight:dilationRateX:dilationRateY:strideInPixelsX:strideInPixelsY:", dev,
                       BU(f, "kernelWidth"), BU(f, "kernelHeight"), BU(f, "dilationRateX"), BU(f, "dilationRateY"),
                       BU(f, "strideInPixelsX"), BU(f, "strideInPixelsY"));
    } else if (mps_isa(f, "MPSCNNPoolingNode")) {
        const char *kc = mps_isa(f, "MPSCNNPoolingAverageNode") ? "MPSCNNPoolingAverage" : "MPSCNNPoolingMax";
        id a = kalloc(kc);
        if (a) k = MSG(id, a, "initWithDevice:kernelWidth:kernelHeight:strideInPixelsX:strideInPixelsY:", dev, BU(f, "kernelWidth"),
                       BU(f, "kernelHeight"), BU(f, "strideInPixelsX"), BU(f, "strideInPixelsY"));
    } else if (mps_isa(f, "MPSCNNSpatialNormalizationNode") || mps_isa(f, "MPSCNNLocalContrastNormalizationNode")) {
        int lcn = mps_isa(f, "MPSCNNLocalContrastNormalizationNode");
        id a = kalloc(lcn ? "MPSCNNLocalContrastNormalization" : "MPSCNNSpatialNormalization");
        if (a) k = MSG(id, a, "initWithDevice:kernelWidth:kernelHeight:", dev, BU(f, "kernelWidth"), BU(f, "kernelHeight"));
        const char *fk[] = {"alpha", "beta", "delta", "p0", "pm", "ps", 0};
        if (k) for (int i = 0; fk[i]; i++) cpF(f, k, fk[i]);
        if (k && lcn && BF(k, "alpha") == 0) SF(k, "alpha", 1);   /* o grafo usa 1,0 quando alpha fica 0 */
    } else if (mps_isa(f, "MPSCNNCrossChannelNormalizationNode")) {
        id a = kalloc("MPSCNNCrossChannelNormalization");
        if (a) k = MSG(id, a, "initWithDevice:kernelSize:", dev, BU(f, "kernelSizeInFeatureChannels"));
        if (k) { cpF(f, k, "alpha"); cpF(f, k, "beta"); cpF(f, k, "delta"); }
    } else if (mps_isa(f, "MPSCNNSoftMaxNode")) k = kinit("MPSCNNSoftMax", dev);
    else if (mps_isa(f, "MPSCNNLogSoftMaxNode")) k = kinit("MPSCNNLogSoftMax", dev);
    else if (mps_isa(f, "MPSCNNUpsamplingNearestNode")) {
        id a = kalloc("MPSCNNUpsamplingNearest");
        if (a) k = MSG(id, a, "initWithDevice:integerScaleFactorX:integerScaleFactorY:", dev, (u64)BD(f, "scaleFactorX"), (u64)BD(f, "scaleFactorY"));
    } else if (mps_isa(f, "MPSCNNUpsamplingBilinearNode")) {
        id a = kalloc("MPSCNNUpsamplingBilinear");
        if (a) k = MSG(id, a, "initWithDevice:integerScaleFactorX:integerScaleFactorY:alignCorners:", dev, (u64)BD(f, "scaleFactorX"),
                       (u64)BD(f, "scaleFactorY"), (BOOL)getB(f, "alignCorners"));
    } else if (mps_isa(f, "MPSCNNDropoutNode")) {
        id a = kalloc("MPSCNNDropout");
        mtl_size_t ms = {1, 1, 1};
        bg_get_b(f, mk("maskStrideInPixels"), &ms, sizeof ms);
        if (a) k = ((id (*)(id, SEL, id, float, u64, mtl_size_t))objc_msgSend)(a, sel_registerName("initWithDevice:keepProbability:seed:maskStrideInPixels:"),
                                                                             dev, BF(f, "keepProbability"), BU(f, "seed"), ms);
    } else if (mps_isa(f, "MPSNNBinaryArithmeticNode")) {
        const char *kc = mps_isa(f, "MPSNNComparisonNode")       ? "MPSNNCompare"
                         : mps_isa(f, "MPSNNSubtractionNode")    ? "MPSCNNSubtract"
                         : mps_isa(f, "MPSNNMultiplicationNode") ? "MPSCNNMultiply"
                         : mps_isa(f, "MPSNNDivisionNode")       ? "MPSCNNDivide"
                                                                 : "MPSCNNAdd";
        k = kinit(kc, dev);
        if (k) copy_arith(f, k);
    } else if (mps_isa(f, "MPSNNPadNode")) {
        k = kinit("MPSNNPad", dev);
        if (k) {
            cpBl(f, k, "paddingSizeBefore", sizeof(mtl_size_t)); cpBl(f, k, "paddingSizeAfter", sizeof(mtl_size_t));
            cpU(f, k, "edgeMode"); cpF(f, k, "fillValue");
        }
    } else if (mps_isa(f, "MPSNNReshapeNode")) k = kinit("MPSNNReshape", dev);
    else if (mps_isa(f, "MPSNNUnaryReductionNode")) {
        char kc[96];
        const char *n = cname(f);
        u64 l = strlen(n);
        if (l > 4 && l < 90) {
            memcpy(kc, n, l - 4);
            kc[l - 4] = 0;
            k = kinit(kc, dev);
            if (k) { cpBl(f, k, "clipRectSource", sizeof(mtl_region_t)); cpF(f, k, "weight"); }
        }
    } else if (mps_isa(f, "MPSNNGramMatrixCalculationNode")) {
        id a = kalloc("MPSNNGramMatrixCalculation");
        if (a) k = ((id (*)(id, SEL, id, float))objc_msgSend)(a, sel_registerName("initWithDevice:alpha:"), dev, BF(f, "alpha"));
    } else if (mps_isa(f, "MPSCNNLossNode")) {
        id a = kalloc("MPSCNNLoss"), d = BO(f, "descriptor");
        if (a && d) k = MSG(id, a, "initWithDevice:lossDescriptor:", dev, d);
    } else if (mps_isa(f, "MPSNNForwardLossNode")) {
        id a = kalloc("MPSNNForwardLoss"), d = BO(f, "descriptor");
        if (a && d) k = MSG(id, a, "initWithDevice:lossDescriptor:", dev, d);
    } else if (mps_isa(f, "MPSNNInitialGradientNode")) k = kinit("MPSNNInitialGradient", dev);
    if (k && BO(f, "paddingPolicy")) SO(k, "padding", BO(f, "paddingPolicy"));
    return k;
}

/* ---------------------------------------------------------------- concatenação, reamostragem e fatia, na CPU */
typedef struct { id srcs, dst; int mode; u64 off; sct_t t; int has_t; } cj_t;
static float lanczos3(float x) {
    if (x < 0) x = -x;
    if (x < 1e-6f) return 1;
    if (x >= 3) return 0;
    float px = 3.14159265f * x;
    return (float)(3 * sin(px) * sin(px / 3) / ((double)px * px));
}
static void resample(const tens_t *in, tens_t *o, sct_t t, int lanc) {
    /* destino = fonte * escala + deslocamento; cada eixo separado */
    for (int b = 0; b < o->n; b++)
        for (int y = 0; y < o->h; y++)
            for (int x = 0; x < o->w; x++) {
                float sy = (float)(((y + 0.5) - t.ty) / t.sy - 0.5), sx = (float)(((x + 0.5) - t.tx) / t.sx - 0.5);
                for (int c = 0; c < o->c; c++) {
                    float v;
                    if (!lanc) v = mps_bilin(in, b, sy, sx, c);
                    else {
                        float fy = t.sy < 1 ? (float)(1 / t.sy) : 1, fx = t.sx < 1 ? (float)(1 / t.sx) : 1;
                        int ry = (int)ceilf(3 * fy), rx = (int)ceilf(3 * fx);
                        double acc = 0, ws = 0;
                        for (int j = (int)floorf(sy) - ry + 1; j <= (int)floorf(sy) + ry; j++) {
                            float wy = lanczos3((sy - j) / fy);
                            if (wy == 0) continue;
                            for (int i = (int)floorf(sx) - rx + 1; i <= (int)floorf(sx) + rx; i++) {
                                float w = wy * lanczos3((sx - i) / fx);
                                if (w == 0) continue;
                                acc += w * tens_px(in, b, j, i, c, 1);
                                ws += w;
                            }
                        }
                        v = ws != 0 ? (float)(acc / ws) : 0;
                    }
                    o->p[TI(o, b, y, x, c)] = v;
                }
            }
}
static void cj_run(void *a) {
    cj_t *J = a;
    tens_t o;
    memset(&o, 0, sizeof o);
    if (J->mode == 0) {   /* concatenação nos canais */
        u64 off = 0;
        for (u64 i = 0; i < arr_n(J->srcs); i++) {
            tens_t t;
            id im = arr_at(J->srcs, i);
            if (img_load(im, 0, ~(u64)0, &t)) { img_store(J->dst, &t, off, 0); tens_free(&t); }
            off += img_c(im);
        }
    } else if (J->mode == 1 || J->mode == 2) {   /* bilinear / Lanczos */
        tens_t t;
        id im = arr_at(J->srcs, 0);
        if (img_load(im, 0, ~(u64)0, &t)) {
            tens_alloc(&o, t.n, (int)img_h(J->dst), (int)img_w(J->dst), t.c);
            sct_t tr = J->t;
            if (!J->has_t) { tr.sx = (double)o.w / t.w; tr.sy = (double)o.h / t.h; tr.tx = tr.ty = 0; }
            resample(&t, &o, tr, J->mode == 2);
            img_store(J->dst, &o, 0, 0);
            tens_free(&t);
        }
    } else {   /* fatia de canais do gradiente da concatenação */
        tens_t t;
        if (img_load(arr_at(J->srcs, 0), J->off, img_c(J->dst), &t)) { img_store(J->dst, &t, 0, 0); tens_free(&t); }
    }
    tens_free(&o);
    objc_release(J->srcs); objc_release(J->dst); free(J);
}
static id cj_sched(id cb, id srcs, id dst, int mode, u64 off, const sct_t *t) {
    cj_t *J = calloc(1, sizeof *J);
    J->srcs = objc_retain(srcs); J->dst = objc_retain(dst); J->mode = mode; J->off = off;
    if (t) { J->t = *t; J->has_t = 1; }
    mps_sched(cb, cj_run, J);
    return dst;
}

/* ---------------------------------------------------------------- execução */
typedef struct {
    id g, cb, dev;
    idmap_t val;
    id order, kern;
} ex_t;
static id val_of(ex_t *E, id node) { return map_get(&E->val, node); }
static id kern_of(ex_t *E, id f) {
    for (u64 i = 0; i < arr_n(E->order); i++)
        if (arr_at(E->order, i) == f) { id k = arr_at(E->kern, i); return k == ns_null() ? 0 : k; }
    return 0;
}
static int wants_state(ex_t *E, id st) {
    if (!st) return 0;
    if (getB(st, "exportFromGraph")) return 1;
    for (u64 i = 0; i < arr_n(E->order); i++) {
        id s = BO(arr_at(E->order, i), "_sst");
        for (u64 j = 0; s && j < arr_n(s); j++) if (arr_at(s, j) == st) return 1;
    }
    return 0;
}
static id one(id x) { id a = mps_arr(); arr_add(a, x); return objc_autorelease(a); }
static u64 out_fmt(ex_t *E, id like) { u64 f = BU(E->g, "format"); return f ? f : img_fmt(like); }

/* depois do gradiente de convolução ou de normalização: a fonte de dados atualiza e os kernels recarregam */
typedef struct { id ds, st, src, k1, k2; int kind; } uj_t;
static void upd_run(void *a) {
    uj_t *J = a;
    if (J->kind == 0) {
        if (MSG(BOOL, J->ds, "updateWithGradientState:sourceState:", J->st, J->src)) {
            MSG0(void, J->k1, "reloadWeightsAndBiasesFromDataSource");
            if (J->k2) MSG0(void, J->k2, "reloadWeightsAndBiasesFromDataSource");
        }
    } else if (J->kind == 1) {
        int a1 = cx_responds(J->ds->isa, sel_registerName("updateGammaAndBetaWithBatchNormalizationState:")) &&
                 MSG(BOOL, J->ds, "updateGammaAndBetaWithBatchNormalizationState:", J->st);
        int a2 = cx_responds(J->ds->isa, sel_registerName("updateMeanAndVarianceWithBatchNormalizationState:")) &&
                 MSG(BOOL, J->ds, "updateMeanAndVarianceWithBatchNormalizationState:", J->st);
        if (a1) MSG0(void, J->k1, "reloadGammaAndBetaFromDataSource");
        if (a2) MSG0(void, J->k1, "reloadMeanAndVarianceFromDataSource");
    } else {
        const char *s = J->kind == 2 ? "updateGammaAndBetaWithInstanceNormalizationStateBatch:" : "updateGammaAndBetaWithGroupNormalizationStateBatch:";
        if (MSG(BOOL, J->ds, s, one(J->st))) MSG0(void, J->k1, "reloadGammaAndBetaFromDataSource");
    }
    objc_release(J->ds); objc_release(J->st); if (J->src) objc_release(J->src);
    objc_release(J->k1); if (J->k2) objc_release(J->k2);
    free(J);
}
static void upd_sched(ex_t *E, int kind, id ds, id st, id src, id k1, id k2) {
    uj_t *J = calloc(1, sizeof *J);
    J->kind = kind; J->ds = objc_retain(ds); J->st = objc_retain(st); J->src = src ? objc_retain(src) : 0;
    J->k1 = objc_retain(k1); J->k2 = k2 ? objc_retain(k2) : 0;
    mps_sched(E->cb, upd_run, J);
}
static int responds(id o, const char *s) { return o && cx_responds(o->isa, sel_registerName(s)); }
static void train_update(ex_t *E, id fw, id gk, id st) {
    u64 style = BU(fw, "trainingStyle");
    id fk = kern_of(E, fw);
    if (!style || !fk || !st) return;
    if (mps_isa(fw, "MPSCNNConvolutionNode")) {
        id ds = BO(fw, "weights");
        id src = MSG(id, fk, "exportWeightsAndBiasesWithCommandBuffer:resultStateCanBeTemporary:", E->cb, (BOOL)NO);
        if (style == 2 && responds(ds, "updateWithCommandBuffer:gradientState:sourceState:")) {
            id r = MSG(id, ds, "updateWithCommandBuffer:gradientState:sourceState:", E->cb, st, src);
            if (r) {
                MSG(void, fk, "reloadWeightsAndBiasesWithCommandBuffer:state:", E->cb, r);
                if (gk && responds(gk, "reloadWeightsAndBiasesWithCommandBuffer:state:")) MSG(void, gk, "reloadWeightsAndBiasesWithCommandBuffer:state:", E->cb, r);
            }
        } else if (responds(ds, "updateWithGradientState:sourceState:"))
            upd_sched(E, 0, ds, st, src, fk, gk && responds(gk, "reloadWeightsAndBiasesFromDataSource") ? gk : 0);
    } else if (mps_isa(fw, "MPSCNNBatchNormalizationNode")) {
        id ds = BO(fw, "dataSource");
        if (style == 2 && responds(ds, "updateGammaAndBetaWithCommandBuffer:batchNormalizationState:")) {
            id r = MSG(id, ds, "updateGammaAndBetaWithCommandBuffer:batchNormalizationState:", E->cb, st);
            if (r) MSG(void, fk, "reloadGammaAndBetaWithCommandBuffer:gammaAndBetaState:", E->cb, r);
            if (responds(ds, "updateMeanAndVarianceWithCommandBuffer:batchNormalizationState:")) {
                id m = MSG(id, ds, "updateMeanAndVarianceWithCommandBuffer:batchNormalizationState:", E->cb, st);
                if (m) MSG(void, fk, "reloadMeanAndVarianceWithCommandBuffer:meanAndVarianceState:", E->cb, m);
            }
        } else if (responds(ds, "updateGammaAndBetaWithBatchNormalizationState:") || responds(ds, "updateMeanAndVarianceWithBatchNormalizationState:"))
            upd_sched(E, 1, ds, st, 0, fk, 0);
    } else if (mps_isa(fw, "MPSCNNInstanceNormalizationNode") || mps_isa(fw, "MPSCNNGroupNormalizationNode")) {
        int grp = mps_isa(fw, "MPSCNNGroupNormalizationNode");
        id ds = BO(fw, "dataSource");
        const char *gs = grp ? "updateGammaAndBetaWithCommandBuffer:groupNormalizationStateBatch:" : "updateGammaAndBetaWithCommandBuffer:instanceNormalizationStateBatch:";
        const char *cs = grp ? "updateGammaAndBetaWithGroupNormalizationStateBatch:" : "updateGammaAndBetaWithInstanceNormalizationStateBatch:";
        if (style == 2 && responds(ds, gs)) {
            id r = MSG(id, ds, gs, E->cb, one(st));
            if (r) MSG(void, fk, "reloadGammaAndBetaWithCommandBuffer:gammaAndBetaState:", E->cb, r);
        } else if (responds(ds, cs)) upd_sched(E, grp ? 3 : 2, ds, st, 0, fk, 0);
    }
}

/* roda um nó; devolve a imagem de resultado (autoliberada ou nula) e, se pedido, o estado */
static id run_node(ex_t *E, id f, id k, int want, id *state) {
    id fs = BO(f, "_srcs");
    u64 ns = arr_n(fs);
    id in0 = ns > 0 ? val_of(E, arr_at(fs, 0)) : 0, in1 = ns > 1 ? val_of(E, arr_at(fs, 1)) : 0;
    *state = 0;
    if (mps_isa(f, "MPSNNConcatenationNode")) {
        id a = mps_arr();
        u64 c = 0;
        for (u64 i = 0; i < ns; i++) { id im = val_of(E, arr_at(fs, i)); if (!im) { objc_release(a); return 0; } arr_add(a, im); c += img_c(im); }
        id d = img_new(E->dev, out_fmt(E, in0), img_w(in0), img_h(in0), c, img_n(in0));
        cj_sched(E->cb, a, d, 0, 0, 0);
        objc_release(a);
        if (want) *state = objc_autorelease(mps_state_new("MPSNNGradientState", 0, 0, d));
        return objc_autorelease(d);
    }
    if (mps_isa(f, "MPSNNConcatenationGradientNode")) {
        id fw = BO(f, "_fwdnode");
        if (!fw) fw = prod_of(BO(f, "gradientState"));
        id g = in0, src = in1, ffs = fw ? BO(fw, "_srcs") : 0;
        if (!g || !src || !ffs) return 0;
        u64 off = 0;
        for (u64 i = 0; i < arr_n(ffs); i++) {
            if (arr_at(ffs, i) == arr_at(fs, 1)) break;
            id im = val_of(E, arr_at(ffs, i));
            off += im ? img_c(im) : 0;
        }
        id d = img_new(E->dev, out_fmt(E, g), img_w(src), img_h(src), img_c(src), img_n(src));
        cj_sched(E->cb, one(g), d, 3, off, 0);
        return objc_autorelease(d);
    }
    if (mps_isa(f, "MPSNNScaleNode")) {
        if (!in0) return 0;
        mtl_size_t sz = {img_w(in0), img_h(in0), 1};
        bg_get_b(f, mk("size"), &sz, sizeof sz);
        sct_t t;
        int has = 0;
        id tp = BO(f, "transformProvider");
        if (responds(tp, "transformForSourceImage:handle:")) { t = MSG(sct_t, tp, "transformForSourceImage:handle:", in0, BO(arr_at(fs, 0), "handle")); has = 1; }
        id d = img_new(E->dev, out_fmt(E, in0), sz.w, sz.h, img_c(in0), img_n(in0));
        cj_sched(E->cb, one(in0), d, mps_isa(f, "MPSNNLanczosScaleNode") ? 2 : 1, 0, has ? &t : 0);
        return objc_autorelease(d);
    }
    if (!k) return 0;
    if (mps_isa(f, "MPSCNNLossNode")) {
        id lab = val_of(E, BO(f, "inputLabels"));
        return in0 && lab ? MSG(id, k, "encodeToCommandBuffer:sourceImage:labels:", E->cb, in0, lab) : 0;
    }
    if (mps_isa(f, "MPSNNForwardLossNode")) {
        if (!in0 || !in1) return 0;
        id w = ns > 2 ? val_of(E, arr_at(fs, 2)) : 0, sts = 0;
        id r = MSG(id, k, "encodeBatchToCommandBuffer:sourceImages:labels:weights:destinationStates:destinationStateIsTemporary:", E->cb, one(in0),
                   one(in1), w ? one(w) : (id)0, want ? &sts : (id *)0, (BOOL)NO);
        if (want && sts && arr_n(sts)) *state = arr_at(sts, 0);
        return r && arr_n(r) ? arr_at(r, 0) : 0;
    }
    if (mps_isa(f, "MPSNNLossGradientNode")) {
        id lab = ns > 2 ? val_of(E, arr_at(fs, 2)) : 0, w = ns > 3 ? val_of(E, arr_at(fs, 3)) : 0;
        id st = val_of(E, BO(f, "gradientState"));
        if (!in0 || !in1 || !lab) return 0;
        id r = MSG(id, k, "encodeBatchToCommandBuffer:sourceGradients:sourceImages:labels:weights:sourceStates:", E->cb, one(in0), one(in1), one(lab),
                   w ? one(w) : (id)0, st ? one(st) : (id)0);
        return r && arr_n(r) ? arr_at(r, 0) : 0;
    }
    if (mps_isa(f, "MPSNNGradientFilterNode")) {
        id st = val_of(E, BO(f, "gradientState"));
        if (!in0 || !in1) return 0;
        id r = MSG(id, k, "encodeToCommandBuffer:sourceGradient:sourceImage:gradientState:", E->cb, in0, in1, st);
        id fw = BO(f, "_fwdnode");
        if (!fw) fw = prod_of(BO(f, "gradientState"));
        if (fw && (mps_isa(f, "MPSCNNConvolutionGradientNode") || mps_isa(f, "MPSCNNBatchNormalizationGradientNode") ||
                   mps_isa(f, "MPSCNNInstanceNormalizationGradientNode") || mps_isa(f, "MPSCNNGroupNormalizationGradientNode")))
            train_update(E, fw, k, st);
        return r;
    }
    if (mps_isa(f, "MPSNNBinaryArithmeticNode")) {
        if (!in0 || !in1) return 0;
        if (want) return MSG(id, k, "encodeToCommandBuffer:primaryImage:secondaryImage:destinationState:destinationStateIsTemporary:", E->cb, in0, in1, state, (BOOL)NO);
        return MSG(id, k, "encodeToCommandBuffer:primaryImage:secondaryImage:", E->cb, in0, in1);
    }
    if (!in0) return 0;
    id r;
    if (mps_isa(f, "MPSNNReshapeNode"))
        r = MSG(id, k, "encodeToCommandBuffer:sourceImage:reshapedWidth:reshapedHeight:reshapedFeatureChannels:", E->cb, in0, BU(f, "resultWidth"),
                BU(f, "resultHeight"), BU(f, "resultFeatureChannels"));
    else if (BO(f, "_ctstate")) {
        id cs = val_of(E, BO(f, "_ctstate"));
        if (want) r = MSG(id, k, "encodeToCommandBuffer:sourceImage:convolutionGradientState:destinationState:destinationStateIsTemporary:", E->cb, in0, cs, state, (BOOL)NO);
        else r = MSG(id, k, "encodeToCommandBuffer:sourceImage:convolutionGradientState:", E->cb, in0, cs);
        return r;
    } else if (want) return MSG(id, k, "encodeToCommandBuffer:sourceImage:destinationState:destinationStateIsTemporary:", E->cb, in0, state, (BOOL)NO);
    else return MSG(id, k, "encodeToCommandBuffer:sourceImage:", E->cb, in0);
    if (want && r) *state = MSG(id, k, "resultStateForSourceImage:sourceStates:destinationImage:", in0, (id)0, r);
    return r;
}
/* um encode do grafo: devolve a primeira imagem de resultado (autoliberada) ou nula */
static id g_exec(id g, id cb, id simgs, id sstates, id inter, id dst_states, id all_results) {
    ex_t E;
    memset(&E, 0, sizeof E);
    E.g = g; E.cb = cb; E.dev = BO(g, "device");
    if (!E.dev) E.dev = mps_cb_dev(cb);
    E.order = BO(g, "_order"); E.kern = BO(g, "_kern");
    id si = BO(g, "_srcn"), ss = BO(g, "_ssn"), res = BO(g, "_res");
    if (!E.order || !res || !cb) return 0;
    if (arr_n(si) && (!simgs || arr_n(simgs) < arr_n(si))) return 0;
    for (u64 i = 0; i < arr_n(si); i++) map_put(&E.val, arr_at(si, i), arr_at(simgs, i));
    for (u64 i = 0; i < arr_n(ss); i++) map_put(&E.val, arr_at(ss, i), sstates && i < arr_n(sstates) ? arr_at(sstates, i) : 0);
    int ok = 1;
    for (u64 i = 0; i < arr_n(E.order) && ok; i++) {
        id f = arr_at(E.order, i), k = arr_at(E.kern, i);
        if (k == ns_null()) k = 0;
        id rs = BO(f, "resultState"), st = 0;
        int want = wants_state(&E, rs);
        id r = run_node(&E, f, k, want, &st);
        if (!r) { ok = 0; break; }
        map_put(&E.val, BO(f, "resultImage"), r);
        if (rs && st) map_put(&E.val, rs, st);
        if (inter && getB(BO(f, "resultImage"), "exportFromGraph")) {
            int is_res = 0;
            for (u64 j = 0; j < arr_n(res); j++) if (arr_at(res, j) == BO(f, "resultImage")) is_res = 1;
            if (!is_res) arr_add(inter, r);
        }
        if (dst_states && rs && st && getB(rs, "exportFromGraph")) arr_add(dst_states, st);
    }
    id out = 0;
    if (ok) {
        if (all_results) for (u64 j = 0; j < arr_n(res); j++) { id v = val_of(&E, arr_at(res, j)); arr_add(all_results, v ? v : ns_null()); }
        out = val_of(&E, arr_at(res, 0));
        if (out && !(BU(g, "_need") & 1)) out = 0;
        if (out) objc_autorelease(objc_retain(out));
    }
    map_free(&E.val);
    return out;
}
static id gr_enc5(id g, SEL c, id cb, id simgs, id sst, id inter, id dsts) { (void)c; return g_exec(g, cb, simgs, sst, inter, dsts, 0); }
static id gr_enc2(id g, SEL c, id cb, id simgs) { (void)c; return g_exec(g, cb, simgs, 0, 0, 0, 0); }
/* lote: as fontes são NSArray<MPSImageBatch>; roda o grafo uma vez por elemento e junta os resultados */
static id gr_encb5(id g, SEL c, id cb, id simgs, id sst, id inter, id dsts) {
    (void)c;
    if (!simgs || !arr_n(simgs)) return 0;
    u64 nb = arr_n(arr_at(simgs, 0));
    id out = mps_arr();
    id ih = BO(g, "intermediateImageHandles"), rh = BO(g, "resultStateHandles");
    u64 ni = ih ? arr_n(ih) : 0, nr = rh ? arr_n(rh) : 0;
    id ib = mps_arr(), sb = mps_arr();
    for (u64 i = 0; i < ni; i++) { id a = mps_arr(); arr_add(ib, a); objc_release(a); }
    for (u64 i = 0; i < nr; i++) { id a = mps_arr(); arr_add(sb, a); objc_release(a); }
    for (u64 b = 0; b < nb; b++) {
        id s1 = mps_arr(), t1 = mps_arr(), i1 = mps_arr(), d1 = mps_arr();
        for (u64 i = 0; i < arr_n(simgs); i++) arr_add(s1, arr_at(arr_at(simgs, i), b));
        for (u64 i = 0; sst && i < arr_n(sst); i++) { id x = arr_at(sst, i); arr_add(t1, arr_n(x) > b ? arr_at(x, b) : arr_at(x, 0)); }
        id r = g_exec(g, cb, s1, t1, i1, d1, 0);
        if (r) arr_add(out, r);
        for (u64 i = 0; i < ni && i < arr_n(i1); i++) arr_add(arr_at(ib, i), arr_at(i1, i));
        for (u64 i = 0; i < nr && i < arr_n(d1); i++) arr_add(arr_at(sb, i), arr_at(d1, i));
        objc_release(s1); objc_release(t1); objc_release(i1); objc_release(d1);
    }
    for (u64 i = 0; inter && i < ni; i++) arr_add(inter, arr_at(ib, i));
    for (u64 i = 0; dsts && i < nr; i++) arr_add(dsts, arr_at(sb, i));
    objc_release(ib); objc_release(sb);
    if (!arr_n(out)) { objc_release(out); return 0; }
    return objc_autorelease(out);
}
static id gr_encb3(id g, SEL c, id cb, id simgs, id sst) { return gr_encb5(g, c, cb, simgs, sst, 0, 0); }
typedef void (*ch_inv_t)(void *, id, id);
static id gr_async(id g, SEL c, id simgs, void *blk) {
    (void)c;
    id dev = BO(g, "device");
    if (!dev) return 0;
    id q = MSG0(id, dev, "newCommandQueue"), cb = q ? MSG0(id, q, "commandBuffer") : 0;
    id r = cb ? g_exec(g, cb, simgs, 0, 0, 0, 0) : 0;
    if (cb) { MSG0(void, cb, "commit"); MSG0(void, cb, "waitUntilCompleted"); }
    if (blk) ((ch_inv_t)(((void **)blk)[2]))(blk, r, 0);
    if (q) objc_release(q);
    return r;
}
static u64 read_count(id g, id nodes, u64 i) {
    if (!nodes || i >= arr_n(nodes)) return 0;
    id n = arr_at(nodes, i), order = BO(g, "_order");
    u64 c = 0;
    for (u64 j = 0; order && j < arr_n(order); j++) {
        id f = arr_at(order, j), s = BO(f, "_srcs"), t = BO(f, "_sst");
        for (u64 q = 0; s && q < arr_n(s); q++) c += arr_at(s, q) == n;
        for (u64 q = 0; t && q < arr_n(t); q++) c += arr_at(t, q) == n;
    }
    return c;
}
static u64 gr_rc_img(id g, SEL c, u64 i) { (void)c; return read_count(g, BO(g, "_srcn"), i); }
static u64 gr_rc_st(id g, SEL c, u64 i) { (void)c; return read_count(g, BO(g, "_ssn"), i); }
static void gr_reload(id g, SEL c) {
    (void)c;
    id ks = BO(g, "_kern");
    const char *sels[] = {"reloadWeightsAndBiasesFromDataSource", "reloadGammaAndBetaFromDataSource", "reloadMeanAndVarianceFromDataSource", 0};
    for (u64 i = 0; ks && i < arr_n(ks); i++) {
        id k = arr_at(ks, i);
        if (k == ns_null()) continue;
        for (int s = 0; sels[s]; s++) if (responds(k, sels[s])) MSG0(void, k, sels[s]);
    }
}

/* ================================================================ registro */
#define A(cls, sel, f) do { cx_class_t *_k = mps_cls(cls); if (_k) cx_add_method(_k, sel, (void *)(f)); } while (0)
void cx_mps_onda14_grafo_init(void) {
    mps_hook("MPSNNImageNode", hk_imgnode);
    mps_hook("MPSNNFilterNode", hk_fnode);
    mps_hook("MPSNNGraph", hk_graph);
    const char *fn = "MPSNNFilterNode";
    A(fn, "gradientFilterWithSource:", fn_grad1);
    A(fn, "gradientFilterWithSources:", fn_grad1s);
    A(fn, "gradientFiltersWithSource:", fn_gradn);
    A(fn, "gradientFiltersWithSources:", fn_gradns);
    A(fn, "trainingGraphWithSourceGradient:nodeHandler:", fn_training);
    const char *g = "MPSNNGraph";
    A(g, "encodeToCommandBuffer:sourceImages:sourceStates:intermediateImages:destinationStates:", gr_enc5);
    A(g, "encodeToCommandBuffer:sourceImages:", gr_enc2);
    A(g, "encodeBatchToCommandBuffer:sourceImages:sourceStates:intermediateImages:destinationStates:", gr_encb5);
    A(g, "encodeBatchToCommandBuffer:sourceImages:sourceStates:", gr_encb3);
    A(g, "executeAsyncWithSourceImages:completionHandler:", gr_async);
    A(g, "readCountForSourceImageAtIndex:", gr_rc_img);
    A(g, "readCountForSourceStateAtIndex:", gr_rc_st);
    A(g, "reloadFromDataSources", gr_reload);
}
