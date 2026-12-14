/*
 * vImage (Convolution.h): convoluções gerais com e sem bias em 8 bits, 16F e
 * float, multikernel, kernel float em ARGB8888, separáveis, tenda e a
 * deconvolução de Richardson-Lucy, nos formatos que o libSystem ainda não tinha.
 *
 * Fórmulas e erros como nos comentários do Convolution.h do SDK:
 *  - a soma é kernel[i][j] * pixel[y + i + oy - kh/2][x + j + ox - kw/2]
 *    (correlação, o kernel não é girado);
 *  - inteiro: (soma + divisor/2)/divisor sem bias, (soma + bias)/divisor com
 *    bias, saturado em 0..255; divisor 0 vale 1;
 *  - float para 8/16 bits: soma + bias + 0,5 truncado e saturado;
 *  - um e só um modo de borda entre kvImageCopyInPlace, BackgroundColorFill,
 *    EdgeExtend e TruncateKernel (senão kvImageInvalidEdgeStyle);
 *  - kernel com altura e largura ímpares (senão kvImageInvalidKernelSize);
 *  - destino + deslocamento dentro da fonte (kvImageInvalidOffset_X/_Y).
 * TruncateKernel ignora os pixels de fora e reescala a soma por
 * soma(kernel)/soma(kernel dentro), como o "bias e divisor ajustados" do SDK.
 * Richardson-Lucy segue a fórmula do SDK e bate com o macOS quando destino e
 * fonte têm o mesmo tamanho; com destino menor ou deslocamento, o macOS dá
 * outro resultado (e o 8 bits recusa alguns deslocamentos com
 * kvImageBufferSizeMismatch) sem regra que as sondas tenham isolado.
 */
#include <stdint.h>
#include <stddef.h>
#include "vimage_onda13_comum.h"

enum { C8, C16U, C16F, CF };
typedef struct { int nc, t, bpp; } cfmt_t;
static const cfmt_t CF_P8 = {1, C8, 1}, CF_A8 = {4, C8, 4}, CF_P16U = {1, C16U, 2}, CF_P16F = {1, C16F, 2},
                    CF_A16F = {4, C16F, 8}, CF_PF = {1, CF, 4}, CF_AF = {4, CF, 16};

static inline float cld(const cfmt_t *f, const uint8_t *p, int c) {
    switch (f->t) {
    case C8: return (float)p[c];
    case C16U: return (float)((const uint16_t *)p)[c];
    case C16F: return h2f(((const uint16_t *)p)[c]);
    default: return ((const float *)p)[c];
    }
}
/* conversão do resultado float: 8/16 bits com +0,5 truncado (pseudo-código do SDK) */
static inline void cst(const cfmt_t *f, uint8_t *p, int c, float v) {
    switch (f->t) {
    case C8: { float r = v + 0.5f; p[c] = (uint8_t)(r < 0 ? 0 : r > 255 ? 255 : r); break; }
    case C16U: { float r = v + 0.5f; ((uint16_t *)p)[c] = (uint16_t)(r < 0 ? 0 : r > 65535 ? 65535 : r); break; }
    case C16F: ((uint16_t *)p)[c] = f2h(v); break;
    default: ((float *)p)[c] = v;
    }
}

#define MODOS (F_COPIA | F_FUNDO | F_ESTENDE | F_TRUNCA)
static long cab_conv(const vb_t *s, const vb_t *d, unsigned long ox, unsigned long oy, unsigned kh, unsigned kw,
                     unsigned fl) {
    if (!s || !d || !s->data || !d->data) return V_NULL;
    unsigned m = fl & MODOS;
    if (!m || (m & (m - 1))) return V_EDGE;
    if (!(kh & 1) || !(kw & 1)) return V_KERNEL;
    if (d->width > s->width || d->height > s->height) return V_ROI;
    if (ox + d->width > s->width) return V_OFFX;
    if (oy + d->height > s->height) return V_OFFY;
    return V_OK;
}

