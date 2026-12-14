/*
 * mOS — vImage, onda 6: as variantes de formato que faltavam das operações por pixel e geométricas simples.
 *   - espelhar (HorizontalReflect/VerticalReflect) e girar de 90 em 90 graus (Rotate90, centrado no destino, com
 *     a cor de fundo onde a imagem girada não cobre) para 16F/16S/16U/FFFF/CbCr16F/Planar16F/PlanarF;
 *   - preencher (BufferFill), sobrescrever canais (OverwriteChannelsWithScalar, OverwriteChannels, SelectChannels),
 *     extrair e permutar canais;
 *   - ClipToAlpha, (des)multiplicação por alfa (FFFF, 16U, 16Q12, 16F, PlanarF, Planar8), Flatten (com as fórmulas
 *     do header: 8 bits com +127 / 255, float direto) e as misturas AlphaBlend, AlphaBlend_NonpremultipliedTo-
 *     Premultiplied, PremultipliedAlphaBlend e PremultipliedConstAlphaBlend;
 *   - tabelas (LookupTable, TableLookUp) e morfologia Planar8/PlanarF/ARGBFFFF (Min, Max, Erode, Dilate) com a borda
 *     estendida, como as ARGB8888 do accelerate_corpus2.c.
 * Constantes de giro como no vImage: 0 = 0°, 1 = 90° anti-horário, 2 = 180°, 3 = 90° horário. Destino maior que a
 * origem nas operações por pixel = kvImageRoiLargerThanInputBuffer. 16Q12: 4096 = 1,0. Meio float convertido com
 * arredondamento ao par mais próximo. Código original do mOS (MIT).
 */
#include <stddef.h>
#include <stdint.h>

void *malloc(size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);

typedef struct { void *data; unsigned long height, width, rowBytes; } vi6_buf;
#define VI6_ROI (-21766)
#define VI6_KERNEL (-21767)
#define VI6_NOMEM (-21771)
#define VI6_NULL (-21772)
#define VI6_PARAM (-21773)
#define VI6_TEMP 128u
#define VI6_ROW(b, y) ((uint8_t *)(b)->data + (unsigned long)(y) * (b)->rowBytes)

static long vi6_chk(const vi6_buf *s, const vi6_buf *d) {
    if (!s || !d || !s->data || !d->data) return VI6_NULL;
    if (s->width < d->width || s->height < d->height) return VI6_ROI;
    return 0;
}

/* ---------------------------------------------------------------- meio float */
static float vi6_h2f(uint16_t h) {
    uint32_t s = (uint32_t)(h & 0x8000) << 16, e = (h >> 10) & 0x1f, m = h & 0x3ff, r;
    if (e == 0) {
        if (m == 0) r = s;
        else {
            e = 113;
            while (!(m & 0x400)) { m <<= 1; e--; }
            r = s | (e << 23) | ((m & 0x3ff) << 13);
        }
    } else if (e == 31) r = s | 0x7f800000u | (m << 13);
    else r = s | ((e + 112) << 23) | (m << 13);
    float f;
    memcpy(&f, &r, 4);
    return f;
}
static uint16_t vi6_f2h(float f) {
    uint32_t x;
    memcpy(&x, &f, 4);
    uint16_t s = (uint16_t)((x >> 16) & 0x8000);
    uint32_t e = (x >> 23) & 0xff, m = x & 0x7fffff;
    if (e == 0xff) return (uint16_t)(s | 0x7c00 | (m ? 0x200 | (m >> 13) : 0));
    int ee = (int)e - 127 + 15;
    if (ee >= 31) return (uint16_t)(s | 0x7c00);
    if (ee <= 0) {
        if (ee < -10) return s;
        m |= 0x800000;
        int sh = 14 - ee;
        uint32_t v = m >> sh, resto = m & ((1u << sh) - 1), meio = 1u << (sh - 1);
        if (resto > meio || (resto == meio && (v & 1))) v++;
        return (uint16_t)(s | v);
    }
    uint32_t v = ((uint32_t)ee << 10) | (m >> 13), resto = m & 0x1fff;
    if (resto > 0x1000 || (resto == 0x1000 && (v & 1))) v++;
    return (uint16_t)(s | v);
}

/* ---------------------------------------------------------------- espelhar e girar (qualquer tamanho de pixel) */
static long vi6_hrefl(const vi6_buf *s, const vi6_buf *d, unsigned bpp) {
    long e = vi6_chk(s, d);
    if (e) return e;
    unsigned long w = d->width;
    uint8_t *t = malloc(w * bpp ? w * bpp : 1);
    if (!t) return VI6_NOMEM;
    for (unsigned long y = 0; y < d->height; y++) {
        memcpy(t, VI6_ROW(s, y), w * bpp);
        for (unsigned long x = 0; x < w; x++) memcpy(VI6_ROW(d, y) + x * bpp, t + (w - 1 - x) * bpp, bpp);
    }
    free(t);
    return 0;
}
static long vi6_vrefl(const vi6_buf *s, const vi6_buf *d, unsigned bpp) {
    long e = vi6_chk(s, d);
    if (e) return e;
    unsigned long w = d->width * bpp, h = d->height;
    uint8_t *a = malloc(w ? 2 * w : 1);
    if (!a) return VI6_NOMEM;
    for (unsigned long y = 0; y < (h + 1) / 2; y++) {
        unsigned long y2 = h - 1 - y;
        memcpy(a, VI6_ROW(s, y), w);
        memcpy(a + w, VI6_ROW(s, y2), w);
        memcpy(VI6_ROW(d, y), a + w, w);
        memcpy(VI6_ROW(d, y2), a, w);
    }
    free(a);
    return 0;
}
static long vi6_rot90(const vi6_buf *s, const vi6_buf *d, uint8_t rot, const void *bg, unsigned bpp) {
    if (!s || !d || !s->data || !d->data || !bg) return VI6_NULL;
    if (rot > 3) return VI6_PARAM;
    if (s->data == d->data) return -21780;   /* kvImageOutOfPlaceOperationRequired */
    long sw = (long)s->width, sh = (long)s->height, dw = (long)d->width, dh = (long)d->height;
    for (long y = 0; y < dh; y++)
        for (long x = 0; x < dw; x++) {
            long dx2 = 2 * x + 1 - dw, dy2 = 2 * y + 1 - dh, sx2, sy2;
            switch (rot) {
            case 0: sx2 = dx2; sy2 = dy2; break;
            case 1: sx2 = -dy2; sy2 = dx2; break;
            case 2: sx2 = -dx2; sy2 = -dy2; break;
            default: sx2 = dy2; sy2 = -dx2; break;
            }
            long tx = sx2 + sw, ty = sy2 + sh;
            uint8_t *o = VI6_ROW(d, y) + (unsigned long)x * bpp;
            if (tx < 0 || ty < 0 || tx >= 2 * sw || ty >= 2 * sh) memcpy(o, bg, bpp);
            else memcpy(o, VI6_ROW(s, ty / 2) + (unsigned long)(tx / 2) * bpp, bpp);
        }
    return 0;
}
#define VI6_REFL(F, B)                                                                                              \
    long vImageHorizontalReflect_##F(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_hrefl(s, d, B); } \
    long vImageVerticalReflect_##F(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_vrefl(s, d, B); }
