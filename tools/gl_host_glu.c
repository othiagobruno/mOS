/*
 * Teste de host do subconjunto de imaging (userland/libsystem/gl_imaging.c) e da GLU que depende do GL
 * (glu_mipmap.c, glu_nurbs.c, gluOrtho2D/gluPickMatrix/gluUnProject4 de glu_mos.c), sobre o GL por software.
 * Chamado pelo tools/gl_host.c (gl_glu_host_tests); a linha de compilação está no tools/build.sh.
 */
#include "gl_int.h"
#include "gl_proto.h"

int printf(const char *, ...);
#define CHECK(c, ...) do { (*checks)++; if (!(c)) { (*fails)++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* a GLU pede o contexto CGL corrente para as variantes CTX; no teste não há CGL */
void *CGLGetCurrentContext(void) { return 0; }
int CGLSetCurrentContext(void *c) { (void)c; return 0; }

GLint gluScaleImage(GLenum, GLsizei, GLsizei, GLenum, const void *, GLsizei, GLsizei, GLenum, void *);
GLint gluBuild2DMipmaps(GLenum, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *);
GLint gluBuild1DMipmaps(GLenum, GLint, GLsizei, GLenum, GLenum, const void *);
GLint gluBuild2DMipmapLevels(GLenum, GLint, GLsizei, GLsizei, GLenum, GLenum, GLint, GLint, GLint, const void *);
void gluOrtho2D(double, double, double, double);
void gluPickMatrix(double, double, double, double, int *);
int gluUnProject4(double, double, double, double, const double *, const double *, const int *, double, double, double *, double *, double *, double *);
const GLubyte *gluErrorString(GLenum);
const GLubyte *gluGetString(GLenum);
void *gluNewNurbsRenderer(void);
void gluDeleteNurbsRenderer(void *);
void gluNurbsProperty(void *, GLenum, GLfloat);
void gluNurbsCallback(void *, GLenum, void (*)(void));
void gluNurbsCallbackData(void *, void *);
void gluBeginCurve(void *);
void gluNurbsCurve(void *, GLint, GLfloat *, GLint, GLfloat *, GLint, GLenum);
void gluEndCurve(void *);
void gluBeginSurface(void *);
void gluNurbsSurface(void *, GLint, GLfloat *, GLint, GLfloat *, GLint, GLint, GLfloat *, GLint, GLint, GLenum);
void gluEndSurface(void *);
void gluBeginTrim(void *);
void gluPwlCurve(void *, GLint, GLfloat *, GLint, GLenum);
void gluEndTrim(void *);

static gl_ctx_t *mk(int w, int h) {
    gl_ctx_t *C = gl_ctx_create(0, 0, 2, 1, w, h, 1, 1, 1, 1);
    gl_ctx_make_current(C);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    return C;
}
static void rd(int x, int y, u8 o[4]) { glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, o); }
static int nr(int a, int b, int t) { return a - b <= t && b - a <= t; }
static void at(int x, int y) {
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 16, 0, 16, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glRasterPos2i(x, y);
}

