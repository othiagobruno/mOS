/* mOS libSystem — MetalPerformanceShaders (onda 14): filtros de imagem sobre MTLTexture, na CPU.
 *
 * Os filtros são subclasses de MPSUnaryImageKernel (metal.c): offset, clipRect e edgeMode ficam na estrutura do
 * MPSKernel de lá e são lidos pelos getters. O pixel (x, y) do destino, dentro do clipRect, lê a fonte em
 * (x + offset.x, y + offset.y), com o edgeMode fora da textura. Tudo roda na ordem do command buffer.
 *
 * Limiares, dilatação e erosão, mediana, Laplaciano, Sobel, Canny, transformada de distância euclidiana, imagem
 * integral (e dos quadrados), tenda, transposição, conversão de alfa, pirâmides gaussiana e laplaciana (por nível de
 * mipmap), histograma (normal e normalizado), equalização e especificação de histograma, estatísticas (média, média e
 * variância, mínimo e máximo), reduções por linha e coluna, aritmética entre duas imagens, cópia de imagem para
 * MPSMatrix, filtro guiado e busca de pontos-chave.
 */
#include "mps_onda14.h"

static const float GRAY_DEF[3] = {0.2126f, 0.7152f, 0.0722f};

/* ================================================================ contexto de um encode unário */
typedef struct {
    id k;
    tens_t in, out;
    mps_off_t off;
    mtl_region_t clip;   /* já limitado ao destino */
    u64 edge;
    int nci, nco;
    const float *gray;
} uc_t;
static inline float px(const uc_t *c, i64 x, i64 y, int ch) { return tens_px(&c->in, 0, (int)(y + c->off.y), (int)(x + c->off.x), ch, c->edge); }
static inline float gpx(const uc_t *c, i64 x, i64 y) {
    if (c->nci <= 1) return px(c, x, y, 0);
    return c->gray[0] * px(c, x, y, 0) + c->gray[1] * px(c, x, y, 1) + c->gray[2] * px(c, x, y, 2);
}
static inline void put(uc_t *c, i64 x, i64 y, int ch, float v) { if (x >= 0 && y >= 0 && x < c->out.w && y < c->out.h && ch < 4) c->out.p[TI(&c->out, 0, y, x, ch)] = v; }
/* escreve um valor cinza: nos três canais de cor, alfa 1 */
static inline void putg(uc_t *c, i64 x, i64 y, float v) { put(c, x, y, 0, v); put(c, x, y, 1, v); put(c, x, y, 2, v); put(c, x, y, 3, 1); }
#define FOR_CLIP(c) for (i64 y = (i64)(c)->clip.y; y < (i64)((c)->clip.y + (c)->clip.h); y++) for (i64 x = (i64)(c)->clip.x; x < (i64)((c)->clip.x + (c)->clip.w); x++)
typedef void (*ufn_t)(uc_t *c);
typedef struct { const char *cls; ufn_t fn; } ureg_t;
static ureg_t UREG[48];
static int nureg;
static ufn_t ufn_of(id k) {
    ufn_t best = 0;
    int depth = 1 << 30;
    for (int i = 0; i < nureg; i++) {
        cx_class_t *c = mps_cls(UREG[i].cls);
        int d = 0;
        for (cx_class_t *q = k->isa; q; q = q->super, d++) if (q == c) { if (d < depth) { depth = d; best = UREG[i].fn; } break; }
    }
    return best;
}
static void ureg(const char *cls, ufn_t fn) { if (nureg < 48) { UREG[nureg].cls = cls; UREG[nureg].fn = fn; nureg++; } }
static void clip_fix(mtl_region_t *r, int w, int h) {
    if (r->w == NOCLIP || r->w > (u64)w) { if (r->w == NOCLIP) r->x = 0; r->w = (u64)w - (r->x < (u64)w ? r->x : (u64)w); }
    if (r->h == NOCLIP || r->h > (u64)h) { if (r->h == NOCLIP) r->y = 0; r->h = (u64)h - (r->y < (u64)h ? r->y : (u64)h); }
    if (r->x + r->w > (u64)w) r->w = (u64)w - r->x;
    if (r->y + r->h > (u64)h) r->h = (u64)h - r->y;
}
typedef struct { id k, src, dst; } uj_t;
static void uj_run(void *a) {
    uj_t *J = a;
    uc_t c;
    memset(&c, 0, sizeof c);
    c.k = J->k;
    ufn_t fn = ufn_of(J->k);
    if (fn && tex_load(J->src, &c.in) && tex_load(J->dst, &c.out)) {
        c.off = MSG0(mps_off_t, J->k, "offset");
        c.clip = MSG0(mtl_region_t, J->k, "clipRect");
        c.edge = MSG0(u64, J->k, "edgeMode");
        clip_fix(&c.clip, c.out.w, c.out.h);
        c.nci = tex_nc(J->src); c.nco = tex_nc(J->dst);
        const float *g = (const float *)BU(J->k, "_gray");
        c.gray = g ? g : GRAY_DEF;
        fn(&c);
        tex_store(J->dst, &c.out, &c.clip);
    }
    tens_free(&c.in); tens_free(&c.out);
    objc_release(J->k); objc_release(J->src); objc_release(J->dst); free(J);
}
static void u_sched(id k, id cb, id src, id dst) {
    uj_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->src = objc_retain(src); J->dst = objc_retain(dst);
    mps_sched(cb, uj_run, J);
}
static void u_enc(id k, SEL c, id cb, id src, id dst) { (void)c; if (cb && src && dst) u_sched(k, cb, src, dst); }
static BOOL u_inplace(id k, SEL c, id cb, id *tex, void *alloc) {
    (void)c; (void)alloc;
    if (!cb || !tex || !*tex) return NO;
    u_sched(k, cb, *tex, *tex);   /* a fonte inteira é lida antes da escrita */
    return YES;
}
static void u_enc_img(id k, SEL c, id cb, id src, id dst) {
    (void)c;
    if (!cb || !src || !dst) return;
    id s = MSG0(id, src, "texture"), d = MSG0(id, dst, "texture");
    if (s && d) u_sched(k, cb, s, d);
}

/* ================================================================ limiares */
#define THR(nome, expr) \
    static void nome(uc_t *c) { \
        float t = BF(c->k, "thresholdValue"), m = BF(c->k, "maximumValue"); (void)m; \
        FOR_CLIP(c) { float s = gpx(c, x, y); float r = (expr); for (int q = 0; q < 3; q++) put(c, x, y, q, r); put(c, x, y, 3, c->nci == 4 ? px(c, x, y, 3) : 1); } \
    }
THR(f_thr_bin, s > t ? m : 0)
THR(f_thr_bininv, s > t ? 0 : m)
THR(f_thr_zero, s > t ? s : 0)
THR(f_thr_zeroinv, s > t ? 0 : s)
THR(f_thr_trunc, s > t ? t : s)
/* a matriz de cinza vem como ponteiro: o kernel guarda a cópia */
static id hk_gray(id s, SEL sel) {
    (void)sel;
    const float *t = (const float *)BU(s, "transform");
    float g[3];
    memcpy(g, t ? t : GRAY_DEF, sizeof g);
    fl_set(s, "_grayd", g, 3);
    const float *p = fl_get(s, "_grayd", 0);
    SU(s, "_gray", (u64)p);
    SU(s, "transform", (u64)p);
    SU(s, "colorTransform", (u64)p);
    return s;
}

