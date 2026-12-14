/*
 * mOS — BNNS (Accelerate), onda 12: camadas com pesos e normalização. Totalmente conectada, convolução (com grupos,
 * dilatação, padding simétrico e assimétrico, pesos OIHW/OIHrWr/IOHrWr), convolução transposta, pooling (máximo,
 * médias com e sem o padding, norma L2, unmax, com índices), normalização (batch, instance, layer e group, com média
 * e variância móveis), as camadas compostas (convolução/FC/transposta -> normalização ou quantização, aritmética ->
 * normalização) e os criadores antigos (BNNSFilterCreate*Layer). Avanço e retrocesso (gradientes da entrada, dos pesos
 * e do bias; beta e gamma na normalização). As contas seguem as fórmulas de bnns_structures.h. Código original (MIT).
 */
#include "bnns_onda12.h"

/* geometria de uma imagem CHW (ou vetor = Cx1x1) */
typedef struct { size_t w, h, c; } o12_img;
static int o12_img_de(const o12_nd *d, o12_img *g) {
    if (d->layout == O12_L_CHW || d->layout == 0x38000u) { g->w = d->size[0]; g->h = d->size[1]; g->c = d->size[2]; }
    else if (d->layout == O12_L_VECTOR || d->layout == 0x18000u || d->layout == 0x18001u) { g->w = g->h = 1; g->c = d->size[0]; }
    else return -1;
    return g->w && g->h && g->c ? 0 : -1;
}
static float *o12_carrega_k(const o12_nd *d, const void *base, size_t k, size_t st) {
    return o12_carrega(d, o12_desloca(base, d->data_type, k * st));
}
static int o12_grava_k(const o12_nd *d, void *base, size_t k, size_t st, const float *v, int delta) {
    return o12_grava(d, (void *)o12_desloca(base, d->data_type, k * st), v, delta);
}
/* soma 'n' floats numa acumulação (gradientes de parâmetros somados no lote) */

/* ======================= totalmente conectada ======================= */
typedef struct {
    o12_filtro f;
    o12_p_fc p;
    void *dono_w, *dono_b;
    size_t ni, no;
    int w_entrada_rapida;          /* 1: W(o,i) em i*st0 + o*st1 */
} o12_f_fc;
static float *o12_fc_pesos(o12_f_fc *c) {
    float *ph = o12_carrega(&c->p.w, c->p.w.data);
    if (!ph || c->w_entrada_rapida) return ph;
    float *r = malloc(c->ni * c->no * sizeof(float));
    if (r) for (size_t o = 0; o < c->no; o++) for (size_t i = 0; i < c->ni; i++) r[o * c->ni + i] = ph[o + i * c->no];
    free(ph);
    return r;
}
static float *o12_vies(const o12_nd *b, size_t n) {
    float *r = calloc(n ? n : 1, sizeof(float));
    if (r && b->data) {
        float *t = o12_carrega(b, b->data);
        if (t) { size_t m = o12_contagem(b); memcpy(r, t, (m < n ? m : n) * sizeof(float)); free(t); }
    }
    return r;
}
static void o12_fc_z(const float *W, const float *bias, const float *x, float *z, size_t ni, size_t no) {
    for (size_t o = 0; o < no; o++) {
        double s = bias[o];
        const float *w = W + o * ni;
        for (size_t i = 0; i < ni; i++) s += (double)w[i] * x[i];
        z[o] = (float)s;
    }
}
static void o12_act_saida(const o12_act *a, float *z, size_t n, int softmax_vetor) {
    if (a->function == 11 || a->function == 21) {
        if (!softmax_vetor) return;
        double mx = -1e300, s = 0;
        for (size_t i = 0; i < n; i++) if (z[i] > mx) mx = z[i];
        for (size_t i = 0; i < n; i++) s += exp(z[i] - mx);
        for (size_t i = 0; i < n; i++) z[i] = a->function == 11 ? (float)(exp(z[i] - mx) / s) : (float)(z[i] - mx - log(s));
        return;
    }
    o12_act_vetor(a, z, n, 0, 0);
}
static int o12_fc_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    o12_f_fc *c = (o12_f_fc *)f;
    if (!in || !out) return -1;
    float *W = o12_fc_pesos(c), *b = o12_vies(&c->p.bias, c->no), *z = malloc(c->no * sizeof(float));
    int r = W && b && z ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *x = o12_carrega_k(&c->p.i, in, k, is);
        if (!x) { r = -1; break; }
        o12_fc_z(W, b, x, z, c->ni, c->no);
        free(x);
        o12_act_saida(&c->p.act, z, c->no, 1);
        r = o12_grava_k(&c->p.o, out, k, os, z, 0);
    }
    free(W); free(b); free(z);
    return r;
}
/* dz = dy * f'(z), com z recalculado a partir de x (ou derivado de y quando x falta) */
static void o12_dz(const o12_act *a, const float *z, const float *y, float *dy, size_t n) {
    if (a->function == 11 || a->function == 21) {
        float *yy = malloc(n * sizeof(float));
        if (!yy) return;
        if (y) memcpy(yy, y, n * sizeof(float)); else { memcpy(yy, z, n * sizeof(float)); o12_act_saida(a, yy, n, 1); }
        double s = 0;
        for (size_t i = 0; i < n; i++) s += a->function == 21 ? dy[i] : (double)dy[i] * yy[i];
        for (size_t i = 0; i < n; i++) dy[i] = a->function == 21 ? (float)(dy[i] - exp(yy[i]) * s) : (float)(yy[i] * (dy[i] - s));
        free(yy);
        return;
    }
    o12_act_dvetor(a, z, dy, n, 0, 0);
}
static int o12_fc_bk(o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                     const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    o12_f_fc *c = (o12_f_fc *)f;
    size_t ni = c->ni, no = c->no;
    if ((wd && wd->data) && !in) return -1;
    float *W = o12_fc_pesos(c), *b = o12_vies(&c->p.bias, no), *z = malloc(no * sizeof(float));
    float *gW = calloc(ni * no, sizeof(float)), *gb = calloc(no, sizeof(float)), *gx = malloc(ni * sizeof(float));
    int r = W && b && z && gW && gb && gx ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *dy = o12_carrega_k(outd, outd->data, k, ods), *x = in ? o12_carrega_k(&c->p.i, in, k, is) : 0;
        float *y = out ? o12_carrega_k(&c->p.o, out, k, os) : 0;
        if (!dy || (in && !x)) { free(dy); free(x); free(y); r = -1; break; }
        if (c->p.act.function) {
            if (x) o12_fc_z(W, b, x, z, ni, no);
            else if (y) memcpy(z, y, no * sizeof(float));
            o12_dz(&c->p.act, z, y, dy, no);
        }
        for (size_t o = 0; o < no; o++) {
            gb[o] += dy[o];
            if (x) for (size_t i = 0; i < ni; i++) gW[o * ni + i] += dy[o] * x[i];
        }
        if (ind && ind->data) {
            for (size_t i = 0; i < ni; i++) { double s = 0; for (size_t o = 0; o < no; o++) s += (double)W[o * ni + i] * dy[o]; gx[i] = (float)s; }
            r = o12_grava_k(ind, ind->data, k, ids, gx, 1);
        }
        free(dy); free(x); free(y);
    }
    if (!r && wd && wd->data) {
        float *ph = gW;
        if (!c->w_entrada_rapida) {
            ph = malloc(ni * no * sizeof(float));
            if (ph) for (size_t o = 0; o < no; o++) for (size_t i = 0; i < ni; i++) ph[o + i * no] = gW[o * ni + i];
        }
        r = ph ? o12_grava_delta(wd, wd->data, ph) : -1;
        if (ph != gW) free(ph);
    }
    if (!r && bd && bd->data) r = o12_grava_delta(bd, bd->data, gb);
    free(W); free(b); free(z); free(gW); free(gb); free(gx);
    return r;
}
static void o12_fc_fim(o12_filtro *f) { o12_f_fc *c = (o12_f_fc *)f; free(c->dono_w); free(c->dono_b); }
o12_filtro *o12_cria_fc(const o12_p_fc *p, const o12_fparams *fp) {
    if (!p || !p->w.data || !o12_act_valida(p->act.function)) return 0;
    size_t ni = o12_contagem(&p->i), no = o12_contagem(&p->o);
    o12_vis vw;
    if (!ni || !no || o12_vista(&p->w, &vw) || o12_contagem(&p->w) != ni * no) return 0;
    if (p->w.layout == O12_L_SPARSE || p->w.layout == O12_L_PACK32) return 0;
    int rapida;
    uint32_t L = p->w.layout;
    if (vw.n == 1) rapida = 1;
    else if (vw.n == 2 && vw.sz[0] == ni && vw.sz[1] == no && (vw.sz[0] != vw.sz[1] || L == O12_L_ROWMAJ || L == 0x28001u)) rapida = 1;
    else if (vw.n == 2 && vw.sz[0] == no && vw.sz[1] == ni) rapida = 0;
    else if (vw.n > 2) rapida = 1;
    else return 0;
    o12_f_fc *c = (o12_f_fc *)o12_novo_filtro(sizeof *c, O12_K_FC);
    if (!c) return 0;
    c->p = *p; c->ni = ni; c->no = no; c->w_entrada_rapida = rapida;
    if (o12_copia_param(&c->p.w, &p->w, fp, &c->dono_w) || o12_copia_param(&c->p.bias, &p->bias, fp, &c->dono_b)) {
        o12_fc_fim(&c->f); free(c); return 0;
    }
    c->f.ap = o12_fc_ap; c->f.bk = o12_fc_bk; c->f.fim = o12_fc_fim; c->f.ent = &c->p.i; c->f.sai = &c->p.o;
    return &c->f;
}
void *BNNSFilterCreateLayerFullyConnected(const o12_p_fc *p, const o12_fparams *fp) { return o12_cria_fc(p, fp); }

