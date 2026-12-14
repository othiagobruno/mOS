/*
 * mOS — vImage (onda 13): YpCbCr 4:2:2 e 4:4:4 empacotados <-> ARGB (Conversion.h).
 *   Formatos: 422CbYpCrYp8 ('2vuy'), 422YpCbYpCr8 ('yuvs'), 422CbYpCrYp8 + alfa planar (AA8), 422CbYpCrYp16 ('v216'),
 *   422CrYpCbYpCbYpCbYpCrYpCrYp10 ('v210', 6 pixels em 16 bytes), 444AYpCbCr8 ('r408'), 444AYpCbCr16 ('y416'),
 *   444CbYpCrA8 ('v408'), 444CrYpCb8 ('v308') e 444CrYpCb10 ('v410').
 * Usa as mesmas estruturas opacas que vImageConvert_YpCbCrToARGB_GenerateConversion (accelerate_vimage.c) e
 * vImageConvert_ARGBToYpCbCr_GenerateConversion (accelerate_corpus.c) preenchem: a conta é feita na escala de 0 a
 * 255 e depois levada ao tipo do destino (8 bits, 16U ou 16Q12). No 4:2:2 o croma de cada par é a média do par.
 * Teste de host contra o Accelerate do macOS: onda13 g08 (vycc_host). Código original do mOS (MIT).
 */
#include "vimage_onda13_comum.h"

typedef struct { uint32_t magic; float yb, cb, ys, cs, cr_r, cr_g, cb_g, cb_b; float ymin, ymax, cmin, cmax; } ycc_info_t;
typedef struct { uint32_t magic; float m[8]; float yb, cb, ys, cs, ymin, ymax, cmin, cmax; } a2y_info_t;
#define YCC_MAGIC 0x59434331u
#define A2Y_MAGIC 0x41325943u

enum { F_2VUY, F_YUVS, F_V216, F_V210, F_R408, F_Y416, F_V408, F_V308, F_V410 };
/* pixels por grupo e bytes por grupo */
static const int gpx[] = {2, 2, 2, 6, 1, 1, 1, 1, 1};
static const int gby[] = {4, 4, 8, 16, 4, 8, 4, 3, 4};

static inline uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static inline void pe32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static inline uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static inline void pe16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

