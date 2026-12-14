/*
 * mOS libSystem — Vision: o resto dos pedidos públicos.
 *
 * Reais (processamento de imagem sem modelo, algoritmos em vision_core2.c e vision_core3.c):
 *  - VNDetectHorizonRequest: reta mais forte até ±30° (Hough nas bordas). Sem reta clara, results fica vazio.
 *  - VNHomographicImageRegistrationRequest: homografia entre a imagem do handler (referência) e a alvo, por
 *    Lucas-Kanade direto de 8 parâmetros. warpTransform em pixels, y para cima, coluna a coluna (matrix_float3x3):
 *    leva um ponto da alvo ao ponto da referência.
 *  - VNTrackHomographicImageRegistrationRequest e VNTrackTranslationalImageRegistrationRequest (VNStatefulRequest):
 *    o quadro anterior faz o papel da imagem alvo; o primeiro quadro não tem observação.
 *  - VNGenerateOpticalFlowRequest (da imagem alvo para a do handler) e VNTrackOpticalFlowRequest (do quadro anterior
 *    para o atual): fluxo denso em pixels (y para baixo, linha 0 em cima), num VNPixelBufferObservation em
 *    TwoComponent32Float ('2C0f', o padrão) ou TwoComponent16Half ('2C0h'). computationAccuracy escolhe quantos
 *    refinamentos por nível da pirâmide (1 a 4). As duas imagens têm de ter o mesmo tamanho (senão,
 *    VNErrorInvalidArgument).
 *  - VNDetectTrajectoriesRequest: diferença entre três quadros seguidos acha os objetos em movimento (componentes
 *    conexas, raio filtrado por objectMinimum/MaximumNormalizedRadius), cada um segue o mais próximo da posição
 *    prevista e, com trajectoryLength pontos, ajusta a parábola y = a x² + b x + c por mínimos quadrados
 *    (coordenadas normalizadas). Sem carimbo de tempo nos quadros do VNSequenceRequestHandler, timeRange é zero.
 *  - VNDetectDocumentSegmentationRequest: o maior quadrilátero do detector de retângulos do vision.c.
 *  - VNGenerateForegroundInstanceMaskRequest: saliência por contraste de frequência, limiar de Otsu e componentes
 *    conexas (até 8 instâncias, cada uma com ao menos 1% da área), máscara OneComponent8 na resolução reduzida.
 *  - VNVideoProcessor: lê os quadros do arquivo pelo AVAssetReader do avfaudio.c e passa cada um, com a cadência de
 *    cada pedido (quadros por segundo ou intervalo), a um VNSequenceRequestHandler. Os erros de cada pedido vão ao
 *    bloco dele, como no macOS.
 *
 * Erro documentado (o mOS não tem os modelos de aprendizado de máquina que eles usam): VNCalculateImageAestheticsScores,
 * VNDetectFaceCaptureQuality, VNDetectHumanBodyPose, VNDetectHumanHandPose, VNDetectAnimalBodyPose,
 * VNDetectHumanBodyPose3D, VNRecognizeAnimals, VNGeneratePersonInstanceMask e VNCoreMLRequest terminam com NSError
 * com.apple.vis código 19 (VNErrorUnsupportedRequest) no bloco e no performRequests:error:, que devolve NO. As
 * listas de articulações, grupos e animais suportados são as de verdade. VNCoreMLModel guarda o MLModel e as
 * propriedades (o CoreML do mOS não roda modelos, ver coreml.c).
 *
 * frameAnalysisSpacing é guardado mas não pula quadros: o VNSequenceRequestHandler não recebe carimbo de tempo.
 * Código original do mOS (MIT).
 */
#include "foundation.h"
#include "vision_core3.h"
#include "vision_geom.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void *malloc(size_t n);
void *calloc(size_t n, size_t m);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
double sqrt(double), fabs(double);
int CVPixelBufferCreateWithBytes(void *a, u64 w, u64 h, u32 fmt, void *base, u64 bpr, void (*rel)(void *, const void *), void *ctx, id attrs, void **out);
void *CMSampleBufferGetImageBuffer(void *sb);
void vc_saliency(const uint8_t *y, int w, int h, float *out, int ow, int oh, float *box);
int vc_translation(const uint8_t *ref, const uint8_t *tgt, int w, int h, int *dx, int *dy);

typedef struct { double x, y, w, h; } rc_t;
typedef struct { double a, b, c, d, tx, ty; } aff_t;
typedef struct { i64 value; i32 scale; u32 flags; i64 epoch; } cmt_t;
typedef struct { cmt_t start, duration; } cmr_t;
cmt_t CMSampleBufferGetPresentationTimeStamp(void *sb);

/* de vision.c e vision_more.c */
unsigned cx_vision_req_size(void);
unsigned cx_vision_more_req_size(void);
id cx_vision_req_init(id s, void *completion);
id cx_vision_obs_new(cx_class_t *k, rc_t box);
void cx_vision_obs_set_conf(id o, float c);
int cx_vision_luma(void *img, int is_pb, int *w, int *h, u8 **y);
int cx_vision_target(id q, const u8 **y, int *w, int *h);
void cx_vision_pbo_set(id o, void *pb);
void cx_vision_al_set(id o, aff_t t);
BOOL cx_vision_run_luma(const u8 *y, int w, int h, id requests, id *err);
id cx_vn_joint_names(int kind);
id cx_vn_group_names(int kind);

static id cls(const char *n) { return (id)cx_class_named(n); }
static int is(id o, cx_class_t *k) { return o && cx_is_subclass(object_getClass(o), k); }
static id marr(void) { return MSG0(id, cls("NSMutableArray"), "array"); }
static id verr(long code, const char *msg) {
    id ui = MSG(id, cls("NSDictionary"), "dictionaryWithObject:forKey:", cx_str(msg), cx_str("NSLocalizedDescription"));
    return MSG(id, cls("NSError"), "errorWithDomain:code:userInfo:", cx_str("com.apple.vis"), code, ui);
}
static id unsupported(void) { return verr(19 /* VNErrorUnsupportedRequest */, "O mOS não tem o modelo de aprendizado de máquina que este pedido usa."); }
static void setobj(id *slot, id v) { if (v) objc_retain(v); if (*slot) objc_release(*slot); *slot = v; }
static void free_ctx(void *ctx, const void *b) { (void)b; free(ctx); }
static double cmt_sec(cmt_t t) { return (t.flags & 1) && t.scale ? (double)t.value / t.scale : 0; }

#define CLS(n) cx_class_t n##_c __asm__("OBJC_CLASS_$_" #n), n##_m __asm__("OBJC_METACLASS_$_" #n);
CLS(VNStatefulRequest) CLS(VNDetectHorizonRequest) CLS(VNHomographicImageRegistrationRequest)
CLS(VNTrackHomographicImageRegistrationRequest) CLS(VNTrackTranslationalImageRegistrationRequest)
CLS(VNTrackOpticalFlowRequest) CLS(VNGenerateOpticalFlowRequest) CLS(VNDetectTrajectoriesRequest)
CLS(VNCalculateImageAestheticsScoresRequest) CLS(VNDetectDocumentSegmentationRequest) CLS(VNDetectFaceCaptureQualityRequest)
CLS(VNDetectHumanBodyPoseRequest) CLS(VNDetectHumanHandPoseRequest) CLS(VNDetectAnimalBodyPoseRequest)
CLS(VNDetectHumanBodyPose3DRequest) CLS(VNRecognizeAnimalsRequest) CLS(VNGenerateForegroundInstanceMaskRequest)
CLS(VNGeneratePersonInstanceMaskRequest) CLS(VNCoreMLModel) CLS(VNCoreMLRequest)
CLS(VNVideoProcessor) CLS(VNVideoProcessorCadence) CLS(VNVideoProcessorFrameRateCadence)
CLS(VNVideoProcessorTimeIntervalCadence) CLS(VNVideoProcessorRequestProcessingOptions)
#define EXT(n) extern cx_class_t n##_c __asm__("OBJC_CLASS_$_" #n);
EXT(VNImageBasedRequest) EXT(VNImageRegistrationRequest) EXT(VNTargetedImageRequest) EXT(VNTrackingRequest)
EXT(VNImageTranslationAlignmentObservation) EXT(VNPixelBufferObservation) EXT(VNDetectRectanglesRequest)
EXT(VNSequenceRequestHandler) EXT(VNImageRequestHandler)