/* ======================= convolução e transposta ======================= */
typedef struct {
    o12_filtro f;
    o12_p_conv p;
    void *dono_w, *dono_b;
    o12_img gi, go;
    size_t kw, kh, g, xs, ys, xd, yd, pl, pt;
    int transposta, modo_w;        /* modo_w: 0 (I, O), 1 (O, I), 2 transposta com (O do grupo, I) */
} o12_f_conv;
/* posição, no descritor de pesos, do coeficiente (o, i, ky, kx) canônico (i dentro do grupo) */
static size_t o12_conv_wpos(const o12_f_conv *c, size_t o, size_t i, size_t ky, size_t kx) {
    size_t kw = c->kw, kh = c->kh, s2 = c->p.w.size[2], a2, a3;
    int rot = c->p.w.layout == O12_L_OIHRWR || c->p.w.layout == O12_L_IOHRWR;
    size_t xx = rot ? kw - 1 - kx : kx, yy = rot ? kh - 1 - ky : ky;
    if (c->modo_w == 0) { a2 = i; a3 = o; }
    else if (c->modo_w == 1) { a2 = o; a3 = i; }
    else { size_t cog = c->go.c / c->g; a2 = o % cog; a3 = i + (o / cog) * (c->gi.c / c->g); }
    return xx + kw * (yy + kh * (a2 + s2 * a3));
}
/* pesos canônicos W[o][i][ky][kx] (na transposta, o = canal de saída da camada) */
static float *o12_conv_pesos(o12_f_conv *c) {
    size_t kw = c->kw, kh = c->kh, co = c->go.c, ci = c->gi.c / c->g;
    float *ph = o12_carrega(&c->p.w, c->p.w.data);
    if (!ph) return 0;
    float *r = malloc(co * ci * kh * kw * sizeof(float));
    if (r)
        for (size_t o = 0; o < co; o++) for (size_t i = 0; i < ci; i++) for (size_t y = 0; y < kh; y++) for (size_t x = 0; x < kw; x++)
            r[x + kw * (y + kh * (i + ci * o))] = ph[o12_conv_wpos(c, o, i, y, x)];
    free(ph);
    return r;
}
/* z = conv(x) + bias (sem ativação) */
static void o12_conv_z(o12_f_conv *c, const float *W, const float *b, const float *x, float *z) {
    size_t Wi = c->gi.w, Hi = c->gi.h, Wo = c->go.w, Ho = c->go.h, kw = c->kw, kh = c->kh, g = c->g;
    if (!c->transposta) {
        size_t Co = c->go.c, cig = c->gi.c / g, cog = Co / g;
        for (size_t o = 0; o < Co; o++) {
            size_t gr = o / cog;
            for (size_t yo = 0; yo < Ho; yo++)
                for (size_t xo = 0; xo < Wo; xo++) {
                    double s = b[o];
                    for (size_t i = 0; i < cig; i++) {
                        const float *wi = W + kw * kh * (i + cig * o), *xi = x + Wi * Hi * (i + gr * cig);
                        for (size_t ky = 0; ky < kh; ky++) {
                            long yi = (long)(yo * c->ys + ky * c->yd) - (long)c->pt;
                            if (yi < 0 || yi >= (long)Hi) continue;
                            for (size_t kx = 0; kx < kw; kx++) {
                                long xi2 = (long)(xo * c->xs + kx * c->xd) - (long)c->pl;
                                if (xi2 < 0 || xi2 >= (long)Wi) continue;
                                s += (double)wi[kx + kw * ky] * xi[xi2 + Wi * yi];
                            }
                        }
                    }
                    z[xo + Wo * (yo + Ho * o)] = (float)s;
                }
        }
        return;
    }
    /* transposta: cada entrada espalha W para a saída */
    size_t Co = c->go.c, Ci = c->gi.c, cog = Co / g, cig = Ci / g;
    double *acc = calloc(Wo * Ho * Co, sizeof(double));
    if (!acc) return;
    for (size_t o = 0; o < Co; o++) {
        size_t gr = o / cog;
        for (size_t i = 0; i < cig; i++) {
            const float *wi = W + kw * kh * (i + cig * o), *xi = x + Wi * Hi * (i + gr * cig);
            for (size_t yi = 0; yi < Hi; yi++)
                for (size_t xi2 = 0; xi2 < Wi; xi2++) {
                    double v = xi[xi2 + Wi * yi];
                    if (v == 0) continue;
                    for (size_t ky = 0; ky < kh; ky++) {
                        long yo = (long)(yi * c->ys + ky * c->yd) - (long)c->pt;
                        if (yo < 0 || yo >= (long)Ho) continue;
                        for (size_t kx = 0; kx < kw; kx++) {
                            long xo = (long)(xi2 * c->xs + kx * c->xd) - (long)c->pl;
                            if (xo < 0 || xo >= (long)Wo) continue;
                            acc[xo + Wo * (yo + Ho * o)] += v * wi[kx + kw * ky];
                        }
                    }
                }
        }
    }
    for (size_t o = 0; o < Co; o++) for (size_t e = 0; e < Wo * Ho; e++) z[e + Wo * Ho * o] = (float)(acc[e + Wo * Ho * o] + b[o]);
    free(acc);
}
/* gradientes: gx (entrada) e gW/gb somados; dz já com a derivada da ativação */
static void o12_conv_grad(o12_f_conv *c, const float *W, const float *x, const float *dz, float *gx, float *gW, float *gb) {
    size_t Wi = c->gi.w, Hi = c->gi.h, Wo = c->go.w, Ho = c->go.h, kw = c->kw, kh = c->kh, g = c->g;
    size_t Co = c->go.c, Ci = c->gi.c, cog = Co / g, cig = Ci / g;
    if (gx) memset(gx, 0, Wi * Hi * Ci * sizeof(float));
    for (size_t o = 0; o < Co; o++) {
        size_t gr = o / cog;
        if (gb) for (size_t e = 0; e < Wo * Ho; e++) gb[o] += dz[e + Wo * Ho * o];
        for (size_t i = 0; i < cig; i++) {
            const float *wi = W + kw * kh * (i + cig * o);
            float *gwi = gW ? gW + kw * kh * (i + cig * o) : 0;
            size_t ic = i + gr * cig;
            /* percorre os pares (entrada, saída) ligados pelo núcleo; na transposta os papéis de x e z se invertem */
            size_t Ha = c->transposta ? Hi : Ho, Wa = c->transposta ? Wi : Wo;
            for (size_t ya = 0; ya < Ha; ya++)
                for (size_t xa = 0; xa < Wa; xa++)
                    for (size_t ky = 0; ky < kh; ky++) {
                        long yb = (long)(ya * c->ys + ky * c->yd) - (long)c->pt;
                        if (yb < 0 || yb >= (long)(c->transposta ? Ho : Hi)) continue;
                        for (size_t kx = 0; kx < kw; kx++) {
                            long xb = (long)(xa * c->xs + kx * c->xd) - (long)c->pl;
                            if (xb < 0 || xb >= (long)(c->transposta ? Wo : Wi)) continue;
                            size_t pz, px;
                            if (!c->transposta) { pz = xa + Wo * (ya + Ho * o); px = (size_t)xb + Wi * ((size_t)yb + Hi * ic); }
                            else { px = xa + Wi * (ya + Hi * ic); pz = (size_t)xb + Wo * ((size_t)yb + Ho * o); }
                            float d = dz[pz];
                            if (gwi && x) gwi[kx + kw * ky] += d * x[px];
                            if (gx) gx[px] += d * wi[kx + kw * ky];
                        }
                    }
        }
    }
}
static int o12_conv_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    o12_f_conv *c = (o12_f_conv *)f;
    if (!in || !out) return -1;
    size_t no = c->go.w * c->go.h * c->go.c;
    float *W = o12_conv_pesos(c), *b = o12_vies(&c->p.bias, c->go.c), *z = malloc(no * sizeof(float));
    int r = W && b && z ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *x = o12_carrega_k(&c->p.i, in, k, is);
        if (!x) { r = -1; break; }
        o12_conv_z(c, W, b, x, z);
        free(x);
        o12_act_vetor(&c->p.act, z, no, 0, 0);
        r = o12_grava_k(&c->p.o, out, k, os, z, 0);
    }
    free(W); free(b); free(z);
    return r;
}
static int o12_conv_bk(o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                       const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    o12_f_conv *c = (o12_f_conv *)f;
    size_t ni = c->gi.w * c->gi.h * c->gi.c, no = c->go.w * c->go.h * c->go.c;
    size_t nw = c->kw * c->kh * c->go.c * (c->gi.c / c->g);
    if (wd && wd->data && !in) return -1;
    float *W = o12_conv_pesos(c), *b = o12_vies(&c->p.bias, c->go.c), *z = malloc(no * sizeof(float));
    float *gW = calloc(nw, sizeof(float)), *gb = calloc(c->go.c, sizeof(float)), *gx = malloc(ni * sizeof(float));
    int r = W && b && z && gW && gb && gx ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *dy = o12_carrega_k(outd, outd->data, k, ods), *x = in ? o12_carrega_k(&c->p.i, in, k, is) : 0;
        float *y = out ? o12_carrega_k(&c->p.o, out, k, os) : 0;
        if (!dy || (in && !x)) { free(dy); free(x); free(y); r = -1; break; }
        if (c->p.act.function) {
            if (x) o12_conv_z(c, W, b, x, z); else if (y) memcpy(z, y, no * sizeof(float));
            o12_act_dvetor(&c->p.act, z, dy, no, 0, 0);
        }
        o12_conv_grad(c, W, x, dy, (ind && ind->data) ? gx : 0, gW, gb);
        if (ind && ind->data) r = o12_grava_k(ind, ind->data, k, ids, gx, 1);
        free(dy); free(x); free(y);
    }
    if (!r && wd && wd->data) {
        /* volta ao leiaute do descritor de pesos */
        size_t kw = c->kw, kh = c->kh, co = c->go.c, ci = c->gi.c / c->g;
        float *ph = calloc(nw, sizeof(float));
        if (!ph) r = -1;
        else {
            for (size_t o = 0; o < co; o++) for (size_t i = 0; i < ci; i++) for (size_t y = 0; y < kh; y++) for (size_t x = 0; x < kw; x++)
                ph[o12_conv_wpos(c, o, i, y, x)] = gW[x + kw * (y + kh * (i + ci * o))];
            r = o12_grava_delta(wd, wd->data, ph);
            free(ph);
        }
    }
    if (!r && bd && bd->data) r = o12_grava_delta(bd, bd->data, gb);
    free(W); free(b); free(z); free(gW); free(gb); free(gx);
    return r;
}
static void o12_conv_fim(o12_filtro *f) { o12_f_conv *c = (o12_f_conv *)f; free(c->dono_w); free(c->dono_b); }
o12_filtro *o12_cria_conv(const o12_p_conv *p, const o12_fparams *fp, int transposta) {
    if (!p || !p->w.data || !o12_act_elementar(p->act.function)) return 0;
    o12_img gi, go;
    if (o12_img_de(&p->i, &gi) || o12_img_de(&p->o, &go)) return 0;
    uint32_t L = p->w.layout;
    if (L != O12_L_OIHW && L != O12_L_OIHRWR && L != O12_L_IOHRWR && L != 0x48000u) return 0;
    size_t g = p->groups > 1 ? p->groups : 1;
    if (gi.c % g || go.c % g || (g > 1 && L == O12_L_IOHRWR)) return 0;
    size_t kw = p->w.size[0], kh = p->w.size[1], s2 = p->w.size[2], s3 = p->w.size[3];
    if (!kw || !kh) return 0;
    int modo;
    if (L == O12_L_IOHRWR) { if (s2 != go.c || s3 != gi.c) return 0; modo = 1; }
    else if (s2 == gi.c / g && s3 == go.c) modo = 0;
    else if (transposta && s2 == go.c / g && s3 == gi.c) modo = 2;
    else return 0;
    o12_f_conv *c = (o12_f_conv *)o12_novo_filtro(sizeof *c, transposta ? O12_K_TCONV : O12_K_CONV);
    if (!c) return 0;
    c->p = *p; c->gi = gi; c->go = go; c->kw = kw; c->kh = kh; c->g = g; c->transposta = transposta; c->modo_w = modo;
    c->xs = p->xs ? p->xs : 1; c->ys = p->ys ? p->ys : 1;
    c->xd = p->xd > 1 ? p->xd : 1; c->yd = p->yd > 1 ? p->yd : 1;
    if (p->xp || p->yp) { c->pl = p->xp; c->pt = p->yp; } else { c->pl = p->pad[0]; c->pt = p->pad[2]; }
    if (o12_copia_param(&c->p.w, &p->w, fp, &c->dono_w) || o12_copia_param(&c->p.bias, &p->bias, fp, &c->dono_b)) {
        o12_conv_fim(&c->f); free(c); return 0;
    }
    c->f.ap = o12_conv_ap; c->f.bk = o12_conv_bk; c->f.fim = o12_conv_fim; c->f.ent = &c->p.i; c->f.sai = &c->p.o;
    return &c->f;
}
void *BNNSFilterCreateLayerConvolution(const o12_p_conv *p, const o12_fparams *fp) { return o12_cria_conv(p, fp, 0); }
void *BNNSFilterCreateLayerTransposedConvolution(const o12_p_conv *p, const o12_fparams *fp) { return o12_cria_conv(p, fp, 1); }