/* lê um grupo: Y[gpx], Cb[gpx], Cr[gpx] (o croma repetido nos pixels que o dividem), A[gpx] (-1 sem alfa) */
static void le_grupo(int f, const uint8_t *p, float *Y, float *U, float *V, float *A) {
    switch (f) {
    case F_2VUY: U[0] = U[1] = p[0]; Y[0] = p[1]; V[0] = V[1] = p[2]; Y[1] = p[3]; A[0] = A[1] = -1; break;
    case F_YUVS: Y[0] = p[0]; U[0] = U[1] = p[1]; Y[1] = p[2]; V[0] = V[1] = p[3]; A[0] = A[1] = -1; break;
    case F_V216: U[0] = U[1] = le16(p); Y[0] = le16(p + 2); V[0] = V[1] = le16(p + 4); Y[1] = le16(p + 6); A[0] = A[1] = -1; break;
    case F_V210: {
        uint32_t w[4];
        float s[12];
        for (int i = 0; i < 4; i++) { w[i] = le32(p + 4 * i); for (int k = 0; k < 3; k++) s[i * 3 + k] = (float)(w[i] >> (10 * k) & 0x3ff); }
        /* Cb0 Y0 Cr0 Y1 Cb1 Y2 Cr1 Y3 Cb2 Y4 Cr2 Y5 */
        for (int i = 0; i < 6; i++) { Y[i] = s[1 + 2 * i]; U[i] = s[(i / 2) * 4]; V[i] = s[(i / 2) * 4 + 2]; A[i] = -1; }
    } break;
    case F_R408: A[0] = p[0]; Y[0] = p[1]; U[0] = p[2]; V[0] = p[3]; break;
    case F_Y416: A[0] = le16(p); Y[0] = le16(p + 2); U[0] = le16(p + 4); V[0] = le16(p + 6); break;
    case F_V408: U[0] = p[0]; Y[0] = p[1]; V[0] = p[2]; A[0] = p[3]; break;
    case F_V308: V[0] = p[0]; Y[0] = p[1]; U[0] = p[2]; A[0] = -1; break;
    default: { uint32_t w = le32(p); U[0] = (float)(w >> 2 & 0x3ff); Y[0] = (float)(w >> 12 & 0x3ff); V[0] = (float)(w >> 22 & 0x3ff); A[0] = -1; } break;
    }
}
/* grava um grupo de amostras já quantizadas (croma do grupo: U[k], V[k] por par) */
static void poe_grupo(int f, uint8_t *p, const uint32_t *Y, const uint32_t *U, const uint32_t *V, const uint32_t *A) {
    switch (f) {
    case F_2VUY: p[0] = (uint8_t)U[0]; p[1] = (uint8_t)Y[0]; p[2] = (uint8_t)V[0]; p[3] = (uint8_t)Y[1]; break;
    case F_YUVS: p[0] = (uint8_t)Y[0]; p[1] = (uint8_t)U[0]; p[2] = (uint8_t)Y[1]; p[3] = (uint8_t)V[0]; break;
    case F_V216: pe16(p, U[0]); pe16(p + 2, Y[0]); pe16(p + 4, V[0]); pe16(p + 6, Y[1]); break;
    case F_V210: {
        uint32_t s[12] = {U[0], Y[0], V[0], Y[1], U[1], Y[2], V[1], Y[3], U[2], Y[4], V[2], Y[5]};
        for (int i = 0; i < 4; i++) pe32(p + 4 * i, (s[i * 3] & 0x3ff) | (s[i * 3 + 1] & 0x3ff) << 10 | (s[i * 3 + 2] & 0x3ff) << 20);
    } break;
    case F_R408: p[0] = (uint8_t)A[0]; p[1] = (uint8_t)Y[0]; p[2] = (uint8_t)U[0]; p[3] = (uint8_t)V[0]; break;
    case F_Y416: pe16(p, A[0]); pe16(p + 2, Y[0]); pe16(p + 4, U[0]); pe16(p + 6, V[0]); break;
    case F_V408: p[0] = (uint8_t)U[0]; p[1] = (uint8_t)Y[0]; p[2] = (uint8_t)V[0]; p[3] = (uint8_t)A[0]; break;
    case F_V308: p[0] = (uint8_t)V[0]; p[1] = (uint8_t)Y[0]; p[2] = (uint8_t)U[0]; break;
    default: pe32(p, (U[0] & 0x3ff) << 2 | (Y[0] & 0x3ff) << 12 | (V[0] & 0x3ff) << 22); break;
    }
}
static const float amax_f[] = {0, 0, 0, 0, 255, 65535, 255, 0, 0};

/* ---------------------------------------------------------------- YpCbCr -> ARGB */
/* destino: 0 = ARGB8888, 1 = ARGB16U, 2 = ARGB16Q12. alfa_c: alfa constante na escala do destino;
   srcA: alfa planar de 8 bits (AA8) */
