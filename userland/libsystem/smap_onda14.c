/*
 * mOS libSystem — libsmap do GLUT.framework (glsmap.h; layout de SphereMap e SphereMapMesh do glsmapint.h): gera um
 * mapa esférico (a textura de GL_SPHERE_MAP) a partir de seis vistas de 90° tiradas da posição do objeto.
 *  - smapGenViewTex desenha uma vista (frente = do objeto para o olho, costas, cima, baixo, esquerda, direita) na
 *    região do framebuffer em viewOrigin com viewTexDim de lado, chamando positionLights e drawView do app, e copia
 *    a região para a textura da vista (glCopyTexImage2D, ou mipmaps pelo GLU com SMAP_GENERATE_VIEW_MIPMAPS);
 *  - smapGenSphereMapFromViewTexs desenha, em smapOrigin com smapTexDim de lado, o disco do mapa: cada triângulo da
 *    malha polar tem o vetor de reflexão dos vértices (smapStToRvec), vai para a face do cubo de vistas que o
 *    centroide aponta e recebe as coordenadas de textura daquela vista; o resultado vai para a textura do mapa
 *    (SMAP_CLEAR_SMAP_TEXTURE limpa a região antes; SMAP_GENERATE_SMAP_MIPMAPS gera os mipmaps);
 *  - smapGenSphereMapWithOneViewTex faz o mesmo com uma textura de vista só: desenha cada vista e logo a parte do mapa
 *    que ela cobre (as duas regiões do framebuffer não podem se sobrepor, como na libsmap).
 * A malha é configurada por steps/rings/edgeExtend (resolução angular, anéis radiais e quanto o disco passa da borda
 * para a filtragem) e compartilhada com contagem de referências entre mapas criados com shareSmap.
 * Os valores iniciais e os nomes de textura fixos (1001 em diante) são os da libsmap do macOS; smapRvecToSt e
 * smapStToRvec seguem as fórmulas dela, inclusive no vetor oposto ao olho (devolve 0 e o ponto da borda).
 * Todo o estado do GL que a geração mexe (viewport, matrizes, habilitações, textura) é salvo e restaurado.
 */
#include "glut_onda14.h"

typedef enum { SMAP_CLEAR_SMAP_TEXTURE = 0x1, SMAP_GENERATE_VIEW_MIPMAPS = 0x2, SMAP_GENERATE_SMAP_MIPMAPS = 0x4 } SphereMapFlags;
enum { SMAP_FRONT = 0, SMAP_TOP = 1, SMAP_BOTTOM = 2, SMAP_LEFT = 3, SMAP_RIGHT = 4, SMAP_BACK = 5 };

typedef struct { GLfloat s, t, x, y; } STXY;
typedef struct {
    int refcnt, steps, rings, edgeExtend;
    STXY *face, *back;
} SphereMapMesh;
typedef struct _SphereMap {
    SphereMapMesh *mesh;
    GLuint smapTexObj;
    GLuint viewTexObjs[6];
    GLuint viewTexObj;
    SphereMapFlags flags;
    int viewTexDim, smapTexDim;
    int viewOrigin[2], smapOrigin[2];
    GLfloat eye[3], up[3], obj[3];
    GLfloat viewNear, viewFar;
    void (*positionLights)(int view, void *context);
    void (*drawView)(int view, void *context);
    void *context;
} SphereMap;

