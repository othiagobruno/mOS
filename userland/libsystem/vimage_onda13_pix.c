/*
 * mOS — vImage (onda 13): operações por pixel em ARGB e o preenchimento por
 * semente: vImageOverwriteChannelsWithPixel_*, vImagePermuteChannelsWithMaskedInsert_*,
 * vImagePremultipliedAlphaBlendWithPermute_*, vImageFloodFill_* e o filtro de
 * descompressão do PNG (vImagePNGDecompressionFilter, método 0 da norma).
 * As fórmulas são as do pseudo-código dos headers do SDK (Conversion.h,
 * Alpha.h, Transform.h, BasicImageTypes.h).
 * Divergências medidas contra o Accelerate do macOS (teste de host):
 *  - vImageFloodFill_Planar16U do macOS escreve valores errados (0x0303 com novo valor 0x0201) em parte
 *    da região; aqui a região recebe o valor pedido;
 *  - vImageFloodFill_Planar8 do macOS deixa de pintar pixels conexos em ~1% dos casos aleatórios
 *    (33 de 3000 contra uma busca em largura de referência; o mOS bateu nos 3000);
 *  - vImagePNGDecompressionFilter do macOS processa linhas além da altura do buffer quando
 *    startScanline + scanlineCount passa dela; aqui elas são cortadas;
 *  - vImagePNGDecompressionFilter com tipo > 4 devolve 0 no macOS e mexe em bytes soltos; aqui devolve
 *    kvImageInvalidParameter; na linha 0 com up/avg/paeth ver o comentário na função.
 * Código original do mOS (MIT).
 */
#include "vimage_onda13_comum.h"

void *realloc(void *p, size_t n);
static inline int memcmp_(const void *a, const void *b, size_t n) {
    const uint8_t *x = a, *y = b;
    for (size_t i = 0; i < n; i++) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
    return 0;
}

/* ---------------- sobrescrever canais com um pixel ---------------- */
/* copyMask: 0x8 = canal 0 (alfa no ARGB), 0x4 = 1, 0x2 = 2, 0x1 = 3 */
static long sobrescreve(const void *px, const vb_t *s, const vb_t *d, uint8_t mask, unsigned fl, size_t tc) {
    if (!px) return V_NULL;
    long e = chk_sd(s, d);
    if (e) return e;
    if (mask & 0xf0) return V_PARAM;
    (void)fl;
    for (unsigned long y = 0; y < d->height; y++) {
        const uint8_t *a = LINHA(s, y);
        uint8_t *b = LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++)
            for (int c = 0; c < 4; c++) {
                const uint8_t *org = (mask & (8u >> c)) ? (const uint8_t *)px + c * tc : a + (x * 4 + c) * tc;
                memmove(b + (x * 4 + c) * tc, org, tc);
            }
    }
    return 0;
}
long vImageOverwriteChannelsWithPixel_ARGB8888(const uint8_t px[4], const vb_t *s, const vb_t *d, uint8_t mask, unsigned fl) {
    return sobrescreve(px, s, d, mask, fl, 1);
}
long vImageOverwriteChannelsWithPixel_ARGB16U(const uint16_t px[4], const vb_t *s, const vb_t *d, uint8_t mask, unsigned fl) {
    return sobrescreve(px, s, d, mask, fl, 2);
}
long vImageOverwriteChannelsWithPixel_ARGBFFFF(const float px[4], const vb_t *s, const vb_t *d, uint8_t mask, unsigned fl) {
    return sobrescreve(px, s, d, mask, fl, 4);
}

/* ---------------- permutar com inserção mascarada ---------------- */
static long permuta_ins(const vb_t *s, const vb_t *d, const uint8_t *mapa, uint8_t mask, const void *fundo, unsigned fl, size_t tc) {
    if (!mapa || !fundo) return V_NULL;
    long e = chk_sd(s, d);
    if (e) return e;
    for (int i = 0; i < 4; i++) if (mapa[i] > 3) return V_PARAM;
    (void)fl;
    uint8_t px[16];
    for (unsigned long y = 0; y < d->height; y++) {
        const uint8_t *a = LINHA(s, y);
        uint8_t *b = LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) {
            for (int c = 0; c < 4; c++) {   /* lê o pixel inteiro antes: funciona no lugar */
                const uint8_t *org = (mask & (8u >> c)) ? (const uint8_t *)fundo + c * tc : a + (x * 4 + mapa[c]) * tc;
                memcpy(px + c * tc, org, tc);
            }
            memcpy(b + x * 4 * tc, px, 4 * tc);
        }
    }
    return 0;
}
long vImagePermuteChannelsWithMaskedInsert_ARGB8888(const vb_t *s, const vb_t *d, const uint8_t mapa[4], uint8_t mask, const uint8_t fundo[4],
                                                    unsigned fl) { return permuta_ins(s, d, mapa, mask, fundo, fl, 1); }
