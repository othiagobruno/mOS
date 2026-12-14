/*
 * mOS — vImage (onda 13): histogramas em float e as operações que dependem
 * deles (equalização, contraste, contraste com pontas e especificação), em
 * Planar8, ARGB8888, PlanarF e ARGBFFFF.
 *
 * O header do SDK (Histogram.h) só descreve o cálculo do histograma; as regras
 * abaixo foram medidas contra o Accelerate do macOS:
 *  - equalização: 8 bits dá (255*cdf + total/2)/total; float dá
 *    min + (max-min)*cdf/total, com a cdf do compartimento do pixel;
 *  - contraste: usa o mínimo e o máximo reais da imagem; 8 bits trunca
 *    (v-lo)*255/(hi-lo); float é contínuo e não depende dos compartimentos;
 *  - contraste com pontas: n = total*percent/100; lo é o primeiro nível com
 *    cdf >= n_lo e hi o último com "cdf de cima" >= n_hi, com n real (percent 0 dá os
 *    extremos da escala, não os da imagem); em float a saída sai quantizada
 *    pelo compartimento e fica em 0..1, sem a escala minVal..maxVal;
 *  - especificação: entre os níveis em que o histograma desejado não é zero,
 *    escolhe o de cdf mais próxima da cdf do pixel, empate para o maior. Com
 *    histograma desejado esparso o macOS às vezes fica no candidato de baixo
 *    mesmo quando o de cima está mais perto (cerca de 3% dos níveis no teste de
 *    host); não achamos a regra exata. No ARGBFFFF o macOS não dá o mesmo
 *    resultado que o próprio PlanarF canal a canal (medido); aqui o ARGBFFFF
 *    segue o PlanarF.
 *  - contraste com pontas em float com muitos compartimentos (3000) ainda
 *    difere em até 3e-6 e, com 10%, às vezes em um compartimento no limiar.
 * Código original do mOS (MIT).
 */
#include "vimage_onda13_comum.h"

#define F_ALFA 1u   /* kvImageLeaveAlphaUnchanged */
typedef unsigned long cnt_t;   /* vImagePixelCount */

/* ---------------- binning em float ---------------- */
static inline long bin_f(float v, unsigned nb, float mn, float mx) {
    float t = (v - mn) * ((float)nb / (mx - mn));   /* com a escala calculada antes, como no macOS (medido no limite dos compartimentos) */
    if (!(t > 0)) return 0;   /* NaN vai para o primeiro */
    if (t >= (float)nb) return (long)nb - 1;
    return (long)t;
}

static long hist_f(const vb_t *s, int nc, cnt_t *const *h, unsigned nb, float mn, float mx, unsigned fl) {
    if (!vb_ok(s) || !h) return V_NULL;
    for (int c = 0; c < nc; c++) if (!h[c]) return V_NULL;
    if (nb == 0 || mx < mn) return V_PARAM;
    for (int c = 0; c < nc; c++) {
        if (nc == 4 && c == 0 && (fl & F_ALFA)) continue;
        memset(h[c], 0, sizeof(cnt_t) * nb);
    }
    for (unsigned long y = 0; y < s->height; y++) {
        const float *l = (const float *)LINHA(s, y);
        for (unsigned long x = 0; x < s->width; x++)
            for (int c = 0; c < nc; c++) {
                if (nc == 4 && c == 0 && (fl & F_ALFA)) continue;
                h[c][bin_f(l[x * nc + c], nb, mn, mx)]++;
            }
    }
    return 0;
}
long vImageHistogramCalculation_PlanarF(const vb_t *s, cnt_t *h, unsigned nb, float mn, float mx, unsigned fl) {
    cnt_t *hs[1] = {h};
    return hist_f(s, 1, hs, nb, mn, mx, fl);
}
long vImageHistogramCalculation_ARGBFFFF(const vb_t *s, cnt_t *h[4], unsigned nb, float mn, float mx, unsigned fl) {
    if (!h) return V_NULL;
    return hist_f(s, 4, h, nb, mn, mx, fl);
}

/* ---------------- motor comum ---------------- */
enum { OP_EQ, OP_CS, OP_ENDS, OP_SPEC };
typedef struct {
    int op;
    unsigned plo[4], phi[4];
    const cnt_t *des[4];
} hop_t;

static inline unsigned __int128 dif128(unsigned __int128 a, unsigned __int128 b) { return a > b ? a - b : b - a; }

