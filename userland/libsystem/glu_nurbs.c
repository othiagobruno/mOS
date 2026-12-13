/*
 * mOS libSystem — GLU (OpenGL.framework): NURBS.
 *   gluNewNurbsRenderer, gluNurbsProperty/gluGetNurbsProperty, gluNurbsCallback(+Data/DataEXT/CFM),
 *   gluLoadSamplingMatrices, gluBeginCurve/gluNurbsCurve/gluEndCurve, gluBeginSurface/gluNurbsSurface/gluEndSurface,
 *   gluBeginTrim/gluPwlCurve/gluEndTrim e gluNewNurbsRendererCTX.
 *
 * Avaliação direta (de Boor, Piegl & Tiller A2.1–A2.3) nos pontos de amostragem, sem passar pelos avaliadores do
 * GL: posição (MAP*_VERTEX_3/4, racional em coordenadas homogêneas), normal, cor, índice e coordenadas de textura,
 * cada atributo na mesma fração da sua faixa válida de parâmetro. A normal da superfície sai das derivadas parciais
 * (projetadas, no caso racional) quando GL_AUTO_NORMAL está ligado ou no modo tesselador; uma superfície
 * MAP2_NORMAL tem precedência.
 * Amostragem: GLU_PATH_LENGTH / GLU_OBJECT_PATH_LENGTH (comprimento do polígono de controle na janela ou no objeto
 * dividido por GLU_SAMPLING_TOLERANCE), GLU_PARAMETRIC_ERROR / GLU_OBJECT_PARAMETRIC_ERROR (pela segunda diferença
 * dos pontos de controle) e GLU_DOMAIN_DISTANCE (GLU_U_STEP/GLU_V_STEP por unidade de parâmetro).
 * Saída: modo renderizador (glBegin/glEnd: GL_LINE_STRIP, GL_QUAD_STRIP ou GL_TRIANGLES) ou modo tesselador
 * (GLU_NURBS_TESSELLATOR: callbacks BEGIN/VERTEX/NORMAL/COLOR/TEXTURE_COORD/END, com ou sem dados do usuário).
 * Recorte (trim): os laços em (u, v) viram polilinhas; uma célula da grade fica se o centro tem número de voltas
 * positivo (o laço externo anti-horário, furos horários; laços só horários recortam o domínio inteiro). A borda
 * recortada segue a grade da amostragem, não a curva exata.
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
void *realloc(void *p, size_t n);
void free(void *p);
double sqrt(double), ceil(double), fabs(double);

enum {
    GLU_FILL = 100012, GLU_NURBS_ERROR = 100103,
    GLU_AUTO_LOAD_MATRIX = 100200, GLU_CULLING = 100201, GLU_SAMPLING_TOLERANCE = 100203, GLU_DISPLAY_MODE = 100204,
    GLU_PARAMETRIC_TOLERANCE = 100202, GLU_SAMPLING_METHOD = 100205, GLU_U_STEP = 100206, GLU_V_STEP = 100207,
    GLU_NURBS_MODE = 100160, GLU_NURBS_TESSELLATOR = 100161, GLU_NURBS_RENDERER = 100162,
    GLU_NURBS_BEGIN = 100164, GLU_NURBS_VERTEX, GLU_NURBS_NORMAL, GLU_NURBS_COLOR, GLU_NURBS_TEXTURE_COORD, GLU_NURBS_END,
    GLU_NURBS_BEGIN_DATA, GLU_NURBS_VERTEX_DATA, GLU_NURBS_NORMAL_DATA, GLU_NURBS_COLOR_DATA,
    GLU_NURBS_TEXTURE_COORD_DATA, GLU_NURBS_END_DATA,
    GLU_OBJECT_PARAMETRIC_ERROR = 100208, GLU_OBJECT_PATH_LENGTH = 100209,
    GLU_PATH_LENGTH = 100215, GLU_PARAMETRIC_ERROR = 100216, GLU_DOMAIN_DISTANCE = 100217,
    GLU_MAP1_TRIM_2 = 100210, GLU_MAP1_TRIM_3 = 100211,
    GLU_OUTLINE_POLYGON = 100240, GLU_OUTLINE_PATCH = 100241,
};
/* GLU_NURBS_ERRORn = 100250 + n */
#define NERR(n) (100250 + (n))
#define MAXORDER 24
#define MAXSAMP 1024

typedef struct {
    GLenum type;
    int nk, order, stride, dim;      /* dim: floats por ponto de controle */
    float *knots, *ctl;              /* ctl: n * dim, já sem stride */
    int nu, nv, ordv, nkv;           /* superfícies: nu × nv pontos; knots u e v */
    float *knotsv;
} nspline_t;
typedef struct { float *uv; int n; } nloop_t;   /* polilinha em (u, v) */

typedef struct {
    float tol, ptol, ustep, vstep;
    GLenum method, display, mode;
    int cull, autoload;
    float model[16], proj[16]; int vp[4]; int loaded;
    void *cb[12]; void (*err)(GLenum); void *udata;
    /* curva/superfície em curso */
    int in_curve, in_surface, in_trim;
    nspline_t sp[8]; int nsp;
    nloop_t *loops; int nloops;
    float *trim; int ntrim, captrim;   /* laço em montagem */
} nurbs_t;

static void nerr(nurbs_t *n, int e) { if (n->err) n->err((GLenum)NERR(e)); }

