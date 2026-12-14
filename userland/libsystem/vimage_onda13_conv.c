/*
 * mOS — vImage (onda 13): conversões entre formatos de pixel de Conversion.h que o libSystem não tinha.
 *   - escalares por amostra: 12U/16U/16Q12/8/16F/F/16S, com as fórmulas inteiras documentadas no cabeçalho;
 *   - pixels compactados de 16 bits (ARGB1555, RGB565, RGBA5551) de e para 8 bits por canal e planar;
 *   - intercalar e separar canais (planar <-> ARGB/RGB/BGRX/XRGB em 8, 16 e float, com faixa min/max em float);
 *   - 16Q12 planar <-> 8 bits e meia precisão, ARGB8888 <-> 16U com permutação e máscara de fundo;
 *   - indexado e planar de 1, 2 e 4 bits, chunky <-> planar;
 *   - as versões "_dithered": sem pontilhado (kvImageConvert_DitherNone) arredondam como as normais; os modos de
 *     ruído usam uma matriz de Bayer 8x8 própria (o ruído azul do macOS não é reproduzido bit a bit).
 * Teste de host contra o Accelerate do macOS: onda13 g08 (vimage_conv_host). Código original do mOS (MIT).
 */
#include "vimage_onda13_comum.h"

/* ---------------------------------------------------------------- pontilhado */
static const uint8_t bayer8[64] = {
    0, 32, 8, 40, 2, 34, 10, 42, 48, 16, 56, 24, 50, 18, 58, 26, 12, 44, 4, 36, 14, 46, 6, 38, 60, 28, 52, 20, 62, 30, 54, 22,
    3, 35, 11, 43, 1, 33, 9, 41, 51, 19, 59, 27, 49, 17, 57, 25, 15, 47, 7, 39, 13, 45, 5, 37, 63, 31, 55, 23, 61, 29, 53, 21};
/* método de pontilhado sem os bits de forma do ruído (kvImageConvert_OrderedGaussianBlue = 0, ...UniformBlue = 0x10000000) */
static inline int metodo(int dither) { return dither & ~0x30000000; }
/* 1 = ordenado, 2 = ordenado reproduzível, 3 = Floyd-Steinberg, 4 = Atkinson */
static inline int dit_ok(int dither, int min, int max) { int m = metodo(dither); return m >= min && m <= max; }
/* deslocamento em [-0.5, 0.5) na unidade do destino; 0 sem pontilhado */
static inline double ruido(int dither, unsigned long x, unsigned long y) {
    int m = metodo(dither);
    if (m != 1 && m != 2) return 0;
    return (bayer8[(y & 7) * 8 + (x & 7)] + 0.5) / 64.0 - 0.5;
}
/* quantiza v (0..vmax_in) para 0..vmax_out */
static inline unsigned quant(double v, double vin, unsigned vout, int dither, unsigned long x, unsigned long y) {
    double q = v * vout / vin + ruido(dither, x, y);
    long r = (long)floor(q + 0.5);
    return (unsigned)(r < 0 ? 0 : r > (long)vout ? (long)vout : r);
}

/* ================================================================ escalares por amostra (planar) */
#define LOOP_SD(TS, TD, EXPR)                                                                                          \
    long e = chk_sd(s, d);                                                                                             \
    if (e) return e;                                                                                                   \
    for (unsigned long y = 0; y < d->height; y++) {                                                                    \
        const TS *in = (const TS *)LINHA(s, y);                                                                        \
        TD *out = (TD *)LINHA(d, y);                                                                                   \
        for (unsigned long x = 0; x < d->width; x++) { TS v = in[x]; out[x] = (EXPR); }                               \
    }                                                                                                                  \
    return V_OK;

long vImageConvert_12UTo16U(const vb_t *s, const vb_t *d, unsigned flags) {
    (void)flags;
    long e = chk_sd(s, d);
    if (e) return e;
    if (s->data == d->data) return V_FORA;
    for (unsigned long y = 0; y < d->height; y++) {
        const uint8_t *in = LINHA(s, y);
        uint16_t *out = (uint16_t *)LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x += 2) {
            const uint8_t *p = in + (x / 2) * 3;
            uint32_t t0 = (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | (x + 1 < d->width ? p[2] : 0), t1 = t0 & 0xfff;
            t0 >>= 12;
            out[x] = (uint16_t)((t0 * 65535u + (t0 << 4) + 2055u) >> 12);
            if (x + 1 < d->width) out[x + 1] = (uint16_t)((t1 * 65535u + (t1 << 4) + 2055u) >> 12);
        }
    }
    return V_OK;
}
long vImageConvert_16UTo12U(const vb_t *s, const vb_t *d, unsigned flags) {
    (void)flags;
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++) {
        const uint16_t *in = (const uint16_t *)LINHA(s, y);
        uint8_t *out = LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x += 2) {
            uint32_t t0 = in[x], t1 = x + 1 < d->width ? in[x + 1] : 0;
            t0 = (t0 * 4095 + 32767 + (t0 >> 4)) >> 16;
            t1 = (t1 * 4095 + 32767 + (t1 >> 4)) >> 16;
            t0 = t0 << 12 | t1;
            uint8_t *p = out + (x / 2) * 3;
            p[0] = (uint8_t)(t0 >> 16); p[1] = (uint8_t)(t0 >> 8);
            if (x + 1 < d->width) p[2] = (uint8_t)t0;
        }
    }
    return V_OK;
}
static inline int16_t f_q12(float f) {
    if (f != f) return 0;
    double v = (double)f * 4096.0;
    if (v >= 32767) return 32767;
    if (v <= -32768) return -32768;
    return (int16_t)rint_l(v);
}
long vImageConvert_16Fto16Q12(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; LOOP_SD(uint16_t, int16_t, f_q12(h2f(v))) }
long vImageConvert_16Q12to16F(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; LOOP_SD(int16_t, uint16_t, f2h((float)v / 4096.0f)) }
long vImageConvert_16Q12to16U(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; LOOP_SD(int16_t, uint16_t, sat16u(((long)v * 65535 + 2048) >> 12)) }
long vImageConvert_16Uto16Q12(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; LOOP_SD(uint16_t, int16_t, (int16_t)(((uint32_t)v * 4096u + 32767u) / 65535u)) }
static inline uint8_t q12_8(int16_t v) { long c = v < 0 ? 0 : v > 4096 ? 4096 : v; return (uint8_t)((c * 255 + 2048) >> 12); }
long vImageConvert_16Q12to8(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; LOOP_SD(int16_t, uint8_t, q12_8(v)) }
static inline int16_t u8_q12(uint8_t v) { return (int16_t)(((uint32_t)v * 4096u + 127u) / 255u); }
long vImageConvert_8to16Q12(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; LOOP_SD(uint8_t, int16_t, u8_q12(v)) }
long vImageConvert_16Q12toF(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; LOOP_SD(int16_t, float, (float)v / 4096.0f) }
long vImageConvert_Fto16Q12(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; LOOP_SD(float, int16_t, f_q12(v)) }
long vImageConvert_16SToF(const vb_t *s, const vb_t *d, float off, float sc, unsigned flags) { (void)flags; LOOP_SD(int16_t, float, off + sc * (float)v) }
long vImageConvert_16UToF(const vb_t *s, const vb_t *d, float off, float sc, unsigned flags) { (void)flags; LOOP_SD(uint16_t, float, off + sc * (float)v) }
static inline long f_int(float v, float off, float sc, long lo, long hi) {
    float q = (v - off) / sc;
    if (q != q) return 0;
    if (q >= (float)hi) return hi;
    if (q <= (float)lo) return lo;
    return rint_l(q);
}
long vImageConvert_FTo16S(const vb_t *s, const vb_t *d, float off, float sc, unsigned flags) { (void)flags; LOOP_SD(float, int16_t, (int16_t)f_int(v, off, sc, -32768, 32767)) }
long vImageConvert_FTo16U(const vb_t *s, const vb_t *d, float off, float sc, unsigned flags) { (void)flags; LOOP_SD(float, uint16_t, (uint16_t)f_int(v, off, sc, 0, 65535)) }
long vImageConvert_16UToPlanar8(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; LOOP_SD(uint16_t, uint8_t, (uint8_t)(((uint32_t)v * 255u + 32767u) / 65535u)) }
long vImageConvert_Planar8To16U(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; LOOP_SD(uint8_t, uint16_t, (uint16_t)(((uint32_t)v * 65535u + 127u) / 255u)) }
static inline uint16_t f_16u(float f) {
    if (!(f > 0)) return 0;
    if (f >= 1) return 65535;
    return (uint16_t)rint_l((double)(f * 65535.0f));
}
long vImageConvert_16Fto16U(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; LOOP_SD(uint16_t, uint16_t, f_16u(h2f(v))) }
long vImageByteSwap_Planar16U(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; LOOP_SD(uint16_t, uint16_t, (uint16_t)(v >> 8 | v << 8)) }
long vImageClip_PlanarF(const vb_t *s, const vb_t *d, float maxv, float minv, unsigned flags) {
    (void)flags;
    if (minv > maxv) return V_PARAM;
    LOOP_SD(float, float, v > maxv ? maxv : v < minv ? minv : v)
}

