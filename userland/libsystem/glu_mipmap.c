/*
 * mOS libSystem — GLU (OpenGL.framework): imagens e mipmaps.
 *   gluScaleImage, gluBuild1DMipmaps, gluBuild2DMipmaps, gluBuild3DMipmaps e as variantes *MipmapLevels,
 *   mais as versões *CTX do libGLU da Apple (o primeiro argumento é o CGLContextObj em que o GLU trabalha).
 *
 * Como o GLU do SGI: a imagem do cliente é lida com os modos GL_UNPACK_* do contexto (gluScaleImage grava a
 * saída com os GL_PACK_*), cada componente vira float, o redimensionamento é por média de área (cada pixel de
 * saída é a média ponderada dos pixels de entrada que ele cobre) e cada nível do mipmap é a média 2×2 (2×2×2 no
 * 3D) do anterior. O nível 0 do gluBuild*Mipmaps é a imagem levada à potência de dois mais próxima por baixo e
 * limitada por GL_MAX_TEXTURE_SIZE / GL_MAX_3D_TEXTURE_SIZE. Os níveis sobem com glTexImage* em GL_FLOAT no mesmo
 * formato do cliente, com os modos de unpack zerados e restaurados depois.
 * Formatos: os de cor (vermelho a RGBA, BGR/BGRA, luminância, intensidade, ABGR), DEPTH_COMPONENT e
 * STENCIL_INDEX/COLOR_INDEX; tipos: os escalares de 8/16/32 bits, float e os empacotados do GL 1.2.
 * GL_BITMAP não é aceito (o GLU do SGI aceita para índice de cor; aqui devolve GLU_INVALID_ENUM).
 */
#include "libc.h"
#include "gl_enum.h"

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef unsigned char GLboolean;
typedef unsigned int GLbitfield;
typedef float GLfloat;
typedef double GLdouble;
typedef long GLintptr;
typedef long GLsizeiptr;
#include "gl_proto.h"

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void free(void *p);
void *CGLGetCurrentContext(void);
int CGLSetCurrentContext(void *ctx);

#define GLU_INVALID_ENUM 100900
#define GLU_INVALID_VALUE 100901
#define GLU_OUT_OF_MEMORY 100902
#define GLU_INVALID_OPERATION 100904

/* ================================================================ formatos e tipos */
static int comps_of(GLenum f) {
    switch (f) {
    case GL_COLOR_INDEX: case GL_STENCIL_INDEX: case GL_DEPTH_COMPONENT: case GL_RED: case GL_GREEN: case GL_BLUE:
    case GL_ALPHA: case GL_LUMINANCE: case GL_INTENSITY: return 1;
    case GL_LUMINANCE_ALPHA: case GL_RG: return 2;
    case GL_RGB: case GL_BGR: return 3;
    case GL_RGBA: case GL_BGRA: case GL_ABGR_EXT: return 4;
    }
    return 0;
}
typedef struct { GLenum t; int size, n; u8 sh[4], bits[4]; } pk_t;
static const pk_t g_pk[] = {
    {GL_UNSIGNED_BYTE_3_3_2, 1, 3, {5, 2, 0}, {3, 3, 2}}, {GL_UNSIGNED_BYTE_2_3_3_REV, 1, 3, {0, 3, 6}, {3, 3, 2}},
    {GL_UNSIGNED_SHORT_5_6_5, 2, 3, {11, 5, 0}, {5, 6, 5}}, {GL_UNSIGNED_SHORT_5_6_5_REV, 2, 3, {0, 5, 11}, {5, 6, 5}},
    {GL_UNSIGNED_SHORT_4_4_4_4, 2, 4, {12, 8, 4, 0}, {4, 4, 4, 4}}, {GL_UNSIGNED_SHORT_4_4_4_4_REV, 2, 4, {0, 4, 8, 12}, {4, 4, 4, 4}},
    {GL_UNSIGNED_SHORT_5_5_5_1, 2, 4, {11, 6, 1, 0}, {5, 5, 5, 1}}, {GL_UNSIGNED_SHORT_1_5_5_5_REV, 2, 4, {0, 5, 10, 15}, {5, 5, 5, 1}},
    {GL_UNSIGNED_INT_8_8_8_8, 4, 4, {24, 16, 8, 0}, {8, 8, 8, 8}}, {GL_UNSIGNED_INT_8_8_8_8_REV, 4, 4, {0, 8, 16, 24}, {8, 8, 8, 8}},
    {GL_UNSIGNED_INT_10_10_10_2, 4, 4, {22, 12, 2, 0}, {10, 10, 10, 2}}, {GL_UNSIGNED_INT_2_10_10_10_REV, 4, 4, {0, 10, 20, 30}, {10, 10, 10, 2}},
    {0, 0, 0, {0}, {0}}};