long vImagePermuteChannelsWithMaskedInsert_ARGB16U(const vb_t *s, const vb_t *d, const uint8_t mapa[4], uint8_t mask, const uint16_t fundo[4],
                                                   unsigned fl) { return permuta_ins(s, d, mapa, mask, fundo, fl, 2); }
long vImagePermuteChannelsWithMaskedInsert_ARGBFFFF(const vb_t *s, const vb_t *d, const uint8_t mapa[4], uint8_t mask, const float fundo[4],
                                                    unsigned fl) { return permuta_ins(s, d, mapa, mask, fundo, fl, 4); }

/* ---------------- mistura pré-multiplicada com permutação ---------------- */
/* medido no macOS: nas duas variantes mapa[0] escolhe o canal do topo que é o alfa e mapa[1..3] os de R, G, B
 * (o exemplo do header do RGBA sugere outra ordem); o fundo e o destino ficam no formato da função (alfa no
 * índice ia) e a soma satura em 255 */
static long mistura_perm(const vb_t *t, const vb_t *b, const vb_t *d, const uint8_t *mapa, int opaco, int ia) {
    if (!vb_ok(t) || !vb_ok(b) || !vb_ok(d) || !mapa) return V_NULL;
    if (t->height < d->height || t->width < d->width || b->height < d->height || b->width < d->width) return V_ROI;
    for (int i = 0; i < 4; i++) if (mapa[i] > 3) return V_PARAM;
    for (unsigned long y = 0; y < d->height; y++) {
        const uint8_t *pt = LINHA(t, y), *pb = LINHA(b, y);
        uint8_t *o = LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) {
            uint8_t tp[4], r[4];
            /* tp na ordem do destino: alfa em ia, cores em sequência nos outros índices */
            tp[ia] = pt[4 * x + mapa[0]];
            for (int c = 0, k = 1; c < 4; c++) if (c != ia) tp[c] = pt[4 * x + mapa[k++]];
            unsigned ta = tp[ia];
            for (int c = 0; c < 4; c++) {
                unsigned v = (tp[c] * 255u + (255u - ta) * pb[4 * x + c] + 127u) / 255u;
                r[c] = (uint8_t)(v > 255u ? 255u : v);
            }
            if (opaco) r[ia] = 0xff;
            memcpy(o + 4 * x, r, 4);
        }
    }
    return 0;
}
long vImagePremultipliedAlphaBlendWithPermute_ARGB8888(const vb_t *t, const vb_t *b, const vb_t *d, const uint8_t mapa[4], _Bool opaco,
                                                       unsigned fl) { (void)fl; return mistura_perm(t, b, d, mapa, opaco, 0); }
long vImagePremultipliedAlphaBlendWithPermute_RGBA8888(const vb_t *t, const vb_t *b, const vb_t *d, const uint8_t mapa[4], _Bool opaco,
                                                       unsigned fl) { (void)fl; return mistura_perm(t, b, d, mapa, opaco, 3); }

/* ---------------- preenchimento por semente ---------------- */
/* varredura por segmentos de linha com pilha explícita; o pixel é comparado por bytes */
typedef struct { long y, xl, xr, dy; } seg_t;

