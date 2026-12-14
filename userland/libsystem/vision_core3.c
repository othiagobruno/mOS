/* mOS — mais algoritmos de Vision sem aprendizado de máquina (ver vision_core3.h). Código original do mOS (MIT). */
#include "vision_core3.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
double sin(double), atan2(double, double);   /* o math.h do kshim não declara */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

int vc_translation(const uint8_t *ref, const uint8_t *tgt, int w, int h, int *dx, int *dy);   /* vision_core2.c */

/* ---------------------------------------------------------------- redução */
uint8_t *vc_downscale(const uint8_t *y, int w, int h, int maxdim, int *ow, int *oh) {
    int m = w > h ? w : h, f = 1;
    while (m / f > maxdim) f++;
    int nw = w / f, nh = h / f;
    if (nw < 1) nw = 1;
    if (nh < 1) nh = 1;
    uint8_t *d = malloc((size_t)nw * nh);
    if (!d) return 0;
    for (int j = 0; j < nh; j++)
        for (int i = 0; i < nw; i++) {
            unsigned s = 0, n = 0;
            for (int yy = j * f; yy < j * f + f && yy < h; yy++)
                for (int xx = i * f; xx < i * f + f && xx < w; xx++) { s += y[yy * w + xx]; n++; }
            d[j * nw + i] = (uint8_t)(n ? (s + n / 2) / n : 0);
        }
    *ow = nw; *oh = nh;
    return d;
}

/* ---------------------------------------------------------------- menor círculo envolvente (Welzl) */
typedef struct { double x, y, r; } circ_t;
static int dentro(circ_t c, double x, double y) { double dx = x - c.x, dy = y - c.y; return dx * dx + dy * dy <= c.r * c.r * (1 + 1e-9) + 1e-12; }
static circ_t de2(double ax, double ay, double bx, double by) {
    circ_t c = {(ax + bx) / 2, (ay + by) / 2, 0};
    c.r = sqrt((ax - c.x) * (ax - c.x) + (ay - c.y) * (ay - c.y));
    return c;
}
static circ_t de3(double ax, double ay, double bx, double by, double cx, double cy) {
    double d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
    if (fabs(d) < 1e-14) {                                         /* colineares: o par mais distante */
        circ_t p = de2(ax, ay, bx, by), q = de2(ax, ay, cx, cy), r = de2(bx, by, cx, cy);
        circ_t m = p.r > q.r ? p : q;
        return m.r > r.r ? m : r;
    }
    double a2 = ax * ax + ay * ay, b2 = bx * bx + by * by, c2 = cx * cx + cy * cy;
    circ_t c = {(a2 * (by - cy) + b2 * (cy - ay) + c2 * (ay - by)) / d, (a2 * (cx - bx) + b2 * (ax - cx) + c2 * (bx - ax)) / d, 0};
    c.r = sqrt((ax - c.x) * (ax - c.x) + (ay - c.y) * (ay - c.y));
    return c;
}
int vc_min_circle(const float *xy, int n, double *cx, double *cy, double *r) {
    if (n <= 0) return -1;
    int *ord = malloc(sizeof(int) * (size_t)n);
    if (!ord) return -1;
    for (int i = 0; i < n; i++) ord[i] = i;
    unsigned s = 0x9E3779B9u;                                      /* embaralhamento fixo: resultado reproduzível */
    for (int i = n - 1; i > 0; i--) { s = s * 1664525u + 1013904223u; int j = (int)(s % (unsigned)(i + 1)), t = ord[i]; ord[i] = ord[j]; ord[j] = t; }
#define PX(k) ((double)xy[2 * ord[k]])
#define PY(k) ((double)xy[2 * ord[k] + 1])
    circ_t c = {PX(0), PY(0), 0};
    for (int i = 1; i < n; i++) {
        if (dentro(c, PX(i), PY(i))) continue;
        c = (circ_t){PX(i), PY(i), 0};
        for (int j = 0; j < i; j++) {
            if (dentro(c, PX(j), PY(j))) continue;
            c = de2(PX(i), PY(i), PX(j), PY(j));
            for (int k = 0; k < j; k++)
                if (!dentro(c, PX(k), PY(k))) c = de3(PX(i), PY(i), PX(j), PY(j), PX(k), PY(k));
        }
    }
#undef PX
#undef PY
    free(ord);
    *cx = c.x; *cy = c.y; *r = c.r;
    return 0;
}