/* ================================================================ morfologia, mediana, Laplaciano, tenda */
static id hk_dilate(id s, SEL sel) {
    if (strcmp(sel, "initWithDevice:kernelWidth:kernelHeight:values:")) return s;
    u64 w = BU(s, "kernelWidth"), h = BU(s, "kernelHeight");
    const float *v = (const float *)BU(s, "values");
    if (!(w & 1) || !(h & 1) || !v) return 0;   /* o macOS pede tamanhos ímpares */
    fl_set(s, "_probe", v, w * h);
    return s;
}
static void f_dilate(uc_t *c) {
    int ero = mps_isa(c->k, "MPSImageErode");
    int kw = (int)BU(c->k, "kernelWidth"), kh = (int)BU(c->k, "kernelHeight");
    const float *pv = fl_get(c->k, "_probe", 0);
    if (!pv || kw < 1 || kh < 1) return;
    FOR_CLIP(c) for (int ch = 0; ch < 4; ch++) {
        float r = ero ? FLT_MAXV : -FLT_MAXV;
        for (int j = 0; j < kh; j++)
            for (int i = 0; i < kw; i++) {
                float v = px(c, x + i - kw / 2, y + j - kh / 2, ch), p = pv[j * kw + i];
                if (ero) { if (v + p < r) r = v + p; } else if (v - p > r) r = v - p;
            }
        put(c, x, y, ch, r);
    }
}
static id hk_median(id s, SEL sel) {
    u64 d = strstr(sel, "kernelDiameter:") ? BU(s, "kernelDiameter") : 3;
    if (d < 3 || d > 9 || !(d & 1)) return 0;
    SU(s, "kernelDiameter", d);
    return s;
}
static u64 med_min(id s, SEL c) { (void)s; (void)c; return 3; }
static u64 med_max(id s, SEL c) { (void)s; (void)c; return 9; }
static void f_median(uc_t *c) {
    int d = (int)BU(c->k, "kernelDiameter"), n = d * d;
    float v[81];
    FOR_CLIP(c) for (int ch = 0; ch < 4; ch++) {
        int q = 0;
        for (int j = 0; j < d; j++) for (int i = 0; i < d; i++) v[q++] = px(c, x + i - d / 2, y + j - d / 2, ch);
        for (int a = 1; a < n; a++) { float t = v[a]; int b = a - 1; while (b >= 0 && v[b] > t) { v[b + 1] = v[b]; b--; } v[b + 1] = t; }
        put(c, x, y, ch, v[n / 2]);
    }
}
static void f_laplacian(uc_t *c) {
    float bias = BF(c->k, "bias");
    FOR_CLIP(c) for (int ch = 0; ch < 4; ch++)
        put(c, x, y, ch, px(c, x - 1, y, ch) + px(c, x + 1, y, ch) + px(c, x, y - 1, ch) + px(c, x, y + 1, ch) - 4 * px(c, x, y, ch) + bias);
}
static void f_tent(uc_t *c) {
    int kw = (int)MSG0(u64, c->k, "kernelWidth"), kh = (int)MSG0(u64, c->k, "kernelHeight");
    if (kw < 1) kw = 1;
    if (kh < 1) kh = 1;
    int rx = kw / 2, ry = kh / 2;
    double sx = 0, sy = 0;
    for (int i = -rx; i <= rx; i++) sx += rx + 1 - (i < 0 ? -i : i);
    for (int j = -ry; j <= ry; j++) sy += ry + 1 - (j < 0 ? -j : j);
    FOR_CLIP(c) for (int ch = 0; ch < 4; ch++) {
        double acc = 0;
        for (int j = -ry; j <= ry; j++)
            for (int i = -rx; i <= rx; i++) acc += (double)(rx + 1 - (i < 0 ? -i : i)) * (ry + 1 - (j < 0 ? -j : j)) * px(c, x + i, y + j, ch);
        put(c, x, y, ch, (float)(acc / (sx * sy)));
    }
}
static void f_transpose(uc_t *c) {
    FOR_CLIP(c) for (int ch = 0; ch < 4; ch++) put(c, x, y, ch, tens_px(&c->in, 0, (int)(x + c->off.x), (int)(y + c->off.y), ch, c->edge));
}

/* ================================================================ Sobel e Canny */
static void sobel_at(const uc_t *c, i64 x, i64 y, float *gx, float *gy) {
    float a = gpx(c, x - 1, y - 1), b = gpx(c, x, y - 1), d = gpx(c, x + 1, y - 1);
    float e = gpx(c, x - 1, y), f = gpx(c, x + 1, y);
    float g = gpx(c, x - 1, y + 1), h = gpx(c, x, y + 1), i = gpx(c, x + 1, y + 1);
    *gx = (d + 2 * f + i) - (a + 2 * e + g);
    *gy = (g + 2 * h + i) - (a + 2 * b + d);
}
static void f_sobel(uc_t *c) {
    FOR_CLIP(c) { float gx, gy; sobel_at(c, x, y, &gx, &gy); putg(c, x, y, sqrtf(gx * gx + gy * gy)); }
}
static void f_canny(uc_t *c) {
    float sigma = BF(c->k, "sigma"), hi = BF(c->k, "highThreshold"), lo = BF(c->k, "lowThreshold");
    int W = c->out.w, H = c->out.h;
    /* 1. cinza borrado (gaussiana separável) na região do destino com margem */
    int r = (int)ceilf(3 * sigma);
    if (r < 1) r = 1;
    float *ker = calloc((u64)(2 * r + 1), 4);
    double ks = 0;
    for (int i = -r; i <= r; i++) { ker[i + r] = expf(-(float)(i * i) / (2 * sigma * sigma)); ks += ker[i + r]; }
    for (int i = 0; i <= 2 * r; i++) ker[i] = (float)(ker[i] / ks);
    float *g = calloc((u64)W * H, 4), *t = calloc((u64)W * H, 4), *mag = calloc((u64)W * H, 4), *ang = calloc((u64)W * H, 4);
    u8 *ed = calloc((u64)W * H, 1);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double s = 0; for (int i = -r; i <= r; i++) s += ker[i + r] * gpx(c, x + i, y); t[y * W + x] = (float)s; }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        double s = 0;
        for (int i = -r; i <= r; i++) { int yy = y + i < 0 ? 0 : y + i >= H ? H - 1 : y + i; s += ker[i + r] * t[yy * W + x]; }
        g[y * W + x] = (float)s;
    }
    /* 2. gradiente */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int xm = x > 0 ? x - 1 : 0, xp = x < W - 1 ? x + 1 : x, ym = y > 0 ? y - 1 : 0, yp = y < H - 1 ? y + 1 : y;
            float gx = (g[ym * W + xp] + 2 * g[y * W + xp] + g[yp * W + xp]) - (g[ym * W + xm] + 2 * g[y * W + xm] + g[yp * W + xm]);
            float gy = (g[yp * W + xm] + 2 * g[yp * W + x] + g[yp * W + xp]) - (g[ym * W + xm] + 2 * g[ym * W + x] + g[ym * W + xp]);
            mag[y * W + x] = c->k && (BU(c->k, "useFastMode") & 1) ? fabsf(gx) + fabsf(gy) : sqrtf(gx * gx + gy * gy);
            /* direção quantizada: 0 horizontal, 2 vertical, 1 e 3 diagonais (tan 67,5 graus = 2,4142) */
            ang[y * W + x] = fabsf(gx) >= fabsf(gy) * 2.4142f ? 0 : fabsf(gy) >= fabsf(gx) * 2.4142f ? 2 : (gx * gy > 0 ? 1 : 3);
        }
    /* 3. supressão de não-máximos e limiar duplo */
    for (int y = 1; y < H - 1; y++)
        for (int x = 1; x < W - 1; x++) {
            float m = mag[y * W + x], a, b;
            int d = (int)ang[y * W + x];
            if (d == 0) { a = mag[y * W + x - 1]; b = mag[y * W + x + 1]; }
            else if (d == 2) { a = mag[(y - 1) * W + x]; b = mag[(y + 1) * W + x]; }
            else if (d == 1) { a = mag[(y - 1) * W + x - 1]; b = mag[(y + 1) * W + x + 1]; }
            else { a = mag[(y - 1) * W + x + 1]; b = mag[(y + 1) * W + x - 1]; }
            if (m >= a && m >= b) ed[y * W + x] = m >= hi ? 2 : m >= lo ? 1 : 0;
        }
    /* 4. histerese: os fracos ligados a um forte viram fortes */
    int *st = malloc((u64)W * H * sizeof(int)), sp = 0;
    for (int i = 0; i < W * H; i++) if (ed[i] == 2) st[sp++] = i;
    while (sp > 0) {
        int i = st[--sp], x = i % W, y = i / W;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int xx = x + dx, yy = y + dy;
                if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue;
                int q = yy * W + xx;
                if (ed[q] == 1) { ed[q] = 2; st[sp++] = q; }
            }
    }
    FOR_CLIP(c) putg(c, x, y, ed[y * W + x] == 2 ? 1.0f : 0.0f);
    free(st); free(ker); free(g); free(t); free(mag); free(ang); free(ed);
}
static id hk_canny(id s, SEL sel) {
    if (!strcmp(sel, "initWithDevice:")) SF(s, "sigma", 1.4f);
    return hk_gray(s, sel);
}