/* ================================================================ 16 bits compactados */
static inline uint8_t e5(unsigned v) { return (uint8_t)((v * 255 + 15) / 31); }
static inline uint8_t e6(unsigned v) { return (uint8_t)((v * 255 + 31) / 63); }
static inline unsigned c5(unsigned v8, int dit, unsigned long x, unsigned long y) { return dit ? quant(v8, 255, 31, dit, x, y) : (v8 * 31 + 127) / 255; }
static inline unsigned c6(unsigned v8, int dit, unsigned long x, unsigned long y) { return dit ? quant(v8, 255, 63, dit, x, y) : (v8 * 63 + 127) / 255; }

long vImageConvert_ARGB1555toARGB8888(const vb_t *s, const vb_t *d, unsigned flags) {
    (void)flags;
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            unsigned p = PX16(s, x, y)[0];
            uint8_t *o = PX8(d, x * 4, y);
            o[0] = (p >> 15) ? 255 : 0; o[1] = e5((p >> 10) & 31); o[2] = e5((p >> 5) & 31); o[3] = e5(p & 31);
        }
    return V_OK;
}
long vImageConvert_ARGB1555toPlanar8(const vb_t *s, const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, unsigned flags) {
    (void)flags;
    const vb_t *ds[4] = {a, r, g, b};
    for (int i = 0; i < 4; i++) { long e = chk_sd(s, ds[i]); if (e) return e; }
    for (unsigned long y = 0; y < a->height; y++)
        for (unsigned long x = 0; x < a->width; x++) {
            unsigned p = PX16(s, x, y)[0];
            *PX8(a, x, y) = (p >> 15) ? 255 : 0; *PX8(r, x, y) = e5((p >> 10) & 31);
            *PX8(g, x, y) = e5((p >> 5) & 31); *PX8(b, x, y) = e5(p & 31);
        }
    return V_OK;
}
long vImageConvert_ARGB1555toRGB565(const vb_t *s, const vb_t *d, unsigned flags) {
    (void)flags;
    LOOP_SD(uint16_t, uint16_t, (uint16_t)(((v >> 10) & 31) << 11 | ((((v >> 5) & 31) * 63 + 15) / 31) << 5 | (v & 31)))
}
static long argb_to_1555(const vb_t *s, const vb_t *d, int dit) {
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            const uint8_t *p = PX8(s, x * 4, y);
            unsigned A = (p[0] + 127u) / 255u;
            PX16(d, x, y)[0] = (uint16_t)(A << 15 | c5(p[1], dit, x, y) << 10 | c5(p[2], dit, x, y) << 5 | c5(p[3], dit, x, y));
        }
    return V_OK;
}
long vImageConvert_ARGB8888toARGB1555(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return argb_to_1555(s, d, 0); }
long vImageConvert_ARGB8888toARGB1555_dithered(const vb_t *s, const vb_t *d, void *tmp, int dither, unsigned flags) {
    (void)tmp;
    if (flags & F_TEMP) return 0;
    if (!dit_ok(dither, 1, 2)) return V_PARAM;
    return argb_to_1555(s, d, dither);
}
/* 8888 -> 565: ir, ig, ib são as posições de R, G e B no pixel de 4 ou 3 bytes */
static long to565(const vb_t *s, const vb_t *d, int bpp, int ir, int ig, int ib, int dit) {
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            const uint8_t *p = PX8(s, x * (unsigned)bpp, y);
            uint16_t v = (uint16_t)(c5(p[ir], dit, x, y) << 11 | c6(p[ig], dit, x, y) << 5 | c5(p[ib], dit, x, y));
            PX16(d, x, y)[0] = v;
        }
    return V_OK;
}
long vImageConvert_ARGB8888toRGB565(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return to565(s, d, 4, 1, 2, 3, 0); }
long vImageConvert_BGRA8888toRGB565(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return to565(s, d, 4, 2, 1, 0, 0); }
long vImageConvert_RGBA8888toRGB565(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return to565(s, d, 4, 0, 1, 2, 0); }
long vImageConvert_ARGB8888toRGB565_dithered(const vb_t *s, const vb_t *d, void *tmp, int dit, unsigned flags) { (void)tmp; if (flags & F_TEMP) return 0; if (!dit_ok(dit, 1, 2)) return V_PARAM; return to565(s, d, 4, 1, 2, 3, dit); }
long vImageConvert_BGRA8888toRGB565_dithered(const vb_t *s, const vb_t *d, void *tmp, int dit, unsigned flags) { (void)tmp; if (flags & F_TEMP) return 0; if (!dit_ok(dit, 1, 2)) return V_PARAM; return to565(s, d, 4, 2, 1, 0, dit); }
long vImageConvert_RGBA8888toRGB565_dithered(const vb_t *s, const vb_t *d, void *tmp, int dit, unsigned flags) { (void)tmp; if (flags & F_TEMP) return 0; if (!dit_ok(dit, 1, 2)) return V_PARAM; return to565(s, d, 4, 0, 1, 2, dit); }
long vImageConvert_RGB888toRGB565_dithered(const vb_t *s, const vb_t *d, void *tmp, int dit, unsigned flags) { (void)tmp; if (flags & F_TEMP) return 0; if (!dit_ok(dit, 1, 2)) return V_PARAM; return to565(s, d, 3, 0, 1, 2, dit); }
/* 565 -> 8888: ordem dos quatro bytes de saída (índices em {A,R,G,B}) ou 3 bytes RGB */
static long from565(uint8_t alpha, const vb_t *s, const vb_t *d, const int *ord, int n) {
    long e = chk_sd(s, d);
    if (e) return e;
    if (s->data == d->data) return V_FORA;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            unsigned p = PX16(s, x, y)[0];
            uint8_t c[4] = {alpha, e5(p >> 11), e6((p >> 5) & 63), e5(p & 31)};
            uint8_t *o = PX8(d, x * (unsigned)n, y);
            for (int i = 0; i < n; i++) o[i] = c[ord[i]];
        }
    return V_OK;
}
static const int o_argb[4] = {0, 1, 2, 3}, o_rgba[4] = {1, 2, 3, 0}, o_bgra[4] = {3, 2, 1, 0}, o_rgb[3] = {1, 2, 3};
long vImageConvert_RGB565toARGB8888(uint8_t a, const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return from565(a, s, d, o_argb, 4); }
long vImageConvert_RGB565toRGBA8888(uint8_t a, const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return from565(a, s, d, o_rgba, 4); }
long vImageConvert_RGB565toBGRA8888(uint8_t a, const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return from565(a, s, d, o_bgra, 4); }
long vImageConvert_RGB565toRGB888(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return from565(255, s, d, o_rgb, 3); }
long vImageConvert_RGB565toPlanar8(const vb_t *s, const vb_t *r, const vb_t *g, const vb_t *b, unsigned flags) {
    (void)flags;
    const vb_t *ds[3] = {r, g, b};
    for (int i = 0; i < 3; i++) { long e = chk_sd(s, ds[i]); if (e) return e; }
    for (unsigned long y = 0; y < r->height; y++)
        for (unsigned long x = 0; x < r->width; x++) {
            unsigned p = PX16(s, x, y)[0];
            *PX8(r, x, y) = e5(p >> 11); *PX8(g, x, y) = e6((p >> 5) & 63); *PX8(b, x, y) = e5(p & 31);
        }
    return V_OK;
}
static inline unsigned g6to5(unsigned g, int dit, unsigned long x, unsigned long y) {
    return dit ? quant(g, 63, 31, dit, x, y) : (g * 31 + 31) / 63;
}
long vImageConvert_RGB565toARGB1555(const vb_t *s, const vb_t *d, int dit, unsigned flags) {
    (void)flags;
    if (!dit_ok(dit, 0, 2)) return V_PARAM;
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            unsigned v = PX16(s, x, y)[0];
            PX16(d, x, y)[0] = (uint16_t)(0x8000u | (v >> 11) << 10 | g6to5((v >> 5) & 63, dit, x, y) << 5 | (v & 31));
        }
    return V_OK;
}
long vImageConvert_RGB565toRGBA5551(const vb_t *s, const vb_t *d, int dit, unsigned flags) {
    (void)flags;
    if (!dit_ok(dit, 0, 2)) return V_PARAM;
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            unsigned v = PX16(s, x, y)[0];
            PX16(d, x, y)[0] = (uint16_t)((v >> 11) << 11 | g6to5((v >> 5) & 63, dit, x, y) << 6 | (v & 31) << 1 | 1u);
        }
    return V_OK;
}
long vImageConvert_RGBA5551toRGB565(const vb_t *s, const vb_t *d, unsigned flags) {
    (void)flags;
    LOOP_SD(uint16_t, uint16_t, (uint16_t)((v >> 11) << 11 | ((((v >> 6) & 31) * 63 + 15) / 31) << 5 | ((v >> 1) & 31)))
}
long vImageConvert_RGBA5551toRGBA8888(const vb_t *s, const vb_t *d, unsigned flags) {
    (void)flags;
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            unsigned p = PX16(s, x, y)[0];
            uint8_t *o = PX8(d, x * 4, y);
            o[0] = e5(p >> 11); o[1] = e5((p >> 6) & 31); o[2] = e5((p >> 1) & 31); o[3] = (p & 1) ? 255 : 0;
        }
    return V_OK;
}
static long to5551(const vb_t *s, const vb_t *d, int dit) {
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            const uint8_t *p = PX8(s, x * 4, y);
            PX16(d, x, y)[0] = (uint16_t)(c5(p[0], dit, x, y) << 11 | c5(p[1], dit, x, y) << 6 | c5(p[2], dit, x, y) << 1 | (p[3] + 127u) / 255u);
        }
    return V_OK;
}
long vImageConvert_RGBA8888toRGBA5551(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return to5551(s, d, 0); }
long vImageConvert_RGBA8888toRGBA5551_dithered(const vb_t *s, const vb_t *d, void *tmp, int dit, unsigned flags) { (void)tmp; if (flags & F_TEMP) return 0; if (!dit_ok(dit, 1, 2)) return V_PARAM; return to5551(s, d, dit); }
long vImageConvert_Planar8toARGB1555(const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) {
    (void)flags;
    const vb_t *fs[4] = {a, r, g, b};
    long e = chk_n(d, fs, 4);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++)
            PX16(d, x, y)[0] = (uint16_t)(((*PX8(a, x, y) + 127u) / 255u) << 15 | c5(*PX8(r, x, y), 0, 0, 0) << 10 |
                                         c5(*PX8(g, x, y), 0, 0, 0) << 5 | c5(*PX8(b, x, y), 0, 0, 0));
    return V_OK;
}
long vImageConvert_Planar8toRGB565(const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) {
    (void)flags;
    const vb_t *fs[3] = {r, g, b};
    long e = chk_n(d, fs, 3);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++)
            PX16(d, x, y)[0] = (uint16_t)(c5(*PX8(r, x, y), 0, 0, 0) << 11 | c6(*PX8(g, x, y), 0, 0, 0) << 5 | c5(*PX8(b, x, y), 0, 0, 0));
    return V_OK;
}

