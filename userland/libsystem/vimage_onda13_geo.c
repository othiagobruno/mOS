/*
 * vImage (Geometry.h): cisalhamentos, rotação, warp afim, escala, warp de
 * perspectiva e os filtros de reamostragem, nos formatos que o libSystem
 * ainda não tinha (16F, 16S, 16U, FFFF, CbCr, XRGB2101010W e as variantes D/CG).
 *
 * Convenções medidas no Accelerate do macOS (sondas da onda 13):
 *  - kernel padrão Lanczos3 (sinc(t)*sinc(t/3)), Lanczos5 com
 *    kvImageHighQualityResampling; pesos normalizados para somar 1;
 *    na redução (escala < 1) o kernel alarga por 1/escala;
 *  - cisalhamento horizontal: X_d = (X_s - ox)*escala + xt + inclinação*Y_d,
 *    com X = x + 0,5 e Y_d medido de baixo para cima na altura do destino;
 *    a linha da fonte é y + oy (oy + altura_destino > altura_fonte -> erro de tamanho);
 *  - cisalhamento vertical: o mesmo com os eixos trocados, Y medido de baixo
 *    numa janela da altura do destino que começa em oy;
 *  - warp afim: (x', y') = (x, y)*[a b; c d] + (tx, ty), origem no canto
 *    inferior esquerdo, centros de pixel em +0,5;
 *  - rotação em torno do centro, sentido anti-horário; com ângulo não nulo o
 *    destino sai deslocado meio pixel à esquerda (medido), e o código repete;
 *  - escala: (x + 0,5)*razão - 0,5 por eixo, borda estendida;
 *  - perspectiva: vizinho mais próximo com arredondamento ao par, ou bilinear,
 *    em índices de pixel (X = x, Y = altura - 1 - y); exige um modo de borda só.
 * O resultado não é bit a bit o do macOS. Lá a rotação e o warp afim de ângulo
 * qualquer são decompostos em cisalhamentos: na rotação, a saída do macOS fica
 * deslocada em x por uma fração de pixel que depende do ângulo (medido de -0,5
 * a 0), e aqui o kernel é o produto separável no ponto amostrado. Com escala
 * diferente de 1, o macOS quantiza as fases do kernel e a diferença fica na
 * ordem de 1e-3 em float.
 */
#include <stdint.h>
#include <stddef.h>
#include "vimage_onda13_comum.h"

enum { T8, T16U, T16S, T16F, TF, TW10 };
typedef struct { int nc, t, bpp; } pf_t;

static const pf_t PF_P8 = {1, T8, 1}, PF_P16U = {1, T16U, 2}, PF_P16S = {1, T16S, 2}, PF_P16F = {1, T16F, 2},
                  PF_PF = {1, TF, 4}, PF_C8 = {2, T8, 2}, PF_C16U = {2, T16U, 4}, PF_C16S = {2, T16S, 4},
                  PF_C16F = {2, T16F, 4}, PF_A8 = {4, T8, 4}, PF_A16U = {4, T16U, 8}, PF_A16S = {4, T16S, 8},
                  PF_A16F = {4, T16F, 8}, PF_AF = {4, TF, 16}, PF_W10 = {3, TW10, 4};

static inline float ld_px(const pf_t *f, const uint8_t *p, int c) {
    switch (f->t) {
    case T8: return (float)p[c];
    case T16U: return (float)((const uint16_t *)p)[c];
    case T16S: return (float)((const int16_t *)p)[c];
    case T16F: return h2f(((const uint16_t *)p)[c]);
    case TF: return ((const float *)p)[c];
    default: { uint32_t w; memcpy(&w, p, 4); return (float)((w >> (20 - 10 * c)) & 1023u); }
    }
}
static inline void st_px(const pf_t *f, uint8_t *p, int c, float v) {
    switch (f->t) {
    case T8: p[c] = sat8i(rint_l(v)); break;
    case T16U: ((uint16_t *)p)[c] = sat16u(rint_l(v)); break;
    case T16S: ((int16_t *)p)[c] = sat16s(rint_l(v)); break;
    case T16F: ((uint16_t *)p)[c] = f2h(v); break;
    case TF: ((float *)p)[c] = v; break;
    default: {
        uint32_t w;
        memcpy(&w, p, 4);
        if (c == 0) w = 0;              /* os 2 bits altos saem zerados, como no macOS */
        long q = rint_l(v);
        q = q < 0 ? 0 : q > 1023 ? 1023 : q;
        w |= (uint32_t)q << (20 - 10 * c);
        memcpy(p, &w, 4);
    }
    }
}

/* ---- kernels ---- */
#define RF_MAGIC 0x52464c54u      /* filtro do vImageNewResamplingFilter (accelerate_corpus2.c) */
#define RF_MAGIC_FN 0x52464c55u   /* filtro de função escrito no buffer do chamador */
#define RF_FASES 64
typedef struct { uint32_t magic; float escala; unsigned flags; } rf_padrao_t;
typedef struct { uint32_t magic; float escala, largura; uint32_t ntaps, fases, flags; } rf_fn_t;

