/*
 * mOS — vImage (onda 13): curvas de tom e tabelas.
 *
 * Gama (vImageCreateGammaFunction e vImageGamma_*), gama por partes
 * (vImagePiecewiseGamma_*, vImageSymmetricPiecewiseGamma_*), polinômios e
 * funções racionais por partes, tabela interpolada 1D, multiplicação por
 * matriz em planos e a tabela multidimensional (vImageMultidimensionalTable_*
 * e vImageMultiDimensionalInterpolatedLookupTable_*).
 *
 * As fórmulas seguem a documentação dos headers do SDK (Transform.h); os
 * pontos que o header não fixa (arredondamento, comparação com a fronteira em
 * 8 bits, ordem da matriz) foram medidos contra o Accelerate do macOS em
 * testes de host.
 * Código original do mOS (MIT).
 */
#include "vimage_onda13_comum.h"

enum { T8, TQ12, TF };

static inline float ld_n(int t, const uint8_t *l, unsigned long x) {   /* valor normalizado */
    if (t == T8) return l[x] * (1.0f / 255.0f);
    if (t == TQ12) return ((const int16_t *)l)[x] * (1.0f / 4096.0f);
    return ((const float *)l)[x];
}
static inline void st_n(int t, uint8_t *l, unsigned long x, float v) {
    if (t == T8) l[x] = f2u8(v);
    else if (t == TQ12) {
        float q = v * 4096.0f;
        if (!(q > -32768.0f)) q = -32768.0f;   /* [-8, 8) */
        if (q > 32767.0f) q = 32767.0f;
        ((int16_t *)l)[x] = (int16_t)rint_l(q);
    } else ((float *)l)[x] = v;
}
static inline size_t tam_t(int t) { return t == T8 ? 1 : t == TQ12 ? 2 : 4; }

/* pow simétrica em torno da origem (-pow(|x|, y) para x < 0), como diz o header; o
 * infinito entra como FLT_MAX (medido: pow(inf, 1/2.4) dá 1.13e16 no macOS) */
static inline float pow_sim(float t, float g) {
    float a = fabsf(t);
    if (a > 3.40282347e38f) a = 3.40282347e38f;
    float r = powf(a, g);
    return t < 0 ? -r : r;
}

/* ---------------- gama por partes ---------------- */
/* q12: 1 = Q12 para Q12, 2 = Q12 para 8 bits (os dois caminhos do macOS diferem, medido) */
typedef struct { float e[3], g, l[2], fr; int sim, q12; } pg_t;

static inline float pg_f(const pg_t *p, float x) {
    if (p->sim) {
        float y = fabsf(x), t;
        if (y < p->fr) t = p->l[0] * y + p->l[1];
        else t = pow_sim(p->e[0] * y + p->e[1], p->g) + p->e[2];
        if (t < 0) t = 0;   /* um NaN passa adiante */
        return x < 0 ? -t : t;
    }
    /* Q12 para Q12: negativos sempre na reta; Q12 para 8 bits: base negativa no
     * ramo do gama satura em 255 (medido no macOS) */
    if (x < p->fr || (p->q12 == 1 && x < 0)) return p->l[0] * x + p->l[1];
    float t = p->e[0] * x + p->e[1];
    if (p->q12 == 2 && t < 0) return 3.40282347e38f;
    return pow_sim(t, p->g) + p->e[2];
}