static const pk_t *pk_of(GLenum t) { for (int i = 0; g_pk[i].t; i++) if (g_pk[i].t == t) return &g_pk[i]; return 0; }
static int elem_size(GLenum t) {
    switch (t) {
    case GL_UNSIGNED_BYTE: case GL_BYTE: return 1;
    case GL_UNSIGNED_SHORT: case GL_SHORT: return 2;
    case GL_UNSIGNED_INT: case GL_INT: case GL_FLOAT: return 4;
    }
    return 0;
}
/* 0 = ok; senão o erro do GLU */
static int check_ft(GLenum f, GLenum t) {
    int n = comps_of(f);
    if (!n) return GLU_INVALID_ENUM;
    const pk_t *k = pk_of(t);
    if (!k && !elem_size(t)) return GLU_INVALID_ENUM;
    if (k) {
        /* tipos empacotados só com formato do mesmo número de componentes, e só de cor */
        if (f != GL_RGB && f != GL_BGR && f != GL_RGBA && f != GL_BGRA && f != GL_ABGR_EXT) return GLU_INVALID_OPERATION;
        if (k->n != n) return GLU_INVALID_OPERATION;
    }
    return 0;
}
static int px_bytes(GLenum f, GLenum t) { const pk_t *k = pk_of(t); return k ? k->size : elem_size(t) * comps_of(f); }
static int is_index(GLenum f) { return f == GL_COLOR_INDEX || f == GL_STENCIL_INDEX; }

/* modos de armazenamento de pixels (GL_UNPACK_* ou GL_PACK_*) */
typedef struct { int swap, row, skrow, skpix, align, imgh, skimg; } ps_t;
static GLint geti(GLenum p) { GLint v = 0; glGetIntegerv(p, &v); return v; }
static void ps_read(ps_t *s, int pack) {
    if (pack) {
        s->swap = geti(GL_PACK_SWAP_BYTES); s->row = geti(GL_PACK_ROW_LENGTH); s->skrow = geti(GL_PACK_SKIP_ROWS);
        s->skpix = geti(GL_PACK_SKIP_PIXELS); s->align = geti(GL_PACK_ALIGNMENT); s->imgh = geti(GL_PACK_IMAGE_HEIGHT);
        s->skimg = geti(GL_PACK_SKIP_IMAGES);
    } else {
        s->swap = geti(GL_UNPACK_SWAP_BYTES); s->row = geti(GL_UNPACK_ROW_LENGTH); s->skrow = geti(GL_UNPACK_SKIP_ROWS);
        s->skpix = geti(GL_UNPACK_SKIP_PIXELS); s->align = geti(GL_UNPACK_ALIGNMENT); s->imgh = geti(GL_UNPACK_IMAGE_HEIGHT);
        s->skimg = geti(GL_UNPACK_SKIP_IMAGES);
    }
    if (s->align != 1 && s->align != 2 && s->align != 4 && s->align != 8) s->align = 4;
}
static void ps_layout(const ps_t *s, GLenum f, GLenum t, int w, int h, i64 *pb, i64 *rs, i64 *is, i64 *start) {
    *pb = px_bytes(f, t);
    i64 len = s->row > 0 ? s->row : w;
    i64 b = *pb * len;
    int csz = pk_of(t) ? (int)*pb : elem_size(t);
    *rs = csz >= s->align ? b : (b + s->align - 1) / s->align * s->align;
    *is = *rs * (s->imgh > 0 ? s->imgh : h);
    *start = s->skimg * *is + s->skrow * *rs + s->skpix * *pb;
}