static long ycc_argb(int f, const vb_t *s, const vb_t *srcA, const vb_t *d, const void *info, const uint8_t *pm, long alfa_c, int dt) {
    const ycc_info_t *i = info;
    if (!vb_ok(s) || !vb_ok(d) || !i) return V_NULL;
    if (i->magic != YCC_MAGIC) return V_PARAM;
    if (srcA) { long e = chk_sd(srcA, d); if (e) return e; }
    uint8_t m[4] = {0, 1, 2, 3};
    if (pm) for (int k = 0; k < 4; k++) { if (pm[k] > 3) return V_PARAM; m[k] = pm[k]; }
    int g = gpx[f];
    if (g == 2 && (d->width & 1)) return V_TAMANHO;
    unsigned long grupos = (d->width + (unsigned long)g - 1) / (unsigned long)g;
    if (s->height < d->height || s->width < d->width) return V_ROI;
    int osz = dt == 0 ? 1 : 2;
    for (unsigned long y = 0; y < d->height; y++) {
        const uint8_t *in = LINHA(s, y);
        for (unsigned long gi = 0; gi < grupos; gi++) {
            float Y[6], U[6], V[6], A[6];
            le_grupo(f, in + gi * (unsigned long)gby[f], Y, U, V, A);
            for (int k = 0; k < g; k++) {
                unsigned long x = gi * (unsigned long)g + (unsigned long)k;
                if (x >= d->width) break;
                /* como o macOS medido: a entrada não é presa a [YpMin, YpMax] nem a [CbCrMin, CbCrMax]; só a saída satura */
                float L = (Y[k] - i->yb) * i->ys, Cb = (U[k] - i->cb) * i->cs, Cr = (V[k] - i->cb) * i->cs;
                float rgb[3] = {L + i->cr_r * Cr, L + i->cr_g * Cr + i->cb_g * Cb, L + i->cb_b * Cb};
                long o[4];
                for (int c = 0; c < 3; c++) {
                    float x255 = rgb[c];
                    if (dt == 0) o[c + 1] = sat8i((long)floor((double)x255 + 0.5));
                    else if (dt == 1) o[c + 1] = sat16u((long)floor((double)x255 * 257.0 + 0.5));
                    else o[c + 1] = sat16s((long)floor((double)x255 * (4096.0 / 255.0) + 0.5));
                }
                if (srcA) o[0] = *PX8(srcA, x, y);
                else if (A[k] >= 0) {
                    double a = A[k] / amax_f[f];
                    o[0] = dt == 0 ? (long)floor(a * 255 + 0.5) : dt == 1 ? (long)floor(a * 65535 + 0.5) : (long)floor(a * 4096 + 0.5);
                } else o[0] = alfa_c;
                uint8_t *op = LINHA(d, y) + x * 4u * (unsigned)osz;
                for (int c = 0; c < 4; c++) {
                    long w = o[m[c]];
                    if (osz == 1) op[c] = (uint8_t)w;
                    else { uint16_t h = (uint16_t)w; memcpy(op + 2 * c, &h, 2); }
                }
            }
        }
    }
    return V_OK;
}
#define YA8(NOME, FMT)                                                                                                 \
    long NOME(const vb_t *s, const vb_t *d, const void *info, const uint8_t pm[4], const uint8_t alpha, unsigned flags) { \
        (void)flags; return ycc_argb(FMT, s, 0, d, info, pm, alpha, 0);                                                \
    }