/* ================================================================ distância euclidiana e integrais */
static void edt1(const float *f, float *d, int n, int *v, float *z) {
    int k = 0;
    v[0] = 0; z[0] = -FLT_MAXV; z[1] = FLT_MAXV;
    for (int q = 1; q < n; q++) {
        float s;
        for (;;) {
            s = ((f[q] + (float)q * q) - (f[v[k]] + (float)v[k] * v[k])) / (2.0f * (q - v[k]));
            if (s <= z[k] && k > 0) k--; else break;
        }
        if (s <= z[k]) { v[0] = q; z[0] = -FLT_MAXV; z[1] = FLT_MAXV; k = 0; continue; }
        k++; v[k] = q; z[k] = s; z[k + 1] = FLT_MAXV;
    }
    k = 0;
    for (int q = 0; q < n; q++) { while (z[k + 1] < q) k++; d[q] = (float)(q - v[k]) * (q - v[k]) + f[v[k]]; }
}
static void f_edt(uc_t *c) {
    int W = c->out.w, H = c->out.h, N = W > H ? W : H;
    float lim = BF(c->k, "searchLimitRadius");
    float *g = malloc((u64)W * H * 4), *f = malloc((u64)N * 4), *d = malloc((u64)N * 4), *z = malloc((u64)(N + 1) * 4);
    int *v = malloc((u64)N * sizeof(int));
    const float INF = 1e20f;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) g[y * W + x] = px(c, x, y, 0) != 0 ? 0 : INF;
    for (int x = 0; x < W; x++) {
        for (int y = 0; y < H; y++) f[y] = g[y * W + x];
        edt1(f, d, H, v, z);
        for (int y = 0; y < H; y++) g[y * W + x] = d[y];
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) f[x] = g[y * W + x];
        edt1(f, d, W, v, z);
        for (int x = 0; x < W; x++) g[y * W + x] = d[x];
    }
    FOR_CLIP(c) { float r = g[y * W + x] >= INF ? lim : sqrtf(g[y * W + x]); if (r > lim) r = lim; put(c, x, y, 0, r); put(c, x, y, 1, r); put(c, x, y, 2, r); put(c, x, y, 3, r); }
    free(g); free(f); free(d); free(z); free(v);
}
static void f_integral(uc_t *c) {
    int sq = mps_isa(c->k, "MPSImageIntegralOfSquares");
    int W = (int)c->clip.w, H = (int)c->clip.h;
    double *row = calloc((u64)(W ? W : 1) * 4, 8);
    for (int y = 0; y < H; y++) {
        double run[4] = {0, 0, 0, 0};
        for (int x = 0; x < W; x++)
            for (int ch = 0; ch < 4; ch++) {
                float v = px(c, x, y, ch);
                run[ch] += sq ? (double)v * v : v;
                row[x * 4 + ch] += run[ch];
                put(c, (i64)c->clip.x + x, (i64)c->clip.y + y, ch, (float)row[x * 4 + ch]);
            }
    }
    free(row);
}

/* ================================================================ conversão de alfa */
static id hk_conv(id s, SEL sel) {
    (void)sel;
    SU(s, "sourceAlpha", BU(s, "srcAlpha"));
    SU(s, "destinationAlpha", BU(s, "destAlpha"));
    const double *bg = (const double *)BU(s, "backgroundColor");
    float b[4] = {0, 0, 0, 0};
    if (bg) for (int i = 0; i < 4; i++) b[i] = (float)bg[i];
    fl_set(s, "_bg", b, 4);
    return s;
}
static void f_conversion(uc_t *c) {
    u64 sa = BU(c->k, "sourceAlpha"), da = BU(c->k, "destinationAlpha");
    const float *bg = fl_get(c->k, "_bg", 0);
    FOR_CLIP(c) {
        float p[4];
        for (int q = 0; q < 4; q++) p[q] = px(c, x, y, q);
        if (c->nci < 4 || sa == 1) p[3] = 1;
        if (sa == 2 && p[3] > 0) for (int q = 0; q < 3; q++) p[q] /= p[3];
        if (da == 2) for (int q = 0; q < 3; q++) p[q] *= p[3];
        else if (da == 1) { for (int q = 0; q < 3; q++) p[q] = p[q] * p[3] + (bg ? bg[q] : 0) * (1 - p[3]); p[3] = 1; }
        for (int q = 0; q < 4; q++) put(c, x, y, q, p[q]);
    }
}

/* ================================================================ estatísticas e reduções */
static void stat_region(uc_t *c, mtl_region_t *r) {
    mtl_region_t all = {0, 0, 0, NOCLIP, NOCLIP, 1};
    *r = all;
    if (bg_has(c->k, mk("clipRectSource"))) bg_get_b(c->k, mk("clipRectSource"), r, sizeof *r);
    clip_fix(r, c->in.w, c->in.h);
}
static void f_stats(uc_t *c) {
    mtl_region_t r;
    stat_region(c, &r);
    int mean = mps_isa(c->k, "MPSImageStatisticsMean"), mv = mps_isa(c->k, "MPSImageStatisticsMeanAndVariance");
    double s[4] = {0}, s2[4] = {0};
    float mn[4], mx[4];
    for (int q = 0; q < 4; q++) { mn[q] = FLT_MAXV; mx[q] = -FLT_MAXV; }
    u64 n = 0;
    for (u64 y = r.y; y < r.y + r.h; y++)
        for (u64 x = r.x; x < r.x + r.w; x++, n++)
            for (int q = 0; q < 4; q++) {
                float v = tens_px(&c->in, 0, (int)y, (int)x, q, 0);
                s[q] += v; s2[q] += (double)v * v;
                if (v < mn[q]) mn[q] = v;
                if (v > mx[q]) mx[q] = v;
            }
    i64 ox = (i64)c->clip.x, oy = (i64)c->clip.y;
    for (int q = 0; q < 4; q++) {
        double m = n ? s[q] / n : 0;
        if (mean) put(c, ox, oy, q, (float)m);
        else if (mv) { put(c, ox, oy, q, (float)m); put(c, ox + 1, oy, q, (float)(n ? s2[q] / n - m * m : 0)); }
        else { put(c, ox, oy, q, n ? mn[q] : 0); put(c, ox + 1, oy, q, n ? mx[q] : 0); }
    }
}
static void f_reduce(uc_t *c) {
    mtl_region_t r;
    stat_region(c, &r);
    const char *n = cx_class_name(c->k->isa);
    int row = strstr(n, "Row") != 0;
    int op = strstr(n, "Min") ? 0 : strstr(n, "Max") ? 1 : strstr(n, "Mean") ? 2 : 3;
    u64 outer = row ? r.h : r.w, inner = row ? r.w : r.h;
    for (u64 o = 0; o < outer; o++)
        for (int q = 0; q < 4; q++) {
            double acc = op == 0 ? FLT_MAXV : op == 1 ? -FLT_MAXV : 0;
            for (u64 i = 0; i < inner; i++) {
                float v = row ? tens_px(&c->in, 0, (int)(r.y + o), (int)(r.x + i), q, 0) : tens_px(&c->in, 0, (int)(r.y + i), (int)(r.x + o), q, 0);
                if (op == 0) { if (v < acc) acc = v; } else if (op == 1) { if (v > acc) acc = v; } else acc += v;
            }
            if (op == 2) acc = inner ? acc / inner : 0;
            if (row) put(c, (i64)c->clip.x, (i64)(c->clip.y + o), q, (float)acc);
            else put(c, (i64)(c->clip.x + o), (i64)c->clip.y, q, (float)acc);
        }
}

