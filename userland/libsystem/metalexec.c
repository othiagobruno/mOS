/*
 * mOS libSystem — execução dos comandos do Metal por software: formatos de pixel (leitura/escrita de
 * texels, sRGB, half, 10:10:10:2, 11:11:10), amostragem (nearest/linear, mipmaps, endereçamento,
 * cubemaps), rasterizador de triângulos/linhas/pontos (recorte no espaço de recorte, viewport,
 * scissor, culling, regra top-left, interpolação com correção de perspectiva, flat e
 * no_perspective, teste de profundidade e stencil, blending com todos os fatores e operações,
 * máscara de escrita), compute (threadgroups, threadgroup memory) e blit.
 */
#include "metalint.h"
#include "mtltex.h"

double pow(double, double), floor(double), sqrt(double), round(double), fabs(double), ldexp(double, int), ceil(double), exp(double);
u16 msl_f2h(float f);
float msl_h2f(u16 h);

/* estêncil e profundidade crus */
static u32 st_get(const msl_tex_t *t, int x, int y, int slice, int lvl) {
    u8 *q = mx_texel(t, x, y, 0, slice, lvl);
    switch (t->fmt) {
    case 253: return q[0];
    case 255: case 262: return q[3];
    case 260: case 261: return q[4];
    }
    return 0;
}
static void st_set(const msl_tex_t *t, int x, int y, int slice, int lvl, u32 v) {
    u8 *q = mx_texel(t, x, y, 0, slice, lvl);
    switch (t->fmt) {
    case 253: q[0] = (u8)v; break;
    case 255: case 262: q[3] = (u8)v; break;
    case 260: case 261: q[4] = (u8)v; break;
    }
}

void mx_tex_layout(mtex_t *m, u64 bpr0) {
    msl_tex_t *t = &m->t;
    int bpp = mx_bpp(m->fmt);
    t->fmt = m->fmt;
    t->type = m->type;
    t->w = (int)m->w;
    t->h = (int)m->h;
    t->d = (int)m->d;
    t->levels = m->levels;
    t->swizzle = m->swizzle == 0x05040302u ? 0 : m->swizzle;
    int faces = m->type == MSL_TEX_CUBE || m->type == MSL_TEX_CUBE_ARRAY ? 6 : 1;
    t->slices = (m->arrlen ? m->arrlen : 1) * faces;
    /* multiamostra: uma fatia por amostra (camada*N + amostra, mtlshader.h) */
    t->samples = (m->type == MSL_TEX_2D_MS || m->type == MSL_TEX_2D_MS_ARRAY) && m->samples > 1 ? m->samples : 0;
    if (t->samples) t->slices *= t->samples;
    u64 off = 0;
    for (int l = 0; l < m->levels && l < 16; l++) {
        u64 w = m->w >> l, h = m->h >> l, d = m->d >> l;
        if (!w) w = 1;
        if (!h) h = 1;
        if (!d) d = 1;
        u64 bpr = l == 0 && bpr0 ? bpr0 : w * bpp;
        t->loff[l] = off;
        t->lbpr[l] = bpr;
        t->lslice[l] = bpr * h * d;
        off += t->lslice[l] * t->slices;
    }
}
/* tamanho total de uma textura com o layout acima */
u64 mx_tex_bytes(mtex_t *m) {
    msl_tex_t *t = &m->t;
    int l = m->levels - 1;
    if (l < 0) return 0;
    return t->loff[l] + t->lslice[l] * t->slices;
}

/* conversão para BGRA8 (CAMetalLayer com formato que o compositor não lê direto) */
void mx_to_bgra8(mtex_t *src, u8 *dst, u64 dbpr) {
    const pf_t *bg = mx_pf(80);
    mx_srgb_init();
    for (u64 y = 0; y < src->h; y++)
        for (u64 x = 0; x < src->w; x++) {
            double v[4];
            msl_tex_load(&src->t, (int)x, (int)y, 0, 0, 0, v);
            if ((src->fmt == 115 || src->fmt == 125 || src->fmt == 552 || src->fmt == 554)) {
                /* conteúdo linear: codifica em sRGB para a tela */
                for (int i = 0; i < 3; i++) { double l = mx_cl01(v[i]); v[i] = l <= 0.0031308 ? l * 12.92 : 1.055 * pow(l, 1 / 2.4) - 0.055; }
            }
            mx_encode(bg, dst + y * dbpr + x * 4, v);
        }
}

/* ================================================================ utilidades de blobs */
static void get_field(const u8 *p, int scal, int n, double *v) {
    for (int i = 0; i < n; i++) {
        switch (scal) {
        case MSL_FLOAT: v[i] = ((const float *)p)[i]; break;
        case MSL_HALF: v[i] = msl_h2f(((const u16 *)p)[i]); break;
        case MSL_INT: v[i] = ((const i32 *)p)[i]; break;
        case MSL_UINT: v[i] = ((const u32 *)p)[i]; break;
        case MSL_SHORT: v[i] = ((const i16 *)p)[i]; break;
        case MSL_USHORT: v[i] = ((const u16 *)p)[i]; break;
        case MSL_CHAR: v[i] = ((const i8 *)p)[i]; break;
        case MSL_UCHAR: case MSL_BOOL: v[i] = p[i]; break;
        case MSL_LONG: v[i] = (double)((const i64 *)p)[i]; break;
        case MSL_ULONG: v[i] = (double)((const u64 *)p)[i]; break;
        default: v[i] = 0;
        }
    }
}
static void put_field(u8 *p, int scal, int n, const double *v) {
    for (int i = 0; i < n; i++) {
        double x = v[i];
        switch (scal) {
        case MSL_FLOAT: ((float *)p)[i] = (float)x; break;
        case MSL_HALF: ((u16 *)p)[i] = msl_f2h((float)x); break;
        case MSL_INT: ((i32 *)p)[i] = (i32)x; break;
        case MSL_UINT: ((u32 *)p)[i] = (u32)(i64)x; break;
        case MSL_SHORT: ((i16 *)p)[i] = (i16)x; break;
        case MSL_USHORT: ((u16 *)p)[i] = (u16)(i64)x; break;
        case MSL_CHAR: ((i8 *)p)[i] = (i8)x; break;
        case MSL_UCHAR: ((u8 *)p)[i] = (u8)(i64)x; break;
        case MSL_BOOL: p[i] = x != 0; break;
        case MSL_LONG: ((i64 *)p)[i] = (i64)x; break;
        case MSL_ULONG: ((u64 *)p)[i] = (u64)x; break;
        }
    }
}
/* componente i de um campo com matriz/float3: os vetores de 3 têm 4 slots */
static int fstride(const msl_field_t *f) { return f->n == 3 && f->size >= 4 * (f->scal == MSL_HALF ? 2 : 4) ? 4 : f->n; }

/* formatos de vértice -> double[4] */
static void vfetch(int fmt, const u8 *q, double o[4]) {
    o[0] = o[1] = o[2] = 0;
    o[3] = 1;
    static const struct { u8 kind, n; } vf[] = {
        {0, 0}, {PK_U8, 2}, {PK_U8, 3}, {PK_U8, 4}, {PK_S8, 2}, {PK_S8, 3}, {PK_S8, 4}, {PK_UN8, 2}, {PK_UN8, 3}, {PK_UN8, 4},
        {PK_SN8, 2}, {PK_SN8, 3}, {PK_SN8, 4}, {PK_U16, 2}, {PK_U16, 3}, {PK_U16, 4}, {PK_S16, 2}, {PK_S16, 3}, {PK_S16, 4},
        {PK_UN16, 2}, {PK_UN16, 3}, {PK_UN16, 4}, {PK_SN16, 2}, {PK_SN16, 3}, {PK_SN16, 4}, {PK_HALF, 2}, {PK_HALF, 3},
        {PK_HALF, 4}, {PK_F32, 1}, {PK_F32, 2}, {PK_F32, 3}, {PK_F32, 4}, {PK_S32, 1}, {PK_S32, 2}, {PK_S32, 3}, {PK_S32, 4},
        {PK_U32, 1}, {PK_U32, 2}, {PK_U32, 3}, {PK_U32, 4}, {PK_RGB10A2, 4}, {PK_RGB10A2, 4}, {PK_UN8, 4}, {0, 0}, {0, 0},
        {PK_U8, 1}, {PK_S8, 1}, {PK_UN8, 1}, {PK_SN8, 1}, {PK_U16, 1}, {PK_S16, 1}, {PK_UN16, 1}, {PK_SN16, 1}, {PK_HALF, 1},
        {PK_UN8, 4}};
    if (fmt <= 0 || fmt > 54) return;
    pf_t p = {0, 0, vf[fmt].n, vf[fmt].kind, (u8)(fmt == 42 ? PF_BGRA : 0)};
    if (fmt == 40) {   /* Int1010102Normalized */
        u32 v = *(const u32 *)q;
        for (int i = 0; i < 3; i++) { i32 c = (i32)(v << (22 - i * 10)) >> 22; o[i] = mx_clm11(c / 511.0); }
        o[3] = mx_clm11(((i32)v >> 30) / 1.0);
        return;
    }
    mx_decode(&p, q, o);
}

