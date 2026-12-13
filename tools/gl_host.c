/*
 * Teste de host do OpenGL por software do mOS (userland/libsystem/gl_*.c). Sem QEMU e sem GPU.
 * Cria contextos direto (gl_ctx_create), desenha e confere pixels com glReadPixels.
 *
 *   L=userland/libsystem
 *   gcc -std=gnu11 -O1 -w -fno-builtin -I tools/hostinc -I $L -o /tmp/gl_host tools/gl_host.c \
 *       $L/gl_ctx.c $L/gl_buf.c $L/gl_tex.c $L/gl_fbo.c $L/gl_raster.c $L/gl_ffp.c $L/gl_misc.c $L/gl_glsl.c \
 *       $L/mtltex.c $L/mtlshader.c $L/mtlexec.c $L/mslspirv.c -lm -lpthread && /tmp/gl_host
 */
#include "gl_int.h"
#include "gl_proto.h"

int printf(const char *, ...);
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* o mtlexec.c pede estes do libSystem */
int *__error(void) { static int e; return &e; }
int cx_fdprintf(int fd, const char *fmt, ...) { (void)fd; (void)fmt; return 0; }

static gl_ctx_t *mk(int core, int w, int h) {
    gl_ctx_t *C = gl_ctx_create(0, core, core ? 4 : 2, 1, w, h, 1, 1, 1, 1);
    gl_ctx_make_current(C);
    return C;
}
static void px(int x, int y, u8 o[4]) { glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, o); }
static int near(int a, int b, int t) { return a - b <= t && b - a <= t; }

static void t_clear_and_state(void) {
    gl_ctx_t *C = mk(0, 32, 32);
    CHECK(!strcmp((const char *)glGetString(GL_VERSION), "2.1 mOS-1.0"), "versão compat");
    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    CHECK(vp[2] == 32 && vp[3] == 32, "viewport inicial %d %d", vp[2], vp[3]);
    glClearColor(1, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    u8 o[4];
    px(5, 5, o);
    CHECK(o[0] == 255 && o[1] == 0 && o[2] == 0 && o[3] == 255, "clear vermelho: %d %d %d %d", o[0], o[1], o[2], o[3]);
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, 0, 8, 8);
    glClearColor(0, 1, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    px(2, 2, o);
    CHECK(o[1] == 255 && o[0] == 0, "scissor dentro");
    px(20, 20, o);
    CHECK(o[0] == 255 && o[1] == 0, "scissor fora");
    glDisable(GL_SCISSOR_TEST);
    CHECK(glGetError() == GL_NO_ERROR, "sem erro");
    glEnable(0x1234);
    CHECK(glGetError() == GL_INVALID_ENUM, "enum inválido");
    gl_ctx_destroy(C);
}

static void t_triangle_ffp(void) {
    gl_ctx_t *C = mk(0, 32, 32);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, 32, 0, 32, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glBegin(GL_TRIANGLES);
    glColor3f(1, 1, 1);
    glVertex2f(0, 0);
    glVertex2f(32, 0);
    glVertex2f(0, 32);
    glEnd();
    /* metade de baixo-esquerda do quadrado: 32*32/2 menos a diagonal pela regra top-left */
    u8 *buf = malloc(32 * 32 * 4);
    glReadPixels(0, 0, 32, 32, GL_RGBA, GL_UNSIGNED_BYTE, buf);
    int n = 0;
    for (int i = 0; i < 32 * 32; i++) if (buf[i * 4] == 255) n++;
    CHECK(n == 496, "cobertura do triângulo: %d (esperado 496)", n);
    free(buf);
    /* cor interpolada */
    glClear(GL_COLOR_BUFFER_BIT);
    glBegin(GL_QUADS);
    glColor3f(1, 0, 0); glVertex2f(0, 0);
    glColor3f(1, 0, 0); glVertex2f(32, 0);
    glColor3f(0, 0, 1); glVertex2f(32, 32);
    glColor3f(0, 0, 1); glVertex2f(0, 32);
    glEnd();
    u8 o[4];
    px(16, 0, o);
    CHECK(o[0] > 240 && o[2] < 15, "gradiente embaixo %d %d %d", o[0], o[1], o[2]);
    px(16, 31, o);
    CHECK(o[2] > 240 && o[0] < 15, "gradiente em cima %d %d %d", o[0], o[1], o[2]);
    px(16, 16, o);
    CHECK(near(o[0], 124, 4) && near(o[2], 131, 4), "gradiente no meio %d %d %d", o[0], o[1], o[2]);
    /* flat: último vértice */
    glShadeModel(GL_FLAT);
    glBegin(GL_TRIANGLES);
    glColor3f(1, 0, 0); glVertex2f(0, 0);
    glColor3f(0, 1, 0); glVertex2f(32, 0);
    glColor3f(0, 0, 1); glVertex2f(0, 32);
    glEnd();
    px(4, 4, o);
    CHECK(o[2] == 255 && o[0] == 0 && o[1] == 0, "flat com o último vértice %d %d %d", o[0], o[1], o[2]);
    glShadeModel(GL_SMOOTH);
    gl_ctx_destroy(C);
}

static void t_depth_stencil_blend(void) {
    gl_ctx_t *C = mk(0, 16, 16);
    glClearColor(0, 0, 0, 0);
    glClearDepth(1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    /* perto (z = -0.5 -> 0.25) verde, depois longe vermelho: o verde fica */
    glColor3f(0, 1, 0);
    glRectf(-1, -1, 1, 1);   /* z = 0 -> 0.5 */
    glBegin(GL_QUADS);
    glColor3f(1, 0, 0);
    glVertex3f(-1, -1, 0.5f); glVertex3f(1, -1, 0.5f); glVertex3f(1, 1, 0.5f); glVertex3f(-1, 1, 0.5f);
    glEnd();
    u8 o[4];
    px(8, 8, o);
    CHECK(o[1] == 255 && o[0] == 0, "depth: o mais perto fica %d %d %d", o[0], o[1], o[2]);
    float d;
    glReadPixels(8, 8, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &d);
    CHECK(d > 0.49f && d < 0.51f, "profundidade lida %f", d);
    glDisable(GL_DEPTH_TEST);
    /* stencil: marca metade esquerda, depois desenha só onde é 1 */
    glEnable(GL_STENCIL_TEST);
    glStencilFunc(GL_ALWAYS, 1, 0xff);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    glColorMask(0, 0, 0, 0);
    glRectf(-1, -1, 0, 1);
    glColorMask(1, 1, 1, 1);
    glStencilFunc(GL_EQUAL, 1, 0xff);
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    glColor3f(0, 0, 1);
    glRectf(-1, -1, 1, 1);
    glDisable(GL_STENCIL_TEST);
    px(2, 8, o);
    CHECK(o[2] == 255, "stencil passa na esquerda %d %d %d", o[0], o[1], o[2]);
    px(13, 8, o);
    CHECK(o[2] == 0 && o[1] == 255, "stencil barra na direita %d %d %d", o[0], o[1], o[2]);
    /* blend alfa */
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1, 1, 1, 0.5f);
    glRectf(-1, -1, 1, 1);
    glDisable(GL_BLEND);
    px(8, 8, o);
    CHECK(near(o[0], 128, 1), "blend 50%% %d", o[0]);
    gl_ctx_destroy(C);
}

static void t_texture(void) {
    gl_ctx_t *C = mk(0, 8, 8);
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    /* 2x2: linha de baixo vermelho, verde; linha de cima azul, branco */
    u8 img[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, img);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(-1, -1);
    glTexCoord2f(1, 0); glVertex2f(1, -1);
    glTexCoord2f(1, 1); glVertex2f(1, 1);
    glTexCoord2f(0, 1); glVertex2f(-1, 1);
    glEnd();
    u8 o[4];
    px(1, 1, o);
    CHECK(o[0] == 255 && o[1] == 0 && o[2] == 0, "texel baixo-esq %d %d %d", o[0], o[1], o[2]);
    px(6, 1, o);
    CHECK(o[1] == 255 && o[0] == 0, "texel baixo-dir %d %d %d", o[0], o[1], o[2]);
    px(1, 6, o);
    CHECK(o[2] == 255 && o[0] == 0, "texel cima-esq %d %d %d", o[0], o[1], o[2]);
    /* modulate com a cor */
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glColor3f(0.5f, 0.5f, 0.5f);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(-1, -1);
    glTexCoord2f(1, 0); glVertex2f(1, -1);
    glTexCoord2f(1, 1); glVertex2f(1, 1);
    glTexCoord2f(0, 1); glVertex2f(-1, 1);
    glEnd();
    px(6, 6, o);
    CHECK(near(o[0], 128, 1) && near(o[1], 128, 1), "modulate %d %d %d", o[0], o[1], o[2]);
    /* luminância: o swizzle reconstrói rgb */
    u8 lum[1] = {200};
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 1, 1, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, lum);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glRectf(-1, -1, 1, 1);
    px(4, 4, o);
    CHECK(o[0] == 200 && o[1] == 200 && o[2] == 200, "luminância %d %d %d %d", o[0], o[1], o[2], o[3]);
    /* glGetTexImage com BGRA */
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, img);
    u8 back[64];
    glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, back);
    CHECK(back[0] == 0 && back[2] == 255 && back[4 + 1] == 255, "glGetTexImage BGRA");
    /* DXT1: bloco de uma cor (c0 = c1 = vermelho 565) */
    u8 blk[8] = {0x00, 0xf8, 0x00, 0xf8, 0, 0, 0, 0};
    glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGB_S3TC_DXT1_EXT, 4, 4, 0, 8, blk);
    glDisable(GL_TEXTURE_2D);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, back);
    CHECK(back[0] == 255 && back[1] == 0 && back[2] == 0 && back[3] == 255, "DXT1 %d %d %d %d", back[0], back[1], back[2], back[3]);
    CHECK(glGetError() == GL_NO_ERROR, "texturas sem erro");
    gl_ctx_destroy(C);
}