static void rd_elems(const u8 *p, GLenum t, int n, int swap, int idx, float *o) {
    for (int i = 0; i < n; i++) {
        switch (t) {
        case GL_UNSIGNED_BYTE: o[i] = idx ? p[i] : p[i] / 255.0f; break;
        case GL_BYTE: o[i] = idx ? (i8)p[i] : (i8)p[i] / 127.0f; break;
        case GL_UNSIGNED_SHORT: { u16 v; memcpy(&v, p + 2 * i, 2); if (swap) v = (u16)(v >> 8 | v << 8); o[i] = idx ? v : v / 65535.0f; break; }
        case GL_SHORT: { u16 v; memcpy(&v, p + 2 * i, 2); if (swap) v = (u16)(v >> 8 | v << 8); o[i] = idx ? (i16)v : (i16)v / 32767.0f; break; }
        case GL_UNSIGNED_INT: { u32 v; memcpy(&v, p + 4 * i, 4); if (swap) v = __builtin_bswap32(v); o[i] = idx ? (float)v : (float)(v / 4294967295.0); break; }
        case GL_INT: { u32 v; memcpy(&v, p + 4 * i, 4); if (swap) v = __builtin_bswap32(v); o[i] = idx ? (float)(i32)v : (float)((i32)v / 2147483647.0); break; }
        case GL_FLOAT: { u32 v; memcpy(&v, p + 4 * i, 4); if (swap) v = __builtin_bswap32(v); memcpy(&o[i], &v, 4); break; }
        }
        if (!idx && (t == GL_BYTE || t == GL_SHORT || t == GL_INT) && o[i] < -1) o[i] = -1;
    }
}
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float clampm11(float v) { return v < -1 ? -1 : v > 1 ? 1 : v; }
static void wr_elems(u8 *p, GLenum t, int n, int swap, int idx, const float *c) {
    for (int i = 0; i < n; i++) {
        float v = c[i];
        switch (t) {
        case GL_UNSIGNED_BYTE: p[i] = idx ? (u8)(i32)(v + 0.5f) : (u8)(clamp01(v) * 255 + 0.5f); break;
        case GL_BYTE: p[i] = (u8)(i8)(idx ? (i32)(v + (v < 0 ? -0.5f : 0.5f)) : (i32)(clampm11(v) * 127 + (v < 0 ? -0.5f : 0.5f))); break;
        case GL_UNSIGNED_SHORT: { u16 x = idx ? (u16)(i32)(v + 0.5f) : (u16)(clamp01(v) * 65535 + 0.5f); if (swap) x = (u16)(x >> 8 | x << 8); memcpy(p + 2 * i, &x, 2); break; }
        case GL_SHORT: { u16 x = (u16)(i16)(idx ? (i32)(v + (v < 0 ? -0.5f : 0.5f)) : (i32)(clampm11(v) * 32767 + (v < 0 ? -0.5f : 0.5f))); if (swap) x = (u16)(x >> 8 | x << 8); memcpy(p + 2 * i, &x, 2); break; }
        case GL_UNSIGNED_INT: { u32 x = idx ? (u32)(v + 0.5f) : (u32)(clamp01(v) * 4294967295.0 + 0.5); if (swap) x = __builtin_bswap32(x); memcpy(p + 4 * i, &x, 4); break; }
        case GL_INT: { u32 x = (u32)(idx ? (i32)(v + (v < 0 ? -0.5f : 0.5f)) : (i32)(clampm11(v) * 2147483647.0)); if (swap) x = __builtin_bswap32(x); memcpy(p + 4 * i, &x, 4); break; }
        case GL_FLOAT: { u32 x; memcpy(&x, &v, 4); if (swap) x = __builtin_bswap32(x); memcpy(p + 4 * i, &x, 4); break; }
        }
    }
}
static void rd_px(const u8 *p, GLenum f, GLenum t, int swap, float *o) {
    const pk_t *k = pk_of(t);
    if (!k) { rd_elems(p, t, comps_of(f), swap, is_index(f), o); return; }
    u32 v = 0;
    if (k->size == 1) v = p[0];
    else if (k->size == 2) { u16 h; memcpy(&h, p, 2); if (swap) h = (u16)(h >> 8 | h << 8); v = h; }
    else { memcpy(&v, p, 4); if (swap) v = __builtin_bswap32(v); }
    for (int i = 0; i < k->n; i++) { u32 m = (1u << k->bits[i]) - 1; o[i] = (float)((v >> k->sh[i]) & m) / (float)m; }
}
static void wr_px(u8 *p, GLenum f, GLenum t, int swap, const float *c) {
    const pk_t *k = pk_of(t);
    if (!k) { wr_elems(p, t, comps_of(f), swap, is_index(f), c); return; }
    u32 v = 0;
    for (int i = 0; i < k->n; i++) { u32 m = (1u << k->bits[i]) - 1; v |= (u32)(clamp01(c[i]) * m + 0.5f) << k->sh[i]; }
    if (k->size == 1) p[0] = (u8)v;
    else if (k->size == 2) { u16 h = (u16)v; if (swap) h = (u16)(h >> 8 | h << 8); memcpy(p, &h, 2); }
    else { if (swap) v = __builtin_bswap32(v); memcpy(p, &v, 4); }
}
/* com um buffer de unpack/pack ligado, o ponteiro do cliente é um deslocamento dentro dele */
static const u8 *buf_map(GLenum target, GLenum binding, const void *data, GLenum access, int *mapped) {
    *mapped = 0;
    if (!geti(binding)) return data;
    u8 *m = glMapBuffer(target, access);
    if (!m) return 0;
    *mapped = 1;
    return m + (uintptr_t)data;
}
/* imagem do cliente (w×h×d, modos de unpack) -> floats contíguos (n por pixel) */
static float *img_load(GLenum f, GLenum t, int w, int h, int d, const void *data0) {
    int n = comps_of(f), mapped;
    const u8 *data = buf_map(GL_PIXEL_UNPACK_BUFFER, GL_PIXEL_UNPACK_BUFFER_BINDING, data0, GL_READ_ONLY, &mapped);
    if (!data) return 0;
    float *o = malloc((size_t)w * h * d * n * sizeof(float) + 1);
    if (!o) { if (mapped) glUnmapBuffer(GL_PIXEL_UNPACK_BUFFER); return 0; }
    ps_t s; ps_read(&s, 0);
    i64 pb, rs, is, st;
    ps_layout(&s, f, t, w, h, &pb, &rs, &is, &st);
    const u8 *b = (const u8 *)data + st;
    for (int z = 0; z < d; z++)
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) rd_px(b + z * is + y * rs + x * pb, f, t, s.swap, o + (((i64)z * h + y) * w + x) * n);
    if (mapped) glUnmapBuffer(GL_PIXEL_UNPACK_BUFFER);
    return o;
}
static void img_store(GLenum f, GLenum t, int w, int h, const float *src, void *data0) {
    int n = comps_of(f), mapped;
    u8 *data = (u8 *)buf_map(GL_PIXEL_PACK_BUFFER, GL_PIXEL_PACK_BUFFER_BINDING, data0, GL_WRITE_ONLY, &mapped);
    if (!data) return;
    ps_t s; ps_read(&s, 1);
    i64 pb, rs, is, st;
    ps_layout(&s, f, t, w, h, &pb, &rs, &is, &st);
    u8 *b = (u8 *)data + st;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) wr_px(b + y * rs + x * pb, f, t, s.swap, src + ((i64)y * w + x) * n);
    if (mapped) glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
}