static long pg_exec(const vb_t *s, const vb_t *d, const float *ec, float g, const float *lc, float fr, int ts, int td, int sim,
                    unsigned fl) {
    if (!s || !d || !ec || !lc) return V_NULL;
    if (fl & ~(F_SEMTILE | F_TEMP)) return V_FLAGS;
    if (fl & F_TEMP) return 0;
    long e = chk_sd(s, d);
    if (e) return e;
    pg_t p = {{ec[0], ec[1], ec[2]}, g, {lc[0], lc[1]}, fr, sim, ts == TQ12 ? (td == TQ12 ? 1 : 2) : 0};
    if (ts == T8) {   /* 256 entradas bastam */
        float tab[256];
        for (int i = 0; i < 256; i++) tab[i] = pg_f(&p, i * (1.0f / 255.0f));
        for (unsigned long y = 0; y < d->height; y++) {
            const uint8_t *a = LINHA(s, y);
            uint8_t *b = LINHA(d, y);
            for (unsigned long x = 0; x < d->width; x++) st_n(td, b, x, tab[a[x]]);
        }
        return 0;
    }
    for (unsigned long y = 0; y < d->height; y++) {
        const uint8_t *a = LINHA(s, y);
        uint8_t *b = LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) st_n(td, b, x, pg_f(&p, ld_n(ts, a, x)));
    }
    return 0;
}
/* a fronteira vem no tipo da fonte: Pixel_8 em 0..255, Pixel_16S em Q12 */
long vImagePiecewiseGamma_Planar8(const vb_t *s, const vb_t *d, const float ec[3], const float g, const float lc[2], const uint8_t fr,
                                  unsigned fl) { return pg_exec(s, d, ec, g, lc, fr * (1.0f / 255.0f), T8, T8, 0, fl); }
long vImagePiecewiseGamma_Planar8toPlanar16Q12(const vb_t *s, const vb_t *d, const float ec[3], const float g, const float lc[2],
                                               const uint8_t fr, unsigned fl) { return pg_exec(s, d, ec, g, lc, fr * (1.0f / 255.0f), T8, TQ12, 0, fl); }
long vImagePiecewiseGamma_Planar8toPlanarF(const vb_t *s, const vb_t *d, const float ec[3], const float g, const float lc[2],
                                           const uint8_t fr, unsigned fl) { return pg_exec(s, d, ec, g, lc, fr * (1.0f / 255.0f), T8, TF, 0, fl); }
long vImagePiecewiseGamma_Planar16Q12(const vb_t *s, const vb_t *d, const float ec[3], const float g, const float lc[2], const int16_t fr,
                                      unsigned fl) { return pg_exec(s, d, ec, g, lc, fr * (1.0f / 4096.0f), TQ12, TQ12, 0, fl); }
long vImagePiecewiseGamma_Planar16Q12toPlanar8(const vb_t *s, const vb_t *d, const float ec[3], const float g, const float lc[2],
                                               const int16_t fr, unsigned fl) { return pg_exec(s, d, ec, g, lc, fr * (1.0f / 4096.0f), TQ12, T8, 0, fl); }
long vImagePiecewiseGamma_PlanarF(const vb_t *s, const vb_t *d, const float ec[3], const float g, const float lc[2], const float fr,
                                  unsigned fl) { return pg_exec(s, d, ec, g, lc, fr, TF, TF, 0, fl); }
long vImagePiecewiseGamma_PlanarFtoPlanar8(const vb_t *s, const vb_t *d, const float ec[3], const float g, const float lc[2],
                                           const float fr, unsigned fl) { return pg_exec(s, d, ec, g, lc, fr, TF, T8, 0, fl); }
long vImageSymmetricPiecewiseGamma_Planar16Q12(const vb_t *s, const vb_t *d, const float ec[3], const float g, const float lc[2],
                                               const int16_t fr, unsigned fl) { return pg_exec(s, d, ec, g, lc, fr * (1.0f / 4096.0f), TQ12, TQ12, 1, fl); }
long vImageSymmetricPiecewiseGamma_PlanarF(const vb_t *s, const vb_t *d, const float ec[3], const float g, const float lc[2],
                                           const float fr, unsigned fl) { return pg_exec(s, d, ec, g, lc, fr, TF, TF, 1, fl); }

/* ---------------- polinômios e racionais por partes ---------------- */
typedef struct { const float **c, **cb; const float *b; uint32_t ord, ordb, nseg; int sim; } pp_t;