/* ---- malha: a libsmap guarda os vértices em face/back; aqui ficam os pontos (x, y) do disco em grade polar */
static void malha_liberar_pontos(SphereMapMesh *m) {
    free(m->face); m->face = 0;
    free(m->back); m->back = 0;
}
static SphereMapMesh *malha_nova(void) {
    SphereMapMesh *m = calloc(1, sizeof *m);
    if (!m) return 0;
    m->refcnt = 1; m->steps = 8; m->rings = 3; m->edgeExtend = 1;
    return m;
}
static void malha_soltar(SphereMapMesh *m) {
    if (!m || --m->refcnt > 0) return;
    malha_liberar_pontos(m);
    free(m);
}
static int malha_raios(const SphereMapMesh *m) { return 4 * (m->steps > 0 ? m->steps : 1) + (m->rings > 0 ? m->rings : 0); }
static int malha_voltas(const SphereMapMesh *m) { return 8 * (m->steps > 0 ? m->steps : 1); }
/* (x, y) de cada vértice: nr+1+edgeExtend anéis × na pontos (o centro repetido no anel 0) */
static int malha_validar(SphereMapMesh *m) {
    if (m->face) return 1;
    int nr = malha_raios(m), na = malha_voltas(m), ext = m->edgeExtend > 0 ? m->edgeExtend : 0;
    int total = (nr + 1 + ext) * na;
    m->face = calloc((size_t)total, sizeof *m->face);
    if (!m->face) return 0;
    for (int i = 0; i <= nr + ext; i++) {
        /* os anéis de dentro mais espaçados, os de fora (perto das costas) mais densos */
        double f = (double)i / nr, raio = i <= nr ? sin(f * GLUT_PI / 2) : 1 + (double)(i - nr) / (2 * nr);
        for (int j = 0; j < na; j++) {
            double a = 2 * GLUT_PI * j / na;
            STXY *v = &m->face[i * na + j];
            v->x = (GLfloat)(raio * cos(a));
            v->y = (GLfloat)(raio * sin(a));
            v->s = (GLfloat)(v->x * 0.5 + 0.5);
            v->t = (GLfloat)(v->y * 0.5 + 0.5);
        }
    }
    return 1;
}