typedef struct {
    float esc, ks;   /* escala do filtro e fator do kernel (min(esc,1)) */
    int a;           /* meia largura do Lanczos, ou 0 para tabela */
    const float *tab; int ntaps, h;
} kern_t;

static inline double sinc_(double x) {
    if (x == 0) return 1.0;
    double px = 3.14159265358979323846 * x;
    return sin(px) / px;
}
static inline double lanczos(double t, int a) {
    if (t <= -a || t >= a) return 0;
    return sinc_(t) * sinc_(t / a);
}

static long kern_de_filtro(const void *f, kern_t *k) {
    if (!f) return V_PARAM;
    uint32_t m;
    memcpy(&m, f, 4);
    if (m == RF_MAGIC) {
        const rf_padrao_t *p = (const rf_padrao_t *)f;
        if (!(p->escala > 0)) return V_PARAM;
        k->esc = p->escala; k->a = (p->flags & F_ALTAQ) ? 5 : 3; k->tab = 0;
    } else if (m == RF_MAGIC_FN) {
        const rf_fn_t *p = (const rf_fn_t *)f;
        k->esc = p->escala; k->a = 0; k->tab = (const float *)(p + 1);
        k->ntaps = (int)p->ntaps; k->h = (int)p->ntaps / 2 - 1;
    } else return V_PARAM;
    k->ks = k->esc < 1 ? k->esc : 1;
    return V_OK;
}
static inline void kern_lanczos(kern_t *k, double esc, int hq) {
    k->esc = (float)esc; k->ks = esc < 1 ? (float)esc : 1; k->a = hq ? 5 : 3; k->tab = 0;
}
static inline int kern_max(const kern_t *k) {
    if (!k->a) return k->ntaps;
    return 2 * (int)ceil(k->a / k->ks) + 2;
}
/* pesos para amostrar em u (coordenada de centro de pixel na fonte); devolve
 * o primeiro índice e o número de taps */
static int pesos(const kern_t *k, double u, float *w, long *i0) {
    if (!k->a) {
        double fl = floor(u);
        int ph = (int)rint_l((u - fl) * RF_FASES);
        if (ph >= RF_FASES) { ph = 0; fl += 1; }
        *i0 = (long)fl - k->h;
        memcpy(w, k->tab + (size_t)ph * k->ntaps, sizeof(float) * (size_t)k->ntaps);
        return k->ntaps;
    }
    double R = k->a / k->ks;
    long a0 = (long)ceil(u - R), a1 = (long)floor(u + R);
    int n = 0;
    double soma = 0;
    for (long i = a0; i <= a1; i++) {
        double v = lanczos((i - u) * k->ks, k->a);
        w[n++] = (float)v;
        soma += v;
    }
    if (soma != 0)
        for (int j = 0; j < n; j++) w[j] = (float)(w[j] / soma);
    *i0 = a0;
    return n;
}

typedef struct { const vb_t *s; const pf_t *f; int estende; float bg[4]; } fonte_t;
static void bg_de(const pf_t *f, const void *bg, float *o) {
    for (int c = 0; c < 4; c++) o[c] = 0;
    if (bg)
        for (int c = 0; c < f->nc; c++) o[c] = ld_px(f, (const uint8_t *)bg, c);
}
/* lê o canal c do pixel (x, y) com borda estendida ou cor de fundo */
static inline float px_at(const fonte_t *F, long x, long y, int c) {
    long w = (long)F->s->width, h = (long)F->s->height;
    if (x < 0 || y < 0 || x >= w || y >= h) {
        if (!F->estende) return F->bg[c];
        x = x < 0 ? 0 : x >= w ? w - 1 : x;
        y = y < 0 ? 0 : y >= h ? h - 1 : y;
    }
    return ld_px(F->f, LINHA(F->s, y) + (size_t)x * F->f->bpp, c);
}

static long cab_geo(const vb_t *s, const vb_t *d) {
    if (!s || !d || !s->data || !d->data) return V_NULL;
    if (s->data == d->data) return V_FORA;     /* não funciona no mesmo buffer */
    return V_OK;
}