static inline float horner(const float *c, uint32_t ord, float x) {
    float r = c[ord];
    for (int i = (int)ord - 1; i >= 0; i--) r = r * x + c[i];
    return r;
}
static inline float pp_f(const pp_t *p, float x) {
    if (x != x) return x;
    float sg = 1;
    if (p->sim) { sg = x < 0 ? -1.0f : 1.0f; x = fabsf(x); }
    const float *b = p->b;
    if (x < b[0]) x = b[0];
    if (x > b[p->nseg]) x = b[p->nseg];
    uint32_t i = 0;   /* busca binária: b[i] <= x < b[i+1]; o último segmento leva b[N] */
    uint32_t lo = 0, hi = p->nseg;
    while (hi - lo > 1) {
        uint32_t m = (lo + hi) / 2;
        if (x >= b[m]) lo = m; else hi = m;
    }
    i = lo;
    float r = horner(p->c[i], p->ord, x);
    if (p->cb) r = r / horner(p->cb[i], p->ordb, x);
    return r * sg;
}
static long pp_exec(const vb_t *s, const vb_t *d, const pp_t *p, int ts, int td, unsigned fl) {
    if (!p->c || !p->b) return V_NULL;
    if (fl & F_TEMP) return 0;
    long e = chk_sd(s, d);
    if (e) return e;
    for (unsigned long y = 0; y < d->height; y++) {
        const uint8_t *a = LINHA(s, y);
        uint8_t *o = LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) {
            /* o header diz que não há /255 nem *255, mas o macOS divide a entrada de 8 bits
             * por 255; na saída de 8 bits prende a 0..255 e trunca (medido) */
            float v = ts == T8 ? a[x] * (1.0f / 255.0f) : ((const float *)a)[x];
            float r = pp_f(p, v);
            if (td == T8) {
                if (!(r > 0)) r = 0;
                if (r > 255) r = 255;
                o[x] = (uint8_t)r;
            } else ((float *)o)[x] = r;
        }
    }
    return 0;
}
long vImagePiecewisePolynomial_PlanarF(const vb_t *s, const vb_t *d, const float **c, const float *b, uint32_t ord, uint32_t l2,
                                       unsigned fl) { pp_t p = {c, 0, b, ord, 0, 1u << l2, 0}; return pp_exec(s, d, &p, TF, TF, fl); }
long vImagePiecewisePolynomial_Planar8toPlanarF(const vb_t *s, const vb_t *d, const float **c, const float *b, uint32_t ord,
                                                uint32_t l2, unsigned fl) { pp_t p = {c, 0, b, ord, 0, 1u << l2, 0}; return pp_exec(s, d, &p, T8, TF, fl); }
long vImagePiecewisePolynomial_PlanarFtoPlanar8(const vb_t *s, const vb_t *d, const float **c, const float *b, uint32_t ord,
                                                uint32_t l2, unsigned fl) { pp_t p = {c, 0, b, ord, 0, 1u << l2, 0}; return pp_exec(s, d, &p, TF, T8, fl); }
long vImageSymmetricPiecewisePolynomial_PlanarF(const vb_t *s, const vb_t *d, const float **c, const float *b, uint32_t ord,
                                                uint32_t l2, unsigned fl) { pp_t p = {c, 0, b, ord, 0, 1u << l2, 1}; return pp_exec(s, d, &p, TF, TF, fl); }
long vImagePiecewiseRational_PlanarF(const vb_t *s, const vb_t *d, const float **ct, const float **cb, const float *b, uint32_t ot,
                                     uint32_t ob, uint32_t l2, unsigned fl) {
    if (!cb) return V_NULL;
    pp_t p = {ct, cb, b, ot, ob, 1u << l2, 0};
    return pp_exec(s, d, &p, TF, TF, fl);
}

/* ---------------- função de gama ---------------- */
typedef struct { uint32_t magic; float g; int tipo; } gamaf_t;
#define GAMA_MAGIC 0x47414d41u