/* ---- criação, configuração e acesso */
SphereMap *smapCreateSphereMap(SphereMap *shareSmap) {
    SphereMap *s = calloc(1, sizeof *s);
    if (!s) return 0;
    if (shareSmap && shareSmap->mesh) { s->mesh = shareSmap->mesh; s->mesh->refcnt++; }
    else if (!(s->mesh = malha_nova())) { free(s); return 0; }
    s->smapTexObj = 1001;
    for (int i = 0; i < 6; i++) s->viewTexObjs[i] = 1002 + i;
    s->viewTexObj = 1008;
    s->flags = 0;
    s->viewTexDim = 64;
    s->smapTexDim = 64;
    s->eye[2] = -10;
    s->up[1] = 0.1f;
    s->viewNear = 0.1f;
    s->viewFar = 20;
    return s;
}
void smapDestroySphereMap(SphereMap *smap) {
    if (!smap) return;
    malha_soltar(smap->mesh);
    free(smap);
}
void smapConfigureSphereMapMesh(SphereMap *smap, int steps, int rings, int edgeExtend) {
    if (!smap) return;
    SphereMapMesh *m = smap->mesh;
    if (m && m->refcnt > 1) {                      /* malha compartilhada: este mapa passa a ter a sua */
        m->refcnt--;
        m = smap->mesh = malha_nova();
        if (!m) return;
    }
    if (!m && !(m = smap->mesh = malha_nova())) return;
    m->steps = steps; m->rings = rings; m->edgeExtend = edgeExtend;
    malha_liberar_pontos(m);
}
void smapSetSphereMapTexObj(SphereMap *smap, GLuint texobj) { if (smap) smap->smapTexObj = texobj; }
void smapSetViewTexObj(SphereMap *smap, GLuint texobj) { if (smap) smap->viewTexObj = texobj; }
void smapSetViewTexObjs(SphereMap *smap, GLuint texobjs[6]) { if (smap && texobjs) for (int i = 0; i < 6; i++) smap->viewTexObjs[i] = texobjs[i]; }
void smapGetSphereMapTexObj(SphereMap *smap, GLuint *texobj) { if (smap && texobj) *texobj = smap->smapTexObj; }
void smapGetViewTexObj(SphereMap *smap, GLuint *texobj) { if (smap && texobj) *texobj = smap->viewTexObj; }
void smapGetViewTexObjs(SphereMap *smap, GLuint texobjs[6]) { if (smap && texobjs) for (int i = 0; i < 6; i++) texobjs[i] = smap->viewTexObjs[i]; }
void smapSetFlags(SphereMap *smap, SphereMapFlags flags) { if (smap) smap->flags = flags; }
void smapGetFlags(SphereMap *smap, SphereMapFlags *flags) { if (smap && flags) *flags = smap->flags; }
void smapSetViewOrigin(SphereMap *smap, GLint x, GLint y) { if (smap) { smap->viewOrigin[0] = x; smap->viewOrigin[1] = y; } }
void smapSetSphereMapOrigin(SphereMap *smap, GLint x, GLint y) { if (smap) { smap->smapOrigin[0] = x; smap->smapOrigin[1] = y; } }
void smapGetViewOrigin(SphereMap *smap, GLint *x, GLint *y) { if (smap) { if (x) *x = smap->viewOrigin[0]; if (y) *y = smap->viewOrigin[1]; } }
void smapGetSphereMapOrigin(SphereMap *smap, GLint *x, GLint *y) { if (smap) { if (x) *x = smap->smapOrigin[0]; if (y) *y = smap->smapOrigin[1]; } }
static void put3(GLfloat *d, GLfloat a, GLfloat b, GLfloat c) { d[0] = a; d[1] = b; d[2] = c; }
static void get3(const GLfloat *s, GLfloat *a, GLfloat *b, GLfloat *c) { if (a) *a = s[0]; if (b) *b = s[1]; if (c) *c = s[2]; }
void smapSetEye(SphereMap *smap, GLfloat eyex, GLfloat eyey, GLfloat eyez) { if (smap) put3(smap->eye, eyex, eyey, eyez); }
void smapSetEyeVector(SphereMap *smap, GLfloat *eye) { if (smap && eye) put3(smap->eye, eye[0], eye[1], eye[2]); }
void smapSetUp(SphereMap *smap, GLfloat upx, GLfloat upy, GLfloat upz) { if (smap) put3(smap->up, upx, upy, upz); }
void smapSetUpVector(SphereMap *smap, GLfloat *up) { if (smap && up) put3(smap->up, up[0], up[1], up[2]); }
void smapSetObject(SphereMap *smap, GLfloat objx, GLfloat objy, GLfloat objz) { if (smap) put3(smap->obj, objx, objy, objz); }
void smapSetObjectVector(SphereMap *smap, GLfloat *obj) { if (smap && obj) put3(smap->obj, obj[0], obj[1], obj[2]); }
void smapGetEye(SphereMap *smap, GLfloat *eyex, GLfloat *eyey, GLfloat *eyez) { if (smap) get3(smap->eye, eyex, eyey, eyez); }
void smapGetEyeVector(SphereMap *smap, GLfloat *eye) { if (smap && eye) get3(smap->eye, eye, eye + 1, eye + 2); }
void smapGetUp(SphereMap *smap, GLfloat *upx, GLfloat *upy, GLfloat *upz) { if (smap) get3(smap->up, upx, upy, upz); }
void smapGetUpVector(SphereMap *smap, GLfloat *up) { if (smap && up) get3(smap->up, up, up + 1, up + 2); }
void smapGetObject(SphereMap *smap, GLfloat *objx, GLfloat *objy, GLfloat *objz) { if (smap) get3(smap->obj, objx, objy, objz); }
void smapGetObjectVector(SphereMap *smap, GLfloat *obj) { if (smap && obj) get3(smap->obj, obj, obj + 1, obj + 2); }
void smapSetNearFar(SphereMap *smap, GLfloat viewNear, GLfloat viewFar) { if (smap) { smap->viewNear = viewNear; smap->viewFar = viewFar; } }
void smapGetNearFar(SphereMap *smap, GLfloat *viewNear, GLfloat *viewFar) { if (smap) { if (viewNear) *viewNear = smap->viewNear; if (viewFar) *viewFar = smap->viewFar; } }
void smapSetSphereMapTexDim(SphereMap *smap, GLsizei texdim) { if (smap) smap->smapTexDim = texdim; }
void smapSetViewTexDim(SphereMap *smap, GLsizei texdim) { if (smap) smap->viewTexDim = texdim; }
void smapGetSphereMapTexDim(SphereMap *smap, GLsizei *texdim) { if (smap && texdim) *texdim = smap->smapTexDim; }
void smapGetViewTexDim(SphereMap *smap, GLsizei *texdim) { if (smap && texdim) *texdim = smap->viewTexDim; }
void smapSetContextData(SphereMap *smap, void *context) { if (smap) smap->context = context; }
void smapGetContextData(SphereMap *smap, void **context) { if (smap && context) *context = smap->context; }
void smapSetPositionLightsFunc(SphereMap *smap, void (*positionLights)(int view, void *context)) { if (smap) smap->positionLights = positionLights; }
void smapSetDrawViewFunc(SphereMap *smap, void (*drawView)(int view, void *context)) { if (smap) smap->drawView = drawView; }
void smapGetPositionLightsFunc(SphereMap *smap, void (**positionLights)(int view, void *context)) { if (smap && positionLights) *positionLights = smap->positionLights; }
void smapGetDrawViewFunc(SphereMap *smap, void (**drawView)(int view, void *context)) { if (smap && drawView) *drawView = smap->drawView; }