/* ---------------------------------------------------------------- horizonte (Hough restrito) */
#define HZ_MAXDEG 30
#define HZ_STEP 0.25
float vc_horizon(const uint8_t *y0, int w0, int h0, double *angle) {
    int w, h;
    uint8_t *y = vc_downscale(y0, w0, h0, 256, &w, &h);
    if (!y) return -1;
    if (w < 16 || h < 16) { free(y); return -1; }
    float *mag = calloc((size_t)w * h, sizeof(float)), *ang = calloc((size_t)w * h, sizeof(float));
    int nt = (int)(2 * HZ_MAXDEG / HZ_STEP) + 1, diag = (int)sqrt((double)w * w + (double)h * h) + 2, nr = 2 * diag + 1;
    float *acc = calloc((size_t)nt * nr, sizeof(float));
    if (!mag || !ang || !acc) { free(y); free(mag); free(ang); free(acc); return -1; }
    float maxm = 0;
    for (int j = 1; j < h - 1; j++)
        for (int i = 1; i < w - 1; i++) {
#define P(dx, dy) ((int)y[(j + (dy)) * w + i + (dx)])
            int gx = P(1, -1) + 2 * P(1, 0) + P(1, 1) - P(-1, -1) - 2 * P(-1, 0) - P(-1, 1);
            int gy = P(-1, 1) + 2 * P(0, 1) + P(1, 1) - P(-1, -1) - 2 * P(0, -1) - P(1, -1);
#undef P
            float m = (float)sqrt((double)gx * gx + (double)gy * gy);
            mag[j * w + i] = m;
            /* a reta da borda é perpendicular ao gradiente: ângulo da reta = ângulo do gradiente - 90° (y para baixo) */
            double a = atan2((double)gy, (double)gx) * 180.0 / M_PI - 90.0;
            while (a > 90) a -= 180;
            while (a <= -90) a += 180;
            ang[j * w + i] = (float)a;
            if (m > maxm) maxm = m;
        }
    float thr = maxm * 0.2f;
    if (thr < 40) thr = 40;
    for (int j = 1; j < h - 1; j++)
        for (int i = 1; i < w - 1; i++) {
            float m = mag[j * w + i], a = ang[j * w + i];
            if (m < thr || a < -HZ_MAXDEG - 10 || a > HZ_MAXDEG + 10) continue;
            for (int t = 0; t < nt; t++) {
                double th = -HZ_MAXDEG + t * HZ_STEP;
                if (fabs(th - a) > 10) continue;               /* bordas serrilhadas: o gradiente local erra alguns graus */
                double rad = th * M_PI / 180.0;
                /* normal da reta (cos θ, sin θ) girada de 90°: ρ = -x sin θ + y cos θ */
                int rho = (int)floor(-i * sin(rad) + j * cos(rad) + 0.5) + diag;
                if (rho >= 0 && rho < nr) acc[t * nr + rho] += m;
            }
        }
    float best = 0; int bt = -1;
    for (int t = 0; t < nt; t++)
        for (int r = 1; r < nr - 1; r++) {
            float v = acc[t * nr + r - 1] * 0.5f + acc[t * nr + r] + acc[t * nr + r + 1] * 0.5f;
            if (v > best) { best = v; bt = t; }
        }
    /* o pico tem que se destacar das outras retas do mesmo ângulo (ruído e textura votam espalhado) */
    double media = 0;
    if (bt >= 0) {
        double rad = (-HZ_MAXDEG + bt * HZ_STEP) * M_PI / 180.0;
        double faixa = h * cos(rad) + w * fabs(sin(rad));          /* quantos ρ cabem na imagem nesse ângulo */
        for (int r = 0; r < nr; r++) media += acc[bt * nr + r];
        media = media / (faixa > 1 ? faixa : 1) * 2.0;              /* mesma escala do pico suavizado (0.5 + 1 + 0.5) */
    }
    free(y); free(mag); free(ang); free(acc);
    /* exige bordas fortes ao longo de pelo menos um terço da largura */
    float need = (float)w / 3.0f * thr;
    if (bt < 0 || best < need || best < 8 * media) return -1;
    double th = -HZ_MAXDEG + bt * HZ_STEP;
    *angle = -th * M_PI / 180.0;                                    /* y para cima */
    float s = best / (need * 3.0f);
    return s > 1 ? 1 : s;
}