/* ================================================================ redimensionamento por média de área */
/* pesos do eixo: o pixel de saída i cobre [i*r, (i+1)*r) na entrada (r = in/out) */
static void scale_axis(const float *in, float *out, int n, int len_in, int len_out, i64 stride_in, i64 stride_out, i64 count, i64 step_in, i64 step_out) {
    double r = (double)len_in / len_out;
    for (i64 line = 0; line < count; line++) {
        const float *a = in + line * step_in;
        float *b = out + line * step_out;
        for (int i = 0; i < len_out; i++) {
            double x0 = i * r, x1 = (i + 1) * r, acc[4] = {0, 0, 0, 0}, wt = 0;
            int j0 = (int)x0, j1 = (int)x1;
            if (j1 >= len_in) j1 = len_in - 1;
            for (int j = j0; j <= j1; j++) {
                double lo = j > x0 ? j : x0, hi = j + 1 < x1 ? j + 1 : x1;
                double wj = hi - lo;
                if (wj <= 0) continue;
                for (int c = 0; c < n; c++) acc[c] += wj * a[j * stride_in + c];
                wt += wj;
            }
            if (wt <= 0) { wt = 1; for (int c = 0; c < n; c++) acc[c] = a[(j0 < len_in ? j0 : len_in - 1) * stride_in + c]; }
            for (int c = 0; c < n; c++) b[i * stride_out + c] = (float)(acc[c] / wt);
        }
    }
}
/* separável: x, depois y, depois z */
static float *img_scale(const float *in, int n, int w, int h, int d, int nw, int nh, int nd) {
    float *t1 = malloc((size_t)nw * h * d * n * sizeof(float) + 1);
    float *t2 = malloc((size_t)nw * nh * d * n * sizeof(float) + 1);
    float *t3 = malloc((size_t)nw * nh * nd * n * sizeof(float) + 1);
    if (!t1 || !t2 || !t3) { free(t1); free(t2); free(t3); return 0; }
    scale_axis(in, t1, n, w, nw, n, n, (i64)h * d, (i64)w * n, (i64)nw * n);
    for (int z = 0; z < d; z++)
        scale_axis(t1 + (i64)z * nw * h * n, t2 + (i64)z * nw * nh * n, n, h, nh, (i64)nw * n, (i64)nw * n, nw, n, n);
    scale_axis(t2, t3, n, d, nd, (i64)nw * nh * n, (i64)nw * nh * n, (i64)nw * nh, n, n);
    free(t1); free(t2);
    return t3;
}