/* ---- cisalhamentos ---- */
static long shear(int vert, const vb_t *s, const vb_t *d, unsigned long ox, unsigned long oy, double tr, double incl,
                  const void *filtro, const void *bg, unsigned fl, const pf_t *pf) {
    if (fl & F_TEMP) return 0;
    long e = cab_geo(s, d);
    if (e) return e;
    kern_t k;
    if ((e = kern_de_filtro(filtro, &k))) return e;
    if (!vert && oy + d->height > s->height) return V_TAMANHO;
    if (vert && ox + d->width > s->width) return V_TAMANHO;
    fonte_t F = {s, pf, (fl & F_ESTENDE) != 0, {0, 0, 0, 0}};
    bg_de(pf, bg, F.bg);
    float *w = malloc(sizeof(float) * (size_t)kern_max(&k));
    if (!w) return V_NOMEM;
    double dh = (double)d->height;
    for (unsigned long y = 0; y < d->height; y++) {
        uint8_t *out = LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) {
            float acc[4] = {0, 0, 0, 0};
            long i0;
            int n;
            if (!vert) {
                double u = ((x + 0.5) - tr - incl * (dh - y - 0.5)) / k.esc - 0.5 + (double)ox;
                n = pesos(&k, u, w, &i0);
                for (int j = 0; j < n; j++)
                    for (int c = 0; c < pf->nc; c++) acc[c] += w[j] * px_at(&F, i0 + j, (long)(oy + y), c);
            } else {
                double yd = dh - y - 0.5;
                double v = (double)oy + dh - (yd - tr - incl * (x + 0.5)) / k.esc - 0.5;
                n = pesos(&k, v, w, &i0);
                for (int j = 0; j < n; j++)
                    for (int c = 0; c < pf->nc; c++) acc[c] += w[j] * px_at(&F, (long)(ox + x), i0 + j, c);
            }
            for (int c = 0; c < pf->nc; c++) st_px(pf, out + x * pf->bpp, c, acc[c]);
        }
    }
    free(w);
    return V_OK;
}

#define SHEAR_PTR(NOME, VERT, TT, PF, BGT)                                                                      \
    long NOME(const vb_t *s, const vb_t *d, unsigned long ox, unsigned long oy, TT tr, TT incl, const void *f, \
              BGT bg, unsigned fl) { return shear(VERT, s, d, ox, oy, tr, incl, f, bg, fl, &PF); }
#define SHEAR_VAL(NOME, VERT, TT, PF, BGT)                                                                      \
    long NOME(const vb_t *s, const vb_t *d, unsigned long ox, unsigned long oy, TT tr, TT incl, const void *f, \
              BGT bg, unsigned fl) { return shear(VERT, s, d, ox, oy, tr, incl, f, &bg, fl, &PF); }

SHEAR_PTR(vImageHorizontalShear_ARGB16F, 0, float, PF_A16F, const uint16_t *)
SHEAR_PTR(vImageHorizontalShear_ARGB16S, 0, float, PF_A16S, const int16_t *)
SHEAR_PTR(vImageHorizontalShear_ARGB16U, 0, float, PF_A16U, const uint16_t *)
SHEAR_PTR(vImageHorizontalShear_ARGB8888, 0, float, PF_A8, const uint8_t *)
SHEAR_PTR(vImageHorizontalShear_ARGBFFFF, 0, float, PF_AF, const float *)
SHEAR_PTR(vImageHorizontalShear_CbCr16F, 0, float, PF_C16F, const uint16_t *)
SHEAR_PTR(vImageHorizontalShear_CbCr16S, 0, float, PF_C16S, const int16_t *)
SHEAR_PTR(vImageHorizontalShear_CbCr16U, 0, float, PF_C16U, const uint16_t *)
SHEAR_PTR(vImageHorizontalShear_CbCr8, 0, float, PF_C8, const uint8_t *)
SHEAR_VAL(vImageHorizontalShear_Planar16F, 0, float, PF_P16F, uint16_t)
SHEAR_VAL(vImageHorizontalShear_Planar16S, 0, float, PF_P16S, int16_t)
SHEAR_VAL(vImageHorizontalShear_Planar16U, 0, float, PF_P16U, uint16_t)
SHEAR_VAL(vImageHorizontalShear_PlanarF, 0, float, PF_PF, float)
SHEAR_VAL(vImageHorizontalShear_XRGB2101010W, 0, float, PF_W10, uint32_t)
SHEAR_PTR(vImageHorizontalShearD_ARGB16F, 0, double, PF_A16F, const uint16_t *)
SHEAR_PTR(vImageHorizontalShearD_ARGB16S, 0, double, PF_A16S, const int16_t *)
SHEAR_PTR(vImageHorizontalShearD_ARGB16U, 0, double, PF_A16U, const uint16_t *)
SHEAR_PTR(vImageHorizontalShearD_ARGB8888, 0, double, PF_A8, const uint8_t *)
SHEAR_PTR(vImageHorizontalShearD_ARGBFFFF, 0, double, PF_AF, const float *)
SHEAR_PTR(vImageHorizontalShearD_CbCr16F, 0, double, PF_C16F, const uint16_t *)
SHEAR_PTR(vImageHorizontalShearD_CbCr16S, 0, double, PF_C16S, const int16_t *)
SHEAR_PTR(vImageHorizontalShearD_CbCr16U, 0, double, PF_C16U, const uint16_t *)
SHEAR_VAL(vImageHorizontalShearD_Planar16F, 0, double, PF_P16F, uint16_t)
SHEAR_VAL(vImageHorizontalShearD_Planar8, 0, double, PF_P8, uint8_t)
SHEAR_VAL(vImageHorizontalShearD_PlanarF, 0, double, PF_PF, float)

