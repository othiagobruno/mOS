/* mOS — ícones e glifos desenhados vetorialmente (arte original do projeto) */
#include "ui.h"
#include "compat.h"

/* ============================================================ glifos monocromáticos */
/* logo do mOS: um "m" de hastes arredondadas; com fundo opaco vira um disco com o "m" recortado */
void glyph_mos_logo(surface_t *s, float cx, float cy, float r, u32 c, u32 bg) {
    bool disc = C_A(bg) == 255;
    u32 ink = c;
    float k = disc ? 0.62f : 1.0f; /* tamanho do "m" relativo ao raio */
    if (disc) { gfx_circle(s, cx, cy, r, c); ink = bg; }
    float sw = r * 0.24f * k, half = r * 0.78f * k;
    float x0 = cx - half + sw / 2, x2 = cx + half - sw / 2, x1 = (x0 + x2) / 2;
    float R = (x1 - x0) / 2;
    float archy = cy - r * 0.18f * k, bot = cy + r * 0.62f * k;
    gfx_line(s, x0, archy - R * 0.9f, x0, bot, sw, ink);
    gfx_line(s, x1, archy, x1, bot, sw, ink);
    gfx_line(s, x2, archy, x2, bot, sw, ink);
    for (int a = 0; a < 2; a++) {
        float ax = a ? (x1 + x2) / 2 : (x0 + x1) / 2;
        gfx_ring_arc(s, ax, archy, R + sw / 2, sw, 3 * PI_F / 2, 2 * PI_F, ink);
        gfx_ring_arc(s, ax, archy, R + sw / 2, sw, 0, PI_F / 2, ink);
    }
}

/* os demais glifos monocromáticos ficam em kernel/ui/glifos.c */

/* ============================================================ ícones coloridos */
void icon_folder(surface_t *s, int x, int y, int sz, u32 tint) {
    float u = sz / 64.0f;
    u32 back = color_mix(tint, RGB(40, 90, 150), 60), front_t = color_lighten(tint, 30), front_b = tint;
    gfx_round_rect_ex(s, x + 4 * u, y + 10 * u, 24 * u, 10 * u, 3 * u, 3 * u, 0, 0, back, back);
    gfx_round_rect(s, x + 4 * u, y + 14 * u, 56 * u, 42 * u, 4 * u, back);
    gfx_shadow(s, (int)(x + 4 * u), (int)(y + 19 * u), (int)(56 * u), (int)(37 * u), 4 * u, 3 * u, 50, 0);
    gfx_round_rect_grad(s, x + 4 * u, y + 19 * u, 56 * u, 37 * u, 4 * u, front_t, front_b);
    gfx_fill(s, (int)(x + 6 * u), (int)(y + 20 * u), (int)(52 * u), 1, RGBA(255, 255, 255, 120));
}

void icon_document(surface_t *s, int x, int y, int sz, const char *ext) {
    float u = sz / 64.0f;
    float px = x + 12 * u, py = y + 4 * u, w = 40 * u, h = 56 * u, fold = 12 * u;
    float shape[] = {px, py, px + w - fold, py, px + w, py + fold, px + w, py + h, px, py + h};
    float sh[10];
    for (int i = 0; i < 10; i++) sh[i] = shape[i] + (i % 2 ? 1.2f * u : 0);
    gfx_polygon(s, sh, 5, RGBA(0, 0, 0, 60));
    gfx_polygon(s, shape, 5, RGB(252, 252, 252));
    float corner[] = {px + w - fold, py, px + w, py + fold, px + w - fold, py + fold};
    gfx_polygon(s, corner, 3, RGB(214, 214, 214));
    for (int i = 0; i < 6; i++) gfx_fill(s, (int)(px + 6 * u), (int)(py + (18 + i * 6) * u), (int)((i == 5 ? 16 : 28) * u), MAX(1, (int)u), RGB(196, 196, 196));
    if (ext && sz >= 32) {
        font_t *f = font_get(FONT_BOLD);
        float fs = 9 * u + 2;
        int tw = text_width(f, fs, ext);
        text_draw(s, f, fs, (int)(px + (w - tw) / 2), (int)(py + h - 5 * u), RGB(120, 120, 120), ext);
    }
}

