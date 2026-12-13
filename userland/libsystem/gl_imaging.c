/*
 * mOS libSystem — OpenGL por software: subconjunto de imaging (ARB_imaging, GL 1.2 compat).
 *   Tabelas de cor (GL_COLOR_TABLE, GL_POST_CONVOLUTION_COLOR_TABLE, GL_POST_COLOR_MATRIX_COLOR_TABLE e os proxies),
 *   filtros de convolução (1D, 2D e separável; bordas REDUCE, CONSTANT_BORDER e REPLICATE_BORDER), escala e viés
 *   depois da convolução e da matriz de cor (glPixelTransfer), histograma e minmax (com sink), mais as consultas
 *   (glGet*Table/Filter/Histogram/Minmax e glGet*Parameter*).
 *
 * O estágio roda sobre a imagem RGBA float de glDrawPixels, depois da escala/viés de glPixelTransfer, na ordem do
 * GL 1.2: tabela de cor → convolução → escala/viés pós-convolução → tabela pós-convolução → matriz de cor →
 * escala/viés pós-matriz → tabela pós-matriz → histograma → minmax. glTexImage*, glReadPixels e glCopyPixels não
 * passam por este estágio (limite registrado em docs/opengl.md). As tabelas guardam float por componente.
 */
#include "gl_int.h"
#include "gl_proto.h"

#define CT_MAX 256          /* GL_MAX_COLOR_TABLE_WIDTH (não é consulta do GL; o limite vale para tabela e histograma) */
#define CONV_MAX 9          /* GL_MAX_CONVOLUTION_WIDTH / HEIGHT */
#define HIST_MAX 256

typedef struct { int w; GLenum ifmt; float *e; float scale[4], bias[4]; } ctab_t;   /* e: w × 4 (RGBA) */
typedef struct { int w, h; GLenum ifmt; float *e; float *row, *col; float scale[4], bias[4], border[4]; GLenum mode; } conv_t;
typedef struct {
    ctab_t ct[3], proxy[3];
    conv_t cv[3];               /* 1D, 2D, separável */
    float pc_scale[4], pc_bias[4], pm_scale[4], pm_bias[4];
    int hist_w, hist_sink, hist_proxy_w; GLenum hist_fmt, hist_proxy_fmt; u32 *hist;
    int mm_sink; GLenum mm_fmt; float mm[2][4];
} img_t;

static img_t *st(gl_ctx_t *C) {
    if (C->imaging_state) return C->imaging_state;
    img_t *s = calloc(1, sizeof *s);
    if (!s) return 0;
    for (int i = 0; i < 4; i++) {
        s->pc_scale[i] = s->pm_scale[i] = 1;
        for (int k = 0; k < 3; k++) { s->ct[k].scale[i] = s->proxy[k].scale[i] = 1; s->cv[k].scale[i] = 1; }
    }
    for (int k = 0; k < 3; k++) { s->ct[k].ifmt = s->proxy[k].ifmt = GL_RGBA; s->cv[k].ifmt = GL_RGBA; s->cv[k].mode = GL_REDUCE; }
    s->hist_fmt = s->hist_proxy_fmt = GL_RGBA;
    s->mm_fmt = GL_RGBA;
    for (int i = 0; i < 4; i++) { s->mm[0][i] = 3.402823466e38f; s->mm[1][i] = -3.402823466e38f; }
    C->imaging_state = s;
    return s;
}
void gl_imaging_free(gl_ctx_t *C) {
    img_t *s = C->imaging_state;
    if (!s) return;
    for (int k = 0; k < 3; k++) { free(s->ct[k].e); free(s->cv[k].e); free(s->cv[k].row); free(s->cv[k].col); }
    free(s->hist);
    free(s);
    C->imaging_state = 0;
}

/* formato interno -> formato base; 0 se não serve */
static GLenum base_of(GLenum f) {
    switch (f) {
    case GL_ALPHA: case GL_ALPHA4: case GL_ALPHA8: case GL_ALPHA12: case GL_ALPHA16: return GL_ALPHA;
    case 1: case GL_LUMINANCE: case GL_LUMINANCE4: case GL_LUMINANCE8: case GL_LUMINANCE12: case GL_LUMINANCE16: return GL_LUMINANCE;
    case 2: case GL_LUMINANCE_ALPHA: case GL_LUMINANCE4_ALPHA4: case GL_LUMINANCE6_ALPHA2: case GL_LUMINANCE8_ALPHA8:
    case GL_LUMINANCE12_ALPHA4: case GL_LUMINANCE12_ALPHA12: case GL_LUMINANCE16_ALPHA16: return GL_LUMINANCE_ALPHA;
    case GL_INTENSITY: case GL_INTENSITY4: case GL_INTENSITY8: case GL_INTENSITY12: case GL_INTENSITY16: return GL_INTENSITY;
    case 3: case GL_RGB: case GL_R3_G3_B2: case GL_RGB4: case GL_RGB5: case GL_RGB8: case GL_RGB10: case GL_RGB12: case GL_RGB16: return GL_RGB;
    case 4: case GL_RGBA: case GL_RGBA2: case GL_RGBA4: case GL_RGB5_A1: case GL_RGBA8: case GL_RGB10_A2: case GL_RGBA12: case GL_RGBA16: return GL_RGBA;
    }
    return 0;
}
static int fmt_ok(GLenum f) {
    switch (f) {
    case GL_RED: case GL_GREEN: case GL_BLUE: case GL_ALPHA: case GL_RGB: case GL_BGR: case GL_RGBA: case GL_BGRA:
    case GL_ABGR_EXT: case GL_LUMINANCE: case GL_LUMINANCE_ALPHA: return 1;
    }
    return 0;
}
static int pow2(int w) { return w > 0 && !(w & (w - 1)); }