/* ================================================================ separar e intercalar canais */
/* separa n canais de tamanho cs bytes de um pixel de bpp bytes: canal i do pixel vai para ds[i] (pulando NULL) */
static long separa(const vb_t *s, const vb_t *const *ds, const int *pos, int n, int bpp, int cs) {
    const vb_t *ref = 0;
    for (int i = 0; i < n; i++) if (ds[i]) { long e = chk_sd(s, ds[i]); if (e) return e; if (!ref) ref = ds[i]; }
    if (!ref) return V_NULL;
    for (unsigned long y = 0; y < ref->height; y++)
        for (unsigned long x = 0; x < ref->width; x++) {
            const uint8_t *p = LINHA(s, y) + x * (unsigned)bpp;
            for (int i = 0; i < n; i++) if (ds[i]) memcpy(LINHA(ds[i], y) + x * (unsigned)cs, p + pos[i] * cs, (size_t)cs);
        }
    return V_OK;
}
/* intercala n planos em pixels de bpp bytes; fs[i] NULL usa o valor constante cst (cs bytes) */
static long junta(const vb_t *const *fs, const int *pos, int n, const vb_t *d, int bpp, int cs, const void *cst, int pcst) {
    if (!vb_ok(d)) return V_NULL;
    for (int i = 0; i < n; i++) {
        if (!fs[i]) { if (i != pcst) return V_NULL; continue; }
        if (!fs[i]->data) return V_NULL;
        if (fs[i]->height < d->height || fs[i]->width < d->width) return V_ROI;
    }
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            uint8_t *p = LINHA(d, y) + x * (unsigned)bpp;
            for (int i = 0; i < n; i++) memcpy(p + pos[i] * cs, fs[i] ? LINHA(fs[i], y) + x * (unsigned)cs : (const uint8_t *)cst, (size_t)cs);
        }
    return V_OK;
}
static const int p0123[4] = {0, 1, 2, 3}, p123[3] = {1, 2, 3}, p012[3] = {0, 1, 2};
long vImageConvert_ARGB16UtoPlanar16U(const vb_t *s, const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, unsigned flags) {
    (void)flags; const vb_t *ds[4] = {a, r, g, b}; return separa(s, ds, p0123, 4, 8, 2);
}
long vImageConvert_ARGBFFFFtoPlanarF(const vb_t *s, const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, unsigned flags) {
    (void)flags; const vb_t *ds[4] = {a, r, g, b}; return separa(s, ds, p0123, 4, 16, 4);
}
long vImageConvert_RGB16UtoPlanar16U(const vb_t *s, const vb_t *r, const vb_t *g, const vb_t *b, unsigned flags) {
    (void)flags; const vb_t *ds[3] = {r, g, b}; return separa(s, ds, p012, 3, 6, 2);
}
long vImageConvert_RGBFFFtoPlanarF(const vb_t *s, const vb_t *r, const vb_t *g, const vb_t *b, unsigned flags) {
    (void)flags; const vb_t *ds[3] = {r, g, b}; return separa(s, ds, p012, 3, 12, 4);
}
long vImageConvert_BGRX8888ToPlanar8(const vb_t *s, const vb_t *b, const vb_t *g, const vb_t *r, unsigned flags) {
    (void)flags; const vb_t *ds[3] = {b, g, r}; return separa(s, ds, p012, 3, 4, 1);
}
long vImageConvert_BGRXFFFFToPlanarF(const vb_t *s, const vb_t *b, const vb_t *g, const vb_t *r, unsigned flags) {
    (void)flags; const vb_t *ds[3] = {b, g, r}; return separa(s, ds, p012, 3, 16, 4);
}
long vImageConvert_XRGB8888ToPlanar8(const vb_t *s, const vb_t *r, const vb_t *g, const vb_t *b, unsigned flags) {
    (void)flags; const vb_t *ds[3] = {r, g, b}; return separa(s, ds, p123, 3, 4, 1);
}
long vImageConvert_XRGBFFFFToPlanarF(const vb_t *s, const vb_t *r, const vb_t *g, const vb_t *b, unsigned flags) {
    (void)flags; const vb_t *ds[3] = {r, g, b}; return separa(s, ds, p123, 3, 16, 4);
}
long vImageConvert_Planar16UtoARGB16U(const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) {
    (void)flags; const vb_t *fs[4] = {a, r, g, b}; return junta(fs, p0123, 4, d, 8, 2, 0, -1);
}
long vImageConvert_PlanarFtoARGBFFFF(const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) {
    (void)flags; const vb_t *fs[4] = {a, r, g, b}; return junta(fs, p0123, 4, d, 16, 4, 0, -1);
}
long vImageConvert_Planar16UtoRGB16U(const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) {
    (void)flags; const vb_t *fs[3] = {r, g, b}; return junta(fs, p012, 3, d, 6, 2, 0, -1);
}
long vImageConvert_PlanarFtoRGBFFF(const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) {
    (void)flags; const vb_t *fs[3] = {r, g, b}; return junta(fs, p012, 3, d, 12, 4, 0, -1);
}
long vImageConvert_Planar8toRGB888(const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) {
    (void)flags; const vb_t *fs[3] = {r, g, b}; return junta(fs, p012, 3, d, 3, 1, 0, -1);
}
long vImageConvert_Planar8ToBGRX8888(const vb_t *b, const vb_t *g, const vb_t *r, uint8_t a, const vb_t *d, unsigned flags) {
    (void)flags; const vb_t *fs[4] = {b, g, r, 0}; return junta(fs, p0123, 4, d, 4, 1, &a, 3);
}
long vImageConvert_Planar8ToXRGB8888(uint8_t a, const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) {
    (void)flags; const vb_t *fs[4] = {0, r, g, b}; return junta(fs, p0123, 4, d, 4, 1, &a, 0);
}
long vImageConvert_PlanarFToBGRXFFFF(const vb_t *b, const vb_t *g, const vb_t *r, float a, const vb_t *d, unsigned flags) {
    (void)flags; const vb_t *fs[4] = {b, g, r, 0}; return junta(fs, p0123, 4, d, 16, 4, &a, 3);
}
long vImageConvert_PlanarFToXRGBFFFF(float a, const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) {
    (void)flags; const vb_t *fs[4] = {0, r, g, b}; return junta(fs, p0123, 4, d, 16, 4, &a, 0);
}
/* remove o quarto canal (posição sk) de pixels de 4 canais de cs bytes, na ordem de saída ord */
static long tira4(const vb_t *s, const vb_t *d, int cs, const int *ord) {
    long e = chk_sd(s, d);
    if (e) return e;
    uint8_t t[16];
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            memcpy(t, LINHA(s, y) + x * 4u * (unsigned)cs, 4u * (unsigned)cs);
            uint8_t *o = LINHA(d, y) + x * 3u * (unsigned)cs;
            for (int i = 0; i < 3; i++) memcpy(o + i * cs, t + ord[i] * cs, (size_t)cs);
        }
    return V_OK;
}
static const int o_210[3] = {2, 1, 0};
long vImageConvert_BGRA16UtoRGB16U(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return tira4(s, d, 2, o_210); }
long vImageConvert_RGBA16UtoRGB16U(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return tira4(s, d, 2, p012); }
long vImageConvert_BGRAFFFFtoRGBFFF(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return tira4(s, d, 4, o_210); }
long vImageConvert_RGBAFFFFtoRGBFFF(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return tira4(s, d, 4, p012); }