/* ================================================================ estado dos pedidos daqui */
#define TRK_MAX 16
#define TRK_PTS 64
typedef struct { float x[TRK_PTS], y[TRK_PTS], r[TRK_PTS]; int n, miss; id uuid; } trk_t;
typedef struct {
    cmt_t spacing; i64 latency;                                     /* VNStatefulRequest */
    u8 *prev, *prev2; int pw, ph;                                   /* quadros anteriores (reduzidos ou não) */
    i64 accuracy; u32 pixfmt; BOOL keep;                            /* fluxo óptico */
    i64 traj_len; float rmin, rmax, smin, smax; cmt_t target_time; trk_t *trk;   /* trajetórias */
    i64 max_hands; id faces;                                        /* mão, qualidade do rosto */
    id model; i64 crop;                                             /* CoreML */
} r2_t;
static r2_t *R2(id q) {
    unsigned off = cx_vision_req_size();
    if (is(q, &VNTargetedImageRequest_c) || is(q, &VNTrackingRequest_c)) off += cx_vision_more_req_size();
    return (r2_t *)((u8 *)q + off);
}
static void r2_destruct(id s, SEL c) {
    (void)c;
    r2_t *r = R2(s);
    free(r->prev); free(r->prev2); r->prev = r->prev2 = 0;
    if (r->trk) { for (int i = 0; i < TRK_MAX; i++) if (r->trk[i].uuid) objc_release(r->trk[i].uuid); free(r->trk); r->trk = 0; }
    if (r->faces) objc_release(r->faces);
    if (r->model) objc_release(r->model);
    r->faces = r->model = 0;
}
static void r2_defaults(id s) {
    r2_t *r = R2(s);
    cmt_t z = {0, 1, 1, 0};
    r->spacing = z; r->target_time = z;
    r->accuracy = 1; r->pixfmt = 0x32433066;                         /* Medium, '2C0f' */
    r->rmin = 0; r->rmax = 1; r->smin = 0; r->smax = 1;
    r->max_hands = 2; r->crop = 0;                                   /* VNImageCropAndScaleOptionCenterCrop */
    r->latency = is(s, &VNDetectTrajectoriesRequest_c) ? 2 : 1;
}
/* guarda o quadro atual como anterior; devolve o anterior em *p (0 no primeiro quadro ou se o tamanho mudou) */
static const u8 *swap_prev(r2_t *r, const u8 *y, int w, int h) {
    if (r->prev && (r->pw != w || r->ph != h)) { free(r->prev); free(r->prev2); r->prev = r->prev2 = 0; }
    free(r->prev2);
    r->prev2 = r->prev;
    r->prev = malloc((size_t)w * h);
    if (r->prev) memcpy(r->prev, y, (size_t)w * h);
    r->pw = w; r->ph = h;
    return r->prev2;
}

/* ---------------------------------------------------------------- inits e propriedades */
static id q_init(id s, SEL c) { (void)c; cx_vision_req_init(s, 0); r2_defaults(s); return s; }
static id q_init_h(id s, SEL c, void *h) { (void)c; cx_vision_req_init(s, h); r2_defaults(s); return s; }
static id st_init_spacing(id s, SEL c, cmt_t sp, void *h) { q_init_h(s, c, h); R2(s)->spacing = sp; return s; }
static cmt_t st_spacing(id s, SEL c) { (void)c; return R2(s)->spacing; }
static i64 st_latency(id s, SEL c) { (void)c; return R2(s)->latency; }
/* VNGenerateOpticalFlowRequest herda os inits de VNTargetedImageRequest: completa os padrões depois deles */
static id of_init_cg(id s, SEL c, void *img, id o) {
    IMP sup = cx_lookup(&VNTargetedImageRequest_c, c);
    s = ((id (*)(id, SEL, void *, id))sup)(s, c, img, o);
    if (s) r2_defaults(s);
    return s;
}
static id of_init_cg_h(id s, SEL c, void *img, id o, void *h) {
    IMP sup = cx_lookup(&VNTargetedImageRequest_c, c);
    s = ((id (*)(id, SEL, void *, id, void *))sup)(s, c, img, o, h);
    if (s) r2_defaults(s);
    return s;
}
static i64 of_acc(id s, SEL c) { (void)c; return R2(s)->accuracy; }
static void of_set_acc(id s, SEL c, i64 v) { (void)c; R2(s)->accuracy = v < 0 ? 0 : v > 3 ? 3 : v; }
static u32 of_fmt(id s, SEL c) { (void)c; return R2(s)->pixfmt; }
static void of_set_fmt(id s, SEL c, u32 v) { (void)c; if (v == 0x32433066 || v == 0x32433068) R2(s)->pixfmt = v; }
static BOOL of_keep(id s, SEL c) { (void)c; return R2(s)->keep; }
static void of_set_keep(id s, SEL c, BOOL v) { (void)c; R2(s)->keep = v; }

static id tj_init(id s, SEL c, cmt_t sp, i64 len, void *h) {
    st_init_spacing(s, c, sp, h);
    R2(s)->traj_len = len < 5 ? 5 : len > TRK_PTS ? TRK_PTS : len;   /* o macOS pede pelo menos 5 */
    return s;
}
static i64 tj_len(id s, SEL c) { (void)c; return R2(s)->traj_len; }
#define RF(get, set, field) static float get(id s, SEL c) { (void)c; return R2(s)->field; } \
    static void set(id s, SEL c, float v) { (void)c; R2(s)->field = v < 0 ? 0 : v > 1 ? 1 : v; }
RF(tj_rmin, tj_set_rmin, rmin) RF(tj_rmax, tj_set_rmax, rmax) RF(tj_smin, tj_set_smin, smin) RF(tj_smax, tj_set_smax, smax)
static cmt_t tj_target(id s, SEL c) { (void)c; return R2(s)->target_time; }
static void tj_set_target(id s, SEL c, cmt_t t) { (void)c; R2(s)->target_time = t; }

static u64 hand_max(id s, SEL c) { (void)c; return (u64)R2(s)->max_hands; }
static void hand_set_max(id s, SEL c, u64 v) { (void)c; R2(s)->max_hands = (i64)v; }
static id fq_faces(id s, SEL c) { (void)c; return R2(s)->faces; }
static void fq_set_faces(id s, SEL c, id a) { (void)c; id v = a ? MSG0(id, a, "copy") : 0; setobj(&R2(s)->faces, v); if (v) objc_release(v); }