/* pixels do cliente (modos de unpack, buffer de unpack) -> RGBA float */
static float *unpack(gl_ctx_t *C, int w, int h, GLenum f, GLenum t, const void *px) {
    const u8 *src = px;
    if (C->b_unpack) { if (!C->b_unpack->data) { gl_err(C, GL_INVALID_OPERATION); return 0; } src = C->b_unpack->data + (uintptr_t)px; }
    float *o = malloc((size_t)w * h * 16 + 16);
    if (!o) { gl_err(C, GL_OUT_OF_MEMORY); return 0; }
    if (!src) { memset(o, 0, (size_t)w * h * 16); return o; }
    gl_unpack_pixels(C, w, h, 1, f, t, src, 125, (u8 *)o, GL_RGBA);
    return o;
}
/* RGBA float (w×h) -> cliente (modos de pack, buffer de pack) */
static void pack(gl_ctx_t *C, const float *img, int w, int h, GLenum f, GLenum t, void *px) {
    u8 *dst = px;
    if (C->b_pack) { if (!C->b_pack->data) { gl_err(C, GL_INVALID_OPERATION); return; } dst = C->b_pack->data + (uintptr_t)px; }
    if (!dst) return;
    msl_tex_t m;
    memset(&m, 0, sizeof m);
    m.data = (u8 *)img; m.fmt = 125; m.type = MSL_TEX_2D; m.w = w; m.h = h; m.d = 1; m.levels = 1; m.slices = 1;
    m.lbpr[0] = (u64)w * 16; m.lslice[0] = (u64)w * h * 16;
    gl_pack_pixels(C, &m, 0, 0, 0, 0, w, h, f, t, dst, 0);
}
/* lê w×h do framebuffer de leitura em RGBA float, sem os modos de pack do app */
static float *read_fb(gl_ctx_t *C, int x, int y, int w, int h) {
    float *o = malloc((size_t)w * h * 16 + 16);
    if (!o) { gl_err(C, GL_OUT_OF_MEMORY); return 0; }
    memset(o, 0, (size_t)w * h * 16);
    int sv[8] = {C->pk_align, C->pk_row, C->pk_skrow, C->pk_skpix, C->pk_imgh, C->pk_skimg, C->pk_swap, C->pk_lsb};
    gl_buf_t *pb = C->b_pack;
    C->pk_align = 1; C->pk_row = C->pk_skrow = C->pk_skpix = C->pk_imgh = C->pk_skimg = C->pk_swap = C->pk_lsb = 0;
    C->b_pack = 0;
    glReadPixels(x, y, w, h, GL_RGBA, GL_FLOAT, o);
    C->pk_align = sv[0]; C->pk_row = sv[1]; C->pk_skrow = sv[2]; C->pk_skpix = sv[3]; C->pk_imgh = sv[4]; C->pk_skimg = sv[5];
    C->pk_swap = sv[6]; C->pk_lsb = sv[7];
    C->b_pack = pb;
    return o;
}
/* RGBA do armazenamento -> RGBA para glGet* (como glGetTexImage: L -> (L,0,0,1), I -> (I,0,0,I)...) */
static void to_rgba(GLenum base, const float *e, float *o) {
    switch (base) {
    case GL_ALPHA: o[0] = o[1] = o[2] = 0; o[3] = e[3]; return;
    case GL_LUMINANCE: o[0] = e[0]; o[1] = o[2] = 0; o[3] = 1; return;
    case GL_LUMINANCE_ALPHA: o[0] = e[0]; o[1] = o[2] = 0; o[3] = e[3]; return;
    case GL_INTENSITY: o[0] = e[0]; o[1] = o[2] = 0; o[3] = e[0]; return;
    case GL_RGB: o[0] = e[0]; o[1] = e[1]; o[2] = e[2]; o[3] = 1; return;
    }
    memcpy(o, e, 16);
}
/* RGBA do cliente -> componentes do formato base (luminância/intensidade = R) */
static void from_rgba(GLenum base, const float *in, float *e) {
    e[0] = in[0]; e[1] = in[1]; e[2] = in[2]; e[3] = in[3];
    if (base == GL_LUMINANCE || base == GL_INTENSITY) e[1] = e[2] = e[0], e[3] = base == GL_INTENSITY ? e[0] : 1;
    else if (base == GL_LUMINANCE_ALPHA) e[1] = e[2] = e[0];
    else if (base == GL_ALPHA) e[0] = e[1] = e[2] = 0;
    else if (base == GL_RGB) e[3] = 1;
}
static float cl01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* ================================================================ tabelas de cor */
static int ct_index(GLenum t, int *proxy) {
    *proxy = 0;
    switch (t) {
    case GL_COLOR_TABLE: return 0;
    case GL_POST_CONVOLUTION_COLOR_TABLE: return 1;
    case GL_POST_COLOR_MATRIX_COLOR_TABLE: return 2;
    case GL_PROXY_COLOR_TABLE: *proxy = 1; return 0;
    case GL_PROXY_POST_CONVOLUTION_COLOR_TABLE: *proxy = 1; return 1;
    case GL_PROXY_POST_COLOR_MATRIX_COLOR_TABLE: *proxy = 1; return 2;
    }
    return -1;
}
static void ct_store(ctab_t *t, const float *rgba, int start, int n) {
    for (int i = 0; i < n; i++) {
        float c[4];
        for (int k = 0; k < 4; k++) c[k] = cl01(rgba[i * 4 + k] * t->scale[k] + t->bias[k]);
        from_rgba(base_of(t->ifmt), c, t->e + (start + i) * 4);
    }
}
static void ct_define(gl_ctx_t *C, GLenum target, GLenum ifmt, int w, const float *rgba) {
    img_t *s = st(C);
    int proxy, k = ct_index(target, &proxy);
    if (!s) return;
    ctab_t *t = proxy ? &s->proxy[k] : &s->ct[k];
    if (w > CT_MAX) {
        if (proxy) { t->w = 0; t->ifmt = 0; return; }
        GLERR(GL_TABLE_TOO_LARGE, );
    }
    t->ifmt = ifmt; t->w = w;
    if (proxy) return;
    float *e = realloc(t->e, (size_t)(w ? w : 1) * 16);
    if (!e) GLERR(GL_OUT_OF_MEMORY, );
    t->e = e;
    if (rgba) ct_store(t, rgba, 0, w);
}
void glColorTable(GLenum target, GLenum ifmt, GLsizei w, GLenum f, GLenum ty, const void *table) {
    GLC();
    int proxy;
    if (ct_index(target, &proxy) < 0 || !base_of(ifmt) || !fmt_ok(f)) GLERR(GL_INVALID_ENUM, );
    if (w < 0 || (w && !pow2(w))) GLERR(GL_INVALID_VALUE, );
    float *rgba = 0;
    if (!proxy && w) { rgba = unpack(C, w, 1, f, ty, table); if (!rgba) return; }
    ct_define(C, target, ifmt, w, rgba);
    free(rgba);
}
void glColorSubTable(GLenum target, GLsizei start, GLsizei count, GLenum f, GLenum ty, const void *data) {
    GLC();
    int proxy, k = ct_index(target, &proxy);
    if (k < 0 || proxy || !fmt_ok(f)) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (!s) return;
    ctab_t *t = &s->ct[k];
    if (start < 0 || count < 0 || start + count > t->w) GLERR(GL_INVALID_VALUE, );
    if (!count) return;
    float *rgba = unpack(C, count, 1, f, ty, data);
    if (!rgba) return;
    ct_store(t, rgba, start, count);
    free(rgba);
}
void glCopyColorTable(GLenum target, GLenum ifmt, GLint x, GLint y, GLsizei w) {
    GLC();
    int proxy, k = ct_index(target, &proxy);
    if (k < 0 || proxy || !base_of(ifmt)) GLERR(GL_INVALID_ENUM, );
    if (w < 0 || (w && !pow2(w))) GLERR(GL_INVALID_VALUE, );
    float *rgba = w ? read_fb(C, x, y, w, 1) : 0;
    if (w && !rgba) return;
    ct_define(C, target, ifmt, w, rgba);
    free(rgba);
}
void glCopyColorSubTable(GLenum target, GLsizei start, GLint x, GLint y, GLsizei w) {
    GLC();
    int proxy, k = ct_index(target, &proxy);
    if (k < 0 || proxy) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (!s) return;
    ctab_t *t = &s->ct[k];
    if (start < 0 || w < 0 || start + w > t->w) GLERR(GL_INVALID_VALUE, );
    if (!w) return;
    float *rgba = read_fb(C, x, y, w, 1);
    if (!rgba) return;
    ct_store(t, rgba, start, w);
    free(rgba);
}
void glColorTableParameterfv(GLenum target, GLenum p, const GLfloat *v) {
    GLC();
    int proxy, k = ct_index(target, &proxy);
    if (k < 0 || proxy) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (!s || !v) return;
    if (p == GL_COLOR_TABLE_SCALE) memcpy(s->ct[k].scale, v, 16);
    else if (p == GL_COLOR_TABLE_BIAS) memcpy(s->ct[k].bias, v, 16);
    else GLERR(GL_INVALID_ENUM, );
}
void glColorTableParameteriv(GLenum target, GLenum p, const GLint *v) {
    if (!v) return;
    float f[4] = {(float)v[0], (float)v[1], (float)v[2], (float)v[3]};
    glColorTableParameterfv(target, p, f);
}
void glGetColorTable(GLenum target, GLenum f, GLenum ty, void *table) {
    GLC();
    int proxy, k = ct_index(target, &proxy);
    if (k < 0 || proxy || !fmt_ok(f)) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (!s) return;
    ctab_t *t = &s->ct[k];
    if (!t->w) return;
    float *o = malloc((size_t)t->w * 16);
    if (!o) GLERR(GL_OUT_OF_MEMORY, );
    for (int i = 0; i < t->w; i++) to_rgba(base_of(t->ifmt), t->e + i * 4, o + i * 4);
    pack(C, o, t->w, 1, f, ty, table);
    free(o);
}
static int ct_param(ctab_t *t, GLenum p, float *v) {
    GLenum b = base_of(t->ifmt);
    int has[6] = {b == GL_RGB || b == GL_RGBA, b == GL_RGB || b == GL_RGBA, b == GL_RGB || b == GL_RGBA,
                  b == GL_ALPHA || b == GL_LUMINANCE_ALPHA || b == GL_RGBA, b == GL_LUMINANCE || b == GL_LUMINANCE_ALPHA, b == GL_INTENSITY};
    int bits = t->w ? 32 : 0;
    switch (p) {
    case GL_COLOR_TABLE_SCALE: memcpy(v, t->scale, 16); return 4;
    case GL_COLOR_TABLE_BIAS: memcpy(v, t->bias, 16); return 4;
    case GL_COLOR_TABLE_FORMAT: v[0] = (float)t->ifmt; return 1;
    case GL_COLOR_TABLE_WIDTH: v[0] = (float)t->w; return 1;
    case GL_COLOR_TABLE_RED_SIZE: v[0] = has[0] ? bits : 0; return 1;
    case GL_COLOR_TABLE_GREEN_SIZE: v[0] = has[1] ? bits : 0; return 1;
    case GL_COLOR_TABLE_BLUE_SIZE: v[0] = has[2] ? bits : 0; return 1;
    case GL_COLOR_TABLE_ALPHA_SIZE: v[0] = has[3] ? bits : 0; return 1;
    case GL_COLOR_TABLE_LUMINANCE_SIZE: v[0] = has[4] ? bits : 0; return 1;
    case GL_COLOR_TABLE_INTENSITY_SIZE: v[0] = has[5] ? bits : 0; return 1;
    }
    return 0;
}
void glGetColorTableParameterfv(GLenum target, GLenum p, GLfloat *v) {
    GLC();
    int proxy, k = ct_index(target, &proxy);
    img_t *s = st(C);
    if (k < 0) GLERR(GL_INVALID_ENUM, );
    if (!s || !v) return;
    if (proxy && (p == GL_COLOR_TABLE_SCALE || p == GL_COLOR_TABLE_BIAS)) GLERR(GL_INVALID_ENUM, );
    if (!ct_param(proxy ? &s->proxy[k] : &s->ct[k], p, v)) GLERR(GL_INVALID_ENUM, );
}
void glGetColorTableParameteriv(GLenum target, GLenum p, GLint *v) {
    float f[4] = {0, 0, 0, 0};
    GLC();
    int proxy, k = ct_index(target, &proxy);
    img_t *s = st(C);
    if (k < 0) GLERR(GL_INVALID_ENUM, );
    if (!s || !v) return;
    if (proxy && (p == GL_COLOR_TABLE_SCALE || p == GL_COLOR_TABLE_BIAS)) GLERR(GL_INVALID_ENUM, );
    int n = ct_param(proxy ? &s->proxy[k] : &s->ct[k], p, f);
    if (!n) GLERR(GL_INVALID_ENUM, );
    for (int i = 0; i < n; i++) v[i] = (GLint)f[i];
}
/* consulta: cada componente indexa a tabela pelo próprio valor */
static void ct_apply(const ctab_t *t, float *img, i64 n) {
    if (!t->w || !t->e) return;
    GLenum b = base_of(t->ifmt);
    int w1 = t->w - 1;
    for (i64 p = 0; p < n; p++) {
        float *c = img + p * 4;
        int ix[4];
        for (int k = 0; k < 4; k++) { float v = cl01(c[k]) * w1; ix[k] = (int)(v + 0.5f); }
        switch (b) {
        case GL_ALPHA: c[3] = t->e[ix[3] * 4 + 3]; break;
        case GL_LUMINANCE: for (int k = 0; k < 3; k++) c[k] = t->e[ix[k] * 4]; break;
        case GL_LUMINANCE_ALPHA: for (int k = 0; k < 3; k++) c[k] = t->e[ix[k] * 4]; c[3] = t->e[ix[3] * 4 + 3]; break;
        case GL_INTENSITY: for (int k = 0; k < 4; k++) c[k] = t->e[ix[k] * 4]; break;
        case GL_RGB: for (int k = 0; k < 3; k++) c[k] = t->e[ix[k] * 4 + k]; break;
        default: for (int k = 0; k < 4; k++) c[k] = t->e[ix[k] * 4 + k]; break;
        }
    }
}