/* monta o mapa nível -> saída (8 bits: 256 níveis; float: nb compartimentos) a partir do histograma */
static void mapa(const hop_t *o, int c, const cnt_t *h, unsigned nb, cnt_t tot, float *saida, int oito) {
    float top = oito ? 255.0f : 1.0f;
    if (o->op == OP_EQ) {
        cnt_t cum = 0;
        for (unsigned i = 0; i < nb; i++) {
            cum += h[i];
            if (oito) saida[i] = tot ? (float)(uint64_t)((255 * (uint64_t)cum + tot / 2) / tot) : 0;   /* sem divisão de 128 bits */
            else saida[i] = tot ? (float)cum / (float)tot : 0;
        }
        return;
    }
    if (o->op == OP_ENDS) {
        /* limiar real total*percent/100, sem arredondar (cum*100 >= total*percent) */
        uint64_t tlo = (uint64_t)tot * o->plo[c], thi = (uint64_t)tot * o->phi[c];
        unsigned lo = 0, hi = nb - 1;
        cnt_t cum = 0;
        for (unsigned i = 0; i < nb; i++) { cum += h[i]; if ((uint64_t)cum * 100 >= tlo) { lo = i; break; } }
        cum = 0;
        for (unsigned i = nb; i-- > 0;) { cum += h[i]; if ((uint64_t)cum * 100 >= thi) { hi = i; break; } }
        /* sem faixa (hi <= lo) o macOS escreve 1.0 em todo pixel float, sem a escala min..max (medido) */
        if (!oito && hi <= lo) { for (unsigned i = 0; i < nb; i++) saida[i] = 1.0f; return; }
        for (unsigned i = 0; i < nb; i++) {
            if (i >= hi) saida[i] = top;   /* com lo == hi o topo vence (medido) */
            else if (i <= lo) saida[i] = 0;
            else if (oito) saida[i] = (float)(unsigned)((double)(i - lo) * (255.0 / (double)(hi - lo)));   /* escala pré-calculada e truncada (medido) */
            else saida[i] = (float)(i - lo) / (float)(hi - lo);
        }
        return;
    }
    /* OP_SPEC */
    const cnt_t *d = o->des[c];
    cnt_t td = 0;
    for (unsigned i = 0; i < nb; i++) td += d[i];
    /* a cdf do pixel só cresce com o nível, então o melhor candidato também: dois ponteiros */
    unsigned u = 0;
    while (u < nb && !d[u]) u++;
    cnt_t cd = u < nb ? d[u] : 0, cs = 0;
    for (unsigned i = 0; i < nb; i++) {
        cs += h[i];
        unsigned __int128 alvo = (unsigned __int128)cs * td;
        for (;;) {
            unsigned v = u + 1;
            while (v < nb && !d[v]) v++;
            if (v >= nb) break;
            cnt_t cv = cd + d[v];
            /* passa ao próximo candidato se ele estiver tão perto quanto ou mais (empate vai para o maior) */
            if (dif128((unsigned __int128)cv * tot, alvo) <= dif128((unsigned __int128)cd * tot, alvo)) { u = v; cd = cv; }
            else break;
        }
        unsigned melhor = u < nb ? u : 0;
        if (oito) saida[i] = (float)melhor;
        else saida[i] = nb > 1 ? (float)melhor / (float)(nb - 1) : 0;
    }
}

/* 8 bits: Planar8 (nc 1) e ARGB8888 (nc 4) */
static long hop8(const vb_t *s, const vb_t *d, int nc, const hop_t *o, unsigned fl) {
    if (!vb_ok(s) || !vb_ok(d)) return V_NULL;
    long e = chk_sd(s, d);
    if (e) return e;
    if (o->op == OP_ENDS)
        for (int c = 0; c < nc; c++) if (o->plo[c] + o->phi[c] > 100) return V_PARAM;
    if (o->op == OP_SPEC)
        for (int c = 0; c < nc; c++) if (!o->des[c] && !(nc == 4 && c == 0 && (fl & F_ALFA))) return V_NULL;
    if (fl & F_TEMP) return 0;
    cnt_t h[4][256];
    memset(h, 0, sizeof h);
    uint8_t mn[4] = {255, 255, 255, 255}, mx[4] = {0, 0, 0, 0};
    for (unsigned long y = 0; y < s->height; y++) {
        const uint8_t *l = LINHA(s, y);
        for (unsigned long x = 0; x < s->width; x++)
            for (int c = 0; c < nc; c++) {
                uint8_t v = l[x * nc + c];
                h[c][v]++;
                if (v < mn[c]) mn[c] = v;
                if (v > mx[c]) mx[c] = v;
            }
    }
    cnt_t tot = (cnt_t)s->height * s->width;
    uint8_t lut[4][256];
    for (int c = 0; c < nc; c++) {
        if (nc == 4 && c == 0 && (fl & F_ALFA)) { for (int i = 0; i < 256; i++) lut[c][i] = (uint8_t)i; continue; }
        if (o->op == OP_CS) {
            for (int i = 0; i < 256; i++) {
                if (mx[c] <= mn[c]) lut[c][i] = (uint8_t)i;   /* imagem constante: copia (medido) */
                else if (i <= mn[c]) lut[c][i] = 0;
                else if (i >= mx[c]) lut[c][i] = 255;
                else lut[c][i] = (uint8_t)((i - mn[c]) * 255 / (mx[c] - mn[c]));
            }
            continue;
        }
        float m[256];
        mapa(o, c, h[c], 256, tot, m, 1);
        for (int i = 0; i < 256; i++) lut[c][i] = (uint8_t)m[i];
    }
    for (unsigned long y = 0; y < d->height; y++) {
        const uint8_t *a = LINHA(s, y);
        uint8_t *b = LINHA(d, y);
        for (unsigned long x = 0; x < d->width * (unsigned long)nc; x++) b[x] = lut[x % (unsigned long)nc][a[x]];
    }
    return 0;
}