VI6_REFL(ARGB16F, 8)
VI6_REFL(ARGB16S, 8)
VI6_REFL(ARGB16U, 8)
VI6_REFL(CbCr16F, 4)
VI6_REFL(Planar16F, 2)
VI6_REFL(PlanarF, 4)
long vImageHorizontalReflect_ARGBFFFF(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_hrefl(s, d, 16); }

long vImageRotate90_ARGB16F(const vi6_buf *s, const vi6_buf *d, uint8_t r, const uint16_t bg[4], unsigned f) { (void)f; return vi6_rot90(s, d, r, bg, 8); }
long vImageRotate90_ARGB16S(const vi6_buf *s, const vi6_buf *d, uint8_t r, const int16_t bg[4], unsigned f) { (void)f; return vi6_rot90(s, d, r, bg, 8); }
long vImageRotate90_ARGB16U(const vi6_buf *s, const vi6_buf *d, uint8_t r, const uint16_t bg[4], unsigned f) { (void)f; return vi6_rot90(s, d, r, bg, 8); }
long vImageRotate90_ARGBFFFF(const vi6_buf *s, const vi6_buf *d, uint8_t r, const float bg[4], unsigned f) { (void)f; return vi6_rot90(s, d, r, bg, 16); }
long vImageRotate90_CbCr16F(const vi6_buf *s, const vi6_buf *d, uint8_t r, const uint16_t bg[2], unsigned f) { (void)f; return vi6_rot90(s, d, r, bg, 4); }
long vImageRotate90_Planar16F(const vi6_buf *s, const vi6_buf *d, uint8_t r, uint16_t bg, unsigned f) { (void)f; return vi6_rot90(s, d, r, &bg, 2); }

/* ---------------------------------------------------------------- preencher e sobrescrever */
static long vi6_fill(const vi6_buf *d, const void *px, unsigned bpp) {
    if (!d || !d->data || !px) return VI6_NULL;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) memcpy(VI6_ROW(d, y) + x * bpp, px, bpp);
    return 0;
}
long vImageBufferFill_ARGB16F(const vi6_buf *d, const uint16_t c[4], unsigned f) { (void)f; return vi6_fill(d, c, 8); }
long vImageBufferFill_ARGB16S(const vi6_buf *d, const int16_t c[4], unsigned f) { (void)f; return vi6_fill(d, c, 8); }
long vImageBufferFill_ARGB16U(const vi6_buf *d, const uint16_t c[4], unsigned f) { (void)f; return vi6_fill(d, c, 8); }
long vImageBufferFill_ARGBFFFF(const vi6_buf *d, const float c[4], unsigned f) { (void)f; return vi6_fill(d, c, 16); }
long vImageBufferFill_CbCr8(const vi6_buf *d, const uint8_t c[2], unsigned f) { (void)f; return vi6_fill(d, c, 2); }
long vImageBufferFill_CbCr16U(const vi6_buf *d, const uint16_t c[2], unsigned f) { (void)f; return vi6_fill(d, c, 4); }
long vImageBufferFill_CbCr16S(const vi6_buf *d, const int16_t c[2], unsigned f) { (void)f; return vi6_fill(d, c, 4); }
long vImageOverwriteChannelsWithScalar_Planar16F(uint16_t v, const vi6_buf *d, unsigned f) { (void)f; return vi6_fill(d, &v, 2); }
long vImageOverwriteChannelsWithScalar_Planar16S(int16_t v, const vi6_buf *d, unsigned f) { (void)f; return vi6_fill(d, &v, 2); }
long vImageOverwriteChannelsWithScalar_Planar16U(uint16_t v, const vi6_buf *d, unsigned f) { (void)f; return vi6_fill(d, &v, 2); }
long vImageOverwriteChannelsWithScalar_PlanarF(float v, const vi6_buf *d, unsigned f) { (void)f; return vi6_fill(d, &v, 4); }