/* ================================================================ convolução */
static int cv_index(GLenum t) { return t == GL_CONVOLUTION_1D ? 0 : t == GL_CONVOLUTION_2D ? 1 : t == GL_SEPARABLE_2D ? 2 : -1; }
static void cv_store(conv_t *c, float *dst, const float *rgba, int n) {
    for (int i = 0; i < n; i++) {
        float v[4];
        for (int k = 0; k < 4; k++) v[k] = rgba[i * 4 + k] * c->scale[k] + c->bias[k];
        from_rgba(base_of(c->ifmt), v, dst + i * 4);
    }
}
static void cv_define(gl_ctx_t *C, int k, GLenum ifmt, int w, int h, const float *rgba, const float *col) {
    img_t *s = st(C);
    if (!s) return;
    conv_t *c = &s->cv[k];
    c->ifmt = ifmt; c->w = w; c->h = h;
    if (k == 2) {
        float *r = realloc(c->row, (size_t)w * 16 + 16), *cl = realloc(c->col, (size_t)h * 16 + 16);
        if (r) c->row = r;
        if (cl) c->col = cl;
        if (!r || !cl) GLERR(GL_OUT_OF_MEMORY, );
        cv_store(c, c->row, rgba, w);
        cv_store(c, c->col, col, h);
        return;
    }
    float *e = realloc(c->e, (size_t)w * h * 16 + 16);
    if (!e) GLERR(GL_OUT_OF_MEMORY, );
    c->e = e;
    cv_store(c, c->e, rgba, w * h);
}
void glConvolutionFilter1D(GLenum target, GLenum ifmt, GLsizei w, GLenum f, GLenum ty, const void *image) {
    GLC();
    if (target != GL_CONVOLUTION_1D || !base_of(ifmt) || !fmt_ok(f)) GLERR(GL_INVALID_ENUM, );
    if (w < 0 || w > CONV_MAX) GLERR(GL_INVALID_VALUE, );
    float *rgba = unpack(C, w ? w : 1, 1, f, ty, image);
    if (!rgba) return;
    cv_define(C, 0, ifmt, w, 1, rgba, 0);
    free(rgba);
}
void glConvolutionFilter2D(GLenum target, GLenum ifmt, GLsizei w, GLsizei h, GLenum f, GLenum ty, const void *image) {
    GLC();
    if (target != GL_CONVOLUTION_2D || !base_of(ifmt) || !fmt_ok(f)) GLERR(GL_INVALID_ENUM, );
    if (w < 0 || h < 0 || w > CONV_MAX || h > CONV_MAX) GLERR(GL_INVALID_VALUE, );
    float *rgba = unpack(C, w ? w : 1, h ? h : 1, f, ty, image);
    if (!rgba) return;
    cv_define(C, 1, ifmt, w, h, rgba, 0);
    free(rgba);
}
void glSeparableFilter2D(GLenum target, GLenum ifmt, GLsizei w, GLsizei h, GLenum f, GLenum ty, const void *row, const void *column) {
    GLC();
    if (target != GL_SEPARABLE_2D || !base_of(ifmt) || !fmt_ok(f)) GLERR(GL_INVALID_ENUM, );
    if (w < 0 || h < 0 || w > CONV_MAX || h > CONV_MAX) GLERR(GL_INVALID_VALUE, );
    float *r = unpack(C, w ? w : 1, 1, f, ty, row), *c = r ? unpack(C, h ? h : 1, 1, f, ty, column) : 0;
    if (r && c) cv_define(C, 2, ifmt, w, h, r, c);
    free(r); free(c);
}
void glCopyConvolutionFilter1D(GLenum target, GLenum ifmt, GLint x, GLint y, GLsizei w) {
    GLC();
    if (target != GL_CONVOLUTION_1D || !base_of(ifmt)) GLERR(GL_INVALID_ENUM, );
    if (w < 0 || w > CONV_MAX) GLERR(GL_INVALID_VALUE, );
    float *rgba = read_fb(C, x, y, w ? w : 1, 1);
    if (!rgba) return;
    cv_define(C, 0, ifmt, w, 1, rgba, 0);
    free(rgba);
}
void glCopyConvolutionFilter2D(GLenum target, GLenum ifmt, GLint x, GLint y, GLsizei w, GLsizei h) {
    GLC();
    if (target != GL_CONVOLUTION_2D || !base_of(ifmt)) GLERR(GL_INVALID_ENUM, );
    if (w < 0 || h < 0 || w > CONV_MAX || h > CONV_MAX) GLERR(GL_INVALID_VALUE, );
    float *rgba = read_fb(C, x, y, w ? w : 1, h ? h : 1);
    if (!rgba) return;
    cv_define(C, 1, ifmt, w, h, rgba, 0);
    free(rgba);
}
void glConvolutionParameterfv(GLenum target, GLenum p, const GLfloat *v) {
    GLC();
    int k = cv_index(target);
    if (k < 0 || !v) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (!s) return;
    conv_t *c = &s->cv[k];
    switch (p) {
    case GL_CONVOLUTION_BORDER_MODE:
        if (v[0] != GL_REDUCE && v[0] != GL_CONSTANT_BORDER && v[0] != GL_REPLICATE_BORDER) GLERR(GL_INVALID_ENUM, );
        c->mode = (GLenum)v[0]; return;
    case GL_CONVOLUTION_BORDER_COLOR: memcpy(c->border, v, 16); return;
    case GL_CONVOLUTION_FILTER_SCALE: memcpy(c->scale, v, 16); return;
    case GL_CONVOLUTION_FILTER_BIAS: memcpy(c->bias, v, 16); return;
    }
    GLERR(GL_INVALID_ENUM, );
}
void glConvolutionParameteriv(GLenum target, GLenum p, const GLint *v) {
    if (!v) return;
    /* a cor da borda inteira é normalizada; os outros valores passam direto */
    float f[4];
    for (int i = 0; i < 4; i++) f[i] = p == GL_CONVOLUTION_BORDER_COLOR ? (float)(v[i] / 2147483647.0) : (float)v[i];
    if (p == GL_CONVOLUTION_BORDER_MODE) { f[0] = (float)v[0]; f[1] = f[2] = f[3] = 0; }
    glConvolutionParameterfv(target, p, f);
}
void glConvolutionParameterf(GLenum target, GLenum p, GLfloat v) {
    GLC();
    if (p != GL_CONVOLUTION_BORDER_MODE) GLERR(GL_INVALID_ENUM, );
    float f[4] = {v, 0, 0, 0};
    glConvolutionParameterfv(target, p, f);
}
void glConvolutionParameteri(GLenum target, GLenum p, GLint v) { glConvolutionParameterf(target, p, (float)v); }
static int cv_param(conv_t *c, GLenum p, float *v) {
    switch (p) {
    case GL_CONVOLUTION_BORDER_MODE: v[0] = (float)c->mode; return 1;
    case GL_CONVOLUTION_BORDER_COLOR: memcpy(v, c->border, 16); return 4;
    case GL_CONVOLUTION_FILTER_SCALE: memcpy(v, c->scale, 16); return 4;
    case GL_CONVOLUTION_FILTER_BIAS: memcpy(v, c->bias, 16); return 4;
    case GL_CONVOLUTION_FORMAT: v[0] = (float)c->ifmt; return 1;
    case GL_CONVOLUTION_WIDTH: v[0] = (float)c->w; return 1;
    case GL_CONVOLUTION_HEIGHT: v[0] = (float)c->h; return 1;
    case GL_MAX_CONVOLUTION_WIDTH: v[0] = CONV_MAX; return 1;
    case GL_MAX_CONVOLUTION_HEIGHT: v[0] = CONV_MAX; return 1;
    }
    return 0;
}
void glGetConvolutionParameterfv(GLenum target, GLenum p, GLfloat *v) {
    GLC();
    int k = cv_index(target);
    img_t *s = st(C);
    if (k < 0) GLERR(GL_INVALID_ENUM, );
    if (!s || !v) return;
    if (k == 0 && p == GL_CONVOLUTION_HEIGHT) GLERR(GL_INVALID_ENUM, );
    if (!cv_param(&s->cv[k], p, v)) GLERR(GL_INVALID_ENUM, );
}
void glGetConvolutionParameteriv(GLenum target, GLenum p, GLint *v) {
    GLC();
    int k = cv_index(target);
    img_t *s = st(C);
    float f[4];
    if (k < 0) GLERR(GL_INVALID_ENUM, );
    if (!s || !v) return;
    if (k == 0 && p == GL_CONVOLUTION_HEIGHT) GLERR(GL_INVALID_ENUM, );
    int n = cv_param(&s->cv[k], p, f);
    if (!n) GLERR(GL_INVALID_ENUM, );
    for (int i = 0; i < n; i++) v[i] = p == GL_CONVOLUTION_BORDER_COLOR ? (GLint)(f[i] * 2147483647.0) : (GLint)f[i];
}
void glGetConvolutionFilter(GLenum target, GLenum f, GLenum ty, void *image) {
    GLC();
    int k = cv_index(target);
    if (k < 0 || k == 2 || !fmt_ok(f)) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (!s) return;
    conv_t *c = &s->cv[k];
    if (!c->e || !c->w || !c->h) return;
    float *o = malloc((size_t)c->w * c->h * 16);
    if (!o) GLERR(GL_OUT_OF_MEMORY, );
    for (int i = 0; i < c->w * c->h; i++) to_rgba(base_of(c->ifmt), c->e + i * 4, o + i * 4);
    pack(C, o, c->w, c->h, f, ty, image);
    free(o);
}
void glGetSeparableFilter(GLenum target, GLenum f, GLenum ty, void *row, void *column, void *span) {
    GLC();
    (void)span;
    if (target != GL_SEPARABLE_2D || !fmt_ok(f)) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (!s) return;
    conv_t *c = &s->cv[2];
    if (!c->row || !c->col) return;
    int n = c->w > c->h ? c->w : c->h;
    float *o = malloc((size_t)(n ? n : 1) * 16);
    if (!o) GLERR(GL_OUT_OF_MEMORY, );
    for (int i = 0; i < c->w; i++) to_rgba(base_of(c->ifmt), c->row + i * 4, o + i * 4);
    if (c->w) pack(C, o, c->w, 1, f, ty, row);
    for (int i = 0; i < c->h; i++) to_rgba(base_of(c->ifmt), c->col + i * 4, o + i * 4);
    if (c->h) pack(C, o, c->h, 1, f, ty, column);
    free(o);
}
/* produto do pixel pela entrada do filtro conforme o formato base; *mask: componentes que o filtro afeta */
static void cv_mul(GLenum b, const float *px, const float *fe, float *acc) {
    switch (b) {
    case GL_ALPHA: acc[3] += px[3] * fe[3]; return;
    case GL_LUMINANCE: for (int k = 0; k < 3; k++) acc[k] += px[k] * fe[0]; return;
    case GL_LUMINANCE_ALPHA: for (int k = 0; k < 3; k++) acc[k] += px[k] * fe[0]; acc[3] += px[3] * fe[3]; return;
    case GL_INTENSITY: for (int k = 0; k < 4; k++) acc[k] += px[k] * fe[0]; return;
    case GL_RGB: for (int k = 0; k < 3; k++) acc[k] += px[k] * fe[k]; return;
    }
    for (int k = 0; k < 4; k++) acc[k] += px[k] * fe[k];
}
static void cv_mask(GLenum b, int *m) {
    m[0] = m[1] = m[2] = b != GL_ALPHA;
    m[3] = b == GL_ALPHA || b == GL_LUMINANCE_ALPHA || b == GL_INTENSITY || b == GL_RGBA;
}
/* pixel de origem com a regra de borda; 0 se fora (REDUCE não chega aqui fora da imagem) */
static const float *src_px(const conv_t *c, const float *img, int w, int h, int x, int y) {
    if (x >= 0 && y >= 0 && x < w && y < h) return img + ((i64)y * w + x) * 4;
    if (c->mode == GL_REPLICATE_BORDER) { x = x < 0 ? 0 : x >= w ? w - 1 : x; y = y < 0 ? 0 : y >= h ? h - 1 : y; return img + ((i64)y * w + x) * 4; }
    return c->border;
}
/* imagem 2D (dims = 2) ou 1D (dims = 1, h = 1); devolve a nova imagem e o tamanho */
static float *cv_apply(const conv_t *c, int sep, const float *img, int w, int h, int dims, int *ow, int *oh) {
    int fw = c->w, fh = dims == 2 ? c->h : 1;
    if (!fw || !fh) { *ow = w; *oh = h; return 0; }
    int reduce = c->mode == GL_REDUCE;
    int W = reduce ? w - fw + 1 : w, H = reduce ? h - fh + 1 : h;
    if (W < 0) W = 0;
    if (H < 0) H = 0;
    float *o = malloc((size_t)(W ? W : 1) * (H ? H : 1) * 16);
    if (!o) return 0;
    GLenum b = base_of(c->ifmt);
    int m[4];
    cv_mask(b, m);
    int cx = reduce ? 0 : fw / 2, cy = reduce ? 0 : fh / 2;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float acc[4] = {0, 0, 0, 0};
            for (int j = 0; j < fh; j++)
                for (int i = 0; i < fw; i++) {
                    const float *p = src_px(c, img, w, h, x + i - cx, y + j - cy);
                    float fe[4];
                    if (sep) for (int k = 0; k < 4; k++) fe[k] = c->row[i * 4 + k] * c->col[j * 4 + k];
                    else memcpy(fe, c->e + ((i64)j * fw + i) * 4, 16);
                    cv_mul(b, p, fe, acc);
                }
            /* componentes fora do filtro: o pixel correspondente ao centro */
            const float *ctr = src_px(c, img, w, h, x + (reduce ? fw / 2 : 0), y + (reduce ? fh / 2 : 0));
            float *d = o + ((i64)y * W + x) * 4;
            for (int k = 0; k < 4; k++) d[k] = m[k] ? acc[k] : ctr[k];
        }
    *ow = W; *oh = H;
    return o;
}

