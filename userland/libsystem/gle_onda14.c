/*
 * mOS libSystem — GLE (as extrusões do GLUT.framework, tube.h/tube_gc.h): um contorno 2D varrido ao longo de um
 * caminho 3D. Dois caminhos de desenho:
 *  - polilinha (gleExtrusion, gleTwistExtrusion, gleSuperExtrusion, glePolyCylinder, glePolyCone): o primeiro e o
 *    último ponto só dão a inclinação das tampas, os segmentos vão do ponto 1 ao penúltimo; o "up" é projetado no
 *    plano perpendicular a cada segmento (eixo y do contorno, x = y × direção). As junções seguem o estilo:
 *    TUBE_JN_RAW (cada segmento por si, extremos perpendiculares), TUBE_JN_ANGLE (o contorno projetado no plano
 *    bissetor, junção em esquadria), TUBE_JN_CUT (extremos perpendiculares e o vão fechado por uma faixa reta, o
 *    chanfro) e TUBE_JN_ROUND (o vão preenchido girando o contorno em torno da junção, em passos proporcionais ao
 *    ângulo e ao número de fatias). TUBE_JN_CAP fecha as pontas com o contorno; TUBE_CONTOUR_CLOSED liga o último
 *    ponto do contorno ao primeiro;
 *  - anéis (gleSpiral, gleLathe, gleHelicoid, gleToroid, gleScrew): o contorno é posto em cada amostra da hélice ou da
 *    reta com o referencial de cada primitiva (na espiral, perpendicular à tangente; no torno, no plano que contém o
 *    eixo z) e os anéis vizinhos são ligados.
 * Normais: TUBE_NORM_FACET usa a normal do contorno por faceta, TUBE_NORM_EDGE por vértice (nas primitivas de anéis,
 * que são lisas ao longo do caminho, TUBE_NORM_PATH_EDGE dá o mesmo); com cont_normal NULL não sai normal.
 * As transformações afins 2×3 (super extrusão, espiral) valem para os pontos e, pela inversa transposta, para as
 * normais. Cor por ponto do caminho (glColor3fv).
 * Textura (gleTextureMode com GLE_TEXTURE_ENABLE): coordenadas planas, cilíndricas ou esféricas do vértice ou da
 * normal, no referencial do contorno (s do contorno, t = comprimento percorrido) ou no do modelo (_MODEL_).
 * O estado fica no gleGC (_gle_gc), criado na primeira chamada como no GLE: estilo TUBE_JN_ANGLE | TUBE_JN_CAP |
 * TUBE_NORM_FACET e 20 fatias (os valores do GLUT do macOS).
 */
#include "glut_onda14.h"

typedef double gleDouble;
typedef double gleAffine[2][3];
typedef float gleColor[3];
typedef double gleTwoVec[2];
typedef double gleVector[3];

#define TUBE_JN_RAW 0x1
#define TUBE_JN_ANGLE 0x2
#define TUBE_JN_CUT 0x3
#define TUBE_JN_ROUND 0x4
#define TUBE_JN_MASK 0xf
#define TUBE_JN_CAP 0x10
#define TUBE_NORM_FACET 0x100
#define TUBE_NORM_EDGE 0x200
#define TUBE_NORM_PATH_EDGE 0x400
#define TUBE_NORM_MASK 0xf00
#define TUBE_CONTOUR_CLOSED 0x1000
#define GLE_TEXTURE_ENABLE 0x10000
#define GLE_TEXTURE_STYLE_MASK 0xff

typedef struct {
    void (*bgn_gen_texture)(int, double);
    void (*n3f_gen_texture)(float *);
    void (*n3d_gen_texture)(double *);
    void (*v3f_gen_texture)(float *, int, int);
    void (*v3d_gen_texture)(double *, int, int);
    void (*end_gen_texture)(void);
    int join_style;
    int ncp;
    gleTwoVec *contour;
    gleTwoVec *cont_normal;
    gleDouble *up;
    int npoints;
    gleVector *point_array;
    gleColor *color_array;
    gleAffine *xform_array;
    int num_vert;
    int segment_number;
    double segment_length;
    double accum_seg_len;
    double prev_x;
    double prev_y;
    void (*save_bgn_gen_texture)(int, double);
    void (*save_n3f_gen_texture)(float *);
    void (*save_n3d_gen_texture)(double *);
    void (*save_v3f_gen_texture)(float *, int, int);
    void (*save_v3d_gen_texture)(double *, int, int);
    void (*save_end_gen_texture)(void);
} gleGC;