/* ================================================================ histograma */
static int hist_nch(const mps_hist_t *h, int nc) { return nc >= 4 ? (h->alpha ? 4 : 3) : nc < 1 ? 1 : nc; }
static int hist_bin(const mps_hist_t *h, int ch, float v) {
    float lo = h->minv[ch], hi = h->maxv[ch];
    if (hi <= lo) return 0;
    int b = (int)floorf((v - lo) * (float)h->n / (hi - lo));
    return b < 0 ? 0 : b >= (int)h->n ? (int)h->n - 1 : b;
}
static id hk_hist(id s, SEL sel) {
    (void)sel;
    const mps_hist_t *p = (const mps_hist_t *)BU(s, "histogramInfo");
    if (!p || !p->n) return 0;
    mps_hist_t h = *p;
    bg_set_b(s, mk("histogramInfo"), &h, sizeof h);
    return s;
}
static u64 hist_size(id s, SEL c, u64 fmt) {
    (void)c;
    mps_hist_t h;
    bg_get_b(s, mk("histogramInfo"), &h, sizeof h);
    /* canais pelo MTLPixelFormat: os de um e dois canais; o resto tem quatro */
    static const u16 one[] = {1, 10, 11, 12, 13, 14, 20, 22, 23, 24, 25, 53, 54, 55, 0};
    static const u16 two[] = {30, 31, 32, 33, 34, 60, 62, 63, 64, 65, 103, 104, 105, 0};
    int nc = 4;
    for (int i = 0; one[i]; i++) if (fmt == one[i]) nc = 1;
    for (int i = 0; two[i]; i++) if (fmt == two[i]) nc = 2;
    return h.n * (u64)hist_nch(&h, nc) * 4;
}
typedef struct { id k, src, buf, mm; u64 off; int norm; } hj_t;
static void hj_run(void *a) {
    hj_t *J = a;
    tens_t t;
    mps_hist_t h;
    bg_get_b(J->k, mk("histogramInfo"), &h, sizeof h);
    if (tex_load(J->src, &t)) {
        int nch = hist_nch(&h, tex_nc(J->src));
        u64 len = MSG0(u64, J->buf, "length");
        u8 *base = (u8 *)MSG0(void *, J->buf, "contents") + J->off;
        if (J->off + h.n * (u64)nch * 4 <= len) {
            if (J->norm) {   /* mínimo e máximo vêm da textura 2x1 */
                tens_t m;
                if (J->mm && tex_load(J->mm, &m)) {
                    for (int q = 0; q < 4; q++) { h.minv[q] = tens_px(&m, 0, 0, 0, q, 1); h.maxv[q] = tens_px(&m, 0, 0, 1, q, 1); }
                    tens_free(&m);
                }
            }
            u32 *cnt = (u32 *)base;
            float *fc = (float *)base;
            if (BU(J->k, "zeroHistogram") & 1 || !bg_has(J->k, mk("zeroHistogram"))) memset(base, 0, h.n * (u64)nch * 4);
            mtl_region_t r = {0, 0, 0, NOCLIP, NOCLIP, 1};
            if (bg_has(J->k, mk("clipRectSource"))) bg_get_b(J->k, mk("clipRectSource"), &r, sizeof r);
            clip_fix(&r, t.w, t.h);
            v4f thr;
            bg_get_b(J->k, mk("minPixelThresholdValue"), &thr, sizeof thr);
            u64 tot = 0;
            for (u64 y = r.y; y < r.y + r.h; y++)
                for (u64 x = r.x; x < r.x + r.w; x++, tot++)
                    for (int q = 0; q < nch; q++) {
                        float v = t.p[TI(&t, 0, y, x, q)];
                        if (!J->norm && v < thr[q]) continue;
                        int b = hist_bin(&h, q, v);
                        if (J->norm) fc[(u64)q * h.n + b] += 1; else cnt[(u64)q * h.n + b]++;
                    }
            if (J->norm && tot) for (u64 i = 0; i < h.n * (u64)nch; i++) fc[i] /= (float)tot;
        }
        tens_free(&t);
    }
    objc_release(J->k); objc_release(J->src); objc_release(J->buf); if (J->mm) objc_release(J->mm); free(J);
}
static void hist_enc(id k, SEL c, id cb, id src, id buf, u64 off) {
    (void)c;
    if (!cb || !src || !buf) return;
    hj_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->src = objc_retain(src); J->buf = objc_retain(buf); J->off = off;
    mps_sched(cb, hj_run, J);
}
static void nhist_enc(id k, SEL c, id cb, id src, id mm, id buf, u64 off) {
    (void)c;
    if (!cb || !src || !buf) return;
    hj_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->src = objc_retain(src); J->buf = objc_retain(buf); J->off = off; J->norm = 1;
    J->mm = mm ? objc_retain(mm) : 0;
    mps_sched(cb, hj_run, J);
}
/* equalização e especificação: a transformação vira uma tabela por canal guardada no kernel */
typedef struct { id k, src, h1, h2; u64 o1, o2; } tj_t;
static void cdf_of(const u32 *h, u64 n, float *cdf) {
    double tot = 0, run = 0;
    for (u64 i = 0; i < n; i++) tot += h[i];
    for (u64 i = 0; i < n; i++) { run += h[i]; cdf[i] = tot > 0 ? (float)(run / tot) : (float)(i + 1) / n; }
}
static void tj_run(void *a) {
    tj_t *J = a;
    mps_hist_t h;
    bg_get_b(J->k, mk("histogramInfo"), &h, sizeof h);
    u64 n = h.n;
    float *lut = calloc(n * 4, 4), *c1 = calloc(n, 4), *c2 = calloc(n, 4);
    int nch = hist_nch(&h, tex_nc(J->src));
    const u32 *H1 = (const u32 *)((u8 *)MSG0(void *, J->h1, "contents") + J->o1);
    const u32 *H2 = J->h2 ? (const u32 *)((u8 *)MSG0(void *, J->h2, "contents") + J->o2) : 0;
    for (int q = 0; q < 4; q++) {
        if (q >= nch) { for (u64 i = 0; i < n; i++) lut[q * n + i] = -1; continue; }
        cdf_of(H1 + q * n, n, c1);
        float lo = h.minv[q], hi = h.maxv[q];
        if (!H2) { for (u64 i = 0; i < n; i++) lut[q * n + i] = lo + (hi - lo) * c1[i]; continue; }
        cdf_of(H2 + q * n, n, c2);
        for (u64 i = 0, j = 0; i < n; i++) {
            while (j + 1 < n && c2[j] < c1[i]) j++;
            lut[q * n + i] = lo + (hi - lo) * ((float)j + 0.5f) / n;
        }
    }
    fl_set(J->k, "_lut", lut, n * 4);
    free(lut); free(c1); free(c2);
    objc_release(J->k); objc_release(J->src); objc_release(J->h1); if (J->h2) objc_release(J->h2); free(J);
}
static void heq_tr(id k, SEL c, id cb, id src, id h, u64 o) {
    (void)c;
    if (!cb || !src || !h) return;
    tj_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->src = objc_retain(src); J->h1 = objc_retain(h); J->o1 = o;
    mps_sched(cb, tj_run, J);
}
static void hspec_tr(id k, SEL c, id cb, id src, id h1, u64 o1, id h2, u64 o2) {
    (void)c;
    if (!cb || !src || !h1 || !h2) return;
    tj_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->src = objc_retain(src); J->h1 = objc_retain(h1); J->o1 = o1; J->h2 = objc_retain(h2); J->o2 = o2;
    mps_sched(cb, tj_run, J);
}
static void f_hist_apply(uc_t *c) {
    mps_hist_t h;
    bg_get_b(c->k, mk("histogramInfo"), &h, sizeof h);
    u64 n;
    const float *lut = fl_get(c->k, "_lut", &n);
    FOR_CLIP(c) for (int q = 0; q < 4; q++) {
        float v = px(c, x, y, q);
        if (lut && n == h.n * 4 && lut[q * h.n] >= 0) v = lut[q * h.n + hist_bin(&h, q, v)];
        put(c, x, y, q, v);
    }
}