GLint gluScaleImage(GLenum format, GLsizei wi, GLsizei hi, GLenum typein, const void *datain, GLsizei wo, GLsizei ho, GLenum typeout, void *dataout) {
    int e = check_ft(format, typein);
    if (!e) e = check_ft(format, typeout);
    if (e) return e;
    if (wi < 0 || hi < 0 || wo < 0 || ho < 0) return GLU_INVALID_VALUE;
    if (!wi || !hi || !wo || !ho) return 0;
    float *a = img_load(format, typein, wi, hi, 1, datain);
    if (!a) return GLU_OUT_OF_MEMORY;
    float *b = img_scale(a, comps_of(format), wi, hi, 1, wo, ho, 1);
    free(a);
    if (!b) return GLU_OUT_OF_MEMORY;
    img_store(format, typeout, wo, ho, b, dataout);
    free(b);
    return 0;
}

/* ================================================================ mipmaps */
static int floor_pow2(int v) { int p = 1; while (p * 2 <= v) p *= 2; return p; }
static int log2i(int v) { int l = 0; while (v > 1) { v >>= 1; l++; } return l; }
/* metade de cada eixo maior que 1, por média 2×2(×2) */
static float *half(const float *in, int n, int w, int h, int d, int *nw, int *nh, int *nd) {
    int W = w > 1 ? w / 2 : 1, H = h > 1 ? h / 2 : 1, D = d > 1 ? d / 2 : 1;
    float *o = malloc((size_t)W * H * D * n * sizeof(float) + 1);
    if (!o) return 0;
    int fx = w > 1 ? 2 : 1, fy = h > 1 ? 2 : 1, fz = d > 1 ? 2 : 1;
    for (int z = 0; z < D; z++)
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                for (int c = 0; c < n; c++) {
                    double s = 0;
                    for (int k = 0; k < fz; k++) for (int j = 0; j < fy; j++) for (int i = 0; i < fx; i++)
                        s += in[((((i64)(z * fz + k) * h) + (y * fy + j)) * w + (x * fx + i)) * n + c];
                    o[(((i64)z * H + y) * W + x) * n + c] = (float)(s / (fx * fy * fz));
                }
    *nw = W; *nh = H; *nd = D;
    return o;
}
/* sobe um nível em GL_FLOAT, com os modos de unpack neutros */
static void upload(int dims, GLenum target, int lvl, GLint ifmt, int w, int h, int d, GLenum f, const float *px) {
    if (dims == 1) glTexImage1D(target, lvl, ifmt, w, 0, f, GL_FLOAT, px);
    else if (dims == 2) glTexImage2D(target, lvl, ifmt, w, h, 0, f, GL_FLOAT, px);
    else glTexImage3D(target, lvl, ifmt, w, h, d, 0, f, GL_FLOAT, px);
}
typedef struct { GLint swap, lsb, row, skrow, skpix, align, imgh, skimg, buf; } saved_t;
static void unpack_neutral(saved_t *s) {
    s->swap = geti(GL_UNPACK_SWAP_BYTES); s->lsb = geti(GL_UNPACK_LSB_FIRST); s->row = geti(GL_UNPACK_ROW_LENGTH);
    s->skrow = geti(GL_UNPACK_SKIP_ROWS); s->skpix = geti(GL_UNPACK_SKIP_PIXELS); s->align = geti(GL_UNPACK_ALIGNMENT);
    s->imgh = geti(GL_UNPACK_IMAGE_HEIGHT); s->skimg = geti(GL_UNPACK_SKIP_IMAGES); s->buf = geti(GL_PIXEL_UNPACK_BUFFER_BINDING);
    glPixelStorei(GL_UNPACK_SWAP_BYTES, 0); glPixelStorei(GL_UNPACK_LSB_FIRST, 0); glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0); glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_IMAGE_HEIGHT, 0); glPixelStorei(GL_UNPACK_SKIP_IMAGES, 0);
    if (s->buf) glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
}
static void unpack_restore(const saved_t *s) {
    glPixelStorei(GL_UNPACK_SWAP_BYTES, s->swap); glPixelStorei(GL_UNPACK_LSB_FIRST, s->lsb); glPixelStorei(GL_UNPACK_ROW_LENGTH, s->row);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, s->skrow); glPixelStorei(GL_UNPACK_SKIP_PIXELS, s->skpix); glPixelStorei(GL_UNPACK_ALIGNMENT, s->align);
    glPixelStorei(GL_UNPACK_IMAGE_HEIGHT, s->imgh); glPixelStorei(GL_UNPACK_SKIP_IMAGES, s->skimg);
    if (s->buf) glBindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)s->buf);
}
/* a imagem (já em floats, tamanho w×h×d, que é o nível user) e os níveis base..max sobem */
static int build_levels(int dims, GLenum target, GLint ifmt, GLenum f, float *img, int w, int h, int d, int user, int base, int max) {
    int n = comps_of(f), lvl = user;
    float *cur = img;
    for (;;) {
        if (lvl >= base && lvl <= max) upload(dims, target, lvl, ifmt, w, h, d, f, cur);
        if ((w == 1 && h == 1 && d == 1) || lvl >= max) break;
        int nw, nh, nd;
        float *nx = half(cur, n, w, h, d, &nw, &nh, &nd);
        if (cur != img) free(cur);
        if (!nx) return GLU_OUT_OF_MEMORY;
        cur = nx; w = nw; h = nh; d = nd; lvl++;
    }
    if (cur != img) free(cur);
    return 0;
}
/* dims 1/2/3; levels = 0: gluBuild*Mipmaps (reescala à potência de dois); 1: *MipmapLevels (sem reescala) */
static int build(int dims, GLenum target, GLint ifmt, int w, int h, int d, GLenum f, GLenum t, int levels, int user, int base, int max, const void *data) {
    int e = check_ft(f, t);
    if (e) return e;
    if (w < 1 || h < 1 || d < 1) return GLU_INVALID_VALUE;
    if (levels) {
        int top = user + log2i(w > h ? (w > d ? w : d) : (h > d ? h : d));
        if (user < 0 || base < user || max < base || max > top) return GLU_INVALID_VALUE;
    }
    float *img = img_load(f, t, w, h, d, data);
    if (!img) return GLU_OUT_OF_MEMORY;
    if (!levels) {
        int maxsz = geti(dims == 3 ? GL_MAX_3D_TEXTURE_SIZE : GL_MAX_TEXTURE_SIZE);
        if (maxsz <= 0) maxsz = 2048;
        int nw = floor_pow2(w), nh = dims >= 2 ? floor_pow2(h) : 1, nd = dims == 3 ? floor_pow2(d) : 1;
        while (nw > maxsz) nw /= 2;
        while (nh > maxsz) nh /= 2;
        while (nd > maxsz) nd /= 2;
        if (nw != w || nh != h || nd != d) {
            float *s = img_scale(img, comps_of(f), w, h, d, nw, nh, nd);
            free(img);
            if (!s) return GLU_OUT_OF_MEMORY;
            img = s; w = nw; h = nh; d = nd;
        }
        user = base = 0;
        max = log2i(w > h ? (w > d ? w : d) : (h > d ? h : d));
    }
    saved_t sv;
    unpack_neutral(&sv);
    e = build_levels(dims, target, ifmt, f, img, w, h, d, user, base, max);
    unpack_restore(&sv);
    free(img);
    return e;
}