static void t_imaging(int *fails, int *checks) {
    gl_ctx_t *C = mk(16, 16);
    u8 o[4];
    /* tabela de cor invertida em RGB: vermelho vira ciano; o alfa passa direto */
    u8 tab[256 * 3];
    for (int i = 0; i < 256; i++) tab[i * 3] = tab[i * 3 + 1] = tab[i * 3 + 2] = (u8)(255 - i);
    glColorTable(GL_COLOR_TABLE, GL_RGB, 256, GL_RGB, GL_UNSIGNED_BYTE, tab);
    CHECK(glGetError() == GL_NO_ERROR, "glColorTable sem erro");
    GLint w = 0, fmt = 0;
    glGetColorTableParameteriv(GL_COLOR_TABLE, GL_COLOR_TABLE_WIDTH, &w);
    glGetColorTableParameteriv(GL_COLOR_TABLE, GL_COLOR_TABLE_FORMAT, &fmt);
    CHECK(w == 256 && fmt == GL_RGB, "parâmetros da tabela: %d %x", w, fmt);
    u8 back[256 * 3];
    glGetColorTable(GL_COLOR_TABLE, GL_RGB, GL_UNSIGNED_BYTE, back);
    CHECK(back[0] == 255 && back[3 * 200] == 55, "glGetColorTable devolve a tabela: %d %d", back[0], back[600]);
    glEnable(GL_COLOR_TABLE);
    CHECK(glIsEnabled(GL_COLOR_TABLE), "GL_COLOR_TABLE ligado");
    u8 red[4] = {255, 0, 0, 200};
    at(2, 2);
    glDrawPixels(1, 1, GL_RGBA, GL_UNSIGNED_BYTE, red);
    rd(2, 2, o);
    CHECK(o[0] == 0 && o[1] == 255 && o[2] == 255 && o[3] == 200, "tabela de cor no glDrawPixels: %d %d %d %d", o[0], o[1], o[2], o[3]);
    glDisable(GL_COLOR_TABLE);
    /* largura que não é potência de 2 e tabela grande demais */
    glColorTable(GL_COLOR_TABLE, GL_RGB, 3, GL_RGB, GL_UNSIGNED_BYTE, tab);
    CHECK(glGetError() == GL_INVALID_VALUE, "largura 3: GL_INVALID_VALUE");
    glColorTable(GL_PROXY_COLOR_TABLE, GL_RGBA, 4096, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    glGetColorTableParameteriv(GL_PROXY_COLOR_TABLE, GL_COLOR_TABLE_WIDTH, &w);
    CHECK(glGetError() == GL_NO_ERROR && w == 0, "proxy grande demais: largura 0 (%d)", w);

    /* convolução 3x3 média com REDUCE: 3x3 vira 1 pixel com a média */
    float box[9 * 4];
    for (int i = 0; i < 9 * 4; i++) box[i] = 1.0f / 9;
    glConvolutionFilter2D(GL_CONVOLUTION_2D, GL_RGBA, 3, 3, GL_RGBA, GL_FLOAT, box);
    GLint cw = 0, mode = 0;
    glGetConvolutionParameteriv(GL_CONVOLUTION_2D, GL_CONVOLUTION_WIDTH, &cw);
    glGetConvolutionParameteriv(GL_CONVOLUTION_2D, GL_CONVOLUTION_BORDER_MODE, &mode);
    CHECK(cw == 3 && mode == GL_REDUCE, "parâmetros da convolução: %d %x", cw, mode);
    u8 img[9 * 4];
    memset(img, 0, sizeof img);
    for (int i = 0; i < 9; i++) img[i * 4 + 3] = 255;
    img[4 * 4] = 255;                      /* só o centro é vermelho: média 255/9 = 28 */
    for (int i = 0; i < 9; i++) img[i * 4 + 1] = 90;  /* verde constante */
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_CONVOLUTION_2D);
    at(5, 5);
    glDrawPixels(3, 3, GL_RGBA, GL_UNSIGNED_BYTE, img);
    rd(5, 5, o);
    CHECK(nr(o[0], 28, 1) && o[1] == 90 && o[3] == 255, "convolução REDUCE: %d %d %d %d", o[0], o[1], o[2], o[3]);
    rd(6, 5, o);
    CHECK(o[0] == 0 && o[1] == 0, "REDUCE encolhe a imagem para 1x1: %d %d", o[0], o[1]);
    /* com REPLICATE_BORDER o tamanho fica 3x3 */
    glConvolutionParameteri(GL_CONVOLUTION_2D, GL_CONVOLUTION_BORDER_MODE, GL_REPLICATE_BORDER);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawPixels(3, 3, GL_RGBA, GL_UNSIGNED_BYTE, img);
    rd(7, 7, o);
    CHECK(nr(o[0], 28, 1) && o[1] == 90, "REPLICATE_BORDER mantém 3x3: %d %d", o[0], o[1]);
    glDisable(GL_CONVOLUTION_2D);

    /* matriz de cor: troca R e B (colunas da matriz em ordem de coluna) */
    float swap[16] = {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1};
    glMatrixMode(GL_COLOR);
    glLoadMatrixf(swap);
    glMatrixMode(GL_MODELVIEW);
    glClear(GL_COLOR_BUFFER_BIT);
    at(1, 1);
    glDrawPixels(1, 1, GL_RGBA, GL_UNSIGNED_BYTE, red);
    rd(1, 1, o);
    CHECK(o[0] == 0 && o[2] == 255, "matriz de cor troca R e B: %d %d %d", o[0], o[1], o[2]);
    glMatrixMode(GL_COLOR); glLoadIdentity(); glMatrixMode(GL_MODELVIEW);
    /* escala depois da matriz */
    glPixelTransferf(GL_POST_COLOR_MATRIX_GREEN_BIAS, 0.5f);
    GLfloat bias = 0;
    glGetFloatv(GL_POST_COLOR_MATRIX_GREEN_BIAS, &bias);
    CHECK(glGetError() == GL_NO_ERROR && bias == 0.5f, "GL_POST_COLOR_MATRIX_GREEN_BIAS: %f", bias);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawPixels(1, 1, GL_RGBA, GL_UNSIGNED_BYTE, red);
    rd(1, 1, o);
    CHECK(o[0] == 255 && nr(o[1], 128, 1), "viés pós-matriz: %d %d", o[0], o[1]);
    glPixelTransferf(GL_POST_COLOR_MATRIX_GREEN_BIAS, 0);

    /* histograma com sink: conta e não desenha */
    glHistogram(GL_HISTOGRAM, 4, GL_RGBA, GL_TRUE);
    glEnable(GL_HISTOGRAM);
    u8 four[4 * 4] = {0, 0, 0, 255, 255, 0, 0, 255, 255, 255, 0, 255, 90, 0, 0, 255};
    glClear(GL_COLOR_BUFFER_BIT);
    at(0, 0);
    glDrawPixels(4, 1, GL_RGBA, GL_UNSIGNED_BYTE, four);
    rd(1, 0, o);
    CHECK(o[0] == 0 && o[3] == 0, "sink: nada desenhado");
    GLuint hist[4 * 4];
    memset(hist, 0, sizeof hist);
    glGetHistogram(GL_HISTOGRAM, GL_TRUE, GL_RGBA, GL_UNSIGNED_INT, hist);
    /* R: 0, 1, 1, 0.35 -> caixas 0, 3, 3, 1 */
    CHECK(hist[0 * 4] == 1 && hist[1 * 4] == 1 && hist[3 * 4] == 2 && hist[3 * 4 + 3] == 4, "contagens: %u %u %u %u",
          hist[0], hist[4], hist[12], hist[15]);
    GLint sink = 0;
    glGetHistogramParameteriv(GL_HISTOGRAM, GL_HISTOGRAM_SINK, &sink);
    CHECK(sink == 1, "GL_HISTOGRAM_SINK");
    glGetHistogram(GL_HISTOGRAM, GL_FALSE, GL_RGBA, GL_UNSIGNED_INT, hist);
    CHECK(hist[12] == 0, "reset zerou o histograma");
    glDisable(GL_HISTOGRAM);
    /* minmax */
    glMinmax(GL_MINMAX, GL_RGBA, GL_FALSE);
    glEnable(GL_MINMAX);
    glDrawPixels(4, 1, GL_RGBA, GL_UNSIGNED_BYTE, four);
    float mm[8];
    glGetMinmax(GL_MINMAX, GL_TRUE, GL_RGBA, GL_FLOAT, mm);
    CHECK(mm[0] == 0 && mm[4] == 1 && mm[1] == 0 && mm[5] == 1, "minmax R/G: %f %f %f %f", mm[0], mm[4], mm[1], mm[5]);
    rd(1, 0, o);
    CHECK(o[0] == 255, "minmax sem sink desenha: %d", o[0]);
    glDisable(GL_MINMAX);
    CHECK(glGetError() == GL_NO_ERROR, "imaging sem erro pendente");
    gl_ctx_destroy(C);
    /* no perfil core os caps de imaging são inválidos */
    C = gl_ctx_create(0, 1, 4, 1, 4, 4, 1, 1, 1, 1);
    gl_ctx_make_current(C);
    glEnable(GL_HISTOGRAM);
    CHECK(glGetError() == GL_INVALID_ENUM, "core: GL_HISTOGRAM inválido");
    gl_ctx_destroy(C);
}