/* ---------------------------------------------------------------- homografia (Lucas-Kanade direto) */
static float *to_f(const uint8_t *y, int n) {
    float *f = malloc(sizeof(float) * (size_t)n);
    if (f) for (int i = 0; i < n; i++) f[i] = y[i];
    return f;
}
static float bil(const float *im, int w, int h, double x, double y, int *ok) {
    if (x < 0 || y < 0 || x > w - 1.001 || y > h - 1.001) { *ok = 0; return 0; }
    int x0 = (int)x, y0 = (int)y;
    double fx = x - x0, fy = y - y0;
    const float *p = im + y0 * w + x0;
    *ok = 1;
    return (float)((p[0] * (1 - fx) + p[1] * fx) * (1 - fy) + (p[w] * (1 - fx) + p[w + 1] * fx) * fy);
}
static int solve(double *A, double *b, int n) {                    /* eliminação de Gauss com pivô parcial; b vira x */
    for (int c = 0; c < n; c++) {
        int p = c;
        for (int r = c + 1; r < n; r++) if (fabs(A[r * n + c]) > fabs(A[p * n + c])) p = r;
        if (fabs(A[p * n + c]) < 1e-15) return -1;
        if (p != c) {
            for (int k = 0; k < n; k++) { double t = A[c * n + k]; A[c * n + k] = A[p * n + k]; A[p * n + k] = t; }
            double t = b[c]; b[c] = b[p]; b[p] = t;
        }
        for (int r = c + 1; r < n; r++) {
            double f = A[r * n + c] / A[c * n + c];
            for (int k = c; k < n; k++) A[r * n + k] -= f * A[c * n + k];
            b[r] -= f * b[c];
        }
    }
    for (int c = n - 1; c >= 0; c--) {
        double s = b[c];
        for (int k = c + 1; k < n; k++) s -= A[c * n + k] * b[k];
        b[c] = s / A[c * n + c];
    }
    return 0;
}
/* refina Hn (coordenadas normalizadas: u = (x - w/2) / s, s = max(w, h) / 2) numa escala */
static void lk_level(const uint8_t *ref8, const uint8_t *tgt8, int w, int h, double *Hn) {
    int n = w * h;
    float *R = to_f(ref8, n), *T = to_f(tgt8, n), *gx = calloc((size_t)n, sizeof(float)), *gy = calloc((size_t)n, sizeof(float));
    if (!R || !T || !gx || !gy) { free(R); free(T); free(gx); free(gy); return; }
    for (int j = 1; j < h - 1; j++)
        for (int i = 1; i < w - 1; i++) {
            gx[j * w + i] = (R[j * w + i + 1] - R[j * w + i - 1]) * 0.5f;
            gy[j * w + i] = (R[(j + 1) * w + i] - R[(j - 1) * w + i]) * 0.5f;
        }
    double s = (w > h ? w : h) / 2.0, cxp = w / 2.0, cyp = h / 2.0;
    int step = n > 40000 ? 2 : 1;
    for (int it = 0; it < 40; it++) {
        double A[64] = {0}, b[8] = {0};
        long used = 0;
        for (int j = 2; j < h - 2; j += step)
            for (int i = 2; i < w - 2; i += step) {
                double u = (i - cxp) / s, v = (j - cyp) / s;
                double d = Hn[6] * u + Hn[7] * v + 1;
                if (fabs(d) < 1e-6) continue;
                double xu = (Hn[0] * u + Hn[1] * v + Hn[2]) / d, yv = (Hn[3] * u + Hn[4] * v + Hn[5]) / d;
                double px = xu * s + cxp, py = yv * s + cyp;
                int ok;
                float rv = bil(R, w, h, px, py, &ok);
                if (!ok) continue;
                float ex = bil(gx, w, h, px, py, &ok), ey = bil(gy, w, h, px, py, &ok);
                double e = rv - T[j * w + i];
                /* d(px)/dh = s * d(xu)/dh; gradiente em pixels */
                double Gx = ex * s, Gy = ey * s;
                double J[8] = {Gx * u / d, Gx * v / d, Gx / d, Gy * u / d, Gy * v / d, Gy / d,
                               -(Gx * xu + Gy * yv) * u / d, -(Gx * xu + Gy * yv) * v / d};
                for (int a = 0; a < 8; a++) {
                    b[a] += J[a] * e;
                    for (int c = a; c < 8; c++) A[a * 8 + c] += J[a] * J[c];
                }
                used++;
            }
        if (used < 64) break;
        for (int a = 0; a < 8; a++) for (int c = 0; c < a; c++) A[a * 8 + c] = A[c * 8 + a];
        double tr = 0;
        for (int a = 0; a < 8; a++) tr += A[a * 9];
        for (int a = 0; a < 8; a++) A[a * 9] += tr * 1e-7 + 1e-12;
        if (solve(A, b, 8)) break;
        double norm = 0;
        for (int a = 0; a < 8; a++) { Hn[a] -= b[a]; norm += b[a] * b[a]; }
        if (norm < 1e-12) break;
    }
    free(R); free(T); free(gx); free(gy);
}
int vc_homography(const uint8_t *ref, const uint8_t *tgt, int w, int h, double H[9]) {
    if (w < 16 || h < 16) return -1;
    int w1, h1, w0, h0, tw, th;
    uint8_t *r1 = vc_downscale(ref, w, h, 256, &w1, &h1), *t1 = vc_downscale(tgt, w, h, 256, &tw, &th);
    uint8_t *r0 = r1 ? vc_downscale(r1, w1, h1, 128, &w0, &h0) : 0, *t0 = t1 ? vc_downscale(t1, tw, th, 128, &tw, &th) : 0;
    if (!r1 || !t1 || !r0 || !t0) { free(r1); free(t1); free(r0); free(t0); return -1; }
    int dx = 0, dy = 0;
    double Hn[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    if (!vc_translation(r0, t0, w0, h0, &dx, &dy)) {
        double s0 = (w0 > h0 ? w0 : h0) / 2.0;
        Hn[2] = dx / s0; Hn[5] = dy / s0;
    }
    lk_level(r0, t0, w0, h0, Hn);
    lk_level(r1, t1, w1, h1, Hn);
    free(r1); free(t1); free(r0); free(t0);
    for (int i = 0; i < 8; i++) if (!(Hn[i] == Hn[i]) || fabs(Hn[i]) > 1e6) return -1;
    /* volta a pixels da imagem inteira: H = N⁻¹ Hn N, N = [1/s 0 -cx/s; 0 1/s -cy/s; 0 0 1] */
    double s = (w > h ? w : h) / 2.0, cx = w / 2.0, cy = h / 2.0;
    double N[9] = {1 / s, 0, -cx / s, 0, 1 / s, -cy / s, 0, 0, 1}, Ni[9] = {s, 0, cx, 0, s, cy, 0, 0, 1}, M[9], R[9];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { M[i * 3 + j] = 0; for (int k = 0; k < 3; k++) M[i * 3 + j] += Hn[i * 3 + k] * N[k * 3 + j]; }
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { R[i * 3 + j] = 0; for (int k = 0; k < 3; k++) R[i * 3 + j] += Ni[i * 3 + k] * M[k * 3 + j]; }
    if (fabs(R[8]) < 1e-12) return -1;
    for (int i = 0; i < 9; i++) H[i] = R[i] / R[8];
    double det = H[0] * (H[4] * H[8] - H[5] * H[7]) - H[1] * (H[3] * H[8] - H[5] * H[6]) + H[2] * (H[3] * H[7] - H[4] * H[6]);
    return det > 1e-3 ? 0 : -1;
}

/* ---------------------------------------------------------------- fluxo óptico (Lucas-Kanade em pirâmide) */
typedef struct { int w, h; float *a, *b; } lvl_t;
static float *half_f(const float *s, int w, int h, int *ow, int *oh) {
    int hw = w / 2, hh = h / 2;
    float *d = malloc(sizeof(float) * (size_t)hw * hh);
    if (!d) return 0;
    for (int y = 0; y < hh; y++) for (int x = 0; x < hw; x++)
        d[y * hw + x] = (s[2 * y * w + 2 * x] + s[2 * y * w + 2 * x + 1] + s[(2 * y + 1) * w + 2 * x] + s[(2 * y + 1) * w + 2 * x + 1]) * 0.25f;
    *ow = hw; *oh = hh;
    return d;
}
static float samp(const float *im, int w, int h, float x, float y) {   /* bilinear com borda repetida */
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > w - 1) x = (float)(w - 1);
    if (y > h - 1) y = (float)(h - 1);
    int x0 = (int)x, y0 = (int)y, x1 = x0 + 1 < w ? x0 + 1 : x0, y1 = y0 + 1 < h ? y0 + 1 : y0;
    float fx = x - x0, fy = y - y0;
    return (im[y0 * w + x0] * (1 - fx) + im[y0 * w + x1] * fx) * (1 - fy) + (im[y1 * w + x0] * (1 - fx) + im[y1 * w + x1] * fx) * fy;
}
/* soma em janela (2r+1)² por imagem integral, no lugar */
static void caixa(float *v, int w, int h, int r, double *ii) {
    for (int y = 0; y <= h; y++) ii[y * (w + 1)] = 0;
    for (int x = 0; x <= w; x++) ii[x] = 0;
    for (int y = 0; y < h; y++) {
        double row = 0;
        for (int x = 0; x < w; x++) { row += v[y * w + x]; ii[(y + 1) * (w + 1) + x + 1] = ii[y * (w + 1) + x + 1] + row; }
    }
    for (int y = 0; y < h; y++) {
        int y0 = y - r < 0 ? 0 : y - r, y1 = y + r + 1 > h ? h : y + r + 1;
        for (int x = 0; x < w; x++) {
            int x0 = x - r < 0 ? 0 : x - r, x1 = x + r + 1 > w ? w : x + r + 1;
            v[y * w + x] = (float)(ii[y1 * (w + 1) + x1] - ii[y0 * (w + 1) + x1] - ii[y1 * (w + 1) + x0] + ii[y0 * (w + 1) + x0]);
        }
    }
}
int vc_optical_flow(const uint8_t *a8, const uint8_t *b8, int w, int h, int passes, float *uv) {
    if (w < 2 || h < 2) return -1;
    if (passes < 1) passes = 1;
    if (passes > 8) passes = 8;
    lvl_t L[6];
    int nl = 0;
    L[0].w = w; L[0].h = h; L[0].a = to_f(a8, w * h); L[0].b = to_f(b8, w * h);
    if (!L[0].a || !L[0].b) { free(L[0].a); free(L[0].b); return -1; }
    nl = 1;
    while (nl < 6 && L[nl - 1].w >= 32 && L[nl - 1].h >= 32) {
        lvl_t *p = &L[nl - 1], *q = &L[nl];
        int ow, oh;
        q->a = half_f(p->a, p->w, p->h, &ow, &oh);
        q->b = half_f(p->b, p->w, p->h, &ow, &oh);
        q->w = ow; q->h = oh;
        if (!q->a || !q->b) { free(q->a); free(q->b); break; }
        nl++;
    }
    float *U = 0, *V = 0;
    int pw = 0, ph = 0, rc = 0;
    for (int l = nl - 1; l >= 0; l--) {
        int lw = L[l].w, lh = L[l].h, n = lw * lh;
        float *nu = calloc((size_t)n, sizeof(float)), *nv = calloc((size_t)n, sizeof(float));
        float *ix = calloc((size_t)n, sizeof(float)), *iy = calloc((size_t)n, sizeof(float));
        float *sxx = malloc(sizeof(float) * (size_t)n), *sxy = malloc(sizeof(float) * (size_t)n), *syy = malloc(sizeof(float) * (size_t)n);
        float *sxt = malloc(sizeof(float) * (size_t)n), *syt = malloc(sizeof(float) * (size_t)n);
        double *ii = malloc(sizeof(double) * (size_t)(lw + 1) * (lh + 1));
        if (!nu || !nv || !ix || !iy || !sxx || !sxy || !syy || !sxt || !syt || !ii) {
            free(nu); free(nv); free(ix); free(iy); free(sxx); free(sxy); free(syy); free(sxt); free(syt); free(ii);
            rc = -1; break;
        }
        if (U) {                                                    /* sobe o fluxo do nível anterior */
            float fx = (float)pw / lw, fy = (float)ph / lh;
            for (int y = 0; y < lh; y++) for (int x = 0; x < lw; x++) {
                nu[y * lw + x] = samp(U, pw, ph, x * fx, y * fy) / fx;
                nv[y * lw + x] = samp(V, pw, ph, x * fx, y * fy) / fy;
            }
            free(U); free(V);
        }
        U = nu; V = nv; pw = lw; ph = lh;
        const float *A = L[l].a, *B = L[l].b;
        for (int y = 0; y < lh; y++) for (int x = 0; x < lw; x++) {
            int xl = x > 0 ? x - 1 : x, xr = x < lw - 1 ? x + 1 : x, yu = y > 0 ? y - 1 : y, yd = y < lh - 1 ? y + 1 : y;
            ix[y * lw + x] = (A[y * lw + xr] - A[y * lw + xl]) / (float)(xr - xl ? xr - xl : 1);
            iy[y * lw + x] = (A[yd * lw + x] - A[yu * lw + x]) / (float)(yd - yu ? yd - yu : 1);
        }
        for (int i = 0; i < n; i++) { sxx[i] = ix[i] * ix[i]; sxy[i] = ix[i] * iy[i]; syy[i] = iy[i] * iy[i]; }
        int r = lw * lh > 4096 ? 3 : 2;
        caixa(sxx, lw, lh, r, ii); caixa(sxy, lw, lh, r, ii); caixa(syy, lw, lh, r, ii);
        for (int it = 0; it < passes; it++) {
            for (int y = 0; y < lh; y++) for (int x = 0; x < lw; x++) {
                int i = y * lw + x;
                float t = samp(B, lw, lh, x + U[i], y + V[i]) - A[i];
                sxt[i] = ix[i] * t; syt[i] = iy[i] * t;
            }
            caixa(sxt, lw, lh, r, ii); caixa(syt, lw, lh, r, ii);
            for (int i = 0; i < n; i++) {
                double det = (double)sxx[i] * syy[i] - (double)sxy[i] * sxy[i], tr = (double)sxx[i] + syy[i];
                if (det <= 1e-6 * (tr * tr) || tr < 1e-3) continue;         /* janela sem textura em duas direções */
                double du = -(syy[i] * sxt[i] - sxy[i] * syt[i]) / det, dv = -(sxx[i] * syt[i] - sxy[i] * sxt[i]) / det;
                if (du > 2) du = 2;
                if (du < -2) du = -2;
                if (dv > 2) dv = 2;
                if (dv < -2) dv = -2;
                U[i] += (float)du; V[i] += (float)dv;
            }
        }
        free(ix); free(iy); free(sxx); free(sxy); free(syy); free(sxt); free(syt); free(ii);
    }
    for (int l = 0; l < nl; l++) { free(L[l].a); free(L[l].b); }
    if (rc || !U) { free(U); free(V); return -1; }
    for (int i = 0; i < w * h; i++) { uv[2 * i] = U[i]; uv[2 * i + 1] = V[i]; }
    free(U); free(V);
    return 0;
}