void icon_disk(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    gfx_shadow(s, (int)(x + 4 * u), (int)(y + 16 * u), (int)(56 * u), (int)(34 * u), 5 * u, 4 * u, 70, (int)(2 * u));
    gfx_round_rect_grad(s, x + 4 * u, y + 16 * u, 56 * u, 34 * u, 5 * u, RGB(236, 236, 238), RGB(176, 176, 180));
    gfx_round_rect_stroke(s, x + 4 * u, y + 16 * u, 56 * u, 34 * u, 5 * u, 1, RGBA(0, 0, 0, 60));
    gfx_fill(s, (int)(x + 6 * u), (int)(y + 40 * u), (int)(52 * u), 1, RGBA(0, 0, 0, 50));
    gfx_circle(s, x + 52 * u, y + 45 * u, 2 * u, RGB(110, 220, 120));
    for (int i = 0; i < 6; i++) gfx_fill(s, (int)(x + (10 + i * 4) * u), (int)(y + 43 * u), (int)(2 * u), (int)(5 * u), RGBA(0, 0, 0, 50));
}

void icon_trash(surface_t *s, int x, int y, int sz, bool full) {
    float u = sz / 64.0f;
    float body[] = {x + 14 * u, y + 14 * u, x + 50 * u, y + 14 * u, x + 46 * u, y + 60 * u, x + 18 * u, y + 60 * u};
    gfx_polygon(s, body, 4, RGBA(225, 228, 232, 180));
    for (int i = 0; i < 6; i++) {
        float t = i / 5.0f;
        gfx_line(s, x + (17 + t * 30) * u, y + 16 * u, x + (20 + t * 24) * u, y + 58 * u, 1.1f * u, RGBA(120, 124, 130, 200));
    }
    for (int j = 0; j < 7; j++) {
        float yy = y + (20 + j * 6) * u, inset = j * 0.55f * u;
        gfx_line(s, x + 15 * u + inset, yy, x + 49 * u - inset, yy, 0.8f * u, RGBA(150, 154, 160, 160));
    }
    gfx_round_rect(s, x + 11 * u, y + 9 * u, 42 * u, 6 * u, 3 * u, RGB(205, 208, 214));
    gfx_round_rect_stroke(s, x + 11 * u, y + 9 * u, 42 * u, 6 * u, 3 * u, 1, RGBA(0, 0, 0, 60));
    if (full) for (int i = 0; i < 3; i++) gfx_round_rect(s, x + (20 + i * 8) * u, y + (4 + i * 2) * u, 12 * u, 8 * u, 2, RGB(250, 250, 250));
}

/* ------------------------------------------------------------ fundo "squircle" comum */
static void tile(surface_t *s, int x, int y, int sz, u32 top, u32 bot) {
    float u = sz / 64.0f;
    gfx_shadow(s, (int)(x + 5 * u), (int)(y + 5 * u), (int)(54 * u), (int)(54 * u), 12 * u, 4 * u, 70, (int)(1.5f * u));
    gfx_round_rect_grad(s, x + 5 * u, y + 5 * u, 54 * u, 54 * u, 12 * u, top, bot);
    gfx_round_rect_stroke(s, x + 5 * u, y + 5 * u, 54 * u, 54 * u, 12 * u, 1, RGBA(0, 0, 0, 40));
}

void icon_arquivos(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    tile(s, x, y, sz, RGB(96, 196, 255), RGB(18, 110, 228));
    /* pasta branca estilizada */
    gfx_round_rect_ex(s, x + 16 * u, y + 20 * u, 14 * u, 6 * u, 2 * u, 2 * u, 0, 0, RGBA(255, 255, 255, 200), RGBA(255, 255, 255, 200));
    gfx_round_rect(s, x + 16 * u, y + 24 * u, 32 * u, 22 * u, 3 * u, RGBA(255, 255, 255, 200));
    gfx_round_rect_grad(s, x + 16 * u, y + 28 * u, 32 * u, 18 * u, 3 * u, RGB(255, 255, 255), RGB(226, 238, 252));
}