gleGC *_gle_gc;
static int g_fatias = 20;
static int g_tex_modo;

gleGC *gleCreateGC(void) {
    gleGC *g = calloc(1, sizeof *g);
    if (g) g->join_style = TUBE_JN_ANGLE | TUBE_JN_CAP | TUBE_NORM_FACET;
    return g;
}
static gleGC *gc(void) {
    if (!_gle_gc) _gle_gc = gleCreateGC();
    return _gle_gc;
}
int gleGetJoinStyle(void) { gleGC *g = gc(); return g ? g->join_style : 0; }
void gleSetJoinStyle(int style) { gleGC *g = gc(); if (g) g->join_style = style; }
int gleGetNumSlices(void) { return g_fatias; }
void gleSetNumSlices(int slices) { if (slices > 0) g_fatias = slices; }
void gleTextureMode(int mode) { g_tex_modo = mode; }

/* ---- vetores */
static double vdot(const double *a, const double *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void vcross(const double *a, const double *b, double *o) {
    double x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
    o[0] = x; o[1] = y; o[2] = z;
}
static double vnorm(double *v) {
    double l = sqrt(vdot(v, v));
    if (l > 1e-300) { v[0] /= l; v[1] /= l; v[2] /= l; }
    return l;
}
static void vperp(const double *d, double *o) {                 /* um vetor unitário qualquer perpendicular a d */
    double a[3] = {0, 0, 0};
    int k = fabs(d[0]) < fabs(d[1]) ? (fabs(d[0]) < fabs(d[2]) ? 0 : 2) : (fabs(d[1]) < fabs(d[2]) ? 1 : 2);
    a[k] = 1;
    vcross(d, a, o);
    vnorm(o);
}
/* gira v em torno do eixo unitário ax pelo ângulo ang (Rodrigues) */
static void vrot(const double *v, const double *ax, double ang, double *o) {
    double c = cos(ang), s = sin(ang), k[3], d = vdot(ax, v);
    vcross(ax, v, k);
    for (int i = 0; i < 3; i++) o[i] = v[i] * c + k[i] * s + ax[i] * d * (1 - c);
}

/* ---- transformação afim 2×3 do contorno e a das normais (inversa transposta do bloco 2×2) */
static void afim_ponto(const gleAffine m, double x, double y, double *o) {
    if (!m) { o[0] = x; o[1] = y; return; }
    o[0] = m[0][0] * x + m[0][1] * y + m[0][2];
    o[1] = m[1][0] * x + m[1][1] * y + m[1][2];
}
static void afim_normal(const gleAffine m, double x, double y, double *o) {
    if (!m) { o[0] = x; o[1] = y; return; }
    double a = m[0][0], b = m[0][1], c = m[1][0], d = m[1][1], det = a * d - b * c;
    if (fabs(det) < 1e-300) { o[0] = x; o[1] = y; return; }
    /* (M^-1)^T = 1/det [d -c; -b a] */
    o[0] = (d * x - c * y) / det;
    o[1] = (-b * x + a * y) / det;
    double l = sqrt(o[0] * o[0] + o[1] * o[1]);
    if (l > 0) { o[0] /= l; o[1] /= l; }
}

/* ---- um anel: os pontos 3D do contorno numa posição do caminho, com as normais e o que a textura precisa */
typedef struct {
    double *p, *n;          /* ncp × 3 */
    double *c, *cn;         /* ncp × 2: contorno e normal 2D já transformados */
    double comp;            /* comprimento percorrido até aqui */
    const float *cor;
} anel_t;
static int anel_alocar(anel_t *a, int ncp) {
    a->p = calloc((size_t)ncp * 10, sizeof(double));
    if (!a->p) return 0;
    a->n = a->p + 3 * ncp;
    a->c = a->n + 3 * ncp;
    a->cn = a->c + 2 * ncp;
    a->cor = 0;
    a->comp = 0;
    return 1;
}
static void anel_copiar(anel_t *d, const anel_t *s, int ncp) {
    memcpy(d->p, s->p, (size_t)ncp * 10 * sizeof(double));
    d->comp = s->comp;
    d->cor = s->cor;
}
/* monta o anel com o referencial (X, Y) na origem O; se m (normal do plano de corte) vier, projeta os pontos ao
 * longo de dir até esse plano (junção em esquadria) */
static void anel_montar(anel_t *a, int ncp, const gleTwoVec *ct, const gleTwoVec *cn, const gleAffine xf,
                        const double *O, const double *X, const double *Y, const double *dir, const double *m) {
    for (int j = 0; j < ncp; j++) {
        double q2[2], n2[2] = {0, 0};
        afim_ponto(xf, ct[j][0], ct[j][1], q2);
        if (cn) afim_normal(xf, cn[j][0], cn[j][1], n2);
        double *p = a->p + 3 * j, *n = a->n + 3 * j;
        for (int k = 0; k < 3; k++) {
            p[k] = O[k] + q2[0] * X[k] + q2[1] * Y[k];
            n[k] = n2[0] * X[k] + n2[1] * Y[k];
        }
        if (m && dir) {
            double den = vdot(dir, m);
            if (fabs(den) > 1e-9) {
                double r[3] = {p[0] - O[0], p[1] - O[1], p[2] - O[2]}, t = -vdot(r, m) / den;
                for (int k = 0; k < 3; k++) p[k] += t * dir[k];
            }
        }
        a->c[2 * j] = q2[0]; a->c[2 * j + 1] = q2[1];
        a->cn[2 * j] = n2[0]; a->cn[2 * j + 1] = n2[1];
    }
}

/* ---- coordenada de textura de um vértice (gleTextureMode) */
static void textura(const anel_t *a, int j) {
    if (!(g_tex_modo & GLE_TEXTURE_ENABLE)) return;
    int estilo = g_tex_modo & GLE_TEXTURE_STYLE_MASK;
    const double *p = a->p + 3 * j, *n = a->n + 3 * j;
    double x, y, z, s = 0, t = 0;
    int normal = !(estilo & 1);                    /* os estilos pares usam a normal */
    int modelo = estilo >= 7;
    if (modelo) { const double *v = normal ? n : p; x = v[0]; y = v[1]; z = v[2]; }
    else { x = normal ? a->cn[2 * j] : a->c[2 * j]; y = normal ? a->cn[2 * j + 1] : a->c[2 * j + 1]; z = a->comp; }
    switch (estilo) {
    case 1: case 2: case 7: case 8:                /* plano */
        s = x; t = modelo ? y : z;
        break;
    case 3: case 4: case 9: case 10:               /* cilíndrico */
        s = (atan2(y, x) + GLUT_PI) / (2 * GLUT_PI); t = z;
        break;
    case 5: case 6: case 11: case 12: {            /* esférico */
        double r = sqrt(x * x + y * y + (modelo ? z * z : 0));
        s = (atan2(y, x) + GLUT_PI) / (2 * GLUT_PI);
        t = modelo ? (r > 0 ? acos(z / r) / GLUT_PI : 0) : (r > 0 ? 0.5 + 0.5 * y / r : 0.5);
        break;
    }
    default: return;
    }
    glTexCoord2d(s, t);
}
static void vertice(const anel_t *a, int j, const double *normal) {
    if (normal) glNormal3dv(normal);
    textura(a, j);
    glVertex3dv(a->p + 3 * j);
}

/* liga dois anéis; estilo de normal e contorno fechado do gc */
static void ligar(const anel_t *a, const anel_t *b, int ncp, int estilo, int tem_normal) {
    int fechado = (estilo & TUBE_CONTOUR_CLOSED) != 0, faceta = (estilo & TUBE_NORM_FACET) != 0;
    int nfac = fechado ? ncp : ncp - 1;
    if (nfac <= 0) return;
    if (faceta || !tem_normal) {
        glBegin(GL_QUADS);
        for (int j = 0; j < nfac; j++) {
            int k = (j + 1) % ncp;
            const double *nf = tem_normal ? a->n + 3 * j : 0;
            double nb[3];
            if (nf) { memcpy(nb, b->n + 3 * j, sizeof nb); }
            if (a->cor) glColor3fv(a->cor);
            vertice(a, j, nf);
            if (b->cor) glColor3fv(b->cor);
            vertice(b, j, nf ? nb : 0);
            vertice(b, k, nf ? nb : 0);
            if (a->cor) glColor3fv(a->cor);
            vertice(a, k, nf);
        }
        glEnd();
        return;
    }
    glBegin(GL_QUAD_STRIP);
    for (int jj = 0; jj <= nfac; jj++) {
        int j = jj % ncp;
        if (a->cor) glColor3fv(a->cor);
        vertice(a, j, a->n + 3 * j);
        if (b->cor) glColor3fv(b->cor);
        vertice(b, j, b->n + 3 * j);
    }
    glEnd();
}
/* tampa: o contorno como polígono no plano do anel, normal nrm; inverso = ordem invertida (tampa de trás) */
static void tampa(const anel_t *a, int ncp, const double *nrm, int inverso) {
    if (ncp < 3) return;
    if (a->cor) glColor3fv(a->cor);
    glBegin(GL_POLYGON);
    for (int i = 0; i < ncp; i++) vertice(a, inverso ? ncp - 1 - i : i, nrm);
    glEnd();
}
/* ================================================================ caminho poligonal com junções */
static void extrudir(int ncp, const gleTwoVec *ct, const gleTwoVec *cn, const double *up, int npts,
                     const gleVector *pts_in, const gleColor *cores_in, const gleAffine *xf_in) {
    gleGC *g = gc();
    if (!g || ncp < 1 || npts < 4 || !ct || !pts_in) return;
    int estilo = g->join_style, junta = estilo & TUBE_JN_MASK;
    int tem_normal = cn != 0;
    /* tira pontos repetidos seguidos (segmento de comprimento zero não tem direção) */
    int *ix = malloc((size_t)npts * sizeof *ix), n = 0;
    double (*dir)[3] = malloc((size_t)npts * sizeof *dir), (*mit)[3] = malloc((size_t)npts * sizeof *mit);
    anel_t A, B, C;
    int ok = ix && dir && mit && anel_alocar(&A, ncp) && anel_alocar(&B, ncp) && anel_alocar(&C, ncp);
    if (!ok) goto fim;
    for (int i = 0; i < npts; i++) {
        if (n > 0) {
            const double *p = pts_in[ix[n - 1]], *q = pts_in[i];
            double d[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]};
            if (vdot(d, d) < 1e-24) continue;
        }
        ix[n++] = i;
    }
    if (n < 4) goto fim;
    for (int i = 0; i + 1 < n; i++) {
        const double *p = pts_in[ix[i]], *q = pts_in[ix[i + 1]];
        for (int k = 0; k < 3; k++) dir[i][k] = q[k] - p[k];
        vnorm(dir[i]);
    }
    for (int i = 1; i + 1 < n; i++) {                  /* plano bissetor de cada junção */
        for (int k = 0; k < 3; k++) mit[i][k] = dir[i - 1][k] + dir[i][k];
        if (vnorm(mit[i]) < 1e-9) memcpy(mit[i], dir[i], sizeof mit[i]);
    }
    double upv[3] = {0, 1, 0}, Yant[3] = {0, 0, 0}, comp = 0;
    if (up) { upv[0] = up[0]; upv[1] = up[1]; upv[2] = up[2]; }
    int tem_ant = 0;
    for (int s = 1; s + 2 < n; s++) {                  /* segmento do ponto s ao s+1 */
        const double *d = dir[s], *P0 = pts_in[ix[s]], *P1 = pts_in[ix[s + 1]];
        double Y[3], X[3], t = vdot(upv, d);
        for (int k = 0; k < 3; k++) Y[k] = upv[k] - t * d[k];
        if (vnorm(Y) < 1e-9) {
            if (tem_ant) { t = vdot(Yant, d); for (int k = 0; k < 3; k++) Y[k] = Yant[k] - t * d[k]; }
            if (!tem_ant || vnorm(Y) < 1e-9) vperp(d, Y);
        }
        vcross(Y, d, X);
        memcpy(Yant, Y, sizeof Y);
        tem_ant = 1;
        const double *xf0 = xf_in ? &xf_in[ix[s]][0][0] : 0, *xf1 = xf_in ? &xf_in[ix[s + 1]][0][0] : 0;
        int primeiro = s == 1, ultimo = s + 3 == n;
        /* início: esquadria na primeira ponta e no estilo ANGLE; perpendicular nos outros */
        const double *m0 = (primeiro || junta == TUBE_JN_ANGLE) ? mit[s] : 0;
        const double *m1 = (ultimo || junta == TUBE_JN_ANGLE) ? mit[s + 1] : 0;
        anel_montar(&A, ncp, ct, cn, (const double (*)[3])xf0, P0, X, Y, d, m0);
        anel_montar(&B, ncp, ct, cn, (const double (*)[3])xf1, P1, X, Y, d, m1);
        double L = 0;
        for (int k = 0; k < 3; k++) L += (P1[k] - P0[k]) * (P1[k] - P0[k]);
        L = sqrt(L);
        A.comp = comp; B.comp = comp + L;
        A.cor = cores_in ? cores_in[ix[s]] : 0;
        B.cor = cores_in ? cores_in[ix[s + 1]] : 0;
        if (!primeiro && (junta == TUBE_JN_CUT || junta == TUBE_JN_ROUND)) {
            /* o vão entre o fim do segmento anterior (C) e este começo (A): girar o contorno em torno da junção */
            double ax[3], ang;
            vcross(dir[s - 1], d, ax);
            double sn = vnorm(ax), cs = vdot(dir[s - 1], d);
            ang = atan2(sn, cs);
            if (sn > 1e-9 && ang > 1e-6) {
                int passos = junta == TUBE_JN_CUT ? 1 : (int)ceil(ang / (2 * GLUT_PI) * g_fatias);
                if (passos < 1) passos = 1;
                anel_t prev, cur;
                if (anel_alocar(&prev, ncp)) {
                    if (anel_alocar(&cur, ncp)) {
                        anel_copiar(&prev, &C, ncp);
                        for (int q = 1; q <= passos; q++) {
                            if (q == passos) anel_copiar(&cur, &A, ncp);
                            else {
                                double a = ang * q / passos;
                                for (int j = 0; j < ncp; j++) {
                                    double r[3] = {C.p[3 * j] - P0[0], C.p[3 * j + 1] - P0[1], C.p[3 * j + 2] - P0[2]}, o[3];
                                    vrot(r, ax, a, o);
                                    for (int k = 0; k < 3; k++) cur.p[3 * j + k] = P0[k] + o[k];
                                    vrot(C.n + 3 * j, ax, a, cur.n + 3 * j);
                                }
                                memcpy(cur.c, C.c, (size_t)ncp * 4 * sizeof(double));
                                cur.comp = comp;
                                cur.cor = A.cor;
                            }
                            ligar(&prev, &cur, ncp, estilo, tem_normal);
                            anel_copiar(&prev, &cur, ncp);
                        }
                        free(cur.p);
                    }
                    free(prev.p);
                }
            }
        }
        if (primeiro && (estilo & TUBE_JN_CAP)) {
            double nm[3] = {-mit[s][0], -mit[s][1], -mit[s][2]};
            tampa(&A, ncp, tem_normal ? nm : 0, 1);
        }
        ligar(&A, &B, ncp, estilo, tem_normal);
        if (ultimo && (estilo & TUBE_JN_CAP)) tampa(&B, ncp, tem_normal ? mit[s + 1] : 0, 0);
        anel_copiar(&C, &B, ncp);
        comp += L;
    }
fim:
    free(ix); free(dir); free(mit);
    if (ok) { free(A.p); free(B.p); free(C.p); }
}