/* lê o canal c em (x, y) da fonte; devolve 0 se o pixel não existe no modo truncado/cópia */
static inline int pega(const vb_t *s, const cfmt_t *f, long x, long y, int c, unsigned modo, const float *bg, float *v) {
    long w = (long)s->width, h = (long)s->height;
    if (x < 0 || y < 0 || x >= w || y >= h) {
        if (modo == F_FUNDO) { *v = bg[c]; return 1; }
        if (modo == F_ESTENDE) {
            x = x < 0 ? 0 : x >= w ? w - 1 : x;
            y = y < 0 ? 0 : y >= h ? h - 1 : y;
        } else return 0;
    }
    *v = cld(f, LINHA(s, y) + (size_t)x * f->bpp, c);
    return 1;
}

/* kernels: um por canal (ks[c]) em float; tipo de saída:
 *  0 = float (soma + bias[c]), 1 = inteiro com divisor e arredondamento divisor/2,
 *  2 = inteiro (soma + bias)/divisor */
typedef struct { const float *k[4]; float bias[4]; long div[4]; int modo_int; float esc_copia; } ksp_t;

static long conv2d(const vb_t *s, const vb_t *d, unsigned long ox, unsigned long oy, unsigned kh, unsigned kw,
                   const ksp_t *K, const float *bg, unsigned fl, const cfmt_t *f, const cfmt_t *fo) {
    unsigned modo = fl & MODOS;
    long rh = kh / 2, rw = kw / 2;
    double tot[4];
    for (int c = 0; c < f->nc; c++) {
        tot[c] = 0;
        for (unsigned i = 0; i < kh * kw; i++) tot[c] += K->k[c][i];
    }
    for (unsigned long y = 0; y < d->height; y++) {
        uint8_t *out = LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) {
            long cx = (long)(x + ox), cy = (long)(y + oy);
            int fora = cx - rw < 0 || cy - rh < 0 || cx + rw >= (long)s->width || cy + rh >= (long)s->height;
            for (int c = 0; c < f->nc; c++) {
                if (fora && modo == F_COPIA) {
                    float v = cld(f, LINHA(s, cy) + (size_t)cx * f->bpp, c);
                    if (fo->t == C8 && f->t == C8) out[x * fo->bpp + c] = (uint8_t)v;
                    else cst(fo, out + x * fo->bpp, c, K->esc_copia ? v * K->esc_copia : v);   /* 8to16U: o macOS escala o pixel copiado (medido) */
                    continue;
                }
                double soma = 0, kin = 0;
                float somaf = K->modo_int ? 0 : K->bias[c];   /* em float, começando do bias, como no pseudo-código do SDK */
                const float *k = K->k[c];
                for (long i = 0; i < (long)kh; i++)
                    for (long j = 0; j < (long)kw; j++) {
                        float v;
                        if (!pega(s, f, cx + j - rw, cy + i - rh, c, modo, bg, &v)) continue;
                        float kk = k[i * kw + j];
                        soma += (double)kk * v;
                        somaf += kk * v;
                        kin += kk;
                    }
                int trunca = fora && modo == F_TRUNCA && kin != 0 && kin != tot[c];
                if (K->modo_int) {
                    long dv = K->div[c] ? K->div[c] : 1;
                    long r;
                    if (trunca) {
                        double q = soma * tot[c] / kin;
                        r = (long)(K->modo_int == 1 ? (q + dv / 2) / dv : (q + K->bias[c]) / dv);
                    } else {
                        long sm = (long)(soma >= 0 ? soma + 0.5 : soma - 0.5);   /* a soma inteira é exata */
                        r = K->modo_int == 1 ? (sm + dv / 2) / dv : (sm + (long)K->bias[c]) / dv;
                    }
                    out[x * fo->bpp + c] = sat8i(r);
                } else {
                    if (trunca) somaf = (float)((somaf - K->bias[c]) * tot[c] / kin) + K->bias[c];
                    cst(fo, out + x * fo->bpp, c, somaf);
                }
            }
        }
    }
    return V_OK;
}