void icon_horizonte(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f, cx = x + 32 * u, cy = y + 32 * u, r = 27 * u;
    gfx_circle(s, cx, cy + 1.5f * u, r, RGBA(0, 0, 0, 60));
    gfx_circle(s, cx, cy, r, RGB(250, 250, 252));
    gfx_round_rect_grad(s, cx - r + 2 * u, cy - r + 2 * u, 2 * r - 4 * u, 2 * r - 4 * u, r - 2 * u, RGB(40, 120, 230), RGB(130, 200, 255));
    /* sol nascendo no horizonte */
    surface_t *sc = s;
    rect_t pc = surface_push_clip(sc, rect_make((int)(cx - r), (int)(cy - r), (int)(2 * r), (int)(r + 6 * u)));
    gfx_circle(s, cx, cy + 6 * u, 11 * u, RGB(255, 196, 70));
    surface_pop_clip(sc, pc);
    rect_t pc2 = surface_push_clip(sc, rect_make((int)(cx - r), (int)(cy + 6 * u), (int)(2 * r), (int)(r)));
    gfx_circle(s, cx, cy, r - 2 * u, RGB(30, 80, 160));
    for (int i = 0; i < 3; i++) gfx_fill(s, (int)(cx - r), (int)(cy + (10 + i * 5) * u), (int)(2 * r), MAX(1, (int)(u)), RGBA(255, 255, 255, 60 - i * 15));
    surface_pop_clip(sc, pc2);
    gfx_line(s, cx - r + 3 * u, cy + 6 * u, cx + r - 3 * u, cy + 6 * u, 1.2f * u, RGBA(255, 255, 255, 220));
    gfx_circle_stroke(s, cx, cy, r, 2 * u, RGB(220, 222, 228));
}

void icon_terminal(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    tile(s, x, y, sz, RGB(70, 70, 74), RGB(30, 30, 32));
    gfx_round_rect(s, x + 9 * u, y + 9 * u, 46 * u, 46 * u, 9 * u, RGB(18, 18, 18));
    gfx_line(s, x + 17 * u, y + 22 * u, x + 25 * u, y + 28 * u, 2.6f * u, RGB(240, 240, 240));
    gfx_line(s, x + 25 * u, y + 28 * u, x + 17 * u, y + 34 * u, 2.6f * u, RGB(240, 240, 240));
    gfx_fill(s, (int)(x + 28 * u), (int)(y + 34 * u), (int)(12 * u), (int)(2.6f * u), RGB(240, 240, 240));
}

void icon_prefs(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    gfx_circle(s, x + 32 * u, y + 33.5f * u, 27 * u, RGBA(0, 0, 0, 60));
    gfx_round_rect_grad(s, x + 5 * u, y + 5 * u, 54 * u, 54 * u, 27 * u, RGB(178, 180, 186), RGB(120, 122, 128));
    glyph_gear(s, x + 32 * u, y + 32 * u, 20 * u, RGB(70, 72, 78), RGB(170, 172, 178));
    glyph_gear(s, x + 32 * u, y + 31 * u, 19 * u, RGB(232, 232, 236), RGB(150, 152, 158));
}

void icon_editor(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    gfx_shadow(s, (int)(x + 12 * u), (int)(y + 6 * u), (int)(40 * u), (int)(52 * u), 3 * u, 3 * u, 60, (int)u);
    gfx_round_rect(s, x + 12 * u, y + 6 * u, 40 * u, 52 * u, 3 * u, RGB(252, 252, 250));
    for (int i = 0; i < 7; i++) gfx_fill(s, (int)(x + 17 * u), (int)(y + (14 + i * 6) * u), (int)((i == 6 ? 18 : 30) * u), MAX(1, (int)(1.2f * u)), RGB(150, 150, 160));
    /* caneta */
    gfx_line(s, x + 52 * u, y + 14 * u, x + 32 * u, y + 46 * u, 6 * u, RGB(40, 100, 220));
    gfx_line(s, x + 52 * u, y + 14 * u, x + 49 * u, y + 19 * u, 6 * u, RGB(30, 30, 30));
    float tip[] = {x + 29.5f * u, y + 44 * u, x + 34.5f * u, y + 47.5f * u, x + 29 * u, y + 52 * u};
    gfx_polygon(s, tip, 3, RGB(230, 200, 150));
}

void icon_notas(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    tile(s, x, y, sz, RGB(255, 232, 120), RGB(250, 205, 60));
    gfx_round_rect_ex(s, x + 5 * u, y + 5 * u, 54 * u, 14 * u, 12 * u, 12 * u, 0, 0, RGB(248, 248, 246), RGB(232, 232, 230));
    for (int i = 0; i < 4; i++) gfx_fill(s, (int)(x + 12 * u), (int)(y + (28 + i * 7) * u), (int)(40 * u), MAX(1, (int)u), RGBA(160, 120, 20, 120));
}