/* ======================= pooling ======================= */
typedef struct {
    o12_filtro f;
    o12_p_pool p;
    void *dono_b;
    o12_img gi, go;
    size_t xs, ys, xd, yd, pl, pt;
} o12_f_pool;
/* z (sem bias/ativação) e o índice do máximo na amostra de entrada (x + W*(y + H*c)) */
static void o12_pool_z(o12_f_pool *c, const float *x, float *z, size_t *arg) {
    size_t Wi = c->gi.w, Hi = c->gi.h, Wo = c->go.w, Ho = c->go.h, C = c->go.c, kw = c->p.kw, kh = c->p.kh;
    uint32_t fn = c->p.func;
    for (size_t ch = 0; ch < C; ch++)
        for (size_t yo = 0; yo < Ho; yo++)
            for (size_t xo = 0; xo < Wo; xo++) {
                double s = 0, mx = -1e300; size_t cnt = 0, am = 0; int fora = 0;
                for (size_t ky = 0; ky < kh; ky++)
                    for (size_t kx = 0; kx < kw; kx++) {
                        long yi = (long)(yo * c->ys + ky * c->yd) - (long)c->pt, xi = (long)(xo * c->xs + kx * c->xd) - (long)c->pl;
                        if (yi < 0 || yi >= (long)Hi || xi < 0 || xi >= (long)Wi) { fora = 1; continue; }
                        size_t p = (size_t)xi + Wi * ((size_t)yi + Hi * ch);
                        double v = x[p];
                        if (v > mx) { mx = v; am = p; }
                        s += fn == 4 ? v * v : v;
                        cnt++;
                    }
                double r;
                if (fn == 0) r = cnt ? mx : 0;
                else if (fn == 1) r = s / (double)(kw * kh);
                else if (fn == 2) r = cnt ? s / (double)cnt : 0;
                else r = sqrt(s);
                (void)fora;
                size_t po = xo + Wo * (yo + Ho * ch);
                z[po] = (float)r;
                if (arg) arg[po] = am;
            }
}
static int o12_pool_ap_ex(o12_f_pool *c, size_t lote, const void *in, size_t is, void *out, size_t os,
                          uint32_t idt, void *ind, size_t idxs) {
    if (!in || !out) return -1;
    size_t ni = c->gi.w * c->gi.h * c->gi.c, no = c->go.w * c->go.h * c->go.c;
    float *b = o12_vies(&c->p.bias, c->go.c);
    o12_nd di; memset(&di, 0, sizeof di);
    di.data_type = idt; di.data_scale = 1;
    int r = b ? 0 : -1;
    if (c->p.func == 3) {   /* unmax: a entrada são os máximos e os índices dizem onde ficam na saída */
        if (!ind) { free(b); return -1; }
        float *z = malloc(no * sizeof(float));
        if (!z) r = -1;
        for (size_t k = 0; !r && k < lote; k++) {
            float *x = o12_carrega_k(&c->p.i, in, k, is);
            if (!x) { r = -1; break; }
            memset(z, 0, no * sizeof(float));
            for (size_t e = 0; e < ni; e++) {
                int64_t q = o12_le_int(&di, ind, k * idxs + e);
                if (q >= 0 && (size_t)q < no) z[q] = x[e];
            }
            for (size_t ch = 0; ch < c->go.c; ch++) for (size_t e = 0; e < c->go.w * c->go.h; e++) z[e + ch * c->go.w * c->go.h] += b[ch];
            o12_act_vetor(&c->p.act, z, no, 0, 0);
            r = o12_grava_k(&c->p.o, out, k, os, z, 0);
            free(x);
        }
        free(z); free(b);
        return r;
    }
    float *z = malloc(no * sizeof(float));
    size_t *am = malloc(no * sizeof(size_t));
    if (!z || !am) r = -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *x = o12_carrega_k(&c->p.i, in, k, is);
        if (!x) { r = -1; break; }
        o12_pool_z(c, x, z, am);
        free(x);
        for (size_t ch = 0; ch < c->go.c; ch++) for (size_t e = 0; e < c->go.w * c->go.h; e++) z[e + ch * c->go.w * c->go.h] += b[ch];
        o12_act_vetor(&c->p.act, z, no, 0, 0);
        r = o12_grava_k(&c->p.o, out, k, os, z, 0);
        if (ind && c->p.func == 0) for (size_t e = 0; e < no; e++) o12_es_int(&di, ind, k * idxs + e, (int64_t)am[e]);
    }
    free(z); free(am); free(b);
    (void)ni;
    return r;
}
static int o12_pool_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    return o12_pool_ap_ex((o12_f_pool *)f, lote, in, is, out, os, O12_U64, 0, 0);
}
static uint32_t o12_tipo_size_t(void) { return sizeof(size_t) == 8 ? O12_U64 : O12_U32; }
int BNNSPoolingFilterApplyBatch(void *p, size_t lote, const void *in, size_t is, void *out, size_t os, size_t *ind, size_t idxs) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || f->tipo != O12_K_POOL) return -1;
    return o12_pool_ap_ex((o12_f_pool *)f, lote, in, is, out, os, o12_tipo_size_t(), ind, idxs);
}
int BNNSPoolingFilterApplyBatchEx(void *p, size_t lote, const void *in, size_t is, void *out, size_t os, uint32_t idt,
                                  void *ind, size_t idxs) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || f->tipo != O12_K_POOL || (ind && (!(idt & (O12_INTBIT | O12_UINTBIT)) || o12_bits(idt) < 8))) return -1;
    return o12_pool_ap_ex((o12_f_pool *)f, lote, in, is, out, os, idt, ind, idxs);
}
static int o12_pool_bk_ex(o12_f_pool *c, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                          const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *bd, uint32_t idt,
                          const void *idx, size_t idxs) {
    size_t ni = c->gi.w * c->gi.h * c->gi.c, no = c->go.w * c->go.h * c->go.c, P = c->go.w * c->go.h;
    if (c->p.func == 3) return -1;
    float *b = o12_vies(&c->p.bias, c->go.c), *z = malloc(no * sizeof(float)), *gx = malloc(ni * sizeof(float));
    float *gb = calloc(c->go.c, sizeof(float));
    size_t *am = malloc(no * sizeof(size_t));
    float *zp = malloc(no * sizeof(float));
    o12_nd di; memset(&di, 0, sizeof di); di.data_type = idt; di.data_scale = 1;
    int r = b && z && gx && gb && am && zp ? 0 : -1;
    int quer_x = (ind && ind->data) && !(c->p.func == 0 && idx) && c->p.func != 1 && c->p.func != 2;
    for (size_t k = 0; !r && k < lote; k++) {
        float *dy = o12_carrega_k(outd, outd->data, k, ods);
        float *x = in ? o12_carrega_k(&c->p.i, in, k, is) : 0, *y = out ? o12_carrega_k(&c->p.o, out, k, os) : 0;
        if (!dy || (quer_x && !x) || (c->p.act.function && !x && !y)) { free(dy); free(x); free(y); r = -1; break; }
        if (x) { o12_pool_z(c, x, z, am); memcpy(zp, z, no * sizeof(float)); }
        if (c->p.act.function) {
            if (x) { for (size_t ch = 0; ch < c->go.c; ch++) for (size_t e = 0; e < P; e++) z[e + ch * P] += b[ch]; }
            else memcpy(z, y, no * sizeof(float));
            o12_act_dvetor(&c->p.act, z, dy, no, 0, 0);
        }
        for (size_t ch = 0; ch < c->go.c; ch++) for (size_t e = 0; e < P; e++) gb[ch] += dy[e + ch * P];
        if (ind && ind->data) {
            memset(gx, 0, ni * sizeof(float));
            if (c->p.func == 0) {
                for (size_t e = 0; e < no; e++) {
                    size_t q = idx ? (size_t)o12_le_int(&di, idx, k * idxs + e) : am[e];
                    if (q < ni) gx[q] += dy[e];
                }
            } else {
                size_t Wi = c->gi.w, Hi = c->gi.h, kw = c->p.kw, kh = c->p.kh;
                for (size_t ch = 0; ch < c->go.c; ch++) for (size_t yo = 0; yo < c->go.h; yo++) for (size_t xo = 0; xo < c->go.w; xo++) {
                    size_t po = xo + c->go.w * (yo + c->go.h * ch), cnt = 0;
                    for (int pass = 0; pass < 2; pass++)
                        for (size_t ky = 0; ky < kh; ky++) for (size_t kx = 0; kx < kw; kx++) {
                            long yi = (long)(yo * c->ys + ky * c->yd) - (long)c->pt, xi = (long)(xo * c->xs + kx * c->xd) - (long)c->pl;
                            if (yi < 0 || yi >= (long)Hi || xi < 0 || xi >= (long)Wi) continue;
                            size_t p = (size_t)xi + Wi * ((size_t)yi + Hi * ch);
                            if (!pass) { cnt++; continue; }
                            if (c->p.func == 1) gx[p] += dy[po] / (float)(kw * kh);
                            else if (c->p.func == 2) gx[p] += cnt ? dy[po] / (float)cnt : 0;
                            else gx[p] += zp[po] > 0 ? dy[po] * x[p] / zp[po] : 0;
                        }
                }
            }
            r = o12_grava_k(ind, ind->data, k, ids, gx, 1);
        }
        free(dy); free(x); free(y);
    }
    if (!r && bd && bd->data) r = o12_grava_delta(bd, bd->data, gb);
    free(b); free(z); free(gx); free(gb); free(am); free(zp);
    return r;
}
static int o12_pool_bk(o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                       const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    (void)wd;
    return o12_pool_bk_ex((o12_f_pool *)f, lote, in, is, ind, ids, out, os, outd, ods, bd, O12_U64, 0, 0);
}
int BNNSPoolingFilterApplyBackwardBatch(void *p, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                                        const void *out, size_t os, o12_nd *outd, size_t ods, o12_nd *bd,
                                        const size_t *idx, size_t idxs) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || f->tipo != O12_K_POOL || !outd) return -1;
    return o12_pool_bk_ex((o12_f_pool *)f, lote, in, is, ind, ids, out, os, outd, ods, bd, o12_tipo_size_t(), idx, idxs);
}
int BNNSPoolingFilterApplyBackwardBatchEx(void *p, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                                          const void *out, size_t os, o12_nd *outd, size_t ods, o12_nd *bd,
                                          uint32_t idt, const void *idx, size_t idxs) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || f->tipo != O12_K_POOL || !outd) return -1;
    return o12_pool_bk_ex((o12_f_pool *)f, lote, in, is, ind, ids, out, os, outd, ods, bd, idt, idx, idxs);
}
static void o12_pool_fim(o12_filtro *f) { free(((o12_f_pool *)f)->dono_b); }
static o12_filtro *o12_cria_pool(const o12_p_pool *p, const o12_fparams *fp) {
    if (!p || p->func > 4 || !o12_act_elementar(p->act.function) || !p->kw || !p->kh) return 0;
    o12_img gi, go;
    if (o12_img_de(&p->i, &gi) || o12_img_de(&p->o, &go) || gi.c != go.c) return 0;
    o12_f_pool *c = (o12_f_pool *)o12_novo_filtro(sizeof *c, O12_K_POOL);
    if (!c) return 0;
    c->p = *p; c->gi = gi; c->go = go;
    c->xs = p->xs ? p->xs : 1; c->ys = p->ys ? p->ys : 1;
    c->xd = p->xd > 1 ? p->xd : 1; c->yd = p->yd > 1 ? p->yd : 1;
    if (p->xp || p->yp) { c->pl = p->xp; c->pt = p->yp; } else { c->pl = p->pad[0]; c->pt = p->pad[2]; }
    if (o12_copia_param(&c->p.bias, &p->bias, fp, &c->dono_b)) { free(c); return 0; }
    c->f.ap = o12_pool_ap; c->f.bk = o12_pool_bk; c->f.fim = o12_pool_fim; c->f.ent = &c->p.i; c->f.sai = &c->p.o;
    return &c->f;
}
void *BNNSFilterCreateLayerPooling(const o12_p_pool *p, const o12_fparams *fp) { return o12_cria_pool(p, fp); }