/* máscara de cópia: 0x8 = primeiro canal (A), 0x4, 0x2, 0x1 = último; cs = bytes por canal */
static long vi6_ovscalar(const void *v, const vi6_buf *s, const vi6_buf *d, uint8_t mask, unsigned cs) {
    long e = vi6_chk(s, d);
    if (e) return e;
    if (mask > 15) return VI6_PARAM;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            uint8_t p[16];
            memcpy(p, VI6_ROW(s, y) + x * 4 * cs, 4 * cs);
            for (int c = 0; c < 4; c++) if (mask & (8 >> c)) memcpy(p + c * cs, v, cs);
            memcpy(VI6_ROW(d, y) + x * 4 * cs, p, 4 * cs);
        }
    return 0;
}
long vImageOverwriteChannelsWithScalar_ARGB8888(uint8_t v, const vi6_buf *s, const vi6_buf *d, uint8_t mask, unsigned f) { (void)f; return vi6_ovscalar(&v, s, d, mask, 1); }
long vImageOverwriteChannelsWithScalar_ARGBFFFF(float v, const vi6_buf *s, const vi6_buf *d, uint8_t mask, unsigned f) { (void)f; return vi6_ovscalar(&v, s, d, mask, 4); }
/* plano novo (planar = 1) ou outra imagem de 4 canais (planar = 0) nos canais da máscara; o resto vem de orig */
static long vi6_ovchan(const vi6_buf *nv, const vi6_buf *orig, const vi6_buf *d, uint8_t mask, unsigned cs, int planar) {
    long e = vi6_chk(orig, d);
    if (e) return e;
    e = vi6_chk(nv, d);
    if (e) return e;
    if (mask > 15) return VI6_PARAM;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            uint8_t p[16], q[16];
            memcpy(p, VI6_ROW(orig, y) + x * 4 * cs, 4 * cs);
            if (planar) memcpy(q, VI6_ROW(nv, y) + x * cs, cs);
            else memcpy(q, VI6_ROW(nv, y) + x * 4 * cs, 4 * cs);
            for (int c = 0; c < 4; c++) if (mask & (8 >> c)) memcpy(p + c * cs, q + (planar ? 0 : c * cs), cs);
            memcpy(VI6_ROW(d, y) + x * 4 * cs, p, 4 * cs);
        }
    return 0;
}
long vImageOverwriteChannels_ARGB8888(const vi6_buf *nv, const vi6_buf *o, const vi6_buf *d, uint8_t m, unsigned f) { (void)f; return vi6_ovchan(nv, o, d, m, 1, 1); }
long vImageOverwriteChannels_ARGBFFFF(const vi6_buf *nv, const vi6_buf *o, const vi6_buf *d, uint8_t m, unsigned f) { (void)f; return vi6_ovchan(nv, o, d, m, 4, 1); }
long vImageSelectChannels_ARGB8888(const vi6_buf *nv, const vi6_buf *o, const vi6_buf *d, uint8_t m, unsigned f) { (void)f; return vi6_ovchan(nv, o, d, m, 1, 0); }
long vImageSelectChannels_ARGBFFFF(const vi6_buf *nv, const vi6_buf *o, const vi6_buf *d, uint8_t m, unsigned f) { (void)f; return vi6_ovchan(nv, o, d, m, 4, 0); }

static long vi6_extract(const vi6_buf *s, const vi6_buf *d, long ch, unsigned cs) {
    long e = vi6_chk(s, d);
    if (e) return e;
    if (ch < 0 || ch > 3) return VI6_PARAM;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) memcpy(VI6_ROW(d, y) + x * cs, VI6_ROW(s, y) + (x * 4 + (unsigned long)ch) * cs, cs);
    return 0;
}
long vImageExtractChannel_ARGB8888(const vi6_buf *s, const vi6_buf *d, long ch, unsigned f) { (void)f; return vi6_extract(s, d, ch, 1); }
long vImageExtractChannel_ARGB16U(const vi6_buf *s, const vi6_buf *d, long ch, unsigned f) { (void)f; return vi6_extract(s, d, ch, 2); }
long vImageExtractChannel_ARGBFFFF(const vi6_buf *s, const vi6_buf *d, long ch, unsigned f) { (void)f; return vi6_extract(s, d, ch, 4); }

static long vi6_permute(const vi6_buf *s, const vi6_buf *d, const uint8_t *map, unsigned nc, unsigned cs) {
    long e = vi6_chk(s, d);
    if (e) return e;
    if (!map) return VI6_NULL;
    for (unsigned c = 0; c < nc; c++) if (map[c] >= nc) return VI6_PARAM;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            uint8_t p[16];
            memcpy(p, VI6_ROW(s, y) + x * nc * cs, nc * cs);
            for (unsigned c = 0; c < nc; c++) memcpy(VI6_ROW(d, y) + (x * nc + c) * cs, p + map[c] * cs, cs);
        }
    return 0;
}
long vImagePermuteChannels_ARGB16F(const vi6_buf *s, const vi6_buf *d, const uint8_t m[4], unsigned f) { (void)f; return vi6_permute(s, d, m, 4, 2); }
long vImagePermuteChannels_ARGB16U(const vi6_buf *s, const vi6_buf *d, const uint8_t m[4], unsigned f) { (void)f; return vi6_permute(s, d, m, 4, 2); }
long vImagePermuteChannels_ARGBFFFF(const vi6_buf *s, const vi6_buf *d, const uint8_t m[4], unsigned f) { (void)f; return vi6_permute(s, d, m, 4, 4); }
long vImagePermuteChannels_RGB888(const vi6_buf *s, const vi6_buf *d, const uint8_t m[3], unsigned f) { (void)f; return vi6_permute(s, d, m, 3, 1); }

/* ---------------------------------------------------------------- canais numéricos genéricos */
/* tipo do canal: 0 = 8 bits, 1 = 16U, 2 = 16Q12, 3 = float, 4 = meio float; valores em double na escala 0..1 */
static double vi6_ld(const uint8_t *p, int t) {
    switch (t) {
    case 0: return p[0] / 255.0;
    case 1: { uint16_t v; memcpy(&v, p, 2); return v / 65535.0; }
    case 2: { int16_t v; memcpy(&v, p, 2); return v / 4096.0; }
    case 3: { float v; memcpy(&v, p, 4); return v; }
    default: { uint16_t v; memcpy(&v, p, 2); return vi6_h2f(v); }
    }
}
static unsigned vi6_cs(int t) { return t == 0 ? 1 : t == 3 ? 4 : 2; }