void icon_calc(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    tile(s, x, y, sz, RGB(90, 90, 94), RGB(44, 44, 46));
    gfx_round_rect(s, x + 12 * u, y + 11 * u, 40 * u, 10 * u, 2 * u, RGB(170, 200, 170));
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 4; i++) {
            u32 c = i == 3 ? RGB(255, 149, 0) : RGB(180, 180, 184);
            gfx_round_rect(s, x + (12 + i * 10.5f) * u, y + (26 + j * 9.5f) * u, 8 * u, 7.5f * u, 2 * u, c);
        }
}

void icon_calendario(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    datetime_t dt;
    rtc_now(&dt);
    static const char *mo[12] = {"JAN", "FEV", "MAR", "ABR", "MAI", "JUN", "JUL", "AGO", "SET", "OUT", "NOV", "DEZ"};
    gfx_shadow(s, (int)(x + 7 * u), (int)(y + 7 * u), (int)(50 * u), (int)(50 * u), 8 * u, 3 * u, 70, (int)u);
    gfx_round_rect(s, x + 7 * u, y + 7 * u, 50 * u, 50 * u, 8 * u, RGB(252, 252, 252));
    gfx_round_rect_ex(s, x + 7 * u, y + 7 * u, 50 * u, 14 * u, 8 * u, 8 * u, 0, 0, RGB(250, 80, 70), RGB(220, 50, 46));
    text_draw_center(s, font_get(FONT_SEMIBOLD), 9 * u + 1, rect_make((int)(x + 7 * u), (int)(y + 7 * u), (int)(50 * u), (int)(14 * u)), RGB(255, 255, 255), mo[dt.month - 1]);
    char d[4];
    snprintf(d, sizeof d, "%d", dt.day);
    text_draw_center(s, font_get(FONT_MEDIUM), 26 * u, rect_make((int)(x + 7 * u), (int)(y + 22 * u), (int)(50 * u), (int)(33 * u)), RGB(30, 30, 30), d);
}

void icon_atividade(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    tile(s, x, y, sz, RGB(56, 56, 60), RGB(18, 18, 20));
    for (int i = 0; i < 4; i++) gfx_fill(s, (int)(x + 10 * u), (int)(y + (16 + i * 10) * u), (int)(44 * u), 1, RGBA(80, 255, 120, 40));
    float pts[] = {10, 40, 18, 38, 23, 26, 29, 44, 35, 20, 41, 36, 47, 30, 54, 34};
    for (int i = 0; i < 7; i++)
        gfx_line(s, x + pts[i * 2] * u, y + pts[i * 2 + 1] * u, x + pts[i * 2 + 2] * u, y + pts[i * 2 + 3] * u, 1.8f * u, RGB(90, 240, 120));
}

void icon_console(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    tile(s, x, y, sz, RGB(240, 240, 240), RGB(200, 200, 204));
    gfx_round_rect(s, x + 11 * u, y + 11 * u, 42 * u, 42 * u, 5 * u, RGB(30, 30, 30));
    static const int lens[6] = {30, 22, 34, 18, 28, 12};
    for (int i = 0; i < 6; i++)
        gfx_fill(s, (int)(x + 15 * u), (int)(y + (16 + i * 6) * u), (int)(lens[i] * u), MAX(1, (int)(2 * u)), i == 2 ? RGB(250, 200, 60) : RGB(200, 200, 200));
}

void icon_musica(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    gfx_circle(s, x + 32 * u, y + 33.5f * u, 27 * u, RGBA(0, 0, 0, 60));
    gfx_round_rect_grad(s, x + 5 * u, y + 5 * u, 54 * u, 54 * u, 27 * u, RGB(255, 110, 140), RGB(200, 40, 120));
    gfx_line(s, x + 27 * u, y + 44 * u, x + 27 * u, y + 18 * u, 2.6f * u, RGB(255, 255, 255));
    gfx_line(s, x + 43 * u, y + 40 * u, x + 43 * u, y + 14 * u, 2.6f * u, RGB(255, 255, 255));
    float beam[] = {x + 25.7f * u, y + 18 * u, x + 44.3f * u, y + 13 * u, x + 44.3f * u, y + 19 * u, x + 25.7f * u, y + 24 * u};
    gfx_polygon(s, beam, 4, RGB(255, 255, 255));
    gfx_round_rect(s, x + 19 * u, y + 40 * u, 10 * u, 8 * u, 4 * u, RGB(255, 255, 255));
    gfx_round_rect(s, x + 35 * u, y + 36 * u, 10 * u, 8 * u, 4 * u, RGB(255, 255, 255));
}

