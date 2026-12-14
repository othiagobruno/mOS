/*
 * mOS — vImage (onda 13): pixels de 10 bits por canal em 32 bits (Conversion.h).
 *   XRGB2101010 e ARGB2101010: palavra de 32 bits na ordem do host, R nos bits 29..20, G em 19..10, B em 9..0 e o
 *   alfa de 2 bits em 31..30 (zero no XRGB); RGBA1010102: palavra big-endian com R em 31..22, G em 21..12, B em 11..2
 *   e o alfa em 1..0. Faixa [RangeMin, RangeMax] para vídeo (64..940) ou cheia (0..1023).
 *   As fórmulas inteiras seguem as do cabeçalho; a divisão de valores abaixo de RangeMin arredonda para baixo,
 *   como o macOS medido. Teste de host contra o Accelerate do macOS: onda13 g08 (v10_host). Código original do mOS (MIT).
 */
#include "vimage_onda13_comum.h"

enum { L_XRGB = 0, L_ARGB = 1, L_RGBA = 2 };
static inline uint32_t bswap32_(uint32_t v) { return v >> 24 | (v >> 8 & 0xff00) | (v << 8 & 0xff0000) | v << 24; }
static inline void desempacota(uint32_t v, int lay, int32_t c[4]) {
    if (lay == L_RGBA) { v = bswap32_(v); c[0] = (int32_t)(v & 3); c[1] = (int32_t)(v >> 22 & 0x3ff); c[2] = (int32_t)(v >> 12 & 0x3ff); c[3] = (int32_t)(v >> 2 & 0x3ff); }
    else { c[0] = (int32_t)(v >> 30); c[1] = (int32_t)(v >> 20 & 0x3ff); c[2] = (int32_t)(v >> 10 & 0x3ff); c[3] = (int32_t)(v & 0x3ff); }
}
static inline uint32_t empacota(int lay, int32_t a, int32_t r, int32_t g, int32_t b) {
    uint32_t A = (uint32_t)a & 3, R = (uint32_t)r & 0x3ff, G = (uint32_t)g & 0x3ff, B = (uint32_t)b & 0x3ff;
    if (lay == L_RGBA) return bswap32_(R << 22 | G << 12 | B << 2 | A);
    if (lay == L_XRGB) A = 0;
    return A << 30 | R << 20 | G << 10 | B;
}
static inline long clampl(long v, long lo, long hi) { return v < lo ? lo : v > hi ? hi : v; }
static int mapa(const uint8_t *m, uint8_t out[4]) {
    for (int i = 0; i < 4; i++) { out[i] = m ? m[i] : (uint8_t)i; if (out[i] > 3) return 0; }
    return 1;
}
/* validação da faixa como o macOS medido: 0 = estrita (0 <= min < max <= 1023); 1 = RGBA1010102 de/para 8 bits
   (min < max, max > 0, min < 1023); 2 = 16Q12 para 10 bits e RGBA1010102 para 16Q12 (só min < max) */
static inline int faixa_ok(int32_t mn, int32_t mx, int modo) {
    if (mn >= mx) return 0;
    if (modo == 2) return 1;
    if (modo == 1) return mx > 0 && mn < 1023;
    return mn >= 0 && mx <= 1023;
}