/* ---- vetor de reflexão ↔ coordenada do mapa (olho em +z) */
int smapRvecToSt(float rvec[3], float st[2]) {
    double rx = rvec[0], ry = rvec[1], rz = rvec[2] + 1.0;
    double m = 2 * sqrt(rx * rx + ry * ry + rz * rz);
    if (m == 0) { st[0] = 0.0f; st[1] = 0.5f; return 0; }   /* o vetor oposto ao olho: um ponto da borda */
    st[0] = (float)(rx / m + 0.5);
    st[1] = (float)(ry / m + 0.5);
    return 1;
}
void smapStToRvec(float *st, float *rvec) {
    double x = 2.0 * st[0] - 1.0, y = 2.0 * st[1] - 1.0, z2 = 1.0 - x * x - y * y, z = sqrt(z2);
    rvec[0] = (float)(2 * x * z);
    rvec[1] = (float)(2 * y * z);
    rvec[2] = (float)(2 * z2 - 1);
}

/* ---- referencial das vistas: F do objeto para o olho, U o "up" ortogonalizado, R = F × U */
typedef struct { double F[3], U[3], R[3]; } base_t;
static void vnorm(double *v) {
    double l = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 0) { v[0] /= l; v[1] /= l; v[2] /= l; }
}
static void base_de(const SphereMap *s, base_t *b) {
    for (int k = 0; k < 3; k++) { b->F[k] = s->eye[k] - s->obj[k]; b->U[k] = s->up[k]; }
    vnorm(b->F);
    if (b->F[0] == 0 && b->F[1] == 0 && b->F[2] == 0) b->F[2] = 1;
    double t = b->U[0] * b->F[0] + b->U[1] * b->F[1] + b->U[2] * b->F[2];
    for (int k = 0; k < 3; k++) b->U[k] -= t * b->F[k];
    vnorm(b->U);
    if (b->U[0] == 0 && b->U[1] == 0 && b->U[2] == 0) { b->U[1] = fabs(b->F[1]) < 0.9 ? 1 : 0; b->U[0] = b->U[1] ? 0 : 1; }
    b->R[0] = b->F[1] * b->U[2] - b->F[2] * b->U[1];
    b->R[1] = b->F[2] * b->U[0] - b->F[0] * b->U[2];
    b->R[2] = b->F[0] * b->U[1] - b->F[1] * b->U[0];
}
/* direção e "up" de cada vista */
static void vista_dir(const base_t *b, int v, double *d, double *u) {
    for (int k = 0; k < 3; k++) {
        switch (v) {
        case SMAP_FRONT: d[k] = b->F[k]; u[k] = b->U[k]; break;
        case SMAP_BACK: d[k] = -b->F[k]; u[k] = b->U[k]; break;
        case SMAP_TOP: d[k] = b->U[k]; u[k] = -b->F[k]; break;
        case SMAP_BOTTOM: d[k] = -b->U[k]; u[k] = b->F[k]; break;
        case SMAP_LEFT: d[k] = -b->R[k]; u[k] = b->U[k]; break;
        default: d[k] = b->R[k]; u[k] = b->U[k]; break;
        }
    }
}