void gleSuperExtrusion(int ncp, gleDouble contour[][2], gleDouble cont_normal[][2], gleDouble up[3], int npoints,
                       gleDouble point_array[][3], float color_array[][3], gleDouble xform_array[][2][3]) {
    extrudir(ncp, (const gleTwoVec *)contour, (const gleTwoVec *)cont_normal, up, npoints, (const gleVector *)point_array,
             (const gleColor *)color_array, (const gleAffine *)xform_array);
}
void gleExtrusion(int ncp, gleDouble contour[][2], gleDouble cont_normal[][2], gleDouble up[3], int npoints,
                  gleDouble point_array[][3], float color_array[][3]) {
    gleSuperExtrusion(ncp, contour, cont_normal, up, npoints, point_array, color_array, 0);
}
/* torção em graus por ponto: rotação do contorno no próprio plano */
void gleTwistExtrusion(int ncp, gleDouble contour[][2], gleDouble cont_normal[][2], gleDouble up[3], int npoints,
                       gleDouble point_array[][3], float color_array[][3], gleDouble twist_array[]) {
    if (!twist_array) { gleExtrusion(ncp, contour, cont_normal, up, npoints, point_array, color_array); return; }
    if (npoints <= 0) return;
    gleAffine *xf = malloc((size_t)npoints * sizeof *xf);
    if (!xf) return;
    for (int i = 0; i < npoints; i++) {
        double a = twist_array[i] * GLUT_PI / 180, c = cos(a), s = sin(a);
        xf[i][0][0] = c; xf[i][0][1] = -s; xf[i][0][2] = 0;
        xf[i][1][0] = s; xf[i][1][1] = c; xf[i][1][2] = 0;
    }
    gleSuperExtrusion(ncp, contour, cont_normal, up, npoints, point_array, color_array, xf);
    free(xf);
}