/* (des)multiplicação de 4 canais com alfa em ai (0 ou 3) */
static long vi6_premul(const vi6_buf *s, const vi6_buf *d, int t, int ai, int des) {
    long e = vi6_chk(s, d);
    if (e) return e;
    unsigned cs = vi6_cs(t);
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            const uint8_t *in = VI6_ROW(s, y) + x * 4 * cs;
            uint8_t *out = VI6_ROW(d, y) + x * 4 * cs, px[16];
            memcpy(px, in, 4 * cs);
            for (int c = 0; c < 4; c++) {
                if (c == ai) continue;
                uint8_t *p = px + c * cs, *pa = px + ai * cs;
                if (t == 1) {
                    uint16_t v, a; memcpy(&v, p, 2); memcpy(&a, pa, 2);
                    uint32_t r = des ? (a ? ((uint32_t)v * 65535u + a / 2) / a : 0) : ((uint32_t)v * a + 32767u) / 65535u;
                    v = (uint16_t)(r > 65535 ? 65535 : r);
                    memcpy(p, &v, 2);
                } else if (t == 2) {
                    int16_t v, a; memcpy(&v, p, 2); memcpy(&a, pa, 2);
                    long r;
                    if (des) r = a ? ((long)v * 4096 + (v >= 0 ? a / 2 : -(a / 2))) / a : 0;
                    else r = ((long)v * a + 2048) >> 12;
                    v = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
                    memcpy(p, &v, 2);
                } else if (t == 3) {
                    float v, a; memcpy(&v, p, 4); memcpy(&a, pa, 4);
                    v = des ? (a != 0 ? v / a : 0) : v * a;
                    memcpy(p, &v, 4);
                } else {
                    uint16_t hv, ha; memcpy(&hv, p, 2); memcpy(&ha, pa, 2);
                    float v = vi6_h2f(hv), a = vi6_h2f(ha);
                    v = des ? (a != 0 ? v / a : 0) : v * a;
                    hv = vi6_f2h(v);
                    memcpy(p, &hv, 2);
                }
            }
            memcpy(out, px, 4 * cs);
        }
    return 0;
}
long vImagePremultiplyData_ARGBFFFF(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 3, 0, 0); }
long vImagePremultiplyData_RGBAFFFF(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 3, 3, 0); }
long vImagePremultiplyData_ARGB16U(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 1, 0, 0); }
long vImagePremultiplyData_RGBA16U(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 1, 3, 0); }
long vImagePremultiplyData_ARGB16Q12(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 2, 0, 0); }
long vImagePremultiplyData_RGBA16Q12(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 2, 3, 0); }
long vImagePremultiplyData_RGBA16F(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 4, 3, 0); }
long vImageUnpremultiplyData_ARGBFFFF(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 3, 0, 1); }
long vImageUnpremultiplyData_RGBAFFFF(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 3, 3, 1); }
long vImageUnpremultiplyData_ARGB16U(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 1, 0, 1); }
long vImageUnpremultiplyData_RGBA16U(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 1, 3, 1); }
long vImageUnpremultiplyData_ARGB16Q12(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 2, 0, 1); }
long vImageUnpremultiplyData_RGBA16Q12(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 2, 3, 1); }
long vImageUnpremultiplyData_RGBA16F(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul(s, d, 4, 3, 1); }

/* planar com o alfa em outro buffer */
static long vi6_premul_planar(const vi6_buf *s, const vi6_buf *al, const vi6_buf *d, int flt, int des) {
    long e = vi6_chk(s, d);
    if (e) return e;
    e = vi6_chk(al, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            if (flt) {
                float v = ((const float *)VI6_ROW(s, y))[x], a = ((const float *)VI6_ROW(al, y))[x];
                ((float *)VI6_ROW(d, y))[x] = des ? (a != 0 ? v / a : 0) : v * a;
            } else {
                unsigned v = VI6_ROW(s, y)[x], a = VI6_ROW(al, y)[x];
                unsigned r = des ? (a ? (v * 255u + a / 2) / a : 0) : (v * a + 127u) / 255u;
                VI6_ROW(d, y)[x] = (uint8_t)(r > 255 ? 255 : r);
            }
        }
    return 0;
}
long vImagePremultiplyData_PlanarF(const vi6_buf *s, const vi6_buf *a, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul_planar(s, a, d, 1, 0); }
long vImageUnpremultiplyData_PlanarF(const vi6_buf *s, const vi6_buf *a, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul_planar(s, a, d, 1, 1); }
long vImageUnpremultiplyData_Planar8(const vi6_buf *s, const vi6_buf *a, const vi6_buf *d, unsigned f) { (void)f; return vi6_premul_planar(s, a, d, 0, 1); }

/* cor = min(cor, alfa) */
static long vi6_clip(const vi6_buf *s, const vi6_buf *d, int flt, int ai) {
    long e = vi6_chk(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            if (flt) {
                float p[4];
                memcpy(p, VI6_ROW(s, y) + x * 16, 16);
                for (int c = 0; c < 4; c++) if (c != ai && p[c] > p[ai]) p[c] = p[ai];
                memcpy(VI6_ROW(d, y) + x * 16, p, 16);
            } else {
                uint8_t p[4];
                memcpy(p, VI6_ROW(s, y) + x * 4, 4);
                for (int c = 0; c < 4; c++) if (c != ai && p[c] > p[ai]) p[c] = p[ai];
                memcpy(VI6_ROW(d, y) + x * 4, p, 4);
            }
        }
    return 0;
}
long vImageClipToAlpha_ARGB8888(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_clip(s, d, 0, 0); }
long vImageClipToAlpha_RGBA8888(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_clip(s, d, 0, 3); }
long vImageClipToAlpha_ARGBFFFF(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_clip(s, d, 1, 0); }
long vImageClipToAlpha_RGBAFFFF(const vi6_buf *s, const vi6_buf *d, unsigned f) { (void)f; return vi6_clip(s, d, 1, 3); }
static long vi6_clip_planar(const vi6_buf *s, const vi6_buf *al, const vi6_buf *d, int flt) {
    long e = vi6_chk(s, d);
    if (e) return e;
    e = vi6_chk(al, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            if (flt) {
                float v = ((const float *)VI6_ROW(s, y))[x], a = ((const float *)VI6_ROW(al, y))[x];
                ((float *)VI6_ROW(d, y))[x] = v > a ? a : v;
            } else {
                uint8_t v = VI6_ROW(s, y)[x], a = VI6_ROW(al, y)[x];
                VI6_ROW(d, y)[x] = v > a ? a : v;
            }
        }
    return 0;
}
long vImageClipToAlpha_Planar8(const vi6_buf *s, const vi6_buf *a, const vi6_buf *d, unsigned f) { (void)f; return vi6_clip_planar(s, a, d, 0); }
long vImageClipToAlpha_PlanarF(const vi6_buf *s, const vi6_buf *a, const vi6_buf *d, unsigned f) { (void)f; return vi6_clip_planar(s, a, d, 1); }

/* ---------------------------------------------------------------- Flatten */
/* t: 0 = 8 bits, 1 = 16U, 2 = 16Q12, 3 = float. ai = posição do alfa na origem; ordem = índices dos canais de cor
 * na saída (só cor quando rgb); bg em ARGB (bg[0] = alfa). */