/* ================================================================ render */
typedef struct {
    double x, y, z, w;        /* recorte */
    u8 *blob;
} cv_t;                       /* vértice no espaço de recorte */
typedef struct {
    double x, y, z, iw;       /* tela */
    u8 *blob;
} sv_t;

typedef struct {
    rpass_t *rp;
    rstate_t *st;
    mrpipe_t *pp;
    int W, H;
    msl_tex_t *ct[8];
    int cl[8], cs[8], cz[8];
    msl_tex_t *dt, *stt;
    int dl, ds, sl, ss;
    u8 *fin;                  /* blob do stage_in do fragmento */
    u8 *fout;
    msl_ctx_t fc;
    int x0, y0, x1, y1;       /* recorte final (scissor/alvo) */
    double vx, vy, vw, vh, zn, zf;
    int early;                /* teste de profundidade antes do shader */
    u32 prim_id;
    /* multiamostra */
    int ns;                   /* amostras por pixel dos anexos */
    u32 full;
    float spos[8][2];
    double dzx, dzy;          /* gradiente da profundidade do triângulo (z em cada amostra) */
    int cen_ok;               /* centro fora do triângulo: entradas centroid usam cen_l */
    double cen_l[3];
    /* derivadas (dfdx/dfdy/fwidth e lod implícita): o fragmento roda antes nos vizinhos x+1 e y+1 */
    int deriv, has_dl;
    double dlx[3], dly[3];    /* variação das baricêntricas por pixel em x e em y (triângulo corrente) */
} rctx_t;

static int cmpf(int f, double a, double b) {
    switch (f) {
    case 0: return 0;
    case 1: return a < b;
    case 2: return a == b;
    case 3: return a <= b;
    case 4: return a > b;
    case 5: return a != b;
    case 6: return a >= b;
    default: return 1;
    }
}
static u32 stencil_op(int op, u32 cur, u32 ref) {
    switch (op) {
    case 1: return 0;
    case 2: return ref;
    case 3: return cur < 255 ? cur + 1 : 255;
    case 4: return cur > 0 ? cur - 1 : 0;
    case 5: return ~cur & 255;
    case 6: return (cur + 1) & 255;
    case 7: return (cur - 1) & 255;
    default: return cur;
    }
}
static double bfac(int f, int i, const double *s, const double *d, const float *bc) {
    switch (f) {
    case 0: return 0;
    case 1: return 1;
    case 2: case 15: return s[i];
    case 3: case 16: return 1 - s[i];
    case 4: case 17: return s[3];
    case 5: case 18: return 1 - s[3];
    case 6: return d[i];
    case 7: return 1 - d[i];
    case 8: return d[3];
    case 9: return 1 - d[3];
    case 10: return i < 3 ? (s[3] < 1 - d[3] ? s[3] : 1 - d[3]) : 1;
    case 11: return bc[i];
    case 12: return 1 - bc[i];
    case 13: return bc[3];
    case 14: return 1 - bc[3];
    }
    return 1;
}
static double bop(int op, double s, double fs, double d, double fd) {
    switch (op) {
    case 1: return s * fs - d * fd;
    case 2: return d * fd - s * fs;
    case 3: return s < d ? s : d;
    case 4: return s > d ? s : d;
    default: return s * fs + d * fd;
    }
}

/* estêncil e profundidade de uma amostra (fatia slice*N + k) */
#define SSL(R, base, k) ((base) * (R)->ns + (k))
static void st_op(rctx_t *R, int px, int py, int k, stencil_t *sd, int op, u32 scur, u32 sref) {
    u32 nv = stencil_op(op, scur, sref);
    st_set(R->stt, px, py, SSL(R, R->ss, k), R->sl, (scur & ~sd->wmask) | (nv & sd->wmask));
}
/* preenche o stage_in do fragmento em (px, py) com as baricêntricas l[]; cen: usa o centroid quando o centro está fora */
static void frag_stage_in(rctx_t *R, int px, int py, const double l[3], sv_t *const v[3], double z, double iw, int smp, int cen) {
    mrpipe_t *pp = R->pp;
    {
        double w[3];
        double pw = iw != 0 ? 1 / iw : 0;
        for (int i = 0; i < 3; i++) w[i] = l[i] * v[i]->iw * pw;
        for (int i = 0; i < pp->nfin; i++) {
            const msl_field_t *fi = &pp->fin[i];
            if (!fi->n) continue;
            int m = pp->fmap[i];
            u8 *dst = R->fin + fi->off;
            double out[16] = {0};
            if (m == -2) {
                out[0] = smp ? px + R->spos[smp - 1][0] : px + 0.5; out[1] = smp ? py + R->spos[smp - 1][1] : py + 0.5; out[2] = z; out[3] = iw;
            } else if (m >= 0) {
                const msl_field_t *vo = &pp->vout[m];
                int n = vo->n < fi->n ? vo->n : fi->n;
                if (n > 16) n = 16;
                int vs = fstride(vo);
                double a[16], b[16], c[16];
                if (vo->n > 4) {          /* matriz: por coluna */
                    get_field(v[0]->blob + vo->off, vo->scal, vo->size / (vo->scal == MSL_HALF ? 2 : 4), a);
                    get_field(v[1]->blob + vo->off, vo->scal, vo->size / (vo->scal == MSL_HALF ? 2 : 4), b);
                    get_field(v[2]->blob + vo->off, vo->scal, vo->size / (vo->scal == MSL_HALF ? 2 : 4), c);
                } else {
                    get_field(v[0]->blob + vo->off, vo->scal, vs, a);
                    get_field(v[1]->blob + vo->off, vo->scal, vs, b);
                    get_field(v[2]->blob + vo->off, vo->scal, vs, c);
                }
                int interp = pp->finterp[i];
                int isint = vo->scal != MSL_FLOAT && vo->scal != MSL_HALF;
                int cnt = vo->n > 4 ? vo->size / (vo->scal == MSL_HALF ? 2 : 4) : n;
                const double *ll = l, *ww = w;
                double lc[3], wc[3];
                if (cen && R->cen_ok && (pp->centroid >> i & 1)) {
                    /* centroid_*: o centro está fora do primitivo; usa a primeira amostra coberta */
                    for (int q = 0; q < 3; q++) lc[q] = R->cen_l[q];
                    double ic = lc[0] * v[0]->iw + lc[1] * v[1]->iw + lc[2] * v[2]->iw, pc = ic != 0 ? 1 / ic : 0;
                    for (int q = 0; q < 3; q++) wc[q] = lc[q] * v[q]->iw * pc;
                    ll = lc; ww = wc;
                }
                for (int k = 0; k < cnt && k < 16; k++) {
                    if (interp == MSL_INTERP_FLAT || isint) out[k] = a[k];
                    else if (interp == MSL_INTERP_NOPERSP) out[k] = ll[0] * a[k] + ll[1] * b[k] + ll[2] * c[k];
                    else out[k] = ww[0] * a[k] + ww[1] * b[k] + ww[2] * c[k];
                }
                if (vo->n > 4) { put_field(dst, fi->scal, cnt < fi->size / 4 ? cnt : fi->size / (fi->scal == MSL_HALF ? 2 : 4), out); continue; }
                put_field(dst, fi->scal, n, out);
                continue;
            }
            put_field(dst, fi->scal, fi->n > 16 ? 16 : fi->n, out);
        }
    }
}
/* um fragmento: l[] = baricêntricas no ponto avaliado, v[] = vértices. cov: amostras cobertas (bit por amostra);
 * smp: 0 = avaliado no centro do pixel, k+1 = avaliado na amostra k (sombreamento por amostra) */
