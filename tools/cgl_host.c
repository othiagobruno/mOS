/*
 * Host: pbuffer e CGLCopyContext da CGL (userland/libsystem/appkit_nsopengl.c) sobre o OpenGL por software, sem o
 * runtime de Objective-C (as chamadas de AppKit ficam em stubs que não são usados por estes caminhos).
 * Compila com o cc do host (medido no macOS arm64 com o clang do Xcode; o caminho não depende da arquitetura):
 *   L=userland/libsystem
 *   F="-g -O1 -ffreestanding -fno-builtin -w -I$L/kshim -I$L/fsinc -Ikernel/include -I$L \
 *      -D__builtin_ia32_pause()=((void)0) -Dexp10=__exp10 -Dexp10f=__exp10f"     # os dois -D de exp10 só no macOS
 *   for f in appkit_nsopengl gl_ctx gl_buf gl_tex gl_fbo gl_raster gl_tess gl_ffp gl_misc gl_eval gl_arbprog gl_debug \
 *            gl_glsl gl_glsl_tr gl_glsl_pre gl_imaging mtltex mtlshader mtlexec mslspirv; do
 *       cc $F -c $L/$f.c -o /tmp/cgl-$f.o; done
 *   cc -g -O1 -w tools/cgl_host.c /tmp/cgl-*.o -lpthread -lm -o /tmp/cgl_host && /tmp/cgl_host
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>

int CGLChoosePixelFormat(const int *attrs, void **pix, int *npix);
int CGLCreateContext(void *pix, void *share, void **ctx);
int CGLSetCurrentContext(void *ctx);
void CGLReleaseContext(void *ctx);
int CGLClearDrawable(void *ctx);
int CGLCreatePBuffer(int w, int h, unsigned target, unsigned ifmt, int max_level, void **pb);
int CGLDescribePBuffer(void *pb, int *w, int *h, unsigned *target, unsigned *ifmt, int *mipmap);
int CGLDestroyPBuffer(void *pb);
unsigned CGLGetPBufferRetainCount(void *pb);
int CGLSetPBuffer(void *ctx, void *pb, unsigned face, int level, int screen);
int CGLGetPBuffer(void *ctx, void **pb, unsigned *face, int *level, int *screen);
int CGLTexImagePBuffer(void *ctx, void *pb, unsigned source);
int CGLCopyContext(void *src, void *dst, unsigned mask);
void glClearColor(float, float, float, float);
void glClear(unsigned);
void glGetFloatv(unsigned, float *);
void glLineWidth(float);
void glReadPixels(int, int, int, int, unsigned, unsigned, void *);
void glGenTextures(int, unsigned *);
void glBindTexture(unsigned, unsigned);
void glGetTexLevelParameteriv(unsigned, int, unsigned, int *);
void glGetTexImage(unsigned, int, unsigned, unsigned, void *);

/* o que o appkit_nsopengl.c e o mtlexec.c importam e estes caminhos não usam */
void *objc_msgSend(void) { return 0; }
void *objc_msgSend_stret(void) { return 0; }
void *sel_registerName(const char *s) { return (void *)s; }
void *objc_autorelease(void *o) { return o; }
void objc_release(void *o) { (void)o; }
void *objc_retain(void *o) { return o; }
void *objc_getAssociatedObject(void *o, const void *k) { (void)o; (void)k; return 0; }
void objc_setAssociatedObject(void *o, const void *k, void *v, unsigned long long p) { (void)o; (void)k; (void)v; (void)p; }
void *class_getMethodImplementation(void *c, void *s) { (void)c; (void)s; return 0; }
void *cx_class_named(const char *n) { (void)n; return 0; }
void cx_define_class(void *c, void *m, const char *n, void *s, unsigned long sz) { (void)c; (void)m; (void)n; (void)s; (void)sz; }
void cx_add_method(void *c, const char *s, void *f) { (void)c; (void)s; (void)f; }
void cx_add_cmethod(void *c, const char *s, void *f) { (void)c; (void)s; (void)f; }
void *cx_num_i(long long v) { (void)v; return 0; }
void NSRectFill(void) {}
unsigned _dyld_image_count(void) { return 0; }
const char *_dyld_get_image_name(unsigned i) { (void)i; return 0; }
void *IOSurfaceCreate(void *d) { (void)d; return 0; }
void *IOSurfaceGetBaseAddress(void *s) { (void)s; return 0; }
void *IOSurfaceGetBaseAddressOfPlane(void *s, unsigned long long i) { (void)s; (void)i; return 0; }
unsigned long long IOSurfaceGetBytesPerRow(void *s) { (void)s; return 0; }
unsigned long long IOSurfaceGetBytesPerRowOfPlane(void *s, unsigned long long i) { (void)s; (void)i; return 0; }
unsigned long long IOSurfaceGetWidth(void *s) { (void)s; return 0; }
unsigned long long IOSurfaceGetHeight(void *s) { (void)s; return 0; }
int IOSurfaceLock(void *s, unsigned o, unsigned *seed) { (void)s; (void)o; (void)seed; return 0; }
int IOSurfaceUnlock(void *s, unsigned o, unsigned *seed) { (void)s; (void)o; (void)seed; return 0; }
const void *kIOSurfaceWidth, *kIOSurfaceHeight, *kIOSurfaceBytesPerElement, *kIOSurfacePixelFormat;
int *__error(void) { static int e; return &e; }
int cx_fdprintf(int fd, const char *fmt, ...) { (void)fd; (void)fmt; return 0; }