nurbs_t *gluNewNurbsRenderer(void) {
    nurbs_t *n = calloc(1, sizeof *n);
    if (!n) return 0;
    n->tol = 50; n->ptol = 0.5f; n->ustep = n->vstep = 100;
    n->method = GLU_PATH_LENGTH; n->display = GLU_FILL; n->mode = GLU_NURBS_RENDERER;
    n->autoload = 1;
    return n;
}
nurbs_t *gluNewNurbsRendererCTX(void *ctx) { (void)ctx; return gluNewNurbsRenderer(); }
static void sp_free(nspline_t *s) { free(s->knots); free(s->knotsv); free(s->ctl); memset(s, 0, sizeof *s); }
static void reset(nurbs_t *n) {
    for (int i = 0; i < n->nsp; i++) sp_free(&n->sp[i]);
    n->nsp = 0;
    for (int i = 0; i < n->nloops; i++) free(n->loops[i].uv);
    free(n->loops); n->loops = 0; n->nloops = 0;
    free(n->trim); n->trim = 0; n->ntrim = n->captrim = 0;
    n->in_curve = n->in_surface = n->in_trim = 0;
}
void gluDeleteNurbsRenderer(nurbs_t *n) { if (n) { reset(n); free(n); } }

void gluNurbsProperty(nurbs_t *n, GLenum p, GLfloat v) {
    if (!n) return;
    switch (p) {
    case GLU_SAMPLING_TOLERANCE: if (v <= 0) { nerr(n, 26); return; } n->tol = v; return;
    case GLU_PARAMETRIC_TOLERANCE: if (v <= 0) { nerr(n, 26); return; } n->ptol = v; return;
    case GLU_U_STEP: if (v <= 0) { nerr(n, 26); return; } n->ustep = v; return;
    case GLU_V_STEP: if (v <= 0) { nerr(n, 26); return; } n->vstep = v; return;
    case GLU_SAMPLING_METHOD:
        if (v != GLU_PATH_LENGTH && v != GLU_PARAMETRIC_ERROR && v != GLU_DOMAIN_DISTANCE && v != GLU_OBJECT_PATH_LENGTH &&
            v != GLU_OBJECT_PARAMETRIC_ERROR) { nerr(n, 26); return; }
        n->method = (GLenum)v; return;
    case GLU_DISPLAY_MODE:
        if (v != GLU_FILL && v != GLU_OUTLINE_POLYGON && v != GLU_OUTLINE_PATCH) { nerr(n, 26); return; }
        n->display = (GLenum)v; return;
    case GLU_CULLING: n->cull = v != 0; return;
    case GLU_AUTO_LOAD_MATRIX: n->autoload = v != 0; return;
    case GLU_NURBS_MODE:
        if (v != GLU_NURBS_RENDERER && v != GLU_NURBS_TESSELLATOR) { nerr(n, 26); return; }
        n->mode = (GLenum)v; return;
    }
    nerr(n, 26);
}
void gluGetNurbsProperty(nurbs_t *n, GLenum p, GLfloat *v) {
    if (!n || !v) return;
    switch (p) {
    case GLU_SAMPLING_TOLERANCE: *v = n->tol; return;
    case GLU_PARAMETRIC_TOLERANCE: *v = n->ptol; return;
    case GLU_U_STEP: *v = n->ustep; return;
    case GLU_V_STEP: *v = n->vstep; return;
    case GLU_SAMPLING_METHOD: *v = (float)n->method; return;
    case GLU_DISPLAY_MODE: *v = (float)n->display; return;
    case GLU_CULLING: *v = (float)n->cull; return;
    case GLU_AUTO_LOAD_MATRIX: *v = (float)n->autoload; return;
    case GLU_NURBS_MODE: *v = (float)n->mode; return;
    }
    nerr(n, 26);
}
void gluNurbsCallback(nurbs_t *n, GLenum which, void (*fn)(void)) {
    if (!n) return;
    if (which == GLU_NURBS_ERROR) { n->err = (void (*)(GLenum))fn; return; }
    if (which >= GLU_NURBS_BEGIN && which <= GLU_NURBS_END_DATA) n->cb[which - GLU_NURBS_BEGIN] = (void *)fn;
}
void gluNurbsCallbackCFM(nurbs_t *n, GLenum which, void (*fn)(void)) { gluNurbsCallback(n, which, fn); }
void gluNurbsCallbackData(nurbs_t *n, void *d) { if (n) n->udata = d; }
void gluNurbsCallbackDataEXT(nurbs_t *n, void *d) { if (n) n->udata = d; }
void gluLoadSamplingMatrices(nurbs_t *n, const GLfloat *model, const GLfloat *proj, const GLint *vp) {
    if (!n || !model || !proj || !vp) return;
    memcpy(n->model, model, 64); memcpy(n->proj, proj, 64); memcpy(n->vp, vp, 16);
    n->loaded = 1;
}

