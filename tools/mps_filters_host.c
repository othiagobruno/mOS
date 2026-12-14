/*
 * Teste de host dos filtros de imagem do MetalPerformanceShaders por software (mx_filter, userland/libsystem/metalexec.c):
 * MPSImageBox, MPSImageAreaMax, MPSImageAreaMin, MPSImageConvolution e MPSImageGaussianBlur, com edgeMode zero e clamp,
 * offset, clipRect, fonte = destino (encode in place) e textura RGBA8Unorm. Monta as texturas direto (sem o runtime
 * ObjC do metal.c), como o metal_msaa_host.c.
 *
 *   L=userland/libsystem   # no macOS, acrescente -Dexp10=__exp10 -Dexp10f=__exp10f (como o gl_host no build.sh)
 *   gcc -std=gnu11 -O1 -w -fno-builtin -I tools/hostinc -I $L -o $T/mps_filters tools/mps_filters_host.c \
 *       $L/metalexec.c $L/mtltex.c $L/mtlshader.c $L/mtlexec.c $L/mslspirv.c -lm -lpthread && $T/mps_filters
 */
#include "metalint.h"
#include "mtltex.h"

int printf(const char *, ...);
void *calloc(unsigned long, unsigned long);
double fabs(double), exp(double);
void mx_exec_cmd(cmd_t *c);
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

void mx_signal_event(id ev, u64 v) { (void)ev; (void)v; }
int *__error(void) { static int e; return &e; }
int cx_fdprintf(int fd, const char *fmt, ...) { (void)fd; (void)fmt; return 0; }

enum { RGBA32F = 125, RGBA8 = 70 };
static mtex_t *mk_tex(int fmt, int w, int h) {
    mtex_t *t = calloc(1, sizeof *t);
    t->fmt = fmt; t->type = MSL_TEX_2D; t->w = w; t->h = h; t->d = 1; t->levels = 1; t->arrlen = 1; t->samples = 1;
    mx_tex_layout(t, 0);
    t->alloc = calloc(1, mx_tex_bytes(t));
    t->t.data = t->alloc;
    return t;
}
static void put(mtex_t *t, int x, int y, double r, double g, double b, double a) {
    double v[4] = {r, g, b, a};
    msl_tex_store(&t->t, x, y, 0, 0, 0, v);
}
static double get(mtex_t *t, int x, int y, int k) {
    double v[4];
    msl_tex_load(&t->t, x, y, 0, 0, 0, v);
    return v[k];
}
static int near(double a, double b, double e) { return fabs(a - b) <= e; }
/* fonte 8×8: canal r = x + 8y (0..63), g = 1, b = 0 com um pixel 5 em (3,3), a = 1 */
static mtex_t *fonte(void) {
    mtex_t *s = mk_tex(RGBA32F, 8, 8);
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) put(s, x, y, x + 8 * y, 1, x == 3 && y == 3 ? 5 : 0, 1);
    return s;
}
static void run(struct mtl_filt *f) {
    cmd_t c;
    memset(&c, 0, sizeof c);
    c.k = C_FILT;
    c.fl = *f;
    mx_exec_cmd(&c);
}

