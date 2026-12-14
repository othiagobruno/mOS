/* Host: folhas dos controles do mOS montadas como as seções de exemplo do kit "macOS 27 (Community)" do
 * Figma, para comparar pixel a pixel com as capturas do kit (mesmas posições e tamanhos).
 *
 *   bash tools/kit27_host.sh <dir-de-saída>     (gera <dir>/kit27_botoes_claro.png e _escuro.png)
 *
 * Reaproveita o escritor de PNG e os stubs do tools/glifos_host.c. */
#define main glifos_host_main
#include "glifos_host.c"
#undef main

extern int ui_force_state, ui_force_key;

/* Buttons > "Examples - Light/Dark, Content Area": seção 770×240 com margem de 40 (captura 850×320) */
static void botoes(const char *path, bool dark) {
    int W = 850, H = 320, ox = 40, oy = 40;
    theme_set(dark, 0);
    surface_t *s = surface_new(W, H);
    gfx_fill(s, 0, 0, W, H, RGB(128, 128, 128));
    gfx_fill(s, ox, oy, 770, 240, dark ? RGB(30, 30, 32) : RGB(255, 255, 255));
    ui_t u;
    memset(&u, 0, sizeof u);
    u.s = s; u.mx = -100; u.my = -100; u.cw = W; u.ch = H; u.kfocus = -1;
    static const int st[6] = {BTN_GRAY, BTN_TINTED, BTN_TINTED_RED, BTN_FILLED, BTN_FILLED_RED, BTN_PLAIN};
    static const int ys[6] = {24, 60, 92, 130, 160, 190};
    for (int r = 0; r < 6; r++) {
        ui_force_key = r < 3;
        int state = r % 3;
        ui_force_state = state;
        for (int c = 0; c < 6; c++) {
            int style = st[c] | (state == 1 ? BTN_SHOW_PRESSED : 0);
            ui_button_style(&u, 100 + r * 10 + c, rect_make(ox + 20 + c * 80, oy + ys[r], 67, 24), "Label", style, state != 2, NULL);
        }
        int sp = state == 1 ? BTN_SHOW_PRESSED : 0;
        ui_button_style(&u, 200 + r, rect_make(ox + 530, oy + ys[r], 102, 24), "Favorite", BTN_SUBTLE | sp, state != 2, glyph_heart);
        ui_button_style(&u, 210 + r, rect_make(ox + 640, oy + ys[r], 102, 24), "Favorite", (state == 1 ? BTN_SUBTLE : BTN_GRAY_ACCENT) | sp, state != 2, glyph_heart_slash);
    }
    ui_force_state = ui_force_key = -1;
    png_write(path, s);
    surface_free(s);
}

int main(int argc, char **argv) {
    if (argc < 2) { printf("uso: kit27_host <dir>\n"); return 2; }
    font_init();
    char p[512];
    snprintf(p, sizeof p, "%s/kit27_botoes_claro.png", argv[1]);
    botoes(p, false);
    snprintf(p, sizeof p, "%s/kit27_botoes_escuro.png", argv[1]);
    botoes(p, true);
    printf("kit27_host: ok\n");
    return 0;
}