/* listas de articulações (os tipos batem com vision_geom.c: 1 corpo, 2 mão, 3 animal, 4 corpo 3D) */
static int pose_kind(id k) {
    cx_class_t *c = (cx_class_t *)k;
    if (cx_is_subclass(c, &VNDetectHumanBodyPose3DRequest_c)) return 4;
    if (cx_is_subclass(c, &VNDetectHumanBodyPoseRequest_c)) return 1;
    if (cx_is_subclass(c, &VNDetectHumanHandPoseRequest_c)) return 2;
    if (cx_is_subclass(c, &VNDetectAnimalBodyPoseRequest_c)) return 3;
    return 0;
}
static id pose_joints(id s, SEL c, id *err) { (void)c; if (err) *err = 0; return cx_vn_joint_names(pose_kind((id)object_getClass(s))); }
static id pose_groups(id s, SEL c, id *err) { (void)c; if (err) *err = 0; return cx_vn_group_names(pose_kind((id)object_getClass(s))); }
static id pose_joints_rev(id k, SEL c, u64 rev, id *err) { (void)c; (void)rev; if (err) *err = 0; return cx_vn_joint_names(pose_kind(k)); }
static id pose_groups_rev(id k, SEL c, u64 rev, id *err) { (void)c; (void)rev; if (err) *err = 0; return cx_vn_group_names(pose_kind(k)); }
extern const void *VNAnimalIdentifierCat, *VNAnimalIdentifierDog;
static id animals(void) { return MSG(id, cls("NSArray"), "arrayWithObjects:count:", ((id[]){(id)VNAnimalIdentifierCat, (id)VNAnimalIdentifierDog}), (u64)2); }
static id an_supported(id s, SEL c, id *err) { (void)s; (void)c; if (err) *err = 0; return animals(); }
static id an_known(id k, SEL c, u64 rev, id *err) { (void)k; (void)c; (void)rev; if (err) *err = 0; return animals(); }

/* ---------------------------------------------------------------- CoreML */
typedef struct { cx_class_t *isa; id model, input, provider; } vnml_t;
#define ML(o) ((vnml_t *)(o))
static id ml_for(id k, SEL c, id model, id *err) {
    (void)k; (void)c;
    if (!model) { if (err) *err = verr(15 /* VNErrorInvalidModel */, "Modelo nulo."); return 0; }
    vnml_t *m = (vnml_t *)cx_alloc_instance(&VNCoreMLModel_c);
    m->model = objc_retain(model);
    if (err) *err = 0;
    return objc_autorelease((id)m);
}
static id ml_input(id s, SEL c) { (void)c; return ML(s)->input; }
static void ml_set_input(id s, SEL c, id v) { (void)c; id cp = v ? MSG0(id, v, "copy") : 0; setobj(&ML(s)->input, cp); if (cp) objc_release(cp); }
static id ml_provider(id s, SEL c) { (void)c; return ML(s)->provider; }
static void ml_set_provider(id s, SEL c, id v) { (void)c; setobj(&ML(s)->provider, v); }
static void ml_destruct(id s, SEL c) {
    (void)c;
    if (ML(s)->model) objc_release(ML(s)->model);
    if (ML(s)->input) objc_release(ML(s)->input);
    if (ML(s)->provider) objc_release(ML(s)->provider);
    ML(s)->model = ML(s)->input = ML(s)->provider = 0;
}
static id cm_init(id s, SEL c, id model) { q_init(s, c); setobj(&R2(s)->model, model); return s; }
static id cm_init_h(id s, SEL c, id model, void *h) { q_init_h(s, c, h); setobj(&R2(s)->model, model); return s; }
static id cm_model(id s, SEL c) { (void)c; return R2(s)->model; }
static u64 cm_crop(id s, SEL c) { (void)c; return (u64)R2(s)->crop; }
static void cm_set_crop(id s, SEL c, u64 v) { (void)c; R2(s)->crop = (i64)v; }

/* ================================================================ execução */
static void add(id results, id o) { if (o) MSG(void, results, "addObject:", o); }
static rc_t all_rc(void) { rc_t r = {0, 0, 1, 1}; return r; }

static void run_horizon(const u8 *y, int w, int h, id results) {
    double a;
    float k = vc_horizon(y, w, h, &a);
    if (k < 0) return;
    add(results, cx_vn_horizon_new(a, k));
}

/* H (alvo -> referência, pixels, y para baixo, linhas) -> colunas de M H M, com M = (x, h - y) */
static id homography_obs(const double H[9], int h) {
    double M[9] = {1, 0, 0, 0, -1, (double)h, 0, 0, 1}, T[9], R[9];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
        T[3 * i + j] = 0;
        for (int k = 0; k < 3; k++) T[3 * i + j] += M[3 * i + k] * H[3 * k + j];
    }
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
        R[3 * i + j] = 0;
        for (int k = 0; k < 3; k++) R[3 * i + j] += T[3 * i + k] * M[3 * k + j];
    }
    double n = R[8] != 0 ? R[8] : 1;
    float cols[9];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) cols[3 * i + j] = (float)(R[3 * j + i] / n);
    return cx_vn_homography_new(cols);
}
static void run_homography(const u8 *ref, const u8 *tgt, int w, int h, id results) {
    double H[9];
    if (vc_homography(ref, tgt, w, h, H)) return;                   /* não convergiu: sem observação */
    add(results, homography_obs(H, h));
}
static void run_translation(const u8 *ref, const u8 *tgt, int w, int h, id results) {
    int dx, dy;
    if (vc_translation(ref, tgt, w, h, &dx, &dy)) return;
    id o = cx_vision_obs_new(&VNImageTranslationAlignmentObservation_c, all_rc());
    aff_t t = {1, 0, 0, 1, dx, -dy};                                /* pixels, y para cima, como vision_more.c */
    cx_vision_al_set(o, t);
    add(results, o);
}

static u16 to_half(float f) {
    union { float f; u32 u; } v = {f};
    u32 s = (v.u >> 16) & 0x8000, e = (v.u >> 23) & 0xff, m = v.u & 0x7fffff;
    if (e == 0xff) return (u16)(s | 0x7c00 | (m ? 0x200 : 0));
    int ne = (int)e - 127 + 15;
    if (ne >= 31) return (u16)(s | 0x7c00);
    if (ne <= 0) {
        if (ne < -10) return (u16)s;
        m |= 0x800000;
        u32 sh = (u32)(14 - ne);
        u32 hm = m >> sh;
        if ((m >> (sh - 1)) & 1) hm++;
        return (u16)(s | hm);
    }
    u32 hm = m >> 13;
    u32 r = s | ((u32)ne << 10) | hm;
    if (m & 0x1000) r++;                                            /* arredonda (o vai-um pode subir o expoente) */
    return (u16)r;
}
static id run_flow(id q, const u8 *a, const u8 *b, int w, int h, id results) {
    r2_t *r = R2(q);
    float *uv = malloc(sizeof(float) * 2 * (size_t)w * h);
    if (!uv) return verr(10 /* VNErrorOutOfMemory */, "Sem memória para o fluxo óptico.");
    if (vc_optical_flow(a, b, w, h, (int)r->accuracy + 1, uv)) { free(uv); return verr(3, "O fluxo óptico não pôde ser calculado."); }
    void *pb = 0;
    if (r->pixfmt == 0x32433068) {                                  /* TwoComponent16Half */
        u16 *hv = malloc(sizeof(u16) * 2 * (size_t)w * h);
        if (!hv) { free(uv); return verr(10, "Sem memória para o fluxo óptico."); }
        for (size_t i = 0; i < 2 * (size_t)w * h; i++) hv[i] = to_half(uv[i]);
        free(uv);
        CVPixelBufferCreateWithBytes(0, (u64)w, (u64)h, 0x32433068, hv, (u64)w * 4, free_ctx, hv, 0, &pb);
        if (!pb) { free(hv); return verr(10, "Sem memória para o fluxo óptico."); }
    } else {
        CVPixelBufferCreateWithBytes(0, (u64)w, (u64)h, 0x32433066, uv, (u64)w * 8, free_ctx, uv, 0, &pb);
        if (!pb) { free(uv); return verr(10, "Sem memória para o fluxo óptico."); }
    }
    id o = cx_vision_obs_new(&VNPixelBufferObservation_c, all_rc());
    cx_vision_pbo_set(o, pb);
    add(results, o);
    return 0;
}