/* ======================= criadores antigos ======================= */
typedef struct { size_t width, height, channels, row_stride, image_stride; uint32_t data_type; float data_scale, data_bias; } o12_imgdesc;
typedef struct { size_t size; uint32_t data_type; float data_scale, data_bias; } o12_vecdesc2;
typedef struct { const void *data; uint32_t data_type; float data_scale, data_bias; const float *data_table; } o12_layerdata;
typedef struct { size_t xs, ys, xp, yp, kw, kh, ci, co; o12_layerdata w, b; o12_act act; } o12_p_conv_v;
typedef struct { size_t in_size, out_size; o12_layerdata w, b; o12_act act; } o12_p_fc_v;
typedef struct { size_t xs, ys, xp, yp, kw, kh, ci, co; uint32_t func; o12_layerdata b; o12_act act; } o12_p_pool_v;
static void o12_nd_img(o12_nd *d, const o12_imgdesc *g) {
    memset(d, 0, sizeof *d);
    d->layout = O12_L_CHW; d->size[0] = g->width; d->size[1] = g->height; d->size[2] = g->channels;
    d->stride[0] = 1; d->stride[1] = g->row_stride ? g->row_stride : g->width;
    d->stride[2] = g->image_stride ? g->image_stride : d->stride[1] * g->height;
    d->data_type = g->data_type; d->data_scale = g->data_scale; d->data_bias = g->data_bias;
}
static void o12_nd_dados(o12_nd *d, const o12_layerdata *l, uint32_t layout, size_t s0, size_t s1, size_t s2, size_t s3) {
    memset(d, 0, sizeof *d);
    d->layout = layout; d->size[0] = s0; d->size[1] = s1; d->size[2] = s2; d->size[3] = s3;
    d->data = (void *)l->data; d->data_type = l->data_type ? l->data_type : O12_F32;
    d->data_scale = l->data_scale; d->data_bias = l->data_bias;
    if (l->data_table) { d->table_data = (void *)l->data_table; d->table_data_type = O12_F32; }
}
void *BNNSFilterCreateConvolutionLayer(const o12_imgdesc *id, const o12_imgdesc *od, const o12_p_conv_v *lp, const o12_fparams *fp) {
    if (!id || !od || !lp || id->channels != lp->ci || od->channels != lp->co) return 0;
    o12_p_conv p; memset(&p, 0, sizeof p);
    o12_nd_img(&p.i, id); o12_nd_img(&p.o, od);
    o12_nd_dados(&p.w, &lp->w, O12_L_OIHW, lp->kw, lp->kh, lp->ci, lp->co);
    if (lp->b.data) o12_nd_dados(&p.bias, &lp->b, O12_L_VECTOR, lp->co, 0, 0, 0);
    p.act = lp->act; p.xs = lp->xs; p.ys = lp->ys; p.xp = lp->xp; p.yp = lp->yp;
    return o12_cria_conv(&p, fp, 0);
}
void *BNNSFilterCreateFullyConnectedLayer(const o12_vecdesc2 *id, const o12_vecdesc2 *od, const o12_p_fc_v *lp, const o12_fparams *fp) {
    if (!id || !od || !lp || id->size != lp->in_size || od->size != lp->out_size) return 0;
    o12_p_fc p; memset(&p, 0, sizeof p);
    p.i.layout = p.o.layout = O12_L_VECTOR;
    p.i.size[0] = id->size; p.i.data_type = id->data_type; p.i.data_scale = id->data_scale; p.i.data_bias = id->data_bias;
    p.o.size[0] = od->size; p.o.data_type = od->data_type; p.o.data_scale = od->data_scale; p.o.data_bias = od->data_bias;
    o12_nd_dados(&p.w, &lp->w, O12_L_ROWMAJ, lp->in_size, lp->out_size, 0, 0);
    if (lp->b.data) o12_nd_dados(&p.bias, &lp->b, O12_L_VECTOR, lp->out_size, 0, 0, 0);
    p.act = lp->act;
    return o12_cria_fc(&p, fp);
}
void *BNNSFilterCreatePoolingLayer(const o12_imgdesc *id, const o12_imgdesc *od, const o12_p_pool_v *lp, const o12_fparams *fp) {
    if (!id || !od || !lp || id->channels != lp->ci || od->channels != lp->co) return 0;
    o12_p_pool p; memset(&p, 0, sizeof p);
    o12_nd_img(&p.i, id); o12_nd_img(&p.o, od);
    if (lp->b.data) o12_nd_dados(&p.bias, &lp->b, O12_L_VECTOR, lp->co, 0, 0, 0);
    p.act = lp->act; p.func = lp->func; p.kw = lp->kw; p.kh = lp->kh; p.xs = lp->xs; p.ys = lp->ys; p.xp = lp->xp; p.yp = lp->yp;
    return o12_cria_pool(&p, fp);
}