/* ================================================================ pirâmides */
static id hk_pyr(id s, SEL sel) {
    const char *n = sel;
    if (!strcmp(n, "initWithDevice:kernelWidth:kernelHeight:weights:")) {
        u64 w = BU(s, "kernelWidth"), h = BU(s, "kernelHeight");
        const float *k = (const float *)BU(s, "kernelWeights");
        if (!(w & 1) || !(h & 1) || !k) return 0;
        fl_set(s, "_kw", k, w * h);
        return s;
    }
    float a = strstr(n, "centerWeight:") ? BF(s, "centerWeight") : 0.375f;
    float k1[5] = {0.25f - a / 2, 0.25f, a, 0.25f, 0.25f - a / 2}, k2[25];
    for (int j = 0; j < 5; j++) for (int i = 0; i < 5; i++) k2[j * 5 + i] = k1[j] * k1[i];
    fl_set(s, "_kw", k2, 25);
    SU(s, "kernelWidth", 5); SU(s, "kernelHeight", 5);
    if (mps_isa(s, "MPSImageLaplacianPyramid")) { SF(s, "laplacianScale", 1); SF(s, "laplacianBias", 0); }
    return s;
}
/* reduz um nível: filtra e pega os pixels pares */
static void pyr_down(id k, const tens_t *a, tens_t *b, u64 edge) {
    int kw = (int)BU(k, "kernelWidth"), kh = (int)BU(k, "kernelHeight");
    const float *w = fl_get(k, "_kw", 0);
    for (int y = 0; y < b->h; y++)
        for (int x = 0; x < b->w; x++)
            for (int q = 0; q < 4; q++) {
                double s = 0;
                for (int j = 0; j < kh; j++)
                    for (int i = 0; i < kw; i++) s += w[j * kw + i] * tens_px(a, 0, 2 * y + j - kh / 2, 2 * x + i - kw / 2, q, edge ? edge : 1);
                b->p[TI(b, 0, y, x, q)] = (float)s;
            }
}
/* expande um nível para o tamanho de cima: os zeros intercalados filtrados com o núcleo vezes 4 */
static void pyr_up(id k, const tens_t *b, tens_t *a, u64 edge) {
    int kw = (int)BU(k, "kernelWidth"), kh = (int)BU(k, "kernelHeight");
    const float *w = fl_get(k, "_kw", 0);
    for (int y = 0; y < a->h; y++)
        for (int x = 0; x < a->w; x++)
            for (int q = 0; q < 4; q++) {
                double s = 0;
                for (int j = 0; j < kh; j++)
                    for (int i = 0; i < kw; i++) {
                        int yy = y + j - kh / 2, xx = x + i - kw / 2;
                        if ((yy & 1) || (xx & 1)) continue;
                        s += w[j * kw + i] * tens_px(b, 0, yy / 2, xx / 2, q, edge ? edge : 1);
                    }
                a->p[TI(a, 0, y, x, q)] = (float)(4 * s);
            }
}
typedef struct { id k, src, dst; } pj_t;
static void pj_run(void *a) {
    pj_t *J = a;
    id k = J->k;
    u64 nl = MSG0(u64, J->dst, "mipmapLevelCount"), edge = MSG0(u64, k, "edgeMode");
    if (nl < 1) nl = 1;
    float lb = BF(k, "laplacianBias"), ls = BF(k, "laplacianScale");
    if (ls == 0) ls = 1;
    tens_t *L = calloc(nl, sizeof(tens_t));
    int sub = mps_isa(k, "MPSImageLaplacianPyramidSubtract"), add = mps_isa(k, "MPSImageLaplacianPyramidAdd");
    for (u64 i = 0; i < nl; i++) tex_load_lvl(J->src, i, &L[i]);
    if (!sub && !add) {   /* gaussiana: o nível 0 vem da fonte, os outros são reduzidos */
        tex_store_lvl(J->dst, 0, &L[0], 0);
        for (u64 i = 1; i < nl; i++) {
            if (!L[i].p) continue;
            pyr_down(k, &L[i - 1], &L[i], edge);
            tex_store_lvl(J->dst, i, &L[i], 0);
        }
    } else if (sub) {   /* laplaciana: G_i - expandir(G_i+1), com escala e viés; o topo fica */
        for (u64 i = 0; i + 1 < nl; i++) {
            if (!L[i].p || !L[i + 1].p) continue;
            tens_t up;
            tens_alloc(&up, 1, L[i].h, L[i].w, 4);
            pyr_up(k, &L[i + 1], &up, edge);
            for (u64 q = 0; q < (u64)up.h * up.w * 4; q++) up.p[q] = (L[i].p[q] - up.p[q]) * ls + lb;
            tex_store_lvl(J->dst, i, &up, 0);
            tens_free(&up);
        }
        if (L[nl - 1].p) tex_store_lvl(J->dst, nl - 1, &L[nl - 1], 0);
    } else {   /* reconstrução do topo para baixo */
        for (u64 i = nl - 1; i-- > 0;) {
            if (!L[i].p || !L[i + 1].p) continue;
            tens_t up;
            tens_alloc(&up, 1, L[i].h, L[i].w, 4);
            pyr_up(k, &L[i + 1], &up, edge);
            for (u64 q = 0; q < (u64)up.h * up.w * 4; q++) L[i].p[q] = (L[i].p[q] - lb) / ls + up.p[q];
            tens_free(&up);
            tex_store_lvl(J->dst, i, &L[i], 0);
        }
        if (L[nl - 1].p) tex_store_lvl(J->dst, nl - 1, &L[nl - 1], 0);
    }
    for (u64 i = 0; i < nl; i++) tens_free(&L[i]);
    free(L);
    objc_release(J->k); objc_release(J->src); objc_release(J->dst); free(J);
}
static void pyr_sched(id k, id cb, id src, id dst) {
    pj_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->src = objc_retain(src); J->dst = objc_retain(dst);
    mps_sched(cb, pj_run, J);
}
static void pyr_enc(id k, SEL c, id cb, id src, id dst) { (void)c; if (cb && src && dst) pyr_sched(k, cb, src, dst); }
static BOOL pyr_inplace(id k, SEL c, id cb, id *tex, void *al) { (void)c; (void)al; if (!cb || !tex || !*tex) return NO; pyr_sched(k, cb, *tex, *tex); return YES; }
static float lp_bias(id s, SEL c) { (void)c; return BF(s, "laplacianBias"); }
static float lp_scale(id s, SEL c) { (void)c; return BF(s, "laplacianScale"); }
static void lp_set_bias(id s, SEL c, float v) { (void)c; SF(s, "laplacianBias", v); }
static void lp_set_scale(id s, SEL c, float v) { (void)c; SF(s, "laplacianScale", v); }