/* ================================================================ base B-spline */
static int dim_of(GLenum t) {
    switch (t) {
    case GL_MAP1_VERTEX_3: case GL_MAP2_VERTEX_3: case GL_MAP1_NORMAL: case GL_MAP2_NORMAL: case GL_MAP1_TEXTURE_COORD_3:
    case GL_MAP2_TEXTURE_COORD_3: case GLU_MAP1_TRIM_3: return 3;
    case GL_MAP1_VERTEX_4: case GL_MAP2_VERTEX_4: case GL_MAP1_COLOR_4: case GL_MAP2_COLOR_4: case GL_MAP1_TEXTURE_COORD_4:
    case GL_MAP2_TEXTURE_COORD_4: return 4;
    case GL_MAP1_TEXTURE_COORD_2: case GL_MAP2_TEXTURE_COORD_2: case GLU_MAP1_TRIM_2: return 2;
    case GL_MAP1_TEXTURE_COORD_1: case GL_MAP2_TEXTURE_COORD_1: case GL_MAP1_INDEX: case GL_MAP2_INDEX: return 1;
    }
    return 0;
}
static int knots_ok(nurbs_t *n, const float *k, int nk, int order) {
    if (order < 1 || order > MAXORDER) { nerr(n, 1); return 0; }
    if (nk < 2 * order) { nerr(n, 2); return 0; }
    for (int i = 1; i < nk; i++) if (k[i] < k[i - 1]) { nerr(n, 4); return 0; }
    for (int i = 0, run = 1; i + 1 < nk; i++) {
        run = k[i + 1] == k[i] ? run + 1 : 1;
        if (run > order) { nerr(n, 5); return 0; }
    }
    if (!(k[order - 1] < k[nk - order])) { nerr(n, 3); return 0; }
    return 1;
}
static int span_of(const float *U, int ncp, int p, double u) {
    if (u >= U[ncp]) { int s = ncp - 1; while (s > p && U[s] == U[s + 1]) s--; return s; }
    if (u <= U[p]) { int s = p; while (s < ncp - 1 && U[s + 1] <= u) s++; return s; }
    int lo = p, hi = ncp;
    while (hi - lo > 1) { int mid = (lo + hi) / 2; if (u < U[mid]) hi = mid; else lo = mid; }
    return lo;
}
/* funções de base e primeira derivada (A2.3 com n = 1) */
static void basis_d1(const float *U, int span, int p, double u, double *N, double *dN) {
    double ndu[MAXORDER][MAXORDER], left[MAXORDER], right[MAXORDER];
    ndu[0][0] = 1;
    for (int j = 1; j <= p; j++) {
        left[j] = u - U[span + 1 - j]; right[j] = U[span + j] - u;
        double saved = 0;
        for (int r = 0; r < j; r++) {
            ndu[j][r] = right[r + 1] + left[j - r];
            double t = ndu[j][r] ? ndu[r][j - 1] / ndu[j][r] : 0;
            ndu[r][j] = saved + right[r + 1] * t;
            saved = left[j - r] * t;
        }
        ndu[j][j] = saved;
    }
    for (int j = 0; j <= p; j++) N[j] = ndu[j][p];
    if (!dN) return;
    if (p == 0) { dN[0] = 0; return; }
    for (int r = 0; r <= p; r++) {
        double d = 0;
        if (r >= 1) d += ndu[r - 1][p - 1] / (ndu[p][r - 1] ? ndu[p][r - 1] : 1);
        if (r <= p - 1) d -= ndu[r][p - 1] / (ndu[p][r] ? ndu[p][r] : 1);
        dN[r] = d * p;
    }
}
static double lo_of(const float *U, int order) { return U[order - 1]; }
static double hi_of(const float *U, int nk, int order) { return U[nk - order]; }

/* curva: ponto (dim componentes) na fração f da faixa válida */
static void curve_eval(const nspline_t *s, double f, double *out) {
    int p = s->order - 1, ncp = s->nk - s->order;
    double u = lo_of(s->knots, s->order) + f * (hi_of(s->knots, s->nk, s->order) - lo_of(s->knots, s->order));
    int sp = span_of(s->knots, ncp, p, u);
    double N[MAXORDER];
    basis_d1(s->knots, sp, p, u, N, 0);
    for (int c = 0; c < s->dim; c++) out[c] = 0;
    for (int i = 0; i <= p; i++) for (int c = 0; c < s->dim; c++) out[c] += N[i] * s->ctl[(sp - p + i) * s->dim + c];
}
/* superfície: ponto e derivadas parciais (homogêneas) nas frações (fu, fv) */
static void surf_eval(const nspline_t *s, double fu, double fv, double *P, double *Pu, double *Pv) {
    int pu = s->order - 1, pv = s->ordv - 1;
    double u = lo_of(s->knots, s->order) + fu * (hi_of(s->knots, s->nk, s->order) - lo_of(s->knots, s->order));
    double v = lo_of(s->knotsv, s->ordv) + fv * (hi_of(s->knotsv, s->nkv, s->ordv) - lo_of(s->knotsv, s->ordv));
    int su = span_of(s->knots, s->nu, pu, u), sv = span_of(s->knotsv, s->nv, pv, v);
    double Nu[MAXORDER], dNu[MAXORDER], Nv[MAXORDER], dNv[MAXORDER];
    basis_d1(s->knots, su, pu, u, Nu, dNu);
    basis_d1(s->knotsv, sv, pv, v, Nv, dNv);
    for (int c = 0; c < s->dim; c++) { P[c] = 0; if (Pu) Pu[c] = 0; if (Pv) Pv[c] = 0; }
    for (int i = 0; i <= pu; i++)
        for (int j = 0; j <= pv; j++) {
            const float *q = s->ctl + ((i64)(su - pu + i) * s->nv + (sv - pv + j)) * s->dim;
            for (int c = 0; c < s->dim; c++) {
                P[c] += Nu[i] * Nv[j] * q[c];
                if (Pu) Pu[c] += dNu[i] * Nv[j] * q[c];
                if (Pv) Pv[c] += Nu[i] * dNv[j] * q[c];
            }
        }
}

