/*
 * mOS libSystem — QuartzCore: funções C sem header público que o QuartzCore do macOS exporta e que têm semântica de
 * matemática pura ou de acesso simples ao layer. As assinaturas e os resultados foram conferidos chamando as funções do
 * macOS (x86_64) com entradas de teste e comparando a saída; nada do código da Apple foi usado.
 *
 *  - CAColorMatrix (matriz de cor 4x5 em float, linha a linha: R' = m[0..3]·RGBA + m[4]...): identidade, Concat
 *    (a depois de b, por valor), saturação (pesos de luma Rec.709), brilho, contraste, multiplicação por cor,
 *    plus-darker, plus-lighter e source-over de uma cor.
 *  - CAFrameRateRangeIsValid: tudo zero vale; senão 0 < mínimo <= máximo e preferido 0 ou dentro do intervalo.
 *  - CATransform3DTranslateRight (t × translação), CATransform3DConcatAffineTransform(af, t) = af × t, e as variantes
 *    com "_" no fim: as de construção e consulta recebem ponteiro e devolvem por valor; Translate_/TranslateRight_/
 *    Scale_/Rotate_ mudam a matriz no lugar.
 *  - CA_CGPoint/CGRect Apply/UnapplyInverse Transform (e "_": ponto ou retângulo no lugar, matriz por ponteiro):
 *    aplicar projeta (x, y, 0, 1)·M e divide por w; "desaplicar a inversa" acha o ponto do plano z = 0 cuja imagem
 *    por M⁻¹ é o ponto dado. O retângulo vira a caixa dos quatro cantos.
 *  - CAInternAtom / CAAtomGetString: tabela de átomos do processo (os números não são os do macOS, que usa uma
 *    tabela interna fixa; só a ida e volta nome ↔ átomo é garantida).
 *  - CALayerGetSuperlayer / CALayerGetDelegate / CALayerGetRenderId e CAInvalidRenderId (0).
 */
#include "objc.h"

typedef struct { double m[16]; } T3;
typedef struct { double a, b, c, d, tx, ty; } AT;
typedef struct { double x, y; } P2;
typedef struct { double x, y, w, h; } R2;
typedef struct { float m[20]; } CAColorMatrix;
typedef struct { float minimum, maximum, preferred; } FRR;

T3 CATransform3DConcat(T3 a, T3 b);
T3 CATransform3DInvert(T3 t);
T3 CATransform3DMakeRotation(double a, double x, double y, double z);
T3 CATransform3DMakeScale(double x, double y, double z);
T3 CATransform3DMakeTranslation(double x, double y, double z);
T3 CATransform3DTranslate(T3 t, double x, double y, double z);
T3 CATransform3DScale(T3 t, double x, double y, double z);
T3 CATransform3DRotate(T3 t, double a, double x, double y, double z);
u8 CATransform3DIsIdentity(T3 t);
u8 CATransform3DEqualToTransform(T3 a, T3 b);
u8 CATransform3DIsAffine(T3 t);
T3 CATransform3DMakeAffineTransform(AT a);
AT CATransform3DGetAffineTransform(T3 t);
void *realloc(void *p, size_t n);

/* ================================================================ CAColorMatrix */
const CAColorMatrix CAColorMatrixIdentity = {{1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0}};