void *vImageCreateGammaFunction(float gamma, int tipo, unsigned fl) {
    (void)fl;
    if (tipo < 0 || tipo > 11) return 0;
    gamaf_t *f = malloc(sizeof *f);
    if (!f) return 0;
    static const float fixos[12] = {0, 0, 5.0f / 9.0f, 9.0f / 5.0f, 5.0f / 11.0f, 11.0f / 5.0f, 0, 0, 11.0f / 9.0f, 9.0f / 11.0f, 0, 0};
    f->magic = GAMA_MAGIC;
    f->tipo = tipo;
    f->g = tipo >= 2 && fixos[tipo] != 0 ? fixos[tipo] : gamma;
    return f;
}
void vImageDestroyGammaFunction(void *f) {
    if (f && ((gamaf_t *)f)->magic == GAMA_MAGIC) { ((gamaf_t *)f)->magic = 0; free(f); }
}
static inline float gama_f(const gamaf_t *f, float x) {
    if (f->tipo <= 1) {   /* precisão total, simétrica em torno de 0; o tipo 1 do macOS também não prende a [0,1] (medido) */
        float r = powf(fabsf(x), f->g);
        return x < 0 ? -r : r;
    }
    x = clampf_(x, 0, 1);   /* as variantes de meia precisão prendem a [0,1] */
    switch (f->tipo) {
    case 6: return x < 0.03928f ? x / 12.92f : powf((x + 0.055f) / 1.055f, 2.4f);
    case 7: return x < 0.00304f ? 12.92f * x : 1.055f * powf(x, 1.0f / 2.4f) - 0.055f;
    case 10: return x < 0.081f ? x / 4.5f : powf((x + 0.099f) / 1.099f, 1.0f / 0.45f);
    case 11: return x < 0.018f ? 4.5f * x : 1.099f * powf(x, 0.45f) - 0.099f;
    default: return powf(x, f->g);
    }
}
static long gama_exec(const vb_t *s, const vb_t *d, const void *gf, int ts, int td, unsigned fl) {
    if (!gf) return V_NULL;
    if (fl & F_TEMP) return 0;
    long e = chk_sd(s, d);
    if (e) return e;
    const gamaf_t *f = gf;
    float tab[256];
    if (ts == T8) for (int i = 0; i < 256; i++) tab[i] = gama_f(f, i * (1.0f / 255.0f));
    for (unsigned long y = 0; y < d->height; y++) {
        const uint8_t *a = LINHA(s, y);
        uint8_t *o = LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) {
            float r = ts == T8 ? tab[a[x]] : gama_f(f, ((const float *)a)[x]);
            if (td == T8) o[x] = f2u8(r); else ((float *)o)[x] = r;
        }
    }
    return 0;
}
long vImageGamma_Planar8toPlanarF(const vb_t *s, const vb_t *d, const void *g, unsigned fl) { return gama_exec(s, d, g, T8, TF, fl); }
long vImageGamma_PlanarFtoPlanar8(const vb_t *s, const vb_t *d, const void *g, unsigned fl) { return gama_exec(s, d, g, TF, T8, fl); }
long vImageGamma_PlanarF(const vb_t *s, const vb_t *d, const void *g, unsigned fl) { return gama_exec(s, d, g, TF, TF, fl); }

/* ---------------- tabela 1D interpolada ---------------- */
long vImageInterpolatedLookupTable_PlanarF(const vb_t *s, const vb_t *d, const float *tab, unsigned long n, float maxf, float minf,
                                           unsigned fl) {
    if (!tab) return V_NULL;
    if (fl & F_TEMP) return 0;
    long e = chk_sd(s, d);
    if (e) return e;
    if (n == 0 || !(maxf > minf)) return V_PARAM;
    float nm1 = (float)(n - 1), amp = maxf - minf;
    for (unsigned long y = 0; y < d->height; y++) {
        const float *a = (const float *)LINHA(s, y);
        float *o = (float *)LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) {
            float v = a[x];
            if (v != v) { o[x] = v; continue; }   /* NaN sai NaN (medido) */
            if (v > maxf) v = maxf;
            if (v < minf) v = minf;
            float fi = nm1 * (v - minf) / amp;   /* nesta ordem, como no pseudo-código do header */
            unsigned long i = (unsigned long)fi;
            float fr = fi - (float)i;
            o[x] = tab[i] * (1.0f - fr) + tab[i + 1] * fr;
        }
    }
    return 0;
}