/* ================================================================ amostragem */
static void mats(nurbs_t *n, double *m, double *pr, int *vp) {
    if (n->autoload || !n->loaded) {
        glGetDoublev(GL_MODELVIEW_MATRIX, m); glGetDoublev(GL_PROJECTION_MATRIX, pr); glGetIntegerv(GL_VIEWPORT, vp);
    } else {
        for (int i = 0; i < 16; i++) { m[i] = n->model[i]; pr[i] = n->proj[i]; }
        for (int i = 0; i < 4; i++) vp[i] = n->vp[i];
    }
}
/* ponto de controle -> janela (ou objeto, sem projeção); devolve clip em c4 */
static void proj_pt(const double *m, const double *pr, const int *vp, const float *q, int dim, int screen, double *o, double *c4) {
    double x[4] = {q[0], dim > 1 ? q[1] : 0, dim > 2 ? q[2] : 0, dim > 3 ? q[3] : 1}, e[4], c[4];
    if (!screen) { double w = x[3] ? x[3] : 1; o[0] = x[0] / w; o[1] = x[1] / w; o[2] = x[2] / w; return; }
    for (int i = 0; i < 4; i++) e[i] = m[i] * x[0] + m[4 + i] * x[1] + m[8 + i] * x[2] + m[12 + i] * x[3];
    for (int i = 0; i < 4; i++) c[i] = pr[i] * e[0] + pr[4 + i] * e[1] + pr[8 + i] * e[2] + pr[12 + i] * e[3];
    if (c4) for (int i = 0; i < 4; i++) c4[i] = c[i];
    double w = c[3] ? c[3] : 1e-9;
    o[0] = vp[0] + (c[0] / w + 1) * vp[2] / 2; o[1] = vp[1] + (c[1] / w + 1) * vp[3] / 2; o[2] = 0;
}
static double dist3(const double *a, const double *b) { double x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return sqrt(x * x + y * y + z * z); }
/* número de segmentos de uma fileira de pontos de controle (cnt pontos, passo step em floats) */
static int samples_row(nurbs_t *n, const float *ctl, int cnt, int step, int dim, int order, int nspans, const double *m, const double *pr, const int *vp) {
    int screen = n->method == GLU_PATH_LENGTH || n->method == GLU_PARAMETRIC_ERROR;
    double prev[3], cur[3], pp[3], len = 0, d2 = 0;
    for (int i = 0; i < cnt; i++) {
        proj_pt(m, pr, vp, ctl + (i64)i * step, dim, screen, cur, 0);
        if (i) len += dist3(prev, cur);
        if (i >= 2) {
            double x = cur[0] - 2 * prev[0] + pp[0], y = cur[1] - 2 * prev[1] + pp[1], z = cur[2] - 2 * prev[2] + pp[2];
            double v = sqrt(x * x + y * y + z * z);
            if (v > d2) d2 = v;
        }
        if (i) memcpy(pp, prev, sizeof pp);
        memcpy(prev, cur, sizeof prev);
    }
    double r;
    if (n->method == GLU_PATH_LENGTH || n->method == GLU_OBJECT_PATH_LENGTH) r = ceil(len / n->tol);
    else {
        int p = order - 1;
        double per = p >= 2 ? ceil(sqrt(p * (p - 1) * d2 / (8 * n->ptol))) : 1;
        r = per * (nspans > 0 ? nspans : 1);
    }
    return r < 1 ? 1 : r > MAXSAMP ? MAXSAMP : (int)r;
}
static int nspans_of(const float *U, int nk, int order) {
    int c = 0;
    for (int i = order - 1; i < nk - order; i++) if (U[i + 1] > U[i]) c++;
    return c;
}
static int clampi(double r) { return r < 1 ? 1 : r > MAXSAMP ? MAXSAMP : (int)ceil(r); }