/* ---------------------------------------------------------------- trajetórias */
typedef struct { float x, y, r; } blob_t;
static int find_blobs(const u8 *a, const u8 *b, const u8 *c, int w, int h, const r2_t *r, blob_t *out, int max) {
    u8 *m = calloc((size_t)w * h, 1);
    int *stk = malloc(sizeof(int) * (size_t)w * h);
    int n = 0;
    if (!m || !stk) { free(m); free(stk); return 0; }
    for (int i = 0; i < w * h; i++) {                               /* objeto no quadro do meio: mudou antes e depois */
        int d1 = a[i] > b[i] ? a[i] - b[i] : b[i] - a[i], d2 = b[i] > c[i] ? b[i] - c[i] : c[i] - b[i];
        m[i] = d1 > 25 && d2 > 25;
    }
    float side = (float)(w > h ? w : h);
    for (int i = 0; i < w * h && n < max; i++) {
        if (m[i] != 1) continue;
        int sp = 0, area = 0;
        double sx = 0, sy = 0;
        stk[sp++] = i; m[i] = 2;
        while (sp) {
            int p = stk[--sp], x = p % w, y = p / w;
            area++; sx += x; sy += y;
            int nb[4] = {x > 0 ? p - 1 : -1, x < w - 1 ? p + 1 : -1, y > 0 ? p - w : -1, y < h - 1 ? p + w : -1};
            for (int k = 0; k < 4; k++) if (nb[k] >= 0 && m[nb[k]] == 1) { m[nb[k]] = 2; stk[sp++] = nb[k]; }
        }
        if (area < 3) continue;
        float rad = (float)sqrt(area / 3.14159265) / side;
        if (rad < r->rmin || rad > r->rmax || rad > 0.25f) continue;
        out[n].x = (float)((sx / area + 0.5) / w);
        out[n].y = (float)(1 - (sy / area + 0.5) / h);
        out[n].r = rad;
        n++;
    }
    free(m); free(stk);
    return n;
}
/* y = a x² + b x + c pelos mínimos quadrados; devolve o erro quadrático médio ou -1 */
static double fit_parabola(const float *x, const float *y, int n, float coef[3]) {
    double S[5] = {0}, T[3] = {0};
    for (int i = 0; i < n; i++) {
        double p = 1;
        for (int k = 0; k < 5; k++) { S[k] += p; if (k < 3) T[k] += p * y[i]; p *= x[i]; }
    }
    /* [S4 S3 S2; S3 S2 S1; S2 S1 S0] [a b c] = [T2 T1 T0] */
    double A[3][4] = {{S[4], S[3], S[2], T[2]}, {S[3], S[2], S[1], T[1]}, {S[2], S[1], S[0], T[0]}};
    for (int c = 0; c < 3; c++) {
        int p = c;
        for (int r = c + 1; r < 3; r++) if (fabs(A[r][c]) > fabs(A[p][c])) p = r;
        if (fabs(A[p][c]) < 1e-12) return -1;
        for (int k = 0; k < 4; k++) { double t = A[c][k]; A[c][k] = A[p][k]; A[p][k] = t; }
        for (int r = 0; r < 3; r++) {
            if (r == c) continue;
            double f = A[r][c] / A[c][c];
            for (int k = 0; k < 4; k++) A[r][k] -= f * A[c][k];
        }
    }
    for (int i = 0; i < 3; i++) coef[i] = (float)(A[i][3] / A[i][i]);
    double e = 0;
    for (int i = 0; i < n; i++) { double d = coef[0] * x[i] * x[i] + coef[1] * x[i] + coef[2] - y[i]; e += d * d; }
    return sqrt(e / n);
}
static void run_trajectories(id q, const u8 *y, int w, int h, id results) {
    r2_t *r = R2(q);
    int dw, dh;
    u8 *d = vc_downscale(y, w, h, 192, &dw, &dh);
    if (!d) return;
    const u8 *p1 = r->prev && r->pw == dw && r->ph == dh ? r->prev : 0;
    const u8 *p2 = p1 && r->prev2 ? r->prev2 : 0;
    blob_t bl[32];
    int nb = p2 ? find_blobs(d, p1, p2, dw, dh, r, bl, 32) : 0;
    swap_prev(r, d, dw, dh);
    free(d);
    if (!p2 && !nb) return;
    if (!r->trk) r->trk = calloc(TRK_MAX, sizeof(trk_t));
    if (!r->trk) return;
    u8 used[32] = {0};
    for (int t = 0; t < TRK_MAX; t++) {                             /* cada trajetória pega a mancha mais perto da previsão */
        trk_t *k = &r->trk[t];
        if (!k->n) continue;
        int l = (k->n - 1) % TRK_PTS;
        float px = k->x[l], py = k->y[l];
        if (k->n > 1) { int l0 = (k->n - 2) % TRK_PTS; px += k->x[l] - k->x[l0]; py += k->y[l] - k->y[l0]; }
        int best = -1;
        float bd = 0.12f;
        for (int i = 0; i < nb; i++) {
            if (used[i]) continue;
            float dx = bl[i].x - px, dy = bl[i].y - py, dd = (float)sqrt(dx * dx + dy * dy);
            if (dd < bd) { bd = dd; best = i; }
        }
        if (best < 0) {
            if (++k->miss > 2) { if (k->uuid) objc_release(k->uuid); memset(k, 0, sizeof(*k)); }
            continue;
        }
        used[best] = 1; k->miss = 0;
        int at = k->n % TRK_PTS;
        k->x[at] = bl[best].x; k->y[at] = bl[best].y; k->r[at] = bl[best].r;
        k->n++;
    }
    for (int i = 0; i < nb; i++) {                                  /* manchas sem trajetória começam uma */
        if (used[i]) continue;
        for (int t = 0; t < TRK_MAX; t++) {
            trk_t *k = &r->trk[t];
            if (k->n) continue;
            k->x[0] = bl[i].x; k->y[0] = bl[i].y; k->r[0] = bl[i].r; k->n = 1;
            k->uuid = MSG0(id, MSG0(id, cls("NSUUID"), "alloc"), "init");   /* +1, solto quando a trajetória some */
            break;
        }
    }
    int L = (int)r->traj_len;
    for (int t = 0; t < TRK_MAX; t++) {
        trk_t *k = &r->trk[t];
        if (k->n < L || k->miss) continue;
        float xs[TRK_PTS], ys[TRK_PTS], coef[3];
        double rad = 0;
        for (int i = 0; i < L; i++) {
            int at = (k->n - L + i) % TRK_PTS;
            xs[i] = k->x[at]; ys[i] = k->y[at]; rad += k->r[at];
        }
        double rms = fit_parabola(xs, ys, L, coef);
        if (rms < 0) continue;                                      /* sem variação em x: não é uma parábola */
        id det = marr(), proj = marr();
        for (int i = 0; i < L; i++) {
            add(det, cx_vn_point_new(xs[i], ys[i]));
            add(proj, cx_vn_point_new(xs[i], coef[0] * xs[i] * xs[i] + coef[1] * xs[i] + coef[2]));
        }
        float conf = (float)(1 - rms / 0.02);
        if (conf < 0) conf = 0;
        cmr_t zr = {{0, 1, 1, 0}, {0, 1, 1, 0}};
        add(results, cx_vn_trajectory_new(det, proj, coef, rad / L, k->uuid, conf, &zr));
    }
}