/* círculo unitário de g_fatias pontos com as normais radiais */
static int circulo(gleTwoVec **ct, gleTwoVec **cn) {
    int n = g_fatias;
    *ct = malloc((size_t)n * sizeof **ct);
    *cn = malloc((size_t)n * sizeof **cn);
    if (!*ct || !*cn) { free(*ct); free(*cn); return 0; }
    for (int i = 0; i < n; i++) {
        double a = 2 * GLUT_PI * i / n;
        (*ct)[i][0] = (*cn)[i][0] = cos(a);
        (*ct)[i][1] = (*cn)[i][1] = sin(a);
    }
    return n;
}
/* "up" de um tubo redondo: qualquer perpendicular ao primeiro segmento */
static void up_do_tubo(int npoints, gleDouble pts[][3], double *up) {
    up[0] = 0; up[1] = 0; up[2] = 1;
    for (int i = 0; i + 1 < npoints; i++) {
        double d[3] = {pts[i + 1][0] - pts[i][0], pts[i + 1][1] - pts[i][1], pts[i + 1][2] - pts[i][2]};
        if (vnorm(d) > 1e-12) { vperp(d, up); return; }
    }
}
static void tubo_redondo(int npoints, gleDouble pts[][3], float cores[][3], const double *raios, double raio) {
    gleGC *g = gc();
    if (!g || npoints < 4 || !pts) return;
    gleTwoVec *ct, *cn;
    int n = circulo(&ct, &cn);
    if (!n) return;
    gleAffine *xf = malloc((size_t)npoints * sizeof *xf);
    if (!xf) { free(ct); free(cn); return; }
    for (int i = 0; i < npoints; i++) {
        double r = raios ? raios[i] : raio;
        xf[i][0][0] = r; xf[i][0][1] = 0; xf[i][0][2] = 0;
        xf[i][1][0] = 0; xf[i][1][1] = r; xf[i][1][2] = 0;
    }
    double up[3];
    up_do_tubo(npoints, pts, up);
    int salvo = g->join_style;
    g->join_style = (salvo & ~TUBE_NORM_MASK) | TUBE_CONTOUR_CLOSED | TUBE_NORM_EDGE;
    extrudir(n, (const gleTwoVec *)ct, (const gleTwoVec *)cn, up, npoints, (const gleVector *)pts, (const gleColor *)cores, (const gleAffine *)xf);
    g->join_style = salvo;
    free(xf); free(ct); free(cn);
}
void glePolyCylinder(int npoints, gleDouble point_array[][3], float color_array[][3], gleDouble radius) {
    tubo_redondo(npoints, point_array, color_array, 0, radius);
}
void glePolyCone(int npoints, gleDouble point_array[][3], float color_array[][3], gleDouble radius_array[]) {
    if (!radius_array) return;
    tubo_redondo(npoints, point_array, color_array, radius_array, 0);
}