static void fragment(rctx_t *R, int px, int py, const double l[3], sv_t *const v[3], int front, const float *pcoord, u32 cov, int smp) {
    mrpipe_t *pp = R->pp;
    rstate_t *st = R->st;
    double z = l[0] * v[0]->z + l[1] * v[1]->z + l[2] * v[2]->z + st->dbias;
    if (st->dclip) z = z < 0 ? 0 : z > 1 ? 1 : z;
    double iw = l[0] * v[0]->iw + l[1] * v[1]->iw + l[2] * v[2]->iw;
    double zs[8];
    for (int k = 0; k < R->ns; k++) {
        zs[k] = z;
        if (R->ns > 1 && !smp) {
            zs[k] = z + R->dzx * (R->spos[k][0] - 0.5) + R->dzy * (R->spos[k][1] - 0.5);
            if (st->dclip) zs[k] = zs[k] < 0 ? 0 : zs[k] > 1 ? 1 : zs[k];
        }
    }
    mdss_t *dss = st->dss;
    int dtest = R->dt && dss && (dss->dcmp != 7 || dss->dwrite);
    int stest = R->stt && dss && dss->stencil_on;
    stencil_t *sd = dss ? (front ? &dss->front : &dss->back) : 0;
    u32 sref = front ? st->sref_f : st->sref_b;
    double dcur[8] = {0};
    u32 scur[8] = {0};
    /* antes do shader: estêncil sempre, profundidade se o teste é cedo */
    for (int k = 0; k < R->ns; k++) {
        if (!(cov >> k & 1)) continue;
        if (R->dt) { double t[4]; msl_tex_load(R->dt, px, py, 0, SSL(R, R->ds, k), R->dl, t); dcur[k] = t[0]; }
        if (stest) {
            scur[k] = st_get(R->stt, px, py, SSL(R, R->ss, k), R->sl);
            if (!cmpf(sd->cmp, (double)(sref & sd->rmask), (double)(scur[k] & sd->rmask))) { st_op(R, px, py, k, sd, sd->fail, scur[k], sref); cov &= ~(1u << k); continue; }
        }
        if (R->early && dtest && !cmpf(dss->dcmp, zs[k], dcur[k])) {
            if (stest) st_op(R, px, py, k, sd, sd->dfail, scur[k], sref);
            cov &= ~(1u << k);
        }
    }
    if (!cov) return;
    /* stage_in do fragmento */
    msl_fn_t *ff = pp->ffn;
    if (ff) {
        msl_ctx_t *c = &R->fc;
        msl_deriv_t D;
        if (R->deriv && R->has_dl) {
            /* vizinhos x+1 e y+1 primeiro, gravando os argumentos das derivadas e as coordenadas das amostragens */
            D.n[0] = D.n[1] = 0;
            for (int nb = 1; nb <= 2; nb++) {
                const double *dl = nb == 1 ? R->dlx : R->dly;
                double ln[3] = {l[0] + dl[0], l[1] + dl[1], l[2] + dl[2]};
                double zn = ln[0] * v[0]->z + ln[1] * v[1]->z + ln[2] * v[2]->z + st->dbias;
                double iwn = ln[0] * v[0]->iw + ln[1] * v[1]->iw + ln[2] * v[2]->iw;
                frag_stage_in(R, px + (nb == 1), py + (nb == 2), ln, v, zn, iwn, smp, 0);
                c->stage_in = R->fin;
                c->fragpos[0] = (float)(smp ? px + (nb == 1) + R->spos[smp - 1][0] : px + (nb == 1) + 0.5);
                c->fragpos[1] = (float)(smp ? py + (nb == 2) + R->spos[smp - 1][1] : py + (nb == 2) + 0.5);
                c->fragpos[2] = (float)zn;
                c->fragpos[3] = (float)iwn;
                c->front_facing = front;
                c->discarded = 0;
                c->primitive_id = R->prim_id;
                c->sample_id = smp ? (u32)(smp - 1) : 0;
                c->sample_mask = cov;
                if (pcoord) { c->point_coord[0] = pcoord[0]; c->point_coord[1] = pcoord[1]; }
                D.mode = nb;
                D.k = 0;
                c->deriv = &D;
                memset(R->fout, 0, pp->fout_size + 16);
                msl_run(ff, c, R->fout);
            }
            D.mode = 3;
            D.k = 0;
            c->deriv = &D;
        } else c->deriv = 0;
        frag_stage_in(R, px, py, l, v, z, iw, smp, 1);
        c->stage_in = R->fin;
        c->fragpos[0] = (float)(smp ? px + R->spos[smp - 1][0] : px + 0.5);
        c->fragpos[1] = (float)(smp ? py + R->spos[smp - 1][1] : py + 0.5);
        c->fragpos[2] = (float)z;
        c->fragpos[3] = (float)iw;
        c->front_facing = front;
        c->discarded = 0;
        c->primitive_id = R->prim_id;
        c->sample_id = smp ? (u32)(smp - 1) : 0;
        c->sample_mask = cov;
        if (pcoord) { c->point_coord[0] = pcoord[0]; c->point_coord[1] = pcoord[1]; }
        memset(R->fout, 0, pp->fout_size + 16);
        msl_run(ff, c, R->fout);
        if (c->discarded) return;
        if (pp->fdepth >= 0) {
            double dv;
            get_field(R->fout + pp->fout[pp->fdepth].off, pp->fout[pp->fdepth].scal, 1, &dv);
            for (int k = 0; k < R->ns; k++) zs[k] = dv;
        }
        if (R->ns > 1) {
            /* cobertura depois do shader: alfa -> cobertura e [[sample_mask]] */
            if (pp->a2c && pp->fcolor[0] >= 0) {
                double s0[4] = {0, 0, 0, 1};
                const msl_field_t *fo = &pp->fout[pp->fcolor[0]];
                get_field(R->fout + fo->off, fo->scal, fo->n > 4 ? 4 : fo->n, s0);
                int kk = (int)(mx_cl01(s0[3]) * R->ns + 0.5);
                cov &= kk >= 32 ? ~0u : (1u << kk) - 1;
            }
            if (pp->fmask >= 0) { double mv; get_field(R->fout + pp->fout[pp->fmask].off, pp->fout[pp->fmask].scal, 1, &mv); cov &= (u32)(i64)mv; }
            if (!cov) return;
        }
    }
    /* depois do shader, em cada amostra: profundidade (se não foi cedo), estêncil, escrita */
    for (int k = 0; k < R->ns; k++) {
        if (!(cov >> k & 1)) continue;
        if (!R->early && dtest && !cmpf(dss->dcmp, zs[k], dcur[k])) {
            if (stest) st_op(R, px, py, k, sd, sd->dfail, scur[k], sref);
            continue;
        }
        if (stest) st_op(R, px, py, k, sd, sd->pass, scur[k], sref);
        if (R->dt && dss && dss->dwrite) { double t[4] = {zs[k], 0, 0, 0}; msl_tex_store(R->dt, px, py, 0, SSL(R, R->ds, k), R->dl, t); }
        if (!ff) continue;
        for (int i = 0; i < 8; i++) {
            if (!R->ct[i] || pp->fcolor[i] < 0) continue;
            cattach_t *ca = &pp->ca[i];
            if (!ca->wmask) continue;
            const msl_field_t *fo = &pp->fout[pp->fcolor[i]];
            double s[4] = {0, 0, 0, 1};
            get_field(R->fout + fo->off, fo->scal, fo->n > 4 ? 4 : fo->n, s);
            if (R->ns > 1 && pp->a2one) s[3] = 1;
            msl_tex_t *t = R->ct[i];
            int isint = msl_fmt_isint(t->fmt);
            int sl = SSL(R, R->cs[i], k);
            double d[4];
            int needd = (ca->blend && !isint) || ca->wmask != 0xF;
            if (needd) msl_tex_load(t, px, py, R->cz[i], sl, R->cl[i], d);
            if (ca->blend && !isint) {
                int fl = t->fmt != 115 && t->fmt != 125 && t->fmt != 25 && t->fmt != 65 && t->fmt != 55 && t->fmt != 105 && t->fmt != 92;
                if (fl) for (int q = 0; q < 4; q++) s[q] = mx_cl01(s[q]);
                double o[4];
                for (int q = 0; q < 3; q++) o[q] = bop(ca->rgbop, s[q], bfac(ca->srgb, q, s, d, st->bc), d[q], bfac(ca->drgb, q, s, d, st->bc));
                o[3] = bop(ca->aop, s[3], bfac(ca->sa, 3, s, d, st->bc), d[3], bfac(ca->da, 3, s, d, st->bc));
                for (int q = 0; q < 4; q++) s[q] = o[q];
            }
            if (ca->wmask != 0xF) {
                if (!(ca->wmask & 8)) s[0] = d[0];
                if (!(ca->wmask & 4)) s[1] = d[1];
                if (!(ca->wmask & 2)) s[2] = d[2];
                if (!(ca->wmask & 1)) s[3] = d[3];
            }
            msl_tex_store(t, px, py, R->cz[i], sl, R->cl[i], s);
        }
    }
}

static sv_t to_screen(rctx_t *R, const cv_t *c) {
    sv_t s;
    double iw = c->w != 0 ? 1 / c->w : 0;
    s.x = R->vx + (c->x * iw + 1) * 0.5 * R->vw;
    s.y = R->vy + (1 - c->y * iw) * 0.5 * R->vh;
    s.z = R->zn + c->z * iw * (R->zf - R->zn);
    s.iw = iw;
    s.blob = c->blob;
    return s;
}

static void raster_line(rctx_t *R, sv_t *a, sv_t *b) {
    double dx = b->x - a->x, dy = b->y - a->y;
    double len = fabs(dx) > fabs(dy) ? fabs(dx) : fabs(dy);
    int steps = (int)(len + 0.5);
    if (steps < 1) steps = 1;
    sv_t *vv[3] = {a, b, b};
    R->has_dl = 0;   /* linha: derivadas 0 */
    for (int i = 0; i <= steps; i++) {
        double t = (double)i / steps;
        int px = (int)floor(a->x + dx * t), py = (int)floor(a->y + dy * t);
        if (i == steps && steps > 1) break;  /* último pixel fica para o segmento seguinte */
        if (px < R->x0 || py < R->y0 || px >= R->x1 || py >= R->y1) continue;
        double l[3] = {1 - t, t, 0};
        fragment(R, px, py, l, vv, 1, 0, R->full, 0);   /* linhas: todas as amostras do pixel */
    }
}