static void t_fbo(void) {
    gl_ctx_t *C = mk(0, 8, 8);
    GLuint tex, fbo;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    CHECK(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "fbo completo");
    glViewport(0, 0, 4, 4);
    glClearColor(0, 0, 1, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    u8 o[4];
    px(3, 3, o);
    CHECK(o[2] == 255 && o[0] == 0, "fbo limpo de azul");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    u8 t[64];
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, t);
    CHECK(t[2] == 255 && t[60 + 2] == 255, "textura do fbo recebeu o clear");
    /* blit 4x4 -> 8x8 */
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, 4, 4, 0, 0, 8, 8, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    px(7, 7, o);
    CHECK(o[2] == 255, "blit para a janela");
    /* renderbuffer de profundidade */
    GLuint rb;
    glGenRenderbuffers(1, &rb);
    glBindRenderbuffer(GL_RENDERBUFFER, rb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, 4, 4);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb);
    CHECK(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "fbo com depth completo");
    glDeleteFramebuffers(1, &fbo);
    CHECK(glGetError() == GL_NO_ERROR, "fbo sem erro");
    gl_ctx_destroy(C);
}

static void t_lists_and_lighting(void) {
    gl_ctx_t *C = mk(0, 8, 8);
    GLuint l = glGenLists(1);
    glNewList(l, GL_COMPILE);
    glColor3f(1, 1, 0);
    glRectf(-1, -1, 1, 1);
    glEndList();
    glClear(GL_COLOR_BUFFER_BIT);
    u8 o[4];
    px(4, 4, o);
    CHECK(o[0] == 0, "GL_COMPILE não desenha");
    glCallList(l);
    px(4, 4, o);
    CHECK(o[0] == 255 && o[1] == 255 && o[2] == 0, "lista desenha %d %d %d", o[0], o[1], o[2]);
    /* luz difusa de frente: n·l = 1 -> material difuso 0.8 * luz 1 + ambiente 0.2*0.2 */
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glNormal3f(0, 0, 1);
    glRectf(-1, -1, 1, 1);
    px(4, 4, o);
    CHECK(near(o[0], 214, 2), "luz difusa %d", o[0]);
    glDisable(GL_LIGHTING);
    /* fog linear total */
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, 0);
    glFogf(GL_FOG_END, 0.0001f);
    float fc[4] = {0, 1, 1, 1};
    glFogfv(GL_FOG_COLOR, fc);
    glColor3f(1, 0, 0);
    glBegin(GL_QUADS);
    glVertex3f(-1, -1, -0.5f); glVertex3f(1, -1, -0.5f); glVertex3f(1, 1, -0.5f); glVertex3f(-1, 1, -0.5f);
    glEnd();
    glDisable(GL_FOG);
    px(4, 4, o);
    CHECK(o[0] == 0 && o[1] == 255, "fog %d %d %d", o[0], o[1], o[2]);
    /* seleção */
    GLuint sel[16];
    glSelectBuffer(16, sel);
    glRenderMode(GL_SELECT);
    glInitNames();
    glPushName(7);
    glRectf(-1, -1, 1, 1);
    GLint hits = glRenderMode(GL_RENDER);
    CHECK(hits == 1 && sel[0] == 1 && sel[3] == 7, "seleção: %d hits, nome %u", hits, sel[3]);
    CHECK(glGetError() == GL_NO_ERROR, "listas sem erro");
    gl_ctx_destroy(C);
}