/* ================================================================ saída */
typedef void (*cb1_t)(void *, void *);
typedef void (*cb0_t)(void *);
static void out_begin(nurbs_t *n, GLenum mode) {
    if (n->mode == GLU_NURBS_RENDERER) { glBegin(mode); return; }
    if (n->cb[GLU_NURBS_BEGIN_DATA - GLU_NURBS_BEGIN]) ((void (*)(GLenum, void *))n->cb[GLU_NURBS_BEGIN_DATA - GLU_NURBS_BEGIN])(mode, n->udata);
    else if (n->cb[0]) ((void (*)(GLenum))n->cb[0])(mode);
}
static void out_end(nurbs_t *n) {
    if (n->mode == GLU_NURBS_RENDERER) { glEnd(); return; }
    if (n->cb[GLU_NURBS_END_DATA - GLU_NURBS_BEGIN]) ((cb0_t)n->cb[GLU_NURBS_END_DATA - GLU_NURBS_BEGIN])(n->udata);
    else if (n->cb[GLU_NURBS_END - GLU_NURBS_BEGIN]) ((void (*)(void))n->cb[GLU_NURBS_END - GLU_NURBS_BEGIN])();
}
static void out_attr(nurbs_t *n, int which, float *v) {
    int i = which - GLU_NURBS_BEGIN, id = which + 6 - GLU_NURBS_BEGIN;
    if (n->cb[id]) ((cb1_t)n->cb[id])(v, n->udata);
    else if (n->cb[i]) ((void (*)(float *))n->cb[i])(v);
}
/* um vértice com atributos já avaliados (has: bit 0 normal, 1 cor, 2 textura, 3 índice) */
typedef struct { double pos[4]; int pdim; double nrm[3], col[4], tc[4], idx; int tcn, has; } nvtx_t;
static void out_vtx(nurbs_t *n, const nvtx_t *v) {
    if (n->mode == GLU_NURBS_RENDERER) {
        if (v->has & 2) glColor4d(v->col[0], v->col[1], v->col[2], v->col[3]);
        if (v->has & 8) glIndexd(v->idx);
        if (v->has & 1) glNormal3d(v->nrm[0], v->nrm[1], v->nrm[2]);
        if (v->has & 4) {
            if (v->tcn == 1) glTexCoord1d(v->tc[0]);
            else if (v->tcn == 2) glTexCoord2d(v->tc[0], v->tc[1]);
            else if (v->tcn == 3) glTexCoord3d(v->tc[0], v->tc[1], v->tc[2]);
            else glTexCoord4d(v->tc[0], v->tc[1], v->tc[2], v->tc[3]);
        }
        if (v->pdim == 4) glVertex4d(v->pos[0], v->pos[1], v->pos[2], v->pos[3]);
        else glVertex3d(v->pos[0], v->pos[1], v->pos[2]);
        return;
    }
    float f[4];
    if (v->has & 2) { for (int i = 0; i < 4; i++) f[i] = (float)v->col[i]; out_attr(n, GLU_NURBS_COLOR, f); }
    if (v->has & 1) { for (int i = 0; i < 3; i++) f[i] = (float)v->nrm[i]; out_attr(n, GLU_NURBS_NORMAL, f); }
    if (v->has & 4) { for (int i = 0; i < 4; i++) f[i] = (float)v->tc[i]; out_attr(n, GLU_NURBS_TEXTURE_COORD, f); }
    double w = v->pdim == 4 && v->pos[3] ? v->pos[3] : 1;
    for (int i = 0; i < 3; i++) f[i] = (float)(v->pos[i] / w);
    f[3] = 1;
    out_attr(n, GLU_NURBS_VERTEX, f);
}
static const nspline_t *find(const nurbs_t *n, int surf, int want) {
    for (int i = 0; i < n->nsp; i++) {
        GLenum t = n->sp[i].type;
        int base = surf ? GL_MAP2_COLOR_4 : GL_MAP1_COLOR_4;
        int k = (int)t - base;   /* 0 cor, 1 índice, 2 normal, 3-6 texcoord, 7-8 vértice */
        if (k < 0 || k > 8) continue;
        if (want == 0 && (k == 7 || k == 8)) return &n->sp[i];
        if (want == 1 && k == 2) return &n->sp[i];
        if (want == 2 && k == 0) return &n->sp[i];
        if (want == 3 && k >= 3 && k <= 6) return &n->sp[i];
        if (want == 4 && k == 1) return &n->sp[i];
    }
    return 0;
}
static void norm3(double *v) { double l = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); if (l > 0) for (int i = 0; i < 3; i++) v[i] /= l; }