YA8(vImageConvert_422CbYpCrYp8ToARGB8888, F_2VUY)
YA8(vImageConvert_422YpCbYpCr8ToARGB8888, F_YUVS)
YA8(vImageConvert_422CbYpCrYp16ToARGB8888, F_V216)
YA8(vImageConvert_422CrYpCbYpCbYpCbYpCrYpCrYp10ToARGB8888, F_V210)
YA8(vImageConvert_444CrYpCb8ToARGB8888, F_V308)
YA8(vImageConvert_444CrYpCb10ToARGB8888, F_V410)
long vImageConvert_422CbYpCrYp16ToARGB16U(const vb_t *s, const vb_t *d, const void *info, const uint8_t pm[4], const uint16_t alpha, unsigned flags) {
    (void)flags; return ycc_argb(F_V216, s, 0, d, info, pm, alpha, 1);
}
long vImageConvert_422CrYpCbYpCbYpCbYpCrYpCrYp10ToARGB16Q12(const vb_t *s, const vb_t *d, const void *info, const uint8_t pm[4], const int16_t alpha, unsigned flags) {
    (void)flags; return ycc_argb(F_V210, s, 0, d, info, pm, alpha, 2);
}
long vImageConvert_444CrYpCb10ToARGB16Q12(const vb_t *s, const vb_t *d, const void *info, const uint8_t pm[4], const int16_t alpha, unsigned flags) {
    (void)flags; return ycc_argb(F_V410, s, 0, d, info, pm, alpha, 2);
}
long vImageConvert_422CbYpCrYp8_AA8ToARGB8888(const vb_t *s, const vb_t *a, const vb_t *d, const void *info, const uint8_t pm[4], unsigned flags) {
    (void)flags;
    if (!vb_ok(a)) return V_NULL;
    return ycc_argb(F_2VUY, s, a, d, info, pm, 0, 0);
}
long vImageConvert_444AYpCbCr8ToARGB8888(const vb_t *s, const vb_t *d, const void *info, const uint8_t pm[4], unsigned flags) { (void)flags; return ycc_argb(F_R408, s, 0, d, info, pm, 0, 0); }
long vImageConvert_444CbYpCrA8ToARGB8888(const vb_t *s, const vb_t *d, const void *info, const uint8_t pm[4], unsigned flags) { (void)flags; return ycc_argb(F_V408, s, 0, d, info, pm, 0, 0); }
long vImageConvert_444AYpCbCr16ToARGB8888(const vb_t *s, const vb_t *d, const void *info, const uint8_t pm[4], unsigned flags) { (void)flags; return ycc_argb(F_Y416, s, 0, d, info, pm, 0, 0); }
long vImageConvert_444AYpCbCr16ToARGB16U(const vb_t *s, const vb_t *d, const void *info, const uint8_t pm[4], unsigned flags) { (void)flags; return ycc_argb(F_Y416, s, 0, d, info, pm, 0, 1); }