static void t_arrays(void) {
    gl_ctx_t *C = mk(0, 8, 8);
    float v[] = {-1, -1, 1, -1, 1, 1, -1, 1};
    u8 c[] = {255, 0, 255, 255, 255, 0, 255, 255, 255, 0, 255, 255, 255, 0, 255, 255};
    u16 idx[] = {0, 1, 2, 0, 2, 3};
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, v);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, c);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx);
    u8 o[4];
    px(4, 4, o);
    CHECK(o[0] == 255 && o[2] == 255 && o[1] == 0, "arrays de cliente %d %d %d", o[0], o[1], o[2]);
    /* VBO + EBO */
    GLuint b[2];
    glGenBuffers(2, b);
    glBindBuffer(GL_ARRAY_BUFFER, b[0]);
    glBufferData(GL_ARRAY_BUFFER, sizeof v, v, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof idx, idx, GL_STATIC_DRAW);
    glVertexPointer(2, GL_FLOAT, 0, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisableClientState(GL_COLOR_ARRAY);
    glColor3f(0, 1, 0);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, 0);
    px(4, 4, o);
    CHECK(o[1] == 255 && o[0] == 0, "VBO/EBO %d %d %d", o[0], o[1], o[2]);
    /* VAO do APPLE_vertex_array_object guarda os arrays de cliente; o VBO apagado fora do bind continua vivo */
    GLuint vao, vb2;
    glGenVertexArraysAPPLE(1, &vao);
    glBindVertexArrayAPPLE(vao);
    glGenBuffers(1, &vb2);
    glBindBuffer(GL_ARRAY_BUFFER, vb2);
    glBufferData(GL_ARRAY_BUFFER, sizeof v, v, GL_STATIC_DRAW);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArrayAPPLE(0);
    glDeleteBuffers(1, &vb2);
    glBindVertexArrayAPPLE(vao);
    glColor3f(1, 1, 1);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    px(4, 4, o);
    CHECK(o[0] == 255 && o[1] == 255, "buffer apagado ainda referenciado pelo VAO %d %d %d", o[0], o[1], o[2]);
    glBindVertexArrayAPPLE(0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b[1]);
    float *m = glMapBufferRange(GL_ELEMENT_ARRAY_BUFFER, 0, 4, GL_MAP_READ_BIT);
    CHECK(m && ((u16 *)m)[1] == 1, "map do EBO");
    glUnmapBuffer(GL_ELEMENT_ARRAY_BUFFER);
    CHECK(glGetError() == GL_NO_ERROR, "arrays sem erro");
    gl_ctx_destroy(C);
}