/* ======================= normalização ======================= */
typedef struct {
    o12_filtro f;
    o12_p_norm p;
    uint32_t tipo;
    o12_img g;
    size_t n;                      /* elementos por amostra */
    void *dono_beta, *dono_gamma;
    /* cache do último avanço em treino, para o retrocesso */
    float *xhat, *inv; size_t lote_cache; int treino_cache;
} o12_f_norm;
/* grupos de estatística de uma amostra: número de grupos e o grupo de cada elemento (e = x + W*(y + H*c)) */
static size_t o12_norm_grupo(const o12_f_norm *c, size_t e) {
    size_t P = c->g.w * c->g.h, ch = e / P;
    switch (c->tipo) {
    case O12_FT_INSTNORM: return ch;
    case O12_FT_GROUPNORM: return ch / (c->g.c / c->p.num_groups);
    case O12_FT_LAYERNORM:
        if (c->p.axis == 1) return ch;
        if (c->p.axis == 2) return e / c->g.w;
        return 0;
    }
    return ch;                     /* batch norm: por canal (somado no lote) */
}
static size_t o12_norm_ngrupos(const o12_f_norm *c) {
    switch (c->tipo) {
    case O12_FT_INSTNORM: return c->g.c;
    case O12_FT_GROUPNORM: return c->p.num_groups;
    case O12_FT_LAYERNORM: return c->p.axis == 1 ? c->g.c : c->p.axis == 2 ? c->g.c * c->g.h : 1;
    }
    return c->g.c;
}
/* índice do parâmetro (beta/gamma) do elemento */
static size_t o12_norm_param(const o12_f_norm *c, size_t e) {
    /* layer norm: beta e gamma têm a forma das dimensões normalizadas (CHW, HW ou W) */
    if (c->tipo != O12_FT_LAYERNORM) return e / (c->g.w * c->g.h);
    size_t P = c->g.w * c->g.h;
    if (c->p.axis == 1) return e % P;
    if (c->p.axis == 2) return e % c->g.w;
    return e;
}
static size_t o12_norm_nparam(const o12_f_norm *c) {
    if (c->tipo != O12_FT_LAYERNORM) return c->g.c;
    return c->p.axis == 1 ? c->g.w * c->g.h : c->p.axis == 2 ? c->g.w : c->n;
}
/* gradiente de beta/gamma: np valores; num descritor maior (layer norm com a forma CHW) vão os np primeiros, que são
 * os que a camada lê (é o que o macOS faz) */