GLint gluBuild1DMipmaps(GLenum target, GLint ifmt, GLsizei w, GLenum f, GLenum t, const void *data) {
    return build(1, target, ifmt, w, 1, 1, f, t, 0, 0, 0, 0, data);
}
GLint gluBuild2DMipmaps(GLenum target, GLint ifmt, GLsizei w, GLsizei h, GLenum f, GLenum t, const void *data) {
    return build(2, target, ifmt, w, h, 1, f, t, 0, 0, 0, 0, data);
}
GLint gluBuild3DMipmaps(GLenum target, GLint ifmt, GLsizei w, GLsizei h, GLsizei d, GLenum f, GLenum t, const void *data) {
    return build(3, target, ifmt, w, h, d, f, t, 0, 0, 0, 0, data);
}
GLint gluBuild1DMipmapLevels(GLenum target, GLint ifmt, GLsizei w, GLenum f, GLenum t, GLint user, GLint base, GLint max, const void *data) {
    return build(1, target, ifmt, w, 1, 1, f, t, 1, user, base, max, data);
}
GLint gluBuild2DMipmapLevels(GLenum target, GLint ifmt, GLsizei w, GLsizei h, GLenum f, GLenum t, GLint user, GLint base, GLint max, const void *data) {
    return build(2, target, ifmt, w, h, 1, f, t, 1, user, base, max, data);
}
GLint gluBuild3DMipmapLevels(GLenum target, GLint ifmt, GLsizei w, GLsizei h, GLsizei d, GLenum f, GLenum t, GLint user, GLint base, GLint max, const void *data) {
    return build(3, target, ifmt, w, h, d, f, t, 1, user, base, max, data);
}