/* ---- RGB16U/RGBFFF + alfa -> 4 canais; posição do alfa e ordem RGB por tabela */
static long rgb_mais_alfa16(const vb_t *s, const vb_t *as, uint16_t alpha, const vb_t *d, int pre, const int *pos /* A,R,G,B */) {
    long e = chk_sd(s, d);
    if (e) return e;
    if (as) { e = chk_sd(as, d); if (e) return e; }
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            const uint16_t *p = PX16(s, x * 3, y);
            uint32_t a = as ? PX16(as, x, y)[0] : alpha, c[3] = {p[0], p[1], p[2]};
            uint16_t *o = PX16(d, x * 4, y);
            if (pre) for (int i = 0; i < 3; i++) c[i] = (a * c[i] + 32767u) / 65535u;
            o[pos[0]] = (uint16_t)a; o[pos[1]] = (uint16_t)c[0]; o[pos[2]] = (uint16_t)c[1]; o[pos[3]] = (uint16_t)c[2];
        }
    return V_OK;
}
static const int q_argb[4] = {0, 1, 2, 3}, q_rgba[4] = {3, 0, 1, 2}, q_bgra[4] = {3, 2, 1, 0};
long vImageConvert_RGB16UtoARGB16U(const vb_t *s, const vb_t *as, uint16_t a, const vb_t *d, _Bool pre, unsigned flags) { (void)flags; return rgb_mais_alfa16(s, as, a, d, pre, q_argb); }
long vImageConvert_RGB16UtoRGBA16U(const vb_t *s, const vb_t *as, uint16_t a, const vb_t *d, _Bool pre, unsigned flags) { (void)flags; return rgb_mais_alfa16(s, as, a, d, pre, q_rgba); }
long vImageConvert_RGB16UtoBGRA16U(const vb_t *s, const vb_t *as, uint16_t a, const vb_t *d, _Bool pre, unsigned flags) { (void)flags; return rgb_mais_alfa16(s, as, a, d, pre, q_bgra); }
static long rgb_mais_alfaF(const vb_t *s, const vb_t *as, float alpha, const vb_t *d, int pre, const int *pos) {
    long e = chk_sd(s, d);
    if (e) return e;
    if (as) { e = chk_sd(as, d); if (e) return e; }
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            const float *p = PXF(s, x * 3, y);
            float a = as ? PXF(as, x, y)[0] : alpha, c[3] = {p[0], p[1], p[2]};
            float *o = PXF(d, x * 4, y);
            if (pre) for (int i = 0; i < 3; i++) c[i] *= a;
            o[pos[0]] = a; o[pos[1]] = c[0]; o[pos[2]] = c[1]; o[pos[3]] = c[2];
        }
    return V_OK;
}
long vImageConvert_RGBFFFtoARGBFFFF(const vb_t *s, const vb_t *as, float a, const vb_t *d, _Bool pre, unsigned flags) { (void)flags; return rgb_mais_alfaF(s, as, a, d, pre, q_argb); }
long vImageConvert_RGBFFFtoRGBAFFFF(const vb_t *s, const vb_t *as, float a, const vb_t *d, _Bool pre, unsigned flags) { (void)flags; return rgb_mais_alfaF(s, as, a, d, pre, q_rgba); }
long vImageConvert_RGBFFFtoBGRAFFFF(const vb_t *s, const vb_t *as, float a, const vb_t *d, _Bool pre, unsigned flags) { (void)flags; return rgb_mais_alfaF(s, as, a, d, pre, q_bgra); }