SHEAR_PTR(vImageVerticalShear_ARGB16F, 1, float, PF_A16F, const uint16_t *)
SHEAR_PTR(vImageVerticalShear_ARGB16S, 1, float, PF_A16S, const int16_t *)
SHEAR_PTR(vImageVerticalShear_ARGB16U, 1, float, PF_A16U, const uint16_t *)
SHEAR_PTR(vImageVerticalShear_ARGB8888, 1, float, PF_A8, const uint8_t *)
SHEAR_PTR(vImageVerticalShear_ARGBFFFF, 1, float, PF_AF, const float *)
SHEAR_PTR(vImageVerticalShear_CbCr16F, 1, float, PF_C16F, const uint16_t *)
SHEAR_PTR(vImageVerticalShear_CbCr16S, 1, float, PF_C16S, const int16_t *)
SHEAR_PTR(vImageVerticalShear_CbCr16U, 1, float, PF_C16U, const uint16_t *)
SHEAR_PTR(vImageVerticalShear_CbCr8, 1, float, PF_C8, const uint8_t *)
SHEAR_VAL(vImageVerticalShear_Planar16F, 1, float, PF_P16F, uint16_t)
SHEAR_VAL(vImageVerticalShear_Planar16S, 1, float, PF_P16S, int16_t)
SHEAR_VAL(vImageVerticalShear_Planar16U, 1, float, PF_P16U, uint16_t)
SHEAR_VAL(vImageVerticalShear_PlanarF, 1, float, PF_PF, float)
SHEAR_VAL(vImageVerticalShear_XRGB2101010W, 1, float, PF_W10, uint32_t)
SHEAR_PTR(vImageVerticalShearD_ARGB16F, 1, double, PF_A16F, const uint16_t *)
SHEAR_PTR(vImageVerticalShearD_ARGB16S, 1, double, PF_A16S, const int16_t *)
SHEAR_PTR(vImageVerticalShearD_ARGB16U, 1, double, PF_A16U, const uint16_t *)
SHEAR_PTR(vImageVerticalShearD_ARGB8888, 1, double, PF_A8, const uint8_t *)
SHEAR_PTR(vImageVerticalShearD_ARGBFFFF, 1, double, PF_AF, const float *)
SHEAR_PTR(vImageVerticalShearD_CbCr16F, 1, double, PF_C16F, const uint16_t *)
SHEAR_PTR(vImageVerticalShearD_CbCr16S, 1, double, PF_C16S, const int16_t *)
SHEAR_PTR(vImageVerticalShearD_CbCr16U, 1, double, PF_C16U, const uint16_t *)
SHEAR_VAL(vImageVerticalShearD_Planar16F, 1, double, PF_P16F, uint16_t)
SHEAR_VAL(vImageVerticalShearD_Planar8, 1, double, PF_P8, uint8_t)
SHEAR_VAL(vImageVerticalShearD_PlanarF, 1, double, PF_PF, float)

/* ---- warp genérico: para cada pixel do destino, um ponto da fonte ---- */
typedef struct { double m[6]; int rot; } mapa_t;   /* x_s = m0*X + m1*Y + m2, y_s = m3*X + m4*Y + m5 */

static long warp2d(const vb_t *s, const vb_t *d, const mapa_t *M, double ksx, double ksy, const void *bg,
                   unsigned fl, const pf_t *pf) {
    fonte_t F = {s, pf, (fl & F_ESTENDE) != 0, {0, 0, 0, 0}};
    bg_de(pf, bg, F.bg);
    kern_t kx, ky;
    int hq = (fl & F_ALTAQ) != 0;
    kern_lanczos(&kx, ksx, hq);
    kern_lanczos(&ky, ksy, hq);
    float *wx = malloc(sizeof(float) * (size_t)(kern_max(&kx) + kern_max(&ky)));
    if (!wx) return V_NOMEM;
    float *wy = wx + kern_max(&kx);
    for (unsigned long y = 0; y < d->height; y++) {
        uint8_t *out = LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) {
            double X = x + 0.5 + (M->rot ? 0.5 : 0), Y = (double)d->height - y - 0.5;
            double us = M->m[0] * X + M->m[1] * Y + M->m[2], vs = M->m[3] * X + M->m[4] * Y + M->m[5];
            long ix, iy;
            int nx = pesos(&kx, us, wx, &ix), ny = pesos(&ky, vs, wy, &iy);
            float acc[4] = {0, 0, 0, 0};
            for (int b = 0; b < ny; b++) {
                if (wy[b] == 0) continue;
                for (int a = 0; a < nx; a++) {
                    float ww = wx[a] * wy[b];
                    if (ww == 0) continue;
                    for (int c = 0; c < pf->nc; c++) acc[c] += ww * px_at(&F, ix + a, iy + b, c);
                }
            }
            for (int c = 0; c < pf->nc; c++) st_px(pf, out + x * pf->bpp, c, acc[c]);
        }
    }
    free(wx);
    return V_OK;
}