static float *k16_para_f(const int16_t *k, unsigned n) {
    float *o = malloc(sizeof(float) * (n ? n : 1));
    if (o)
        for (unsigned i = 0; i < n; i++) o[i] = (float)k[i];
    return o;
}
static void bg_f(const cfmt_t *f, const void *bg, float *o) {
    for (int c = 0; c < 4; c++) o[c] = 0;
    if (bg)
        for (int c = 0; c < f->nc; c++) o[c] = cld(f, (const uint8_t *)bg, c);
}

/* float com bias: Convolve(WithBias)_PlanarF/ARGBFFFF/Planar16F/ARGB16F e FloatKernel_ARGB8888 */
static long conv_f(const vb_t *s, const vb_t *d, unsigned long ox, unsigned long oy, const float *k, unsigned kh,
                   unsigned kw, float bias, const void *bg, unsigned fl, const cfmt_t *f) {
    if (fl & F_TEMP) return 0;
    long e = cab_conv(s, d, ox, oy, kh, kw, fl);
    if (e) return e;
    if (!k) return V_NULL;
    ksp_t K = {{k, k, k, k}, {bias, bias, bias, bias}, {1, 1, 1, 1}, 0};
    float b[4];
    bg_f(f, bg, b);
    return conv2d(s, d, ox, oy, kh, kw, &K, b, fl, f, f);
}
long vImageConvolve_ARGB16F(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *k,
                            uint32_t kh, uint32_t kw, const uint16_t *bg, unsigned fl) { (void)t; return conv_f(s, d, ox, oy, k, kh, kw, 0, bg, fl, &CF_A16F); }
long vImageConvolve_ARGBFFFF(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *k,
                             uint32_t kh, uint32_t kw, const float *bg, unsigned fl) { (void)t; return conv_f(s, d, ox, oy, k, kh, kw, 0, bg, fl, &CF_AF); }
long vImageConvolve_Planar16F(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *k,
                              uint32_t kh, uint32_t kw, uint16_t bg, unsigned fl) { (void)t; return conv_f(s, d, ox, oy, k, kh, kw, 0, &bg, fl, &CF_P16F); }
long vImageConvolveWithBias_ARGB16F(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *k,
                                    uint32_t kh, uint32_t kw, float bias, const uint16_t *bg, unsigned fl) { (void)t; return conv_f(s, d, ox, oy, k, kh, kw, bias, bg, fl, &CF_A16F); }
long vImageConvolveWithBias_ARGBFFFF(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *k,
                                     uint32_t kh, uint32_t kw, float bias, const float *bg, unsigned fl) { (void)t; return conv_f(s, d, ox, oy, k, kh, kw, bias, bg, fl, &CF_AF); }
long vImageConvolveWithBias_Planar16F(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *k,
                                      uint32_t kh, uint32_t kw, float bias, uint16_t bg, unsigned fl) { (void)t; return conv_f(s, d, ox, oy, k, kh, kw, bias, &bg, fl, &CF_P16F); }
long vImageConvolveWithBias_PlanarF(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *k,
                                    uint32_t kh, uint32_t kw, float bias, float bg, unsigned fl) { (void)t; return conv_f(s, d, ox, oy, k, kh, kw, bias, &bg, fl, &CF_PF); }
long vImageConvolveFloatKernel_ARGB8888(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *k,
                                        uint32_t kh, uint32_t kw, float bias, const uint8_t *bg, unsigned fl) { (void)t; return conv_f(s, d, ox, oy, k, kh, kw, bias, bg, fl, &CF_A8); }