static long vi6_flatten(const vi6_buf *s, const vi6_buf *d, const void *bg, int prem, int t, int ai, const int *cor, int rgb, unsigned flags) {
    if (flags & VI6_TEMP) return 0;
    long e = vi6_chk(s, d);
    if (e) return e;
    if (!bg) return VI6_NULL;
    unsigned cs = vi6_cs(t), nout = rgb ? 3 : 4;
    double um = t == 0 ? 255 : t == 1 ? 65535 : t == 2 ? 4096 : 1;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            uint8_t px[16], o[16];
            memcpy(px, VI6_ROW(s, y) + x * 4 * cs, 4 * cs);
            long ia = 0;
            double fa = 0;
            if (t == 3) memcpy(&fa, &(double){0}, sizeof fa);
            /* alfa e cores do pixel como inteiros (ou float) */
            long iv[4] = {0, 0, 0, 0}, ib[4] = {0, 0, 0, 0};
            double fv[4] = {0, 0, 0, 0}, fb[4] = {0, 0, 0, 0};
            for (int c = 0; c < 4; c++) {
                const uint8_t *p = px + c * cs;
                if (t == 0) iv[c] = p[0];
                else if (t == 1) { uint16_t v; memcpy(&v, p, 2); iv[c] = v; }
                else if (t == 2) { int16_t v; memcpy(&v, p, 2); iv[c] = v; }
                else { float v; memcpy(&v, p, 4); fv[c] = v; }
                if (t == 0) ib[c] = ((const uint8_t *)bg)[c];
                else if (t == 1) ib[c] = ((const uint16_t *)bg)[c];
                else if (t == 2) ib[c] = ((const int16_t *)bg)[c];
                else fb[c] = ((const float *)bg)[c];
            }
            ia = iv[ai];
            fa = fv[ai];
            /* cor[k] = índice na origem do k-ésimo canal de cor de saída (em ARGB do fundo: 1, 2, 3) */
            for (unsigned k = 0; k < nout; k++) {
                int src_c, bg_c;
                if (!rgb && k == (unsigned)ai) { src_c = ai; bg_c = 0; }
                else { src_c = cor[k]; bg_c = cor[k + 4]; }
                uint8_t *q = o + k * cs;
                if (t == 3) {
                    float r;
                    if (src_c == ai && !rgb) r = (float)(fa + (1 - fa) * fb[0]);
                    else r = (float)((prem ? fv[src_c] : fv[src_c] * fa) + (1 - fa) * fb[bg_c]);
                    memcpy(q, &r, 4);
                } else {
                    long U = (long)um, h = t == 2 ? 2048 : U / 2, r;
                    if (src_c == ai && !rgb) r = ia * U + (U - ia) * ib[0];
                    else r = (prem ? iv[src_c] * U : iv[src_c] * ia) + (U - ia) * ib[bg_c];
                    r = t == 2 ? (r + h) >> 12 : (r + h) / U;
                    if (t == 0) q[0] = (uint8_t)(r < 0 ? 0 : r > 255 ? 255 : r);
                    else if (t == 1) { uint16_t v = (uint16_t)(r < 0 ? 0 : r > 65535 ? 65535 : r); memcpy(q, &v, 2); }
                    else { int16_t v = (int16_t)(r < -32768 ? -32768 : r > 32767 ? 32767 : r); memcpy(q, &v, 2); }
                }
            }
            memcpy(VI6_ROW(d, y) + x * nout * cs, o, nout * cs);
        }
    return 0;
}
/* tabelas de canais: [0..3] = canal da origem para cada saída, [4..7] = canal do fundo ARGB */
static const int vi6_fl_argb[8] = {0, 1, 2, 3, 0, 1, 2, 3};
static const int vi6_fl_rgba[8] = {0, 1, 2, 3, 1, 2, 3, 0};
static const int vi6_fl_argb_rgb[8] = {1, 2, 3, 0, 1, 2, 3, 0};
static const int vi6_fl_rgba_rgb[8] = {0, 1, 2, 0, 1, 2, 3, 0};
static const int vi6_fl_bgra_rgb[8] = {2, 1, 0, 0, 1, 2, 3, 0};
long vImageFlatten_ARGB8888(const vi6_buf *s, const vi6_buf *d, const uint8_t bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 0, 0, vi6_fl_argb, 0, f); }
long vImageFlatten_RGBA8888(const vi6_buf *s, const vi6_buf *d, const uint8_t bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 0, 3, vi6_fl_rgba, 0, f); }
long vImageFlatten_ARGB16U(const vi6_buf *s, const vi6_buf *d, const uint16_t bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 1, 0, vi6_fl_argb, 0, f); }
long vImageFlatten_RGBA16U(const vi6_buf *s, const vi6_buf *d, const uint16_t bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 1, 3, vi6_fl_rgba, 0, f); }
long vImageFlatten_ARGB16Q12(const vi6_buf *s, const vi6_buf *d, const int16_t bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 2, 0, vi6_fl_argb, 0, f); }
long vImageFlatten_RGBA16Q12(const vi6_buf *s, const vi6_buf *d, const int16_t bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 2, 3, vi6_fl_rgba, 0, f); }
long vImageFlatten_ARGBFFFF(const vi6_buf *s, const vi6_buf *d, const float bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 3, 0, vi6_fl_argb, 0, f); }
long vImageFlatten_RGBAFFFF(const vi6_buf *s, const vi6_buf *d, const float bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 3, 3, vi6_fl_rgba, 0, f); }
long vImageFlatten_ARGB8888ToRGB888(const vi6_buf *s, const vi6_buf *d, const uint8_t bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 0, 0, vi6_fl_argb_rgb, 1, f); }
long vImageFlatten_RGBA8888ToRGB888(const vi6_buf *s, const vi6_buf *d, const uint8_t bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 0, 3, vi6_fl_rgba_rgb, 1, f); }
long vImageFlatten_BGRA8888ToRGB888(const vi6_buf *s, const vi6_buf *d, const uint8_t bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 0, 3, vi6_fl_bgra_rgb, 1, f); }
long vImageFlatten_ARGBFFFFToRGBFFF(const vi6_buf *s, const vi6_buf *d, const float bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 3, 0, vi6_fl_argb_rgb, 1, f); }
long vImageFlatten_RGBAFFFFToRGBFFF(const vi6_buf *s, const vi6_buf *d, const float bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 3, 3, vi6_fl_rgba_rgb, 1, f); }
long vImageFlatten_BGRAFFFFToRGBFFF(const vi6_buf *s, const vi6_buf *d, const float bg[4], _Bool pm, unsigned f) { return vi6_flatten(s, d, bg, pm, 3, 3, vi6_fl_bgra_rgb, 1, f); }