/* r = a ∘ b: aplica b e depois a (a parte de deslocamento de b passa pela matriz de a) */
CAColorMatrix CAColorMatrixConcat(CAColorMatrix a, CAColorMatrix b) {
    CAColorMatrix r;
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            float s = 0;
            for (int k = 0; k < 4; k++) s += a.m[i * 5 + k] * b.m[k * 5 + j];
            r.m[i * 5 + j] = s;
        }
        float o = a.m[i * 5 + 4];
        for (int k = 0; k < 4; k++) o += a.m[i * 5 + k] * b.m[k * 5 + 4];
        r.m[i * 5 + 4] = o;
    }
    return r;
}
CAColorMatrix CAColorMatrixMakeSaturation(float s) {
    const float lr = 0.2126f, lg = 0.7152f, lb = 0.0722f, t = 1.0f - s;
    CAColorMatrix r = {{lr * t + s, lg * t, lb * t, 0, 0,
                        lr * t, lg * t + s, lb * t, 0, 0,
                        lr * t, lg * t, lb * t + s, 0, 0,
                        0, 0, 0, 1, 0}};
    return r;
}
CAColorMatrix CAColorMatrixMakeBrightness(float b) {
    CAColorMatrix r = CAColorMatrixIdentity;
    r.m[4] = r.m[9] = r.m[14] = b;
    return r;
}
CAColorMatrix CAColorMatrixMakeContrast(float c) {
    CAColorMatrix r = CAColorMatrixIdentity;
    r.m[0] = r.m[6] = r.m[12] = c;
    r.m[4] = r.m[9] = r.m[14] = (1.0f - c) * 0.5f;
    return r;
}
CAColorMatrix CAColorMatrixMakeMultiplyColor(float red, float green, float blue, float alpha) {
    CAColorMatrix r = {{0}};
    r.m[0] = red; r.m[6] = green; r.m[12] = blue; r.m[18] = alpha;
    return r;
}
/* plus-darker com a cor (pré-multiplicada pelo alfa): C' = C - a·(1 - c), A' = A + a */
CAColorMatrix CAColorMatrixMakePlusD(float red, float green, float blue, float alpha) {
    CAColorMatrix r = CAColorMatrixIdentity;
    r.m[4] = red * alpha - alpha; r.m[9] = green * alpha - alpha; r.m[14] = blue * alpha - alpha; r.m[19] = alpha;
    return r;
}
/* plus-lighter: C' = C + c·a, A' = A + a */
CAColorMatrix CAColorMatrixMakePlusL(float red, float green, float blue, float alpha) {
    CAColorMatrix r = CAColorMatrixIdentity;
    r.m[4] = red * alpha; r.m[9] = green * alpha; r.m[14] = blue * alpha; r.m[19] = alpha;
    return r;
}
/* a cor desenhada por cima (source-over): X' = X·(1 - a) + c·a */
CAColorMatrix CAColorMatrixMakeColorSourceOver(float red, float green, float blue, float alpha) {
    CAColorMatrix r = {{0}};
    float k = 1.0f - alpha;
    r.m[0] = r.m[6] = r.m[12] = r.m[18] = k;
    r.m[4] = red * alpha; r.m[9] = green * alpha; r.m[14] = blue * alpha; r.m[19] = alpha;
    return r;
}

/* ================================================================ CAFrameRateRange */
const FRR CAFrameRateRangeDefaultDoNotUse = {0, 0, 0};
u8 CAFrameRateRangeIsValid(FRR r) {
    if (r.minimum == 0 && r.maximum == 0 && r.preferred == 0) return 1;
    if (!(r.minimum > 0) || !(r.minimum <= r.maximum)) return 0;
    if (r.preferred == 0) return 1;
    return r.preferred >= r.minimum && r.preferred <= r.maximum;
}

/* ================================================================ CATransform3D */
T3 CATransform3DTranslateRight(T3 t, double x, double y, double z) { return CATransform3DConcat(t, CATransform3DMakeTranslation(x, y, z)); }
T3 CATransform3DConcatAffineTransform(AT a, T3 t) { return CATransform3DConcat(CATransform3DMakeAffineTransform(a), t); }
T3 CATransform3DConcat_(const T3 *a, const T3 *b) { return CATransform3DConcat(*a, *b); }
T3 CATransform3DConcatAffineTransform_(const AT *a, const T3 *t) { return CATransform3DConcatAffineTransform(*a, *t); }
u8 CATransform3DEqualToTransform_(const T3 *a, const T3 *b) { return CATransform3DEqualToTransform(*a, *b); }
AT CATransform3DGetAffineTransform_(const T3 *t) { return CATransform3DGetAffineTransform(*t); }
T3 CATransform3DInvert_(const T3 *t) { return CATransform3DInvert(*t); }
u8 CATransform3DIsAffine_(const T3 *t) { return CATransform3DIsAffine(*t); }
u8 CATransform3DIsIdentity_(const T3 *t) { return CATransform3DIsIdentity(*t); }
T3 CATransform3DMakeAffineTransform_(const AT *a) { return CATransform3DMakeAffineTransform(*a); }
T3 CATransform3DMakeRotation_(double a, double x, double y, double z) { return CATransform3DMakeRotation(a, x, y, z); }
T3 CATransform3DMakeScale_(double x, double y, double z) { return CATransform3DMakeScale(x, y, z); }
T3 CATransform3DMakeTranslation_(double x, double y, double z) { return CATransform3DMakeTranslation(x, y, z); }
void CATransform3DTranslate_(T3 *t, double x, double y, double z) { *t = CATransform3DTranslate(*t, x, y, z); }
void CATransform3DTranslateRight_(T3 *t, double x, double y, double z) { *t = CATransform3DTranslateRight(*t, x, y, z); }
void CATransform3DScale_(T3 *t, double x, double y, double z) { *t = CATransform3DScale(*t, x, y, z); }
void CATransform3DRotate_(T3 *t, double a, double x, double y, double z) { *t = CATransform3DRotate(*t, a, x, y, z); }