/* ---- 8 bits <-> float com faixa [min, max] por canal */
static inline float u8f(uint8_t v, float mx, float mn) { return (mx - mn) * (float)v / 255.0f + mn; }
static inline uint8_t fu8(float v, float mx, float mn) {
    float q = (v - mn) * 255.0f / (mx - mn);
    if (!(q > 0)) return 0;
    if (q >= 255) return 255;
    return (uint8_t)rint_l(q);
}
long vImageConvert_ARGB8888toPlanarF(const vb_t *s, const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, const float mx[4], const float mn[4], unsigned flags) {
    (void)flags;
    const vb_t *ds[4] = {a, r, g, b};
    for (int i = 0; i < 4; i++) { long e = chk_sd(s, ds[i]); if (e) return e; }
    for (unsigned long y = 0; y < a->height; y++)
        for (unsigned long x = 0; x < a->width; x++) {
            const uint8_t *p = PX8(s, x * 4, y);
            for (int i = 0; i < 4; i++) *PXF(ds[i], x, y) = u8f(p[i], mx[i], mn[i]);
        }
    return V_OK;
}
long vImageConvert_ARGBFFFFtoPlanar8(const vb_t *s, const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, const float mx[4], const float mn[4], unsigned flags) {
    (void)flags;
    const vb_t *ds[4] = {a, r, g, b};
    for (int i = 0; i < 4; i++) { long e = chk_sd(s, ds[i]); if (e) return e; }
    for (unsigned long y = 0; y < a->height; y++)
        for (unsigned long x = 0; x < a->width; x++) {
            const float *p = PXF(s, x * 4, y);
            for (int i = 0; i < 4; i++) *PX8(ds[i], x, y) = fu8(p[i], mx[i], mn[i]);
        }
    return V_OK;
}
/* planos de 8 bits (ou constante float) -> 4 canais float; canal i do pixel vem de fs[i] */
static long p8_ffff(const vb_t *const *fs, float cst, int pc, const vb_t *d, const float mx[4], const float mn[4]) {
    if (!vb_ok(d)) return V_NULL;
    for (int i = 0; i < 4; i++) {
        if (i == pc) continue;
        if (!vb_ok(fs[i])) return V_NULL;
        if (fs[i]->height < d->height || fs[i]->width < d->width) return V_ROI;
    }
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            float *o = PXF(d, x * 4, y);
            for (int i = 0; i < 4; i++) o[i] = i == pc ? cst : u8f(*PX8(fs[i], x, y), mx[i], mn[i]);
        }
    return V_OK;
}
long vImageConvert_Planar8ToARGBFFFF(const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, const float mx[4], const float mn[4], unsigned flags) {
    (void)flags; const vb_t *fs[4] = {a, r, g, b}; return p8_ffff(fs, 0, -1, d, mx, mn);
}
long vImageConvert_Planar8ToXRGBFFFF(float a, const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, const float mx[4], const float mn[4], unsigned flags) {
    (void)flags; const vb_t *fs[4] = {0, r, g, b}; return p8_ffff(fs, a, 0, d, mx, mn);
}
long vImageConvert_Planar8ToBGRXFFFF(const vb_t *b, const vb_t *g, const vb_t *r, float a, const vb_t *d, const float mx[4], const float mn[4], unsigned flags) {
    (void)flags; const vb_t *fs[4] = {b, g, r, 0}; return p8_ffff(fs, a, 3, d, mx, mn);
}
/* planos float (ou constante de 8 bits) -> 4 canais de 8 bits */
static long pf_8888(const vb_t *const *fs, uint8_t cst, int pc, const vb_t *d, const float mx[4], const float mn[4]) {
    if (!vb_ok(d)) return V_NULL;
    for (int i = 0; i < 4; i++) {
        if (i == pc) continue;
        if (!vb_ok(fs[i])) return V_NULL;
        if (fs[i]->height < d->height || fs[i]->width < d->width) return V_ROI;
    }
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            uint8_t *o = PX8(d, x * 4, y);
            for (int i = 0; i < 4; i++) {
                if (i == pc) { o[i] = cst; continue; }
                float v = *PXF(fs[i], x, y);
                if (v > mx[i]) v = mx[i];
                if (v < mn[i]) v = mn[i];
                o[i] = fu8(v, mx[i], mn[i]);
            }
        }
    return V_OK;
}
long vImageConvert_PlanarFToARGB8888(const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, const float mx[4], const float mn[4], unsigned flags) {
    (void)flags; const vb_t *fs[4] = {a, r, g, b}; return pf_8888(fs, 0, -1, d, mx, mn);
}
long vImageConvert_PlanarFToXRGB8888(uint8_t a, const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, const float mx[4], const float mn[4], unsigned flags) {
    (void)flags; const vb_t *fs[4] = {0, r, g, b}; return pf_8888(fs, a, 0, d, mx, mn);
}
long vImageConvert_PlanarFToBGRX8888(const vb_t *b, const vb_t *g, const vb_t *r, uint8_t a, const vb_t *d, const float mx[4], const float mn[4], unsigned flags) {
    (void)flags; const vb_t *fs[4] = {b, g, r, 0}; return pf_8888(fs, a, 3, d, mx, mn);
}