/* ---------------------------------------------------------------- misturas */
/* modo: 0 = AlphaBlend (não pré -> não pré), 1 = NonpremultipliedToPremultiplied (topo não pré sobre fundo pré),
 * 2 = PremultipliedAlphaBlend, 3 = PremultipliedConstAlphaBlend (alfa do topo vezes ca) */
static double vi6_blend1(int modo, double tc, double ta, double bc, double ba, double ca, double ra) {
    switch (modo) {
    case 0: return ra > 0 ? (tc * ta + (1 - ta) * ba * bc) / ra : 0;
    case 1: return tc * ta + (1 - ta) * bc;
    case 2: return tc + (1 - ta) * bc;
    default: return tc * ca + (1 - ta * ca) * bc;
    }
}
/* 4 canais com o alfa em ai; flt: float, senão 8 bits */
static long vi6_blend4(const vi6_buf *t, const vi6_buf *b, const vi6_buf *d, int modo, int flt, int ai, double ca) {
    long e = vi6_chk(t, d);
    if (e) return e;
    e = vi6_chk(b, d);
    if (e) return e;
    unsigned cs = flt ? 4 : 1;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            double tv[4], bv[4];
            for (int c = 0; c < 4; c++) {
                tv[c] = vi6_ld(VI6_ROW(t, y) + (x * 4 + (unsigned long)c) * cs, flt ? 3 : 0);
                bv[c] = vi6_ld(VI6_ROW(b, y) + (x * 4 + (unsigned long)c) * cs, flt ? 3 : 0);
            }
            double ta = tv[ai], ba = bv[ai], ra;
            if (modo == 3) ra = ta * ca + (1 - ta * ca) * ba;
            else ra = ta + (1 - ta) * ba;
            double r[4];
            for (int c = 0; c < 4; c++) r[c] = c == ai ? ra : vi6_blend1(modo, tv[c], ta, bv[c], ba, ca, ra);
            for (int c = 0; c < 4; c++) {
                uint8_t *q = VI6_ROW(d, y) + (x * 4 + (unsigned long)c) * cs;
                if (flt) { float v = (float)r[c]; memcpy(q, &v, 4); }
                else { double v = r[c] * 255 + 0.5; q[0] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
            }
        }
    return 0;
}
long vImageAlphaBlend_ARGB8888(const vi6_buf *t, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blend4(t, b, d, 0, 0, 0, 1); }
long vImageAlphaBlend_ARGBFFFF(const vi6_buf *t, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blend4(t, b, d, 0, 1, 0, 1); }
long vImageAlphaBlend_NonpremultipliedToPremultiplied_ARGB8888(const vi6_buf *t, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blend4(t, b, d, 1, 0, 0, 1); }
long vImageAlphaBlend_NonpremultipliedToPremultiplied_ARGBFFFF(const vi6_buf *t, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blend4(t, b, d, 1, 1, 0, 1); }
long vImagePremultipliedAlphaBlend_ARGBFFFF(const vi6_buf *t, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blend4(t, b, d, 2, 1, 0, 1); }
long vImagePremultipliedAlphaBlend_BGRAFFFF(const vi6_buf *t, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blend4(t, b, d, 2, 1, 3, 1); }
long vImagePremultipliedConstAlphaBlend_ARGB8888(const vi6_buf *t, uint8_t ca, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blend4(t, b, d, 3, 0, 0, ca / 255.0); }
long vImagePremultipliedConstAlphaBlend_ARGBFFFF(const vi6_buf *t, float ca, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blend4(t, b, d, 3, 1, 0, ca); }

/* PremultipliedAlphaBlend_ARGB8888 com a aritmética inteira do header: (top * 255 + (255 - topA) * bottom + 127) / 255 */
long vImagePremultipliedAlphaBlend_ARGB8888(const vi6_buf *t, const vi6_buf *b, const vi6_buf *d, unsigned f) {
    (void)f;
    long e = vi6_chk(t, d);
    if (e) return e;
    e = vi6_chk(b, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            uint8_t tp[4], bp[4], r[4];
            memcpy(tp, VI6_ROW(t, y) + x * 4, 4);
            memcpy(bp, VI6_ROW(b, y) + x * 4, 4);
            for (int c = 0; c < 4; c++) {
                unsigned v = (tp[c] * 255u + (255u - tp[0]) * bp[c] + 127u) / 255u;
                r[c] = (uint8_t)(v > 255 ? 255 : v);
            }
            memcpy(VI6_ROW(d, y) + x * 4, r, 4);
        }
    return 0;
}