static int o12_norm_grava_par(o12_nd *d, const float *g, size_t np) {
    size_t nd = o12_contagem(d);
    if (nd == np) return o12_grava_delta(d, d->data, g);
    if (nd < np) return -1;
    o12_nd t = *d;
    memset(t.size, 0, sizeof t.size); memset(t.stride, 0, sizeof t.stride);
    t.layout = O12_L_VECTOR; t.size[0] = np;
    return o12_grava_delta(&t, t.data, g);
}
int o12_norm_treino(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os, bool treino) {
    o12_f_norm *c = (o12_f_norm *)f;
    if (!in || !out || !lote) return -1;
    size_t n = c->n, ng = o12_norm_ngrupos(c), np = o12_norm_nparam(c);
    int por_lote = c->tipo == O12_FT_BATCHNORM;        /* estatística somada no lote */
    size_t nst = por_lote ? ng : ng * lote;
    float *x = malloc(lote * n * sizeof(float)), *gam = 0, *bet = 0;
    double *media = calloc(nst, sizeof(double)), *var = calloc(nst, sizeof(double)), *cnt = calloc(nst, sizeof(double));
    int r = x && media && var && cnt ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *t = o12_carrega_k(&c->p.i, in, k, is);
        if (!t) { r = -1; break; }
        memcpy(x + k * n, t, n * sizeof(float)); free(t);
    }
    if (!r && c->p.gamma.data) { gam = o12_carrega(&c->p.gamma, c->p.gamma.data); if (!gam) r = -1; }
    if (!r && c->p.beta.data) { bet = o12_carrega(&c->p.beta, c->p.beta.data); if (!bet) r = -1; }
    if (r) goto fim;
    int moveis = (c->tipo == O12_FT_BATCHNORM || c->tipo == O12_FT_INSTNORM) && c->p.mmean.data && c->p.mvar.data;
    float *mm = moveis ? (float *)c->p.mmean.data : 0, *mv = moveis ? (float *)c->p.mvar.data : 0;
    int usa_moveis = moveis && !treino;
    if (!usa_moveis) {
        for (size_t k = 0; k < lote; k++) for (size_t e = 0; e < n; e++) {
            size_t s = o12_norm_grupo(c, e) + (por_lote ? 0 : k * ng);
            media[s] += x[k * n + e]; cnt[s] += 1;
        }
        for (size_t s = 0; s < nst; s++) if (cnt[s]) media[s] /= cnt[s];
        for (size_t k = 0; k < lote; k++) for (size_t e = 0; e < n; e++) {
            size_t s = o12_norm_grupo(c, e) + (por_lote ? 0 : k * ng);
            double d = x[k * n + e] - media[s]; var[s] += d * d;
        }
        for (size_t s = 0; s < nst; s++) if (cnt[s]) var[s] /= cnt[s];
        if (treino && moveis) {
            /* média móvel: moving = momentum·moving + (1 − momentum)·estatística do lote */
            float m = c->p.momentum;
            for (size_t g = 0; g < ng; g++) {
                double bm = 0, bv = 0;
                size_t reps = por_lote ? 1 : lote;
                double nc = cnt[g];        /* variância móvel sem viés: ·n/(n − 1), como no macOS */
                for (size_t k = 0; k < reps; k++) { bm += media[g + k * (por_lote ? 0 : ng)]; bv += var[g + k * (por_lote ? 0 : ng)]; }
                bm /= reps; bv /= reps;
                if (nc > 1) bv *= nc / (nc - 1);
                mm[g] = (float)(m * mm[g] + (1 - m) * bm);
                mv[g] = (float)(m * mv[g] + (1 - m) * bv);
            }
        }
    }
    if (treino) {
        free(c->xhat); free(c->inv);
        c->xhat = malloc(lote * n * sizeof(float)); c->inv = malloc(nst * sizeof(float));
        c->lote_cache = c->xhat && c->inv ? lote : 0; c->treino_cache = 1;
    }
    float *z = malloc(n * sizeof(float));
    if (!z) { r = -1; goto fim; }
    for (size_t k = 0; !r && k < lote; k++) {
        for (size_t e = 0; e < n; e++) {
            size_t gg = o12_norm_grupo(c, e), s = gg + (por_lote ? 0 : k * ng), pi = o12_norm_param(c, e);
            double mu = usa_moveis ? mm[gg] : media[s], va = usa_moveis ? mv[gg] : var[s];
            double iv = 1.0 / sqrt(va + c->p.epsilon), xh = (x[k * n + e] - mu) * iv;
            if (treino && c->lote_cache) { c->xhat[k * n + e] = (float)xh; c->inv[s] = (float)iv; }
            z[e] = (float)(xh * (gam ? gam[pi % np] : 1.0) + (bet ? bet[pi % np] : 0.0));
        }
        o12_act_vetor(&c->p.act, z, n, 0, 0);
        r = o12_grava_k(&c->p.o, out, k, os, z, 0);
    }
    free(z);