/* float: PlanarF (nc 1) e ARGBFFFF (nc 4) */
static long hopf(const vb_t *s, const vb_t *d, int nc, void *tmp, unsigned nb, float mn, float mx, const hop_t *o, unsigned fl) {
    if (!vb_ok(s) || !vb_ok(d)) return V_NULL;
    long e = chk_sd(s, d);
    if (e) return e;
    if (nb == 0 || mx < mn) return V_PARAM;
    if (o->op == OP_ENDS)
        for (int c = 0; c < nc; c++) if (o->plo[c] + o->phi[c] > 100) return V_PARAM;
    if (o->op == OP_SPEC)
        for (int c = 0; c < nc; c++) if (!o->des[c] && !(nc == 4 && c == 0 && (fl & F_ALFA))) return V_NULL;
    size_t por = o->op == OP_CS ? 0 : o->op == OP_SPEC ? (size_t)nb * 20 : (size_t)nb * 12;   /* tamanhos medidos no macOS */
    if (fl & F_TEMP) return (long)(por * (size_t)nc);
    unsigned long W = d->width, H = d->height;
    float amp = mx - mn;
    if (o->op == OP_CS) {
        for (int c = 0; c < nc; c++) {
            int alfa = nc == 4 && c == 0 && (fl & F_ALFA);
            float lo = 0, hi = 0;
            int prim = 1;
            if (!alfa)
                for (unsigned long y = 0; y < H; y++) {
                    const float *l = (const float *)LINHA(s, y);
                    for (unsigned long x = 0; x < W; x++) {
                        float v = l[x * nc + c];
                        if (v != v) continue;
                        if (prim) { lo = hi = v; prim = 0; }
                        if (v < lo) lo = v;
                        if (v > hi) hi = v;
                    }
                }
            for (unsigned long y = 0; y < H; y++) {
                const float *a = (const float *)LINHA(s, y);
                float *b = (float *)LINHA(d, y);
                for (unsigned long x = 0; x < W; x++) {
                    float v = a[x * nc + c];
                    if (alfa || !(hi > lo)) { b[x * nc + c] = v; continue; }   /* imagem constante: copia (medido) */
                    float r = (v - lo) / (hi - lo);
                    b[x * nc + c] = mn + amp * r;
                }
            }
        }
        return 0;
    }
    cnt_t *h = malloc(sizeof(cnt_t) * nb + sizeof(float) * nb);
    if (!h) return V_NOMEM;
    float *m = (float *)(h + nb);
    (void)tmp;   /* a memória de trabalho do chamador não é obrigatória; usamos a nossa */
    cnt_t tot = (cnt_t)H * W;
    for (int c = 0; c < nc; c++) {
        int alfa = nc == 4 && c == 0 && (fl & F_ALFA);
        if (!alfa) {
            memset(h, 0, sizeof(cnt_t) * nb);
            for (unsigned long y = 0; y < H; y++) {
                const float *l = (const float *)LINHA(s, y);
                for (unsigned long x = 0; x < W; x++) h[bin_f(l[x * nc + c], nb, mn, mx)]++;
            }
            mapa(o, c, h, nb, tot, m, 0);
        }
        for (unsigned long y = 0; y < H; y++) {
            const float *a = (const float *)LINHA(s, y);
            float *b = (float *)LINHA(d, y);
            for (unsigned long x = 0; x < W; x++) {
                float v = a[x * nc + c];
                float r = m[bin_f(v, nb, mn, mx)];
                /* o contraste com pontas em float escreve a fração 0..1 sem levar a min..max (medido) */
                b[x * nc + c] = alfa ? v : o->op == OP_ENDS ? r : mn + amp * r;
            }
        }
    }
    free(h);
    return 0;
}