/* ================================================================ anéis: hélices, torno e parafuso */
typedef void (*referencial_fn)(void *ctx, double fr, double *O, double *X, double *Y, double *Z);
static void varrer(int ncp, const gleTwoVec *ct, const gleTwoVec *cn, int namostras, referencial_fn rf, void *ctx,
                   const gleAffine x0, const gleAffine dx, double frac_total, double comp_total) {
    gleGC *g = gc();
    if (!g || ncp < 1 || !ct || namostras < 1) return;
    int estilo = g->join_style, tem_normal = cn != 0;
    anel_t A, B;
    if (!anel_alocar(&A, ncp)) return;
    if (!anel_alocar(&B, ncp)) { free(A.p); return; }
    gleAffine xf;
    double Z0[3] = {0, 0, 1};
    for (int i = 0; i <= namostras; i++) {
        double fr = (double)i / namostras, O[3], X[3], Y[3], Z[3];
        rf(ctx, fr, O, X, Y, Z);
        const double (*m)[3] = 0;
        if (x0) {
            for (int r = 0; r < 2; r++)
                for (int c = 0; c < 3; c++) xf[r][c] = x0[r][c] + (dx ? dx[r][c] * frac_total * fr : 0);
            m = (const double (*)[3])xf;
        }
        anel_t *cur = i ? &B : &A;
        anel_montar(cur, ncp, ct, cn, m, O, X, Y, 0, 0);
        cur->comp = comp_total * fr;
        if (i == 0) {
            memcpy(Z0, Z, sizeof Z0);
            if (estilo & TUBE_JN_CAP) { double nm[3] = {-Z[0], -Z[1], -Z[2]}; tampa(&A, ncp, tem_normal ? nm : 0, 1); }
            continue;
        }
        ligar(&A, &B, ncp, estilo, tem_normal);
        if (i == namostras && (estilo & TUBE_JN_CAP)) tampa(&B, ncp, tem_normal ? Z : 0, 0);
        anel_copiar(&A, &B, ncp);
    }
    (void)Z0;
    free(A.p); free(B.p);
}