static int fails, total;
static void expect(const char *what, int ok) { total++; if (!ok) { fails++; printf("FALHA: %s\n", what); } }

int main(void) {
    static const int a[] = {8, 24, 0};
    void *pix = 0, *cctx = 0;
    int n = 0;
    expect("pixel format legado", CGLChoosePixelFormat(a, &pix, &n) == 0 && pix);
    expect("contexto", CGLCreateContext(pix, 0, &cctx) == 0 && cctx);
    CGLSetCurrentContext(cctx);
    {
        /* pbuffer: validação, desenho nele, conteúdo preservado entre drawables, textura e CGLCopyContext */
        void *pb = 0, *bad = 0;
        expect("pbuffer 2D 3x4 recusado (não é potência de 2)", CGLCreatePBuffer(3, 4, 0x0DE1, 0x1908, 0, &bad) == 10008 && !bad);
        expect("pbuffer retângulo com mipmap recusado", CGLCreatePBuffer(8, 8, 0x84F5, 0x1908, 1, &bad) == 10008);
        expect("pbuffer cubo não quadrado recusado", CGLCreatePBuffer(8, 4, 0x8513, 0x1908, 0, &bad) == 10008);
        expect("CGLCreatePBuffer 8x8 2D com 3 níveis", CGLCreatePBuffer(8, 8, 0x0DE1, 0x1908, 3, &pb) == 0 && pb);
        int w = 0, h = 0, mm = 0; unsigned tg = 0, fm = 0;
        expect("CGLDescribePBuffer", CGLDescribePBuffer(pb, &w, &h, &tg, &fm, &mm) == 0 && w == 8 && h == 8 && tg == 0x0DE1 && fm == 0x1908 && mm == 3);
        expect("nível além do máximo recusado", CGLSetPBuffer(cctx, pb, 0, 4, 0) == 10008);
        expect("CGLSetPBuffer nível 1", CGLSetPBuffer(cctx, pb, 0, 1, 0) == 0 && CGLGetPBufferRetainCount(pb) == 2);
        void *gp = 0; unsigned gf = 9; int gl = -1, gs = -1;
        expect("CGLGetPBuffer", CGLGetPBuffer(cctx, &gp, &gf, &gl, &gs) == 0 && gp == pb && gf == 0 && gl == 1 && gs == 0);
        CGLSetCurrentContext(cctx);
        int vp[4] = {0};
        unsigned char px[4] = {0};
        glClearColor(0, 1, 0, 1);
        glClear(0x4000);
        glReadPixels(3, 3, 1, 1, 0x1908, 0x1401, px);
        expect("desenho no nível 1 (4x4)", px[1] == 255 && px[0] == 0);
        glReadPixels(5, 5, 1, 1, 0x1908, 0x1401, px);
        (void)vp;
        /* sai para o nível 0 e volta: o verde do nível 1 continua lá */
        expect("troca para o nível 0", CGLSetPBuffer(cctx, pb, 0, 0, 0) == 0);
        glReadPixels(0, 0, 1, 1, 0x1908, 0x1401, px);
        expect("nível 0 começa vazio", px[0] == 0 && px[1] == 0 && px[3] == 0);
        glClearColor(1, 0, 0, 1);
        glClear(0x4000);
        expect("volta ao nível 1", CGLSetPBuffer(cctx, pb, 0, 1, 0) == 0);
        glReadPixels(1, 1, 1, 1, 0x1908, 0x1401, px);
        expect("conteúdo do nível 1 preservado", px[1] == 255 && px[0] == 0);
        /* textura a partir do pbuffer: os 4 níveis, com o vermelho no 0 e o verde no 1 */
        unsigned tex = 0;
        glGenTextures(1, &tex);
        glBindTexture(0x0DE1, tex);
        expect("fonte inválida recusada", CGLTexImagePBuffer(cctx, pb, 0x1234) == 10008);
        expect("CGLTexImagePBuffer", CGLTexImagePBuffer(cctx, pb, 0x0404) == 0);
        int tw0 = 0, tw1 = 0, tw3 = 0;
        glGetTexLevelParameteriv(0x0DE1, 0, 0x1000, &tw0);
        glGetTexLevelParameteriv(0x0DE1, 1, 0x1000, &tw1);
        glGetTexLevelParameteriv(0x0DE1, 3, 0x1000, &tw3);
        expect("níveis da textura 8, 4, 1", tw0 == 8 && tw1 == 4 && tw3 == 1);
        unsigned char tl[8 * 8 * 4];
        glGetTexImage(0x0DE1, 0, 0x1908, 0x1401, tl);
        expect("nível 0 da textura vermelho", tl[0] == 255 && tl[1] == 0);
        glGetTexImage(0x0DE1, 1, 0x1908, 0x1401, tl);
        expect("nível 1 da textura verde", tl[0] == 0 && tl[1] == 255);
        /* CGLCopyContext: GL_LINE_BIT e GL_COLOR_BUFFER_BIT (cor de limpeza) para um contexto novo */
        int la[] = {8, 24, 0};   /* kCGLPFAColorSize 24: perfil legado, onde glLineWidth(3) vale */
        void *pixl = 0, *c1 = 0, *c2 = 0;
        int npl = 0;
        expect("pixel format legado", CGLChoosePixelFormat(la, &pixl, &npl) == 0 && pixl);
        expect("dois contextos legados", CGLCreateContext(pixl, 0, &c1) == 0 && CGLCreateContext(pixl, 0, &c2) == 0 && c1 && c2);
        CGLSetCurrentContext(c1);
        glLineWidth(3);
        glClearColor(0.25f, 0.5f, 0.75f, 1);
        expect("CGLCopyContext", CGLCopyContext(c1, c2, 0x4 | 0x4000) == 0);
        expect("CGLCopyContext com contexto inválido", CGLCopyContext(c1, (void *)tl, 0x4) == 10004);
        CGLSetCurrentContext(c2);
        float lw = 0, cc[4] = {0};
        glGetFloatv(0x0B21, &lw);
        glGetFloatv(0x0C22, cc);
        expect("largura de linha copiada", lw == 3);
        expect("cor de limpeza copiada", cc[0] == 0.25f && cc[2] == 0.75f);
        CGLSetCurrentContext(cctx);
        CGLReleaseContext(c1);
        CGLReleaseContext(c2);
        expect("CGLClearDrawable solta o pbuffer", CGLClearDrawable(cctx) == 0 && CGLGetPBufferRetainCount(pb) == 1);
        expect("CGLDestroyPBuffer", CGLDestroyPBuffer(pb) == 0);
    }
    CGLSetCurrentContext(0);
    CGLReleaseContext(cctx);
    printf("cgl_host: %d/%d ok\n", total - fails, total);
    return fails ? 1 : 0;
}