/* ---------------------------------------------------------------- para 10 bits */
/* tipo da origem: 0 = 8 bits, 1 = 16U, 2 = 16Q12, 3 = float */
static long para10(const vb_t *s, const vb_t *d, int tipo, int lay, int32_t rmin, int32_t rmax, int32_t vmin, int32_t vmax,
                   const uint8_t *pm, unsigned flags) {
    int modo = tipo == 2 ? 2 : (tipo == 0 && lay == L_RGBA) ? 1 : 0;
    (void)flags;
    long e = chk_sd(s, d);
    if (e) return e;
    uint8_t m[4];
    if (!faixa_ok(rmin, rmax, modo) || !mapa(pm, m)) return V_PARAM;
    if (tipo == 2 && vmin >= vmax) return V_PARAM;
    long r10 = rmax - rmin;
    for (unsigned long y = 0; y < d->height; y++) {
        uint32_t *o = (uint32_t *)LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) {
            long c[4], a2;
            if (tipo == 0) {
                const uint8_t *p = LINHA(s, y) + x * 4;
                for (int i = 1; i < 4; i++) c[i] = (p[m[i]] * r10 + 127) / 255 + rmin;
                a2 = (p[m[0]] * 3 + 127) / 255;
            } else if (tipo == 1) {
                const uint16_t *p = (const uint16_t *)LINHA(s, y) + x * 4;
                for (int i = 1; i < 4; i++) c[i] = ((long)p[m[i]] * r10 + 32767) / 65535 + rmin;
                a2 = ((long)p[m[0]] * 3 + 32767) / 65535;
            } else if (tipo == 2) {
                const int16_t *p = (const int16_t *)LINHA(s, y) + x * 4;
                for (int i = 1; i < 4; i++) c[i] = clampl((((long)p[m[i]] * r10 + 2048) >> 12) + rmin, vmin, vmax);
                a2 = clampl(((long)p[m[0]] * 3 + 2048) >> 12, 0, 3);
            } else {
                const float *p = (const float *)LINHA(s, y) + x * 4;
                for (int i = 1; i < 4; i++) c[i] = rint_l((double)(clampf_(p[m[i]], 0, 1) * (float)r10)) + rmin;
                a2 = rint_l((double)(clampf_(p[m[0]], 0, 1) * 3.0f));
            }
            o[x] = empacota(lay, (int32_t)a2, (int32_t)c[1], (int32_t)c[2], (int32_t)c[3]);
        }
    }
    return V_OK;
}
#define PARA10(NOME, TIPO, LAY)                                                                                        \
    long NOME(const vb_t *s, const vb_t *d, int32_t mn, int32_t mx, const uint8_t pm[4], unsigned flags) {             \
        return para10(s, d, TIPO, LAY, mn, mx, 0, 1023, pm, flags);                                                    \
    }
PARA10(vImageConvert_ARGB8888ToARGB2101010, 0, L_ARGB)
PARA10(vImageConvert_ARGB8888ToXRGB2101010, 0, L_XRGB)
PARA10(vImageConvert_ARGB8888ToRGBA1010102, 0, L_RGBA)
PARA10(vImageConvert_ARGB16UToARGB2101010, 1, L_ARGB)
PARA10(vImageConvert_ARGB16UToXRGB2101010, 1, L_XRGB)
PARA10(vImageConvert_ARGB16UToRGBA1010102, 1, L_RGBA)
PARA10(vImageConvert_ARGBFFFFToARGB2101010, 3, L_ARGB)
PARA10(vImageConvert_ARGBFFFFToXRGB2101010, 3, L_XRGB)
#define PARA10Q(NOME, LAY)                                                                                             \
    long NOME(const vb_t *s, const vb_t *d, int32_t rmn, int32_t rmx, int32_t mn, int32_t mx, const uint8_t pm[4],     \
              unsigned flags) {                                                                                        \
        return para10(s, d, 2, LAY, rmn, rmx, mn, mx, pm, flags);                                                      \
    }
PARA10Q(vImageConvert_ARGB16Q12ToARGB2101010, L_ARGB)
PARA10Q(vImageConvert_ARGB16Q12ToXRGB2101010, L_XRGB)
PARA10Q(vImageConvert_ARGB16Q12ToRGBA1010102, L_RGBA)