/* ================================================================ curvas */
void gluBeginCurve(nurbs_t *n) {
    if (!n) return;
    if (n->in_curve) { nerr(n, 6); return; }
    n->in_curve = 1; n->nsp = 0;
}
static int add_spline(nurbs_t *n, GLint nk, const GLfloat *knots, GLint stride, const GLfloat *ctl, GLint order, GLenum type, int ncp_sec, GLint stride2, const GLfloat *knots2, GLint nk2, GLint order2) {
    int dim = dim_of(type);
    if (!dim) { nerr(n, 35); return 0; }
    if (!knots || !ctl) { nerr(n, 36); return 0; }
    if (!knots_ok(n, knots, nk, order)) return 0;
    if (knots2 && !knots_ok(n, knots2, nk2, order2)) return 0;
    if (stride < 0 || stride2 < 0) { nerr(n, 34); return 0; }
    if (n->nsp >= 8) { nerr(n, 8); return 0; }
    nspline_t *s = &n->sp[n->nsp];
    memset(s, 0, sizeof *s);
    s->type = type; s->nk = nk; s->order = order; s->dim = dim; s->stride = stride;
    int ncp = nk - order, ncp2 = knots2 ? nk2 - order2 : 1;
    (void)ncp_sec;
    s->knots = malloc((size_t)nk * 4);
    s->ctl = malloc((size_t)ncp * ncp2 * dim * 4);
    if (knots2) s->knotsv = malloc((size_t)nk2 * 4);
    if (!s->knots || !s->ctl || (knots2 && !s->knotsv)) { sp_free(s); return 0; }
    memcpy(s->knots, knots, (size_t)nk * 4);
    if (knots2) { memcpy(s->knotsv, knots2, (size_t)nk2 * 4); s->nkv = nk2; s->ordv = order2; }
    s->nu = ncp; s->nv = ncp2;
    for (int i = 0; i < ncp; i++)
        for (int j = 0; j < ncp2; j++)
            memcpy(s->ctl + ((i64)i * ncp2 + j) * dim, ctl + (i64)i * stride + (i64)j * stride2, (size_t)dim * 4);
    n->nsp++;
    return 1;
}
static void trim_add_pts(nurbs_t *n, const float *uv, int cnt) {
    if (n->ntrim + cnt > n->captrim) {
        int c = (n->ntrim + cnt) * 2;
        float *t = realloc(n->trim, (size_t)c * 8);
        if (!t) return;
        n->trim = t; n->captrim = c;
    }
    for (int i = 0; i < cnt; i++) {
        if (n->ntrim && n->trim[2 * n->ntrim - 2] == uv[2 * i] && n->trim[2 * n->ntrim - 1] == uv[2 * i + 1]) continue;
        n->trim[2 * n->ntrim] = uv[2 * i]; n->trim[2 * n->ntrim + 1] = uv[2 * i + 1]; n->ntrim++;
    }
}
void gluNurbsCurve(nurbs_t *n, GLint nk, GLfloat *knots, GLint stride, GLfloat *ctl, GLint order, GLenum type) {
    if (!n) return;
    if (n->in_trim) {
        if (type != GLU_MAP1_TRIM_2 && type != GLU_MAP1_TRIM_3) { nerr(n, 14); return; }
        int dim = type == GLU_MAP1_TRIM_2 ? 2 : 3;
        if (!knots || !ctl) { nerr(n, 36); return; }
        if (!knots_ok(n, knots, nk, order)) return;
        nspline_t s = {0};
        s.type = type; s.nk = nk; s.order = order; s.dim = dim; s.knots = knots;
        int ncp = nk - order;
        float *c = malloc((size_t)ncp * dim * 4);
        if (!c) return;
        for (int i = 0; i < ncp; i++) memcpy(c + i * dim, ctl + (i64)i * stride, (size_t)dim * 4);
        s.ctl = c;
        int segs = clampi(nspans_of(knots, nk, order) * 16.0);
        float *uv = malloc((size_t)(segs + 1) * 8);
        if (uv) {
            for (int i = 0; i <= segs; i++) {
                double o[4];
                curve_eval(&s, (double)i / segs, o);
                double w = dim == 3 && o[2] ? o[2] : 1;
                uv[2 * i] = (float)(o[0] / w); uv[2 * i + 1] = (float)(o[1] / w);
            }
            trim_add_pts(n, uv, segs + 1);
            free(uv);
        }
        free(c);
        return;
    }
    if (!n->in_curve) { nerr(n, 7); return; }
    if (type < GL_MAP1_COLOR_4 || type > GL_MAP1_VERTEX_4) { nerr(n, 35); return; }
    add_spline(n, nk, knots, stride, ctl, order, type, 0, 0, 0, 0, 0);
}
void gluEndCurve(nurbs_t *n) {
    if (!n) return;
    if (!n->in_curve) { nerr(n, 7); return; }
    const nspline_t *pos = find(n, 0, 0);
    if (!pos) { nerr(n, 8); reset(n); return; }
    double m[16], pr[16]; int vp[4];
    mats(n, m, pr, vp);
    if (n->cull) {
        int out[6] = {0};
        for (int i = 0; i < pos->nu; i++) {
            double o[3], c[4];
            proj_pt(m, pr, vp, pos->ctl + i * pos->dim, pos->dim, 1, o, c);
            for (int k = 0; k < 3; k++) { if (c[k] < -c[3]) out[2 * k]++; if (c[k] > c[3]) out[2 * k + 1]++; }
        }
        for (int k = 0; k < 6; k++) if (out[k] == pos->nu) { reset(n); return; }
    }
    int segs = n->method == GLU_DOMAIN_DISTANCE
                   ? clampi(n->ustep * (hi_of(pos->knots, pos->nk, pos->order) - lo_of(pos->knots, pos->order)))
                   : samples_row(n, pos->ctl, pos->nu, pos->dim, pos->dim, pos->order, nspans_of(pos->knots, pos->nk, pos->order), m, pr, vp);
    const nspline_t *nr = find(n, 0, 1), *co = find(n, 0, 2), *tc = find(n, 0, 3), *ix = find(n, 0, 4);
    out_begin(n, GL_LINE_STRIP);
    for (int i = 0; i <= segs; i++) {
        double f = (double)i / segs;
        nvtx_t v = {0};
        curve_eval(pos, f, v.pos);
        v.pdim = pos->dim;
        if (nr) { curve_eval(nr, f, v.nrm); v.has |= 1; }
        if (co) { curve_eval(co, f, v.col); v.has |= 2; }
        if (tc) { curve_eval(tc, f, v.tc); v.tcn = tc->dim; v.has |= 4; }
        if (ix) { curve_eval(ix, f, &v.idx); v.has |= 8; }
        out_vtx(n, &v);
    }
    out_end(n);
    reset(n);
}