long vImageConvolveWithBias_Planar8(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const int16_t *k,
                                    uint32_t kh, uint32_t kw, int32_t div, int32_t bias, uint8_t bg, unsigned fl) {
    (void)t;
    if (fl & F_TEMP) return 0;
    long e = cab_conv(s, d, ox, oy, kh, kw, fl);
    if (e) return e;
    if (!k) return V_NULL;
    float *kf = k16_para_f(k, kh * kw);
    if (!kf) return V_NOMEM;
    ksp_t K = {{kf, kf, kf, kf}, {(float)bias, 0, 0, 0}, {div, div, div, div}, 2};
    float b[4] = {(float)bg, 0, 0, 0};
    e = conv2d(s, d, ox, oy, kh, kw, &K, b, fl, &CF_P8, &CF_P8);
    free(kf);
    return e;
}

long vImageConvolveMultiKernel_ARGB8888(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy,
                                        const int16_t *ks[4], uint32_t kh, uint32_t kw, const int32_t div[4],
                                        const int32_t bias[4], const uint8_t *bg, unsigned fl) {
    (void)t;
    if (fl & F_TEMP) return 0;
    long e = cab_conv(s, d, ox, oy, kh, kw, fl);
    if (e) return e;
    if (!ks || !div || !bias) return V_NULL;
    for (int c = 0; c < 4; c++)
        if (!ks[c]) return V_NULL;
    ksp_t K;
    K.modo_int = 2;
    K.esc_copia = 0;
    for (int c = 0; c < 4; c++) {
        K.k[c] = k16_para_f(ks[c], kh * kw);
        K.bias[c] = (float)bias[c];
        K.div[c] = div[c];
    }
    float b[4];
    bg_f(&CF_A8, bg, b);
    if (K.k[0] && K.k[1] && K.k[2] && K.k[3]) e = conv2d(s, d, ox, oy, kh, kw, &K, b, fl, &CF_A8, &CF_A8);
    else e = V_NOMEM;
    for (int c = 0; c < 4; c++) free((void *)K.k[c]);
    return e;
}
long vImageConvolveMultiKernel_ARGBFFFF(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy,
                                        const float *ks[4], uint32_t kh, uint32_t kw, const float bias[4],
                                        const float *bg, unsigned fl) {
    (void)t;
    if (fl & F_TEMP) return 0;
    long e = cab_conv(s, d, ox, oy, kh, kw, fl);
    if (e) return e;
    if (!ks || !bias || !ks[0] || !ks[1] || !ks[2] || !ks[3]) return V_NULL;
    ksp_t K = {{ks[0], ks[1], ks[2], ks[3]}, {bias[0], bias[1], bias[2], bias[3]}, {1, 1, 1, 1}, 0};
    float b[4];
    bg_f(&CF_AF, bg, b);
    return conv2d(s, d, ox, oy, kh, kw, &K, b, fl, &CF_AF, &CF_AF);
}

/* ---- separáveis: soma = bias + sum_i sum_j ky[i]*kx[j]*p; o kernel 2D é o produto ---- */
static long sep(const vb_t *s, const vb_t *d, unsigned long ox, unsigned long oy, const float *kx, unsigned nx,
                const float *ky, unsigned ny, float esc, float bias, const void *bg, unsigned fl, const cfmt_t *f,
                const cfmt_t *fo) {
    if (fl & F_TEMP) return 0;
    long e = cab_conv(s, d, ox, oy, ny, nx, fl);
    if (e) return e;
    if (!kx || !ky) return V_NULL;
    float *k = malloc(sizeof(float) * nx * ny);
    if (!k) return V_NOMEM;
    for (unsigned i = 0; i < ny; i++)
        for (unsigned j = 0; j < nx; j++) k[i * nx + j] = ky[i] * kx[j] * esc;
    ksp_t K = {{k, k, k, k}, {bias, bias, bias, bias}, {1, 1, 1, 1}, 0, fo->t != f->t ? esc : 0};
    float b[4];
    bg_f(f, bg, b);
    e = conv2d(s, d, ox, oy, ny, nx, &K, b, fl, f, fo);
    free(k);
    return e;
}
/* o ARGB8888 recusa kvImageTruncateKernel com kvImageUnknownFlagsBit (medido) */
long vImageSepConvolve_ARGB8888(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *kx,
                                uint32_t nx, const float *ky, uint32_t ny, float bias, const uint8_t *bg, unsigned fl) { (void)t; if (fl & F_TRUNCA) return V_FLAGS; return sep(s, d, ox, oy, kx, nx, ky, ny, 1, bias, bg, fl, &CF_A8, &CF_A8); }