static void t_eval_accum(void) {
    gl_ctx_t *C = mk(0, 16, 16);
    /* mapa 2D bilinear cobrindo a janela, com cor do vermelho (embaixo) ao azul (em cima) */
    float ctl[] = {-1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0};
    float col[] = {1, 0, 0, 1, 1, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 1};
    glMap2f(GL_MAP2_VERTEX_3, 0, 1, 3, 2, 0, 1, 6, 2, ctl);
    glMap2f(GL_MAP2_COLOR_4, 0, 1, 4, 2, 0, 1, 8, 2, col);
    glEnable(GL_MAP2_VERTEX_3);
    glEnable(GL_MAP2_COLOR_4);
    glMapGrid2f(4, 0, 1, 4, 0, 1);
    glEvalMesh2(GL_FILL, 0, 4, 0, 4);
    u8 o[4];
    px(8, 1, o);
    CHECK(o[0] > 200 && o[2] < 40, "avaliador 2D embaixo %d %d %d", o[0], o[1], o[2]);
    px(8, 14, o);
    CHECK(o[2] > 200 && o[0] < 40, "avaliador 2D em cima %d %d %d", o[0], o[1], o[2]);
    GLint ord[2] = {0, 0};
    glGetMapiv(GL_MAP2_VERTEX_3, GL_ORDER, ord);
    CHECK(ord[0] == 2 && ord[1] == 2, "glGetMap ordem %d %d", ord[0], ord[1]);
    CHECK(C->cur_col[0] == 1 && C->cur_col[2] == 1, "a cor corrente não muda com o avaliador");
    /* curva quadrática de Bézier: ponto do meio */
    float q[] = {0, 0, 0, 1, 2, 0, 2, 0, 0};
    glMap1f(GL_MAP1_VERTEX_3, 0, 1, 3, 3, q);
    glGetMapfv(GL_MAP1_VERTEX_3, GL_COEFF, ctl);
    CHECK(ctl[4] == 2, "glGetMap coeficientes");
    /* acumulação: média de vermelho e verde */
    glDisable(GL_MAP2_VERTEX_3);
    glClearColor(1, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_ACCUM_BUFFER_BIT);
    glAccum(GL_LOAD, 0.5f);
    glClearColor(0, 1, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glAccum(GL_ACCUM, 0.5f);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    glAccum(GL_RETURN, 1.0f);
    px(3, 3, o);
    CHECK(near(o[0], 128, 1) && near(o[1], 128, 1) && o[2] == 0, "glAccum média %d %d %d", o[0], o[1], o[2]);
    CHECK(glGetError() == GL_NO_ERROR, "avaliadores e acumulação sem erro");
    gl_ctx_destroy(C);
}

static void t_arb_programs(void) {
    gl_ctx_t *C = mk(0, 8, 8);
    const char *vp =
        "!!ARBvp1.0\n"
        "PARAM mvp[4] = { state.matrix.mvp };\n"
        "ATTRIB p = vertex.position;\n"
        "TEMP t;\n"
        "DP4 result.position.x, mvp[0], p;\n"
        "DP4 result.position.y, mvp[1], p;\n"
        "DP4 result.position.z, mvp[2], p;\n"
        "DP4 result.position.w, mvp[3], p;\n"
        "MOV result.color, vertex.color;\n"
        "MOV result.texcoord[0], vertex.texcoord[0];\n"
        "END\n";
    const char *fp =
        "!!ARBfp1.0\n"
        "PARAM k = program.local[0];\n"
        "TEMP t, c;\n"
        "TEX t, fragment.texcoord[0], texture[0], 2D;\n"
        "SUB c, fragment.texcoord[0].x, 0.75;\n"
        "KIL -c.x;\n"
        "MUL_SAT result.color, t, k;\n"
        "END\n";
    GLuint ids[2];
    glGenProgramsARB(2, ids);
    glBindProgramARB(GL_VERTEX_PROGRAM_ARB, ids[0]);
    glProgramStringARB(GL_VERTEX_PROGRAM_ARB, GL_PROGRAM_FORMAT_ASCII_ARB, (GLsizei)strlen(vp), vp);
    GLint pos = 0;
    glGetIntegerv(GL_PROGRAM_ERROR_POSITION_ARB, &pos);
    CHECK(pos == -1, "vp aceito (erro %d: %s)", pos, glGetString(GL_PROGRAM_ERROR_STRING_ARB));
    glBindProgramARB(GL_FRAGMENT_PROGRAM_ARB, ids[1]);
    glProgramStringARB(GL_FRAGMENT_PROGRAM_ARB, GL_PROGRAM_FORMAT_ASCII_ARB, (GLsizei)strlen(fp), fp);
    glGetIntegerv(GL_PROGRAM_ERROR_POSITION_ARB, &pos);
    CHECK(pos == -1, "fp aceito (erro %d: %s)", pos, glGetString(GL_PROGRAM_ERROR_STRING_ARB));
    glProgramLocalParameter4fARB(GL_FRAGMENT_PROGRAM_ARB, 0, 1, 0.5f, 2, 1);
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    u8 img[4] = {200, 200, 100, 255};
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, img);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glEnable(GL_VERTEX_PROGRAM_ARB);
    glEnable(GL_FRAGMENT_PROGRAM_ARB);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(-1, -1);
    glTexCoord2f(1, 0); glVertex2f(1, -1);
    glTexCoord2f(1, 1); glVertex2f(1, 1);
    glTexCoord2f(0, 1); glVertex2f(-1, 1);
    glEnd();
    u8 o[4];
    px(1, 4, o);
    CHECK(o[0] == 200 && o[1] == 100 && o[2] == 200, "ARB fp: textura * local, saturado %d %d %d", o[0], o[1], o[2]);
    px(7, 4, o);
    CHECK(o[0] == 0 && o[1] == 0, "ARB fp: KIL depois de 0.75 %d %d %d", o[0], o[1], o[2]);
    CHECK(glGetError() == GL_NO_ERROR, "ARB sem erro GL");
    const char *bad = "!!ARBvp1.0\nMOV result.position, nada;\nEND\n";
    glProgramStringARB(GL_VERTEX_PROGRAM_ARB, GL_PROGRAM_FORMAT_ASCII_ARB, (GLsizei)strlen(bad), bad);
    glGetIntegerv(GL_PROGRAM_ERROR_POSITION_ARB, &pos);
    CHECK(glGetError() == GL_INVALID_OPERATION && pos > 0, "erro de sintaxe com posição %d", pos);
    GLint len = 0;
    glGetProgramivARB(GL_VERTEX_PROGRAM_ARB, GL_PROGRAM_LENGTH_ARB, &len);
    CHECK(len == (GLint)strlen(vp), "o programa anterior continua (%d)", len);
    gl_ctx_destroy(C);
}