void icon_minas(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    tile(s, x, y, sz, RGB(120, 200, 110), RGB(50, 140, 60));
    for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++)
        gfx_round_rect(s, x + (13 + i * 13) * u, y + (13 + j * 13) * u, 11 * u, 11 * u, 2 * u, (i + j) % 2 ? RGB(170, 220, 140) : RGB(150, 205, 120));
    gfx_circle(s, x + 32 * u, y + 32 * u, 6 * u, RGB(30, 30, 30));
    for (int k = 0; k < 4; k++) {
        float a = k * PI_F / 4;
        gfx_line(s, x + 32 * u - fcos(a) * 9 * u, y + 32 * u - fsin(a) * 9 * u, x + 32 * u + fcos(a) * 9 * u, y + 32 * u + fsin(a) * 9 * u, 1.6f * u, RGB(30, 30, 30));
    }
}

void icon_visualizador(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    gfx_shadow(s, (int)(x + 8 * u), (int)(y + 10 * u), (int)(48 * u), (int)(40 * u), 3 * u, 3 * u, 70, (int)u);
    gfx_round_rect(s, x + 8 * u, y + 10 * u, 48 * u, 40 * u, 3 * u, RGB(250, 250, 250));
    gfx_grad_v(s, (int)(x + 11 * u), (int)(y + 13 * u), (int)(42 * u), (int)(34 * u), RGB(90, 160, 240), RGB(200, 230, 255));
    float m1[] = {x + 11 * u, y + 47 * u, x + 26 * u, y + 26 * u, x + 38 * u, y + 47 * u};
    float m2[] = {x + 28 * u, y + 47 * u, x + 41 * u, y + 32 * u, x + 53 * u, y + 47 * u};
    gfx_polygon(s, m1, 3, RGB(60, 140, 80));
    gfx_polygon(s, m2, 3, RGB(40, 110, 60));
    gfx_circle(s, x + 44 * u, y + 21 * u, 4 * u, RGB(255, 220, 90));
}

/* ------------------------------------------------------------ cache por tamanho */
typedef struct { app_t *a; int size; bool dark; surface_t *s; u64 time_key; } icache_t;
static icache_t icache[256];
static int nicache;

/* Variante escura (como os ícones do sistema no modo escuro): se a base do ícone é clara e neutra
 * (papel, vidro branco), os tons claros neutros viram cinza-escuro; cores e traços são mantidos. */
static void icon_make_dark(surface_t *s) {
    int n = s->w * s->h, opaque = 0, lightn = 0;
    for (int i = 0; i < n; i++) {
        u32 p = s->px[i], a = p >> 24;
        if (a < 200) continue;
        opaque++;
        int r = C_R(p), g = C_G(p), b = C_B(p);
        int mx = MAX(r, MAX(g, b)), mn = MIN(r, MIN(g, b));
        if (mn > 200 && mx - mn < 36) lightn++;
    }
    if (!opaque || lightn * 100 / opaque < 30) return; /* ícone de base colorida: não muda */
    /* marca os pixels saturados; claros vizinhos deles (texto sobre faixa colorida) são preservados */
    u8 *sat = kcalloc((usize)n, 1);
    for (int i = 0; i < n; i++) {
        u32 p = s->px[i], a = p >> 24;
        if (a < 128) continue;
        int r = C_R(p) * 255 / a, g = C_G(p) * 255 / a, b = C_B(p) * 255 / a;
        int mx = MAX(r, MAX(g, b)), mn = MIN(r, MIN(g, b));
        if (mx - mn > 90) sat[i] = 1;
    }
    int rad = MAX(2, s->w / 24);
    for (int i = 0; i < n; i++) {
        u32 p = s->px[i], a = p >> 24;
        if (!a) continue;
        int x = i % s->w, y = i / s->w;
        bool near_color = false;
        for (int dy = -rad; dy <= rad && !near_color; dy++)
            for (int dx = -rad; dx <= rad; dx++) {
                int xx = x + dx, yy = y + dy;
                if (xx >= 0 && yy >= 0 && xx < s->w && yy < s->h && sat[yy * s->w + xx]) { near_color = true; break; }
            }
        if (near_color) continue;
        /* despré-multiplica */
        int r = C_R(p) * 255 / a, g = C_G(p) * 255 / a, b = C_B(p) * 255 / a;
        int mx = MAX(r, MAX(g, b)), mn = MIN(r, MIN(g, b));
        if (mx - mn >= 44) continue;
        int L = (r * 77 + g * 150 + b * 29) >> 8;
        int nl;
        if (mx >= 150) nl = CLAMP(268 - L * 86 / 100, 26, 120);   /* base clara: 255 -> ~49, 200 -> ~96 */
        else if (mx < 90) nl = CLAMP(236 - L, 160, 236);           /* texto/traço escuro vira claro */
        else continue;
        int d = nl - L;
        r = CLAMP(r + d, 0, 255); g = CLAMP(g + d, 0, 255); b = CLAMP(b + d, 0, 255);
        s->px[i] = (a << 24) | ((u32)(r * a / 255) << 16) | ((u32)(g * a / 255) << 8) | (u32)(b * a / 255);
    }
    kfree(sat);
}