fim:
    free(x); free(gam); free(bet); free(media); free(var); free(cnt);
    return r;
}
static int o12_norm_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    return o12_norm_treino(f, lote, in, is, out, os, false);
}
int BNNSNormalizationFilterApplyBatch(void *p, size_t lote, const void *in, size_t is, void *out, size_t os, bool treino) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || f->tipo != O12_K_NORM) return -1;
    return o12_norm_treino(f, lote, in, is, out, os, treino);
}
int o12_norm_bk(o12_filtro *f, size_t lote, o12_nd *ind, size_t ids, const void *out, size_t os,
                const o12_nd *outd, size_t ods, o12_nd *betad, o12_nd *gammad) {
    o12_f_norm *c = (o12_f_norm *)f;
    if (!outd || !c->xhat || c->lote_cache != lote) return -1;   /* precisa do avanço em treino com o mesmo lote */
    size_t n = c->n, ng = o12_norm_ngrupos(c), np = o12_norm_nparam(c);
    int por_lote = c->tipo == O12_FT_BATCHNORM;
    size_t nst = por_lote ? ng : ng * lote;
    float *gam = c->p.gamma.data ? o12_carrega(&c->p.gamma, c->p.gamma.data) : 0;
    float *bet = c->p.beta.data ? o12_carrega(&c->p.beta, c->p.beta.data) : 0;
    float *dy = malloc(lote * n * sizeof(float)), *gb = calloc(np, sizeof(float)), *gg = calloc(np, sizeof(float));
    double *s1 = calloc(nst, sizeof(double)), *s2 = calloc(nst, sizeof(double)), *cnt = calloc(nst, sizeof(double));
    int r = dy && gb && gg && s1 && s2 && cnt && (gam || !c->p.gamma.data) && (bet || !c->p.beta.data) ? 0 : -1;
    for (size_t k = 0; !r && k < lote; k++) {
        float *t = o12_carrega_k(outd, outd->data, k, ods);
        if (!t) { r = -1; break; }
        if (c->p.act.function) {
            float *z = malloc(n * sizeof(float));
            if (!z) { free(t); r = -1; break; }
            for (size_t e = 0; e < n; e++) {
                size_t pi = o12_norm_param(c, e) % np;
                z[e] = c->xhat[k * n + e] * (gam ? gam[pi] : 1) + (bet ? bet[pi] : 0);
            }
            o12_act_dvetor(&c->p.act, z, t, n, 0, 0);
            free(z);
        }
        memcpy(dy + k * n, t, n * sizeof(float)); free(t);
    }
    if (r) goto fim;
    for (size_t k = 0; k < lote; k++) for (size_t e = 0; e < n; e++) {
        size_t pi = o12_norm_param(c, e) % np, s = o12_norm_grupo(c, e) + (por_lote ? 0 : k * ng);
        float d = dy[k * n + e], xh = c->xhat[k * n + e];
        gb[pi] += d; gg[pi] += d * xh;
        double dx = d * (gam ? gam[pi] : 1);
        s1[s] += dx; s2[s] += dx * xh; cnt[s] += 1;
    }
    if (ind && ind->data) {
        float *gx = malloc(n * sizeof(float));
        if (!gx) { r = -1; goto fim; }
        for (size_t k = 0; !r && k < lote; k++) {
            for (size_t e = 0; e < n; e++) {
                size_t pi = o12_norm_param(c, e) % np, s = o12_norm_grupo(c, e) + (por_lote ? 0 : k * ng);
                double dx = dy[k * n + e] * (gam ? gam[pi] : 1), N = cnt[s];
                gx[e] = (float)(c->inv[s] * (dx - s1[s] / N - c->xhat[k * n + e] * s2[s] / N));
            }
            r = o12_grava_k(ind, ind->data, k, ids, gx, 1);
        }
        free(gx);
    }
    if (!r && betad && betad->data) r = o12_norm_grava_par(betad, gb, np);
    if (!r && gammad && gammad->data) r = o12_norm_grava_par(gammad, gg, np);
fim:
    free(gam); free(bet); free(dy); free(gb); free(gg); free(s1); free(s2); free(cnt);
    (void)out; (void)os;
    return r;
}
int BNNSNormalizationFilterApplyBackwardBatch(void *p, size_t lote, o12_nd *ind, size_t ids, const void *out, size_t os,
                                              o12_nd *outd, size_t ods, o12_nd *betad, o12_nd *gammad) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || f->tipo != O12_K_NORM) return -1;
    return o12_norm_bk(f, lote, ind, ids, out, os, outd, ods, betad, gammad);
}
static int o12_norm_bk_gen(o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                           const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    (void)in; (void)is;
    return o12_norm_bk(f, lote, ind, ids, out, os, outd, ods, wd, bd);
}
static void o12_norm_fim(o12_filtro *f) {
    o12_f_norm *c = (o12_f_norm *)f;
    free(c->dono_beta); free(c->dono_gamma); free(c->xhat); free(c->inv);
}
static o12_nd *o12_norm_ptr(o12_filtro *f, uint32_t alvo) {
    o12_f_norm *c = (o12_f_norm *)f;
    o12_nd *d = alvo == 0 ? &c->p.gamma : alvo == 1 ? &c->p.beta : 0;
    return d && d->data ? d : 0;
}
o12_filtro *o12_cria_norm(uint32_t tipo, const o12_p_norm *p, const o12_fparams *fp) {
    if (!p || tipo < O12_FT_BATCHNORM || tipo > O12_FT_GROUPNORM || !o12_act_elementar(p->act.function)) return 0;
    o12_img g;
    if (o12_img_de(&p->i, &g) || o12_contagem(&p->i) != o12_contagem(&p->o)) return 0;
    if (tipo == O12_FT_GROUPNORM && (!p->num_groups || g.c % p->num_groups)) return 0;
    if (tipo == O12_FT_LAYERNORM) {
        /* beta e gamma: a forma normalizada (CHW, HW ou W) ou a amostra inteira, como o macOS aceita */
        size_t np = p->axis == 0 ? g.w * g.h * g.c : p->axis == 1 ? g.w * g.h : g.w, n = g.w * g.h * g.c;
        if (p->axis > 2) return 0;
        if (p->beta.data && o12_contagem(&p->beta) != np && o12_contagem(&p->beta) != n) return 0;
        if (p->gamma.data && o12_contagem(&p->gamma) != np && o12_contagem(&p->gamma) != n) return 0;
    } else {
        if (p->beta.data && o12_contagem(&p->beta) < g.c) return 0;
        if (p->gamma.data && o12_contagem(&p->gamma) < g.c) return 0;
    }
    if (p->momentum < 0 || p->momentum > 1) return 0;
    o12_f_norm *c = (o12_f_norm *)o12_novo_filtro(sizeof *c, O12_K_NORM);
    if (!c) return 0;
    c->p = *p; c->tipo = tipo; c->g = g; c->n = g.w * g.h * g.c;
    /* beta e gamma ficam com o filtro (treináveis pelo BNNSGetPointer); média e variância móveis são do cliente */
    if ((p->beta.data && o12_copia_param(&c->p.beta, &p->beta, fp, &c->dono_beta)) ||
        (p->gamma.data && o12_copia_param(&c->p.gamma, &p->gamma, fp, &c->dono_gamma))) { o12_norm_fim(&c->f); free(c); return 0; }
    if ((p->mmean.data && p->mmean.data_type != O12_F32) || (p->mvar.data && p->mvar.data_type != O12_F32)) {
        o12_norm_fim(&c->f); free(c); return 0;
    }
    c->f.ap = o12_norm_ap; c->f.apt = o12_norm_treino; c->f.bk = o12_norm_bk_gen; c->f.fim = o12_norm_fim;
    c->f.ponteiro = o12_norm_ptr; c->f.ent = &c->p.i; c->f.sai = &c->p.o;
    return &c->f;
}
void *BNNSFilterCreateLayerNormalization(uint32_t tipo, const o12_p_norm *p, const o12_fparams *fp) {
    return o12_cria_norm(tipo, p, fp);
}