static void raster_tri(rctx_t *R, sv_t *v0, sv_t *v1, sv_t *v2) {
    rstate_t *st = R->st;
    double area = (v1->x - v0->x) * (v2->y - v0->y) - (v2->x - v0->x) * (v1->y - v0->y);
    if (area == 0 || area != area) return;
    /* área > 0 = sentido horário na tela (y para baixo) */
    int cw = area > 0;
    int front = st->wind == 0 ? cw : !cw;
    if ((st->cull == 1 && front) || (st->cull == 2 && !front)) return;
    if (st->fill == 1) { raster_line(R, v0, v1); raster_line(R, v1, v2); raster_line(R, v2, v0); return; }
    sv_t *v[3] = {v0, v1, v2};
    if (area < 0) { v[1] = v2; v[2] = v1; area = -area; }
    double minx = v[0]->x, maxx = v[0]->x, miny = v[0]->y, maxy = v[0]->y;
    for (int i = 1; i < 3; i++) {
        if (v[i]->x < minx) minx = v[i]->x;
        if (v[i]->x > maxx) maxx = v[i]->x;
        if (v[i]->y < miny) miny = v[i]->y;
        if (v[i]->y > maxy) maxy = v[i]->y;
    }
    int x0 = (int)floor(minx), x1 = (int)floor(maxx) + 1, y0 = (int)floor(miny), y1 = (int)floor(maxy) + 1;
    if (x0 < R->x0) x0 = R->x0;
    if (y0 < R->y0) y0 = R->y0;
    if (x1 > R->x1) x1 = R->x1;
    if (y1 > R->y1) y1 = R->y1;
    if (x0 >= x1 || y0 >= y1) return;
    /* arestas e (a->b): E = (bx-ax)(py-ay) - (by-ay)(px-ax); positivo dentro */
    double ex[3], ey[3];
    int own[3];
    for (int i = 0; i < 3; i++) {
        sv_t *a = v[(i + 1) % 3], *b = v[(i + 2) % 3];
        ex[i] = b->x - a->x;
        ey[i] = b->y - a->y;
        own[i] = ey[i] > 0 || (ey[i] == 0 && ex[i] < 0);
    }
    double inv = 1 / area;
    sv_t *vo[3] = {v0, v1, v2};
    /* baricêntricas de (x, y), na ordem original dos vértices (o flat usa o primeiro); 0 se fora */
#define BARY(x_, y_, lo_) ({ double l_[3]; int in_ = 1; \
        for (int i_ = 0; i_ < 3; i_++) { sv_t *a_ = v[(i_ + 1) % 3]; double e_ = ex[i_] * ((y_) - a_->y) - ey[i_] * ((x_) - a_->x); \
            if (e_ < 0 || (e_ == 0 && !own[i_])) in_ = 0; l_[i_] = e_ * inv; } \
        if (v[1] == v0 || v[1] == v1) { (lo_)[0] = l_[0]; (lo_)[1] = l_[1]; (lo_)[2] = l_[2]; } else { (lo_)[0] = l_[0]; (lo_)[1] = l_[2]; (lo_)[2] = l_[1]; } \
        in_; })
    R->dzx = R->dzy = 0;
    if (R->ns > 1) {
        /* z(x, y) é afim na tela: gradiente pelas baricêntricas em (0,0), (1,0) e (0,1) */
        double a0[3], a1[3], a2[3];
        BARY(0.0, 0.0, a0); BARY(1.0, 0.0, a1); BARY(0.0, 1.0, a2);
        double z0 = a0[0] * v0->z + a0[1] * v1->z + a0[2] * v2->z;
        R->dzx = a1[0] * v0->z + a1[1] * v1->z + a1[2] * v2->z - z0;
        R->dzy = a2[0] * v0->z + a2[1] * v1->z + a2[2] * v2->z - z0;
    }
    R->has_dl = 0;
    if (R->deriv) {
        /* as baricêntricas são afins na tela: a variação por pixel é a mesma em todo o triângulo */
        double a0[3], a1[3], a2[3];
        BARY(0.0, 0.0, a0); BARY(1.0, 0.0, a1); BARY(0.0, 1.0, a2);
        for (int i = 0; i < 3; i++) { R->dlx[i] = a1[i] - a0[i]; R->dly[i] = a2[i] - a0[i]; }
        R->has_dl = 1;
    }
    for (int py = y0; py < y1; py++) {
        double cy = py + 0.5;
        for (int px = x0; px < x1; px++) {
            double cx = px + 0.5, lo[3];
            int cin = BARY(cx, cy, lo);
            u32 cov = R->full;
            if (R->ns > 1) {
                cov = 0;
                for (int k = 0; k < R->ns; k++) { double ls[3]; if (BARY(px + R->spos[k][0], py + R->spos[k][1], ls)) cov |= 1u << k; }
                if (!cov) continue;
            } else if (!cin) continue;
            if (R->ns > 1 && R->pp->per_sample) {
                /* sombreamento por amostra: o shader roda em cada amostra coberta, na posição dela */
                for (int k = 0; k < R->ns; k++) {
                    if (!(cov >> k & 1)) continue;
                    double ls[3];
                    BARY(px + R->spos[k][0], py + R->spos[k][1], ls);
                    fragment(R, px, py, ls, vo, front, 0, 1u << k, k + 1);
                }
                continue;
            }
            R->cen_ok = 0;
            if (!cin && R->pp->centroid) {
                int k = 0;
                while (!(cov >> k & 1)) k++;
                BARY(px + R->spos[k][0], py + R->spos[k][1], R->cen_l);
                R->cen_ok = 1;
            }
            fragment(R, px, py, lo, vo, front, 0, cov, 0);
            R->cen_ok = 0;
        }
    }
#undef BARY
}

/* recorte de um polígono contra um plano: d = a·(x,y,z,w) */
typedef struct { cv_t v[24]; int n; } poly_t;
static double plane_d(const cv_t *c, int p) {
    switch (p) {
    case 0: return c->z;                            /* z >= 0 */
    case 1: return c->w - c->z;                     /* z <= w */
    case 2: return c->w * 4 + c->x;                 /* faixa de proteção: x >= -4w */
    case 3: return c->w * 4 - c->x;
    case 4: return c->w * 4 + c->y;
    case 5: return c->w * 4 - c->y;
    case 6: return c->w - 1e-6;                     /* w > 0 */
    }
    return 1;
}
static void lerp_blob(mrpipe_t *pp, u8 *dst, const u8 *a, const u8 *b, double t) {
    memcpy(dst, a, pp->vout_size);
    for (int i = 0; i < pp->nvout; i++) {
        const msl_field_t *f = &pp->vout[i];
        if (f->scal != MSL_FLOAT && f->scal != MSL_HALF) continue;
        int cnt = f->size / (f->scal == MSL_HALF ? 2 : 4);
        double x[16], y[16];
        if (cnt > 16) cnt = 16;
        get_field(a + f->off, f->scal, cnt, x);
        get_field(b + f->off, f->scal, cnt, y);
        for (int k = 0; k < cnt; k++) x[k] += (y[k] - x[k]) * t;
        put_field(dst + f->off, f->scal, cnt, x);
    }
}
typedef struct { u8 *mem; u64 used, cap; } scratch_t;
static u8 *scr_alloc(scratch_t *s, u64 n) {
    if (s->used + n > s->cap) return 0;
    u8 *p = s->mem + s->used;
    s->used += n;
    return p;
}
static void clip_and_draw(rctx_t *R, cv_t *a, cv_t *b, cv_t *c, scratch_t *scr) {
    int need = 0;
    cv_t *in[3] = {a, b, c};
    for (int i = 0; i < 3 && !need; i++)
        for (int p = 0; p < 7; p++) {
            if (R->st->dclip && p <= 1) continue;
            if (plane_d(in[i], p) < 0) { need = 1; break; }
        }
    if (!need) {
        sv_t s0 = to_screen(R, a), s1 = to_screen(R, b), s2 = to_screen(R, c);
        raster_tri(R, &s0, &s1, &s2);
        return;
    }
    poly_t P, Q;
    P.n = 3;
    P.v[0] = *a; P.v[1] = *b; P.v[2] = *c;
    u64 mark = scr->used;
    for (int p = 0; p < 7; p++) {
        if (R->st->dclip && p <= 1) continue;     /* depthClipMode = clamp */
        Q.n = 0;
        for (int i = 0; i < P.n; i++) {
            cv_t *u = &P.v[i], *w = &P.v[(i + 1) % P.n];
            double du = plane_d(u, p), dw = plane_d(w, p);
            if (du >= 0 && Q.n < 24) Q.v[Q.n++] = *u;
            if ((du >= 0) != (dw >= 0) && Q.n < 24) {
                double t = du / (du - dw);
                cv_t nv;
                nv.x = u->x + (w->x - u->x) * t;
                nv.y = u->y + (w->y - u->y) * t;
                nv.z = u->z + (w->z - u->z) * t;
                nv.w = u->w + (w->w - u->w) * t;
                nv.blob = scr_alloc(scr, R->pp->vout_size + 16);
                if (!nv.blob) { scr->used = mark; return; }
                lerp_blob(R->pp, nv.blob, u->blob, w->blob, t);
                /* a posição dentro do blob também acompanha */
                Q.v[Q.n++] = nv;
            }
        }
        P = Q;
        if (P.n < 3) { scr->used = mark; return; }
    }
    sv_t sv[24];
    for (int i = 0; i < P.n; i++) sv[i] = to_screen(R, &P.v[i]);
    for (int i = 1; i + 1 < P.n; i++) raster_tri(R, &sv[0], &sv[i], &sv[i + 1]);
    scr->used = mark;
}
static int clip_point_in(const cv_t *c) { return c->w > 0 && c->z >= 0 && c->z <= c->w && c->x >= -c->w * 4 && c->x <= c->w * 4 && c->y >= -c->w * 4 && c->y <= c->w * 4; }