/* ---------------- multiplicação por matriz em planos ---------------- */
/* p'T = pT * M: M tem uma linha por plano de entrada, matrix[i * dest_planes + j] */
static long mm_chk(const vb_t *const *ss, const vb_t *const *ds, uint32_t ns, uint32_t nd, const void *m) {
    if (!ss || !ds || !m) return V_NULL;
    if (!ns || !nd) return V_PARAM;
    for (uint32_t j = 0; j < nd; j++) if (!vb_ok(ds[j])) return V_NULL;
    for (uint32_t i = 0; i < ns; i++) {
        if (!vb_ok(ss[i])) return V_NULL;
        for (uint32_t j = 0; j < nd; j++)
            if (ss[i]->height < ds[j]->height || ss[i]->width < ds[j]->width) return V_ROI;
    }
    for (uint32_t j = 1; j < nd; j++)
        if (ds[j]->height != ds[0]->height || ds[j]->width != ds[0]->width) return V_TAMANHO;
    return V_OK;
}
static long mm_int(const vb_t *const *ss, const vb_t *const *ds, uint32_t ns, uint32_t nd, const int16_t *m, int32_t dv,
                   const int16_t *pre, const int32_t *pos, int t16, unsigned fl) {
    long e = mm_chk(ss, ds, ns, nd, m);
    if (e) return e;
    if (fl & F_TEMP) return 0;
    if (dv == 0) return V_PARAM;
    unsigned long W = ds[0]->width, H = ds[0]->height;
    int32_t *ent = malloc(sizeof(int32_t) * ns * (W ? W : 1));
    if (!ent) return V_NOMEM;
    for (unsigned long y = 0; y < H; y++) {
        for (uint32_t i = 0; i < ns; i++)
            for (unsigned long x = 0; x < W; x++) {
                int32_t v = t16 ? ((const int16_t *)LINHA(ss[i], y))[x] : LINHA(ss[i], y)[x];
                ent[i * W + x] = v + (pre ? pre[i] : 0);
            }
        for (uint32_t j = 0; j < nd; j++) {
            int32_t pb = pos ? pos[j] : dv / 2;
            for (unsigned long x = 0; x < W; x++) {
                int32_t sm = pb;
                for (uint32_t i = 0; i < ns; i++) sm += ent[i * W + x] * m[i * nd + j];
                /* divisor potência de 2 vira deslocamento aritmético (piso), como no macOS (medido) */
                int32_t r = (dv > 0 && (dv & (dv - 1)) == 0) ? (sm >> __builtin_ctz((unsigned)dv)) : sm / dv;
                if (t16) ((int16_t *)LINHA(ds[j], y))[x] = sat16s(r);
                else LINHA(ds[j], y)[x] = sat8i(r);
            }
        }
    }
    free(ent);
    return 0;
}
long vImageMatrixMultiply_Planar8(const vb_t *ss[], const vb_t *ds[], uint32_t ns, uint32_t nd, const int16_t m[], int32_t dv,
                                  const int16_t *pre, const int32_t *pos, unsigned fl) {
    return mm_int((const vb_t *const *)ss, (const vb_t *const *)ds, ns, nd, m, dv, pre, pos, 0, fl);
}
long vImageMatrixMultiply_Planar16S(const vb_t *ss[], const vb_t *ds[], uint32_t ns, uint32_t nd, const int16_t m[], int32_t dv,
                                    const int16_t *pre, const int32_t *pos, unsigned fl) {
    return mm_int((const vb_t *const *)ss, (const vb_t *const *)ds, ns, nd, m, dv, pre, pos, 1, fl);
}
long vImageMatrixMultiply_PlanarF(const vb_t *ss[], const vb_t *ds[], uint32_t ns, uint32_t nd, const float m[], const float *pre,
                                  const float *pos, unsigned fl) {
    long e = mm_chk((const vb_t *const *)ss, (const vb_t *const *)ds, ns, nd, m);
    if (e) return e;
    if (fl & F_TEMP) return 0;
    unsigned long W = ds[0]->width, H = ds[0]->height;
    float *ent = malloc(sizeof(float) * ns * (W ? W : 1));
    if (!ent) return V_NOMEM;
    for (unsigned long y = 0; y < H; y++) {
        for (uint32_t i = 0; i < ns; i++)
            for (unsigned long x = 0; x < W; x++) ent[i * W + x] = ((const float *)LINHA(ss[i], y))[x] + (pre ? pre[i] : 0);
        for (uint32_t j = 0; j < nd; j++)
            for (unsigned long x = 0; x < W; x++) {
                float sm = pos ? pos[j] : 0;
                for (uint32_t i = 0; i < ns; i++) sm += ent[i * W + x] * m[i * nd + j];
                ((float *)LINHA(ds[j], y))[x] = sm;
            }
    }
    free(ent);
    return 0;
}
long vImageMatrixMultiply_ARGBFFFF(const vb_t *s, const vb_t *d, const float m[16], const float *pre, const float *pos, unsigned fl) {
    if (!m) return V_NULL;
    long e = chk_sd(s, d);
    if (e) return e;
    if (fl & F_TEMP) return 0;
    for (unsigned long y = 0; y < d->height; y++) {
        const float *a = (const float *)LINHA(s, y);
        float *o = (float *)LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) {
            float p[4], r[4];
            for (int i = 0; i < 4; i++) p[i] = a[4 * x + i] + (pre ? pre[i] : 0);
            for (int j = 0; j < 4; j++) {
                float sm = pos ? pos[j] : 0;
                for (int i = 0; i < 4; i++) sm += p[i] * m[i * 4 + j];
                r[j] = sm;
            }
            for (int j = 0; j < 4; j++) o[4 * x + j] = r[j];
        }
    }
    return 0;
}
long vImageMatrixMultiply_ARGBFFFFToPlanarF(const vb_t *s, const vb_t *d, const float m[4], const float pre[4], float pos, unsigned fl) {
    if (!m) return V_NULL;
    long e = chk_sd(s, d);
    if (e) return e;
    if (fl & F_TEMP) return 0;
    for (unsigned long y = 0; y < d->height; y++) {
        const float *a = (const float *)LINHA(s, y);
        float *o = (float *)LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) {
            float sm = pos;
            for (int i = 0; i < 4; i++) sm += (a[4 * x + i] + (pre ? pre[i] : 0)) * m[i];
            o[x] = sm;
        }
    }
    return 0;
}