/* ---------------------------------------------------------------- máscara de primeiro plano */
static void run_foreground(const u8 *y, int w, int h, id results) {
    int ow = w, oh = h;
    while (ow > 256 || oh > 256) { ow = (ow + 1) / 2; oh = (oh + 1) / 2; }
    if (ow < 4 || oh < 4) return;
    float *s = malloc(sizeof(float) * (size_t)ow * oh), box[4];
    u8 *m = calloc((size_t)ow * oh, 1);
    int *stk = malloc(sizeof(int) * (size_t)ow * oh), *lab = calloc((size_t)ow * oh, sizeof(int));
    if (!s || !m || !stk || !lab) { free(s); free(m); free(stk); free(lab); return; }
    vc_saliency(y, w, h, s, ow, oh, box);
    double hist[256] = {0};                                         /* Otsu no mapa 0..1 */
    for (int i = 0; i < ow * oh; i++) { int b = (int)(s[i] * 255); hist[b < 0 ? 0 : b > 255 ? 255 : b]++; }
    double tot = (double)ow * oh, sum = 0, sb = 0, wb = 0, best = -1;
    for (int i = 0; i < 256; i++) sum += i * hist[i];
    int thr = 128;
    for (int t = 0; t < 256; t++) {
        wb += hist[t];
        if (wb == 0 || wb == tot) continue;
        sb += t * hist[t];
        double mb = sb / wb, mf = (sum - sb) / (tot - wb), v = wb * (tot - wb) * (mb - mf) * (mb - mf);
        if (v > best) { best = v; thr = t; }
    }
    typedef struct { int area, label; } comp_t;
    comp_t comps[64];
    int nc = 0, next = 0;
    for (int i = 0; i < ow * oh; i++) {
        if (lab[i] || (int)(s[i] * 255) <= thr) continue;
        int sp = 0, area = 0;
        next++;
        stk[sp++] = i; lab[i] = next;
        while (sp) {
            int p = stk[--sp], x = p % ow, yy = p / ow;
            area++;
            int nb[4] = {x > 0 ? p - 1 : -1, x < ow - 1 ? p + 1 : -1, yy > 0 ? p - ow : -1, yy < oh - 1 ? p + ow : -1};
            for (int k = 0; k < 4; k++) if (nb[k] >= 0 && !lab[nb[k]] && (int)(s[nb[k]] * 255) > thr) { lab[nb[k]] = next; stk[sp++] = nb[k]; }
        }
        if (area * 100 >= ow * oh && nc < 64) { comps[nc].area = area; comps[nc].label = next; nc++; }
    }
    for (int i = 0; i < nc; i++) for (int j = i + 1; j < nc; j++)   /* maiores primeiro, até 8 */
        if (comps[j].area > comps[i].area) { comp_t t = comps[i]; comps[i] = comps[j]; comps[j] = t; }
    if (nc > 8) nc = 8;
    for (int i = 0; i < ow * oh; i++) {
        m[i] = 0;
        for (int k = 0; k < nc; k++) if (lab[i] == comps[k].label) { m[i] = (u8)(k + 1); break; }
    }
    free(s); free(stk); free(lab);
    if (!nc) { free(m); return; }                                   /* sem primeiro plano: sem observação */
    void *pb = 0;
    CVPixelBufferCreateWithBytes(0, (u64)ow, (u64)oh, 0x4C303038 /* 'L008' */, m, (u64)ow, free_ctx, m, 0, &pb);
    if (!pb) { free(m); return; }
    add(results, cx_vn_instance_mask_new(pb, nc));
}

static void run_document(const u8 *y, int w, int h, id results) {
    id rq = MSG0(id, MSG0(id, (id)&VNDetectRectanglesRequest_c, "alloc"), "init");
    if (!rq) return;
    void (*setf)(id, SEL, float) = (void (*)(id, SEL, float))objc_msgSend;   /* float exato (o MSG do x86 promove a double) */
    setf(rq, sel_registerName("setMinimumAspectRatio:"), 0.3f);
    setf(rq, sel_registerName("setMaximumAspectRatio:"), 1.0f);
    setf(rq, sel_registerName("setMinimumSize:"), 0.2f);
    MSG(void, rq, "setMaximumObservations:", (u64)1);
    id arr = MSG(id, cls("NSArray"), "arrayWithObject:", rq);
    id err = 0;
    if (cx_vision_run_luma(y, w, h, arr, &err)) {
        id res = MSG0(id, rq, "results");
        u64 n = res ? MSG0(u64, res, "count") : 0;
        for (u64 i = 0; i < n; i++) add(results, MSG(id, res, "objectAtIndex:", i));
    }
    objc_release(rq);
}

/* chamado por run_requests (vision.c) para os pedidos que nem vision.c nem vision_more.c atendem */
id cx_vision_req2_run(id q, const u8 *y, int w, int h, id results) {
    if (!y) return 0;
    if (is(q, &VNDetectHorizonRequest_c)) { run_horizon(y, w, h, results); return 0; }
    if (is(q, &VNHomographicImageRegistrationRequest_c)) {
        const u8 *t; int tw, th;
        if (cx_vision_target(q, &t, &tw, &th) || tw != w || th != h) return 0;   /* como o translacional: sem observação */
        run_homography(y, t, w, h, results);
        return 0;
    }
    if (is(q, &VNGenerateOpticalFlowRequest_c)) {
        const u8 *t; int tw, th;
        if (cx_vision_target(q, &t, &tw, &th)) return verr(14 /* VNErrorInvalidArgument */, "Pedido sem imagem alvo.");
        if (tw != w || th != h) return verr(14, "A imagem alvo e a do handler têm de ter o mesmo tamanho.");
        return run_flow(q, t, y, w, h, results);
    }
    if (is(q, &VNTrackHomographicImageRegistrationRequest_c) || is(q, &VNTrackTranslationalImageRegistrationRequest_c) ||
        is(q, &VNTrackOpticalFlowRequest_c)) {
        r2_t *r = R2(q);
        const u8 *p = swap_prev(r, y, w, h);
        if (!p) return 0;                                           /* primeiro quadro */
        if (is(q, &VNTrackOpticalFlowRequest_c)) return run_flow(q, p, y, w, h, results);
        if (is(q, &VNTrackHomographicImageRegistrationRequest_c)) run_homography(y, p, w, h, results);
        else run_translation(y, p, w, h, results);
        return 0;
    }
    if (is(q, &VNDetectTrajectoriesRequest_c)) { run_trajectories(q, y, w, h, results); return 0; }
    if (is(q, &VNDetectDocumentSegmentationRequest_c)) { run_document(y, w, h, results); return 0; }
    if (is(q, &VNGenerateForegroundInstanceMaskRequest_c)) { run_foreground(y, w, h, results); return 0; }
    if (is(q, &VNCalculateImageAestheticsScoresRequest_c) || is(q, &VNDetectFaceCaptureQualityRequest_c) ||
        is(q, &VNDetectHumanBodyPoseRequest_c) || is(q, &VNDetectHumanHandPoseRequest_c) ||
        is(q, &VNDetectAnimalBodyPoseRequest_c) || is(q, &VNDetectHumanBodyPose3DRequest_c) ||
        is(q, &VNRecognizeAnimalsRequest_c) || is(q, &VNGeneratePersonInstanceMaskRequest_c) || is(q, &VNCoreMLRequest_c))
        return unsupported();
    return 0;
}