static u8 *bind_ptr(const bind_t *b) {
    if (b->bytes) return b->bytes;
    if (!b->obj) return 0;
    return ((mbuf_t *)b->obj)->p + b->off;
}

static void begin_pass(rpass_t *rp) {
    for (int i = 0; i < 8; i++) {
        attach_t *a = &rp->c[i];
        if (!a->tex || a->load != 2) continue;
        msl_tex_t *t = &a->tex->t;
        int w = t->w >> a->level, h = t->h >> a->level;
        if (w < 1) w = 1;
        if (h < 1) h = 1;
        double cc[4] = {a->cc.r, a->cc.g, a->cc.b, a->cc.a};
        int bpp = mx_bpp(t->fmt);
        u8 px[16];
        mx_srgb_init();
        mx_encode(mx_pf(t->fmt), px, cc);
        for (int k = 0; k < mx_nsamp(t); k++)
            for (int y = 0; y < h; y++) {
                u8 *row = mx_texel(t, 0, y, a->plane, a->slice * mx_nsamp(t) + k, a->level);
                for (int x = 0; x < w; x++) memcpy(row + x * bpp, px, bpp);
            }
    }
    if (rp->d.tex && rp->d.load == 2) {
        msl_tex_t *t = &rp->d.tex->t;
        int w = t->w >> rp->d.level, h = t->h >> rp->d.level;
        if (w < 1) w = 1;
        if (h < 1) h = 1;
        double cd[4] = {rp->d.cd, 0, 0, 0};
        for (int k = 0; k < mx_nsamp(t); k++)
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) msl_tex_store(t, x, y, 0, rp->d.slice * mx_nsamp(t) + k, rp->d.level, cd);
    }
    if (rp->s.tex && rp->s.load == 2 && mx_hasstencil(rp->s.tex->fmt)) {
        msl_tex_t *t = &rp->s.tex->t;
        int w = t->w >> rp->s.level, h = t->h >> rp->s.level;
        if (w < 1) w = 1;
        if (h < 1) h = 1;
        for (int k = 0; k < mx_nsamp(t); k++)
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) st_set(t, x, y, rp->s.slice * mx_nsamp(t) + k, rp->s.level, rp->s.cs);
    }
}
static void copy_level(mtex_t *s, int sl, int ss, mtex_t *d, int dl, int ds);
/* storeAction multisampleResolve (2) / storeAndMultisampleResolve (3): média das amostras na cor; na profundidade
 * a amostra 0, a menor ou a maior (depthResolveFilter); no estêncil a amostra 0 ou a escolhida pela profundidade */
static void resolve_att(attach_t *a, int kind, attach_t *dep) {
    if (!a->tex || !a->resolve || (a->store != 2 && a->store != 3) || a->resolve == a->tex) return;
    msl_tex_t *s = &a->tex->t, *d = &a->resolve->t;
    int n = mx_nsamp(s);
    if (n <= 1) { copy_level(a->tex, a->level, a->slice, a->resolve, a->rlevel, a->rslice); return; }
    int w = s->w >> a->level, h = s->h >> a->level, dw = d->w >> a->rlevel, dh = d->h >> a->rlevel;
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (dw < w) w = dw;
    if (dh < h) h = dh;
    mx_srgb_init();
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int pick = 0;
            if (kind == 1 && a->rfilter) {
                double best = 0;
                for (int k = 0; k < n; k++) {
                    double t[4];
                    msl_tex_load(s, x, y, 0, a->slice * n + k, a->level, t);
                    if (!k || (a->rfilter == 1 ? t[0] < best : t[0] > best)) { best = t[0]; pick = k; }
                }
            } else if (kind == 2 && a->rfilter == 1 && dep && dep->tex && mx_nsamp(&dep->tex->t) == n) {
                /* depthResolvedSample: a amostra que o filtro da profundidade escolheu */
                double best = 0;
                for (int k = 0; k < n; k++) {
                    double t[4];
                    msl_tex_load(&dep->tex->t, x, y, 0, dep->slice * n + k, dep->level, t);
                    if (!k || (dep->rfilter == 1 ? t[0] < best : dep->rfilter == 2 ? t[0] > best : 0)) { best = t[0]; pick = k; }
                }
            }
            if (kind == 2) { st_set(d, x, y, a->rslice, a->rlevel, st_get(s, x, y, a->slice * n + pick, a->level)); continue; }
            double v[4];
            if (kind == 1) msl_tex_load(s, x, y, 0, a->slice * n + pick, a->level, v);
            else mx_resolve_texel(s, x, y, a->slice, v);   /* nível 0: texturas multisample só têm um */
            msl_tex_store(d, x, y, a->rplane, a->rslice, a->rlevel, v);
        }
}
static void end_pass(rpass_t *rp) {
    for (int i = 0; i < 8; i++) resolve_att(&rp->c[i], 0, 0);
    if (rp->d.tex && mx_isdepth(rp->d.tex->fmt)) resolve_att(&rp->d, 1, 0);
    if (rp->s.tex && mx_hasstencil(rp->s.tex->fmt)) resolve_att(&rp->s, 2, &rp->d);
}

static rpass_t *g_rp;           /* passada de render corrente (entre C_RBEGIN e C_REND) */

