/* teste de host do resolvedor do Auto Layout (userland/libsystem/appkit_layout_simplex.c)
 *   cc -O2 -o /tmp/lsx tools/layout_simplex_host.c && /tmp/lsx */
#include <stdio.h>
#include <math.h>
#include "../userland/libsystem/appkit_layout_simplex.c"

static int fails;
static void eq(const char *nome, double got, double want) {
    int ok = fabs(got - want) < 1e-6;
    if (!ok) fails++;
    printf("%s %s: %.4f (esperado %.4f)\n", ok ? "ok  " : "FALHA", nome, got, want);
}
#define REQ 1e7
static double pw(double p) { return pow(10, (p - 250) / 125); }
static void add1(lsx_solver *s, int a, double ca, double k, int rel, double w) { lsx_add(s, &a, &ca, 1, k, rel, w); }
static void add2(lsx_solver *s, int a, double ca, int b, double cb, double k, int rel, double w) {
    int v[2] = {a, b}; double c[2] = {ca, cb}; lsx_add(s, v, c, 2, k, rel, w);
}

int main(void) {
    /* 1) coluna de 334: topo fixo em 20, três botões de altura intrínseca 24 (hug 250, resistência 750)
     *    empilhados com espaço 8 e o fundo do último >= 20 do fundo: cabem, e ficam no tamanho intrínseco */
    {
        lsx_solver *s = lsx_new();
        int y[3], h[3];
        for (int i = 0; i < 3; i++) { y[i] = lsx_new_var(s); h[i] = lsx_new_var(s); }
        add1(s, y[0], 1, -20, 0, REQ);                                 /* y0 = 20 */
        for (int i = 0; i < 3; i++) {
            add1(s, h[i], 1, -24, -1, pw(250));                        /* h <= 24 @250 */
            add1(s, h[i], 1, -24, 1, pw(750));                         /* h >= 24 @750 */
        }
        for (int i = 1; i < 3; i++) { int v[3] = {y[i], y[i-1], h[i-1]}; double c[3] = {1, -1, -1}; lsx_add(s, v, c, 3, -8, 0, REQ); }
        { int v[2] = {y[2], h[2]}; double c[2] = {-1, -1}; lsx_add(s, v, c, 2, 334 - 20, 1, REQ); }   /* 314 - (y2+h2) >= 0 */
        eq("botão 1 altura", lsx_value(s, h[0]), 24);
        eq("botão 3 y", lsx_value(s, y[2]), 20 + 2 * 32);
        lsx_free(s);
    }
    /* 2) resistência à compressão maior que um limite opcional: o limite cede */
    {
        lsx_solver *s = lsx_new();
        int w = lsx_new_var(s);
        add1(s, w, 1, -100, 1, pw(750));                              /* w >= 100 @750 */
        add1(s, w, 1, -60, -1, pw(500));                              /* w <= 60 @500 */
        eq("compressão vence limite @500", lsx_value(s, w), 100);
        add1(s, w, 1, -60, -1, REQ);                                  /* w <= 60 obrigatório */
        eq("obrigatório vence compressão", lsx_value(s, w), 60);
        lsx_free(s);
    }
    /* 3) centro: filho de largura 50 centrado num pai de 0..300 */
    {
        lsx_solver *s = lsx_new();
        int px = lsx_new_var(s), pwd = lsx_new_var(s), cx = lsx_new_var(s), cwd = lsx_new_var(s);
        add1(s, px, 1, 0, 0, REQ); add1(s, pwd, 1, -300, 0, REQ);
        add1(s, cwd, 1, -50, 0, REQ);
        { int v[4] = {cx, cwd, px, pwd}; double c[4] = {1, 0.5, -1, -0.5}; lsx_add(s, v, c, 4, 0, 0, REQ); }
        eq("filho centrado x", lsx_value(s, cx), 125);
        lsx_free(s);
    }
    /* 4) ambíguo: só uma âncora fraca segura a posição no valor atual */
    {
        lsx_solver *s = lsx_new();
        int x = lsx_new_var(s), w = lsx_new_var(s);
        add1(s, x, 1, -37, 0, 1e-4); add1(s, w, 1, -80, 0, 1e-4);
        add2(s, x, 1, w, 1, -200, -1, REQ);                           /* x + w <= 200 */
        eq("âncora fraca x", lsx_value(s, x), 37);
        eq("âncora fraca w", lsx_value(s, w), 80);
        lsx_free(s);
    }
    printf(fails ? "layout_simplex: %d FALHA(S)\n" : "layout_simplex: TODOS OK\n", fails);
    return fails != 0;
}