/* ---------------------------------------------------------------- ARGB -> YpCbCr */
/* origem: 0 = ARGB8888, 1 = ARGB16U, 2 = ARGB16Q12; dA: alfa planar de 8 bits (AA8) */
static long argb_ycc(int f, const vb_t *s, const vb_t *d, const vb_t *dA, const void *info, const uint8_t *pm, int st) {
    const a2y_info_t *i = info;
    if (!vb_ok(s) || !vb_ok(d) || !i) return V_NULL;
    if (i->magic != A2Y_MAGIC) return V_PARAM;
    uint8_t m[4] = {0, 1, 2, 3};
    if (pm) for (int k = 0; k < 4; k++) { if (pm[k] > 3) return V_PARAM; m[k] = pm[k]; }
    int g = gpx[f];
    if (g == 2 && (s->width & 1)) return V_TAMANHO;
    if (d->height < s->height || d->width < s->width) return V_ROI;
    if (dA) { if (!vb_ok(dA)) return V_NULL; if (dA->height < s->height || dA->width < s->width) return V_ROI; }
    unsigned long grupos = (s->width + (unsigned long)g - 1) / (unsigned long)g;
    int isz = st == 0 ? 1 : 2;
    float esc = st == 0 ? 1.0f : st == 1 ? 1.0f / 257.0f : 255.0f / 4096.0f;
    double amax = amax_f[f];
    for (unsigned long y = 0; y < s->height; y++) {
        uint8_t *out = LINHA(d, y);
        for (unsigned long gi = 0; gi < grupos; gi++) {
            float Yf[6], Uf[6], Vf[6], Af[6];
            int n = 0;
            for (int k = 0; k < g; k++) {
                unsigned long x = gi * (unsigned long)g + (unsigned long)k;
                if (x >= s->width) { Yf[k] = Yf[k - 1]; Uf[k] = Uf[k - 1]; Vf[k] = Vf[k - 1]; Af[k] = Af[k - 1]; continue; }
                const uint8_t *p = LINHA(s, y) + x * 4u * (unsigned)isz;
                float c[4];
                for (int q = 0; q < 4; q++) {
                    if (isz == 1) c[q] = p[m[q]];
                    else { uint16_t h; memcpy(&h, p + 2 * m[q], 2); c[q] = st == 1 ? (float)h : (float)(int16_t)h; }
                    c[q] *= esc;
                }
                float R = c[1], G = c[2], B = c[3];
                Yf[k] = i->yb + i->ys * (i->m[0] * R + i->m[1] * G + i->m[2] * B);
                Uf[k] = i->cb + i->cs * (i->m[3] * R + i->m[4] * G + i->m[5] * B);
                Vf[k] = i->cb + i->cs * (i->m[5] * R + i->m[6] * G + i->m[7] * B);
                Af[k] = clampf_(c[0] / 255.0f, 0, 1);
                if (dA) *PX8(dA, x, y) = isz == 1 ? p[m[0]] : sat8i((long)floor(c[0] + 0.5));
                n++;
            }
            uint32_t Yq[6], Uq[6], Vq[6], Aq[6];
            for (int k = 0; k < g; k++) {
                Yq[k] = (uint32_t)(long)floor(clampf_(Yf[k], i->ymin, i->ymax) + 0.5f);
                Aq[k] = (uint32_t)(long)floor(Af[k] * amax + 0.5);
            }
            if (g == 1) { Uq[0] = (uint32_t)(long)floor(clampf_(Uf[0], i->cmin, i->cmax) + 0.5f); Vq[0] = (uint32_t)(long)floor(clampf_(Vf[0], i->cmin, i->cmax) + 0.5f); }
            else for (int k = 0; k < g / 2; k++) {
                Uq[k] = (uint32_t)(long)floor(clampf_((Uf[2 * k] + Uf[2 * k + 1]) * 0.5f, i->cmin, i->cmax) + 0.5f);
                Vq[k] = (uint32_t)(long)floor(clampf_((Vf[2 * k] + Vf[2 * k + 1]) * 0.5f, i->cmin, i->cmax) + 0.5f);
            }
            (void)n;
            poe_grupo(f, out + gi * (unsigned long)gby[f], Yq, Uq, Vq, Aq);
        }
    }
    return V_OK;
}
#define AY(NOME, FMT, ST)                                                                                              \
    long NOME(const vb_t *s, const vb_t *d, const void *info, const uint8_t pm[4], unsigned flags) {                   \
        (void)flags; return argb_ycc(FMT, s, d, 0, info, pm, ST);                                                      \
    }
AY(vImageConvert_ARGB8888To422CbYpCrYp16, F_V216, 0)
AY(vImageConvert_ARGB8888To422CrYpCbYpCbYpCbYpCrYpCrYp10, F_V210, 0)
AY(vImageConvert_ARGB8888To422YpCbYpCr8, F_YUVS, 0)
AY(vImageConvert_ARGB8888To444AYpCbCr16, F_Y416, 0)
AY(vImageConvert_ARGB8888To444AYpCbCr8, F_R408, 0)
AY(vImageConvert_ARGB8888To444CbYpCrA8, F_V408, 0)
AY(vImageConvert_ARGB8888To444CrYpCb10, F_V410, 0)
AY(vImageConvert_ARGB8888To444CrYpCb8, F_V308, 0)
AY(vImageConvert_ARGB16UTo422CbYpCrYp16, F_V216, 1)
AY(vImageConvert_ARGB16UTo444AYpCbCr16, F_Y416, 1)
AY(vImageConvert_ARGB16Q12To422CrYpCbYpCbYpCbYpCrYpCrYp10, F_V210, 2)
AY(vImageConvert_ARGB16Q12To444CrYpCb10, F_V410, 2)
long vImageConvert_ARGB8888To422CbYpCrYp8_AA8(const vb_t *s, const vb_t *d, const vb_t *dA, const void *info, const uint8_t pm[4], unsigned flags) {
    (void)flags;
    if (!dA) return V_NULL;
    return argb_ycc(F_2VUY, s, d, dA, info, pm, 0);
}