/* ================================================================ superfícies e recorte */
void gluBeginSurface(nurbs_t *n) {
    if (!n) return;
    if (n->in_surface) { nerr(n, 27); return; }
    reset(n);
    n->in_surface = 1;
}
void gluNurbsSurface(nurbs_t *n, GLint snk, GLfloat *sk, GLint tnk, GLfloat *tk, GLint sstride, GLint tstride, GLfloat *ctl, GLint sorder, GLint torder, GLenum type) {
    if (!n) return;
    if (!n->in_surface) { nerr(n, 13); return; }
    if (type < GL_MAP2_COLOR_4 || type > GL_MAP2_VERTEX_4) { nerr(n, 35); return; }
    add_spline(n, snk, sk, sstride, ctl, sorder, type, 1, tstride, tk, tnk, torder);
}
void gluBeginTrim(nurbs_t *n) {
    if (!n) return;
    if (!n->in_surface) { nerr(n, 15); return; }
    if (n->in_trim) { nerr(n, 16); return; }
    n->in_trim = 1; n->ntrim = 0;
}
void gluPwlCurve(nurbs_t *n, GLint count, GLfloat *data, GLint stride, GLenum type) {
    if (!n) return;
    if (!n->in_trim) { nerr(n, 19); return; }
    if (type != GLU_MAP1_TRIM_2 && type != GLU_MAP1_TRIM_3) { nerr(n, 14); return; }
    if (count < 0) { nerr(n, 33); return; }
    if (stride < 0) { nerr(n, 34); return; }
    if (!data) { nerr(n, 36); return; }
    float uv[2];
    for (int i = 0; i < count; i++) {
        const float *q = data + (i64)i * stride;
        float w = type == GLU_MAP1_TRIM_3 && q[2] ? q[2] : 1;
        uv[0] = q[0] / w; uv[1] = q[1] / w;
        trim_add_pts(n, uv, 1);
    }
}
void gluEndTrim(nurbs_t *n) {
    if (!n) return;
    if (!n->in_trim) { nerr(n, 17); return; }
    n->in_trim = 0;
    if (n->ntrim < 3) { nerr(n, 18); n->ntrim = 0; return; }
    nloop_t *l = realloc(n->loops, (size_t)(n->nloops + 1) * sizeof *l);
    if (!l) return;
    n->loops = l;
    l[n->nloops].uv = malloc((size_t)n->ntrim * 8);
    if (!l[n->nloops].uv) return;
    memcpy(l[n->nloops].uv, n->trim, (size_t)n->ntrim * 8);
    l[n->nloops].n = n->ntrim;
    n->nloops++;
    n->ntrim = 0;
}
/* número de voltas do ponto em relação aos laços (orientados) */
static int winding(const nurbs_t *n, double u, double v, int implicit_outer) {
    int w = implicit_outer;
    for (int k = 0; k < n->nloops; k++) {
        const float *p = n->loops[k].uv;
        int c = n->loops[k].n;
        for (int i = 0; i < c; i++) {
            double x0 = p[2 * i], y0 = p[2 * i + 1], x1 = p[2 * ((i + 1) % c)], y1 = p[2 * ((i + 1) % c) + 1];
            double cr = (x1 - x0) * (v - y0) - (u - x0) * (y1 - y0);
            if (y0 <= v) { if (y1 > v && cr > 0) w++; }
            else if (y1 <= v && cr < 0) w--;
        }
    }
    return w;
}
static double loops_area(const nurbs_t *n) {
    double a = 0;
    for (int k = 0; k < n->nloops; k++) {
        const float *p = n->loops[k].uv;
        int c = n->loops[k].n;
        for (int i = 0; i < c; i++) a += (double)p[2 * i] * p[2 * ((i + 1) % c) + 1] - (double)p[2 * ((i + 1) % c)] * p[2 * i + 1];
    }
    return a / 2;
}
static void surf_vtx(nurbs_t *n, const nspline_t *pos, const nspline_t *nr, const nspline_t *co, const nspline_t *tc, const nspline_t *ix,
                     int autonorm, double fu, double fv, nvtx_t *v) {
    double Pu[4], Pv[4];
    memset(v, 0, sizeof *v);
    surf_eval(pos, fu, fv, v->pos, autonorm ? Pu : 0, autonorm ? Pv : 0);
    v->pdim = pos->dim;
    if (nr) { double a[4]; surf_eval(nr, fu, fv, a, 0, 0); for (int i = 0; i < 3; i++) v->nrm[i] = a[i]; v->has |= 1; }
    else if (autonorm) {
        double su[3], sv[3];
        if (pos->dim == 4 && v->pos[3]) {
            double w = v->pos[3];
            for (int i = 0; i < 3; i++) { su[i] = (Pu[i] - Pu[3] * v->pos[i] / w) / w; sv[i] = (Pv[i] - Pv[3] * v->pos[i] / w) / w; }
        } else for (int i = 0; i < 3; i++) { su[i] = Pu[i]; sv[i] = Pv[i]; }
        v->nrm[0] = su[1] * sv[2] - su[2] * sv[1]; v->nrm[1] = su[2] * sv[0] - su[0] * sv[2]; v->nrm[2] = su[0] * sv[1] - su[1] * sv[0];
        norm3(v->nrm);
        v->has |= 1;
    }
    if (co) { double a[4]; surf_eval(co, fu, fv, a, 0, 0); memcpy(v->col, a, sizeof v->col); v->has |= 2; }
    if (tc) { double a[4] = {0, 0, 0, 1}; surf_eval(tc, fu, fv, a, 0, 0); memcpy(v->tc, a, sizeof v->tc); v->tcn = tc->dim; v->has |= 4; }
    if (ix) { double a[4]; surf_eval(ix, fu, fv, a, 0, 0); v->idx = a[0]; v->has |= 8; }
    (void)n;
}
void gluEndSurface(nurbs_t *n) {
    if (!n) return;
    if (n->in_trim) { nerr(n, 12); n->in_trim = 0; }
    if (!n->in_surface) { nerr(n, 13); return; }
    const nspline_t *pos = find(n, 1, 0);
    if (!pos) { nerr(n, 8); reset(n); return; }
    double m[16], pr[16]; int vp[4];
    mats(n, m, pr, vp);
    if (n->cull) {
        int out[6] = {0}, tot = pos->nu * pos->nv;
        for (int i = 0; i < tot; i++) {
            double o[3], c[4];
            proj_pt(m, pr, vp, pos->ctl + (i64)i * pos->dim, pos->dim, 1, o, c);
            for (int k = 0; k < 3; k++) { if (c[k] < -c[3]) out[2 * k]++; if (c[k] > c[3]) out[2 * k + 1]++; }
        }
        for (int k = 0; k < 6; k++) if (out[k] == tot) { reset(n); return; }
    }
    double u0 = lo_of(pos->knots, pos->order), u1 = hi_of(pos->knots, pos->nk, pos->order);
    double v0 = lo_of(pos->knotsv, pos->ordv), v1 = hi_of(pos->knotsv, pos->nkv, pos->ordv);
    int su = 1, sv = 1;
    if (n->method == GLU_DOMAIN_DISTANCE) { su = clampi(n->ustep * (u1 - u0)); sv = clampi(n->vstep * (v1 - v0)); }
    else {
        for (int j = 0; j < pos->nv; j++) {
            int r = samples_row(n, pos->ctl + (i64)j * pos->dim, pos->nu, pos->nv * pos->dim, pos->dim, pos->order, nspans_of(pos->knots, pos->nk, pos->order), m, pr, vp);
            if (r > su) su = r;
        }
        for (int i = 0; i < pos->nu; i++) {
            int r = samples_row(n, pos->ctl + (i64)i * pos->nv * pos->dim, pos->nv, pos->dim, pos->dim, pos->ordv, nspans_of(pos->knotsv, pos->nkv, pos->ordv), m, pr, vp);
            if (r > sv) sv = r;
        }
    }
    if ((i64)su * sv > 256 * 1024) { while ((i64)su * sv > 256 * 1024) { su = su > 1 ? su / 2 : 1; sv = sv > 1 ? sv / 2 : 1; } }
    const nspline_t *nr = find(n, 1, 1), *co = find(n, 1, 2), *tc = find(n, 1, 3), *ix = find(n, 1, 4);
    int autonorm = n->mode == GLU_NURBS_TESSELLATOR || glIsEnabled(GL_AUTO_NORMAL);
    int trimmed = n->nloops > 0, outer = trimmed && loops_area(n) < 0;
    nvtx_t a, b;
#define FU(i) ((double)(i) / su)
#define FV(j) ((double)(j) / sv)
#define UV_IN(i, j) (!trimmed || winding(n, u0 + ((i) + 0.5) / su * (u1 - u0), v0 + ((j) + 0.5) / sv * (v1 - v0), outer) > 0)
    if (n->display == GLU_FILL) {
        if (!trimmed) {
            for (int j = 0; j < sv; j++) {
                out_begin(n, n->mode == GLU_NURBS_RENDERER ? GL_QUAD_STRIP : GL_TRIANGLE_STRIP);
                for (int i = 0; i <= su; i++) {
                    surf_vtx(n, pos, nr, co, tc, ix, autonorm, FU(i), FV(j + 1), &a); out_vtx(n, &a);
                    surf_vtx(n, pos, nr, co, tc, ix, autonorm, FU(i), FV(j), &b); out_vtx(n, &b);
                }
                out_end(n);
            }
        } else {
            out_begin(n, GL_TRIANGLES);
            for (int j = 0; j < sv; j++)
                for (int i = 0; i < su; i++) {
                    if (!UV_IN(i, j)) continue;
                    nvtx_t c, d;
                    surf_vtx(n, pos, nr, co, tc, ix, autonorm, FU(i), FV(j), &a);
                    surf_vtx(n, pos, nr, co, tc, ix, autonorm, FU(i + 1), FV(j), &b);
                    surf_vtx(n, pos, nr, co, tc, ix, autonorm, FU(i + 1), FV(j + 1), &c);
                    surf_vtx(n, pos, nr, co, tc, ix, autonorm, FU(i), FV(j + 1), &d);
                    out_vtx(n, &a); out_vtx(n, &b); out_vtx(n, &c);
                    out_vtx(n, &a); out_vtx(n, &c); out_vtx(n, &d);
                }
            out_end(n);
        }
    } else if (n->display == GLU_OUTLINE_POLYGON) {
        /* as linhas da grade: arestas de células mantidas */
        out_begin(n, GL_LINES);
        for (int j = 0; j <= sv; j++)
            for (int i = 0; i < su; i++) {
                if (trimmed && !((j < sv && UV_IN(i, j)) || (j > 0 && UV_IN(i, j - 1)))) continue;
                surf_vtx(n, pos, nr, co, tc, ix, autonorm, FU(i), FV(j), &a); out_vtx(n, &a);
                surf_vtx(n, pos, nr, co, tc, ix, autonorm, FU(i + 1), FV(j), &b); out_vtx(n, &b);
            }
        for (int i = 0; i <= su; i++)
            for (int j = 0; j < sv; j++) {
                if (trimmed && !((i < su && UV_IN(i, j)) || (i > 0 && UV_IN(i - 1, j)))) continue;
                surf_vtx(n, pos, nr, co, tc, ix, autonorm, FU(i), FV(j), &a); out_vtx(n, &a);
                surf_vtx(n, pos, nr, co, tc, ix, autonorm, FU(i), FV(j + 1), &b); out_vtx(n, &b);
            }
        out_end(n);
    } else {
        /* GLU_OUTLINE_PATCH: a borda do domínio, ou os laços de recorte levados à superfície */
        if (!trimmed) {
            int len[4] = {su, sv, su, sv};
            for (int e = 0; e < 4; e++) {
                out_begin(n, GL_LINE_STRIP);
                for (int k = 0; k <= len[e]; k++) {
                    double fu = e == 0 ? FU(k) : e == 1 ? 1 : e == 2 ? 1 - FU(k) : 0;
                    double fv = e == 0 ? 0 : e == 1 ? FV(k) : e == 2 ? 1 : 1 - FV(k);
                    surf_vtx(n, pos, nr, co, tc, ix, autonorm, fu, fv, &a); out_vtx(n, &a);
                }
                out_end(n);
            }
        } else
            for (int k = 0; k < n->nloops; k++) {
                out_begin(n, GL_LINE_LOOP);
                for (int i = 0; i < n->loops[k].n; i++) {
                    double fu = (n->loops[k].uv[2 * i] - u0) / (u1 - u0), fv = (n->loops[k].uv[2 * i + 1] - v0) / (v1 - v0);
                    fu = fu < 0 ? 0 : fu > 1 ? 1 : fu; fv = fv < 0 ? 0 : fv > 1 ? 1 : fv;
                    surf_vtx(n, pos, nr, co, tc, ix, autonorm, fu, fv, &a); out_vtx(n, &a);
                }
                out_end(n);
            }
    }
#undef FU
#undef FV
#undef UV_IN
    reset(n);
}