/* pontilhado de linha (padrão e fator, contador contínuo no strip e reiniciado em GL_LINES) e de polígono */
static void t_stipple(void) {
    gl_ctx_t *C = mk(0, 32, 32);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, 32, 0, 32, -1, 1);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glColor3f(1, 1, 1);
    glEnable(GL_LINE_STIPPLE);
    glLineStipple(2, 0x0F0F);
    GLint v = 0;
    glGetIntegerv(GL_LINE_STIPPLE_PATTERN, &v);
    CHECK(v == 0x0F0F, "GL_LINE_STIPPLE_PATTERN %x", v);
    glGetIntegerv(GL_LINE_STIPPLE_REPEAT, &v);
    CHECK(v == 2, "GL_LINE_STIPPLE_REPEAT %d", v);
    glBegin(GL_LINE_STRIP);
    glVertex2f(0, 4.5f); glVertex2f(8, 4.5f); glVertex2f(32, 4.5f);
    glEnd();
    u8 o[4];
    int on[4];
    for (int k = 0; k < 4; k++) { px(2 + 8 * k, 4, o); on[k] = o[0] > 128; }
    CHECK(on[0] && !on[1] && on[2] && !on[3], "strip: 8 acesos, 8 apagados (%d %d %d %d)", on[0], on[1], on[2], on[3]);
    /* GL_LINES: cada segmento recomeça o contador */
    glBegin(GL_LINES);
    glVertex2f(0, 10.5f); glVertex2f(8, 10.5f); glVertex2f(8, 10.5f); glVertex2f(32, 10.5f);
    glEnd();
    px(10, 10, o);
    CHECK(o[0] > 128, "GL_LINES recomeça o padrão no segundo segmento");
    px(18, 10, o);
    CHECK(o[0] < 128, "segundo segmento apagado de 16 a 23");
    glDisable(GL_LINE_STIPPLE);
    /* polígono: colunas pares acesas (0xAA com MSB primeiro); metade de baixo com o bit menos significativo primeiro */
    GLubyte m[128];
    for (int i = 0; i < 128; i++) m[i] = 0xAA;
    glPolygonStipple(m);
    glEnable(GL_POLYGON_STIPPLE);
    glClear(GL_COLOR_BUFFER_BIT);
    glRectf(0, 0, 32, 32);
    px(4, 20, o);
    int a = o[0] > 128;
    px(5, 20, o);
    CHECK(a && o[0] < 128, "máscara MSB primeiro: x par aceso, ímpar apagado");
    glPixelStorei(GL_UNPACK_LSB_FIRST, 1);
    glPolygonStipple(m);
    glPixelStorei(GL_UNPACK_LSB_FIRST, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    glRectf(0, 0, 32, 32);
    px(4, 20, o);
    a = o[0] > 128;
    px(5, 20, o);
    CHECK(!a && o[0] > 128, "LSB_FIRST inverte a ordem dos bits");
    GLubyte back[128] = {0};
    glGetPolygonStipple(back);
    CHECK(back[0] == 0x55 && back[127] == 0x55, "glGetPolygonStipple devolve MSB primeiro (%x)", back[0]);
    glPushAttrib(GL_POLYGON_STIPPLE_BIT | GL_LINE_BIT);
    glLineStipple(1, 0x1234);
    glPolygonStipple(m);
    glPopAttrib();
    glGetIntegerv(GL_LINE_STIPPLE_PATTERN, &v);
    glGetPolygonStipple(back);
    CHECK(v == 0x0F0F && back[0] == 0x55, "glPopAttrib restaura os pontilhados");
    /* lista de exibição guarda a máscara já desempacotada */
    GLuint L = glGenLists(1);
    glNewList(L, GL_COMPILE);
    glPolygonStipple(m);
    glEndList();
    glPixelStorei(GL_UNPACK_LSB_FIRST, 1);
    glCallList(L);
    glPixelStorei(GL_UNPACK_LSB_FIRST, 0);
    glGetPolygonStipple(back);
    CHECK(back[0] == 0xAA, "lista com a máscara do momento da compilação (%x)", back[0]);
    CHECK(glGetError() == GL_NO_ERROR, "sem erro no pontilhado");
    gl_ctx_destroy(C);
}