/* ================================================================ VNVideoProcessor */
typedef struct { cx_class_t *isa; i64 fps; double interval; } vncad_t;
typedef struct { cx_class_t *isa; id cadence; } vnopt_t;
#define CAD(o) ((vncad_t *)(o))
#define OPT(o) ((vnopt_t *)(o))
static id cad_init_fps(id s, SEL c, i64 f) { (void)c; CAD(s)->fps = f; return s; }
static id cad_init_iv(id s, SEL c, double t) { (void)c; CAD(s)->interval = t; return s; }
static i64 cad_fps(id s, SEL c) { (void)c; return CAD(s)->fps; }
static double cad_iv(id s, SEL c) { (void)c; return CAD(s)->interval; }
static id self_copy(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }
static id opt_cadence(id s, SEL c) { (void)c; return OPT(s)->cadence; }
static void opt_set_cadence(id s, SEL c, id v) { (void)c; setobj(&OPT(s)->cadence, v); }
static id opt_copy(id s, SEL c, void *z) {
    (void)c; (void)z;
    vnopt_t *o = (vnopt_t *)cx_alloc_instance(object_getClass(s));
    o->cadence = OPT(s)->cadence ? objc_retain(OPT(s)->cadence) : 0;
    return (id)o;
}
static void opt_destruct(id s, SEL c) { (void)c; if (OPT(s)->cadence) objc_release(OPT(s)->cadence); OPT(s)->cadence = 0; }

typedef struct { id rq; double step; double last; } vpent_t;
typedef struct { cx_class_t *isa; id url; vpent_t *e; int n, cap; volatile int cancelled; } vnvp_t;
#define VP(o) ((vnvp_t *)(o))
static id vp_init(id s, SEL c, id url) { (void)c; VP(s)->url = url ? objc_retain(url) : 0; return s; }
static BOOL vp_add_step(id s, id rq, double step, id *err) {
    vnvp_t *v = VP(s);
    if (!rq) { if (err) *err = verr(14, "Pedido nulo."); return NO; }
    for (int i = 0; i < v->n; i++) if (v->e[i].rq == rq) { v->e[i].step = step; if (err) *err = 0; return YES; }
    if (v->n == v->cap) {
        int nc = v->cap ? v->cap * 2 : 4;
        vpent_t *ne = realloc(v->e, sizeof(vpent_t) * (size_t)nc);
        if (!ne) { if (err) *err = verr(10, "Sem memória."); return NO; }
        v->e = ne; v->cap = nc;
    }
    v->e[v->n].rq = objc_retain(rq); v->e[v->n].step = step; v->e[v->n].last = -1e300;
    v->n++;
    if (err) *err = 0;
    return YES;
}
extern const void *VNVideoProcessingOptionFrameCadence, *VNVideoProcessingOptionTimeInterval;
static BOOL vp_add_dict(id s, SEL c, id rq, id opts, id *err) {
    (void)c;
    double step = 0;
    id fc = opts ? MSG(id, opts, "objectForKey:", (id)VNVideoProcessingOptionFrameCadence) : 0;
    id ti = opts ? MSG(id, opts, "objectForKey:", (id)VNVideoProcessingOptionTimeInterval) : 0;
    if (fc) { i64 f = MSG0(i64, fc, "longLongValue"); if (f > 0) step = 1.0 / (double)f; }
    if (ti) step = MSG0(double, ti, "doubleValue");
    return vp_add_step(s, rq, step, err);
}
static BOOL vp_add_opts(id s, SEL c, id rq, id opts, id *err) {
    (void)c;
    double step = 0;
    id cad = opts && is(opts, &VNVideoProcessorRequestProcessingOptions_c) ? OPT(opts)->cadence : 0;
    if (is(cad, &VNVideoProcessorFrameRateCadence_c) && CAD(cad)->fps > 0) step = 1.0 / (double)CAD(cad)->fps;
    else if (is(cad, &VNVideoProcessorTimeIntervalCadence_c)) step = CAD(cad)->interval;
    return vp_add_step(s, rq, step, err);
}
static BOOL vp_remove(id s, SEL c, id rq, id *err) {
    (void)c;
    vnvp_t *v = VP(s);
    for (int i = 0; i < v->n; i++) {
        if (v->e[i].rq != rq) continue;
        objc_release(v->e[i].rq);
        v->e[i] = v->e[--v->n];
        if (err) *err = 0;
        return YES;
    }
    if (err) *err = verr(14, "Esse pedido não foi adicionado.");
    return NO;
}
static void vp_cancel(id s, SEL c) { (void)c; VP(s)->cancelled = 1; }
static BOOL vp_analyze(id s, SEL c, cmr_t range, id *err) {
    (void)c;
    vnvp_t *v = VP(s);
    v->cancelled = 0;
    if (err) *err = 0;
    id asset = v->url ? MSG(id, cls("AVAsset"), "assetWithURL:", v->url) : 0;
    id tracks = asset ? MSG(id, asset, "tracksWithMediaType:", cx_str("vide")) : 0;
    if (!tracks || !MSG0(u64, tracks, "count")) { if (err) *err = verr(6 /* VNErrorIOError */, "O arquivo não tem uma faixa de vídeo legível."); return NO; }
    id rerr = 0;
    id reader = MSG(id, MSG0(id, cls("AVAssetReader"), "alloc"), "initWithAsset:error:", asset, &rerr);
    if (!reader) { if (err) *err = rerr ? rerr : verr(6, "Não deu para ler o vídeo."); return NO; }
    extern const void *kCVPixelBufferPixelFormatTypeKey;
    id fmt = MSG(id, cls("NSNumber"), "numberWithUnsignedInt:", (u32)0x34323076);   /* '420v' */
    id settings = MSG(id, cls("NSDictionary"), "dictionaryWithObject:forKey:", fmt, (id)kCVPixelBufferPixelFormatTypeKey);
    id track0 = MSG(id, tracks, "objectAtIndex:", (u64)0);
    id out = MSG(id, cls("AVAssetReaderTrackOutput"), "assetReaderTrackOutputWithTrack:outputSettings:", track0, settings);
    if (!out || !MSG(BOOL, reader, "canAddOutput:", out)) { objc_release(reader); if (err) *err = verr(2 /* VNErrorInvalidFormat */, "Formato de vídeo sem suporte."); return NO; }
    MSG(void, reader, "addOutput:", out);
    if (!MSG0(BOOL, reader, "startReading")) { objc_release(reader); if (err) *err = verr(6, "Não deu para ler o vídeo."); return NO; }
    double t0 = cmt_sec(range.start), dur = cmt_sec(range.duration);
    int open_end = !(range.duration.flags & 1) || (range.duration.flags & 4) || dur <= 0;   /* inválido ou +infinito: até o fim */
    id seq = MSG0(id, MSG0(id, (id)&VNSequenceRequestHandler_c, "alloc"), "init");
    for (int i = 0; i < v->n; i++) v->e[i].last = -1e300;
    while (!v->cancelled) {
        void *sb = MSG0(void *, out, "copyNextSampleBuffer");
        if (!sb) break;
        double t = cmt_sec(CMSampleBufferGetPresentationTimeStamp(sb));
        void *pb = CMSampleBufferGetImageBuffer(sb);
        if (pb && t >= t0 && (open_end || t < t0 + dur)) {
            id due = marr();
            for (int i = 0; i < v->n; i++) {
                if (v->e[i].step > 0 && t - v->e[i].last < v->e[i].step - 1e-6) continue;
                v->e[i].last = t;
                MSG(void, due, "addObject:", v->e[i].rq);
            }
            if (MSG0(u64, due, "count")) {
                id ferr = 0;                                        /* o erro de cada pedido já foi ao bloco dele */
                MSG(BOOL, seq, "performRequests:onCVPixelBuffer:error:", due, pb, &ferr);
            }
        }
        objc_release((id)sb);
        if (!open_end && t >= t0 + dur) break;
    }
    if (v->cancelled) MSG0(void, reader, "cancelReading");
    objc_release(seq);
    objc_release(reader);
    if (v->cancelled && err) *err = verr(1 /* VNErrorRequestCancelled */, "A análise foi cancelada.");
    return v->cancelled ? NO : YES;
}
static void vp_destruct(id s, SEL c) {
    (void)c;
    vnvp_t *v = VP(s);
    for (int i = 0; i < v->n; i++) objc_release(v->e[i].rq);
    free(v->e); v->e = 0; v->n = v->cap = 0;
    if (v->url) objc_release(v->url);
    v->url = 0;
}