/* transformação de origem inferior esquerda para o mapa em índices de pixel */
static long afim(const vb_t *s, const vb_t *d, const double t[6], const void *bg, unsigned fl, const pf_t *pf) {
    if (fl & F_TEMP) return 0;
    long e = cab_geo(s, d);
    if (e) return e;
    double a = t[0], b = t[1], c = t[2], dd = t[3], tx = t[4], ty = t[5];
    double det = a * dd - b * c;
    if (det == 0 || det != det) return V_PARAM;
    /* X_s = ( dd*(X-tx) - c*(Y-ty))/det ; Y_s = (-b*(X-tx) + a*(Y-ty))/det ; x_s = X_s - 0,5 ; y_s = sh - Y_s - 0,5 */
    mapa_t M;
    M.rot = 0;
    M.m[0] = dd / det; M.m[1] = -c / det; M.m[2] = (-dd * tx + c * ty) / det - 0.5;
    double sh = (double)s->height;
    M.m[3] = b / det; M.m[4] = -a / det; M.m[5] = sh - 0.5 - (b * tx - a * ty) / det;
    double lx = sqrt(dd * dd + b * b) / fabs(det), ly = sqrt(c * c + a * a) / fabs(det);
    return warp2d(s, d, &M, lx > 1 ? 1 / lx : 1, ly > 1 ? 1 / ly : 1, bg, fl, pf);
}
typedef struct { float a, b, c, d, tx, ty; } aff_f;
typedef struct { double a, b, c, d, tx, ty; } aff_d;

#define AFIM_F(NOME, PF, BGT, BGP)                                                                             \
    long NOME(const vb_t *s, const vb_t *d, void *tmp, const aff_f *t, BGT bg, unsigned fl) {               \
        (void)tmp;                                                                                          \
        if (!t) return (fl & F_TEMP) ? 0 : V_NULL;                                                          \
        double m[6] = {t->a, t->b, t->c, t->d, t->tx, t->ty};                                               \
        return afim(s, d, m, BGP, fl, &PF);                                                                 \
    }
#define AFIM_D(NOME, PF, BGT, BGP)                                                                             \
    long NOME(const vb_t *s, const vb_t *d, void *tmp, const aff_d *t, BGT bg, unsigned fl) {               \
        (void)tmp;                                                                                          \
        if (!t) return (fl & F_TEMP) ? 0 : V_NULL;                                                          \
        double m[6] = {t->a, t->b, t->c, t->d, t->tx, t->ty};                                               \
        return afim(s, d, m, BGP, fl, &PF);                                                                 \
    }
AFIM_F(vImageAffineWarp_ARGB16F, PF_A16F, const uint16_t *, bg)
AFIM_F(vImageAffineWarp_ARGB16S, PF_A16S, const int16_t *, bg)
AFIM_F(vImageAffineWarp_ARGB16U, PF_A16U, const uint16_t *, bg)
AFIM_F(vImageAffineWarp_ARGB8888, PF_A8, const uint8_t *, bg)
AFIM_F(vImageAffineWarp_ARGBFFFF, PF_AF, const float *, bg)
AFIM_F(vImageAffineWarp_CbCr16F, PF_C16F, const uint16_t *, bg)
AFIM_F(vImageAffineWarp_Planar16F, PF_P16F, uint16_t, &bg)
AFIM_F(vImageAffineWarp_Planar8, PF_P8, uint8_t, &bg)
AFIM_F(vImageAffineWarp_PlanarF, PF_PF, float, &bg)
AFIM_D(vImageAffineWarpD_ARGB16F, PF_A16F, const uint16_t *, bg)
AFIM_D(vImageAffineWarpD_ARGB16S, PF_A16S, const int16_t *, bg)
AFIM_D(vImageAffineWarpD_ARGB16U, PF_A16U, const uint16_t *, bg)
AFIM_D(vImageAffineWarpD_ARGB8888, PF_A8, const uint8_t *, bg)
AFIM_D(vImageAffineWarpD_ARGBFFFF, PF_AF, const float *, bg)
AFIM_D(vImageAffineWarpD_CbCr16F, PF_C16F, const uint16_t *, bg)
AFIM_D(vImageAffineWarpD_Planar16F, PF_P16F, uint16_t, &bg)
AFIM_D(vImageAffineWarpD_Planar8, PF_P8, uint8_t, &bg)
AFIM_D(vImageAffineWarpD_PlanarF, PF_PF, float, &bg)
/* vImage_CGAffineTransform usa CGFloat (double nas arquiteturas de 64 bits) */
AFIM_D(vImageAffineWarpCG_ARGB16S, PF_A16S, const int16_t *, bg)
AFIM_D(vImageAffineWarpCG_ARGB16U, PF_A16U, const uint16_t *, bg)
AFIM_D(vImageAffineWarpCG_ARGBFFFF, PF_AF, const float *, bg)
AFIM_D(vImageAffineWarpCG_PlanarF, PF_PF, float, &bg)