void icon_forget(app_t *a) {
    for (int i = 0; i < nicache;) {
        if (icache[i].a != a) { i++; continue; }
        surface_free(icache[i].s);
        memmove(icache + i, icache + i + 1, sizeof(icache_t) * (nicache - i - 1));
        nicache--;
    }
}
/* Ícone de app do macOS (.icns) no ladrilho dos ícones do sistema: a arte do macOS 11+ vem com ~10% de margem
 * transparente (a grade de 824 em 1024). O que tem desenho é recortado e cobre o ladrilho (margem de 6% e raio de
 * 22,5%, os da placa de icon_for), com os cantos arredondados; sem isso o ícone ficava menor que os do sistema, numa
 * placa branca. Devolve false se o ícone está vazio. */
static bool icon_cover(surface_t *d, const surface_t *src, int size) {
    int x0 = src->w, y0 = src->h, x1 = -1, y1 = -1;
    for (int y = 0; y < src->h; y++) {
        const u32 *row = src->px + (usize)y * src->stride;
        for (int x = 0; x < src->w; x++)
            if ((row[x] >> 24) > 24) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    }
    if (x1 < x0 || y1 < y0) return false;
    int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
    surface_t sub = {bw, bh, src->stride, src->px + (usize)y0 * src->stride + x0, {0, 0, bw, bh}, 0, 0};
    float m = size * 0.06f, w = size - 2 * m, r = size * 0.225f;
    float k = (w / bw > w / bh) ? w / bw : w / bh;   /* cobre: o lado menor preenche, o maior é cortado */
    int dw = (int)(bw * k + 0.5f), dh = (int)(bh * k + 0.5f);
    surface_clip(d, rect_make((int)m, (int)m, (int)(w + 0.5f), (int)(w + 0.5f)));
    gfx_blit_scaled(d, &sub, (int)(m + (w - dw) / 2), (int)(m + (w - dh) / 2), dw, dh, 255);
    surface_reset_clip(d);
    /* cantos arredondados com antisserrilhado (pixels pré-multiplicados: os quatro canais escalam juntos) */
    for (int y = 0; y < size; y++) {
        u32 *row = d->px + (usize)y * d->stride;
        for (int x = 0; x < size; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float cx = CLAMP(px, m + r, m + w - r), cy = CLAMP(py, m + r, m + w - r);
            float dx = px - cx, dy = py - cy, dist = dx * dx + dy * dy;
            if (dist <= (r - 1) * (r - 1)) continue;
            float cov = r - fsqrt(dist) + 0.5f;
            if (cov >= 1) continue;
            if (cov <= 0) { row[x] = 0; continue; }
            u32 p = row[x], c = (u32)(cov * 256);
            row[x] = (((p >> 24) * c >> 8) << 24) | ((((p >> 16) & 255) * c >> 8) << 16) | ((((p >> 8) & 255) * c >> 8) << 8) | ((p & 255) * c >> 8);
        }
    }
    return true;
}
surface_t *icon_for(app_t *a, int size) {
    size = CLAMP(size, 8, 256);
    bool dark = T.dark;
    u64 time_key = 0;
    if (a->exec && (!strcmp(a->exec, "calendario") || !strcmp(a->exec, "relogio"))) {
        datetime_t now;
        rtc_now(&now);
        time_key = ((u64)now.year * 13 + now.month) * 32 + now.day;
        if (!strcmp(a->exec, "relogio")) time_key = (time_key * 24 + now.hour) * 60 + now.minute;
    }
    for (int i = 0; i < nicache; i++) if (icache[i].a == a && icache[i].size == size && icache[i].dark == dark) {
        if (icache[i].time_key == time_key) return icache[i].s;
        surface_free(icache[i].s);
        memmove(icache + i, icache + i + 1, sizeof(icache_t) * (nicache - i - 1));
        nicache--;
        break;
    }
    surface_t *s = surface_new(size, size);
    memset(s->px, 0, (usize)size * size * 4);
    /* ícone que o app pôs em tempo de execução (NSApplication setApplicationIconImage:) */
    {
        extern surface_t *compat_app_custom_icon(app_t *a);
        surface_t *cust = compat_app_custom_icon(a);
        if (cust) {
            if (!icon_cover(s, cust, size)) gfx_blit_scaled(s, cust, 0, 0, size, size, 255);   /* cobre o ladrilho, como o .icns */
            if (nicache == ARRAY_LEN(icache)) { surface_free(icache[0].s); memmove(icache, icache + 1, sizeof(icache_t) * (nicache - 1)); nicache--; }
            icache[nicache++] = (icache_t){a, size, dark, s, time_key};
            return s;
        }
    }
    /* apps do macOS: o ícone do próprio bundle (.icns), se o mOS conseguir ler */
    const char *bundle = compat_app_bundle(a), *ex = a->exec;
    extern bool horizonte_motor_bundle(const char *bundle);
    if (horizonte_motor_bundle(bundle)) { bundle = NULL; ex = "horizonte"; }   /* o motor Chromium do Horizonte: ícone do Horizonte */
    /* um pouco maior que o ladrilho: o recorte da margem transparente não amplia o ícone */
    surface_t *bic = bundle ? macho_bundle_icon(bundle, MIN(1024, size * 5 / 4)) : NULL;
    bool native_icon = false;
    if (bic && icon_cover(s, bic, size)) native_icon = true;   /* já ocupa o ladrilho do sistema, sem placa */
    else if (tahoe_icon(ex, s, 0, 0, size)) native_icon = true;
    else if (a->draw_icon) a->draw_icon(s, 0, 0, size);
    /* Padrão do sistema: todo ícone de app é um quadrado arredondado. Ícones de outro formato
     * (redondos, recortados) são colocados, reduzidos, sobre uma placa clara (ou escura). */
    /* O catálogo nativo já inclui a placa e as margens: não acrescentar
     * outra placa quando seus cantos transparentes passam pelo teste abaixo. */
    if (!native_icon && a->exec && strcmp(a->exec, "downloads") && size >= 16) {
        /* 15% a partir do canto: dentro de um quadrado arredondado (raio ~22%), fora de um círculo */
        int k = size * 15 / 100;
        u32 c_tl = s->px[(usize)k * s->stride + k] >> 24, c_tr = s->px[(usize)k * s->stride + size - 1 - k] >> 24;
        u32 c_bl = s->px[(usize)(size - 1 - k) * s->stride + k] >> 24, c_br = s->px[(usize)(size - 1 - k) * s->stride + size - 1 - k] >> 24;
        if (c_tl < 60 && c_tr < 60 && c_bl < 60 && c_br < 60) {
            surface_t *t = surface_new(size, size);
            memset(t->px, 0, (usize)size * size * 4);
            float m = size * 0.06f, w = size - 2 * m, r = size * 0.225f;
            if (dark) gfx_round_rect_grad(t, m, m, w, w, r, RGB(64, 64, 68), RGB(44, 44, 48));
            else gfx_round_rect_grad(t, m, m, w, w, r, RGB(255, 255, 255), RGB(236, 236, 240));
            gfx_specular_rim(t, m, m, w, w, r, dark ? 70 : 150);
            int isz = (int)(w * 0.80f), off = (size - isz) / 2;
            gfx_blit_scaled(t, s, off, off, isz, isz, 255);
            surface_free(s);
            s = t;
        }
    }
    if (dark) icon_make_dark(s);
    if (nicache == ARRAY_LEN(icache)) { surface_free(icache[0].s); memmove(icache, icache + 1, sizeof(icache_t) * (nicache - 1)); nicache--; }
    icache[nicache++] = (icache_t){a, size, dark, s, time_key};
    return s;
}