long vImageEqualization_Planar8(const vb_t *s, const vb_t *d, unsigned fl) { hop_t o = {OP_EQ}; return hop8(s, d, 1, &o, fl); }
long vImageEqualization_ARGB8888(const vb_t *s, const vb_t *d, unsigned fl) { hop_t o = {OP_EQ}; return hop8(s, d, 4, &o, fl); }
long vImageEqualization_PlanarF(const vb_t *s, const vb_t *d, void *t, unsigned nb, float mn, float mx, unsigned fl) {
    hop_t o = {OP_EQ}; return hopf(s, d, 1, t, nb, mn, mx, &o, fl);
}
long vImageEqualization_ARGBFFFF(const vb_t *s, const vb_t *d, void *t, unsigned nb, float mn, float mx, unsigned fl) {
    hop_t o = {OP_EQ}; return hopf(s, d, 4, t, nb, mn, mx, &o, fl);
}
long vImageContrastStretch_Planar8(const vb_t *s, const vb_t *d, unsigned fl) { hop_t o = {OP_CS}; return hop8(s, d, 1, &o, fl); }
long vImageContrastStretch_ARGB8888(const vb_t *s, const vb_t *d, unsigned fl) { hop_t o = {OP_CS}; return hop8(s, d, 4, &o, fl); }
long vImageContrastStretch_PlanarF(const vb_t *s, const vb_t *d, void *t, unsigned nb, float mn, float mx, unsigned fl) {
    hop_t o = {OP_CS}; return hopf(s, d, 1, t, nb, mn, mx, &o, fl);
}
long vImageContrastStretch_ARGBFFFF(const vb_t *s, const vb_t *d, void *t, unsigned nb, float mn, float mx, unsigned fl) {
    hop_t o = {OP_CS}; return hopf(s, d, 4, t, nb, mn, mx, &o, fl);
}
long vImageEndsInContrastStretch_Planar8(const vb_t *s, const vb_t *d, unsigned lo, unsigned hi, unsigned fl) {
    hop_t o = {OP_ENDS, {lo}, {hi}}; return hop8(s, d, 1, &o, fl);
}
long vImageEndsInContrastStretch_ARGB8888(const vb_t *s, const vb_t *d, const unsigned lo[4], const unsigned hi[4], unsigned fl) {
    if (!lo || !hi) return V_NULL;
    hop_t o = {OP_ENDS, {lo[0], lo[1], lo[2], lo[3]}, {hi[0], hi[1], hi[2], hi[3]}}; return hop8(s, d, 4, &o, fl);
}
long vImageEndsInContrastStretch_PlanarF(const vb_t *s, const vb_t *d, void *t, unsigned lo, unsigned hi, unsigned nb, float mn, float mx,
                                         unsigned fl) {
    hop_t o = {OP_ENDS, {lo}, {hi}}; return hopf(s, d, 1, t, nb, mn, mx, &o, fl);
}
long vImageEndsInContrastStretch_ARGBFFFF(const vb_t *s, const vb_t *d, void *t, const unsigned lo[4], const unsigned hi[4], unsigned nb,
                                          float mn, float mx, unsigned fl) {
    if (!lo || !hi) return V_NULL;
    hop_t o = {OP_ENDS, {lo[0], lo[1], lo[2], lo[3]}, {hi[0], hi[1], hi[2], hi[3]}}; return hopf(s, d, 4, t, nb, mn, mx, &o, fl);
}
long vImageHistogramSpecification_Planar8(const vb_t *s, const vb_t *d, const cnt_t *h, unsigned fl) {
    if (!h) return V_NULL;
    hop_t o = {OP_SPEC, {0}, {0}, {h}}; return hop8(s, d, 1, &o, fl);
}
long vImageHistogramSpecification_ARGB8888(const vb_t *s, const vb_t *d, const cnt_t *h[4], unsigned fl) {
    if (!h) return V_NULL;
    hop_t o = {OP_SPEC, {0}, {0}, {h[0], h[1], h[2], h[3]}}; return hop8(s, d, 4, &o, fl);
}
long vImageHistogramSpecification_PlanarF(const vb_t *s, const vb_t *d, void *t, const cnt_t *h, unsigned nb, float mn, float mx,
                                          unsigned fl) {
    if (!h) return V_NULL;
    hop_t o = {OP_SPEC, {0}, {0}, {h}}; return hopf(s, d, 1, t, nb, mn, mx, &o, fl);
}
long vImageHistogramSpecification_ARGBFFFF(const vb_t *s, const vb_t *d, void *t, const cnt_t *h[4], unsigned nb, float mn, float mx,
                                           unsigned fl) {
    if (!h) return V_NULL;
    hop_t o = {OP_SPEC, {0}, {0}, {h[0], h[1], h[2], h[3]}}; return hopf(s, d, 4, t, nb, mn, mx, &o, fl);
}
