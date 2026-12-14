/*
 * mOS libSystem — GLUT.framework, os sólidos: esfera e cone pelas quádricas do GLU (GLU_LINE no aramado, GLU_FILL no
 * sólido, normais suaves), cubo e toro com as normais por face/vértice, os cinco poliedros regulares com o tamanho do
 * GLUT (tetraedro e dodecaedro de raio √3, octaedro e icosaedro de raio 1, normais por face, aramado em GL_LINE_LOOP
 * por face) e o bule. As faces dos poliedros saem da geometria (vértices a uma aresta de distância; o dodecaedro como
 * dual do icosaedro), não de uma tabela. O bule é o de Newell refeito como superfícies paramétricas (corpo, tampa e
 * botão por revolução do perfil, bico e alça como tubos ao longo de curvas de Bézier), com as mesmas medidas e a mesma
 * transformação do GLUT (rotação de 270° em x, escala 0,5·tamanho, deslocamento de -1,5): y para cima, bico em +x,
 * normais e coordenadas de textura em cada superfície; o aramado é a mesma malha em GL_LINE.
 */
#include "glut_onda14.h"

static GLUquadric *g_quad;
static GLUquadric *quadrica(GLenum estilo) {
    if (!g_quad) g_quad = gluNewQuadric();
    if (!g_quad) return 0;
    gluQuadricDrawStyle(g_quad, estilo);
    gluQuadricNormals(g_quad, GLU_SMOOTH);
    return g_quad;
}

void glutWireSphere(GLdouble radius, GLint slices, GLint stacks) {
    GLUquadric *q = quadrica(GLU_LINE);
    if (q) gluSphere(q, radius, slices, stacks);
}
void glutSolidSphere(GLdouble radius, GLint slices, GLint stacks) {
    GLUquadric *q = quadrica(GLU_FILL);
    if (q) gluSphere(q, radius, slices, stacks);
}
/* o cone do GLUT não tem tampa na base: só o cilindro de topo zero */
void glutWireCone(GLdouble base, GLdouble height, GLint slices, GLint stacks) {
    GLUquadric *q = quadrica(GLU_LINE);
    if (q) gluCylinder(q, base, 0.0, height, slices, stacks);
}
void glutSolidCone(GLdouble base, GLdouble height, GLint slices, GLint stacks) {
    GLUquadric *q = quadrica(GLU_FILL);
    if (q) gluCylinder(q, base, 0.0, height, slices, stacks);
}