static void t_glu_mipmap(int *fails, int *checks) {
    gl_ctx_t *C = mk(8, 8);
    /* gluScaleImage: 2x2 -> 1x1 é a média; 1x1 -> 2x2 replica */
    u8 q[4 * 4] = {0, 0, 0, 255, 100, 0, 0, 255, 200, 0, 0, 255, 100, 40, 0, 255}, s[4 * 4];
    GLint r = gluScaleImage(GL_RGBA, 2, 2, GL_UNSIGNED_BYTE, q, 1, 1, GL_UNSIGNED_BYTE, s);
    CHECK(r == 0 && nr(s[0], 100, 1) && nr(s[1], 10, 1) && s[3] == 255, "gluScaleImage média: %d %d %d", s[0], s[1], s[3]);
    r = gluScaleImage(GL_RGBA, 1, 1, GL_UNSIGNED_BYTE, q + 4, 2, 2, GL_UNSIGNED_BYTE, s);
    CHECK(r == 0 && s[0] == 100 && s[12] == 100, "gluScaleImage replica: %d %d", s[0], s[12]);
    r = gluScaleImage(GL_RGBA, 2, 2, GL_BITMAP, q, 1, 1, GL_UNSIGNED_BYTE, s);
    CHECK(r == 100900, "GL_BITMAP em gluScaleImage: GLU_INVALID_ENUM (%d)", r);
    /* gluBuild2DMipmaps 4x4: níveis 4, 2, 1; o nível 2 é a média */
    u8 t4[16 * 4];
    for (int i = 0; i < 16; i++) { t4[i * 4] = (u8)(i < 8 ? 0 : 255); t4[i * 4 + 1] = 64; t4[i * 4 + 2] = 0; t4[i * 4 + 3] = 255; }
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    r = gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, 4, 4, GL_RGBA, GL_UNSIGNED_BYTE, t4);
    CHECK(r == 0 && glGetError() == GL_NO_ERROR, "gluBuild2DMipmaps: %d", r);
    GLint lw[3] = {0, 0, 0};
    for (int l = 0; l < 3; l++) glGetTexLevelParameteriv(GL_TEXTURE_2D, l, GL_TEXTURE_WIDTH, &lw[l]);
    CHECK(lw[0] == 4 && lw[1] == 2 && lw[2] == 1, "larguras dos níveis: %d %d %d", lw[0], lw[1], lw[2]);
    u8 top[4] = {0};
    glGetTexImage(GL_TEXTURE_2D, 2, GL_RGBA, GL_UNSIGNED_BYTE, top);
    CHECK(nr(top[0], 128, 1) && top[1] == 64, "nível 2 = média: %d %d", top[0], top[1]);
    u8 mid[2 * 2 * 4];
    glGetTexImage(GL_TEXTURE_2D, 1, GL_RGBA, GL_UNSIGNED_BYTE, mid);
    CHECK(mid[0] == 0 && mid[8] == 255, "nível 1 mantém as metades: %d %d", mid[0], mid[8]);
    /* tamanho que não é potência de 2: 5x3 começa em 4x2 */
    u8 t53[5 * 3 * 3];
    memset(t53, 77, sizeof t53);
    r = gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGB, 5, 3, GL_RGB, GL_UNSIGNED_BYTE, t53);
    GLint w0 = 0, h0 = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w0);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &h0);
    CHECK(r == 0 && w0 == 4 && h0 == 2, "5x3 -> nível 0 4x2: %d %d", w0, h0);
    /* gluBuild2DMipmapLevels só define base..max */
    r = gluBuild2DMipmapLevels(GL_TEXTURE_2D, GL_RGBA, 4, 4, GL_RGBA, GL_UNSIGNED_BYTE, 0, 1, 2, t4);
    CHECK(r == 0, "gluBuild2DMipmapLevels: %d", r);
    r = gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, 0, 4, GL_RGBA, GL_UNSIGNED_BYTE, t4);
    CHECK(r == 100901, "largura 0: GLU_INVALID_VALUE (%d)", r);
    r = gluBuild1DMipmaps(GL_TEXTURE_1D, GL_RGBA, 4, GL_RGBA, GL_UNSIGNED_BYTE, t4);
    CHECK(r == 0, "gluBuild1DMipmaps: %d", r);
    /* o estado de unpack do app volta como estava */
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 7);
    gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, t4);
    GLint rl = 0;
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &rl);
    CHECK(rl == 7, "GL_UNPACK_ROW_LENGTH restaurado: %d", rl);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    CHECK(glGetError() == GL_NO_ERROR, "mipmaps sem erro pendente");
    gl_ctx_destroy(C);
}