/* VNImageRequestHandler e VNSequenceRequestHandler com CMSampleBuffer: o quadro é o CVImageBuffer da amostra */
static id h_init_sb(id s, SEL c, void *sb, id opts) {
    (void)c;
    return MSG(id, s, "initWithCVPixelBuffer:options:", sb ? CMSampleBufferGetImageBuffer(sb) : (void *)0, opts);
}
static id h_init_sb_o(id s, SEL c, void *sb, u32 o, id opts) {
    (void)c;
    return MSG(id, s, "initWithCVPixelBuffer:orientation:options:", sb ? CMSampleBufferGetImageBuffer(sb) : (void *)0, o, opts);
}
static BOOL sq_sb(id s, SEL c, id rq, void *sb, id *err) {
    (void)c;
    return MSG(BOOL, s, "performRequests:onCVPixelBuffer:error:", rq, sb ? CMSampleBufferGetImageBuffer(sb) : (void *)0, err);
}
static BOOL sq_sb_o(id s, SEL c, id rq, void *sb, u32 o, id *err) {
    (void)c;
    return MSG(BOOL, s, "performRequests:onCVPixelBuffer:orientation:error:", rq, sb ? CMSampleBufferGetImageBuffer(sb) : (void *)0, o, err);
}

/* ================================================================ registro */
static void K(cx_class_t *k, cx_class_t *m, const char *name, cx_class_t *super, u32 size) { if (!cx_class_named(name)) cx_define_class(k, m, name, super, size); }
#define A(k, s, f) cx_add_method(&k##_c, s, (void *)(f))
#define AC(k, s, f) cx_add_cmethod(&k##_c, s, (void *)(f))
#define REQ(n, sup, extra) K(&n##_c, &n##_m, #n, sup, extra); A(n, "init", q_init); A(n, "initWithCompletionHandler:", q_init_h); \
    A(n, ".cxx_destruct", r2_destruct)