/* planares: alfa do topo em ta (e do fundo em ba e do resultado em ra quando o modo pede) */
static long vi6_blendp(const vi6_buf *t, const vi6_buf *ta, const vi6_buf *b, const vi6_buf *ba, const vi6_buf *ra, const vi6_buf *d,
                       int modo, int flt, double ca) {
    long e = vi6_chk(t, d);
    if (!e) e = vi6_chk(ta, d);
    if (!e) e = vi6_chk(b, d);
    if (!e && modo == 0) { e = vi6_chk(ba, d); if (!e) e = vi6_chk(ra, d); }
    if (e) return e;
    int tp = flt ? 3 : 0;
    unsigned cs = flt ? 4 : 1;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            double tc = vi6_ld(VI6_ROW(t, y) + x * cs, tp), av = vi6_ld(VI6_ROW(ta, y) + x * cs, tp), bc = vi6_ld(VI6_ROW(b, y) + x * cs, tp);
            double bav = modo == 0 ? vi6_ld(VI6_ROW(ba, y) + x * cs, tp) : 0, rav = modo == 0 ? vi6_ld(VI6_ROW(ra, y) + x * cs, tp) : 0;
            double r = vi6_blend1(modo, tc, av, bc, bav, ca, rav);
            uint8_t *q = VI6_ROW(d, y) + x * cs;
            if (flt) { float v = (float)r; memcpy(q, &v, 4); }
            else { double v = r * 255 + 0.5; q[0] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
        }
    return 0;
}
long vImageAlphaBlend_Planar8(const vi6_buf *t, const vi6_buf *ta, const vi6_buf *b, const vi6_buf *ba, const vi6_buf *a, const vi6_buf *d, unsigned f) { (void)f; return vi6_blendp(t, ta, b, ba, a, d, 0, 0, 1); }
long vImageAlphaBlend_PlanarF(const vi6_buf *t, const vi6_buf *ta, const vi6_buf *b, const vi6_buf *ba, const vi6_buf *a, const vi6_buf *d, unsigned f) { (void)f; return vi6_blendp(t, ta, b, ba, a, d, 0, 1, 1); }
long vImageAlphaBlend_NonpremultipliedToPremultiplied_Planar8(const vi6_buf *t, const vi6_buf *ta, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blendp(t, ta, b, 0, 0, d, 1, 0, 1); }
long vImageAlphaBlend_NonpremultipliedToPremultiplied_PlanarF(const vi6_buf *t, const vi6_buf *ta, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blendp(t, ta, b, 0, 0, d, 1, 1, 1); }
long vImagePremultipliedAlphaBlend_Planar8(const vi6_buf *t, const vi6_buf *ta, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blendp(t, ta, b, 0, 0, d, 2, 0, 1); }
long vImagePremultipliedAlphaBlend_PlanarF(const vi6_buf *t, const vi6_buf *ta, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blendp(t, ta, b, 0, 0, d, 2, 1, 1); }
long vImagePremultipliedConstAlphaBlend_Planar8(const vi6_buf *t, uint8_t ca, const vi6_buf *ta, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blendp(t, ta, b, 0, 0, d, 3, 0, ca / 255.0); }
long vImagePremultipliedConstAlphaBlend_PlanarF(const vi6_buf *t, float ca, const vi6_buf *ta, const vi6_buf *b, const vi6_buf *d, unsigned f) { (void)f; return vi6_blendp(t, ta, b, 0, 0, d, 3, 1, ca); }

/* ---------------------------------------------------------------- tabelas */
/* origem de cs_in bytes por pixel, índice = valor; tabela de entradas de te bytes, saída com os ob primeiros bytes */
static long vi6_lut(const vi6_buf *s, const vi6_buf *d, const void *tab, unsigned cs_in, unsigned te, unsigned ob) {
    long e = vi6_chk(s, d);
    if (e) return e;
    if (!tab) return VI6_NULL;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            unsigned idx;
            if (cs_in == 1) idx = VI6_ROW(s, y)[x];
            else { uint16_t v; memcpy(&v, VI6_ROW(s, y) + x * 2, 2); idx = v; }
            uint8_t ent[16];
            memcpy(ent, (const uint8_t *)tab + (size_t)idx * te, te);
            memcpy(VI6_ROW(d, y) + x * ob, ent, ob);
        }
    return 0;
}
long vImageLookupTable_Planar16(const vi6_buf *s, const vi6_buf *d, const uint16_t t[0x10000], unsigned f) { (void)f; return vi6_lut(s, d, t, 2, 2, 2); }
long vImageLookupTable_Planar8toPlanar16(const vi6_buf *s, const vi6_buf *d, const uint16_t t[256], unsigned f) { (void)f; return vi6_lut(s, d, t, 1, 2, 2); }
long vImageLookupTable_Planar8toPlanar24(const vi6_buf *s, const vi6_buf *d, const uint32_t t[256], unsigned f) { (void)f; return vi6_lut(s, d, t, 1, 4, 3); }
long vImageLookupTable_Planar8toPlanar48(const vi6_buf *s, const vi6_buf *d, const uint64_t t[256], unsigned f) { (void)f; return vi6_lut(s, d, t, 1, 8, 6); }
long vImageLookupTable_8to64U(const vi6_buf *s, const vi6_buf *d, const uint64_t t[256], unsigned f) { (void)f; return vi6_lut(s, d, t, 1, 8, 8); }
long vImageLookupTable_Planar8toPlanar96(const vi6_buf *s, const vi6_buf *d, const float t[256][4], unsigned f) { (void)f; return vi6_lut(s, d, t, 1, 16, 12); }
long vImageLookupTable_Planar8toPlanar128(const vi6_buf *s, const vi6_buf *d, const float t[256][4], unsigned f) { (void)f; return vi6_lut(s, d, t, 1, 16, 16); }
/* PlanarF -> Planar8: índice = clamp(valor * 4095 + 0,5, 0, 4095) */
long vImageLookupTable_PlanarFtoPlanar8(const vi6_buf *s, const vi6_buf *d, const uint8_t t[4096], unsigned f) {
    (void)f;
    long e = vi6_chk(s, d);
    if (e) return e;
    if (!t) return VI6_NULL;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            float v = ((const float *)VI6_ROW(s, y))[x];
            float i = v * 4095.0f + 0.5f;
            long k = (i != i || i < 0) ? 0 : i > 4095 ? 4095 : (long)i;
            VI6_ROW(d, y)[x] = t[k];
        }
    return 0;
}
long vImageTableLookUp_Planar8(const vi6_buf *s, const vi6_buf *d, const uint8_t t[256], unsigned f) { (void)f; return vi6_lut(s, d, t, 1, 1, 1); }
/* tabela nula = canal copiado */
long vImageTableLookUp_ARGB8888(const vi6_buf *s, const vi6_buf *d, const uint8_t ta[256], const uint8_t tr[256], const uint8_t tg[256], const uint8_t tb[256], unsigned f) {
    (void)f;
    long e = vi6_chk(s, d);
    if (e) return e;
    const uint8_t *tab[4] = {ta, tr, tg, tb};
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++) {
            uint8_t p[4];
            memcpy(p, VI6_ROW(s, y) + x * 4, 4);
            for (int c = 0; c < 4; c++) if (tab[c]) p[c] = tab[c][p[c]];
            memcpy(VI6_ROW(d, y) + x * 4, p, 4);
        }
    return 0;
}