/* ---- cubo: 6 faces com a normal de cada uma */
static void caixa(GLdouble size, GLenum tipo) {
    static const double n[6][3] = {{-1, 0, 0}, {0, 1, 0}, {1, 0, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    static const int f[6][4] = {{0, 1, 2, 3}, {3, 2, 6, 7}, {7, 6, 5, 4}, {4, 5, 1, 0}, {5, 6, 2, 1}, {7, 4, 0, 3}};
    double v[8][3], h = size / 2;
    v[0][0] = v[1][0] = v[2][0] = v[3][0] = -h;
    v[4][0] = v[5][0] = v[6][0] = v[7][0] = h;
    v[0][1] = v[1][1] = v[4][1] = v[5][1] = -h;
    v[2][1] = v[3][1] = v[6][1] = v[7][1] = h;
    v[0][2] = v[3][2] = v[4][2] = v[7][2] = -h;
    v[1][2] = v[2][2] = v[5][2] = v[6][2] = h;
    for (int i = 5; i >= 0; i--) {
        glBegin(tipo);
        glNormal3dv(n[i]);
        for (int k = 0; k < 4; k++) glVertex3dv(v[f[i][k]]);
        glEnd();
    }
}
void glutWireCube(GLdouble size) { caixa(size, GL_LINE_LOOP); }
void glutSolidCube(GLdouble size) { caixa(size, GL_QUADS); }

/* ---- toro: anéis em GL_QUAD_STRIP com a normal do tubo; o aramado é o mesmo desenho com o polígono em linhas */
static void rosca(double r, double R, int nsides, int rings) {
    if (nsides < 1 || rings < 1) return;
    double rd = 2 * GLUT_PI / rings, sd = 2 * GLUT_PI / nsides;
    double theta = 0, ct = 1, st = 0;
    for (int i = rings - 1; i >= 0; i--) {
        double theta1 = theta + rd, ct1 = cos(theta1), st1 = sin(theta1);
        glBegin(GL_QUAD_STRIP);
        double phi = 0;
        for (int j = nsides; j >= 0; j--) {
            phi += sd;
            double cp = cos(phi), sp = sin(phi), dist = R + r * cp;
            glNormal3d(ct1 * cp, -st1 * cp, sp);
            glVertex3d(ct1 * dist, -st1 * dist, r * sp);
            glNormal3d(ct * cp, -st * cp, sp);
            glVertex3d(ct * dist, -st * dist, r * sp);
        }
        glEnd();
        theta = theta1; ct = ct1; st = st1;
    }
}
void glutWireTorus(GLdouble innerRadius, GLdouble outerRadius, GLint sides, GLint rings) {
    glPushAttrib(GL_POLYGON_BIT);
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    rosca(innerRadius, outerRadius, sides, rings);
    glPopAttrib();
}
void glutSolidTorus(GLdouble innerRadius, GLdouble outerRadius, GLint sides, GLint rings) {
    rosca(innerRadius, outerRadius, sides, rings);
}

/* ---- poliedros regulares: faces achadas pela geometria */
typedef struct { double p[3]; } v3_t;
static double dot3(const double *a, const double *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross3(const double *a, const double *b, double *o) {
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}
static void norm3(double *v) {
    double l = sqrt(dot3(v, v));
    if (l > 0) { v[0] /= l; v[1] /= l; v[2] /= l; }
}
static double dist2(const double *a, const double *b) {
    double d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    return dot3(d, d);
}
/* põe os n vértices de uma face em ordem anti-horária vista de fora (n = normal de fora) */
static void ordenar_face(const v3_t *v, int *idx, int n, const double *nf) {
    double c[3] = {0, 0, 0};
    for (int i = 0; i < n; i++) for (int k = 0; k < 3; k++) c[k] += v[idx[i]].p[k] / n;
    double e1[3] = {v[idx[0]].p[0] - c[0], v[idx[0]].p[1] - c[1], v[idx[0]].p[2] - c[2]}, e2[3];
    norm3(e1);
    cross3(nf, e1, e2);
    double ang[8];
    for (int i = 0; i < n; i++) {
        double d[3] = {v[idx[i]].p[0] - c[0], v[idx[i]].p[1] - c[1], v[idx[i]].p[2] - c[2]};
        ang[i] = atan2(dot3(d, e2), dot3(d, e1));
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && ang[j] < ang[j - 1]; j--) {
            double t = ang[j]; ang[j] = ang[j - 1]; ang[j - 1] = t;
            int u = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = u;
        }
}
static void desenhar_face(const v3_t *v, const int *idx, int n, GLenum tipo) {
    double a[3], b[3], nf[3];
    for (int k = 0; k < 3; k++) { a[k] = v[idx[1]].p[k] - v[idx[0]].p[k]; b[k] = v[idx[2]].p[k] - v[idx[0]].p[k]; }
    cross3(a, b, nf);
    norm3(nf);
    glBegin(tipo);
    glNormal3dv(nf);
    for (int i = 0; i < n; i++) glVertex3dv(v[idx[i]].p);
    glEnd();
}
/* sólido de faces triangulares: cada trio de vértices dois a dois a uma aresta de distância é uma face */
static void solido_triangular(const v3_t *v, int nv, GLenum tipo) {
    double aresta = 1e300;
    for (int i = 0; i < nv; i++)
        for (int j = i + 1; j < nv; j++) { double d = dist2(v[i].p, v[j].p); if (d < aresta) aresta = d; }
    double tol = aresta * 1e-6;
    for (int i = 0; i < nv; i++)
        for (int j = i + 1; j < nv; j++) {
            if (fabs(dist2(v[i].p, v[j].p) - aresta) > tol) continue;
            for (int k = j + 1; k < nv; k++) {
                if (fabs(dist2(v[i].p, v[k].p) - aresta) > tol || fabs(dist2(v[j].p, v[k].p) - aresta) > tol) continue;
                int idx[3] = {i, j, k};
                double c[3];
                for (int m = 0; m < 3; m++) c[m] = (v[i].p[m] + v[j].p[m] + v[k].p[m]) / 3;
                norm3(c);
                ordenar_face(v, idx, 3, c);
                desenhar_face(v, idx, 3, tipo);
            }
        }
}
#define PHI 1.6180339887498948482
static int icosa_vertices(v3_t *v) {
    int n = 0;
    double l = sqrt(1 + PHI * PHI);
    for (int a = -1; a <= 1; a += 2)
        for (int b = -1; b <= 1; b += 2) {
            v[n].p[0] = 0; v[n].p[1] = a / l; v[n].p[2] = b * PHI / l; n++;
            v[n].p[0] = a / l; v[n].p[1] = b * PHI / l; v[n].p[2] = 0; n++;
            v[n].p[0] = b * PHI / l; v[n].p[1] = 0; v[n].p[2] = a / l; n++;
        }
    return n;
}
static void icosaedro(GLenum tipo) {
    v3_t v[12];
    solido_triangular(v, icosa_vertices(v), tipo);
}
static void octaedro(GLenum tipo) {
    v3_t v[6] = {{{1, 0, 0}}, {{-1, 0, 0}}, {{0, 1, 0}}, {{0, -1, 0}}, {{0, 0, 1}}, {{0, 0, -1}}};
    solido_triangular(v, 6, tipo);
}
static void tetraedro(GLenum tipo) {
    v3_t v[4] = {{{1, 1, 1}}, {{1, -1, -1}}, {{-1, 1, -1}}, {{-1, -1, 1}}};
    solido_triangular(v, 4, tipo);
}
/* dodecaedro de raio √3: cada face é o pentágono dos 5 vértices mais próximos da direção de um vértice do icosaedro */
static void dodecaedro(GLenum tipo) {
    v3_t v[20], ic[12];
    int n = 0;
    for (int a = -1; a <= 1; a += 2)
        for (int b = -1; b <= 1; b += 2)
            for (int c = -1; c <= 1; c += 2) { v[n].p[0] = a; v[n].p[1] = b; v[n].p[2] = c; n++; }
    for (int a = -1; a <= 1; a += 2)
        for (int b = -1; b <= 1; b += 2) {
            v[n].p[0] = 0; v[n].p[1] = a / PHI; v[n].p[2] = b * PHI; n++;
            v[n].p[0] = a / PHI; v[n].p[1] = b * PHI; v[n].p[2] = 0; n++;
            v[n].p[0] = b * PHI; v[n].p[1] = 0; v[n].p[2] = a / PHI; n++;
        }
    /* as normais das faces: o icosaedro dual, (0, ±φ, ±1) e permutações cíclicas */
    int ni = 0;
    for (int a = -1; a <= 1; a += 2)
        for (int b = -1; b <= 1; b += 2) {
            ic[ni].p[0] = 0; ic[ni].p[1] = a * PHI; ic[ni].p[2] = b; ni++;
            ic[ni].p[0] = a * PHI; ic[ni].p[1] = b; ic[ni].p[2] = 0; ni++;
            ic[ni].p[0] = b; ic[ni].p[1] = 0; ic[ni].p[2] = a * PHI; ni++;
        }
    for (int f = 0; f < ni; f++) {
        double melhor = -1e300;
        for (int i = 0; i < 20; i++) { double d = dot3(v[i].p, ic[f].p); if (d > melhor) melhor = d; }
        int idx[5], k = 0;
        for (int i = 0; i < 20 && k < 5; i++) if (dot3(v[i].p, ic[f].p) > melhor - 1e-9) idx[k++] = i;
        if (k != 5) continue;
        ordenar_face(v, idx, 5, ic[f].p);
        desenhar_face(v, idx, 5, tipo);
    }
}
void glutWireDodecahedron(void) { dodecaedro(GL_LINE_LOOP); }
void glutSolidDodecahedron(void) { dodecaedro(GL_POLYGON); }
void glutWireOctahedron(void) { octaedro(GL_LINE_LOOP); }
void glutSolidOctahedron(void) { octaedro(GL_TRIANGLES); }
void glutWireTetrahedron(void) { tetraedro(GL_LINE_LOOP); }
void glutSolidTetrahedron(void) { tetraedro(GL_TRIANGLES); }
void glutWireIcosahedron(void) { icosaedro(GL_LINE_LOOP); }
void glutSolidIcosahedron(void) { icosaedro(GL_TRIANGLES); }

/* ================================================================ o bule
 * coordenadas do modelo de Newell (z para cima, altura 0..3,15, corpo de raio 2); a saída aplica a transformação do
 * GLUT. Cada superfície é uma função (u, v) → ponto; a normal sai das derivadas parciais por diferença central. */
typedef void (*superficie_fn)(double u, double v, double *p);

static double bez1(const double *c, double t) {
    double s = 1 - t;
    return s * s * s * c[0] + 3 * s * s * t * c[1] + 3 * s * t * t * c[2] + t * t * t * c[3];
}
/* perfil do corpo, da tampa e do botão: trechos de Bézier cúbicos (raio, altura), de cima para baixo */
static const double perfil_corpo[3][2][4] = {
    {{1.4, 1.3375, 1.4375, 1.5}, {2.4, 2.53125, 2.53125, 2.4}},            /* borda */
    {{1.5, 1.75, 2.0, 2.0}, {2.4, 1.875, 1.35, 0.9}},                      /* corpo de cima */
    {{2.0, 2.0, 1.5, 1.5}, {0.9, 0.45, 0.225, 0.15}},                      /* corpo de baixo */
};
static const double perfil_fundo[2][4] = {{1.5, 1.5, 0.0, 0.0}, {0.15, 0.0, 0.0, 0.0}};
static const double perfil_tampa[2][2][4] = {
    {{0.0, 0.8, 0.0, 0.2}, {3.15, 3.15, 2.7, 2.55}},                      /* botão */
    {{0.2, 0.4, 1.3, 1.3}, {2.55, 2.55, 2.4, 2.25}},                      /* tampa */
};
static void revolucao(const double (*seg)[2][4], int nseg, double u, double v, double *p) {
    double t = u * nseg;
    int i = (int)t;
    if (i >= nseg) i = nseg - 1;
    t -= i;
    double r = bez1(seg[i][0], t), z = bez1(seg[i][1], t), a = v * 2 * GLUT_PI;
    p[0] = r * cos(a); p[1] = r * sin(a); p[2] = z;
}
static void sup_corpo(double u, double v, double *p) { revolucao(perfil_corpo, 3, u, v, p); }
static void sup_fundo(double u, double v, double *p) {
    const double (*s)[2][4] = (const double (*)[2][4])perfil_fundo;
    revolucao(s, 1, u, v, p);
}
static void sup_tampa(double u, double v, double *p) { revolucao(perfil_tampa, 2, u, v, p); }

/* tubo: eixo de Bézier no plano xz, seção elíptica (semi-eixo a no plano, b em y) que varia ao longo do eixo */
typedef struct { double cx[4], cz[4], a[2], b[2]; } tubo_t;
static const tubo_t bico = {{1.7, 2.6, 2.4, 3.25}, {0.9, 0.9, 1.95, 2.4}, {0.48, 0.12}, {0.38, 0.2}};
static const tubo_t alca = {{-1.45, -3.25, -3.05, -1.8}, {2.1, 2.15, 0.5, 0.75}, {0.11, 0.09}, {0.3, 0.3}};
static void sup_tubo(const tubo_t *tb, double u, double v, double *p) {
    double cx = bez1(tb->cx, u), cz = bez1(tb->cz, u);
    double e = 1e-4, u2 = u + e < 1 ? u + e : u - e, sg = u + e < 1 ? 1 : -1;
    double tx = (bez1(tb->cx, u2) - cx) * sg, tz = (bez1(tb->cz, u2) - cz) * sg, l = sqrt(tx * tx + tz * tz);
    if (l > 0) { tx /= l; tz /= l; }
    double nx = -tz, nz = tx;                              /* normal do eixo no plano xz */
    double a = tb->a[0] + (tb->a[1] - tb->a[0]) * u, b = tb->b[0] + (tb->b[1] - tb->b[0]) * u, ang = v * 2 * GLUT_PI;
    p[0] = cx + a * cos(ang) * nx;
    p[1] = b * sin(ang);
    p[2] = cz + a * cos(ang) * nz;
}
static void sup_bico(double u, double v, double *p) { sup_tubo(&bico, u, v, p); }
static void sup_alca(double u, double v, double *p) { sup_tubo(&alca, u, v, p); }

static void para_glut(const double *p, double esc, double *o) {
    /* glRotatef(270, 1, 0, 0); glScalef(0.5 s, 0.5 s, 0.5 s); glTranslatef(0, 0, -1.5) */
    o[0] = 0.5 * esc * p[0];
    o[1] = 0.5 * esc * (p[2] - 1.5);
    o[2] = -0.5 * esc * p[1];
}
static void normal_em(superficie_fn f, double u, double v, double sinal, double *n) {
    for (int tent = 0; tent < 4; tent++) {
        double e = 1e-4, a[3], b[3], c[3], d[3];
        double u0 = u - e < 0 ? 0 : u - e, u1 = u + e > 1 ? 1 : u + e, v0 = v - e, v1 = v + e;
        f(u1, v, a); f(u0, v, b); f(u, v1, c); f(u, v0, d);
        double du[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]}, dv[3] = {c[0] - d[0], c[1] - d[1], c[2] - d[2]};
        cross3(du, dv, n);
        if (dot3(n, n) > 1e-20) break;
        /* polo da revolução (raio zero): a normal é a do anel vizinho */
        u = u < 0.5 ? u + 1e-3 : u - 1e-3;
    }
    norm3(n);
    n[0] *= sinal; n[1] *= sinal; n[2] *= sinal;
}
static void malha(superficie_fn f, int nu, int nv, double esc, double sinal) {
    for (int i = 0; i < nu; i++) {
        glBegin(GL_QUAD_STRIP);
        for (int j = 0; j <= nv; j++) {
            double v = (double)j / nv;
            for (int k = 0; k < 2; k++) {
                double u = (double)(i + k) / nu, p[3], q[3], n[3], m[3];
                f(u, v, p);
                normal_em(f, u, v, sinal, n);
                para_glut(p, esc, q);
                para_glut(n, 1, m);
                norm3(m);
                glTexCoord2d(v, 1 - u);
                glNormal3dv(m);
                glVertex3dv(q);
            }
        }
        glEnd();
    }
}
static void bule(double esc, int grade) {
    glPushAttrib(GL_ENABLE_BIT);
    glEnable(GL_NORMALIZE);
    /* revoluções: u desce o perfil e v dá a volta, então du×dv aponta para fora, como nos tubos */
    malha(sup_corpo, 3 * grade, 4 * grade, esc, 1);
    malha(sup_fundo, grade, 4 * grade, esc, 1);
    malha(sup_tampa, 2 * grade, 4 * grade, esc, 1);
    malha(sup_bico, 2 * grade, 2 * grade, esc, 1);
    malha(sup_alca, 2 * grade, 2 * grade, esc, 1);
    glPopAttrib();
}
void glutSolidTeapot(GLdouble size) { bule(size, 7); }
void glutWireTeapot(GLdouble size) {
    glPushAttrib(GL_POLYGON_BIT);
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    bule(size, 10);
    glPopAttrib();
}