/* ---- rotação em torno do centro ---- */
static long rotaciona(const vb_t *s, const vb_t *d, double ang, const void *bg, unsigned fl, const pf_t *pf) {
    if (fl & F_TEMP) return 0;
    long e = cab_geo(s, d);
    if (e) return e;
    if (ang != ang) return V_PARAM;
    double co = cos(ang), si = sin(ang);
    double cxs = s->width / 2.0, cys = s->height / 2.0, cxd = d->width / 2.0, cyd = d->height / 2.0;
    /* (X,Y) no destino -> relativo ao centro -> gira por -ang -> fonte (x_s, y_s) */
    mapa_t M;
    M.rot = ang != 0;
    M.m[0] = co; M.m[1] = si; M.m[2] = -co * cxd - si * cyd + cxs - 0.5;
    double sh = (double)s->height;
    /* Y_s = -si*rx + co*ry + cys ; y_s = sh - Y_s - 0,5 */
    M.m[3] = si; M.m[4] = -co; M.m[5] = sh - 0.5 - cys - si * cxd + co * cyd;
    return warp2d(s, d, &M, 1, 1, bg, fl, pf);
}
#define ROT_PTR(NOME, PF, BGT) \
    long NOME(const vb_t *s, const vb_t *d, void *tmp, float ang, BGT bg, unsigned fl) { (void)tmp; return rotaciona(s, d, ang, bg, fl, &PF); }
#define ROT_VAL(NOME, PF, BGT) \
    long NOME(const vb_t *s, const vb_t *d, void *tmp, float ang, BGT bg, unsigned fl) { (void)tmp; return rotaciona(s, d, ang, &bg, fl, &PF); }
ROT_PTR(vImageRotate_ARGB16F, PF_A16F, const uint16_t *)
ROT_PTR(vImageRotate_ARGB16S, PF_A16S, const int16_t *)
ROT_PTR(vImageRotate_ARGB16U, PF_A16U, const uint16_t *)
ROT_PTR(vImageRotate_ARGBFFFF, PF_AF, const float *)
ROT_PTR(vImageRotate_CbCr16F, PF_C16F, const uint16_t *)
ROT_VAL(vImageRotate_Planar16F, PF_P16F, uint16_t)
ROT_VAL(vImageRotate_PlanarF, PF_PF, float)

/* ---- escala em duas passadas separáveis ---- */
static long escala(const vb_t *s, const vb_t *d, unsigned fl, const pf_t *pf) {
    if (fl & F_TEMP) return 0;
    long e = cab_geo(s, d);
    if (e) return e;
    if (!s->width || !s->height || !d->width || !d->height) return V_TAMANHO;
    kern_t kx, ky;
    int hq = (fl & F_ALTAQ) != 0;
    kern_lanczos(&kx, (double)d->width / s->width, hq);
    kern_lanczos(&ky, (double)d->height / s->height, hq);
    size_t nc = (size_t)pf->nc;
    float *tmp = malloc(sizeof(float) * s->height * d->width * nc);
    float *w = malloc(sizeof(float) * (size_t)(kern_max(&kx) + kern_max(&ky)));
    if (!tmp || !w) { free(tmp); free(w); return V_NOMEM; }
    fonte_t F = {s, pf, 1, {0, 0, 0, 0}};
    for (unsigned long x = 0; x < d->width; x++) {
        long i0;
        int n = pesos(&kx, (x + 0.5) / kx.esc - 0.5, w, &i0);
        for (unsigned long y = 0; y < s->height; y++) {
            float *o = tmp + (y * d->width + x) * nc;
            for (size_t c = 0; c < nc; c++) o[c] = 0;
            for (int j = 0; j < n; j++)
                for (size_t c = 0; c < nc; c++) o[c] += w[j] * px_at(&F, i0 + j, (long)y, (int)c);
        }
    }
    long H = (long)s->height;
    for (unsigned long y = 0; y < d->height; y++) {
        long i0;
        int n = pesos(&ky, (y + 0.5) / ky.esc - 0.5, w, &i0);
        uint8_t *out = LINHA(d, y);
        for (unsigned long x = 0; x < d->width; x++) {
            float acc[4] = {0, 0, 0, 0};
            for (int j = 0; j < n; j++) {
                long yy = i0 + j;
                yy = yy < 0 ? 0 : yy >= H ? H - 1 : yy;
                const float *p = tmp + ((size_t)yy * d->width + x) * nc;
                for (size_t c = 0; c < nc; c++) acc[c] += w[j] * p[c];
            }
            for (size_t c = 0; c < nc; c++) st_px(pf, out + x * pf->bpp, (int)c, acc[c]);
        }
    }
    free(tmp);
    free(w);
    return V_OK;
}
#define ESCALA(NOME, PF) long NOME(const vb_t *s, const vb_t *d, void *tmp, unsigned fl) { (void)tmp; return escala(s, d, fl, &PF); }
ESCALA(vImageScale_ARGB16F, PF_A16F)
ESCALA(vImageScale_ARGB16S, PF_A16S)
ESCALA(vImageScale_CbCr16F, PF_C16F)
ESCALA(vImageScale_Planar16F, PF_P16F)
ESCALA(vImageScale_Planar16S, PF_P16S)
ESCALA(vImageScale_XRGB2101010W, PF_W10)