/* ---------------- tabela multidimensional ---------------- */
typedef struct {
    uint32_t magic;
    int ref;
    uint32_t ns, nd;
    uint32_t n[16];      /* amostras por dimensão */
    size_t passo[16];    /* em pontos da grade */
    float *v;            /* valores em [0,1], nd por ponto */
} mdt_t;
#define MDT_MAGIC 0x4d445442u

void *vImageMultidimensionalTable_Create(const uint16_t *dados, uint32_t ns, uint32_t nd, const uint8_t *por_dim, unsigned dica,
                                         unsigned fl, long *err) {
    long e = 0;
    mdt_t *t = 0;
    if (!dados || !por_dim) e = V_NULL;
    else if (fl & ~F_SEMTILE) e = V_FLAGS;
    else if (!ns || !nd || ns > 16 || (dica & 3u) == 0 || (dica & ~3u)) e = V_PARAM;
    else {
        size_t pts = 1;
        for (uint32_t i = 0; i < ns; i++) {
            if (por_dim[i] < 2) { e = V_PARAM; break; }
            pts *= por_dim[i];
        }
        if (!e) {
            t = calloc(1, sizeof *t);
            float *v = t ? malloc(sizeof(float) * pts * nd) : 0;
            if (!v) { free(t); t = 0; e = V_NOMEM; }
            else {
                t->magic = MDT_MAGIC; t->ref = 1; t->ns = ns; t->nd = nd; t->v = v;
                /* medido no macOS: o canal c tem por_dim[ns-1-c] amostras e o último canal
                 * varia mais rápido nos dados */
                for (uint32_t i = 0; i < ns; i++) t->n[i] = por_dim[ns - 1 - i];
                size_t p = 1;
                for (int i = (int)ns - 1; i >= 0; i--) { t->passo[i] = p; p *= t->n[i]; }
                for (size_t k = 0; k < pts * nd; k++) v[k] = dados[k] * (1.0f / 65535.0f);
            }
        }
    }
    if (err) *err = e;
    return t;
}
long vImageMultidimensionalTable_Retain(void *tp) {
    mdt_t *t = tp;
    if (!t) return V_NULL;
    if (t->magic != MDT_MAGIC) return V_PARAM;
    __atomic_add_fetch(&t->ref, 1, __ATOMIC_RELAXED);
    return 0;
}
long vImageMultidimensionalTable_Release(void *tp) {
    mdt_t *t = tp;
    if (!t) return V_NULL;
    if (t->magic != MDT_MAGIC) return V_PARAM;
    if (__atomic_sub_fetch(&t->ref, 1, __ATOMIC_ACQ_REL) == 0) { t->magic = 0; free(t->v); free(t); }
    return 0;
}