/* ================================================================ aritmética entre imagens */
typedef struct { id k, a, b, dst; } aj_t;
static mtl_size_t stride_of(id k, const char *key) {
    mtl_size_t s = {1, 1, 1};
    if (bg_has(k, mk(key))) bg_get_b(k, mk(key), &s, sizeof s);
    return s;
}
static void aj_run(void *v) {
    aj_t *J = v;
    id k = J->k;
    tens_t A, B, O;
    if (tex_load(J->a, &A) && tex_load(J->b, &B) && tex_load(J->dst, &O)) {
        float ps = BF(k, "primaryScale"), ss = BF(k, "secondaryScale"), bias = BF(k, "bias"), mn = BF(k, "minimumValue"), mx = BF(k, "maximumValue");
        mtl_size_t sp = stride_of(k, "primaryStrideInPixels"), sq = stride_of(k, "secondaryStrideInPixels");
        mps_off_t oa, ob;
        bg_get_b(k, mk("primaryOffset"), &oa, sizeof oa);
        bg_get_b(k, mk("secondaryOffset"), &ob, sizeof ob);
        u64 ea = BU(k, "primaryEdgeMode"), eb = BU(k, "secondaryEdgeMode");
        mtl_region_t r = {0, 0, 0, NOCLIP, NOCLIP, 1};
        if (bg_has(k, mk("clipRect"))) bg_get_b(k, mk("clipRect"), &r, sizeof r);
        clip_fix(&r, O.w, O.h);
        int op = mps_isa(k, "MPSImageSubtract") ? 1 : mps_isa(k, "MPSImageMultiply") ? 2 : mps_isa(k, "MPSImageDivide") ? 3 : 0;
        for (u64 y = r.y; y < r.y + r.h; y++)
            for (u64 x = r.x; x < r.x + r.w; x++)
                for (int q = 0; q < 4; q++) {
                    float a = ps * tens_px(&A, 0, (int)(y * sp.h + oa.y), (int)(x * sp.w + oa.x), q, ea);
                    float b = ss * tens_px(&B, 0, (int)(y * sq.h + ob.y), (int)(x * sq.w + ob.x), q, eb);
                    float rr = (op == 0 ? a + b : op == 1 ? a - b : op == 2 ? a * b : a / b) + bias;
                    O.p[TI(&O, 0, y, x, q)] = rr < mn ? mn : rr > mx ? mx : rr;
                }
        tex_store(J->dst, &O, &r);
    }
    tens_free(&A); tens_free(&B); tens_free(&O);
    objc_release(J->k); objc_release(J->a); objc_release(J->b); objc_release(J->dst); free(J);
}
static void a_sched(id k, id cb, id a, id b, id d) {
    aj_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->a = objc_retain(a); J->b = objc_retain(b); J->dst = objc_retain(d);
    mps_sched(cb, aj_run, J);
}
static void b_enc(id k, SEL c, id cb, id a, id b, id d) { (void)c; if (cb && a && b && d) a_sched(k, cb, a, b, d); }
static void b_enc_img(id k, SEL c, id cb, id a, id b, id d) {
    (void)c;
    if (!cb || !a || !b || !d) return;
    a_sched(k, cb, MSG0(id, a, "texture"), MSG0(id, b, "texture"), MSG0(id, d, "texture"));
}
static BOOL b_inplace_p(id k, SEL c, id cb, id *a, id b, void *al) { (void)c; (void)al; if (!cb || !a || !*a || !b) return NO; a_sched(k, cb, *a, b, *a); return YES; }
static BOOL b_inplace_s(id k, SEL c, id cb, id a, id *b, void *al) { (void)c; (void)al; if (!cb || !a || !b || !*b) return NO; a_sched(k, cb, a, *b, *b); return YES; }
/* região da fonte que o destino precisa */
static mps_region_t b_region(id k, const char *ok, const char *sk, mtl_size_t ds) {
    mps_off_t o;
    bg_get_b(k, mk(ok), &o, sizeof o);
    mtl_size_t s = stride_of(k, sk);
    mps_region_t r = {(double)o.x, (double)o.y, (double)o.z, (double)(ds.w * s.w), (double)(ds.h * s.h), (double)(ds.d ? ds.d : 1)};
    return r;
}
static mps_region_t b_preg(id k, SEL c, mtl_size_t d) { (void)c; return b_region(k, "primaryOffset", "primaryStrideInPixels", d); }
static mps_region_t b_sreg(id k, SEL c, mtl_size_t d) { (void)c; return b_region(k, "secondaryOffset", "secondaryStrideInPixels", d); }

/* ================================================================ imagem para matriz */
typedef struct { id k, imgs, mx; } cm_t;
static void cm_run(void *a) {
    cm_t *J = a;
    mx_t m;
    if (mps_mx(J->mx, &m)) {
        mtl_size_t o;
        bg_get_b(J->k, mk("destinationMatrixOrigin"), &o, sizeof o);
        u64 bi = BU(J->k, "destinationMatrixBatchIndex"), row = o.h;
        int chw = BU(J->k, "dataLayout") == 1;
        for (u64 i = 0; i < arr_n(J->imgs); i++) {
            tens_t t;
            if (!img_load(arr_at(J->imgs, i), 0, ~(u64)0, &t)) continue;
            for (int b = 0; b < t.n; b++, row++) {
                if (row >= m.rows) break;
                u64 col = o.w;
                for (int p = 0; p < t.h * t.w * t.c; p++, col++) {
                    if (col >= m.cols) break;
                    int c, y, x;
                    if (chw) { c = p / (t.h * t.w); y = (p / t.w) % t.h; x = p % t.w; }
                    else { y = p / (t.w * t.c); x = (p / t.c) % t.w; c = p % t.c; }
                    mx_set(&m, bi < m.mats ? bi : 0, row, col, t.p[TI(&t, b, y, x, c)]);
                }
            }
            tens_free(&t);
        }
    }
    objc_release(J->k); objc_release(J->imgs); objc_release(J->mx); free(J);
}
static void cm_sched(id k, id cb, id imgs, id mx) {
    cm_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->imgs = objc_retain(imgs); J->mx = objc_retain(mx);
    mps_sched(cb, cm_run, J);
}
static void cm_enc(id k, SEL c, id cb, id img, id mx) {
    (void)c;
    if (!cb || !img || !mx) return;
    id a = mps_arr();
    MSG(void, a, "addObject:", img);
    cm_sched(k, cb, a, mx);
    objc_release(a);
}
static void cm_encb(id k, SEL c, id cb, id imgs, id mx) { (void)c; if (cb && imgs && mx) cm_sched(k, cb, imgs, mx); }