/* ---- perspectiva ---- */
typedef struct { float a, b, c, d, tx, ty, vx, vy, v; } persp_t;

static long perspectiva(const vb_t *s, const vb_t *d, const persp_t *t, int interp, const void *bg, unsigned fl,
                        const pf_t *pf) {
    if (fl & F_TEMP) return 0;
    long e = cab_geo(s, d);
    if (e) return e;
    if (!t) return V_NULL;
    int nb = ((fl & F_FUNDO) != 0) + ((fl & F_ESTENDE) != 0);
    if (nb != 1 || (interp != 0 && interp != 1)) return V_PARAM;
    /* [X' Y' W'] = [X Y 1] * M ; inverte M (3x3) */
    double m[9] = {t->a, t->b, t->vx, t->c, t->d, t->vy, t->tx, t->ty, t->v};
    double A = m[4] * m[8] - m[5] * m[7], B = -(m[3] * m[8] - m[5] * m[6]), C = m[3] * m[7] - m[4] * m[6];
    double det = m[0] * A + m[1] * B + m[2] * C;
    if (det == 0 || det != det) return V_PARAM;
    double iv[9] = {A / det, -(m[1] * m[8] - m[2] * m[7]) / det, (m[1] * m[5] - m[2] * m[4]) / det,
                    B / det, (m[0] * m[8] - m[2] * m[6]) / det, -(m[0] * m[5] - m[2] * m[3]) / det,
                    C / det, -(m[0] * m[7] - m[1] * m[6]) / det, (m[0] * m[4] - m[1] * m[3]) / det};
    fonte_t F = {s, pf, (fl & F_ESTENDE) != 0, {0, 0, 0, 0}};
    bg_de(pf, bg, F.bg);
    /* aqui o macOS usa índices de pixel sem o meio pixel: X = x, Y = altura - 1 - y (medido) */
    double sh = (double)s->height - 1;
    for (unsigned long y = 0; y < d->height; y++) {
        uint8_t *out = LINHA(d, y);
        double Y = (double)d->height - 1 - y;
        for (unsigned long x = 0; x < d->width; x++) {
            double X = (double)x;
            /* em float, como o macOS: muda o desempate do vizinho mais próximo */
            float xs = (float)X * (float)iv[0] + (float)Y * (float)iv[3] + (float)iv[6];
            float ys = (float)X * (float)iv[1] + (float)Y * (float)iv[4] + (float)iv[7];
            float ws = (float)X * (float)iv[2] + (float)Y * (float)iv[5] + (float)iv[8];
            float acc[4] = {0, 0, 0, 0};
            if (ws == 0) {
                for (int c = 0; c < pf->nc; c++) acc[c] = F.bg[c];
            } else {
                float u = xs / ws, v = (float)sh - ys / ws;
                if (!interp) {
                    long ix = rint_l(u), iy = rint_l(v);
                    for (int c = 0; c < pf->nc; c++) acc[c] = px_at(&F, ix, iy, c);
                } else {
                    double fu = floor(u), fv = floor(v);
                    long ix = (long)fu, iy = (long)fv;
                    float ax = (float)(u - fu), ay = (float)(v - fv);
                    for (int c = 0; c < pf->nc; c++) {
                        float p00 = px_at(&F, ix, iy, c), p10 = px_at(&F, ix + 1, iy, c);
                        float p01 = px_at(&F, ix, iy + 1, c), p11 = px_at(&F, ix + 1, iy + 1, c);
                        acc[c] = (p00 * (1 - ax) + p10 * ax) * (1 - ay) + (p01 * (1 - ax) + p11 * ax) * ay;
                    }
                }
            }
            for (int c = 0; c < pf->nc; c++) st_px(pf, out + x * pf->bpp, c, acc[c]);
        }
    }
    return V_OK;
}
#define PERSP_PTR(NOME, PF, BGT) \
    long NOME(const vb_t *s, const vb_t *d, void *tmp, const persp_t *t, int interp, BGT bg, unsigned fl) { (void)tmp; return perspectiva(s, d, t, interp, bg, fl, &PF); }
#define PERSP_VAL(NOME, PF, BGT) \
    long NOME(const vb_t *s, const vb_t *d, void *tmp, const persp_t *t, int interp, BGT bg, unsigned fl) { (void)tmp; return perspectiva(s, d, t, interp, &bg, fl, &PF); }