/* ---------------------------------------------------------------- morfologia (borda estendida) */
/* op 0 = mín, 1 = máx (retângulo kh x kw), 2 = erosão min(pixel - k), 3 = dilatação max(pixel + k); nc canais;
 * flt = float, senão 8 bits (saturado) */
static long vi6_morph(const vi6_buf *s, const vi6_buf *d, unsigned long ox, unsigned long oy, const void *k, unsigned long kh,
                      unsigned long kw, int op, int flt, unsigned nc) {
    if (!s || !d || !s->data || !d->data) return VI6_NULL;
    if (!(kh & 1) || !(kw & 1)) return VI6_KERNEL;
    if (ox + d->width > s->width) return -21769;    /* kvImageInvalidOffset_X */
    if (oy + d->height > s->height) return -21770;  /* kvImageInvalidOffset_Y */
    unsigned cs = flt ? 4 : 1;
    int menor = op == 0 || op == 2;
    for (unsigned long y = 0; y < d->height; y++)
        for (unsigned long x = 0; x < d->width; x++)
            for (unsigned c = 0; c < nc; c++) {
                double best = menor ? 1e300 : -1e300;
                for (unsigned long j = 0; j < kh; j++)
                    for (unsigned long i = 0; i < kw; i++) {
                        long sx = (long)(x + ox + i) - (long)(kw / 2), sy = (long)(y + oy + j) - (long)(kh / 2);
                        sx = sx < 0 ? 0 : sx >= (long)s->width ? (long)s->width - 1 : sx;
                        sy = sy < 0 ? 0 : sy >= (long)s->height ? (long)s->height - 1 : sy;
                        const uint8_t *p = VI6_ROW(s, sy) + ((unsigned long)sx * nc + c) * cs;
                        double v;
                        if (flt) { float fv; memcpy(&fv, p, 4); v = fv; } else v = p[0];
                        if (k) {
                            double kv = flt ? ((const float *)k)[j * kw + i] : ((const uint8_t *)k)[j * kw + i];
                            v = op == 2 ? v - kv : v + kv;
                        }
                        if (menor ? v < best : v > best) best = v;
                    }
                uint8_t *o = VI6_ROW(d, y) + (x * nc + c) * cs;
                if (flt) { float fv = (float)best; memcpy(o, &fv, 4); }
                else o[0] = (uint8_t)(best < 0 ? 0 : best > 255 ? 255 : best);
            }
    return 0;
}
long vImageMin_Planar8(const vi6_buf *s, const vi6_buf *d, void *t, unsigned long ox, unsigned long oy, unsigned long kh, unsigned long kw, unsigned f) { (void)t; if (f & VI6_TEMP) return 0; return vi6_morph(s, d, ox, oy, 0, kh, kw, 0, 0, 1); }
long vImageMax_Planar8(const vi6_buf *s, const vi6_buf *d, void *t, unsigned long ox, unsigned long oy, unsigned long kh, unsigned long kw, unsigned f) { (void)t; if (f & VI6_TEMP) return 0; return vi6_morph(s, d, ox, oy, 0, kh, kw, 1, 0, 1); }
long vImageMin_PlanarF(const vi6_buf *s, const vi6_buf *d, void *t, unsigned long ox, unsigned long oy, unsigned long kh, unsigned long kw, unsigned f) { (void)t; if (f & VI6_TEMP) return 0; return vi6_morph(s, d, ox, oy, 0, kh, kw, 0, 1, 1); }
long vImageMax_PlanarF(const vi6_buf *s, const vi6_buf *d, void *t, unsigned long ox, unsigned long oy, unsigned long kh, unsigned long kw, unsigned f) { (void)t; if (f & VI6_TEMP) return 0; return vi6_morph(s, d, ox, oy, 0, kh, kw, 1, 1, 1); }
long vImageMin_ARGBFFFF(const vi6_buf *s, const vi6_buf *d, void *t, unsigned long ox, unsigned long oy, unsigned long kh, unsigned long kw, unsigned f) { (void)t; if (f & VI6_TEMP) return 0; return vi6_morph(s, d, ox, oy, 0, kh, kw, 0, 1, 4); }
long vImageMax_ARGBFFFF(const vi6_buf *s, const vi6_buf *d, void *t, unsigned long ox, unsigned long oy, unsigned long kh, unsigned long kw, unsigned f) { (void)t; if (f & VI6_TEMP) return 0; return vi6_morph(s, d, ox, oy, 0, kh, kw, 1, 1, 4); }
long vImageErode_Planar8(const vi6_buf *s, const vi6_buf *d, unsigned long ox, unsigned long oy, const uint8_t *k, unsigned long kh, unsigned long kw, unsigned f) { (void)f; if (!k) return VI6_NULL; return vi6_morph(s, d, ox, oy, k, kh, kw, 2, 0, 1); }
long vImageErode_PlanarF(const vi6_buf *s, const vi6_buf *d, unsigned long ox, unsigned long oy, const float *k, unsigned long kh, unsigned long kw, unsigned f) { (void)f; if (!k) return VI6_NULL; return vi6_morph(s, d, ox, oy, k, kh, kw, 2, 1, 1); }
long vImageErode_ARGBFFFF(const vi6_buf *s, const vi6_buf *d, unsigned long ox, unsigned long oy, const float *k, unsigned long kh, unsigned long kw, unsigned f) { (void)f; if (!k) return VI6_NULL; return vi6_morph(s, d, ox, oy, k, kh, kw, 2, 1, 4); }
long vImageDilate_Planar8(const vi6_buf *s, const vi6_buf *d, unsigned long ox, unsigned long oy, const uint8_t *k, unsigned long kh, unsigned long kw, unsigned f) { (void)f; if (!k) return VI6_NULL; return vi6_morph(s, d, ox, oy, k, kh, kw, 3, 0, 1); }
long vImageDilate_PlanarF(const vi6_buf *s, const vi6_buf *d, unsigned long ox, unsigned long oy, const float *k, unsigned long kh, unsigned long kw, unsigned f) { (void)f; if (!k) return VI6_NULL; return vi6_morph(s, d, ox, oy, k, kh, kw, 3, 1, 1); }