static long flood(const vb_t *b, void *tmp, unsigned long sx, unsigned long sy, const void *novo, int con, unsigned fl, size_t bpp) {
    (void)tmp;   /* o header pede NULL; o macOS ignora o ponteiro (medido) */
    if (!vb_ok(b) || !novo) return V_NULL;
    if (con != 4 && con != 8) return V_PARAM;
    if (fl & ~(1u | F_SEMTILE | F_TEMP | 256u)) return V_FLAGS;   /* aceitos no macOS (medido) */
    if (sx >= b->width || sy >= b->height) return 0;   /* semente fora: nada muda, sem erro (medido) */
    uint8_t alvo[8];
    memcpy(alvo, LINHA(b, sy) + sx * bpp, bpp);
    if (!memcmp_(alvo, novo, bpp)) return 0;   /* já tem a cor nova: nada a fazer */
    long W = (long)b->width, H = (long)b->height, ext = con == 8 ? 1 : 0;
    size_t cap = 256, n = 0;
    seg_t *pil = malloc(cap * sizeof *pil);
    if (!pil) return V_NOMEM;
#define IGUAL(xx, yy) (!memcmp_(LINHA(b, yy) + (size_t)(xx) * bpp, alvo, bpp))
#define PINTA(xx, yy) memcpy(LINHA(b, yy) + (size_t)(xx) * bpp, novo, bpp)
#define EMPILHA(Y, L, R, DY) do { if ((Y) >= 0 && (Y) < H) { if (n == cap) { seg_t *np = realloc(pil, cap * 2 * sizeof *pil); if (!np) { free(pil); return V_NOMEM; } pil = np; cap *= 2; } pil[n++] = (seg_t){(Y), (L), (R), (DY)}; } } while (0)
    /* a linha da semente */
    long l = (long)sx, r = (long)sx;
    while (l > 0 && IGUAL(l - 1, (long)sy)) l--;
    while (r < W - 1 && IGUAL(r + 1, (long)sy)) r++;
    for (long x = l; x <= r; x++) PINTA(x, (long)sy);
    EMPILHA((long)sy - 1, l, r, -1);
    EMPILHA((long)sy + 1, l, r, 1);
    while (n) {
        seg_t s = pil[--n];
        long a0 = s.xl - ext, a1 = s.xr + ext;
        if (a0 < 0) a0 = 0;
        if (a1 > W - 1) a1 = W - 1;
        long x = a0;
        while (x <= a1) {
            if (!IGUAL(x, s.y)) { x++; continue; }
            long sl = x, sr = x;
            while (sl > 0 && IGUAL(sl - 1, s.y)) sl--;
            while (sr < W - 1 && IGUAL(sr + 1, s.y)) sr++;
            for (long k = sl; k <= sr; k++) PINTA(k, s.y);
            EMPILHA(s.y + s.dy, sl, sr, s.dy);
            /* passou das bordas do segmento de origem: a linha de trás também precisa ser olhada
             * (o que já foi pintado não casa mais com o alvo e é pulado) */
            if (sl < s.xl || sr > s.xr) EMPILHA(s.y - s.dy, sl, sr, -s.dy);
            x = sr + 1;
        }
    }
#undef IGUAL
#undef PINTA
#undef EMPILHA
    free(pil);
    return 0;
}
long vImageFloodFill_Planar8(const vb_t *b, void *t, unsigned long sx, unsigned long sy, uint8_t v, int con, unsigned fl) {
    return flood(b, t, sx, sy, &v, con, fl, 1);
}
long vImageFloodFill_Planar16U(const vb_t *b, void *t, unsigned long sx, unsigned long sy, uint16_t v, int con, unsigned fl) {
    return flood(b, t, sx, sy, &v, con, fl, 2);
}
long vImageFloodFill_ARGB8888(const vb_t *b, void *t, unsigned long sx, unsigned long sy, const uint8_t v[4], int con, unsigned fl) {
    return flood(b, t, sx, sy, v, con, fl, 4);
}
long vImageFloodFill_ARGB16U(const vb_t *b, void *t, unsigned long sx, unsigned long sy, const uint16_t v[4], int con, unsigned fl) {
    return flood(b, t, sx, sy, v, con, fl, 8);
}

/* ---------------- filtro de descompressão do PNG ---------------- */
static inline int paeth(int a, int b, int c) {
    int p = a + b - c, pa = p > a ? p - a : a - p, pb = p > b ? p - b : b - p, pc = p > c ? p - c : c - p;
    if (pa <= pb && pa <= pc) return a;
    return pb <= pc ? b : c;
}
long vImagePNGDecompressionFilter(const vb_t *buf, unsigned long y0, unsigned long ny, uint32_t bits, uint32_t metodo, uint32_t tipo,
                                  unsigned fl) {
    (void)fl;
    (void)metodo;   /* o header pede 0; o macOS não confere (medido) */
    if (!vb_ok(buf)) return V_NULL;
    if (tipo > 4) return V_PARAM;
    /* medido no macOS: o pixel tem (bits + 7) / 8 bytes, a linha tem width pixels (também com menos de 8
     * bits por pixel), as linhas além da altura são ignoradas e bits 0 não faz nada */
    if (bits == 0 || y0 >= buf->height) return 0;
    if (ny > buf->height - y0) ny = buf->height - y0;
    size_t bpp = (bits + 7) / 8, nb = (size_t)buf->width * bpp;
    for (unsigned long y = y0; y < y0 + ny; y++) {
        uint8_t *l = LINHA(buf, y);
        /* fora do buffer vale 0, como diz o header; o macOS, na linha 0 com up/avg/paeth, lê a memória
         * antes do buffer (medido), então ali os resultados diferem */
        const uint8_t *ac = y > 0 ? LINHA(buf, y - 1) : 0;
        switch (tipo) {
        case 0: break;
        case 1: for (size_t i = bpp; i < nb; i++) l[i] = (uint8_t)(l[i] + l[i - bpp]); break;
        case 2: if (ac) for (size_t i = 0; i < nb; i++) l[i] = (uint8_t)(l[i] + ac[i]); break;
        case 3:
            for (size_t i = 0; i < nb; i++) {
                int a = i >= bpp ? l[i - bpp] : 0, b = ac ? ac[i] : 0;
                l[i] = (uint8_t)(l[i] + ((a + b) >> 1));
            }
            break;
        case 4:
            for (size_t i = 0; i < nb; i++) {
                int a = i >= bpp ? l[i - bpp] : 0, b = ac ? ac[i] : 0, c = (ac && i >= bpp) ? ac[i - bpp] : 0;
                l[i] = (uint8_t)(l[i] + paeth(a, b, c));
            }
            break;
        }
    }
    return 0;
}