/* KHR_debug, EXT_debug_label e EXT_debug_marker */
void glObjectLabel(GLenum, GLuint, GLsizei, const GLchar *);
void glGetObjectLabel(GLenum, GLuint, GLsizei, GLsizei *, GLchar *);
void glPushDebugGroup(GLenum, GLuint, GLsizei, const GLchar *);
void glPopDebugGroup(void);
void glDebugMessageInsert(GLenum, GLenum, GLuint, GLenum, GLsizei, const GLchar *);
void glDebugMessageControl(GLenum, GLenum, GLenum, GLsizei, const GLuint *, GLboolean);
void glDebugMessageCallback(GLDEBUGPROC, const void *);
GLuint glGetDebugMessageLog(GLuint, GLsizei, GLenum *, GLenum *, GLuint *, GLenum *, GLsizei *, GLchar *);
char *strncpy(char *, const char *, unsigned long);
static int cb_n; static GLenum cb_type; static GLuint cb_id; static const void *cb_user; static char cb_msg[64];
static void dbg_cb(GLenum s, GLenum t, GLuint id, GLenum sev, GLsizei len, const char *m, const void *u) {
    (void)s; (void)sev; (void)len;
    cb_n++; cb_type = t; cb_id = id; cb_user = u;
    strncpy(cb_msg, m, sizeof cb_msg - 1);
}
static void t_debug(void) {
    gl_ctx_t *C = mk(0, 8, 8);
    GLint v = 0;
    glGetIntegerv(GL_MAX_LABEL_LENGTH, &v);
    CHECK(v == 256, "GL_MAX_LABEL_LENGTH %d", v);
    /* rótulos: KHR e EXT no mesmo lugar; apagar o objeto apaga o rótulo */
    GLuint b;
    glGenBuffers(1, &b);
    glBindBuffer(GL_ARRAY_BUFFER, b);
    glObjectLabel(GL_BUFFER, b, -1, "vertices");
    char out[32] = {0};
    GLsizei len = 0;
    glGetObjectLabelEXT(GL_BUFFER_OBJECT_EXT, b, sizeof out, &len, out);
    CHECK(len == 8 && !strcmp(out, "vertices"), "rótulo do buffer '%s' %d", out, len);
    glGetObjectLabel(GL_BUFFER, b, 4, &len, out);
    CHECK(len == 3 && !strcmp(out, "ver"), "rótulo cortado no bufSize '%s'", out);
    GLuint sh = glCreateShader(GL_VERTEX_SHADER);
    glLabelObjectEXT(GL_SHADER_OBJECT_EXT, sh, 0, "vs");
    glGetObjectLabel(GL_SHADER, sh, sizeof out, &len, out);
    CHECK(!strcmp(out, "vs"), "rótulo do shader pelo EXT");
    glGetObjectLabel(GL_PROGRAM, sh, sizeof out, &len, out);
    CHECK(glGetError() == GL_INVALID_VALUE, "shader não é programa");
    glDeleteBuffers(1, &b);
    glGenBuffers(1, &b);
    glBindBuffer(GL_ARRAY_BUFFER, b);
    glGetObjectLabel(GL_BUFFER, b, sizeof out, &len, out);
    CHECK(len == 0 && out[0] == 0, "buffer novo sem o rótulo do apagado");
    glObjectLabel(GL_TEXTURE, 999, -1, "x");
    CHECK(glGetError() == GL_INVALID_VALUE, "rótulo de objeto que não existe");
    glObjectLabel(0x1234, b, -1, "x");
    CHECK(glGetError() == GL_INVALID_ENUM, "tipo de objeto inválido");
    /* log: desligado não guarda; ligado guarda erros e mensagens da aplicação */
    glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_OTHER, 7, GL_DEBUG_SEVERITY_HIGH, -1, "antes");
    glGetIntegerv(GL_DEBUG_LOGGED_MESSAGES, &v);
    CHECK(v == 0, "GL_DEBUG_OUTPUT desligado não registra (%d)", v);
    glEnable(GL_DEBUG_OUTPUT);
    glEnable(0x1234);
    (void)glGetError();
    glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_OTHER, 7, GL_DEBUG_SEVERITY_HIGH, -1, "ola");
    glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_OTHER, 8, GL_DEBUG_SEVERITY_LOW, -1, "baixa");
    glGetIntegerv(GL_DEBUG_LOGGED_MESSAGES, &v);
    CHECK(v == 2, "erro + mensagem no log, severidade baixa desligada (%d)", v);
    GLenum src[4], typ[4], sev[4];
    GLuint ids[4];
    GLsizei lens[4];
    char log[512];
    GLuint got = glGetDebugMessageLog(4, sizeof log, src, typ, ids, sev, lens, log);
    CHECK(got == 2 && src[0] == GL_DEBUG_SOURCE_API && typ[0] == GL_DEBUG_TYPE_ERROR && ids[0] == GL_INVALID_ENUM, "erro do GL vira mensagem da API");
    CHECK(got == 2 && ids[1] == 7 && !strcmp(log + lens[0], "ola"), "mensagem da aplicação no log");
    /* controle por id e grupos herdando o controle */
    GLuint seven = 7;
    glDebugMessageControl(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_OTHER, GL_DONT_CARE, 1, &seven, GL_FALSE);
    glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 1, -1, "passo");
    glGetIntegerv(GL_DEBUG_GROUP_STACK_DEPTH, &v);
    CHECK(v == 2, "profundidade do grupo %d", v);
    glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_OTHER, 7, GL_DEBUG_SEVERITY_HIGH, -1, "calada");
    glDebugMessageControl(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_OTHER, GL_DONT_CARE, 1, &seven, GL_TRUE);
    glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_OTHER, 7, GL_DEBUG_SEVERITY_HIGH, -1, "no grupo");
    glPopDebugGroup();
    glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_OTHER, 7, GL_DEBUG_SEVERITY_HIGH, -1, "calada de novo");
    got = glGetDebugMessageLog(4, sizeof log, src, typ, ids, sev, lens, log);
    CHECK(got == 3 && typ[0] == GL_DEBUG_TYPE_PUSH_GROUP && typ[1] == GL_DEBUG_TYPE_OTHER && typ[2] == GL_DEBUG_TYPE_POP_GROUP,
          "push, mensagem do grupo, pop (%u: %x %x %x)", got, typ[0], typ[1], typ[2]);
    glPopDebugGroup();
    CHECK(glGetError() == GL_STACK_UNDERFLOW, "pop sem grupo");
    (void)glGetDebugMessageLog(4, sizeof log, src, typ, ids, sev, lens, log);
    /* callback no lugar do log; marcador do EXT */
    glDebugMessageCallback(dbg_cb, (void *)0x55);
    void *p = 0;
    glGetPointerv(GL_DEBUG_CALLBACK_FUNCTION, &p);
    CHECK(p == (void *)dbg_cb, "GL_DEBUG_CALLBACK_FUNCTION");
    glInsertEventMarkerEXT(0, "quadro");
    CHECK(cb_n == 1 && cb_type == GL_DEBUG_TYPE_MARKER && !strcmp(cb_msg, "quadro") && cb_user == (void *)0x55, "marcador do EXT no callback");
    glPushGroupMarkerEXT(0, "cena");
    glPopGroupMarkerEXT();
    CHECK(cb_n == 3 && cb_type == GL_DEBUG_TYPE_POP_GROUP && !strcmp(cb_msg, "cena"), "grupo do EXT");
    glBindTexture(0x1234, 0);
    CHECK(cb_n == 4 && cb_type == GL_DEBUG_TYPE_ERROR && cb_id == GL_INVALID_ENUM, "erro no callback");
    (void)glGetError();
    glGetIntegerv(GL_DEBUG_LOGGED_MESSAGES, &v);
    CHECK(v == 0, "com callback o log fica vazio");
    gl_ctx_destroy(C);
}