static void draw(cmd_t *c) {
    rpass_t *rp = g_rp;
    rstate_t *st = c->d.st;
    mrpipe_t *pp = st->pipe;
    if (!rp || !pp || !pp->vfn) return;
    rctx_t R;
    memset(&R, 0, sizeof R);
    R.rp = rp;
    R.st = st;
    R.pp = pp;
    int W = rp->rtw ? (int)rp->rtw : 0x7fffffff, H = rp->rth ? (int)rp->rth : 0x7fffffff;
    for (int i = 0; i < 8; i++) {
        attach_t *a = &rp->c[i];
        if (!a->tex) continue;
        R.ct[i] = &a->tex->t;
        R.cl[i] = a->level;
        R.cs[i] = a->slice;
        R.cz[i] = a->plane;
        int w = a->tex->t.w >> a->level, h = a->tex->t.h >> a->level;
        if (w < 1) w = 1;
        if (h < 1) h = 1;
        if (w < W) W = w;
        if (h < H) H = h;
    }
    if (rp->d.tex) {
        R.dt = &rp->d.tex->t; R.dl = rp->d.level; R.ds = rp->d.slice;
        int w = R.dt->w >> R.dl, h = R.dt->h >> R.dl;
        if (w < W) W = w > 0 ? w : 1;
        if (h < H) H = h > 0 ? h : 1;
        if (!mx_isdepth(rp->d.tex->fmt)) R.dt = 0;
    }
    if (rp->s.tex && mx_hasstencil(rp->s.tex->fmt)) { R.stt = &rp->s.tex->t; R.sl = rp->s.level; R.ss = rp->s.slice; }
    if (W == 0x7fffffff) W = 1;
    if (H == 0x7fffffff) H = 1;
    R.W = W;
    R.H = H;
    /* multiamostra: todos os anexos com o mesmo número de amostras (rasterSampleCount) */
    R.ns = 1;
    for (int i = 0; i < 8; i++) if (R.ct[i]) R.ns = mx_nsamp(R.ct[i]);
    if (R.dt) R.ns = mx_nsamp(R.dt);
    if (R.stt) R.ns = mx_nsamp(R.stt);
    if (R.ns > 8) R.ns = 8;
    R.full = (1u << R.ns) - 1;
    for (int k = 0; k < R.ns; k++) mx_sample_pos(R.ns, k, R.spos[k]);
    if (st->vp_set) { R.vx = st->vp.x; R.vy = st->vp.y; R.vw = st->vp.w; R.vh = st->vp.h; R.zn = st->vp.zn; R.zf = st->vp.zf; }
    else { R.vw = W; R.vh = H; R.zn = 0; R.zf = 1; }
    R.x0 = 0; R.y0 = 0; R.x1 = W; R.y1 = H;
    if (st->sc_set) {
        if ((int)st->sc.x > R.x0) R.x0 = (int)st->sc.x;
        if ((int)st->sc.y > R.y0) R.y0 = (int)st->sc.y;
        if ((int)(st->sc.x + st->sc.w) < R.x1) R.x1 = (int)(st->sc.x + st->sc.w);
        if ((int)(st->sc.y + st->sc.h) < R.y1) R.y1 = (int)(st->sc.y + st->sc.h);
    }
    if (R.x0 >= R.x1 || R.y0 >= R.y1 || !pp->raster) return;
    R.early = pp->fdepth < 0 && !pp->discards && !(R.ns > 1 && (pp->a2c || pp->fmask >= 0));
    /* contexto do fragmento */
    for (int i = 0; i < 31; i++) R.fc.buf[i] = bind_ptr(&st->fb[i]);
    for (int i = 0; i < 32; i++) R.fc.tex[i] = st->ft[i] ? &st->ft[i]->t : 0;
    for (int i = 0; i < 16; i++) R.fc.samp[i] = st->fs[i] ? &st->fs[i]->s : 0;
    R.fin = calloc(1, pp->fin_size + 64);
    R.fout = calloc(1, pp->fout_size + 64);
    /* derivadas: dfdx/dfdy/fwidth sempre; amostragem com lod implícita só muda o resultado com mipmaps */
    {
        int dv = msl_fn_deriv(pp->ffn);
        R.deriv = (dv & 1) != 0;
        for (int i = 0; i < 32 && !R.deriv && (dv & 2); i++) if (st->ft[i] && st->ft[i]->t.levels > 1) R.deriv = 1;
    }
    /* contexto do vértice */
    msl_ctx_t vc;
    memset(&vc, 0, sizeof vc);
    for (int i = 0; i < 31; i++) vc.buf[i] = bind_ptr(&st->vb[i]);
    for (int i = 0; i < 32; i++) vc.tex[i] = st->vt[i] ? &st->vt[i]->t : 0;
    for (int i = 0; i < 16; i++) vc.samp[i] = st->vs[i] ? &st->vs[i]->s : 0;
    u8 *vin = calloc(1, pp->vin_size + 64);
    vc.stage_in = pp->vin_size ? vin : 0;

    u64 count = c->d.indexed ? c->d.icnt : c->d.vcount, icount = c->d.icount ? c->d.icount : 1;
    u8 *ip = 0;
    int isz = c->d.itype ? 4 : 2;
    if (c->d.indexed) { if (!c->d.ib) goto out; ip = c->d.ib->p + c->d.ioff; }
    if (!count) goto out;
    {
        int osz = pp->vout_size + 16;
        u8 *blobs = malloc((u64)osz * count);
        cv_t *cvs = malloc(sizeof(cv_t) * count);
        u32 *ids = malloc(sizeof(u32) * count);
        scratch_t scr = {malloc(osz * 512), 0, (u64)osz * 512};
        if (!blobs || !cvs || !ids || !scr.mem) { free(blobs); free(cvs); free(ids); free(scr.mem); goto out; }
        const msl_field_t *pos = pp->pos_field >= 0 ? &pp->vout[pp->pos_field] : 0;
        for (u64 inst = 0; inst < icount; inst++) {
            u32 iid = (u32)(inst + c->d.binst);
            /* sombreamento dos vértices (com cache por índice dentro da instância) */
            for (u64 i = 0; i < count; i++) {
                u32 id;
                if (ip) {
                    id = isz == 4 ? ((u32 *)ip)[i] : ((u16 *)ip)[i];
                    ids[i] = id;
                    u32 restart = isz == 4 ? 0xffffffffu : 0xffffu;
                    if (id == restart) { cvs[i].blob = 0; continue; }
                    id = (u32)((i64)id + c->d.bvert);
                    /* reaproveita um vértice já sombreado com o mesmo índice próximo */
                    int hit = -1;
                    for (u64 j = i > 16 ? i - 16 : 0; j < i; j++) if (ids[j] == ids[i] && cvs[j].blob) { hit = (int)j; break; }
                    if (hit >= 0) { cvs[i] = cvs[hit]; continue; }
                } else id = (u32)(c->d.vstart + i);
                vc.vid = id;
                vc.iid = iid;
                vc.base_vertex = (u32)c->d.bvert;
                vc.base_instance = (u32)c->d.binst;
                if (pp->vin_size) {
                    memset(vin, 0, pp->vin_size);
                    for (int f = 0; f < pp->nvin; f++) {
                        const msl_field_t *fl = &pp->vin[f];
                        if (fl->attr != A_ATTRIBUTE || fl->idx < 0 || fl->idx > 30 || !fl->n) continue;
                        vattr_t *a = &pp->attr[fl->idx];
                        if (!a->fmt || a->buf < 0 || a->buf > 30) continue;
                        vlayout_t *lay = &pp->lay[a->buf];
                        u64 e = lay->step == 0 ? 0 : lay->step == 2 ? (lay->rate ? iid / lay->rate : 0) : id;
                        u8 *bp = vc.buf[a->buf];
                        if (!bp) continue;
                        double v[4];
                        vfetch(a->fmt, bp + e * lay->stride + a->off, v);
                        put_field(vin + fl->off, fl->scal, fl->n > 4 ? 4 : fl->n, v);
                    }
                }
                u8 *bl = blobs + (u64)osz * i;
                memset(bl, 0, osz);
                vc.discarded = 0;
                msl_run(pp->vfn, &vc, bl);
                cv_t *cv = &cvs[i];
                cv->blob = bl;
                if (pos) {
                    double p4[4] = {0, 0, 0, 1};
                    get_field(bl + pos->off, pos->scal, 4, p4);
                    cv->x = p4[0]; cv->y = p4[1]; cv->z = p4[2]; cv->w = p4[3];
                } else { cv->x = cv->y = cv->z = 0; cv->w = 1; }
            }
            /* montagem das primitivas */
            int prim = c->d.prim;
            R.prim_id = 0;
            if (prim == 3) {
                for (u64 i = 0; i + 2 < count; i += 3) {
                    if (!cvs[i].blob || !cvs[i + 1].blob || !cvs[i + 2].blob) continue;
                    clip_and_draw(&R, &cvs[i], &cvs[i + 1], &cvs[i + 2], &scr);
                    R.prim_id++;
                }
            } else if (prim == 4) {
                u64 s = 0;
                for (u64 i = 0; i < count; i++) {
                    if (!cvs[i].blob) { s = i + 1; continue; }
                    if (i - s < 2) continue;
                    int odd = (int)((i - s) & 1);
                    cv_t *a = &cvs[i - 2], *b = &cvs[i - 1], *cc = &cvs[i];
                    if (odd) clip_and_draw(&R, b, a, cc, &scr);
                    else clip_and_draw(&R, a, b, cc, &scr);
                    R.prim_id++;
                }
            } else if (prim == 1 || prim == 2) {
                u64 step = prim == 1 ? 2 : 1;
                for (u64 i = 0; i + 1 < count; i += step) {
                    if (!cvs[i].blob || !cvs[i + 1].blob) continue;
                    if (!clip_point_in(&cvs[i]) || !clip_point_in(&cvs[i + 1])) {
                        if (cvs[i].w <= 0 || cvs[i + 1].w <= 0) continue;
                    }
                    sv_t a = to_screen(&R, &cvs[i]), b = to_screen(&R, &cvs[i + 1]);
                    raster_line(&R, &a, &b);
                    R.prim_id++;
                }
            } else if (prim == 0) {
                const msl_field_t *ps = pp->psize_field >= 0 ? &pp->vout[pp->psize_field] : 0;
                for (u64 i = 0; i < count; i++) {
                    if (!cvs[i].blob || !clip_point_in(&cvs[i])) continue;
                    sv_t a = to_screen(&R, &cvs[i]);
                    double size = 1;
                    if (ps) get_field(cvs[i].blob + ps->off, ps->scal, 1, &size);
                    if (size < 1) size = 1;
                    int px0 = (int)floor(a.x - size / 2 + 0.5), py0 = (int)floor(a.y - size / 2 + 0.5);
                    int n = (int)(size + 0.5);
                    sv_t *vv[3] = {&a, &a, &a};
                    double l[3] = {1, 0, 0};
                    for (int y = py0; y < py0 + n; y++)
                        for (int x = px0; x < px0 + n; x++) {
                            if (x < R.x0 || y < R.y0 || x >= R.x1 || y >= R.y1) continue;
                            float pc[2] = {(float)((x + 0.5 - (a.x - size / 2)) / size), (float)((y + 0.5 - (a.y - size / 2)) / size)};
                            fragment(&R, x, y, l, vv, 1, pc, R.full, 0);   /* pontos: todas as amostras do pixel */
                        }
                    R.prim_id++;
                }
            }
        }
        free(blobs);
        free(cvs);
        free(ids);
        free(scr.mem);
    }
out:
    free(vin);
    free(R.fin);
    free(R.fout);
}