/* um ponto, por interpolação multilinear. O macOS dá o mesmo resultado para os três
 * métodos (kvImageNoInterpolation, Full e Half; medido), então todos interpolam aqui.
 * Em float a entrada prende em 0 por baixo e extrapola a última célula acima de 1;
 * em Q12 prende a [0,1] (medido). */
static void mdt_ponto(const mdt_t *t, const float *in, int q12, float *out) {
    uint32_t ns = t->ns, nd = t->nd;
    size_t base = 0;
    float fr[16];
    size_t inc[16];
    for (uint32_t i = 0; i < ns; i++) {
        float v = in[i];
        if (!(v > 0)) v = 0;
        if (q12 && v > 1) v = 1;
        float fi = v * (float)(t->n[i] - 1);
        uint32_t k = fi >= (float)(t->n[i] - 1) ? t->n[i] - 2 : (uint32_t)fi;
        fr[i] = fi - (float)k;
        base += k * t->passo[i];
        inc[i] = t->passo[i];
    }
    for (uint32_t c = 0; c < nd; c++) out[c] = 0;
    for (uint32_t m = 0; m < (1u << ns); m++) {
        float w = 1;
        size_t pos = base;
        for (uint32_t i = 0; i < ns; i++) {
            if (m & (1u << i)) { w *= fr[i]; pos += inc[i]; } else w *= 1 - fr[i];
        }
        if (w == 0) continue;
        for (uint32_t c = 0; c < nd; c++) out[c] += w * t->v[pos * nd + c];
    }
}
static long mdt_exec(const vb_t *ss, const vb_t *ds, void *tp, int metodo, int q12, unsigned fl) {
    mdt_t *t = tp;
    if (!ss || !ds || !t) return V_NULL;
    if (t->magic != MDT_MAGIC) return V_PARAM;
    if (metodo < 0 || metodo > 2) return V_PARAM;
    if (fl & F_TEMP) return 0;
    for (uint32_t j = 0; j < t->nd; j++) if (!vb_ok(&ds[j])) return V_NULL;
    for (uint32_t i = 0; i < t->ns; i++) {
        if (!vb_ok(&ss[i])) return V_NULL;
        if (ss[i].height < ds[0].height || ss[i].width < ds[0].width) return V_ROI;
    }
    for (uint32_t j = 1; j < t->nd; j++)
        if (ds[j].height != ds[0].height || ds[j].width != ds[0].width) return V_TAMANHO;
    float in[16], out[64];
    float *saida = t->nd <= 64 ? out : malloc(sizeof(float) * t->nd);
    if (!saida) return V_NOMEM;
    for (unsigned long y = 0; y < ds[0].height; y++)
        for (unsigned long x = 0; x < ds[0].width; x++) {
            for (uint32_t i = 0; i < t->ns; i++)
                in[i] = q12 ? ((const int16_t *)LINHA(&ss[i], y))[x] * (1.0f / 4096.0f) : ((const float *)LINHA(&ss[i], y))[x];
            mdt_ponto(t, in, q12, saida);
            for (uint32_t j = 0; j < t->nd; j++) {
                if (q12) st_n(TQ12, LINHA(&ds[j], y), x, saida[j]);
                else ((float *)LINHA(&ds[j], y))[x] = saida[j];
            }
        }
    if (saida != out) free(saida);
    return 0;
}
long vImageMultiDimensionalInterpolatedLookupTable_PlanarF(const vb_t ss[], const vb_t ds[], void *tmp, void *t, int metodo, unsigned fl) {
    (void)tmp;
    return mdt_exec(ss, ds, t, metodo, 0, fl);
}
long vImageMultiDimensionalInterpolatedLookupTable_Planar16Q12(const vb_t ss[], const vb_t ds[], void *tmp, void *t, int metodo,
                                                                 unsigned fl) {
    (void)tmp;
    return mdt_exec(ss, ds, t, metodo, 1, fl);
}
