/* Host: desenha os glifos e os controles nativos do mOS com o código real do kernel
 * (kernel/gfx/gfx.c, kernel/gfx/font.c, kernel/ui/{icons,widgets,theme}.c) numa folha PNG,
 * sem subir o kernel. Serve para olhar os ícones de botões, campos e menus em vários tamanhos.
 *
 *   bash tools/glifos_host.sh <dir-de-saída>      (gera <dir>/glifos.png e <dir>/controles.png)
 *
 * O gfx.c usa SSE: num Mac arm64 o script compila para x86_64 e roda pelo Rosetta. */
#include "ui.h"

extern void *malloc(unsigned long);
extern void *calloc(unsigned long, unsigned long);
extern void *realloc(void *, unsigned long);
extern void free(void *);
extern int printf(const char *, ...);
extern void *fopen(const char *, const char *);
extern unsigned long fwrite(const void *, unsigned long, unsigned long, void *);
extern int fclose(void *);
extern void exit(int);

/* os stubs do kernel ficam em tools/glifos_host_stubs.c, sem os headers do kernel */

/* ---------------------------------------------------------------- PNG sem compressão (deflate "stored") */
static u32 crc_tab[256];
static u32 crc(u32 c, const u8 *p, usize n) {
    if (!crc_tab[1]) for (u32 i = 0; i < 256; i++) { u32 k = i; for (int j = 0; j < 8; j++) k = k & 1 ? 0xEDB88320u ^ (k >> 1) : k >> 1; crc_tab[i] = k; }
    c = ~c;
    while (n--) c = crc_tab[(c ^ *p++) & 0xFF] ^ (c >> 8);
    return ~c;
}
static void be32(u8 *p, u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void chunk(void *f, const char *type, const u8 *d, u32 n) {
    u8 h[8]; be32(h, n); memcpy(h + 4, type, 4);
    fwrite(h, 1, 8, f);
    if (n) fwrite(d, 1, n, f);
    u32 c = crc(0, (const u8 *)type, 4); c = crc(c, d, n);
    u8 t[4]; be32(t, c); fwrite(t, 1, 4, f);
}
static void png_write(const char *path, surface_t *s);
/* cópia ampliada (vizinho mais próximo) de um pedaço da superfície, para ver pixel a pixel */
static void png_write_zoom(const char *path, surface_t *s, rect_t r, int k) {
    surface_t *z = surface_new(r.w * k, r.h * k);
    for (int y = 0; y < r.h * k; y++) for (int x = 0; x < r.w * k; x++) z->px[y * z->stride + x] = s->px[(r.y + y / k) * s->stride + r.x + x / k];
    png_write(path, z);
    surface_free(z);
}
static void png_write(const char *path, surface_t *s) {
    usize row = (usize)s->w * 3 + 1, raw_n = row * s->h;
    u8 *raw = malloc(raw_n);
    for (int y = 0; y < s->h; y++) {
        u8 *r = raw + row * y; *r++ = 0;
        for (int x = 0; x < s->w; x++) { u32 p = s->px[y * s->stride + x]; *r++ = C_R(p); *r++ = C_G(p); *r++ = C_B(p); }
    }
    usize nblk = (raw_n + 65534) / 65535, zn = 2 + raw_n + nblk * 5 + 4;
    u8 *z = malloc(zn), *q = z;
    *q++ = 0x78; *q++ = 0x01;
    u32 a = 1, b = 0;
    for (usize off = 0; off < raw_n;) {
        usize n = raw_n - off > 65535 ? 65535 : raw_n - off;
        *q++ = off + n == raw_n; *q++ = n; *q++ = n >> 8; *q++ = ~n; *q++ = (~n) >> 8;
        memcpy(q, raw + off, n);
        for (usize i = 0; i < n; i++) { a = (a + raw[off + i]) % 65521; b = (b + a) % 65521; }
        q += n; off += n;
    }
    be32(q, (b << 16) | a); q += 4;
    void *f = fopen(path, "wb");
    if (!f) { printf("não abriu %s\n", path); exit(1); }
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    u8 ih[13]; be32(ih, s->w); be32(ih + 4, s->h); ih[8] = 8; ih[9] = 2; ih[10] = ih[11] = ih[12] = 0;
    chunk(f, "IHDR", ih, 13);
    chunk(f, "IDAT", z, (u32)(q - z));
    chunk(f, "IEND", NULL, 0);
    fclose(f);
    free(raw); free(z);
}

/* ---------------------------------------------------------------- catálogo de glifos */
#define GLYPH_LIST(X) \
    X(search) X(list) X(ethernet) X(bluetooth) X(plus) X(reload) X(check) X(grid) X(house) X(clock) \
    X(copy) X(globe) X(sb_recents) X(sb_shared) X(sb_desktop) X(sb_document) X(sb_download) X(sb_cloud) \
    X(sb_home) X(sb_trash) X(sb_photo) X(sb_music) X(sb_apps) X(sb_disk) X(sidebar_toggle) \
    X(updown) X(chevron_down) X(heart) X(heart_slash) X(cross) X(cross_circle) X(minus) X(checkmark) X(info) \
    X(ellipsis_circle) X(calendar) X(padlock) X(switches) X(moon) X(share) X(folder) X(person) X(star) X(bell) \
    X(pencil) X(play) X(pause) X(eye) X(phone) GLYPH_EXTRA(X)
#ifndef GLYPH_EXTRA
#define GLYPH_EXTRA(X)
#endif

static void g_wifi3(surface_t *s, int x, int y, int sz, u32 c) { glyph_wifi(s, x, y, sz, c, 3); }
static void g_wifi1(surface_t *s, int x, int y, int sz, u32 c) { glyph_wifi(s, x, y, sz, c, 1); }
static void g_spk3(surface_t *s, int x, int y, int sz, u32 c) { glyph_speaker(s, x, y, sz, c, 3); }
static void g_spk1(surface_t *s, int x, int y, int sz, u32 c) { glyph_speaker(s, x, y, sz, c, 1); }
static void g_mute(surface_t *s, int x, int y, int sz, u32 c) { glyph_speaker(s, x, y, sz, c, -1); }
static void g_chev_r(surface_t *s, int x, int y, int sz, u32 c) { glyph_chevron(s, x, y, sz, c, 0); }
static void g_chev_l(surface_t *s, int x, int y, int sz, u32 c) { glyph_chevron(s, x, y, sz, c, 1); }
static void g_chev_d(surface_t *s, int x, int y, int sz, u32 c) { glyph_chevron(s, x, y, sz, c, 2); }
static void g_chev_u(surface_t *s, int x, int y, int sz, u32 c) { glyph_chevron(s, x, y, sz, c, 3); }
static void g_gear(surface_t *s, int x, int y, int sz, u32 c) { glyph_gear(s, x + sz / 2.0f, y + sz / 2.0f, sz / 2.0f, c, RGBA(0, 0, 0, 0)); }
static void g_logo(surface_t *s, int x, int y, int sz, u32 c) { glyph_mos_logo(s, x + sz / 2.0f, y + sz / 2.0f, sz / 2.0f, c, 0); }

typedef struct { const char *name; glyph_fn fn; } gent_t;
#define GE(n) {#n, glyph_##n},
static const gent_t glyphs[] = {
    GLYPH_LIST(GE)
    {"wifi3", g_wifi3}, {"wifi1", g_wifi1}, {"speaker3", g_spk3}, {"speaker1", g_spk1}, {"mute", g_mute},
    {"chev_r", g_chev_r}, {"chev_l", g_chev_l}, {"chev_d", g_chev_d}, {"chev_u", g_chev_u},
    {"gear", g_gear}, {"logo", g_logo},
};

static const int sizes[] = {12, 14, 16, 20, 24, 48};
#define NS ((int)ARRAY_LEN(sizes))

static void sheet_glyphs(const char *path) {
    int n = (int)ARRAY_LEN(glyphs), cols = 4, cw = 360, rh = 64;
    int rows = (n + cols - 1) / cols;
    surface_t *s = surface_new(cols * cw, rows * rh * 2);
    font_t *f = font_get(FONT_REGULAR);
    for (int pass = 0; pass < 2; pass++) {
        u32 bg = pass ? RGB(30, 30, 32) : RGB(250, 250, 250), ink = pass ? RGB(235, 235, 240) : RGB(28, 28, 30);
        gfx_fill(s, 0, pass * rows * rh, s->w, rows * rh, bg);
        for (int i = 0; i < n; i++) {
            int ox = (i % cols) * cw, oy = pass * rows * rh + (i / cols) * rh;
            text_draw(s, f, 11, ox + 6, oy + 12, pass ? RGB(150, 150, 155) : RGB(120, 120, 125), glyphs[i].name);
            int x = ox + 6;
            for (int k = 0; k < NS; k++) {
                int sz = sizes[k];
                glyphs[i].fn(s, x, oy + 18 + (sizes[NS - 1] > 40 && sz < 40 ? (40 - sz) / 2 : 0), sz, ink);
                x += sz + 10;
            }
        }
    }
    png_write(path, s);
    surface_free(s);
}

/* ---------------------------------------------------------------- controles */
static void controls(const char *path) {
    int W = 760, H = 420;
    surface_t *s = surface_new(W, H * 2);
    static char buf[64] = "", sbuf[64] = "";
    for (int pass = 0; pass < 2; pass++) {
        theme_set(pass == 1, 0);
        surface_t *p = surface_new(W, H);
        gfx_fill(p, 0, 0, W, H, T.window_bg);
        ui_t u;
        memset(&u, 0, sizeof u);
        u.s = p; u.mx = -100; u.my = -100; u.cw = W; u.ch = H; u.kfocus = -1;
        bool on = true, off = false;
        int st = 2;
        float v = 0.4f;
        int x = 20, y = 20;
        ui_checkbox(&u, 1, x, y, "Marcado", &on);
        ui_checkbox(&u, 2, x + 120, y, "Desmarcado", &off);
        ui_checkbox_ex(&u, 3, x + 260, y, "Misto", &st, true);
        ui_radio(&u, 4, x + 360, y, "Rádio", true);
        ui_radio(&u, 5, x + 460, y, "Rádio", false);
        y += 40;
        ui_switch(&u, 6, x, y, &on);
        ui_switch(&u, 7, x + 70, y, &off);
        ui_slider(&u, 8, rect_make(x + 150, y, 200, 22), &v, 0, 1);
        y += 44;
        ui_textfield(&u, 9, rect_make(x, y, 200, 24), buf, sizeof buf, "Campo de texto");
        ui_searchfield(&u, 10, rect_make(x + 220, y, 200, 24), sbuf, sizeof sbuf);
        const char *items[] = {"Opção um", "Opção dois"};
        ui_popup(&u, 11, rect_make(x + 440, y, 160, 24), items, 2, 0);
        y += 44;
        ui_button(&u, 12, rect_make(x, y, 100, 24), "Cancelar", false);
        ui_button(&u, 13, rect_make(x + 110, y, 100, 24), "OK", true);
        ui_button_icon(&u, 14, rect_make(x + 230, y, 28, 24), glyph_plus, true);
        ui_button_icon(&u, 15, rect_make(x + 264, y, 28, 24), glyph_reload, true);
        ui_button_icon(&u, 16, rect_make(x + 298, y, 28, 24), glyph_sidebar_toggle, true);
        ui_circle_button(&u, 17, x + 360, y + 12, 28, glyph_plus, true, false);
        int sv = 5;
        ui_stepper(&u, 18, rect_make(x + 400, y, 90, 24), &sv, 0, 10);
        char cb[32] = "Combo";
        ui_combobox(&u, 19, rect_make(x + 510, y, 160, 24), cb, sizeof cb, items, 2, true);
        y += 44;
        ui_disclosure(&u, x, y, false);
        ui_disclosure(&u, x + 30, y, true);
        ui_detail(&u, 20, rect_make(x + 60, y - 4, 300, 28), "Detalhe", 0);
        ui_detail(&u, 21, rect_make(x + 380, y - 4, 300, 28), "Info", 1);
        y += 40;
        ui_popup_inline(&u, 22, rect_make(x, y, 300, 28), items, 2, 1);
        int yy = 2026, mm = 12, dd = 13;
        ui_date_field(&u, 23, rect_make(x + 320, y, 160, 24), &yy, &mm, &dd);
        u32 col = RGB(255, 80, 60);
        ui_color_well(&u, 24, rect_make(x + 500, y, 44, 24), &col);
        y += 44;
        ui_progress_bar(&u, rect_make(x, y, 200, 6), 0.6f, true);
        ui_progress_ring(&u, x + 240, y + 4, 22, 0.6f, true);
        ui_spinner(&u, x + 290, y + 4, 10);
        const char *segs[] = {"Um", "Dois", "Três"};
        ui_segmented(&u, 25, rect_make(x + 330, y - 8, 240, 24), segs, 3, 1);
        y += 40;
        ui_sidebar_item(&u, 26, rect_make(x, y, 200, 28), "Documentos", true, glyph_sb_document);
        ui_sidebar_item(&u, 27, rect_make(x + 210, y, 200, 28), "Downloads", false, glyph_sb_download);
        bool open = true;
        ui_outline_row(&u, 28, rect_make(x + 420, y, 300, 24), 1, true, &open, "Pasta", glyph_sb_desktop, false);
        y += 40;
        int sc = 0; bool asc = true;
        const char *cols[] = {"Nome", "Data", "Tamanho"};
        int xs[] = {0, 200, 360};
        ui_table_header(&u, 29, rect_make(x, y, 500, 24), cols, xs, 3, &sc, &asc);
        gfx_blit(s, p, 0, pass * H);
        surface_free(p);
    }
    png_write(path, s);
    char zp[512];
    snprintf(zp, sizeof zp, "%.*s_x3a.png", (int)(strlen(path) - 4), path);
    png_write_zoom(zp, s, rect_make(0, 0, 380, 210), 3);
    snprintf(zp, sizeof zp, "%.*s_x3b.png", (int)(strlen(path) - 4), path);
    png_write_zoom(zp, s, rect_make(380, 0, 380, 210), 3);
    snprintf(zp, sizeof zp, "%.*s_x3c.png", (int)(strlen(path) - 4), path);
    png_write_zoom(zp, s, rect_make(0, 210, 380, 210), 3);
    snprintf(zp, sizeof zp, "%.*s_x3d.png", (int)(strlen(path) - 4), path);
    png_write_zoom(zp, s, rect_make(380, 210, 380, 210), 3);
    surface_free(s);
}

/* área de status da barra de menus, nos mesmos tamanhos e posições do desktop.c (barra de 28 px) */
static void menubar(const char *path) {
    const int W = 200, H = 28, cy = H / 2;
    surface_t *s = surface_new(W, H);
    gfx_fill(s, 0, 0, W, H, RGBA(178, 170, 160, 255));
    u32 tc = RGBA(20, 20, 20, 255);
    int x = 6, w = 30;
    glyph_bluetooth(s, x + (w - 15) / 2, cy - 8, 15, WITH_ALPHA(tc, 120)); x += w;
    glyph_wifi(s, x + (w - 16) / 2, cy - 8, 16, tc, 3); x += w;
    glyph_search(s, x + (w - 14) / 2, cy - 7, 14, tc); x += w;
    glyph_switches(s, x + (w - 15) / 2, cy - 7, 15, tc); x += w;
    glyph_moon(s, x + (w - 15) / 2, cy - 8, 15, tc); x += w;
    png_write_zoom(path, s, rect_make(0, 0, W, H), 5);
    surface_free(s);
}

/* wi-fi grande (forma) e nos tamanhos de uso, com 3, 2, 1 e 0 barras */
static void wifi_sheet(const char *path) {
    surface_t *s = surface_new(560, 150);
    gfx_fill(s, 0, 0, 560, 150, RGBA(255, 255, 255, 255));
    u32 c = RGBA(20, 20, 20, 255);
    for (int b = 0; b < 4; b++) glyph_wifi(s, 10 + b * 100, 10, 80, c, b == 3 ? 0 : 3 - b);
    int x = 420;
    int szs[] = {12, 14, 16, 22, 32};
    for (int i = 0; i < 5; i++) { glyph_wifi(s, x, 100 - szs[i], szs[i], c, 3); x += szs[i] + 6; }
    glyph_phone(s, 420, 4, 40, c);
    glyph_phone(s, 470, 20, 20, c);
    glyph_phone(s, 500, 24, 14, c);
    png_write(path, s);
    surface_free(s);
}

int main(int argc, char **argv) {
    if (argc < 2) { printf("uso: glifos_host <dir>\n"); return 2; }
    font_init();
    theme_set(false, 0);
    char p[512];
    snprintf(p, sizeof p, "%s/glifos.png", argv[1]);
    sheet_glyphs(p);
    snprintf(p, sizeof p, "%s/controles.png", argv[1]);
    controls(p);
    snprintf(p, sizeof p, "%s/barra.png", argv[1]);
    menubar(p);
    snprintf(p, sizeof p, "%s/wifi.png", argv[1]);
    wifi_sheet(p);
    printf("glifos_host: ok (%d glifos)\n", (int)ARRAY_LEN(glyphs));
    return 0;
}