long vImageSepConvolve_Planar16F(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *kx,
                                 uint32_t nx, const float *ky, uint32_t ny, float bias, uint16_t bg, unsigned fl) { (void)t; return sep(s, d, ox, oy, kx, nx, ky, ny, 1, bias, &bg, fl, &CF_P16F, &CF_P16F); }
long vImageSepConvolve_Planar16U(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *kx,
                                 uint32_t nx, const float *ky, uint32_t ny, float bias, uint16_t bg, unsigned fl) { (void)t; return sep(s, d, ox, oy, kx, nx, ky, ny, 1, bias, &bg, fl, &CF_P16U, &CF_P16U); }
/* o SDK declara a cor de fundo do Planar8 como Pixel_16U; o valor usado é o do pixel de 8 bits */
long vImageSepConvolve_Planar8(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *kx,
                               uint32_t nx, const float *ky, uint32_t ny, float bias, uint16_t bg, unsigned fl) {
    (void)t;
    uint8_t b8 = (uint8_t)(bg > 255 ? 255 : bg);
    return sep(s, d, ox, oy, kx, nx, ky, ny, 1, bias, &b8, fl, &CF_P8, &CF_P8);
}
long vImageSepConvolve_Planar8to16U(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *kx,
                                    uint32_t nx, const float *ky, uint32_t ny, float esc, float bias, uint8_t bg, unsigned fl) { (void)t; return sep(s, d, ox, oy, kx, nx, ky, ny, esc, bias, &bg, fl, &CF_P8, &CF_P16U); }
long vImageSepConvolve_PlanarF(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, const float *kx,
                               uint32_t nx, const float *ky, uint32_t ny, float bias, float bg, unsigned fl) { (void)t; return sep(s, d, ox, oy, kx, nx, ky, ny, 1, bias, &bg, fl, &CF_PF, &CF_PF); }

/* ---- tenda: peso (kh/2 + 1 - |di|)*(kw/2 + 1 - |dj|), divisor = soma dos pesos usados ---- */
static long tenda(const vb_t *s, const vb_t *d, unsigned long ox, unsigned long oy, unsigned kh, unsigned kw,
                  const uint8_t *bg, unsigned fl, const cfmt_t *f) {
    if (fl & F_TEMP) return 0;
    long e = cab_conv(s, d, ox, oy, kh, kw, fl);
    if (e) return e;
    float *k = malloc(sizeof(float) * kh * kw);
    if (!k) return V_NOMEM;
    long tot = 0;
    for (long i = 0; i < (long)kh; i++)
        for (long j = 0; j < (long)kw; j++) {
            long di = i - (long)kh / 2, dj = j - (long)kw / 2;
            long w = ((long)kh / 2 + 1 - (di < 0 ? -di : di)) * ((long)kw / 2 + 1 - (dj < 0 ? -dj : dj));
            k[i * kw + j] = (float)w;
            tot += w;
        }
    ksp_t K = {{k, k, k, k}, {0, 0, 0, 0}, {tot, tot, tot, tot}, 1};
    float b[4];
    bg_f(f, bg, b);
    e = conv2d(s, d, ox, oy, kh, kw, &K, b, fl, f, f);
    free(k);
    return e;
}
long vImageTentConvolve_Planar8(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, uint32_t kh,
                                uint32_t kw, uint8_t bg, unsigned fl) { (void)t; return tenda(s, d, ox, oy, kh, kw, &bg, fl, &CF_P8); }