void cx_vision_req2_init(void) {
    cx_class_t *ob = cx_class_named("NSObject"), *ib = &VNImageBasedRequest_c;
    u32 rx = (u32)sizeof(r2_t);
    REQ(VNStatefulRequest, ib, rx);
    A(VNStatefulRequest, "initWithFrameAnalysisSpacing:completionHandler:", st_init_spacing);
    A(VNStatefulRequest, "frameAnalysisSpacing", st_spacing); A(VNStatefulRequest, "minimumLatencyFrameCount", st_latency);
    cx_class_t *st = &VNStatefulRequest_c;
    K(&VNTrackHomographicImageRegistrationRequest_c, &VNTrackHomographicImageRegistrationRequest_m, "VNTrackHomographicImageRegistrationRequest", st, 0);
    K(&VNTrackTranslationalImageRegistrationRequest_c, &VNTrackTranslationalImageRegistrationRequest_m, "VNTrackTranslationalImageRegistrationRequest", st, 0);
    K(&VNTrackOpticalFlowRequest_c, &VNTrackOpticalFlowRequest_m, "VNTrackOpticalFlowRequest", st, 0);
    A(VNTrackOpticalFlowRequest, "computationAccuracy", of_acc); A(VNTrackOpticalFlowRequest, "setComputationAccuracy:", of_set_acc);
    A(VNTrackOpticalFlowRequest, "outputPixelFormat", of_fmt); A(VNTrackOpticalFlowRequest, "setOutputPixelFormat:", of_set_fmt);
    A(VNTrackOpticalFlowRequest, "keepNetworkOutput", of_keep); A(VNTrackOpticalFlowRequest, "setKeepNetworkOutput:", of_set_keep);
    K(&VNDetectTrajectoriesRequest_c, &VNDetectTrajectoriesRequest_m, "VNDetectTrajectoriesRequest", st, 0);
    A(VNDetectTrajectoriesRequest, "initWithFrameAnalysisSpacing:trajectoryLength:completionHandler:", tj_init);
    A(VNDetectTrajectoriesRequest, "trajectoryLength", tj_len);
    A(VNDetectTrajectoriesRequest, "objectMinimumNormalizedRadius", tj_rmin); A(VNDetectTrajectoriesRequest, "setObjectMinimumNormalizedRadius:", tj_set_rmin);
    A(VNDetectTrajectoriesRequest, "objectMaximumNormalizedRadius", tj_rmax); A(VNDetectTrajectoriesRequest, "setObjectMaximumNormalizedRadius:", tj_set_rmax);
    A(VNDetectTrajectoriesRequest, "minimumObjectSize", tj_smin); A(VNDetectTrajectoriesRequest, "setMinimumObjectSize:", tj_set_smin);
    A(VNDetectTrajectoriesRequest, "maximumObjectSize", tj_smax); A(VNDetectTrajectoriesRequest, "setMaximumObjectSize:", tj_set_smax);
    A(VNDetectTrajectoriesRequest, "targetFrameTime", tj_target); A(VNDetectTrajectoriesRequest, "setTargetFrameTime:", tj_set_target);
    K(&VNDetectHumanBodyPose3DRequest_c, &VNDetectHumanBodyPose3DRequest_m, "VNDetectHumanBodyPose3DRequest", st, 0);
    A(VNDetectHumanBodyPose3DRequest, "supportedJointNamesAndReturnError:", pose_joints);
    A(VNDetectHumanBodyPose3DRequest, "supportedJointsGroupNamesAndReturnError:", pose_groups);

    REQ(VNDetectHorizonRequest, ib, rx);
    K(&VNHomographicImageRegistrationRequest_c, &VNHomographicImageRegistrationRequest_m, "VNHomographicImageRegistrationRequest", &VNImageRegistrationRequest_c, 0);
    K(&VNGenerateOpticalFlowRequest_c, &VNGenerateOpticalFlowRequest_m, "VNGenerateOpticalFlowRequest", &VNTargetedImageRequest_c, rx);
    A(VNGenerateOpticalFlowRequest, "initWithTargetedCGImage:options:", of_init_cg); A(VNGenerateOpticalFlowRequest, "initWithTargetedCGImage:options:completionHandler:", of_init_cg_h);
    A(VNGenerateOpticalFlowRequest, "initWithTargetedCVPixelBuffer:options:", of_init_cg); A(VNGenerateOpticalFlowRequest, "initWithTargetedCVPixelBuffer:options:completionHandler:", of_init_cg_h);
    A(VNGenerateOpticalFlowRequest, "computationAccuracy", of_acc); A(VNGenerateOpticalFlowRequest, "setComputationAccuracy:", of_set_acc);
    A(VNGenerateOpticalFlowRequest, "outputPixelFormat", of_fmt); A(VNGenerateOpticalFlowRequest, "setOutputPixelFormat:", of_set_fmt);
    A(VNGenerateOpticalFlowRequest, "keepNetworkOutput", of_keep); A(VNGenerateOpticalFlowRequest, "setKeepNetworkOutput:", of_set_keep);
    A(VNGenerateOpticalFlowRequest, ".cxx_destruct", r2_destruct);
    REQ(VNDetectDocumentSegmentationRequest, ib, rx);
    REQ(VNGenerateForegroundInstanceMaskRequest, ib, rx);

    REQ(VNCalculateImageAestheticsScoresRequest, ib, rx);
    REQ(VNDetectFaceCaptureQualityRequest, ib, rx);
    A(VNDetectFaceCaptureQualityRequest, "inputFaceObservations", fq_faces); A(VNDetectFaceCaptureQualityRequest, "setInputFaceObservations:", fq_set_faces);
    REQ(VNDetectHumanBodyPoseRequest, ib, rx);
    REQ(VNDetectHumanHandPoseRequest, ib, rx);
    REQ(VNDetectAnimalBodyPoseRequest, ib, rx);
    A(VNDetectHumanHandPoseRequest, "maximumHandCount", hand_max); A(VNDetectHumanHandPoseRequest, "setMaximumHandCount:", hand_set_max);
    A(VNDetectHumanBodyPoseRequest, "supportedJointNamesAndReturnError:", pose_joints); A(VNDetectHumanBodyPoseRequest, "supportedJointsGroupNamesAndReturnError:", pose_groups);
    A(VNDetectHumanHandPoseRequest, "supportedJointNamesAndReturnError:", pose_joints); A(VNDetectHumanHandPoseRequest, "supportedJointsGroupNamesAndReturnError:", pose_groups);
    A(VNDetectAnimalBodyPoseRequest, "supportedJointNamesAndReturnError:", pose_joints); A(VNDetectAnimalBodyPoseRequest, "supportedJointsGroupNamesAndReturnError:", pose_groups);
    AC(VNDetectHumanBodyPoseRequest, "supportedJointNamesForRevision:error:", pose_joints_rev); AC(VNDetectHumanBodyPoseRequest, "supportedJointsGroupNamesForRevision:error:", pose_groups_rev);
    AC(VNDetectHumanHandPoseRequest, "supportedJointNamesForRevision:error:", pose_joints_rev); AC(VNDetectHumanHandPoseRequest, "supportedJointsGroupNamesForRevision:error:", pose_groups_rev);
    REQ(VNRecognizeAnimalsRequest, ib, rx);
    A(VNRecognizeAnimalsRequest, "supportedIdentifiersAndReturnError:", an_supported);
    AC(VNRecognizeAnimalsRequest, "knownAnimalIdentifiersForRevision:error:", an_known);
    REQ(VNGeneratePersonInstanceMaskRequest, ib, rx);

    K(&VNCoreMLModel_c, &VNCoreMLModel_m, "VNCoreMLModel", ob, (u32)(sizeof(vnml_t) - 8));
    AC(VNCoreMLModel, "modelForMLModel:error:", ml_for);
    A(VNCoreMLModel, "inputImageFeatureName", ml_input); A(VNCoreMLModel, "setInputImageFeatureName:", ml_set_input);
    A(VNCoreMLModel, "featureProvider", ml_provider); A(VNCoreMLModel, "setFeatureProvider:", ml_set_provider);
    A(VNCoreMLModel, ".cxx_destruct", ml_destruct);
    REQ(VNCoreMLRequest, ib, rx);
    A(VNCoreMLRequest, "initWithModel:", cm_init); A(VNCoreMLRequest, "initWithModel:completionHandler:", cm_init_h);
    A(VNCoreMLRequest, "model", cm_model); A(VNCoreMLRequest, "imageCropAndScaleOption", cm_crop);
    A(VNCoreMLRequest, "setImageCropAndScaleOption:", cm_set_crop);

    K(&VNVideoProcessorCadence_c, &VNVideoProcessorCadence_m, "VNVideoProcessorCadence", ob, (u32)(sizeof(vncad_t) - 8));
    A(VNVideoProcessorCadence, "copyWithZone:", self_copy);
    K(&VNVideoProcessorFrameRateCadence_c, &VNVideoProcessorFrameRateCadence_m, "VNVideoProcessorFrameRateCadence", &VNVideoProcessorCadence_c, 0);
    A(VNVideoProcessorFrameRateCadence, "initWithFrameRate:", cad_init_fps); A(VNVideoProcessorFrameRateCadence, "frameRate", cad_fps);
    K(&VNVideoProcessorTimeIntervalCadence_c, &VNVideoProcessorTimeIntervalCadence_m, "VNVideoProcessorTimeIntervalCadence", &VNVideoProcessorCadence_c, 0);
    A(VNVideoProcessorTimeIntervalCadence, "initWithTimeInterval:", cad_init_iv); A(VNVideoProcessorTimeIntervalCadence, "timeInterval", cad_iv);
    K(&VNVideoProcessorRequestProcessingOptions_c, &VNVideoProcessorRequestProcessingOptions_m, "VNVideoProcessorRequestProcessingOptions", ob, (u32)(sizeof(vnopt_t) - 8));
    A(VNVideoProcessorRequestProcessingOptions, "cadence", opt_cadence); A(VNVideoProcessorRequestProcessingOptions, "setCadence:", opt_set_cadence);
    A(VNVideoProcessorRequestProcessingOptions, "copyWithZone:", opt_copy); A(VNVideoProcessorRequestProcessingOptions, ".cxx_destruct", opt_destruct);
    K(&VNVideoProcessor_c, &VNVideoProcessor_m, "VNVideoProcessor", ob, (u32)(sizeof(vnvp_t) - 8));
    A(VNVideoProcessor, "initWithURL:", vp_init);
    A(VNVideoProcessor, "addRequest:processingOptions:error:", vp_add_dict);
    A(VNVideoProcessor, "addRequest:withProcessingOptions:error:", vp_add_opts);
    A(VNVideoProcessor, "removeRequest:error:", vp_remove);
    A(VNVideoProcessor, "analyzeTimeRange:error:", vp_analyze); A(VNVideoProcessor, "analyzeWithTimeRange:error:", vp_analyze);
    A(VNVideoProcessor, "cancel", vp_cancel); A(VNVideoProcessor, ".cxx_destruct", vp_destruct);

    A(VNImageRequestHandler, "initWithCMSampleBuffer:options:", h_init_sb);
    A(VNImageRequestHandler, "initWithCMSampleBuffer:orientation:options:", h_init_sb_o);
    A(VNSequenceRequestHandler, "performRequests:onCMSampleBuffer:error:", sq_sb);
    A(VNSequenceRequestHandler, "performRequests:onCMSampleBuffer:orientation:error:", sq_sb_o);
}