/* (x, y, 0, 1)·M, dividido por w */
static P2 apply_pt(P2 p, const T3 *t) {
    const double *m = t->m;
    double x = p.x * m[0] + p.y * m[4] + m[12], y = p.x * m[1] + p.y * m[5] + m[13], w = p.x * m[3] + p.y * m[7] + m[15];
    P2 r = {x, y};
    if (w != 1 && w != 0) { r.x = x / w; r.y = y / w; }
    return r;
}
/* o q do plano z = 0 com apply_pt(q, N) = p: sistema linear 2x2 nas coordenadas de q */
static P2 unapply_pt(P2 p, const T3 *n) {
    const double *m = n->m;
    double a11 = m[0] - p.x * m[3], a12 = m[4] - p.x * m[7], b1 = p.x * m[15] - m[12];
    double a21 = m[1] - p.y * m[3], a22 = m[5] - p.y * m[7], b2 = p.y * m[15] - m[13];
    double d = a11 * a22 - a12 * a21;
    P2 r = p;
    if (d != 0) { r.x = (b1 * a22 - a12 * b2) / d; r.y = (a11 * b2 - a21 * b1) / d; }
    return r;
}
static R2 rect_map(R2 r, const T3 *t, P2 (*f)(P2, const T3 *)) {
    P2 c[4] = {{r.x, r.y}, {r.x + r.w, r.y}, {r.x, r.y + r.h}, {r.x + r.w, r.y + r.h}};
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    for (int i = 0; i < 4; i++) {
        P2 q = f(c[i], t);
        if (!i || q.x < x0) x0 = q.x;
        if (!i || q.y < y0) y0 = q.y;
        if (!i || q.x > x1) x1 = q.x;
        if (!i || q.y > y1) y1 = q.y;
    }
    R2 o = {x0, y0, x1 - x0, y1 - y0};
    return o;
}
P2 CA_CGPointApplyTransform(P2 p, T3 t) { return apply_pt(p, &t); }
R2 CA_CGRectApplyTransform(R2 r, T3 t) { return rect_map(r, &t, apply_pt); }
P2 CA_CGPointUnapplyInverseTransform(P2 p, T3 t) { T3 inv = CATransform3DInvert(t); return unapply_pt(p, &inv); }
R2 CA_CGRectUnapplyInverseTransform(R2 r, T3 t) { T3 inv = CATransform3DInvert(t); return rect_map(r, &inv, unapply_pt); }
void CA_CGPointApplyTransform_(P2 *p, const T3 *t) { *p = apply_pt(*p, t); }
void CA_CGRectApplyTransform_(R2 *r, const T3 *t) { *r = rect_map(*r, t, apply_pt); }
void CA_CGPointUnapplyInverseTransform_(P2 *p, const T3 *t) { T3 inv = CATransform3DInvert(*t); *p = unapply_pt(*p, &inv); }
void CA_CGRectUnapplyInverseTransform_(R2 *r, const T3 *t) { T3 inv = CATransform3DInvert(*t); *r = rect_map(*r, &inv, unapply_pt); }

/* ================================================================ átomos */
/* o átomo 0 é "nenhum"; os nomes ficam retidos pela vida do processo, como as strings de átomo do macOS */
static id *g_atoms;
static u32 g_natoms, g_catoms;
static volatile int g_atom_lock;
static void atom_lock(void) { while (__atomic_exchange_n(&g_atom_lock, 1, __ATOMIC_ACQUIRE)) { } }
static void atom_unlock(void) { __atomic_store_n(&g_atom_lock, 0, __ATOMIC_RELEASE); }
u32 CAInternAtom(id name, u8 create) {
    if (!name) return 0;
    atom_lock();
    for (u32 i = 1; i < g_natoms; i++) {
        if (g_atoms[i] == name || MSG(BOOL, g_atoms[i], "isEqualToString:", name)) { atom_unlock(); return i; }
    }
    u32 r = 0;
    if (create) {
        if (!g_natoms) g_natoms = 1;
        if (g_natoms == g_catoms) {
            u32 nc = g_catoms ? g_catoms * 2 : 256;
            id *n = realloc(g_atoms, nc * sizeof *n);
            if (n) { g_atoms = n; g_catoms = nc; }
        }
        if (g_natoms < g_catoms) {
            id c = MSG0(id, name, "copy");
            g_atoms[g_natoms] = c;
            r = g_natoms++;
        }
    }
    atom_unlock();
    return r;
}
id CAAtomGetString(u32 atom) {
    atom_lock();
    id s = atom && atom < g_natoms ? g_atoms[atom] : 0;
    atom_unlock();
    return s;
}

/* ================================================================ CALayer */
id CALayerGetSuperlayer(id layer) { return layer ? MSG0(id, layer, "superlayer") : 0; }
id CALayerGetDelegate(id layer) { return layer ? MSG0(id, layer, "delegate") : 0; }
/* identificador de render do layer: único enquanto o layer existe; 0 é CAInvalidRenderId */
const u64 CAInvalidRenderId = 0;
u64 CALayerGetRenderId(id layer) { return (u64)(uintptr_t)layer; }