static void salvar_estado(void) {
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION); glPushMatrix();
    glMatrixMode(GL_MODELVIEW); glPushMatrix();
    glMatrixMode(GL_TEXTURE); glPushMatrix(); glLoadIdentity();
}
static void restaurar_estado(void) {
    glMatrixMode(GL_TEXTURE); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glPopAttrib();
}
/* copia a região do framebuffer para a textura (com mipmaps pelo GLU se pedido) */
static void copiar_para_textura(GLuint tex, int x, int y, int dim, int mipmaps) {
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (mipmaps) {
        u8 *px = malloc((size_t)dim * dim * 3);
        if (px) {
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(x, y, dim, dim, GL_RGB, GL_UNSIGNED_BYTE, px);
            gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGB, dim, dim, GL_RGB, GL_UNSIGNED_BYTE, px);
            free(px);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            return;
        }
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, x, y, dim, dim, 0);
}
/* desenha a vista v na região das vistas */
static void desenhar_vista(SphereMap *s, int v) {
    base_t b;
    base_de(s, &b);
    double d[3], u[3];
    vista_dir(&b, v, d, u);
    glViewport(s->viewOrigin[0], s->viewOrigin[1], s->viewTexDim, s->viewTexDim);
    /* o glClear do drawView só limpa a região da vista */
    glScissor(s->viewOrigin[0], s->viewOrigin[1], s->viewTexDim, s->viewTexDim);
    glEnable(GL_SCISSOR_TEST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(90.0, 1.0, s->viewNear, s->viewFar);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(s->obj[0], s->obj[1], s->obj[2], s->obj[0] + d[0], s->obj[1] + d[1], s->obj[2] + d[2], u[0], u[1], u[2]);
    if (s->positionLights) s->positionLights(v, s->context);
    if (s->drawView) s->drawView(v, s->context);
}
void smapGenViewTex(SphereMap *smap, int view) {
    if (!smap || view < 0 || view > 5) return;
    salvar_estado();
    desenhar_vista(smap, view);
    copiar_para_textura(smap->viewTexObjs[view], smap->viewOrigin[0], smap->viewOrigin[1], smap->viewTexDim,
                        (smap->flags & SMAP_GENERATE_VIEW_MIPMAPS) != 0);
    restaurar_estado();
}
void smapGenViewTexs(SphereMap *smap) {
    for (int v = 0; v < 6; v++) smapGenViewTex(smap, v);
}

/* face do cubo e coordenadas (s, t) da vista para um vetor de reflexão no referencial (R, U, F) */
static int face_de(const double *r) {
    double ax = fabs(r[0]), ay = fabs(r[1]), az = fabs(r[2]);
    if (az >= ax && az >= ay) return r[2] >= 0 ? SMAP_FRONT : SMAP_BACK;
    if (ay >= ax) return r[1] >= 0 ? SMAP_TOP : SMAP_BOTTOM;
    return r[0] >= 0 ? SMAP_RIGHT : SMAP_LEFT;
}
static void st_na_face(int f, const double *r, double *st) {
    double sc, tc, ma;                       /* coordenadas na imagem da vista (direita, cima) e o eixo maior */
    switch (f) {
    case SMAP_FRONT: ma = r[2]; sc = r[0]; tc = r[1]; break;
    case SMAP_BACK: ma = -r[2]; sc = -r[0]; tc = r[1]; break;
    case SMAP_TOP: ma = r[1]; sc = r[0]; tc = -r[2]; break;
    case SMAP_BOTTOM: ma = -r[1]; sc = r[0]; tc = r[2]; break;
    case SMAP_LEFT: ma = -r[0]; sc = r[2]; tc = r[1]; break;
    default: ma = r[0]; sc = -r[2]; tc = r[1]; break;
    }
    if (ma < 1e-6) ma = 1e-6;
    st[0] = 0.5 + 0.5 * sc / ma;
    st[1] = 0.5 + 0.5 * tc / ma;
}
/* reflexão do ponto (x, y) do disco; fora do disco (extensão da borda) vale o da borda */
static void rvec_xy(double x, double y, double *r) {
    double q = x * x + y * y;
    if (q > 1) { double l = sqrt(q); x /= l; y /= l; q = 1; }
    double z = sqrt(1 - q);
    r[0] = 2 * x * z; r[1] = 2 * y * z; r[2] = 2 * (1 - q) - 1;
}
/* desenha os triângulos da malha cujo centroide cai na vista v (todas se v < 0, trocando a textura por face) */
static void desenhar_disco(SphereMap *s, int so_vista, GLuint tex_unica) {
    SphereMapMesh *m = s->mesh;
    if (!m || !malha_validar(m)) return;
    int nr = malha_raios(m), na = malha_voltas(m), ext = m->edgeExtend > 0 ? m->edgeExtend : 0;
    for (int f = 0; f < 6; f++) {
        if (so_vista >= 0 && f != so_vista) continue;
        glBindTexture(GL_TEXTURE_2D, so_vista >= 0 ? tex_unica : s->viewTexObjs[f]);
        glBegin(GL_TRIANGLES);
        for (int i = 0; i < nr + ext; i++)
            for (int j = 0; j < na; j++) {
                const STXY *a = &m->face[i * na + j], *b = &m->face[i * na + (j + 1) % na];
                const STXY *c = &m->face[(i + 1) * na + j], *d = &m->face[(i + 1) * na + (j + 1) % na];
                const STXY *tri[2][3] = {{a, c, d}, {a, d, b}};
                for (int t = 0; t < 2; t++) {
                    if (i == 0 && t == 1) continue;  /* o anel 0 é o centro: o segundo triângulo é degenerado */
                    double cx = 0, cy = 0, r[3];
                    for (int k = 0; k < 3; k++) { cx += tri[t][k]->x / 3.0; cy += tri[t][k]->y / 3.0; }
                    rvec_xy(cx, cy, r);
                    if (face_de(r) != f) continue;
                    for (int k = 0; k < 3; k++) {
                        double rv[3], st[2];
                        rvec_xy(tri[t][k]->x, tri[t][k]->y, rv);
                        st_na_face(f, rv, st);
                        glTexCoord2d(st[0], st[1]);
                        glVertex2f(tri[t][k]->x, tri[t][k]->y);
                    }
                }
            }
        glEnd();
    }
}
static void preparar_disco(SphereMap *s) {
    glViewport(s->smapOrigin[0], s->smapOrigin[1], s->smapTexDim, s->smapTexDim);
    glScissor(s->smapOrigin[0], s->smapOrigin[1], s->smapTexDim, s->smapTexDim);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(-1, 1, -1, 1, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
}
static void limpar_disco(SphereMap *s) {
    if (!(s->flags & SMAP_CLEAR_SMAP_TEXTURE)) return;
    glEnable(GL_SCISSOR_TEST);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
}
void smapGenSphereMapFromViewTexs(SphereMap *smap) {
    if (!smap) return;
    salvar_estado();
    preparar_disco(smap);
    limpar_disco(smap);
    desenhar_disco(smap, -1, 0);
    copiar_para_textura(smap->smapTexObj, smap->smapOrigin[0], smap->smapOrigin[1], smap->smapTexDim,
                        (smap->flags & SMAP_GENERATE_SMAP_MIPMAPS) != 0);
    restaurar_estado();
}
void smapGenSphereMap(SphereMap *smap) {
    smapGenViewTexs(smap);
    smapGenSphereMapFromViewTexs(smap);
}
void smapGenSphereMapWithOneViewTex(SphereMap *smap) {
    if (!smap) return;
    salvar_estado();
    preparar_disco(smap);
    limpar_disco(smap);
    restaurar_estado();
    for (int v = 0; v < 6; v++) {
        salvar_estado();
        desenhar_vista(smap, v);
        copiar_para_textura(smap->viewTexObj, smap->viewOrigin[0], smap->viewOrigin[1], smap->viewTexDim,
                            (smap->flags & SMAP_GENERATE_VIEW_MIPMAPS) != 0);
        preparar_disco(smap);
        desenhar_disco(smap, v, smap->viewTexObj);
        restaurar_estado();
    }
    salvar_estado();
    copiar_para_textura(smap->smapTexObj, smap->smapOrigin[0], smap->smapOrigin[1], smap->smapTexDim,
                        (smap->flags & SMAP_GENERATE_SMAP_MIPMAPS) != 0);
    restaurar_estado();
}