/* ================================================================ variantes *CTX do libGLU da Apple */
#define WITH_CTX(ctx, call) do { void *old_ = CGLGetCurrentContext(); if (ctx != old_) CGLSetCurrentContext(ctx); GLint r_ = (call); if (ctx != old_) CGLSetCurrentContext(old_); return r_; } while (0)
GLint gluScaleImageCTX(void *ctx, GLenum f, GLsizei wi, GLsizei hi, GLenum ti, const void *di, GLsizei wo, GLsizei ho, GLenum to, void *dout) {
    WITH_CTX(ctx, gluScaleImage(f, wi, hi, ti, di, wo, ho, to, dout));
}
GLint gluBuild1DMipmapsCTX(void *ctx, GLenum target, GLint ifmt, GLsizei w, GLenum f, GLenum t, const void *data) {
    WITH_CTX(ctx, gluBuild1DMipmaps(target, ifmt, w, f, t, data));
}
GLint gluBuild2DMipmapsCTX(void *ctx, GLenum target, GLint ifmt, GLsizei w, GLsizei h, GLenum f, GLenum t, const void *data) {
    WITH_CTX(ctx, gluBuild2DMipmaps(target, ifmt, w, h, f, t, data));
}
GLint gluBuild3DMipmapsCTX(void *ctx, GLenum target, GLint ifmt, GLsizei w, GLsizei h, GLsizei d, GLenum f, GLenum t, const void *data) {
    WITH_CTX(ctx, gluBuild3DMipmaps(target, ifmt, w, h, d, f, t, data));
}
GLint gluBuild1DMipmapLevelsCTX(void *ctx, GLenum target, GLint ifmt, GLsizei w, GLenum f, GLenum t, GLint u, GLint b, GLint m, const void *data) {
    WITH_CTX(ctx, gluBuild1DMipmapLevels(target, ifmt, w, f, t, u, b, m, data));
}
GLint gluBuild2DMipmapLevelsCTX(void *ctx, GLenum target, GLint ifmt, GLsizei w, GLsizei h, GLenum f, GLenum t, GLint u, GLint b, GLint m, const void *data) {
    WITH_CTX(ctx, gluBuild2DMipmapLevels(target, ifmt, w, h, f, t, u, b, m, data));
}
GLint gluBuild3DMipmapLevelsCTX(void *ctx, GLenum target, GLint ifmt, GLsizei w, GLsizei h, GLsizei d, GLenum f, GLenum t, GLint u, GLint b, GLint m, const void *data) {
    WITH_CTX(ctx, gluBuild3DMipmapLevels(target, ifmt, w, h, d, f, t, u, b, m, data));
}