int main(void) {
    mtex_t *s = fonte(), *d = mk_tex(RGBA32F, 8, 8);
    struct mtl_filt f;

    /* caixa 3×3, borda zero: no interior é a média; no canto (0,0) entram só 4 pixels (soma/9) */
    memset(&f, 0, sizeof f);
    f.s = s; f.d = d; f.op = MX_FILT_BOX; f.kw = 3; f.kh = 3;
    run(&f);
    CHECK(near(get(d, 4, 4, 0), 36, 1e-4), "box interior r = %f", get(d, 4, 4, 0));
    CHECK(near(get(d, 4, 4, 1), 1, 1e-5), "box interior g = %f", get(d, 4, 4, 1));
    CHECK(near(get(d, 3, 3, 2), 5.0 / 9, 1e-5), "box espalha o pixel b: %f", get(d, 3, 3, 2));
    CHECK(near(get(d, 2, 2, 2), 5.0 / 9, 1e-5) && near(get(d, 1, 1, 2), 0, 1e-6), "box: vizinho %f, longe %f", get(d, 2, 2, 2), get(d, 1, 1, 2));
    CHECK(near(get(d, 0, 0, 0), (0 + 1 + 8 + 9) / 9.0, 1e-4), "box canto zero r = %f", get(d, 0, 0, 0));
    CHECK(near(get(d, 0, 0, 3), 4 / 9.0, 1e-5), "box canto zero a = %f", get(d, 0, 0, 3));

    /* caixa 3×3, clamp: o canto repete a borda */
    f.edge = 1;
    run(&f);
    CHECK(near(get(d, 0, 0, 0), (0 + 0 + 1 + 0 + 0 + 1 + 8 + 8 + 9) / 9.0, 1e-4), "box canto clamp r = %f", get(d, 0, 0, 0));
    CHECK(near(get(d, 0, 0, 3), 1, 1e-5), "box canto clamp a = %f", get(d, 0, 0, 3));

    /* caixa 5×1 (largura ≠ altura) */
    memset(&f, 0, sizeof f);
    f.s = s; f.d = d; f.op = MX_FILT_BOX; f.kw = 5; f.kh = 1;
    run(&f);
    CHECK(near(get(d, 3, 5, 0), 43, 1e-4), "box 5x1 r = %f", get(d, 3, 5, 0));

    /* AreaMax/AreaMin 3×3: borda sempre clamp, mesmo com edgeMode zero */
    memset(&f, 0, sizeof f);
    f.s = s; f.d = d; f.op = MX_FILT_MAX; f.kw = 3; f.kh = 3;
    run(&f);
    CHECK(near(get(d, 4, 4, 0), 45, 1e-5), "max r = %f", get(d, 4, 4, 0));
    CHECK(near(get(d, 7, 7, 0), 63, 1e-5), "max canto r = %f", get(d, 7, 7, 0));
    CHECK(near(get(d, 2, 4, 2), 5, 1e-5) && near(get(d, 2, 1, 2), 0, 1e-6), "max dilata b: %f / %f", get(d, 2, 4, 2), get(d, 2, 1, 2));
    CHECK(near(get(d, 0, 0, 3), 1, 1e-6), "max a no canto = %f (clamp)", get(d, 0, 0, 3));
    f.op = MX_FILT_MIN;
    run(&f);
    CHECK(near(get(d, 4, 4, 0), 27, 1e-5), "min r = %f", get(d, 4, 4, 0));
    CHECK(near(get(d, 0, 0, 0), 0, 1e-6) && near(get(d, 0, 0, 3), 1, 1e-6), "min canto: r %f a %f", get(d, 0, 0, 0), get(d, 0, 0, 3));
    CHECK(near(get(d, 3, 3, 2), 0, 1e-6), "min erode b: %f", get(d, 3, 3, 2));

    /* convolução 3×3 sem espelhar: só o peso do canto de cima à esquerda ligado lê (x-1, y-1); bias soma */
    float w[9] = {1, 0, 0, 0, 0, 0, 0, 0, 0};
    memset(&f, 0, sizeof f);
    f.s = s; f.d = d; f.op = MX_FILT_CONV; f.kw = 3; f.kh = 3; f.w = w; f.bias = 0.5f;
    run(&f);
    CHECK(near(get(d, 4, 4, 0), 27 + 0.5, 1e-4), "conv canto sup. esq. r = %f", get(d, 4, 4, 0));
    CHECK(near(get(d, 0, 4, 0), 0.5, 1e-5), "conv borda zero r = %f", get(d, 0, 4, 0));
    /* laplaciano: zero numa rampa linear */
    float lap[9] = {0, 1, 0, 1, -4, 1, 0, 1, 0};
    f.w = lap; f.bias = 0;
    run(&f);
    CHECK(near(get(d, 4, 4, 0), 0, 1e-4), "laplaciano na rampa = %f", get(d, 4, 4, 0));
    CHECK(near(get(d, 3, 3, 2), -20, 1e-4), "laplaciano no pico = %f", get(d, 3, 3, 2));

    /* gaussiana sigma 1 (raio 3): preserva a soma de b num interior, simétrica, e o pico cai para w0² · 5 */
    memset(&f, 0, sizeof f);
    f.s = s; f.d = d; f.op = MX_FILT_GAUSS; f.sigma = 1; f.edge = 1;
    run(&f);
    double sum = 0;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) sum += get(d, x, y, 2);
    double g0 = 0;
    for (int i = -3; i <= 3; i++) g0 += exp(-i * i / 2.0);
    g0 = 1 / g0;
    CHECK(near(sum, 5, 1e-3), "gauss soma de b = %f", sum);
    CHECK(near(get(d, 3, 3, 2), 5 * g0 * g0, 1e-4), "gauss pico = %f (esperado %f)", get(d, 3, 3, 2), 5 * g0 * g0);
    CHECK(near(get(d, 2, 3, 2), get(d, 4, 3, 2), 1e-6) && near(get(d, 3, 2, 2), get(d, 2, 3, 2), 1e-6), "gauss simétrica");
    CHECK(near(get(d, 4, 4, 0), 36, 1e-3), "gauss rampa no interior r = %f", get(d, 4, 4, 0));
    f.sigma = 0;
    run(&f);
    CHECK(near(get(d, 3, 3, 2), 5, 1e-6) && near(get(d, 5, 6, 0), 53, 1e-6), "gauss sigma 0 copia");

    /* offset: destino (x, y) lê a janela centrada em (x + 2, y + 1) */
    memset(&f, 0, sizeof f);
    f.s = s; f.d = d; f.op = MX_FILT_BOX; f.kw = 1; f.kh = 1; f.ox = 2; f.oy = 1;
    run(&f);
    CHECK(near(get(d, 1, 1, 0), 3 + 16, 1e-5), "offset r = %f", get(d, 1, 1, 0));
    CHECK(near(get(d, 7, 7, 0), 0, 1e-6), "offset fora da fonte = %f (zero)", get(d, 7, 7, 0));

    /* clipRect: só o retângulo (2,2)-(4,4) é escrito */
    mtex_t *d2 = mk_tex(RGBA32F, 8, 8);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) put(d2, x, y, -1, -1, -1, -1);
    memset(&f, 0, sizeof f);
    f.s = s; f.d = d2; f.op = MX_FILT_MAX; f.kw = 3; f.kh = 3; f.has_clip = 1; f.cx = 2; f.cy = 2; f.cw = 2; f.ch = 2;
    run(&f);
    CHECK(near(get(d2, 2, 2, 0), 27, 1e-5) && near(get(d2, 3, 3, 0), 36, 1e-5), "clip escreve dentro: %f %f", get(d2, 2, 2, 0), get(d2, 3, 3, 0));
    CHECK(near(get(d2, 1, 2, 0), -1, 1e-6) && near(get(d2, 4, 4, 0), -1, 1e-6), "clip não escreve fora");

    /* in place: fonte = destino dá o mesmo resultado que com destino separado */
    mtex_t *ip = fonte();
    memset(&f, 0, sizeof f);
    f.s = ip; f.d = ip; f.op = MX_FILT_BOX; f.kw = 3; f.kh = 3; f.edge = 1;
    run(&f);
    f.s = s; f.d = d;
    run(&f);
    int igual = 1;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) for (int k = 0; k < 4; k++) if (!near(get(ip, x, y, k), get(d, x, y, k), 1e-5)) igual = 0;
    CHECK(igual, "in place = fora do lugar");

    /* RGBA8Unorm: caixa 3×3 de um ponto branco dá 1/9 ≈ 28/255 nos vizinhos */
    mtex_t *u = mk_tex(RGBA8, 5, 5), *ud = mk_tex(RGBA8, 5, 5);
    put(u, 2, 2, 1, 1, 1, 1);
    memset(&f, 0, sizeof f);
    f.s = u; f.d = ud; f.op = MX_FILT_BOX; f.kw = 3; f.kh = 3;
    run(&f);
    u8 *px = ud->t.data + ud->t.lbpr[0] * 1 + 4 * 1;
    CHECK(px[0] == 28 && px[3] == 28, "unorm8 vizinho = %d %d", px[0], px[3]);
    px = ud->t.data + ud->t.lbpr[0] * 0 + 4 * 0;
    CHECK(px[0] == 0, "unorm8 longe = %d", px[0]);

    printf("mps_filters: %d verificações, %d falha(s)\n", checks, fails);
    return fails != 0;
}