/* ================================================================ filtro guiado */
/* média numa caixa de diâmetro d (imagem integral) */
static void box_mean(const float *in, float *out, int W, int H, int d) {
    double *S = calloc((u64)(W + 1) * (H + 1), 8);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++)
        S[(y + 1) * (W + 1) + x + 1] = in[y * W + x] + S[y * (W + 1) + x + 1] + S[(y + 1) * (W + 1) + x] - S[y * (W + 1) + x];
    int r = d / 2;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int x0 = x - r < 0 ? 0 : x - r, y0 = y - r < 0 ? 0 : y - r, x1 = x + r + 1 > W ? W : x + r + 1, y1 = y + r + 1 > H ? H : y + r + 1;
            double s = S[y1 * (W + 1) + x1] - S[y0 * (W + 1) + x1] - S[y1 * (W + 1) + x0] + S[y0 * (W + 1) + x0];
            out[y * W + x] = (float)(s / ((x1 - x0) * (y1 - y0)));
        }
    free(S);
}
typedef struct { id k, src, guide, wts, ca, cb2; int split; } gj_t;
static void inv3(const double m[9], double r[9]) {
    double a = m[0], b = m[1], c = m[2], d = m[3], e = m[4], f = m[5], g = m[6], h = m[7], i = m[8];
    double A = e * i - f * h, B = -(d * i - f * g), C = d * h - e * g, det = a * A + b * B + c * C;
    if (det == 0) det = 1e-12;
    r[0] = A / det; r[1] = -(b * i - c * h) / det; r[2] = (b * f - c * e) / det;
    r[3] = B / det; r[4] = (a * i - c * g) / det; r[5] = -(a * f - c * d) / det;
    r[6] = C / det; r[7] = -(a * h - b * g) / det; r[8] = (a * e - b * d) / det;
}
static void gj_reg(void *v) {
    gj_t *J = v;
    tens_t P, G, Wt, A, B2;
    memset(&Wt, 0, sizeof Wt);
    if (tex_load(J->src, &P) && tex_load(J->guide, &G) && tex_load(J->ca, &A)) {
        if (J->wts) tex_load(J->wts, &Wt);
        if (J->split) tex_load(J->cb2, &B2);
        int W = G.w, H = G.h, d = (int)BU(J->k, "kernelDiameter");
        float eps = BF(J->k, "epsilon");
        if (d < 1) d = 5;
        u64 N = (u64)W * H;
        float *buf = calloc(N * 20, 4), *mI[3], *mP, *mIP[3], *mII[6], *tmp = buf + N * 19;
        for (int q = 0; q < 3; q++) { mI[q] = buf + N * q; mIP[q] = buf + N * (3 + q); }
        mP = buf + N * 6;
        for (int q = 0; q < 6; q++) mII[q] = buf + N * (7 + q);
        const int ii[6][2] = {{0, 0}, {0, 1}, {0, 2}, {1, 1}, {1, 2}, {2, 2}};
        /* pesos multiplicam a entrada (média ponderada aproximada) */
        for (u64 p = 0; p < N; p++) {
            int y = (int)(p / W), x = (int)(p % W);
            float w = Wt.p ? tens_px(&Wt, 0, y, x, 0, 1) : 1;
            float pv = tens_px(&P, 0, y, x, 0, 1) * w;
            tmp[p] = pv;
            for (int q = 0; q < 3; q++) mI[q][p] = tens_px(&G, 0, y, x, q, 1);
        }
        box_mean(tmp, mP, W, H, d);
        for (int q = 0; q < 3; q++) {
            for (u64 p = 0; p < N; p++) tmp[p] = mI[q][p] * (Wt.p ? tens_px(&Wt, 0, (int)(p / W), (int)(p % W), 0, 1) : 1) * tens_px(&P, 0, (int)(p / W), (int)(p % W), 0, 1);
            box_mean(tmp, mIP[q], W, H, d);
        }
        for (int q = 0; q < 6; q++) {
            for (u64 p = 0; p < N; p++) tmp[p] = mI[ii[q][0]][p] * mI[ii[q][1]][p];
            box_mean(tmp, mII[q], W, H, d);
        }
        for (int q = 0; q < 3; q++) { for (u64 p = 0; p < N; p++) tmp[p] = mI[q][p]; box_mean(tmp, mI[q], W, H, d); }
        for (u64 p = 0; p < N; p++) {
            int y = (int)(p / W), x = (int)(p % W);
            double S[9], Si[9], cv[3], a[3];
            for (int q = 0; q < 6; q++) {
                double v = mII[q][p] - (double)mI[ii[q][0]][p] * mI[ii[q][1]][p];
                S[ii[q][0] * 3 + ii[q][1]] = S[ii[q][1] * 3 + ii[q][0]] = v;
            }
            for (int q = 0; q < 3; q++) { S[q * 4] += eps; cv[q] = mIP[q][p] - (double)mI[q][p] * mP[p]; }
            inv3(S, Si);
            double b = mP[p];
            for (int q = 0; q < 3; q++) { a[q] = Si[q * 3] * cv[0] + Si[q * 3 + 1] * cv[1] + Si[q * 3 + 2] * cv[2]; b -= a[q] * mI[q][p]; }
            if (x < A.w && y < A.h) {
                for (int q = 0; q < 3; q++) A.p[TI(&A, 0, y, x, q)] = (float)a[q];
                A.p[TI(&A, 0, y, x, 3)] = J->split ? 0 : (float)b;
            }
            if (J->split && x < B2.w && y < B2.h) for (int q = 0; q < 4; q++) B2.p[TI(&B2, 0, y, x, q)] = (float)b;
        }
        tex_store(J->ca, &A, 0);
        if (J->split) { tex_store(J->cb2, &B2, 0); tens_free(&B2); }
        free(buf);
    }
    tens_free(&P); tens_free(&G); tens_free(&Wt); tens_free(&A);
    objc_release(J->k); objc_release(J->src); objc_release(J->guide); if (J->wts) objc_release(J->wts);
    objc_release(J->ca); if (J->cb2) objc_release(J->cb2); free(J);
}
/* reconstrução: coeficientes médios na caixa, q = (a · guia + b) * escala + deslocamento; o destino vai em src */
static void gj_rec(void *v) {
    gj_t *J = v;
    tens_t G, A, B2, D;
    memset(&B2, 0, sizeof B2);
    if (tex_load(J->guide, &G) && tex_load(J->ca, &A) && tex_load(J->src, &D) && (!J->split || tex_load(J->cb2, &B2))) {
        int W = A.w, H = A.h, d = (int)BU(J->k, "kernelDiameter");
        float sc = BF(J->k, "reconstructScale"), of = BF(J->k, "reconstructOffset");
        if (d < 1) d = 5;
        u64 N = (u64)W * H;
        float *in = malloc(N * 4), *m[4];
        for (int q = 0; q < 4; q++) {
            m[q] = malloc(N * 4);
            for (u64 p = 0; p < N; p++) in[p] = q < 3 || !J->split ? A.p[p * 4 + q] : B2.p[p * 4];
            box_mean(in, m[q], W, H, d);
        }
        for (int y = 0; y < D.h; y++)
            for (int x = 0; x < D.w; x++) {
                int ax = x < W ? x : W - 1, ay = y < H ? y : H - 1;
                u64 p = (u64)ay * W + ax;
                float r = m[3][p];
                for (int q = 0; q < 3; q++) r += m[q][p] * tens_px(&G, 0, y, x, q, 1);
                r = r * sc + of;
                for (int q = 0; q < 4; q++) D.p[TI(&D, 0, y, x, q)] = q == 3 ? 1 : r;
            }
        tex_store(J->src, &D, 0);
        for (int q = 0; q < 4; q++) free(m[q]);
        free(in);
    }
    tens_free(&G); tens_free(&A); tens_free(&B2); tens_free(&D);
    objc_release(J->k); objc_release(J->src); objc_release(J->guide); objc_release(J->ca); if (J->cb2) objc_release(J->cb2); free(J);
}
static id hk_guided(id s, SEL sel) {
    if (!strstr(sel, "kernelDiameter:")) SU(s, "kernelDiameter", 5);
    return s;
}
static gj_t *gj_new(id k, id src, id guide, id wts, id ca, id cb2) {
    gj_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->src = objc_retain(src); J->guide = objc_retain(guide); J->wts = wts ? objc_retain(wts) : 0;
    J->ca = objc_retain(ca); J->cb2 = cb2 ? objc_retain(cb2) : 0; J->split = cb2 != 0;
    return J;
}
static void gf_reg1(id k, SEL c, id cb, id src, id guide, id wts, id co) { (void)c; if (cb && src && guide && co) mps_sched(cb, gj_reg, gj_new(k, src, guide, wts, co, 0)); }
static void gf_reg2(id k, SEL c, id cb, id src, id guide, id wts, id ca, id cb2) { (void)c; if (cb && src && guide && ca && cb2) mps_sched(cb, gj_reg, gj_new(k, src, guide, wts, ca, cb2)); }
static void gf_rec1(id k, SEL c, id cb, id guide, id co, id dst) { (void)c; if (cb && guide && co && dst) mps_sched(cb, gj_rec, gj_new(k, dst, guide, 0, co, 0)); }
static void gf_rec2(id k, SEL c, id cb, id guide, id ca, id cb2, id dst) { (void)c; if (cb && guide && ca && cb2 && dst) mps_sched(cb, gj_rec, gj_new(k, dst, guide, 0, ca, cb2)); }

/* ================================================================ pontos-chave */
static id hk_kp(id s, SEL sel) {
    mps_kpr_t r = {2048, 0.5f};
    if (!strcmp(sel, "initWithDevice:info:")) {
        const mps_kpr_t *p = (const mps_kpr_t *)BU(s, "info");
        if (!p) return 0;
        r = *p;
    }
    bg_set_b(s, mk("keypointRangeInfo"), &r, sizeof r);
    return s;
}
typedef struct { u16 x, y; float v; } kpd_t;   /* MPSImageKeypointData */
typedef struct { id k, src, cnt, data; u64 co, dof, nreg; mtl_region_t *reg; } kj_t;
static void kj_run(void *a) {
    kj_t *J = a;
    tens_t t;
    mps_kpr_t info;
    bg_get_b(J->k, mk("keypointRangeInfo"), &info, sizeof info);
    if (tex_load(J->src, &t)) {
        u32 *cnt = (u32 *)((u8 *)MSG0(void *, J->cnt, "contents") + J->co);
        kpd_t *out = (kpd_t *)((u8 *)MSG0(void *, J->data, "contents") + J->dof);
        u64 room = (MSG0(u64, J->data, "length") - J->dof) / sizeof(kpd_t);
        u64 used = 0;
        for (u64 r = 0; r < J->nreg; r++) {
            mtl_region_t g = J->reg[r];
            clip_fix(&g, t.w, t.h);
            u32 n = 0;
            kpd_t *base = out + used;
            for (u64 y = g.y; y < g.y + g.h; y++)
                for (u64 x = g.x; x < g.x + g.w; x++) {
                    float v = t.p[TI(&t, 0, y, x, 0)];
                    if (v < info.minthr) continue;
                    int mx = 1;
                    for (int dy = -1; dy <= 1 && mx; dy++)
                        for (int dx = -1; dx <= 1; dx++)
                            if ((dx || dy) && tens_px(&t, 0, (int)y + dy, (int)x + dx, 0, 0) > v) { mx = 0; break; }
                    if (!mx) continue;
                    if (n < info.maxk && used + n < room) { base[n].x = (u16)x; base[n].y = (u16)y; base[n].v = v; n++; }
                    else if (n) {   /* cheio: troca pelo menor se este for maior */
                        u32 lo = 0;
                        for (u32 q = 1; q < n; q++) if (base[q].v < base[lo].v) lo = q;
                        if (v > base[lo].v) { base[lo].x = (u16)x; base[lo].y = (u16)y; base[lo].v = v; }
                    }
                }
            for (u32 i = 1; i < n; i++) { kpd_t key = base[i]; int j = (int)i - 1; while (j >= 0 && base[j].v < key.v) { base[j + 1] = base[j]; j--; } base[j + 1] = key; }
            cnt[r] = n;
            used += info.maxk;
        }
        tens_free(&t);
    }
    free(J->reg);
    objc_release(J->k); objc_release(J->src); objc_release(J->cnt); objc_release(J->data); free(J);
}
static void kp_enc(id k, SEL c, id cb, id src, const mtl_region_t *reg, u64 nreg, id cnt, u64 co, id data, u64 dof) {
    (void)c;
    if (!cb || !src || !reg || !nreg || !cnt || !data) return;
    kj_t *J = calloc(1, sizeof *J);
    J->k = objc_retain(k); J->src = objc_retain(src); J->cnt = objc_retain(cnt); J->data = objc_retain(data);
    J->co = co; J->dof = dof; J->nreg = nreg;
    J->reg = malloc(nreg * sizeof *reg);
    memcpy(J->reg, reg, nreg * sizeof *reg);
    mps_sched(cb, kj_run, J);
}