/* anisotropia na fixed function: pegada 4:1 */
static void t_aniso_ffp(void) {
    gl_ctx_t *C = mk(0, 8, 8);
    GLfloat mx = 0;
    glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &mx);
    CHECK(mx == 16, "GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT %g", mx);
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    static u8 lv[64 * 64 * 4];
    for (int l = 0, w = 64; w >= 1; l++, w /= 2) {
        for (int i = 0; i < w * w; i++) { lv[i * 4] = l == 2 || l == 4 ? 0 : 255; lv[i * 4 + 1] = l == 4 ? 255 : 0; lv[i * 4 + 2] = l == 2 ? 255 : 0; lv[i * 4 + 3] = 255; }
        glTexImage2D(GL_TEXTURE_2D, l, GL_RGBA8, w, w, 0, GL_RGBA, GL_UNSIGNED_BYTE, lv);
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, 8, 0, 8, -1, 1);
    u8 o[4];
    for (int pass = 0; pass < 2; pass++) {
        if (pass) glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, 4);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 0); glVertex2f(0, 0);
        glTexCoord2f(2, 0); glVertex2f(8, 0);
        glTexCoord2f(2, 0.5f); glVertex2f(8, 8);
        glTexCoord2f(0, 0.5f); glVertex2f(0, 8);
        glEnd();
        px(4, 4, o);
        if (!pass) CHECK(o[1] == 255 && o[2] == 0, "fixed function sem anisotropia: nível 4 (%d %d %d)", o[0], o[1], o[2]);
        else CHECK(o[2] == 255 && o[1] == 0, "fixed function com 4x: nível 2 (%d %d %d)", o[0], o[1], o[2]);
    }
    gl_ctx_destroy(C);
}


/* multiamostra: renderbuffers de 4 amostras, completude, resolve no blit, cobertura, máscara, alfa->cobertura, linha e o
 * framebuffer padrão multisample. A borda em x = 2.6 cobre 2 das 4 amostras do pixel 2 (x = 0.375, 0.875, 0.125, 0.625). */