/* ---- 16Q12 */
long vImageConvert_ARGB8888toPlanar16Q12(const vb_t *s, const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, unsigned flags) {
    (void)flags;
    const vb_t *ds[4] = {a, r, g, b};
    for (int i = 0; i < 4; i++) { long e = chk_sd(s, ds[i]); if (e) return e; }
    for (unsigned long y = 0; y < a->height; y++)
        for (unsigned long x = 0; x < a->width; x++) {
            const uint8_t *p = PX8(s, x * 4, y);
            for (int i = 0; i < 4; i++) PX16(ds[i], x, y)[0] = (uint16_t)u8_q12(p[i]);
        }
    return V_OK;
}
long vImageConvert_RGB888toPlanar16Q12(const vb_t *s, const vb_t *r, const vb_t *g, const vb_t *b, unsigned flags) {
    (void)flags;
    const vb_t *ds[3] = {r, g, b};
    for (int i = 0; i < 3; i++) { long e = chk_sd(s, ds[i]); if (e) return e; }
    for (unsigned long y = 0; y < r->height; y++)
        for (unsigned long x = 0; x < r->width; x++) {
            const uint8_t *p = PX8(s, x * 3, y);
            for (int i = 0; i < 3; i++) PX16(ds[i], x, y)[0] = (uint16_t)u8_q12(p[i]);
        }
    return V_OK;
}
/* n planos 16Q12 -> pixels de n canais em 8 bits (modo 0) ou meia precisão (modo 1) */
static long q12_junta(const vb_t *const *fs, int n, const vb_t *d, int meia) {
    long e = chk_n(d, fs, n);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++)
            for (int i = 0; i < n; i++) {
                int16_t v = (int16_t)PX16(fs[i], x, y)[0];
                if (meia) PX16(d, x * (unsigned)n + (unsigned)i, y)[0] = f2h((float)v / 4096.0f);
                else *PX8(d, x * (unsigned)n + (unsigned)i, y) = q12_8(v);
            }
    return V_OK;
}
long vImageConvert_Planar16Q12toARGB8888(const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) { (void)flags; const vb_t *fs[4] = {a, r, g, b}; return q12_junta(fs, 4, d, 0); }
long vImageConvert_Planar16Q12toRGB888(const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) { (void)flags; const vb_t *fs[3] = {r, g, b}; return q12_junta(fs, 3, d, 0); }
long vImageConvert_Planar16Q12toARGB16F(const vb_t *a, const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) { (void)flags; const vb_t *fs[4] = {a, r, g, b}; return q12_junta(fs, 4, d, 1); }
long vImageConvert_Planar16Q12toRGB16F(const vb_t *r, const vb_t *g, const vb_t *b, const vb_t *d, unsigned flags) { (void)flags; const vb_t *fs[3] = {r, g, b}; return q12_junta(fs, 3, d, 1); }

/* ---- 8 bits <-> 16U com permutação e máscara de fundo */
long vImageConvert_ARGB8888ToARGB16U(const vb_t *s, const vb_t *d, const uint8_t map[4], uint8_t mask, const uint16_t bg[4], unsigned flags) {
    (void)flags;
    long e = chk_sd(s, d);
    if (e) return e;
    if (!map || !bg) return V_NULL;
    for (int i = 0; i < 4; i++) if (map[i] > 3) return V_PARAM;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            const uint8_t *p = PX8(s, x * 4, y);
            uint16_t r[4];
            for (int i = 0; i < 4; i++) r[i] = (mask & (8 >> i)) ? bg[i] : (uint16_t)((p[map[i]] * 65535u + 127u) / 255u);
            memcpy(PX16(d, x * 4, y), r, 8);
        }
    return V_OK;
}
long vImageConvert_ARGB8888ToRGB16U(const vb_t *s, const vb_t *d, const uint8_t map[3], uint8_t mask, const uint16_t bg[3], unsigned flags) {
    (void)flags;
    long e = chk_sd(s, d);
    if (e) return e;
    if (!map || !bg) return V_NULL;
    for (int i = 0; i < 3; i++) if (map[i] > 3) return V_PARAM;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            const uint8_t *p = PX8(s, x * 4, y);
            uint16_t r[3];
            for (int i = 0; i < 3; i++) r[i] = (mask & (4 >> i)) ? bg[i] : (uint16_t)((p[map[i]] * 65535u + 127u) / 255u);
            memcpy(PX16(d, x * 3, y), r, 6);
        }
    return V_OK;
}
long vImageConvert_RGB16UToARGB8888(const vb_t *s, const vb_t *d, const uint8_t map[4], uint8_t mask, const uint8_t bg[4], unsigned flags) {
    (void)flags;
    long e = chk_sd(s, d);
    if (e) return e;
    if (!map || !bg) return V_NULL;
    for (int i = 0; i < 4; i++) if (map[i] > 3) return V_PARAM;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            const uint16_t *p = PX16(s, x * 3, y);
            /* o pixel de 16 bits tem só RGB: o índice 0 do mapa é um alfa opaco */
            uint8_t c[4] = {255, (uint8_t)((p[0] * 255u + 32767u) / 65535u), (uint8_t)((p[1] * 255u + 32767u) / 65535u), (uint8_t)((p[2] * 255u + 32767u) / 65535u)};
            uint8_t *o = PX8(d, x * 4, y), r[4];
            for (int i = 0; i < 4; i++) r[i] = (mask & (8 >> i)) ? bg[i] : c[map[i]];
            memcpy(o, r, 4);
        }
    return V_OK;
}