/* ---------------------------------------------------------------- de 10 bits */
/* tipo do destino: 0 = 8 bits, 1 = 16U, 2 = 16Q12, 3 = float, 4 = meia precisão; alfa_x usado no XRGB */
static long de10(const vb_t *s, const vb_t *d, int tipo, int lay, double alfa_x, int32_t rmin, int32_t rmax, const uint8_t *pm,
                 unsigned flags) {
    long e = chk_sd(s, d);
    if (e) return e;
    uint8_t m[4];
    int modo = lay == L_RGBA ? (tipo == 0 ? 1 : tipo == 2 ? 2 : 0) : 0;
    if (!faixa_ok(rmin, rmax, modo) || !mapa(pm, m)) return V_PARAM;
    long r10 = rmax - rmin;
    /* multiplicação em ponto fixo, como o macOS: 8 bits e 16Q12 com 15 bits de fração (fator arredondado),
       16U com 14 bits (fator arredondado para cima); o 16Q12 satura em int16 como diz o cabeçalho */
    long long fat8 = (255LL * 32768 + r10 / 2) / r10, fat16 = (65535LL * 16384 + r10 - 1) / r10, fatq = (4096LL * 32768 + r10 / 2) / r10;
    int prende = !(flags & F_NAOCLIP);
    for (unsigned long y = 0; y < d->height; y++) {
        const uint32_t *in = (const uint32_t *)LINHA(s, y);
        for (unsigned long x = 0; x < d->width; x++) {
            int32_t c[4];
            desempacota(in[x], lay, c);
            if (tipo <= 2) {
                long v[4];
                for (int i = 1; i < 4; i++) {
                    long long dlt = c[i] - rmin;
                    if (tipo == 0) v[i] = clampl((long)((dlt * fat8 + 16384) >> 15), 0, 255);
                    else if (tipo == 1) v[i] = clampl((long)((dlt * fat16 + 8192) >> 14), 0, 65535);
                    else v[i] = clampl((long)((dlt * fatq + 16384) >> 15), -32768, 32767);
                }
                if (lay == L_XRGB) v[0] = (long)alfa_x;
                else v[0] = tipo == 0 ? c[0] * 85 : tipo == 1 ? c[0] * 21845 : (c[0] * 4096 + 1) / 3;
                for (int i = 0; i < 4; i++) {
                    long w = v[m[i]];
                    if (tipo == 0) *PX8(d, x * 4 + (unsigned)i, y) = (uint8_t)w;
                    else PX16(d, x * 4 + (unsigned)i, y)[0] = (uint16_t)w;
                }
            } else {
                float v[4];
                for (int i = 1; i < 4; i++) {
                    float f = (float)(c[i] - rmin) * (1.0f / (float)r10);
                    v[i] = prende ? clampf_(f, 0, 1) : f;
                }
                v[0] = lay == L_XRGB ? (float)alfa_x : (float)c[0] / 3.0f;
                for (int i = 0; i < 4; i++) {
                    if (tipo == 3) PXF(d, x * 4 + (unsigned)i, y)[0] = v[m[i]];
                    else PX16(d, x * 4 + (unsigned)i, y)[0] = f2h(v[m[i]]);
                }
            }
        }
    }
    return V_OK;
}
#define DE10(NOME, TIPO, LAY)                                                                                          \
    long NOME(const vb_t *s, const vb_t *d, int32_t mn, int32_t mx, const uint8_t pm[4], unsigned flags) {             \
        return de10(s, d, TIPO, LAY, 0, mn, mx, pm, flags);                                                            \
    }
DE10(vImageConvert_ARGB2101010ToARGB8888, 0, L_ARGB)
DE10(vImageConvert_ARGB2101010ToARGB16U, 1, L_ARGB)
DE10(vImageConvert_ARGB2101010ToARGB16Q12, 2, L_ARGB)
DE10(vImageConvert_ARGB2101010ToARGBFFFF, 3, L_ARGB)
DE10(vImageConvert_ARGB2101010ToARGB16F, 4, L_ARGB)
DE10(vImageConvert_RGBA1010102ToARGB8888, 0, L_RGBA)
DE10(vImageConvert_RGBA1010102ToARGB16U, 1, L_RGBA)
DE10(vImageConvert_RGBA1010102ToARGB16Q12, 2, L_RGBA)
long vImageConvert_XRGB2101010ToARGB8888(const vb_t *s, uint8_t a, const vb_t *d, int32_t mn, int32_t mx, const uint8_t pm[4], unsigned flags) {
    return de10(s, d, 0, L_XRGB, a, mn, mx, pm, flags);
}
long vImageConvert_XRGB2101010ToARGB16U(const vb_t *s, uint16_t a, const vb_t *d, int32_t mn, int32_t mx, const uint8_t pm[4], unsigned flags) {
    return de10(s, d, 1, L_XRGB, a, mn, mx, pm, flags);
}
long vImageConvert_XRGB2101010ToARGB16Q12(const vb_t *s, int16_t a, const vb_t *d, int32_t mn, int32_t mx, const uint8_t pm[4], unsigned flags) {
    return de10(s, d, 2, L_XRGB, a, mn, mx, pm, flags);
}
long vImageConvert_XRGB2101010ToARGBFFFF(const vb_t *s, float a, const vb_t *d, int32_t mn, int32_t mx, const uint8_t pm[4], unsigned flags) {
    return de10(s, d, 3, L_XRGB, a, mn, mx, pm, flags);
}
long vImageConvert_XRGB2101010ToARGB16F(const vb_t *s, float a, const vb_t *d, int32_t mn, int32_t mx, const uint8_t pm[4], unsigned flags) {
    return de10(s, d, 4, L_XRGB, a, mn, mx, pm, flags);
}