/* ================================================================ histograma e minmax */
static int hist_fmt_ok(GLenum f) { GLenum b = base_of(f); return b && b != GL_INTENSITY; }
void glHistogram(GLenum target, GLsizei w, GLenum ifmt, GLboolean sink) {
    GLC();
    if ((target != GL_HISTOGRAM && target != GL_PROXY_HISTOGRAM) || !hist_fmt_ok(ifmt)) GLERR(GL_INVALID_ENUM, );
    if (w < 0 || (w && !pow2(w))) GLERR(GL_INVALID_VALUE, );
    img_t *s = st(C);
    if (!s) return;
    if (target == GL_PROXY_HISTOGRAM) {
        if (w > HIST_MAX) { s->hist_proxy_w = 0; s->hist_proxy_fmt = 0; }
        else { s->hist_proxy_w = w; s->hist_proxy_fmt = ifmt; }
        return;
    }
    if (w > HIST_MAX) GLERR(GL_TABLE_TOO_LARGE, );
    u32 *h = realloc(s->hist, (size_t)(w ? w : 1) * 16);
    if (!h) GLERR(GL_OUT_OF_MEMORY, );
    memset(h, 0, (size_t)(w ? w : 1) * 16);
    s->hist = h; s->hist_w = w; s->hist_fmt = ifmt; s->hist_sink = sink != 0;
}
void glResetHistogram(GLenum target) {
    GLC();
    if (target != GL_HISTOGRAM) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (s && s->hist) memset(s->hist, 0, (size_t)(s->hist_w ? s->hist_w : 1) * 16);
}
/* contagens -> cliente sem normalizar (como índices), na ordem do formato */
static void put_counts(gl_ctx_t *C, const double *vals, int n, GLenum f, GLenum ty, void *dst0) {
    u8 *dst = dst0;
    if (C->b_pack) { if (!C->b_pack->data) GLERR(GL_INVALID_OPERATION, ); dst = C->b_pack->data + (uintptr_t)dst0; }
    if (!dst) return;
    int ord[4], nc = 0;
    switch (f) {
    case GL_RED: ord[nc++] = 0; break;
    case GL_GREEN: ord[nc++] = 1; break;
    case GL_BLUE: ord[nc++] = 2; break;
    case GL_ALPHA: ord[nc++] = 3; break;
    case GL_LUMINANCE: ord[nc++] = 0; break;
    case GL_LUMINANCE_ALPHA: ord[nc++] = 0; ord[nc++] = 3; break;
    case GL_RGB: ord[0] = 0; ord[1] = 1; ord[2] = 2; nc = 3; break;
    case GL_BGR: ord[0] = 2; ord[1] = 1; ord[2] = 0; nc = 3; break;
    case GL_RGBA: ord[0] = 0; ord[1] = 1; ord[2] = 2; ord[3] = 3; nc = 4; break;
    case GL_BGRA: ord[0] = 2; ord[1] = 1; ord[2] = 0; ord[3] = 3; nc = 4; break;
    case GL_ABGR_EXT: ord[0] = 3; ord[1] = 2; ord[2] = 1; ord[3] = 0; nc = 4; break;
    default: GLERR(GL_INVALID_ENUM, );
    }
    for (int i = 0; i < n; i++)
        for (int k = 0; k < nc; k++) {
            double v = vals[i * 4 + ord[k]];
            i64 e = (i64)i * nc + k;
            switch (ty) {
            case GL_UNSIGNED_BYTE: dst[e] = (u8)(v > 255 ? 255 : v); break;
            case GL_BYTE: dst[e] = (u8)(i8)(v > 127 ? 127 : v); break;
            case GL_UNSIGNED_SHORT: { u16 x = (u16)(v > 65535 ? 65535 : v); memcpy(dst + e * 2, &x, 2); break; }
            case GL_SHORT: { i16 x = (i16)(v > 32767 ? 32767 : v); memcpy(dst + e * 2, &x, 2); break; }
            case GL_UNSIGNED_INT: { u32 x = (u32)(v > 4294967295.0 ? 4294967295.0 : v); memcpy(dst + e * 4, &x, 4); break; }
            case GL_INT: { i32 x = (i32)(v > 2147483647.0 ? 2147483647.0 : v); memcpy(dst + e * 4, &x, 4); break; }
            case GL_FLOAT: { float x = (float)v; memcpy(dst + e * 4, &x, 4); break; }
            default: GLERR(GL_INVALID_ENUM, );
            }
        }
}
void glGetHistogram(GLenum target, GLboolean reset, GLenum f, GLenum ty, void *values) {
    GLC();
    if (target != GL_HISTOGRAM || !fmt_ok(f)) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (!s || !s->hist || !s->hist_w) return;
    double *v = malloc((size_t)s->hist_w * 32);
    if (!v) GLERR(GL_OUT_OF_MEMORY, );
    for (int i = 0; i < s->hist_w * 4; i++) v[i] = s->hist[i];
    put_counts(C, v, s->hist_w, f, ty, values);
    free(v);
    if (reset) memset(s->hist, 0, (size_t)s->hist_w * 16);
}
static int hist_param(img_t *s, int proxy, GLenum p, int *v) {
    GLenum f = proxy ? s->hist_proxy_fmt : s->hist_fmt, b = base_of(f);
    int w = proxy ? s->hist_proxy_w : s->hist_w, bits = w ? 32 : 0;
    switch (p) {
    case GL_HISTOGRAM_WIDTH: *v = w; return 1;
    case GL_HISTOGRAM_FORMAT: *v = (int)f; return 1;
    case GL_HISTOGRAM_RED_SIZE: case GL_HISTOGRAM_GREEN_SIZE: case GL_HISTOGRAM_BLUE_SIZE: *v = b == GL_RGB || b == GL_RGBA ? bits : 0; return 1;
    case GL_HISTOGRAM_ALPHA_SIZE: *v = b == GL_ALPHA || b == GL_LUMINANCE_ALPHA || b == GL_RGBA ? bits : 0; return 1;
    case GL_HISTOGRAM_LUMINANCE_SIZE: *v = b == GL_LUMINANCE || b == GL_LUMINANCE_ALPHA ? bits : 0; return 1;
    case GL_HISTOGRAM_SINK: *v = proxy ? 0 : s->hist_sink; return 1;
    }
    return 0;
}
void glGetHistogramParameteriv(GLenum target, GLenum p, GLint *v) {
    GLC();
    if (target != GL_HISTOGRAM && target != GL_PROXY_HISTOGRAM) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (!s || !v) return;
    int x;
    if (!hist_param(s, target == GL_PROXY_HISTOGRAM, p, &x)) GLERR(GL_INVALID_ENUM, );
    *v = x;
}
void glGetHistogramParameterfv(GLenum target, GLenum p, GLfloat *v) {
    GLint x = 0;
    glGetHistogramParameteriv(target, p, &x);
    if (v) *v = (float)x;
}
void glMinmax(GLenum target, GLenum ifmt, GLboolean sink) {
    GLC();
    if (target != GL_MINMAX || !hist_fmt_ok(ifmt)) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (!s) return;
    s->mm_fmt = ifmt; s->mm_sink = sink != 0;
    for (int i = 0; i < 4; i++) { s->mm[0][i] = 3.402823466e38f; s->mm[1][i] = -3.402823466e38f; }
}
void glResetMinmax(GLenum target) {
    GLC();
    if (target != GL_MINMAX) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (s) for (int i = 0; i < 4; i++) { s->mm[0][i] = 3.402823466e38f; s->mm[1][i] = -3.402823466e38f; }
}
void glGetMinmax(GLenum target, GLboolean reset, GLenum f, GLenum ty, void *values) {
    GLC();
    if (target != GL_MINMAX || !fmt_ok(f)) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (!s) return;
    float o[8], e[8];
    GLenum b = base_of(s->mm_fmt);
    for (int k = 0; k < 2; k++) {
        float c[4];
        memcpy(c, s->mm[k], 16);
        /* luminância guarda o R; componentes fora do formato voltam como na conversão para RGBA */
        if (b == GL_LUMINANCE || b == GL_LUMINANCE_ALPHA) c[1] = c[2] = c[0];
        from_rgba(b, c, e + k * 4);
        to_rgba(b, e + k * 4, o + k * 4);
    }
    /* minmax devolve valores de cor: com tipo inteiro são normalizados como pixels (pack comum) */
    pack(C, o, 2, 1, f, ty, values);
    if (reset) for (int i = 0; i < 4; i++) { s->mm[0][i] = 3.402823466e38f; s->mm[1][i] = -3.402823466e38f; }
}
void glGetMinmaxParameteriv(GLenum target, GLenum p, GLint *v) {
    GLC();
    if (target != GL_MINMAX) GLERR(GL_INVALID_ENUM, );
    img_t *s = st(C);
    if (!s || !v) return;
    if (p == GL_MINMAX_FORMAT) *v = (GLint)s->mm_fmt;
    else if (p == GL_MINMAX_SINK) *v = s->mm_sink;
    else GLERR(GL_INVALID_ENUM, );
}
void glGetMinmaxParameterfv(GLenum target, GLenum p, GLfloat *v) {
    GLint x = 0;
    glGetMinmaxParameteriv(target, p, &x);
    if (v) *v = (float)x;
}