/* ======================= camada composta ======================= */
typedef struct {
    o12_filtro f;
    o12_filtro *a, *b;             /* a: conv/fc/transposta/aritmética; b: normalização ou quantização */
    int b_quant;
    o12_p_quant q;
    o12_nd meio;                   /* descritor da saída de 'a' (= entrada de 'b') */
    float *buf; size_t buf_n;
} o12_f_fused;
int o12_quantiza(const o12_p_quant *q, size_t lote, const void *in, size_t is, void *out, size_t os);
static int o12_fused_meio(o12_f_fused *c, size_t lote) {
    size_t n = o12_contagem(&c->meio);
    if (c->buf_n < lote * n) { free(c->buf); c->buf = malloc(lote * n * sizeof(float)); c->buf_n = c->buf ? lote * n : 0; }
    return c->buf ? 0 : -1;
}
static int o12_fused_treino(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os, bool treino) {
    o12_f_fused *c = (o12_f_fused *)f;
    if (c->a->tipo == O12_K_ARIT || o12_fused_meio(c, lote)) return -1;
    size_t n = o12_contagem(&c->meio);
    int r = c->a->ap(c->a, lote, in, is, c->buf, n);
    if (r) return r;
    if (c->b_quant) return o12_quantiza(&c->q, lote, c->buf, n, out, os);
    return o12_norm_treino(c->b, lote, c->buf, n, out, os, treino);
}
static int o12_fused_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    return o12_fused_treino(f, lote, in, is, out, os, false);
}
int BNNSFusedFilterApplyBatch(void *p, size_t lote, const void *in, size_t is, void *out, size_t os, bool treino) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || f->tipo != O12_K_FUSED) return -1;
    return o12_fused_treino(f, lote, in, is, out, os, treino);
}
int BNNSFusedFilterApplyMultiInputBatch(void *p, size_t lote, size_t ninp, const void **in, const size_t *is, void *out,
                                        size_t os, bool treino) {
    o12_f_fused *c = (o12_f_fused *)o12_filtro_de(p);
    if (!c || c->f.tipo != O12_K_FUSED || c->a->tipo != O12_K_ARIT || c->b_quant || o12_fused_meio(c, lote)) return -1;
    size_t n = o12_contagem(&c->meio);
    int r = o12_arit_aplica(c->a, lote, ninp, in, is, c->buf, n);
    return r ? r : o12_norm_treino(c->b, lote, c->buf, n, out, os, treino);
}
int BNNSFusedFilterApplyBackwardBatch(void *p, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                                      const void *out, size_t os, o12_nd *outd, size_t ods, o12_nd **dp) {
    o12_f_fused *c = (o12_f_fused *)o12_filtro_de(p);
    if (!c || c->f.tipo != O12_K_FUSED || c->b_quant || c->a->tipo == O12_K_ARIT || !outd || !c->buf) return -1;
    size_t n = o12_contagem(&c->meio);
    float *dm = malloc(lote * n * sizeof(float));
    if (!dm) return -1;
    o12_nd dmd = c->meio; dmd.data = dm; dmd.data_type = O12_F32; dmd.flags = 0; o12_contiguo(&dmd);
    dmd.data_scale = 1; dmd.data_bias = 0;
    int r = o12_norm_bk(c->b, lote, &dmd, n, out, os, outd, ods, dp ? dp[2] : 0, dp ? dp[3] : 0);
    if (!r) r = c->a->bk(c->a, lote, in, is, ind, ids, c->buf, n, &dmd, n, dp ? dp[0] : 0, dp ? dp[1] : 0);
    free(dm);
    return r;
}
int BNNSFusedFilterApplyBackwardMultiInputBatch(void *p, size_t lote, size_t ninp, const void **in, const size_t *is,
                                                o12_nd **ind, const size_t *ids, const void *out, size_t os,
                                                o12_nd *outd, size_t ods, o12_nd **dp) {
    o12_f_fused *c = (o12_f_fused *)o12_filtro_de(p);
    if (!c || c->f.tipo != O12_K_FUSED || c->a->tipo != O12_K_ARIT || !outd || !c->buf) return -1;
    size_t n = o12_contagem(&c->meio);
    float *dm = malloc(lote * n * sizeof(float));
    if (!dm) return -1;
    o12_nd dmd = c->meio; dmd.data = dm; dmd.data_type = O12_F32; dmd.flags = 0; o12_contiguo(&dmd);
    dmd.data_scale = 1; dmd.data_bias = 0;
    int r = o12_norm_bk(c->b, lote, &dmd, n, out, os, outd, ods, dp ? dp[0] : 0, dp ? dp[1] : 0);
    if (!r) r = o12_arit_bk(c->a, lote, ninp, in, is, ind, ids, c->buf, n, &dmd, n);
    free(dm);
    return r;
}
static void o12_fused_fim(o12_filtro *f) {
    o12_f_fused *c = (o12_f_fused *)f;
    bnns_o12_destruir(c->a); if (c->b) bnns_o12_destruir(c->b); free(c->buf);
}
void *BNNSFilterCreateFusedLayer(size_t nf, const uint32_t *tipos, const void **lp, const o12_fparams *fp) {
    if (nf != 2 || !tipos || !lp || !lp[0] || !lp[1]) return 0;
    uint32_t t0 = tipos[0], t1 = tipos[1];
    int quant = t1 == O12_FT_QUANT, norm = t1 >= O12_FT_BATCHNORM && t1 <= O12_FT_GROUPNORM;
    if (!quant && !norm) return 0;
    o12_filtro *a = 0;
    const o12_nd *meio = 0;
    o12_nd m;
    if (t0 == O12_FT_CONV || t0 == O12_FT_TCONV) {
        o12_p_conv pc = *(const o12_p_conv *)lp[0];
        m = pc.o; m.data_type = O12_F32; m.data_scale = 1; m.data_bias = 0; o12_contiguo(&m); pc.o = m;
        a = o12_cria_conv(&pc, fp, t0 == O12_FT_TCONV); meio = &m;
    } else if (t0 == O12_FT_FC) {
        o12_p_fc pf = *(const o12_p_fc *)lp[0];
        m = pf.o; m.data_type = O12_F32; m.data_scale = 1; m.data_bias = 0; o12_contiguo(&m); pf.o = m;
        a = o12_cria_fc(&pf, fp); meio = &m;
    } else if (t0 == O12_FT_ARIT && norm) {
        a = o12_cria_arit(lp[0], fp);
        if (a && a->sai) {
            o12_nd *s_ = (o12_nd *)a->sai;
            s_->data_type = O12_F32; s_->data_scale = 1; s_->data_bias = 0; o12_contiguo(s_);
            m = *s_; meio = &m;
        }
    }
    if (!a || !meio) { if (a) bnns_o12_destruir(a); return 0; }
    o12_f_fused *c = (o12_f_fused *)o12_novo_filtro(sizeof *c, O12_K_FUSED);
    if (!c) { bnns_o12_destruir(a); return 0; }
    c->a = a; c->meio = *meio; c->meio.data = 0;
    if (norm) {
        o12_p_norm pn = *(const o12_p_norm *)lp[1];
        pn.i = c->meio; pn.i.data_type = O12_F32; pn.i.data_scale = 1; pn.i.data_bias = 0; o12_contiguo(&pn.i);
        c->b = o12_cria_norm(t1, &pn, fp);
        if (!c->b) { bnns_o12_destruir(a); free(c); return 0; }
        c->f.sai = c->b->sai;
    } else {
        c->b_quant = 1; c->q = *(const o12_p_quant *)lp[1];
        c->q.i = c->meio; c->q.i.data_type = O12_F32; c->q.i.data_scale = 1; c->q.i.data_bias = 0; o12_contiguo(&c->q.i);
        c->f.sai = &c->q.o;
    }
    c->meio.data_type = O12_F32; c->meio.data_scale = 1; c->meio.data_bias = 0; o12_contiguo(&c->meio);
    c->f.ap = o12_fused_ap; c->f.apt = o12_fused_treino; c->f.fim = o12_fused_fim; c->f.ent = a->ent;
    return &c->f;
}