/* ================================================================ compute */
static void dispatch(cmd_t *c) {
    cstate_t *st = c->c.st;
    mcpipe_t *cp = st->pipe;
    if (!cp || !cp->fn) return;
    u32 g[3] = {c->c.g[0], c->c.g[1], c->c.g[2]}, t[3] = {c->c.t[0], c->c.t[1], c->c.t[2]};
    if (c->c.indirect) { u32 *a = (u32 *)(c->c.indirect->p + c->c.indoff); g[0] = a[0]; g[1] = a[1]; g[2] = a[2]; }
    for (int i = 0; i < 3; i++) if (!t[i]) t[i] = 1;
    u32 grid[3];
    for (int i = 0; i < 3; i++) grid[i] = c->c.exact ? c->c.grid[i] : g[i] * t[i];
    msl_ctx_t ctx;
    memset(&ctx, 0, sizeof ctx);
    for (int i = 0; i < 31; i++) ctx.buf[i] = bind_ptr(&st->b[i]);
    for (int i = 0; i < 32; i++) ctx.tex[i] = st->t[i] ? &st->t[i]->t : 0;
    for (int i = 0; i < 16; i++) ctx.samp[i] = st->s[i] ? &st->s[i]->s : 0;
    for (int i = 0; i < 31; i++) if (st->tglen[i]) ctx.tgbuf[i] = calloc(1, st->tglen[i] + 16);
    for (int i = 0; i < 3; i++) { ctx.tpg[i] = grid[i]; ctx.tgpg[i] = g[i]; }
    u32 tg[3];
    for (tg[2] = 0; tg[2] < g[2]; tg[2]++)
        for (tg[1] = 0; tg[1] < g[1]; tg[1]++)
            for (tg[0] = 0; tg[0] < g[0]; tg[0]++) {
                for (int i = 0; i < 31; i++) if (ctx.tgbuf[i]) memset(ctx.tgbuf[i], 0, st->tglen[i]);
                msl_run_group(cp->fn, &ctx, tg, t, grid, c->c.exact);
            }
    for (int i = 0; i < 31; i++) free(ctx.tgbuf[i]);
}

/* ================================================================ blit */
static void copy_level(mtex_t *s, int sl, int ss, mtex_t *d, int dl, int ds) {
    int w = s->t.w >> sl, h = s->t.h >> sl;
    int dw = d->t.w >> dl, dh = d->t.h >> dl;
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (dw < w) w = dw;
    if (dh < h) h = dh;
    int sb = mx_bpp(s->fmt), db = mx_bpp(d->fmt);
    for (int y = 0; y < h; y++) {
        if (sb == db) memcpy(mx_texel(&d->t, 0, y, 0, ds, dl), mx_texel(&s->t, 0, y, 0, ss, sl), (u64)w * sb);
        else for (int x = 0; x < w; x++) { double v[4]; msl_tex_load(&s->t, x, y, 0, ss, sl, v); msl_tex_store(&d->t, x, y, 0, ds, dl, v); }
    }
}
static void blit_tt(cmd_t *c) {
    mtex_t *s = c->tt.s, *d = c->tt.d;
    if (c->tt.whole) {
        int nl = s->levels < d->levels ? s->levels : d->levels, ns = s->t.slices < d->t.slices ? s->t.slices : d->t.slices;
        for (int l = 0; l < nl; l++) for (int sl = 0; sl < ns; sl++) copy_level(s, l, sl, d, l, sl);
        return;
    }
    int ns = mx_nsamp(&s->t) < mx_nsamp(&d->t) ? mx_nsamp(&s->t) : mx_nsamp(&d->t);   /* cópia amostra a amostra */
    if (c->tt.nlevels) {
        for (u64 l = 0; l < c->tt.nlevels; l++)
            for (u64 sl = 0; sl < c->tt.nslices; sl++)
                for (int k = 0; k < ns; k++)
                    copy_level(s, (int)(c->tt.sl + l), (int)(c->tt.ss + sl) * ns + k, d, (int)(c->tt.dl + l), (int)(c->tt.ds + sl) * ns + k);
        return;
    }
    int sb = mx_bpp(s->fmt), db = mx_bpp(d->fmt);
    for (int k = 0; k < ns; k++)
    for (u64 z = 0; z < c->tt.sz.d; z++)
        for (u64 y = 0; y < c->tt.sz.h; y++) {
            int sy = (int)(c->tt.so.y + y), dy = (int)(c->tt.dorg.y + y), sz = (int)(c->tt.so.z + z), dz = (int)(c->tt.dorg.z + z);
            if (sy >= (s->t.h >> c->tt.sl) && s->t.h > 1) break;
            if (sb == db) {
                memcpy(mx_texel(&d->t, (int)c->tt.dorg.x, dy, dz, (int)c->tt.ds * ns + k, (int)c->tt.dl),
                       mx_texel(&s->t, (int)c->tt.so.x, sy, sz, (int)c->tt.ss * ns + k, (int)c->tt.sl), c->tt.sz.w * sb);
            } else
                for (u64 x = 0; x < c->tt.sz.w; x++) {
                    double v[4];
                    msl_tex_load(&s->t, (int)(c->tt.so.x + x), sy, sz, (int)c->tt.ss * ns + k, (int)c->tt.sl, v);
                    msl_tex_store(&d->t, (int)(c->tt.dorg.x + x), dy, dz, (int)c->tt.ds * ns + k, (int)c->tt.dl, v);
                }
        }
}
static void blit_bt(cmd_t *c, int to_tex) {
    mtex_t *t = c->bt.t;
    mbuf_t *b = c->bt.b;
    if (!t || !b) return;
    int bpp = mx_bpp(t->fmt);
    u64 row = c->bt.sz.w * bpp;
    u64 bpi = c->bt.bpi ? c->bt.bpi : c->bt.bpr * c->bt.sz.h;
    for (u64 z = 0; z < (c->bt.sz.d ? c->bt.sz.d : 1); z++)
        for (u64 y = 0; y < c->bt.sz.h; y++) {
            u8 *bp = b->p + c->bt.off + z * bpi + y * c->bt.bpr;
            int tz = t->type == MSL_TEX_3D ? (int)(c->bt.org.z + z) : 0;
            int sl = t->type == MSL_TEX_3D ? (int)c->bt.slice : (int)(c->bt.slice + z);
            u8 *tp = mx_texel(&t->t, (int)c->bt.org.x, (int)(c->bt.org.y + y), tz, sl, (int)c->bt.level);
            if (bp + row > b->p + b->len) return;
            if (to_tex) memcpy(tp, bp, row); else memcpy(bp, tp, row);
        }
}
void mx_gen_mips(mtex_t *m) {
    for (int l = 1; l < m->levels; l++)
        for (int s = 0; s < m->t.slices; s++) {
            int w = m->t.w >> l, h = m->t.h >> l, pw = m->t.w >> (l - 1), ph = m->t.h >> (l - 1);
            if (w < 1) w = 1;
            if (h < 1) h = 1;
            if (pw < 1) pw = 1;
            if (ph < 1) ph = 1;
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    double acc[4] = {0, 0, 0, 0}, v[4];
                    int n = 0;
                    for (int dy = 0; dy < 2; dy++)
                        for (int dx = 0; dx < 2; dx++) {
                            int sx = x * 2 + dx, sy = y * 2 + dy;
                            if (sx >= pw || sy >= ph) continue;
                            msl_tex_load(&m->t, sx, sy, 0, s, l - 1, v);
                            for (int i = 0; i < 4; i++) acc[i] += v[i];
                            n++;
                        }
                    if (n) for (int i = 0; i < 4; i++) acc[i] /= n;
                    msl_tex_store(&m->t, x, y, 0, s, l, acc);
                }
        }
}

/* MPSImageBilinearScale/LanczosScale: destino[x,y] = fonte[(x - tx)/sx, (y - ty)/sy]; na redução cada
 * pixel do destino é a média de uma grade de amostras bilineares (filtro de caixa sobre a área coberta) */
static void scale_tex(cmd_t *c) {
    mtex_t *s = c->sc.s, *d = c->sc.d;
    if (!s || !d || !s->t.data || !d->t.data) return;
    double sx = c->sc.has_t ? c->sc.t[0] : (double)d->w / (double)s->w, sy = c->sc.has_t ? c->sc.t[1] : (double)d->h / (double)s->h;
    double tx = c->sc.has_t ? c->sc.t[2] : 0, ty = c->sc.has_t ? c->sc.t[3] : 0;
    if (sx == 0 || sy == 0) return;
    int kx = sx < 1 ? (int)ceil(1 / sx) : 1, ky = sy < 1 ? (int)ceil(1 / sy) : 1;
    if (kx > 8) kx = 8;
    if (ky > 8) ky = 8;
    if (c->sc.lanczos) { if (kx < 2 && sx < 1) kx = 2; if (ky < 2 && sy < 1) ky = 2; }
    msl_samp_t sm;
    memset(&sm, 0, sizeof sm);
    sm.minf = sm.magf = 1;
    sm.lodmax = 0;
    for (int y = 0; y < (int)d->h; y++)
        for (int x = 0; x < (int)d->w; x++) {
            double acc[4] = {0, 0, 0, 0}, v[4];
            for (int j = 0; j < ky; j++)
                for (int i = 0; i < kx; i++) {
                    double dx = x + (i + 0.5) / kx, dy = y + (j + 0.5) / ky;
                    double cc[2] = {(dx - tx) / sx, (dy - ty) / sy};
                    msl_tex_sample(&s->t, &sm, cc, 2, 0, 0, v);
                    for (int k = 0; k < 4; k++) acc[k] += v[k];
                }
            for (int k = 0; k < 4; k++) acc[k] /= kx * ky;
            msl_tex_store(&d->t, x, y, 0, 0, 0, acc);
        }
}

