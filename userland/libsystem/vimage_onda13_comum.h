/*
 * mOS — vImage (onda 13): definições comuns aos arquivos vimage_onda13_*.c. Tudo é static ou static inline:
 * cada arquivo tem a sua cópia e nada aqui vira símbolo exportado.
 * Código original do mOS (MIT).
 */
#ifndef VIMAGE_ONDA13_COMUM_H
#define VIMAGE_ONDA13_COMUM_H
#include <stddef.h>
#include <stdint.h>

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
double floor(double), ceil(double), fabs(double), sqrt(double), pow(double, double), exp(double), log(double),
       cos(double), sin(double), tan(double);
float floorf(float), fabsf(float), sqrtf(float), powf(float, float), expf(float), logf(float);

typedef struct { void *data; unsigned long height, width, rowBytes; } vb_t;

#define V_OK 0
#define V_ROI (-21766)
#define V_KERNEL (-21767)
#define V_EDGE (-21768)
#define V_OFFX (-21769)
#define V_OFFY (-21770)
#define V_NOMEM (-21771)
#define V_NULL (-21772)
#define V_PARAM (-21773)
#define V_TAMANHO (-21774)
#define V_FLAGS (-21775)
#define V_INTERNO (-21776)
#define V_ROWBYTES (-21777)
#define V_FORMATO (-21778)
#define V_FORA (-21780)
#define V_OBJETO (-21781)
#define V_CVFMT (-21782)
#define V_CONV (-21783)

#define F_COPIA 2u          /* kvImageCopyInPlace */
#define F_FUNDO 4u          /* kvImageBackgroundColorFill */
#define F_ESTENDE 8u        /* kvImageEdgeExtend */
#define F_SEMTILE 16u       /* kvImageDoNotTile */
#define F_ALTAQ 32u         /* kvImageHighQualityResampling */
#define F_TRUNCA 64u        /* kvImageTruncateKernel */
#define F_TEMP 128u         /* kvImageGetTempBufferSize */
#define F_SEMALOC 512u      /* kvImageNoAllocate */
#define F_HDR 1024u         /* kvImageHDRContent */
#define F_NAOCLIP 2048u     /* kvImageDoNotClamp */
#define F_LANCZOS5 0u

#define LINHA(b, y) ((uint8_t *)(b)->data + (unsigned long)(y) * (b)->rowBytes)
#define PX8(b, x, y) (LINHA(b, y) + (x))
#define PX16(b, x, y) ((uint16_t *)LINHA(b, y) + (x))
#define PXF(b, x, y) ((float *)LINHA(b, y) + (x))

static inline int vb_ok(const vb_t *b) { return b && b->data; }
static inline long chk_sd(const vb_t *s, const vb_t *d) {
    if (!vb_ok(s) || !vb_ok(d)) return V_NULL;
    if (s->height < d->height || s->width < d->width) return V_ROI;
    return V_OK;
}
/* o destino define a região; todas as fontes precisam cobri-la */
static inline long chk_n(const vb_t *d, const vb_t *const *fs, int n) {
    if (!vb_ok(d)) return V_NULL;
    for (int i = 0; i < n; i++) {
        if (!vb_ok(fs[i])) return V_NULL;
        if (fs[i]->height < d->height || fs[i]->width < d->width) return V_ROI;
    }
    return V_OK;
}

static inline uint8_t sat8i(long v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
static inline uint16_t sat16u(long v) { return (uint16_t)(v < 0 ? 0 : v > 65535 ? 65535 : v); }
static inline int16_t sat16s(long v) { return (int16_t)(v < -32768 ? -32768 : v > 32767 ? 32767 : v); }
/* arredonda ao par mais próximo, como o lrintf no modo padrão */
static inline long rint_l(double v) {
    double f = floor(v), r = v - f;
    long i = (long)f;
    if (r > 0.5 || (r == 0.5 && (i & 1))) i++;
    return i;
}
static inline float clampf_(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline uint8_t f2u8(float v) {   /* [0,1] -> 0..255 com arredondamento ao mais próximo */
    if (!(v > 0)) return 0;
    if (v >= 1) return 255;
    return (uint8_t)rint_l((double)v * 255.0);
}

/* ---- meia precisão (IEEE-754 binary16), arredondamento ao par */
static inline float h2f(uint16_t h) {
    uint32_t s = (uint32_t)(h & 0x8000) << 16, e = (h >> 10) & 0x1f, m = h & 0x3ff, b;
    if (e == 0) {
        if (!m) b = s;
        else { e = 127 - 15 + 1; while (!(m & 0x400)) { m <<= 1; e--; } m &= 0x3ff; b = s | (e << 23) | (m << 13); }
    } else if (e == 31) b = s | 0x7f800000u | (m << 13) | (m ? 0x400000u : 0);
    else b = s | ((e + 127 - 15) << 23) | (m << 13);
    float f; memcpy(&f, &b, 4); return f;
}
static inline uint16_t f2h(float f) {
    uint32_t b; memcpy(&b, &f, 4);
    uint32_t s = (b >> 16) & 0x8000, e = (b >> 23) & 0xff, m = b & 0x7fffff;
    if (e == 0xff) return (uint16_t)(s | 0x7c00 | (m ? 0x200 | (m >> 13) : 0));
    int ee = (int)e - 127 + 15;
    if (ee >= 31) return (uint16_t)(s | 0x7c00);
    if (ee <= 0) {
        if (ee < -10) return (uint16_t)s;
        m |= 0x800000;
        int sh = 14 - ee;
        uint32_t q = m >> sh, r = m & ((1u << sh) - 1), meio = 1u << (sh - 1);
        if (r > meio || (r == meio && (q & 1))) q++;
        return (uint16_t)(s | q);
    }
    uint32_t q = (uint32_t)ee << 10 | (m >> 13), r = m & 0x1fff;
    if (r > 0x1000 || (r == 0x1000 && (q & 1))) q++;
    return (uint16_t)(s | q);
}
#endif