/* hélice: raio, altura e ângulo em função da fração percorrida */
typedef struct {
    double r0, drdt, z0, dzdt, th0, sweep;    /* graus; d*dt por volta (360°) */
    double up[3];
    int torno;                                /* 1 = contorno no plano que contém o eixo z */
} helice_t;
static void ponto_helice(const helice_t *h, double fr, double *O, double *T) {
    double th = (h->th0 + h->sweep * fr) * GLUT_PI / 180, voltas = h->sweep * fr / 360;
    double r = h->r0 + h->drdt * voltas, z = h->z0 + h->dzdt * voltas;
    O[0] = r * cos(th); O[1] = r * sin(th); O[2] = z;
    /* derivada em relação ao ângulo (radianos) */
    double drd = h->drdt / (2 * GLUT_PI), dzd = h->dzdt / (2 * GLUT_PI), sg = h->sweep < 0 ? -1 : 1;
    T[0] = sg * (drd * cos(th) - r * sin(th));
    T[1] = sg * (drd * sin(th) + r * cos(th));
    T[2] = sg * dzd;
    if (vnorm(T) < 1e-12) { T[0] = -sin(th) * sg; T[1] = cos(th) * sg; T[2] = 0; }
}
static void ref_helice(void *ctx, double fr, double *O, double *X, double *Y, double *Z) {
    const helice_t *h = ctx;
    double T[3];
    ponto_helice(h, fr, O, T);
    double th = (h->th0 + h->sweep * fr) * GLUT_PI / 180, c = cos(th), s = sin(th);
    /* o "up" dado gira com a hélice (está no referencial da primeira amostra, θ = 0) */
    double up[3] = {h->up[0] * c - h->up[1] * s, h->up[0] * s + h->up[1] * c, h->up[2]};
    if (h->torno) {
        double R[3] = {c, s, 0};
        /* contorno no plano (radial, z): x radial, y em z, a normal do plano é a tangente horizontal */
        X[0] = R[0]; X[1] = R[1]; X[2] = 0;
        Y[0] = 0; Y[1] = 0; Y[2] = 1;
        double sg = h->sweep < 0 ? -1 : 1;
        Z[0] = -s * sg; Z[1] = c * sg; Z[2] = 0;
        (void)up;
        return;
    }
    double t = vdot(up, T);
    for (int k = 0; k < 3; k++) Y[k] = up[k] - t * T[k];
    if (vnorm(Y) < 1e-9) vperp(T, Y);
    vcross(Y, T, X);
    memcpy(Z, T, 3 * sizeof(double));
}
static void helice(int ncp, gleTwoVec *ct, gleTwoVec *cn, const double *up, double r0, double drdt, double z0,
                   double dzdt, const gleAffine x0, const gleAffine dx, double th0, double sweep, int torno) {
    helice_t h = {r0, drdt, z0, dzdt, th0, sweep, {0, 0, 1}, torno};
    if (up) { h.up[0] = up[0]; h.up[1] = up[1]; h.up[2] = up[2]; }
    int n = (int)ceil(fabs(sweep) / 360 * g_fatias);
    if (n < 1) n = 1;
    /* comprimento aproximado da hélice para a textura */
    double comp = 0, a[3], b[3], T[3];
    ponto_helice(&h, 0, a, T);
    for (int i = 1; i <= n; i++) {
        ponto_helice(&h, (double)i / n, b, T);
        double d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        comp += sqrt(vdot(d, d));
        memcpy(a, b, sizeof a);
    }
    varrer(ncp, ct, cn, n, ref_helice, &h, x0, dx, fabs(sweep) / 360, comp);
}
void gleSpiral(int ncp, gleDouble contour[][2], gleDouble cont_normal[][2], gleDouble up[3], gleDouble startRadius,
               gleDouble drdTheta, gleDouble startZ, gleDouble dzdTheta, gleDouble startXform[2][3],
               gleDouble dXformdTheta[2][3], gleDouble startTheta, gleDouble sweepTheta) {
    helice(ncp, contour, cont_normal, up, startRadius, drdTheta, startZ, dzdTheta, (const double (*)[3])startXform,
           (const double (*)[3])dXformdTheta, startTheta, sweepTheta, 0);
}
void gleLathe(int ncp, gleDouble contour[][2], gleDouble cont_normal[][2], gleDouble up[3], gleDouble startRadius,
              gleDouble drdTheta, gleDouble startZ, gleDouble dzdTheta, gleDouble startXform[2][3],
              gleDouble dXformdTheta[2][3], gleDouble startTheta, gleDouble sweepTheta) {
    helice(ncp, contour, cont_normal, up, startRadius, drdTheta, startZ, dzdTheta, (const double (*)[3])startXform,
           (const double (*)[3])dXformdTheta, startTheta, sweepTheta, 1);
}
/* helicoide e toroide: o contorno é um círculo de raio rToroid, contorno fechado com as normais radiais */
static void com_circulo(double raio, double r0, double drdt, double z0, double dzdt, gleDouble x0[2][3],
                        gleDouble dx[2][3], double th0, double sweep, int torno) {
    gleGC *g = gc();
    gleTwoVec *ct, *cn;
    int n;
    if (!g || !(n = circulo(&ct, &cn))) return;
    for (int i = 0; i < n; i++) { ct[i][0] *= raio; ct[i][1] *= raio; }
    double up[3] = {0, 0, 1};
    int salvo = g->join_style;
    g->join_style = (salvo & ~TUBE_NORM_MASK) | TUBE_CONTOUR_CLOSED | TUBE_NORM_EDGE;
    helice(n, ct, cn, up, r0, drdt, z0, dzdt, (const double (*)[3])x0, (const double (*)[3])dx, th0, sweep, torno);
    g->join_style = salvo;
    free(ct); free(cn);
}
void gleHelicoid(gleDouble rToroid, gleDouble startRadius, gleDouble drdTheta, gleDouble startZ, gleDouble dzdTheta,
                 gleDouble startXform[2][3], gleDouble dXformdTheta[2][3], gleDouble startTheta, gleDouble sweepTheta) {
    com_circulo(rToroid, startRadius, drdTheta, startZ, dzdTheta, startXform, dXformdTheta, startTheta, sweepTheta, 0);
}
void gleToroid(gleDouble rToroid, gleDouble startRadius, gleDouble drdTheta, gleDouble startZ, gleDouble dzdTheta,
               gleDouble startXform[2][3], gleDouble dXformdTheta[2][3], gleDouble startTheta, gleDouble sweepTheta) {
    com_circulo(rToroid, startRadius, drdTheta, startZ, dzdTheta, startXform, dXformdTheta, startTheta, sweepTheta, 1);
}