/* Filtros de imagem do MetalPerformanceShaders. O pixel (x, y) do destino lê a janela de kw×kh da fonte centrada
 * em (x + offset.x, y + offset.y), com o canto em -kw/2 (kernel ímpar: centro exato). Fora da fonte vale o edgeMode
 * do kernel: 0 (MPSImageEdgeModeZero) lê zero em todos os canais, 1 (Clamp) repete a borda; AreaMax/AreaMin usam
 * sempre Clamp, como no macOS. Só o clipRect (interseção com o destino) é escrito. A fonte inteira da janela é
 * lida antes da primeira escrita, então fonte = destino (encode in place) dá o mesmo resultado. Box, AreaMax,
 * AreaMin e Gaussian são separáveis (linhas, depois colunas); Convolution aplica os pesos em ordem de linha
 * (weights[0] no canto de cima à esquerda, sem espelhar) e soma o bias. */
void mx_filter(const struct mtl_filt *f) {
    mtex_t *S = f->s, *D = f->d;
    if (!S || !D || !S->t.data || !D->t.data) return;
    i64 x0 = 0, y0 = 0, x1 = (i64)D->w, y1 = (i64)D->h;
    if (f->has_clip) {
        if ((i64)f->cx > x0) x0 = (i64)f->cx;
        if ((i64)f->cy > y0) y0 = (i64)f->cy;
        if (f->cw < (u64)1 << 40 && (i64)(f->cx + f->cw) < x1) x1 = (i64)(f->cx + f->cw);
        if (f->ch < (u64)1 << 40 && (i64)(f->cy + f->ch) < y1) y1 = (i64)(f->cy + f->ch);
    }
    if (x1 <= x0 || y1 <= y0) return;
    int op = f->op, kw = f->kw, kh = f->kh;
    float gw[257];
    if (op == MX_FILT_GAUSS) {
        int r = 0;
        if (f->sigma > 0) { r = (int)ceil(3.0 * f->sigma); if (r < 1) r = 1; if (r > 128) r = 128; }
        kw = kh = 2 * r + 1;
        double sum = 0;
        for (int i = 0; i < kw; i++) { double d = i - r; gw[i] = (float)(r ? exp(-d * d / (2.0 * f->sigma * f->sigma)) : 1.0); sum += gw[i]; }
        for (int i = 0; i < kw; i++) gw[i] = (float)(gw[i] / sum);
    }
    if (kw < 1 || kh < 1 || kw > 1024 || kh > 1024) return;
    if (op == MX_FILT_CONV && !f->w) return;
    int clamp = op == MX_FILT_MAX || op == MX_FILT_MIN || f->edge == 1;
    i64 lx = kw / 2, ly = kh / 2;
    i64 nw = x1 - x0, nh = y1 - y0, nc = nw + kw - 1, nr = nh + kh - 1;
    i64 sx0 = x0 + f->ox - lx, sy0 = y0 + f->oy - ly;   /* canto da janela de leitura na fonte */
    float *P = malloc((u64)(nc * nr * 4) * sizeof(float));
    if (!P) return;
    i64 sw = (i64)S->w, sh = (i64)S->h;
    for (i64 r = 0; r < nr; r++) {
        i64 sy = sy0 + r;
        int out_y = sy < 0 || sy >= sh;
        if (clamp) sy = sy < 0 ? 0 : sy >= sh ? sh - 1 : sy;
        for (i64 c = 0; c < nc; c++) {
            float *q = P + (r * nc + c) * 4;
            i64 sx = sx0 + c;
            int out_x = sx < 0 || sx >= sw;
            if (!clamp && (out_x || out_y)) { q[0] = q[1] = q[2] = q[3] = 0; continue; }
            if (clamp) sx = sx < 0 ? 0 : sx >= sw ? sw - 1 : sx;
            double v[4];
            msl_tex_load(&S->t, (int)sx, (int)sy, 0, 0, 0, v);
            for (int k = 0; k < 4; k++) q[k] = (float)v[k];
        }
    }
    if (op == MX_FILT_CONV) {
        for (i64 y = 0; y < nh; y++)
            for (i64 x = 0; x < nw; x++) {
                double acc[4] = {f->bias, f->bias, f->bias, f->bias};
                for (int j = 0; j < kh; j++)
                    for (int i = 0; i < kw; i++) {
                        const float *q = P + ((y + j) * nc + x + i) * 4;
                        double wt = f->w[j * kw + i];
                        for (int k = 0; k < 4; k++) acc[k] += wt * q[k];
                    }
                msl_tex_store(&D->t, (int)(x0 + x), (int)(y0 + y), 0, 0, 0, acc);
            }
        free(P);
        return;
    }
    /* separável: H[r][x] = redução da linha r na janela horizontal; depois a redução vertical de H */
    float *H = malloc((u64)(nw * nr * 4) * sizeof(float));
    if (!H) { free(P); return; }
    for (i64 r = 0; r < nr; r++)
        for (i64 x = 0; x < nw; x++) {
            float *h = H + (r * nw + x) * 4;
            const float *q = P + (r * nc + x) * 4;
            for (int k = 0; k < 4; k++) {
                float a = op == MX_FILT_BOX || op == MX_FILT_GAUSS ? 0 : q[k];
                for (int i = 0; i < kw; i++) {
                    float v = q[i * 4 + k];
                    if (op == MX_FILT_BOX) a += v;
                    else if (op == MX_FILT_GAUSS) a += gw[i] * v;
                    else if (op == MX_FILT_MAX) { if (v > a) a = v; }
                    else if (v < a) a = v;
                }
                h[k] = op == MX_FILT_BOX ? a / (float)kw : a;
            }
        }
    for (i64 y = 0; y < nh; y++)
        for (i64 x = 0; x < nw; x++) {
            double o[4];
            for (int k = 0; k < 4; k++) {
                const float *h = H + (y * nw + x) * 4 + k;
                double a = op == MX_FILT_BOX || op == MX_FILT_GAUSS ? 0 : h[0];
                for (int j = 0; j < kh; j++) {
                    double v = h[(i64)j * nw * 4];
                    if (op == MX_FILT_BOX) a += v;
                    else if (op == MX_FILT_GAUSS) a += gw[j] * v;
                    else if (op == MX_FILT_MAX) { if (v > a) a = v; }
                    else if (v < a) a = v;
                }
                o[k] = op == MX_FILT_BOX ? a / kh : a;
            }
            msl_tex_store(&D->t, (int)(x0 + x), (int)(y0 + y), 0, 0, 0, o);
        }
    free(H);
    free(P);
}

void mx_exec_cmd(cmd_t *c) {
    switch (c->k) {
    case C_RBEGIN: g_rp = c->rp; begin_pass(c->rp); break;
    case C_DRAW: {
        if (c->d.indirect) {
            u32 *a = (u32 *)(c->d.indirect->p + c->d.indoff);
            cmd_t d = *c;
            if (c->d.indexed) {
                d.d.icnt = a[0]; d.d.icount = a[1]; d.d.ioff = c->d.ioff + (u64)a[2] * (c->d.itype ? 4 : 2);
                d.d.bvert = (i32)a[3]; d.d.binst = a[4];
            } else { d.d.vcount = a[0]; d.d.icount = a[1]; d.d.vstart = a[2]; d.d.binst = a[3]; }
            d.d.indirect = 0;
            draw(&d);
        } else draw(c);
        break;
    }
    case C_REND: if (g_rp) end_pass(g_rp); g_rp = 0; break;
    case C_DISPATCH: dispatch(c); break;
    case C_COPY_BB:
        if (c->bb.sb && c->bb.db && c->bb.so + c->bb.n <= c->bb.sb->len && c->bb.dof + c->bb.n <= c->bb.db->len)
            memmove(c->bb.db->p + c->bb.dof, c->bb.sb->p + c->bb.so, c->bb.n);
        break;
    case C_COPY_BT: blit_bt(c, 1); break;
    case C_COPY_TB: blit_bt(c, 0); break;
    case C_COPY_TT: blit_tt(c); break;
    case C_FILL: if (c->fill.b && c->fill.off + c->fill.n <= c->fill.b->len) memset(c->fill.b->p + c->fill.off, c->fill.v, c->fill.n); break;
    case C_MIPS: if (c->mips.t) mx_gen_mips(c->mips.t); break;
    case C_SIGNAL: mx_signal_event(c->sig.ev, c->sig.v); break;
    case C_SCALE: scale_tex(c); break;
    case C_FILT: mx_filter(&c->fl); break;
    }
}