/* ================================================================ glPixelTransfer e glGet do estágio */
int gl_imaging_transfer(gl_ctx_t *C, GLenum p, float v) {
    img_t *s = st(C);
    if (!s) return 0;
    if (p >= GL_POST_CONVOLUTION_RED_SCALE && p <= GL_POST_CONVOLUTION_ALPHA_SCALE) { s->pc_scale[p - GL_POST_CONVOLUTION_RED_SCALE] = v; return 1; }
    if (p >= GL_POST_CONVOLUTION_RED_BIAS && p <= GL_POST_CONVOLUTION_ALPHA_BIAS) { s->pc_bias[p - GL_POST_CONVOLUTION_RED_BIAS] = v; return 1; }
    if (p >= GL_POST_COLOR_MATRIX_RED_SCALE && p <= GL_POST_COLOR_MATRIX_ALPHA_SCALE) { s->pm_scale[p - GL_POST_COLOR_MATRIX_RED_SCALE] = v; return 1; }
    if (p >= GL_POST_COLOR_MATRIX_RED_BIAS && p <= GL_POST_COLOR_MATRIX_ALPHA_BIAS) { s->pm_bias[p - GL_POST_COLOR_MATRIX_RED_BIAS] = v; return 1; }
    return 0;
}
int gl_imaging_get(gl_ctx_t *C, GLenum p, float *v) {
    if (p == GL_MAX_CONVOLUTION_WIDTH || p == GL_MAX_CONVOLUTION_HEIGHT) { *v = CONV_MAX; return 1; }
    if (!(p >= GL_POST_CONVOLUTION_RED_SCALE && p <= GL_POST_CONVOLUTION_ALPHA_BIAS) &&
        !(p >= GL_POST_COLOR_MATRIX_RED_SCALE && p <= GL_POST_COLOR_MATRIX_ALPHA_BIAS)) return 0;
    img_t *s = st(C);
    if (!s) return 0;
    if (p >= GL_POST_CONVOLUTION_RED_SCALE && p <= GL_POST_CONVOLUTION_ALPHA_SCALE) *v = s->pc_scale[p - GL_POST_CONVOLUTION_RED_SCALE];
    else if (p >= GL_POST_CONVOLUTION_RED_BIAS && p <= GL_POST_CONVOLUTION_ALPHA_BIAS) *v = s->pc_bias[p - GL_POST_CONVOLUTION_RED_BIAS];
    else if (p >= GL_POST_COLOR_MATRIX_RED_SCALE && p <= GL_POST_COLOR_MATRIX_ALPHA_SCALE) *v = s->pm_scale[p - GL_POST_COLOR_MATRIX_RED_SCALE];
    else *v = s->pm_bias[p - GL_POST_COLOR_MATRIX_RED_BIAS];
    return 1;
}