/* ================================================================ registro */
#define A(cls, sel, f) do { cx_class_t *_k = mps_cls(cls); if (_k) cx_add_method(_k, sel, (void *)(f)); } while (0)
static void unary(const char *cls, ufn_t fn) {
    ureg(cls, fn);
    A(cls, "encodeToCommandBuffer:sourceTexture:destinationTexture:", u_enc);
    A(cls, "encodeToCommandBuffer:inPlaceTexture:fallbackCopyAllocator:", u_inplace);
    A(cls, "encodeToCommandBuffer:sourceImage:destinationImage:", u_enc_img);
}
void cx_mps_onda14_img_init(void) {
    const char *thr[5] = {"MPSImageThresholdBinary", "MPSImageThresholdBinaryInverse", "MPSImageThresholdToZero",
                          "MPSImageThresholdToZeroInverse", "MPSImageThresholdTruncate"};
    ufn_t tf[5] = {f_thr_bin, f_thr_bininv, f_thr_zero, f_thr_zeroinv, f_thr_trunc};
    for (int i = 0; i < 5; i++) { unary(thr[i], tf[i]); mps_hook(thr[i], hk_gray); }
    mps_hook("MPSImageSobel", hk_gray);
    unary("MPSImageSobel", f_sobel);
    mps_hook("MPSImageCanny", hk_canny);
    unary("MPSImageCanny", f_canny);
    mps_hook("MPSImageDilate", hk_dilate);
    unary("MPSImageDilate", f_dilate);
    mps_hook("MPSImageMedian", hk_median);
    unary("MPSImageMedian", f_median);
    { cx_class_t *k = mps_cls("MPSImageMedian"); if (k) { cx_add_cmethod(k, "minKernelDiameter", (void *)med_min); cx_add_cmethod(k, "maxKernelDiameter", (void *)med_max); } }
    unary("MPSImageLaplacian", f_laplacian);
    unary("MPSImageTent", f_tent);
    unary("MPSImageTranspose", f_transpose);
    unary("MPSImageEuclideanDistanceTransform", f_edt);
    unary("MPSImageIntegral", f_integral);
    unary("MPSImageIntegralOfSquares", f_integral);
    mps_hook("MPSImageConversion", hk_conv);
    unary("MPSImageConversion", f_conversion);
    unary("MPSImageStatisticsMean", f_stats);
    unary("MPSImageStatisticsMeanAndVariance", f_stats);
    unary("MPSImageStatisticsMinAndMax", f_stats);
    unary("MPSImageReduceUnary", f_reduce);
    const char *hs[4] = {"MPSImageHistogram", "MPSImageNormalizedHistogram", "MPSImageHistogramEqualization", "MPSImageHistogramSpecification"};
    for (int i = 0; i < 4; i++) mps_hook(hs[i], hk_hist);
    A("MPSImageHistogram", "encodeToCommandBuffer:sourceTexture:histogram:histogramOffset:", hist_enc);
    A("MPSImageHistogram", "histogramSizeForSourceFormat:", hist_size);
    A("MPSImageNormalizedHistogram", "encodeToCommandBuffer:sourceTexture:minmaxTexture:histogram:histogramOffset:", nhist_enc);
    A("MPSImageNormalizedHistogram", "histogramSizeForSourceFormat:", hist_size);
    A("MPSImageHistogramEqualization", "encodeTransformToCommandBuffer:sourceTexture:histogram:histogramOffset:", heq_tr);
    A("MPSImageHistogramSpecification", "encodeTransformToCommandBuffer:sourceTexture:sourceHistogram:sourceHistogramOffset:desiredHistogram:desiredHistogramOffset:", hspec_tr);
    unary("MPSImageHistogramEqualization", f_hist_apply);
    unary("MPSImageHistogramSpecification", f_hist_apply);
    mps_hook("MPSImagePyramid", hk_pyr);
    A("MPSImagePyramid", "encodeToCommandBuffer:sourceTexture:destinationTexture:", pyr_enc);
    A("MPSImagePyramid", "encodeToCommandBuffer:inPlaceTexture:fallbackCopyAllocator:", pyr_inplace);
    A("MPSImageLaplacianPyramid", "getLaplacianBias", lp_bias);
    A("MPSImageLaplacianPyramid", "getLaplacianScale", lp_scale);
    A("MPSImageLaplacianPyramid", "setLaplacianBias:", lp_set_bias);
    A("MPSImageLaplacianPyramid", "setLaplacianScale:", lp_set_scale);
    const char *bk = "MPSBinaryImageKernel";
    A(bk, "encodeToCommandBuffer:primaryTexture:secondaryTexture:destinationTexture:", b_enc);
    A(bk, "encodeToCommandBuffer:primaryImage:secondaryImage:destinationImage:", b_enc_img);
    A(bk, "encodeToCommandBuffer:inPlacePrimaryTexture:secondaryTexture:fallbackCopyAllocator:", b_inplace_p);
    A(bk, "encodeToCommandBuffer:primaryTexture:inPlaceSecondaryTexture:fallbackCopyAllocator:", b_inplace_s);
    A(bk, "primarySourceRegionForDestinationSize:", b_preg);
    A(bk, "secondarySourceRegionForDestinationSize:", b_sreg);
    A("MPSImageCopyToMatrix", "encodeToCommandBuffer:sourceImage:destinationMatrix:", cm_enc);
    A("MPSImageCopyToMatrix", "encodeBatchToCommandBuffer:sourceImages:destinationMatrix:", cm_encb);
    mps_hook("MPSImageGuidedFilter", hk_guided);
    A("MPSImageGuidedFilter", "encodeRegressionToCommandBuffer:sourceTexture:guidanceTexture:weightsTexture:destinationCoefficientsTexture:", gf_reg1);
    A("MPSImageGuidedFilter", "encodeRegressionToCommandBuffer:sourceTexture:guidanceTexture:weightsTexture:destinationCoefficientsTextureA:destinationCoefficientsTextureB:", gf_reg2);
    A("MPSImageGuidedFilter", "encodeReconstructionToCommandBuffer:guidanceTexture:coefficientsTexture:destinationTexture:", gf_rec1);
    A("MPSImageGuidedFilter", "encodeReconstructionToCommandBuffer:guidanceTexture:coefficientsTextureA:coefficientsTextureB:destinationTexture:", gf_rec2);
    mps_hook("MPSImageFindKeypoints", hk_kp);
    A("MPSImageFindKeypoints", "encodeToCommandBuffer:sourceTexture:regions:numberOfRegions:keypointCountBuffer:keypointCountBufferOffset:keypointDataBuffer:keypointDataBufferOffset:", kp_enc);
}