/* parafuso: extrusão reta em z de startz a endz, o contorno girando twist graus no total */
typedef struct { double z0, z1, tw; double up[3]; } parafuso_t;
static void ref_parafuso(void *ctx, double fr, double *O, double *X, double *Y, double *Z) {
    const parafuso_t *p = ctx;
    double a = p->tw * fr * GLUT_PI / 180, c = cos(a), s = sin(a);
    O[0] = 0; O[1] = 0; O[2] = p->z0 + (p->z1 - p->z0) * fr;
    double d[3] = {0, 0, p->z1 >= p->z0 ? 1 : -1};
    double u[3] = {p->up[0], p->up[1], 0};
    if (vnorm(u) < 1e-9) { u[0] = 0; u[1] = 1; u[2] = 0; }
    double ur[3] = {u[0] * c - u[1] * s, u[0] * s + u[1] * c, 0};
    memcpy(Y, ur, sizeof ur);
    vcross(Y, d, X);
    memcpy(Z, d, sizeof d);
}
void gleScrew(int ncp, gleDouble contour[][2], gleDouble cont_normal[][2], gleDouble up[3], gleDouble startz,
              gleDouble endz, gleDouble twist) {
    parafuso_t p = {startz, endz, twist, {0, 1, 0}};
    if (up) { p.up[0] = up[0]; p.up[1] = up[1]; p.up[2] = up[2]; }
    int n = (int)fabs(twist / 18.0) + 4;
    varrer(ncp, (const gleTwoVec *)contour, (const gleTwoVec *)cont_normal, n, ref_parafuso, &p, 0, 0, 0, fabs(endz - startz));
}