void glGetInternalformativ(GLenum target, GLenum ifmt, GLenum p, GLsizei bs, GLint *v);
static void quad_x(float x1) { glBegin(GL_QUADS); glVertex2f(0, 0); glVertex2f(x1, 0); glVertex2f(x1, 8); glVertex2f(0, 8); glEnd(); }
static void ms_resolve(GLuint ms, GLuint one) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, ms);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, one);
    glBlitFramebuffer(0, 0, 8, 8, 0, 0, 8, 8, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, one);
}
static void t_msaa(void) {
    gl_ctx_t *C = mk(0, 8, 8);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, 8, 0, 8, -1, 1);
    GLint v = 0;
    glGetInternalformativ(GL_RENDERBUFFER, GL_RGBA8, GL_NUM_SAMPLE_COUNTS, 1, &v);
    CHECK(v == 3, "GL_NUM_SAMPLE_COUNTS %d", v);
    GLuint fb[2], rb[3], tex;
    glGenFramebuffers(2, fb);
    glGenRenderbuffers(3, rb);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[0]);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, 3, GL_RGBA8, 8, 8);
    glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_SAMPLES, &v);
    CHECK(v == 4, "3 amostras pedidas viram 4 (%d)", v);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[1]);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT24, 8, 8);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[2]);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, 2, GL_DEPTH_COMPONENT24, 8, 8);
    glBindFramebuffer(GL_FRAMEBUFFER, fb[0]);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[0]);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb[2]);
    CHECK(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE, "4 e 2 amostras: incompleto");
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb[1]);
    CHECK(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "FBO 4x completo");
    glGetIntegerv(GL_SAMPLES, &v);
    CHECK(v == 4, "GL_SAMPLES %d", v);
    glGetIntegerv(GL_SAMPLE_BUFFERS, &v);
    CHECK(v == 1, "GL_SAMPLE_BUFFERS %d", v);
    GLfloat sp[2];
    glGetMultisamplefv(GL_SAMPLE_POSITION, 0, sp);
    CHECK(sp[0] == 0.375f && sp[1] == 0.125f, "posição da amostra 0: %g %g", sp[0], sp[1]);
    glGetMultisamplefv(GL_SAMPLE_POSITION, 4, sp);
    CHECK(glGetError() == GL_INVALID_VALUE, "amostra 4 de 4: erro");
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, fb[1]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    u8 o[4];
    /* borda: 2 de 4 amostras */
    glBindFramebuffer(GL_FRAMEBUFFER, fb[0]);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glColor3f(1, 0, 0);
    quad_x(2.6f);
    px(2, 0, o);
    CHECK(glGetError() == GL_INVALID_OPERATION, "glReadPixels de FBO multisample: erro");
    ms_resolve(fb[0], fb[1]);
    px(1, 0, o); CHECK(o[0] == 255, "pixel coberto %d", o[0]);
    px(2, 0, o); CHECK(near(o[0], 128, 1), "borda com 2 de 4 amostras %d", o[0]);
    px(3, 0, o); CHECK(o[0] == 0, "pixel fora %d", o[0]);
    /* sem GL_MULTISAMPLE: o centro (2.5) decide e todas as amostras recebem */
    glBindFramebuffer(GL_FRAMEBUFFER, fb[0]);
    glDisable(GL_MULTISAMPLE);
    glClear(GL_COLOR_BUFFER_BIT);
    quad_x(2.6f);
    glEnable(GL_MULTISAMPLE);
    ms_resolve(fb[0], fb[1]);
    px(2, 0, o); CHECK(o[0] == 255, "sem GL_MULTISAMPLE: centro coberto %d", o[0]);
    /* GL_SAMPLE_COVERAGE 0.5, normal e invertido */
    for (int inv = 0; inv < 2; inv++) {
        glBindFramebuffer(GL_FRAMEBUFFER, fb[0]);
        glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_SAMPLE_COVERAGE);
        glSampleCoverage(0.5f, (GLboolean)inv);
        quad_x(8);
        if (inv) { glColor3f(0, 1, 0); glSampleCoverage(0.5f, GL_FALSE); quad_x(8); glColor3f(1, 0, 0); }
        glDisable(GL_SAMPLE_COVERAGE);
        ms_resolve(fb[0], fb[1]);
        px(5, 5, o);
        if (!inv) CHECK(near(o[0], 128, 1), "cobertura 0.5: %d", o[0]);
        else CHECK(near(o[0], 128, 1) && near(o[1], 128, 1), "cobertura 0.5 invertida completa a outra metade: %d %d", o[0], o[1]);
    }
    /* GL_SAMPLE_MASK */
    glBindFramebuffer(GL_FRAMEBUFFER, fb[0]);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_SAMPLE_MASK);
    glSampleMaski(0, 1);
    glGetIntegeri_v(GL_SAMPLE_MASK_VALUE, 0, &v);
    CHECK(v == 1, "GL_SAMPLE_MASK_VALUE %d", v);
    quad_x(8);
    glDisable(GL_SAMPLE_MASK);
    glSampleMaski(0, ~0u);
    ms_resolve(fb[0], fb[1]);
    px(5, 5, o); CHECK(near(o[0], 64, 1), "máscara 1 de 4: %d", o[0]);
    /* alfa -> cobertura: alfa 0.5 cobre 2 amostras */
    glBindFramebuffer(GL_FRAMEBUFFER, fb[0]);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    glColor4f(1, 0, 0, 0.5f);
    quad_x(8);
    glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    ms_resolve(fb[0], fb[1]);
    px(5, 5, o); CHECK(near(o[0], 128, 1), "alfa 0.5 -> 2 amostras: %d", o[0]);
    /* profundidade por amostra: rampa em z cruza o plano z = 0 dentro do pixel 4 */
    glBindFramebuffer(GL_FRAMEBUFFER, fb[0]);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glColor3f(0, 0, 1);
    quad_x(8);   /* z = 0 (0.5 na janela) */
    glColor3f(1, 0, 0);
    glBegin(GL_QUADS);   /* z na janela vai de 0 em x = 0 a 1 em x = 9: na frente até x = 4.5 (amostras 4.375 e 4.125) */
    glVertex3f(0, 0, 1); glVertex3f(9, 0, -1); glVertex3f(9, 8, -1); glVertex3f(0, 8, 1);
    glEnd();
    glDisable(GL_DEPTH_TEST);
    ms_resolve(fb[0], fb[1]);
    px(4, 0, o); CHECK(near(o[0], 128, 1) && near(o[2], 128, 1), "profundidade em cada amostra: %d %d", o[0], o[2]);
    /* linha de largura 1 em y = 3: metade das amostras das linhas 2 e 3 */
    glBindFramebuffer(GL_FRAMEBUFFER, fb[0]);
    glClear(GL_COLOR_BUFFER_BIT);
    glColor3f(1, 1, 1);
    glBegin(GL_LINES); glVertex2f(0, 3); glVertex2f(8, 3); glEnd();
    ms_resolve(fb[0], fb[1]);
    u8 o2[4];
    px(4, 2, o); px(4, 3, o2);
    CHECK(near(o[0], 128, 1) && near(o2[0], 128, 1), "linha multisample: %d %d", o[0], o2[0]);
    /* textura multisample */
    GLuint mt;
    glGenTextures(1, &mt);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, mt);
    glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, 16, GL_RGBA8, 8, 8, GL_TRUE);
    CHECK(glGetError() == GL_INVALID_OPERATION, "16 amostras: acima do máximo");
    glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, 8, GL_RGBA8, 8, 8, GL_FALSE);
    glGetTexLevelParameteriv(GL_TEXTURE_2D_MULTISAMPLE, 0, GL_TEXTURE_SAMPLES, &v);
    CHECK(v == 8, "GL_TEXTURE_SAMPLES %d", v);
    glGetTexLevelParameteriv(GL_TEXTURE_2D_MULTISAMPLE, 0, GL_TEXTURE_FIXED_SAMPLE_LOCATIONS, &v);
    CHECK(v == 0, "GL_TEXTURE_FIXED_SAMPLE_LOCATIONS %d", v);
    glBindFramebuffer(GL_FRAMEBUFFER, fb[1]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE, mt, 0);
    CHECK(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "FBO com textura 8x");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    /* framebuffer padrão multisample (kCGLPFASamples 4) */
    gl_ctx_set_samples(C, 4);
    glGetIntegerv(GL_SAMPLES, &v);
    CHECK(v == 4, "framebuffer padrão: GL_SAMPLES %d", v);
    glClear(GL_COLOR_BUFFER_BIT);
    glColor3f(1, 0, 0);
    quad_x(2.6f);
    px(2, 0, o); CHECK(near(o[0], 128, 1), "framebuffer padrão resolvido no glReadPixels: %d", o[0]);
    glFlush();
    static u8 bgra[8 * 8 * 4];
    gl_ctx_swap(C);
    gl_ctx_read_bgra(C, bgra, 32, 8, 8);
    CHECK(near(bgra[(7 * 8 + 2) * 4 + 2], 128, 1), "resolve na apresentação: %d", bgra[(7 * 8 + 2) * 4 + 2]);
    CHECK(glGetError() == GL_NO_ERROR, "sem erro no fim");
    gl_ctx_destroy(C);
}

void gl_glsl_host_tests(int *fails, int *checks);
void gl_glu_host_tests(int *fails, int *checks);   /* tools/gl_host_glu.c: imaging e GLU */
int main(void) {
    t_clear_and_state();
    t_triangle_ffp();
    t_depth_stencil_blend();
    t_texture();
    t_fbo();
    t_lists_and_lighting();
    t_arrays();
    t_eval_accum();
    t_arb_programs();
    t_stipple();
    t_debug();
    t_aniso_ffp();
    t_msaa();
    gl_glsl_host_tests(&fails, &checks);
    gl_glu_host_tests(&fails, &checks);
    printf("gl_host: %d/%d ok\n", checks - fails, checks);
    return fails != 0;
}