/* ---- conversões com pontilhado para 8 bits */
long vImageConvert_ARGB16UtoARGB8888_dithered(const vb_t *s, const vb_t *d, int dit, const uint8_t map[4], unsigned flags) {
    (void)flags;
    if (!dit_ok(dit, 0, 2)) return V_PARAM;
    long e = chk_sd(s, d);
    if (e) return e;
    uint8_t m[4] = {0, 1, 2, 3};
    if (map) for (int i = 0; i < 4; i++) { if (map[i] > 3) return V_PARAM; m[i] = map[i]; }
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            const uint16_t *p = PX16(s, x * 4, y);
            uint8_t r[4];
            for (int i = 0; i < 4; i++) r[i] = dit ? (uint8_t)quant(p[m[i]], 65535, 255, dit, x, y) : (uint8_t)((p[m[i]] * 255u + 32767u) / 65535u);
            memcpy(PX8(d, x * 4, y), r, 4);
        }
    return V_OK;
}
long vImageConvert_Planar16UtoPlanar8_dithered(const vb_t *s, const vb_t *d, int dit, unsigned flags) {
    (void)flags;
    if (!dit_ok(dit, 0, 2)) return V_PARAM;
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            unsigned v = PX16(s, x, y)[0];
            *PX8(d, x, y) = dit ? (uint8_t)quant(v, 65535, 255, dit, x, y) : (uint8_t)((v * 255u + 32767u) / 65535u);
        }
    return V_OK;
}
long vImageConvert_RGB16UtoRGB888_dithered(const vb_t *s, const vb_t *d, int dit, unsigned flags) {
    (void)flags;
    if (!dit_ok(dit, 0, 2)) return V_PARAM;
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++)
            for (int c = 0; c < 3; c++) {
                unsigned v = PX16(s, x * 3 + (unsigned)c, y)[0];
                *PX8(d, x * 3 + (unsigned)c, y) = dit ? (uint8_t)quant(v, 65535, 255, dit, x, y) : (uint8_t)((v * 255u + 32767u) / 65535u);
            }
    return V_OK;
}
static inline uint8_t fq8(float v, float mx, float mn, int dit, unsigned long x, unsigned long y) {
    float q = (v - mn) * 255.0f / (mx - mn);
    if (!(q == q)) return 0;
    double r = q + ruido(dit, x, y);
    if (r <= 0) return 0;
    if (r >= 255) return 255;
    return (uint8_t)rint_l(r);
}
long vImageConvert_PlanarFtoPlanar8_dithered(const vb_t *s, const vb_t *d, float mx, float mn, int dit, unsigned flags) {
    (void)flags;
    if (!dit_ok(dit, 0, 2)) return V_PARAM;
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) *PX8(d, x, y) = fq8(*PXF(s, x, y), mx, mn, dit, x, y);
    return V_OK;
}
long vImageConvert_ARGBFFFFtoARGB8888_dithered(const vb_t *s, const vb_t *d, const float mx[4], const float mn[4], int dit, const uint8_t map[4], unsigned flags) {
    (void)flags;
    if (!dit_ok(dit, 0, 2)) return V_PARAM;
    long e = chk_sd(s, d);
    if (e) return e;
    uint8_t m[4] = {0, 1, 2, 3};
    if (map) for (int i = 0; i < 4; i++) { if (map[i] > 3) return V_PARAM; m[i] = map[i]; }
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            const float *p = PXF(s, x * 4, y);
            uint8_t r[4];
            for (int i = 0; i < 4; i++) r[i] = fq8(p[m[i]], mx[m[i]], mn[m[i]], dit, x, y);
            memcpy(PX8(d, x * 4, y), r, 4);
        }
    return V_OK;
}
long vImageConvert_RGBFFFtoRGB888_dithered(const vb_t *s, const vb_t *d, const float mx[3], const float mn[3], int dit, unsigned flags) {
    (void)flags;
    if (!dit_ok(dit, 0, 2)) return V_PARAM;
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++)
            for (int c = 0; c < 3; c++) *PX8(d, x * 3 + (unsigned)c, y) = fq8(*PXF(s, x * 3 + (unsigned)c, y), mx[c], mn[c], dit, x, y);
    return V_OK;
}

/* ================================================================ 1, 2 e 4 bits (bit mais significativo primeiro) */
static inline unsigned le_bits(const vb_t *s, unsigned long x, unsigned long y, int bits) {
    unsigned long bit = x * (unsigned)bits;
    uint8_t b = LINHA(s, y)[bit / 8];
    return (b >> (8 - bits - (int)(bit % 8))) & ((1u << bits) - 1);
}
static inline void poe_bits(const vb_t *d, unsigned long x, unsigned long y, int bits, unsigned v) {
    unsigned long bit = x * (unsigned)bits;
    uint8_t *p = LINHA(d, y) + bit / 8;
    int sh = 8 - bits - (int)(bit % 8);
    unsigned m = ((1u << bits) - 1) << sh;
    *p = (uint8_t)((*p & ~m) | ((v << sh) & m));
}
static long idx_p8(const vb_t *s, const vb_t *d, const uint8_t *cores, int bits) {
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            unsigned v = le_bits(s, x, y, bits);
            *PX8(d, x, y) = cores ? cores[v] : (uint8_t)(v * 255u / ((1u << bits) - 1));
        }
    return V_OK;
}
long vImageConvert_Indexed1toPlanar8(const vb_t *s, const vb_t *d, const uint8_t c[2], unsigned flags) { (void)flags; return idx_p8(s, d, c, 1); }
long vImageConvert_Indexed2toPlanar8(const vb_t *s, const vb_t *d, const uint8_t c[4], unsigned flags) { (void)flags; return idx_p8(s, d, c, 2); }
long vImageConvert_Indexed4toPlanar8(const vb_t *s, const vb_t *d, const uint8_t c[16], unsigned flags) { (void)flags; return idx_p8(s, d, c, 4); }
long vImageConvert_Planar1toPlanar8(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return idx_p8(s, d, 0, 1); }
long vImageConvert_Planar2toPlanar8(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return idx_p8(s, d, 0, 2); }
long vImageConvert_Planar4toPlanar8(const vb_t *s, const vb_t *d, unsigned flags) { (void)flags; return idx_p8(s, d, 0, 4); }
/* planar 8 -> N bits: o valor (ou a cor da paleta) mais próximo. Pontilhado: ordenado (1, 2), Floyd-Steinberg (3) e
   Atkinson (4) com difusão do erro na própria linha e nas duas seguintes */