static void t_glu_matrices(int *fails, int *checks) {
    gl_ctx_t *C = mk(8, 8);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, 4, 0, 2);
    double m[16];
    glGetDoublev(GL_PROJECTION_MATRIX, m);
    CHECK(fabs(m[0] - 0.5) < 1e-6 && fabs(m[5] - 1) < 1e-6 && fabs(m[10] + 1) < 1e-6 && fabs(m[12] + 1) < 1e-6, "gluOrtho2D: %f %f %f", m[0], m[5], m[12]);
    glLoadIdentity();
    int vp[4] = {0, 0, 100, 100};
    gluPickMatrix(50, 50, 10, 10, vp);
    glGetDoublev(GL_PROJECTION_MATRIX, m);
    CHECK(fabs(m[0] - 10) < 1e-6 && fabs(m[5] - 10) < 1e-6 && fabs(m[12]) < 1e-6, "gluPickMatrix centrado: %f %f %f", m[0], m[5], m[12]);
    glLoadIdentity();
    gluPickMatrix(0, 0, 0, 10, vp);
    CHECK(glGetError() == GL_NO_ERROR, "gluPickMatrix com dx 0 não mexe");
    double id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, ox, oy, oz, ow;
    int ok = gluUnProject4(50, 50, 0.5, 1, id, id, vp, 0, 1, &ox, &oy, &oz, &ow);
    CHECK(ok && fabs(ox) < 1e-9 && fabs(oy) < 1e-9 && fabs(oz) < 1e-9 && fabs(ow - 1) < 1e-9, "gluUnProject4 no centro");
    CHECK(!strcmp((const char *)gluErrorString(100904), "invalid operation"), "gluErrorString(GLU_INVALID_OPERATION): %s", gluErrorString(100904));
    CHECK(gluGetString(100800) && !strncmp((const char *)gluGetString(100800), "1.3", 3), "gluGetString(GLU_VERSION)");
    gl_ctx_destroy(C);
}