PERSP_PTR(vImagePerspectiveWarp_ARGB16F, PF_A16F, const uint16_t *)
PERSP_PTR(vImagePerspectiveWarp_ARGB16U, PF_A16U, const uint16_t *)
PERSP_PTR(vImagePerspectiveWarp_ARGB8888, PF_A8, const uint8_t *)
PERSP_VAL(vImagePerspectiveWarp_Planar16F, PF_P16F, uint16_t)
PERSP_VAL(vImagePerspectiveWarp_Planar16U, PF_P16U, uint16_t)
PERSP_VAL(vImagePerspectiveWarp_Planar8, PF_P8, uint8_t)

/* homografia que leva os 4 pontos da fonte aos 4 do destino, com v = 1:
 * x' = (a x + c y + tx)/w, y' = (b x + d y + ty)/w, w = vx x + vy y + 1 */
long vImageGetPerspectiveWarp(const float sp[4][2], const float dp[4][2], persp_t *t, unsigned fl) {
    (void)fl;
    if (!sp || !dp || !t) return V_NULL;
    double A[8][9];
    for (int i = 0; i < 4; i++) {
        double x = sp[i][0], y = sp[i][1], X = dp[i][0], Y = dp[i][1];
        double r0[9] = {x, y, 1, 0, 0, 0, -X * x, -X * y, X};
        double r1[9] = {0, 0, 0, x, y, 1, -Y * x, -Y * y, Y};
        memcpy(A[2 * i], r0, sizeof r0);
        memcpy(A[2 * i + 1], r1, sizeof r1);
    }
    for (int c = 0; c < 8; c++) {
        int p = c;
        for (int r = c + 1; r < 8; r++)
            if (fabs(A[r][c]) > fabs(A[p][c])) p = r;
        if (fabs(A[p][c]) < 1e-12) return V_PARAM;
        if (p != c)
            for (int k = 0; k < 9; k++) { double tt = A[c][k]; A[c][k] = A[p][k]; A[p][k] = tt; }
        for (int r = 0; r < 8; r++) {
            if (r == c) continue;
            double f = A[r][c] / A[c][c];
            for (int k = c; k < 9; k++) A[r][k] -= f * A[c][k];
        }
    }
    double h[8];
    for (int i = 0; i < 8; i++) h[i] = A[i][8] / A[i][i];
    /* h = [a' b' c' d' e' f' g' h'] em x' = (h0 x + h1 y + h2)/(h6 x + h7 y + 1) */
    t->a = (float)h[0]; t->c = (float)h[1]; t->tx = (float)h[2];
    t->b = (float)h[3]; t->d = (float)h[4]; t->ty = (float)h[5];
    t->vx = (float)h[6]; t->vy = (float)h[7]; t->v = 1;
    return V_OK;
}

/* ---- filtros de reamostragem ---- */
static int fn_ntaps(float esc, float larg) {
    double ks = esc < 1 ? esc : 1;
    int r = (int)ceil(larg / ks);
    return 2 * (r < 1 ? 1 : r);
}
size_t vImageGetResamplingFilterSize(float esc, void (*fn)(const float *, float *, unsigned long, void *), float larg,
                                     unsigned fl) {
    (void)fn; (void)fl;
    if (!(esc > 0) || !(larg > 0)) return 0;
    return sizeof(rf_fn_t) + sizeof(float) * (size_t)RF_FASES * (size_t)fn_ntaps(esc, larg);
}
long vImageNewResamplingFilterForFunctionUsingBuffer(void *buf, float esc,
                                                     void (*fn)(const float *, float *, unsigned long, void *),
                                                     float larg, void *ud, unsigned fl) {
    if (!buf || !fn) return V_NULL;
    if (!(esc > 0) || !(larg > 0)) return V_PARAM;
    rf_fn_t *h = (rf_fn_t *)buf;
    int n = fn_ntaps(esc, larg);
    float *xs = malloc(sizeof(float) * (size_t)n);
    if (!xs) return V_NOMEM;
    h->magic = RF_MAGIC_FN; h->escala = esc; h->largura = larg; h->ntaps = (uint32_t)n; h->fases = RF_FASES; h->flags = fl;
    float *tab = (float *)(h + 1);
    double ks = esc < 1 ? esc : 1;
    int hh = n / 2 - 1;
    for (int p = 0; p < RF_FASES; p++) {
        double f = (double)p / RF_FASES;
        for (int j = 0; j < n; j++) xs[j] = (float)((j - hh - f) * ks);
        fn(xs, tab + (size_t)p * n, (unsigned long)n, ud);
    }
    free(xs);
    return V_OK;
}
unsigned long vImageGetResamplingFilterExtent(const void *f, unsigned fl) {
    (void)fl;
    kern_t k;
    if (kern_de_filtro(f, &k)) return 0;
    if (!k.a) {
        const rf_fn_t *p = (const rf_fn_t *)f;
        return (unsigned long)ceil(p->largura / k.ks);
    }
    return (unsigned long)ceil(k.a / k.ks);
}