long vImageTentConvolve_ARGB8888(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy, uint32_t kh,
                                 uint32_t kw, const uint8_t *bg, unsigned fl) { (void)t; return tenda(s, d, ox, oy, kh, kw, bg, fl, &CF_A8); }

/* ---- Richardson-Lucy: e[i+1] = e[i] x (psf0 * (e[0] / (psf1 * e[i]))) em float ---- */
static void conv_plano(const float *in, float *out, long w, long h, long ox, long oy, long W, long H, const float *k,
                       long kh, long kw, unsigned modo, float bg, const float *orig) {
    /* in: imagem W x H (fonte inteira); out: w x h a partir de (ox, oy) */
    long rh = kh / 2, rw = kw / 2;
    double tot = 0;
    for (long i = 0; i < kh * kw; i++) tot += k[i];
    for (long y = 0; y < h; y++)
        for (long x = 0; x < w; x++) {
            long cx = x + ox, cy = y + oy;
            int fora = cx - rw < 0 || cy - rh < 0 || cx + rw >= W || cy + rh >= H;
            if (fora && modo == F_COPIA) { out[y * w + x] = orig ? orig[cy * W + cx] : in[cy * W + cx]; continue; }
            double sm = 0, kin = 0;
            for (long i = 0; i < kh; i++)
                for (long j = 0; j < kw; j++) {
                    long px = cx + j - rw, py = cy + i - rh;
                    float v;
                    if (px < 0 || py < 0 || px >= W || py >= H) {
                        if (modo == F_FUNDO) v = bg;
                        else if (modo == F_ESTENDE) {
                            px = px < 0 ? 0 : px >= W ? W - 1 : px;
                            py = py < 0 ? 0 : py >= H ? H - 1 : py;
                            v = in[py * W + px];
                        } else continue;
                    } else v = in[py * W + px];
                    sm += (double)k[i * kw + j] * v;
                    kin += k[i * kw + j];
                }
            if (fora && modo == F_TRUNCA && kin != 0 && kin != tot) sm = sm * tot / kin;
            out[y * w + x] = (float)sm;
        }
}
static long rl(const vb_t *s, const vb_t *d, unsigned long ox, unsigned long oy, const float *k0, const float *k1,
               unsigned kh, unsigned kw, unsigned kh2, unsigned kw2, const float *bg, unsigned iters, unsigned fl,
               const cfmt_t *f) {
    if (fl & F_TEMP) return 0;
    long e = cab_conv(s, d, ox, oy, kh, kw, fl);
    if (e) return e;
    if (!k1) { k1 = k0; kh2 = kh; kw2 = kw; }
    if (!(kh2 & 1) || !(kw2 & 1)) return V_KERNEL;
    unsigned modo = fl & MODOS;
    long W = (long)s->width, H = (long)s->height, n = W * H;
    float *e0 = malloc(sizeof(float) * (size_t)n), *ei = malloc(sizeof(float) * (size_t)n),
          *tmp = malloc(sizeof(float) * (size_t)n), *rz = malloc(sizeof(float) * (size_t)n);
    if (!e0 || !ei || !tmp || !rz) { free(e0); free(ei); free(tmp); free(rz); return V_NOMEM; }
    /* em float a cor de fundo entra nas duas convoluções, também na da razão; em 8 bits
     * (que trabalha em [0,1]) o macOS usa fundo 0 qualquer que seja a cor passada (medido) */
    float un = f->t == C8 ? 255.0f : 1.0f;
    for (int c = 0; c < f->nc; c++) {
        float bgc = f->t == C8 ? 0.0f : bg[c];
        for (long y = 0; y < H; y++)
            for (long x = 0; x < W; x++) e0[y * W + x] = ei[y * W + x] = cld(f, LINHA(s, y) + (size_t)x * f->bpp, c) / un;
        for (unsigned it = 0; it < iters; it++) {
            conv_plano(ei, tmp, W, H, 0, 0, W, H, k1, kh2, kw2, modo, bgc, 0);
            for (long i = 0; i < n; i++) rz[i] = tmp[i] != 0 ? e0[i] / tmp[i] : 0;
            conv_plano(rz, tmp, W, H, 0, 0, W, H, k0, kh, kw, modo, bgc, 0);
            for (long i = 0; i < n; i++) ei[i] *= tmp[i];
        }
        for (unsigned long y = 0; y < d->height; y++)
            for (unsigned long x = 0; x < d->width; x++)
                cst(f, LINHA(d, y) + x * f->bpp, c, ei[(long)(y + oy) * W + (long)(x + ox)] * un);
    }
    free(e0); free(ei); free(tmp); free(rz);
    return V_OK;
}
static float *k16_norm(const int16_t *k, unsigned n, int32_t div) {
    float *o = k16_para_f(k, n);
    if (o) {
        float dv = div ? (float)div : 1;
        for (unsigned i = 0; i < n; i++) o[i] /= dv;
    }
    return o;
}
static long rl8(const vb_t *s, const vb_t *d, unsigned long ox, unsigned long oy, const int16_t *k, const int16_t *k2,
                unsigned kh, unsigned kw, unsigned kh2, unsigned kw2, int32_t dv, int32_t dv2, const float *bg,
                unsigned it, unsigned fl, const cfmt_t *f) {
    if (fl & F_TEMP) return 0;
    if (!k) return V_NULL;
    float *a = k16_norm(k, kh * kw, dv), *b = k2 ? k16_norm(k2, kh2 * kw2, dv2) : 0;
    long e = (!a || (k2 && !b)) ? V_NOMEM : rl(s, d, ox, oy, a, b, kh, kw, kh2, kw2, bg, it, fl, f);
    free(a);
    free(b);
    return e;
}
long vImageRichardsonLucyDeConvolve_Planar8(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy,
                                            const int16_t *k, const int16_t *k2, uint32_t kh, uint32_t kw, uint32_t kh2,
                                            uint32_t kw2, int32_t dv, int32_t dv2, uint8_t bg, uint32_t it, unsigned fl) {
    (void)t;
    float b[4] = {(float)bg, 0, 0, 0};
    return rl8(s, d, ox, oy, k, k2, kh, kw, kh2, kw2, dv, dv2, b, it, fl, &CF_P8);
}
long vImageRichardsonLucyDeConvolve_ARGB8888(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy,
                                             const int16_t *k, const int16_t *k2, uint32_t kh, uint32_t kw, uint32_t kh2,
                                             uint32_t kw2, int32_t dv, int32_t dv2, const uint8_t *bg, uint32_t it,
                                             unsigned fl) {
    (void)t;
    float b[4];
    bg_f(&CF_A8, bg, b);
    return rl8(s, d, ox, oy, k, k2, kh, kw, kh2, kw2, dv, dv2, b, it, fl, &CF_A8);
}
long vImageRichardsonLucyDeConvolve_PlanarF(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy,
                                            const float *k, const float *k2, uint32_t kh, uint32_t kw, uint32_t kh2,
                                            uint32_t kw2, float bg, uint32_t it, unsigned fl) {
    (void)t;
    if (!k && !(fl & F_TEMP)) return V_NULL;
    float b[4] = {bg, 0, 0, 0};
    return rl(s, d, ox, oy, k, k2, kh, kw, kh2, kw2, b, it, fl, &CF_PF);
}
long vImageRichardsonLucyDeConvolve_ARGBFFFF(const vb_t *s, const vb_t *d, void *t, unsigned long ox, unsigned long oy,
                                             const float *k, const float *k2, uint32_t kh, uint32_t kw, uint32_t kh2,
                                             uint32_t kw2, const float *bg, uint32_t it, unsigned fl) {
    (void)t;
    if (!k && !(fl & F_TEMP)) return V_NULL;
    float b[4];
    bg_f(&CF_AF, bg, b);
    return rl(s, d, ox, oy, k, k2, kh, kw, kh2, kw2, b, it, fl, &CF_AF);
}