/* ================================================================ o estágio */
static int is_ident(const float *m) { for (int i = 0; i < 16; i++) if (m[i] != (i % 5 == 0 ? 1.f : 0.f)) return 0; return 1; }
static int sb_default(const float *s, const float *b) { for (int i = 0; i < 4; i++) if (s[i] != 1 || b[i] != 0) return 0; return 1; }
/* aplica o estágio de imaging a uma imagem RGBA float (w×h; dims 1 ou 2). Pode trocar a imagem e o tamanho.
 * Devolve 0 se o histograma ou o minmax consumiram os pixels (sink). */
int gl_imaging_apply(gl_ctx_t *C, float **pimg, int *pw, int *ph, int dims) {
    img_t *s = C->imaging_state;
    const float *cm = C->colm.s[C->colm.top].m;
    int on_ct = gl_is_on(C, GL_COLOR_TABLE), on_pct = gl_is_on(C, GL_POST_CONVOLUTION_COLOR_TABLE);
    int on_mct = gl_is_on(C, GL_POST_COLOR_MATRIX_COLOR_TABLE), on_hist = gl_is_on(C, GL_HISTOGRAM), on_mm = gl_is_on(C, GL_MINMAX);
    int on_c1 = dims == 1 && gl_is_on(C, GL_CONVOLUTION_1D);
    int on_c2 = dims == 2 && gl_is_on(C, GL_CONVOLUTION_2D), on_sep = dims == 2 && !on_c2 && gl_is_on(C, GL_SEPARABLE_2D);
    if (!s && is_ident(cm)) return 1;
    if (!s) s = st(C);
    if (!s) return 1;
    int conv = on_c1 || on_c2 || on_sep;
    float *img = *pimg;
    i64 n = (i64)*pw * *ph;
    if (on_ct) ct_apply(&s->ct[0], img, n);
    if (conv) {
        int W, H;
        float *o = cv_apply(&s->cv[on_c1 ? 0 : on_c2 ? 1 : 2], on_sep, img, *pw, *ph, dims, &W, &H);
        if (o) { free(img); img = o; *pimg = o; *pw = W; *ph = H; n = (i64)W * H; }
        if (!sb_default(s->pc_scale, s->pc_bias))
            for (i64 p = 0; p < n; p++) for (int k = 0; k < 4; k++) img[p * 4 + k] = img[p * 4 + k] * s->pc_scale[k] + s->pc_bias[k];
    }
    if (on_pct) ct_apply(&s->ct[1], img, n);
    if (!is_ident(cm) || !sb_default(s->pm_scale, s->pm_bias))
        for (i64 p = 0; p < n; p++) {
            float *c = img + p * 4, r[4];
            for (int i = 0; i < 4; i++) r[i] = cm[i] * c[0] + cm[4 + i] * c[1] + cm[8 + i] * c[2] + cm[12 + i] * c[3];
            for (int k = 0; k < 4; k++) c[k] = r[k] * s->pm_scale[k] + s->pm_bias[k];
        }
    if (on_mct) ct_apply(&s->ct[2], img, n);
    if (on_hist && s->hist && s->hist_w) {
        GLenum b = base_of(s->hist_fmt);
        int w1 = s->hist_w - 1;
        for (i64 p = 0; p < n; p++)
            for (int k = 0; k < 4; k++) {
                int use = k < 3 ? (b == GL_RGB || b == GL_RGBA || ((b == GL_LUMINANCE || b == GL_LUMINANCE_ALPHA) && k == 0))
                                : (b == GL_ALPHA || b == GL_LUMINANCE_ALPHA || b == GL_RGBA);
                if (!use) continue;
                int ix = (int)(cl01(img[p * 4 + k]) * w1 + 0.5f);
                s->hist[ix * 4 + k]++;
            }
        if (s->hist_sink) return 0;
    }
    if (on_mm) {
        for (i64 p = 0; p < n; p++)
            for (int k = 0; k < 4; k++) {
                float v = img[p * 4 + k];
                if (v < s->mm[0][k]) s->mm[0][k] = v;
                if (v > s->mm[1][k]) s->mm[1][k] = v;
            }
        if (s->mm_sink) return 0;
    }
    return 1;
}