/* NURBS no modo tesselador */
static int nb_n, nb_mode, nb_ends;
static float nb_v[1024][3];
static void nb_begin(GLenum m) { nb_mode = (int)m; }
static void nb_vertex(float *v) { if (nb_n < 1024) memcpy(nb_v[nb_n], v, 12); nb_n++; }
static void nb_end(void) { nb_ends++; }
static int nb_err;
static void nb_error(GLenum e) { nb_err = (int)e; }

static void t_glu_nurbs(int *fails, int *checks) {
    gl_ctx_t *C = mk(32, 32);
    void *n = gluNewNurbsRenderer();
    gluNurbsProperty(n, 100160, 100161);       /* GLU_NURBS_MODE = GLU_NURBS_TESSELLATOR */
    gluNurbsProperty(n, 100205, 100217);       /* GLU_SAMPLING_METHOD = GLU_DOMAIN_DISTANCE */
    gluNurbsProperty(n, 100206, 4);            /* GLU_U_STEP: 4 amostras por unidade */
    gluNurbsProperty(n, 100207, 4);
    gluNurbsCallback(n, 100164, (void (*)(void))nb_begin);
    gluNurbsCallback(n, 100165, (void (*)(void))nb_vertex);
    gluNurbsCallback(n, 100169, (void (*)(void))nb_end);
    gluNurbsCallback(n, 100103, (void (*)(void))nb_error);
    /* Bézier cúbica como NURBS: (0,0) (1,2) (3,2) (4,0); em t = 0.5 o ponto é (2, 1.5) */
    float k[8] = {0, 0, 0, 0, 1, 1, 1, 1};
    float cp[12] = {0, 0, 0, 1, 2, 0, 3, 2, 0, 4, 0, 0};
    gluBeginCurve(n);
    gluNurbsCurve(n, 8, k, 3, cp, 4, GL_MAP1_VERTEX_3);
    gluEndCurve(n);
    CHECK(nb_mode == GL_LINE_STRIP && nb_ends == 1, "curva: GL_LINE_STRIP (%x) e um END (%d)", nb_mode, nb_ends);
    CHECK(nb_n >= 3 && fabs(nb_v[0][0]) < 1e-5 && fabs(nb_v[nb_n - 1][0] - 4) < 1e-5, "curva: pontas (0,0) e (4,0): n=%d", nb_n);
    int mid = -1;
    for (int i = 0; i < nb_n && i < 1024; i++) if (fabs(nb_v[i][0] - 2) < 1e-4) mid = i;
    CHECK(mid >= 0 && fabs(nb_v[mid][1] - 1.5) < 1e-4, "curva: ponto do meio (2, 1.5)");
    /* superfície bilinear no quadrado [0,1]² com z = 0 */
    nb_n = nb_ends = 0;
    float sk[4] = {0, 0, 1, 1};
    float sc[12] = {0, 0, 0, 0, 1, 0, 1, 0, 0, 1, 1, 0};  /* (u, v): u varia de 2 em 2 pontos (sstride 6) */
    gluBeginSurface(n);
    gluNurbsSurface(n, 4, sk, 4, sk, 6, 3, sc, 2, 2, GL_MAP2_VERTEX_3);
    gluEndSurface(n);
    float minx = 9, maxx = -9, maxz = 0;
    for (int i = 0; i < nb_n && i < 1024; i++) {
        if (nb_v[i][0] < minx) minx = nb_v[i][0];
        if (nb_v[i][0] > maxx) maxx = nb_v[i][0];
        if (fabs(nb_v[i][2]) > maxz) maxz = (float)fabs(nb_v[i][2]);
    }
    CHECK(nb_n > 0 && nb_ends > 0 && fabs(minx) < 1e-5 && fabs(maxx - 1) < 1e-5 && maxz < 1e-6, "superfície bilinear: n=%d x=[%f, %f]", nb_n, minx, maxx);
    int full = nb_n;
    /* recorte: um furo horário no meio tira vértices */
    nb_n = nb_ends = 0;
    float outer[10] = {0, 0, 1, 0, 1, 1, 0, 1, 0, 0};
    float hole[10] = {0.25f, 0.25f, 0.25f, 0.75f, 0.75f, 0.75f, 0.75f, 0.25f, 0.25f, 0.25f};
    gluBeginSurface(n);
    gluNurbsSurface(n, 4, sk, 4, sk, 6, 3, sc, 2, 2, GL_MAP2_VERTEX_3);
    gluBeginTrim(n); gluPwlCurve(n, 5, outer, 2, 100210); gluEndTrim(n);
    gluBeginTrim(n); gluPwlCurve(n, 5, hole, 2, 100210); gluEndTrim(n);
    gluEndSurface(n);
    /* a saída recortada é em triângulos (a cheia é em faixas), então se compara a cobertura, não o número de vértices */
    int hole_hit = 0, corner = 0;
    for (int i = 0; i < nb_n && i < 1024; i++) {
        if (nb_v[i][0] > 0.3f && nb_v[i][0] < 0.7f && nb_v[i][1] > 0.3f && nb_v[i][1] < 0.7f) hole_hit = 1;
        if (fabs(nb_v[i][0] - 1) < 1e-5 && fabs(nb_v[i][1] - 1) < 1e-5) corner = 1;
    }
    CHECK(full > 0 && nb_n > 0 && corner && !hole_hit, "recorte com furo: %d vértices, canto (1,1) presente (%d), centro vazio (%d)", nb_n, corner, hole_hit);
    /* erro: ordem maior que o número de nós */
    nb_err = 0;
    gluBeginCurve(n);
    gluNurbsCurve(n, 2, k, 3, cp, 4, GL_MAP1_VERTEX_3);
    gluEndCurve(n);
    CHECK(nb_err >= 100251 && nb_err <= 100287, "erro de NURBS pelo callback: %d", nb_err);
    gluDeleteNurbsRenderer(n);
    /* modo renderizador: a superfície cobre a janela inteira */
    n = gluNewNurbsRenderer();
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 1, 0, 1, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glColor3f(1, 1, 1);
    gluBeginSurface(n);
    gluNurbsSurface(n, 4, sk, 4, sk, 6, 3, sc, 2, 2, GL_MAP2_VERTEX_3);
    gluEndSurface(n);
    u8 *buf = malloc(32 * 32 * 4);
    glReadPixels(0, 0, 32, 32, GL_RGBA, GL_UNSIGNED_BYTE, buf);
    int lit = 0;
    for (int i = 0; i < 32 * 32; i++) if (buf[i * 4] == 255) lit++;
    free(buf);
    CHECK(lit == 32 * 32, "modo renderizador preenche a janela: %d/1024", lit);
    gluDeleteNurbsRenderer(n);
    CHECK(glGetError() == GL_NO_ERROR, "nurbs sem erro de GL");
    gl_ctx_destroy(C);
}

void gl_glu_host_tests(int *fails, int *checks) {
    t_imaging(fails, checks);
    t_glu_mipmap(fails, checks);
    t_glu_matrices(fails, checks);
    t_glu_nurbs(fails, checks);
}