static inline unsigned perto(double v, const uint8_t *cores, unsigned n, unsigned vmax, double *saida) {
    unsigned q;
    if (!cores) {
        long r = (long)floor(v * vmax / 255.0 + 0.5);
        q = (unsigned)(r < 0 ? 0 : r > (long)vmax ? (long)vmax : r);
        *saida = q * 255.0 / vmax;
    } else {
        double melhor = 1e18; q = 0;
        for (unsigned k = 0; k < n; k++) { double dd = fabs(v - cores[k]); if (dd < melhor) { melhor = dd; q = k; } }
        *saida = cores[q];
    }
    return q;
}
static long p8_idx(const vb_t *s, const vb_t *d, const uint8_t *cores, int bits, int dit, unsigned flags) {
    if (flags & F_TEMP) return 0;
    long e = chk_sd(s, d);
    if (e) return e;
    if (!dit_ok(dit, 0, 4)) return V_PARAM;
    unsigned n = 1u << bits, vmax = n - 1;
    int m = metodo(dit);
    unsigned long w = d->width;
    float *err = 0;
    if (m >= 3) { err = (float *)calloc(3 * (w + 4), sizeof(float)); if (!err) return V_NOMEM; }
    for (unsigned long y = 0; y < d->height; y++) {
        float *e0 = err ? err + ((y % 3) * (w + 4)) + 2 : 0, *e1 = err ? err + (((y + 1) % 3) * (w + 4)) + 2 : 0,
              *e2 = err ? err + (((y + 2) % 3) * (w + 4)) + 2 : 0;
        for (unsigned long x = 0; x < w; x++) {
            double v = *PX8(s, x, y), out;
            if (m == 1 || m == 2) v += ruido(dit, x, y) * (255.0 / vmax);
            if (err) v += e0[x];
            unsigned q = perto(v, cores, n, vmax, &out);
            if (err) {
                float de = (float)(v - out);
                if (m == 3) { e0[x + 1] += de * 7 / 16; e1[(long)x - 1] += de * 3 / 16; e1[x] += de * 5 / 16; e1[x + 1] += de / 16; }
                else { float a = de / 8; e0[x + 1] += a; e0[x + 2] += a; e1[(long)x - 1] += a; e1[x] += a; e1[x + 1] += a; e2[x] += a; }
            }
            poe_bits(d, x, y, bits, q);
        }
        if (err) for (long i = -2; i < (long)w + 2; i++) e0[i] = 0;
    }
    free(err);
    return V_OK;
}
long vImageConvert_Planar8toIndexed1(const vb_t *s, const vb_t *d, void *tmp, uint8_t c[2], int dit, unsigned flags) { (void)tmp; if (!c) return V_NULL; return p8_idx(s, d, c, 1, dit, flags); }
long vImageConvert_Planar8toIndexed2(const vb_t *s, const vb_t *d, void *tmp, uint8_t c[4], int dit, unsigned flags) { (void)tmp; if (!c) return V_NULL; return p8_idx(s, d, c, 2, dit, flags); }
long vImageConvert_Planar8toIndexed4(const vb_t *s, const vb_t *d, void *tmp, uint8_t c[16], int dit, unsigned flags) { (void)tmp; if (!c) return V_NULL; return p8_idx(s, d, c, 4, dit, flags); }
long vImageConvert_Planar8toPlanar1(const vb_t *s, const vb_t *d, void *tmp, int dit, unsigned flags) { (void)tmp; return p8_idx(s, d, 0, 1, dit, flags); }
long vImageConvert_Planar8toPlanar2(const vb_t *s, const vb_t *d, void *tmp, int dit, unsigned flags) { (void)tmp; return p8_idx(s, d, 0, 2, dit, flags); }
long vImageConvert_Planar8toPlanar4(const vb_t *s, const vb_t *d, void *tmp, int dit, unsigned flags) { (void)tmp; return p8_idx(s, d, 0, 4, dit, flags); }

/* ================================================================ chunky <-> planar */
static long chunky_planar(const void *const *src, const vb_t *const *dst, unsigned n, size_t stride, unsigned long w, unsigned long h,
                          size_t rb, int cs) {
    if (!src || !dst) return V_NULL;
    for (unsigned c = 0; c < n; c++) {
        if (!src[c] || !vb_ok(dst[c])) return V_NULL;
        if (dst[c]->width > w || dst[c]->height > h) return V_ROI;
    }
    for (unsigned c = 0; c < n; c++)
        for (unsigned long y = 0; y < dst[c]->height; y++)
            for (unsigned long x = 0; x < dst[c]->width; x++)
                memcpy(LINHA(dst[c], y) + x * (unsigned)cs, (const uint8_t *)src[c] + y * rb + x * stride, (size_t)cs);
    return V_OK;
}
static long planar_chunky(const vb_t *const *src, void *const *dst, unsigned n, size_t stride, unsigned long w, unsigned long h,
                          size_t rb, int cs) {
    if (!src || !dst) return V_NULL;
    for (unsigned c = 0; c < n; c++) {
        if (!dst[c] || !vb_ok(src[c])) return V_NULL;
        if (src[c]->width < w || src[c]->height < h) return V_ROI;
    }
    for (unsigned c = 0; c < n; c++)
        for (unsigned long y = 0; y < h; y++)
            for (unsigned long x = 0; x < w; x++)
                memcpy((uint8_t *)dst[c] + y * rb + x * stride, LINHA(src[c], y) + x * (unsigned)cs, (size_t)cs);
    return V_OK;
}
long vImageConvert_ChunkyToPlanar8(const void *src[], const vb_t *dst[], unsigned n, size_t stride, unsigned long w, unsigned long h, size_t rb, unsigned flags) {
    (void)flags; return chunky_planar(src, dst, n, stride, w, h, rb, 1);
}
long vImageConvert_ChunkyToPlanarF(const void *src[], const vb_t *dst[], unsigned n, size_t stride, unsigned long w, unsigned long h, size_t rb, unsigned flags) {
    (void)flags; return chunky_planar(src, dst, n, stride, w, h, rb, 4);
}
long vImageConvert_PlanarToChunky8(const vb_t *src[], void *dst[], unsigned n, size_t stride, unsigned long w, unsigned long h, size_t rb, unsigned flags) {
    (void)flags; return planar_chunky(src, dst, n, stride, w, h, rb, 1);
}
long vImageConvert_PlanarToChunkyF(const vb_t *src[], void *dst[], unsigned n, size_t stride, unsigned long w, unsigned long h, size_t rb, unsigned flags) {
    (void)flags; return planar_chunky(src, dst, n, stride, w, h, rb, 4);
}
