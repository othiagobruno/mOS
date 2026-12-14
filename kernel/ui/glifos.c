/* mOS — glifos monocromáticos do sistema (arte original do projeto) e o motor que os desenha.
 *
 * Todo glifo é descrito numa grade de 16 x 16 unidades e escalado para sz px. O motor guarda as
 * primitivas (traços, polilinhas, arcos, contornos, preenchimentos) e, no fim, calcula para cada pixel
 * a distância com sinal até cada uma. A cobertura do pixel é a maior cobertura entre as primitivas
 * vezes (1 - a maior entre os furos), e o pixel recebe um blend só. Assim:
 *   - junções e cruzamentos não somam alfa (cores translúcidas ficam uniformes);
 *   - furos são de verdade: o fundo aparece por eles, em qualquer tema;
 *   - pontas e junções são redondas, e a espessura acompanha o tamanho (gp_stroke_px). */
#include "ui.h"

enum { GP_SEG, GP_PATH, GP_ARC, GP_CIRCLE, GP_RRECT, GP_POLY };

float gp_stroke_px(int sz) { return MAX(1.2f, sz * 0.09f); }

void gp_begin(gpath_t *g, surface_t *s, float x, float y, float sz, u32 c) {
    g->s = s; g->ox = x; g->oy = y; g->k = sz / 16.0f; g->c = c;
    g->w = gp_stroke_px((int)(sz + 0.5f));
    g->hole = false; g->n = 0; g->npts = 0;
}
void gp_weight(gpath_t *g, float mul) { g->w = gp_stroke_px((int)(g->k * 16 + 0.5f)) * mul; }
void gp_hole(gpath_t *g, bool on) { g->hole = on; }

static gpath_prim_t *gp_add(gpath_t *g, int kind, bool fill) {
    if (g->n >= GP_MAXPRIM) return NULL;
    gpath_prim_t *p = &g->pr[g->n++];
    p->kind = (u8)kind; p->fill = fill; p->hole = g->hole; p->w = g->w; p->at = 0; p->n = 0;
    return p;
}
static float GX(gpath_t *g, float u) { return g->ox + u * g->k; }
static float GY(gpath_t *g, float u) { return g->oy + u * g->k; }

void gp_line(gpath_t *g, float x0, float y0, float x1, float y1) {
    gpath_prim_t *p = gp_add(g, GP_SEG, false);
    if (!p) return;
    p->p[0] = GX(g, x0); p->p[1] = GY(g, y0); p->p[2] = GX(g, x1); p->p[3] = GY(g, y1);
}
static bool gp_points(gpath_t *g, gpath_prim_t *p, const float *xy, int n) {
    if (g->npts + 2 * n > GP_MAXPTS) { g->n--; return false; }
    p->at = (short)g->npts; p->n = (short)n;
    for (int i = 0; i < n; i++) { g->pts[g->npts++] = GX(g, xy[2 * i]); g->pts[g->npts++] = GY(g, xy[2 * i + 1]); }
    return true;
}
void gp_path(gpath_t *g, const float *xy, int n, bool closed) {
    if (n < 2) return;
    gpath_prim_t *p = gp_add(g, GP_PATH, false);
    if (!p || !gp_points(g, p, xy, n)) return;
    p->p[0] = closed;
}
void gp_poly(gpath_t *g, const float *xy, int n) {
    if (n < 3) return;
    gpath_prim_t *p = gp_add(g, GP_POLY, true);
    if (p) gp_points(g, p, xy, n);
}
void gp_arc(gpath_t *g, float cx, float cy, float r, float a0, float a1) {
    gpath_prim_t *p = gp_add(g, GP_ARC, false);
    if (!p) return;
    float r0 = a0 * PI_F / 180, sw = (a1 - a0) * PI_F / 180;
    if (sw < 0) sw = -sw, r0 = a1 * PI_F / 180;
    p->p[0] = GX(g, cx); p->p[1] = GY(g, cy); p->p[2] = r * g->k; p->p[3] = r0; p->p[4] = sw;
}
void gp_circle(gpath_t *g, float cx, float cy, float r) {
    gpath_prim_t *p = gp_add(g, GP_CIRCLE, false);
    if (p) { p->p[0] = GX(g, cx); p->p[1] = GY(g, cy); p->p[2] = r * g->k; }
}
void gp_disc(gpath_t *g, float cx, float cy, float r) {
    gpath_prim_t *p = gp_add(g, GP_CIRCLE, true);
    if (p) { p->p[0] = GX(g, cx); p->p[1] = GY(g, cy); p->p[2] = r * g->k; }
}
static void gp_rr(gpath_t *g, float x, float y, float w, float h, float r, bool fill) {
    gpath_prim_t *p = gp_add(g, GP_RRECT, fill);
    if (!p) return;
    p->p[0] = GX(g, x + w / 2); p->p[1] = GY(g, y + h / 2);
    p->p[2] = w * g->k / 2; p->p[3] = h * g->k / 2; p->p[4] = MIN(r, MIN(w, h) / 2) * g->k;
}
void gp_rrect(gpath_t *g, float x, float y, float w, float h, float r) { gp_rr(g, x, y, w, h, r, false); }
void gp_rrect_fill(gpath_t *g, float x, float y, float w, float h, float r) { gp_rr(g, x, y, w, h, r, true); }

/* atan2 polinomial (erro < 0,01 rad: sobra para decidir se o pixel está no arco) */
static float gp_atan2(float y, float x) {
    float ax = fabsf_(x), ay = fabsf_(y);
    if (ax < 1e-6f && ay < 1e-6f) return 0;
    float a = MIN(ax, ay) / MAX(ax, ay), s = a * a;
    float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
    if (ay > ax) r = 1.57079637f - r;
    if (x < 0) r = PI_F - r;
    return y < 0 ? -r : r;
}
static float seg_d(float px, float py, float x0, float y0, float x1, float y1) {
    float dx = x1 - x0, dy = y1 - y0, ll = dx * dx + dy * dy;
    float h = ll > 0 ? ((px - x0) * dx + (py - y0) * dy) / ll : 0;
    h = CLAMP(h, 0.0f, 1.0f);
    float ex = px - x0 - dx * h, ey = py - y0 - dy * h;
    return fsqrt(ex * ex + ey * ey);
}
/* distância (traço: sem sinal; preenchimento: negativa dentro) de um ponto em px a uma primitiva */
static float prim_d(const gpath_t *g, const gpath_prim_t *p, float px, float py) {
    switch (p->kind) {
    case GP_SEG: return seg_d(px, py, p->p[0], p->p[1], p->p[2], p->p[3]);
    case GP_PATH: {
        const float *q = g->pts + p->at;
        float d = 1e9f;
        int segs = p->p[0] != 0 ? p->n : p->n - 1;
        for (int i = 0; i < segs; i++) {
            int j = (i + 1) % p->n;
            d = MIN(d, seg_d(px, py, q[2 * i], q[2 * i + 1], q[2 * j], q[2 * j + 1]));
        }
        return d;
    }
    case GP_ARC: {
        float dx = px - p->p[0], dy = py - p->p[1];
        float rel = gp_atan2(dy, dx) - p->p[3];
        while (rel < 0) rel += 2 * PI_F;
        while (rel >= 2 * PI_F) rel -= 2 * PI_F;
        if (rel <= p->p[4]) return fabsf_(fsqrt(dx * dx + dy * dy) - p->p[2]);
        float e0x = p->p[0] + fcos(p->p[3]) * p->p[2], e0y = p->p[1] + fsin(p->p[3]) * p->p[2];
        float e1x = p->p[0] + fcos(p->p[3] + p->p[4]) * p->p[2], e1y = p->p[1] + fsin(p->p[3] + p->p[4]) * p->p[2];
        float a = fsqrt((px - e0x) * (px - e0x) + (py - e0y) * (py - e0y));
        float b = fsqrt((px - e1x) * (px - e1x) + (py - e1y) * (py - e1y));
        return MIN(a, b);
    }
    case GP_CIRCLE: {
        float d = fsqrt((px - p->p[0]) * (px - p->p[0]) + (py - p->p[1]) * (py - p->p[1])) - p->p[2];
        return p->fill ? d : fabsf_(d);
    }
    case GP_RRECT: {
        float r = p->p[4];
        float qx = fabsf_(px - p->p[0]) - (p->p[2] - r), qy = fabsf_(py - p->p[1]) - (p->p[3] - r);
        float mx = MAX(qx, 0.0f), my = MAX(qy, 0.0f);
        float d = fsqrt(mx * mx + my * my) + MIN(MAX(qx, qy), 0.0f) - r;
        return p->fill ? d : fabsf_(d);
    }
    case GP_POLY: {
        const float *q = g->pts + p->at;
        float d = 1e9f;
        bool in = false;
        for (int i = 0, j = p->n - 1; i < p->n; j = i++) {
            float xi = q[2 * i], yi = q[2 * i + 1], xj = q[2 * j], yj = q[2 * j + 1];
            d = MIN(d, seg_d(px, py, xi, yi, xj, yj));
            if ((yi > py) != (yj > py) && px < (xj - xi) * (py - yi) / (yj - yi) + xi) in = !in;
        }
        return in ? -d : d;
    }
    }
    return 1e9f;
}
static float prim_cov(const gpath_t *g, const gpath_prim_t *p, float px, float py) {
    float d = prim_d(g, p, px, py);
    float c = p->fill ? 0.5f - d : p->w / 2 - d + 0.5f;
    return CLAMP(c, 0.0f, 1.0f);
}
static void prim_box(const gpath_t *g, const gpath_prim_t *p, float *x0, float *y0, float *x1, float *y1) {
    float m = (p->fill ? 0 : p->w / 2) + 1;
    float a, b, c, d;
    switch (p->kind) {
    case GP_SEG: a = MIN(p->p[0], p->p[2]); b = MIN(p->p[1], p->p[3]); c = MAX(p->p[0], p->p[2]); d = MAX(p->p[1], p->p[3]); break;
    case GP_PATH: case GP_POLY: {
        const float *q = g->pts + p->at;
        a = c = q[0]; b = d = q[1];
        for (int i = 1; i < p->n; i++) { a = MIN(a, q[2 * i]); c = MAX(c, q[2 * i]); b = MIN(b, q[2 * i + 1]); d = MAX(d, q[2 * i + 1]); }
        break;
    }
    case GP_ARC: case GP_CIRCLE: a = p->p[0] - p->p[2]; c = p->p[0] + p->p[2]; b = p->p[1] - p->p[2]; d = p->p[1] + p->p[2]; break;
    default: a = p->p[0] - p->p[2]; c = p->p[0] + p->p[2]; b = p->p[1] - p->p[3]; d = p->p[1] + p->p[3]; break;
    }
    *x0 = MIN(*x0, a - m); *y0 = MIN(*y0, b - m); *x1 = MAX(*x1, c + m); *y1 = MAX(*y1, d + m);
}

void gp_end(gpath_t *g) {
    if (!g->n || !C_A(g->c)) { g->n = g->npts = 0; return; }
    float fx0 = 1e9f, fy0 = 1e9f, fx1 = -1e9f, fy1 = -1e9f;
    bool any_hole = false;
    for (int i = 0; i < g->n; i++) {
        if (g->pr[i].hole) { any_hole = true; continue; }
        prim_box(g, &g->pr[i], &fx0, &fy0, &fx1, &fy1);
    }
    surface_t *s = g->s;
    /* caixa em coordenadas locais, recortada pelo clip (que é absoluto) */
    int x0 = (int)ffloor(fx0), y0 = (int)ffloor(fy0), x1 = (int)fceil(fx1), y1 = (int)fceil(fy1);
    x0 = MAX(x0, s->clip.x - s->ox); y0 = MAX(y0, s->clip.y - s->oy);
    x1 = MIN(x1, s->clip.x + s->clip.w - s->ox); y1 = MIN(y1, s->clip.y + s->clip.h - s->oy);
    for (int j = y0; j < y1; j++)
        for (int i = x0; i < x1; i++) {
            float px = i + 0.5f, py = j + 0.5f, add = 0, sub = 0;
            for (int k = 0; k < g->n && add < 1.0f; k++) if (!g->pr[k].hole) add = MAX(add, prim_cov(g, &g->pr[k], px, py));
            if (add <= 0) continue;
            if (any_hole) for (int k = 0; k < g->n && sub < 1.0f; k++) if (g->pr[k].hole) sub = MAX(sub, prim_cov(g, &g->pr[k], px, py));
            int cv = (int)(add * (1 - sub) * 255 + 0.5f);
            if (cv > 0) gfx_pixel(s, i, j, g->c, cv);
        }
    g->n = g->npts = 0;
}

/* ============================================================ glifos
 * Convenção: grade de 16; o traço padrão é gp_stroke_px(sz); setas e chevrons usam traço 1,25x. */
#define GLYPH(name) void glyph_##name(surface_t *s, int x, int y, int sz, u32 c)
#define BEGIN gpath_t g; gp_begin(&g, s, x, y, sz, c)
#define END gp_end(&g)

GLYPH(search) {
    /* lupa como a da barra de menus do macOS: lente grande e cabo curto e mais grosso */
    BEGIN;
    gp_weight(&g, 1.2f);
    gp_circle(&g, 6.8f, 6.8f, 5.0f);
    gp_weight(&g, 1.45f);
    gp_line(&g, 10.6f, 10.6f, 14.2f, 14.2f);
    END;
}

GLYPH(list) {
    BEGIN;
    for (int i = 0; i < 3; i++) {
        float yy = 3.5f + i * 4.5f;
        gp_disc(&g, 2.4f, yy, 1.15f);
        gp_line(&g, 5.8f, yy, 14.2f, yy);
    }
    END;
}

void glyph_wifi(surface_t *s, int x, int y, int sz, u32 c, int bars) {
    /* três barras, como no macOS: uma bolinha embaixo e dois arcos de 90° em volta
     * dela, com a mesma espessura e o mesmo vão; as barras que faltam ficam apagadas */
    const float cx = 8, cy = 11.6f;                          /* desenho ocupa 2,5..13,5: centrado na grade */
    const float T = 1.9f, G = 1.7f, rd = 1.9f;                /* espessura, vão, raio da bolinha */
    for (int pass = 0; pass < 2; pass++) {
        gpath_t g;
        gp_begin(&g, s, x, y, sz, pass ? WITH_ALPHA(c, C_A(c) * 70 / 255) : c);
        gp_weight(&g, T / (16 * 0.09f));                       /* traço de T unidades de grade */
        bool drew = false;
        for (int i = 0; i < 3; i++) {
            bool lit = bars == 0 || i < bars;
            if (lit == (pass == 1)) continue;
            if (i == 0) gp_disc(&g, cx, cy, rd);
            else gp_arc(&g, cx, cy, rd + G + T / 2 + (i - 1) * (T + G), 225, 315);
            drew = true;
        }
        if (drew) gp_end(&g);
    }
}

GLYPH(phone) {
    /* fone de telefone cheio: dois apoios arredondados (ouvido em cima à esquerda, boca
     * embaixo à direita) ligados por um cabo em quarto de círculo */
    BEGIN;
    gp_rrect_fill(&g, 1.8f, 1.2f, 4.4f, 5.6f, 1.6f);      /* ouvido */
    gp_rrect_fill(&g, 9.2f, 10.0f, 5.6f, 4.4f, 1.6f);     /* boca */
    gp_weight(&g, 2.9f / (16 * 0.09f));
    gp_arc(&g, 14.2f, 1.8f, 10.95f, 100, 170);            /* cabo, rente à borda de fora dos apoios */
    END;
}

GLYPH(ethernet) {
    /* duas setas opostas (troca de dados) */
    BEGIN;
    gp_line(&g, 2, 5, 14, 5);
    float a[] = {10.8f, 1.8f, 14, 5, 10.8f, 8.2f};
    gp_path(&g, a, 3, false);
    gp_line(&g, 2, 11, 14, 11);
    float b[] = {5.2f, 7.8f, 2, 11, 5.2f, 14.2f};
    gp_path(&g, b, 3, false);
    END;
}

GLYPH(bluetooth) {
    BEGIN;
    float p[] = {4.2f, 4.8f, 11.6f, 11.2f, 8, 14.6f, 8, 1.4f, 11.6f, 4.8f, 4.2f, 11.2f};
    gp_weight(&g, 1.2f);
    gp_path(&g, p, 6, false);
    END;
}

void glyph_speaker(surface_t *s, int x, int y, int sz, u32 c, int level) {
    gpath_t g;
    gp_begin(&g, s, x, y, sz, c);
    float body[] = {1.2f, 5.8f, 4.4f, 5.8f, 8.2f, 2.4f, 8.2f, 13.6f, 4.4f, 10.2f, 1.2f, 10.2f};
    gp_poly(&g, body, 6);
    gp_path(&g, body, 6, true);   /* contorno do mesmo polígono: cantos arredondados pelo traço */
    if (level < 0) {
        gp_line(&g, 10.6f, 5.8f, 14.8f, 10.2f);
        gp_line(&g, 14.8f, 5.8f, 10.6f, 10.2f);
        gp_end(&g);
        return;
    }
    for (int i = 0; i < 3 && i < level; i++) gp_arc(&g, 8.2f, 8, 2.6f + i * 2.4f, -48, 48);
    gp_end(&g);
    if (level < 3) {
        gp_begin(&g, s, x, y, sz, WITH_ALPHA(c, C_A(c) * 70 / 255));
        for (int i = MAX(level, 0); i < 3; i++) gp_arc(&g, 8.2f, 8, 2.6f + i * 2.4f, -48, 48);
        gp_end(&g);
    }
}

void glyph_chevron(surface_t *s, int x, int y, int sz, u32 c, int dir) {
    gpath_t g;
    gp_begin(&g, s, x, y, sz, c);
    gp_weight(&g, 1.3f);
    float p[6];
    if (dir == 0)      { float q[] = {5.8f, 2.8f, 11, 8, 5.8f, 13.2f}; memcpy(p, q, sizeof p); }
    else if (dir == 1) { float q[] = {10.2f, 2.8f, 5, 8, 10.2f, 13.2f}; memcpy(p, q, sizeof p); }
    else if (dir == 2) { float q[] = {2.8f, 5.8f, 8, 11, 13.2f, 5.8f}; memcpy(p, q, sizeof p); }
    else               { float q[] = {2.8f, 10.2f, 8, 5, 13.2f, 10.2f}; memcpy(p, q, sizeof p); }
    gp_path(&g, p, 3, false);
    gp_end(&g);
}
GLYPH(chevron_right) { glyph_chevron(s, x, y, sz, c, 0); }
GLYPH(chevron_left) { glyph_chevron(s, x, y, sz, c, 1); }
GLYPH(chevron_down) { glyph_chevron(s, x, y, sz, c, 2); }
GLYPH(chevron_up) { glyph_chevron(s, x, y, sz, c, 3); }

void glyph_disclosure(surface_t *s, int x, int y, int sz, u32 c, float t) {
    /* › girando em volta do centro até ⌄ */
    float a = CLAMP(t, 0.0f, 1.0f) * PI_F / 2, ca = fcos(a), sa = fsin(a);
    float base[3][2] = {{-2.4f, -5.0f}, {2.6f, 0}, {-2.4f, 5.0f}};
    float p[6];
    for (int i = 0; i < 3; i++) {
        p[2 * i] = 8 + base[i][0] * ca - base[i][1] * sa;
        p[2 * i + 1] = 8 + base[i][0] * sa + base[i][1] * ca;
    }
    gpath_t g;
    gp_begin(&g, s, x, y, sz, c);
    gp_weight(&g, sz <= 12 ? 1.55f : 1.35f);
    gp_path(&g, p, 3, false);
    gp_end(&g);
}

GLYPH(updown) {
    BEGIN;
    gp_weight(&g, 1.3f);
    float a[] = {4.6f, 6.0f, 8, 2.6f, 11.4f, 6.0f};
    float b[] = {4.6f, 10.0f, 8, 13.4f, 11.4f, 10.0f};
    gp_path(&g, a, 3, false);
    gp_path(&g, b, 3, false);
    END;
}

GLYPH(plus) {
    BEGIN;
    gp_weight(&g, 1.2f);
    gp_line(&g, 8, 2.8f, 8, 13.2f);
    gp_line(&g, 2.8f, 8, 13.2f, 8);
    END;
}

GLYPH(minus) {
    BEGIN;
    gp_weight(&g, 1.2f);
    gp_line(&g, 2.8f, 8, 13.2f, 8);
    END;
}

GLYPH(cross) {
    BEGIN;
    gp_weight(&g, 1.2f);
    gp_line(&g, 3.6f, 3.6f, 12.4f, 12.4f);
    gp_line(&g, 12.4f, 3.6f, 3.6f, 12.4f);
    END;
}

GLYPH(cross_circle) {
    BEGIN;
    gp_disc(&g, 8, 8, 8);
    gp_hole(&g, true);
    gp_weight(&g, 1.15f);
    gp_line(&g, 5.3f, 5.3f, 10.7f, 10.7f);
    gp_line(&g, 10.7f, 5.3f, 5.3f, 10.7f);
    END;
}

GLYPH(reload) {
    /* seta circular no sentido horário, aberta no alto à direita */
    BEGIN;
    gp_arc(&g, 8, 8.6f, 5.4f, -40, 270);
    float head[] = {7.4f, 0.4f, 11.6f, 3.2f, 7.4f, 6.0f};
    gp_poly(&g, head, 3);
    gp_path(&g, head, 3, true);
    END;
}

GLYPH(check) {
    BEGIN;
    gp_weight(&g, 1.3f);
    float p[] = {2.6f, 8.6f, 6.2f, 12.2f, 13.6f, 3.6f};
    gp_path(&g, p, 3, false);
    END;
}

GLYPH(checkmark) {
    /* versão encorpada para caixas de seleção */
    gpath_t g;
    gp_begin(&g, s, x, y, sz, c);
    g.w = MAX(1.8f, sz * 0.14f);
    float p[] = {3.4f, 8.4f, 6.6f, 11.6f, 12.8f, 4.4f};
    gp_path(&g, p, 3, false);
    gp_end(&g);
}

void glyph_gear(surface_t *s, float cx, float cy, float r, u32 c, u32 hole) {
    /* engrenagem de 8 dentes trapezoidais com furo central de verdade; se `hole` for opaca,
     * o furo é preenchido com essa cor (ícone colorido com miolo) */
    gpath_t g;
    gp_begin(&g, s, cx - r, cy - r, 2 * r, c);
    float pts[8 * 4 * 2];
    int n = 0;
    const int teeth = 8;
    for (int i = 0; i < teeth; i++) {
        float a = i * 2 * PI_F / teeth;
        float d[4] = {a - 0.29f, a - 0.17f, a + 0.17f, a + 0.29f};
        float rr[4] = {6.0f, 7.9f, 7.9f, 6.0f};
        for (int k = 0; k < 4; k++) { pts[n++] = 8 + fcos(d[k]) * rr[k]; pts[n++] = 8 + fsin(d[k]) * rr[k]; }
    }
    gp_poly(&g, pts, n / 2);
    gp_disc(&g, 8, 8, 6.3f);
    gp_hole(&g, true);
    gp_disc(&g, 8, 8, 2.6f);
    gp_end(&g);
    if (C_A(hole)) gfx_circle(s, cx, cy, r * 2.6f / 8 - 0.3f, hole);
}

GLYPH(grid) {
    BEGIN;
    for (int i = 0; i < 4; i++) gp_rrect_fill(&g, 1.6f + (i % 2) * 7.2f, 1.6f + (i / 2) * 7.2f, 5.6f, 5.6f, 1.6f);
    END;
}

GLYPH(house) {
    BEGIN;
    float p[] = {8, 1.6f, 14.8f, 7.8f, 13.0f, 7.8f, 13.0f, 14.2f, 9.6f, 14.2f, 9.6f, 10.0f, 6.4f, 10.0f, 6.4f, 14.2f,
                 3.0f, 14.2f, 3.0f, 7.8f, 1.2f, 7.8f};
    gp_poly(&g, p, 11);
    gp_weight(&g, 0.6f);
    gp_path(&g, p, 11, true);   /* arredonda os cantos */
    END;
}

GLYPH(clock) {
    BEGIN;
    gp_circle(&g, 8, 8, 6.6f);
    float h[] = {8, 4.0f, 8, 8, 10.8f, 9.8f};
    gp_path(&g, h, 3, false);
    END;
}

GLYPH(copy) {
    /* duas folhas: a de trás é recortada onde a da frente passa (sem misturar contornos) */
    gpath_t g;
    gp_begin(&g, s, x, y, sz, c);
    gp_rrect(&g, 5.4f, 1.4f, 9.2f, 10.4f, 2.2f);
    gp_hole(&g, true);
    gp_rrect_fill(&g, 1.4f - 1.0f, 4.2f - 1.0f, 9.2f + 2.0f, 10.4f + 2.0f, 3.0f);
    gp_end(&g);
    gp_begin(&g, s, x, y, sz, c);
    gp_rrect(&g, 1.4f, 4.2f, 9.2f, 10.4f, 2.2f);
    gp_end(&g);
}

GLYPH(globe) {
    BEGIN;
    gp_weight(&g, 0.85f);
    gp_circle(&g, 8, 8, 6.7f);
    gp_line(&g, 1.3f, 8, 14.7f, 8);
    for (int k = -1; k <= 1; k += 2) {
        float yy = 8 + k * 3.6f, hw = fsqrt(6.7f * 6.7f - 3.6f * 3.6f);
        gp_line(&g, 8 - hw, yy, 8 + hw, yy);
    }
    float e[2 * 25];
    for (int i = 0; i <= 24; i++) { float a = i * 2 * PI_F / 24; e[2 * i] = 8 + fcos(a) * 3.0f; e[2 * i + 1] = 8 + fsin(a) * 6.7f; }
    gp_path(&g, e, 25, false);
    END;
}

/* ------------------------------------------------------------ barra lateral (traço, cor de destaque) */
GLYPH(sb_recents) { glyph_clock(s, x, y, sz, c); }

GLYPH(folder) {
    BEGIN;
    float p[] = {1.4f, 4.2f, 1.4f, 3.4f, 2.4f, 2.4f, 5.8f, 2.4f, 7.2f, 4.0f, 13.6f, 4.0f, 14.6f, 5.0f, 14.6f, 12.6f,
                 13.6f, 13.6f, 2.4f, 13.6f, 1.4f, 12.6f};
    gp_path(&g, p, 11, true);
    gp_line(&g, 1.4f, 6.4f, 14.6f, 6.4f);
    END;
}

GLYPH(sb_shared) {
    /* pasta com selo de pessoa no canto: a pasta é vazada em volta do selo */
    gpath_t g;
    gp_begin(&g, s, x, y, sz, c);
    float p[] = {1.0f, 4.4f, 2.0f, 3.4f, 4.8f, 3.4f, 6.2f, 5.0f, 13.6f, 5.0f, 14.6f, 6.0f, 14.6f, 12.8f,
                 13.6f, 13.8f, 2.0f, 13.8f, 1.0f, 12.8f};
    gp_path(&g, p, 10, true);
    gp_hole(&g, true);
    gp_disc(&g, 12.0f, 4.6f, 4.6f);
    gp_end(&g);
    gp_begin(&g, s, x, y, sz, c);
    gp_disc(&g, 12.0f, 3.0f, 1.55f);
    gp_rrect_fill(&g, 9.3f, 5.2f, 5.4f, 3.0f, 1.5f);
    gp_end(&g);
}

GLYPH(sb_desktop) {
    BEGIN;
    gp_rrect(&g, 1.2f, 2.4f, 13.6f, 11.2f, 2.4f);
    gp_rrect_fill(&g, 4.2f, 10.0f, 7.6f, 1.6f, 0.8f);
    END;
}

GLYPH(sb_document) {
    BEGIN;
    float p[] = {3.4f, 1.4f, 9.4f, 1.4f, 12.8f, 4.8f, 12.8f, 14.6f, 3.4f, 14.6f};
    gp_path(&g, p, 5, true);
    float f[] = {9.4f, 1.4f, 9.4f, 4.8f, 12.8f, 4.8f};
    gp_path(&g, f, 3, false);
    END;
}

GLYPH(sb_download) {
    BEGIN;
    gp_circle(&g, 8, 8, 6.6f);
    gp_line(&g, 8, 4.4f, 8, 11.2f);
    float h[] = {5.2f, 8.6f, 8, 11.4f, 10.8f, 8.6f};
    gp_path(&g, h, 3, false);
    END;
}

GLYPH(sb_cloud) {
    /* contorno da nuvem = nuvem cheia menos a mesma nuvem encolhida pelo traço */
    BEGIN;
    float t = g.w / g.k;
    for (int pass = 0; pass < 2; pass++) {
        float e = pass ? t : 0;
        gp_hole(&g, pass == 1);
        gp_disc(&g, 5.4f, 9.4f, 3.4f - e);
        gp_disc(&g, 9.2f, 7.2f, 4.4f - e);
        gp_disc(&g, 12.0f, 10.2f, 2.8f - e);
        gp_rrect_fill(&g, 2.2f + e, 8.0f + e, 12.6f - 2 * e, 5.0f - 2 * e, 2.5f - e);
    }
    END;
}

GLYPH(sb_home) {
    BEGIN;
    float roof[] = {1.4f, 8.0f, 8, 2.0f, 14.6f, 8.0f};
    gp_path(&g, roof, 3, false);
    float body[] = {3.6f, 6.6f, 3.6f, 14.2f, 12.4f, 14.2f, 12.4f, 6.6f};
    gp_path(&g, body, 4, false);
    float door[] = {6.6f, 14.2f, 6.6f, 10.2f, 9.4f, 10.2f, 9.4f, 14.2f};
    gp_path(&g, door, 4, false);
    END;
}

GLYPH(sb_trash) {
    BEGIN;
    gp_line(&g, 1.8f, 3.8f, 14.2f, 3.8f);
    float h[] = {5.8f, 3.8f, 5.8f, 1.6f, 10.2f, 1.6f, 10.2f, 3.8f};
    gp_path(&g, h, 4, false);
    float b[] = {3.4f, 3.8f, 4.4f, 14.4f, 11.6f, 14.4f, 12.6f, 3.8f};
    gp_path(&g, b, 4, false);
    gp_line(&g, 6.6f, 6.8f, 6.8f, 11.6f);
    gp_line(&g, 9.4f, 6.8f, 9.2f, 11.6f);
    END;
}
GLYPH(trash) { glyph_sb_trash(s, x, y, sz, c); }

GLYPH(sb_photo) {
    BEGIN;
    gp_rrect(&g, 1.2f, 2.4f, 13.6f, 11.2f, 2.4f);
    float m[] = {3.0f, 11.8f, 6.4f, 7.4f, 9.0f, 10.4f, 10.6f, 8.8f, 13.0f, 11.8f};
    gp_poly(&g, m, 5);
    gp_disc(&g, 10.6f, 5.6f, 1.3f);
    END;
}

GLYPH(sb_music) {
    BEGIN;
    gp_line(&g, 6.2f, 12.0f, 6.2f, 3.4f);
    gp_line(&g, 13.4f, 10.6f, 13.4f, 2.0f);
    gp_weight(&g, 1.7f);
    gp_line(&g, 6.2f, 3.6f, 13.4f, 2.2f);
    gp_disc(&g, 4.2f, 12.2f, 2.2f);
    gp_disc(&g, 11.4f, 10.8f, 2.2f);
    END;
}

GLYPH(sb_apps) {
    BEGIN;
    for (int i = 0; i < 4; i++) gp_rrect(&g, 1.6f + (i % 2) * 7.4f, 1.6f + (i / 2) * 7.4f, 5.4f, 5.4f, 1.6f);
    END;
}

GLYPH(sb_disk) {
    BEGIN;
    gp_rrect(&g, 1.2f, 4.4f, 13.6f, 7.2f, 2.2f);
    gp_line(&g, 3.8f, 8, 7.6f, 8);
    gp_disc(&g, 11.6f, 8, 1.0f);
    END;
}

GLYPH(sidebar_toggle) {
    /* janela com a barra lateral à esquerda */
    BEGIN;
    gp_rrect(&g, 1.2f, 2.4f, 13.6f, 11.2f, 2.6f);
    gp_line(&g, 5.8f, 2.4f, 5.8f, 13.6f);
    END;
}

/* coração em contorno (curva paramétrica clássica) */
static void heart_path(gpath_t *g, float k) {
    float p[2 * 40];
    for (int i = 0; i < 40; i++) {
        float a = i * 2 * PI_F / 40, sa = fsin(a);
        float hx = 16 * sa * sa * sa, hy = 13 * fcos(a) - 5 * fcos(2 * a) - 2 * fcos(3 * a) - fcos(4 * a);
        p[2 * i] = 8 + hx * k; p[2 * i + 1] = 7.6f - hy * k;
    }
    gp_path(g, p, 40, true);
}
GLYPH(heart) {
    BEGIN;
    heart_path(&g, 0.4f);
    END;
}
GLYPH(heart_slash) {
    BEGIN;
    heart_path(&g, 0.4f);
    gp_hole(&g, true);
    g.w *= 3.0f;
    gp_line(&g, 1.6f, 1.6f, 14.4f, 14.4f);
    gp_end(&g);
    gp_begin(&g, s, x, y, sz, c);
    gp_line(&g, 1.6f, 1.6f, 14.4f, 14.4f);
    END;
}

GLYPH(info) {
    BEGIN;
    gp_circle(&g, 8, 8, 6.8f);
    gp_disc(&g, 8, 4.9f, 1.05f);
    gp_weight(&g, 1.15f);
    gp_line(&g, 8, 7.4f, 8, 11.6f);
    END;
}

GLYPH(ellipsis_circle) {
    BEGIN;
    gp_circle(&g, 8, 8, 6.8f);
    for (int i = -1; i <= 1; i++) gp_disc(&g, 8 + i * 3.0f, 8, 1.05f);
    END;
}

GLYPH(calendar) {
    BEGIN;
    gp_rrect(&g, 1.4f, 2.6f, 13.2f, 12.0f, 2.4f);
    gp_line(&g, 1.4f, 6.2f, 14.6f, 6.2f);
    for (int j = 0; j < 2; j++) for (int i = 0; i < 3; i++) gp_disc(&g, 4.8f + i * 3.2f, 9.0f + j * 2.9f, 0.85f);
    gp_line(&g, 4.8f, 1.2f, 4.8f, 3.6f);
    gp_line(&g, 11.2f, 1.2f, 11.2f, 3.6f);
    END;
}

GLYPH(padlock) {
    BEGIN;
    gp_rrect_fill(&g, 2.8f, 7.0f, 10.4f, 8.0f, 1.8f);
    gp_weight(&g, 1.15f);
    gp_arc(&g, 8, 6.4f, 3.0f, 180, 360);
    gp_line(&g, 5.0f, 6.4f, 5.0f, 7.4f);
    gp_line(&g, 11.0f, 6.4f, 11.0f, 7.4f);
    END;
}

GLYPH(switches) {
    /* dois interruptores empilhados: botão à direita no de cima, à esquerda no de baixo */
    BEGIN;
    /* como o da barra do macOS: pílulas de traço firme e o botão cheio ocupando a altura */
    gp_weight(&g, 1.0f);
    gp_rrect(&g, 1.0f, 1.8f, 14.0f, 5.8f, 2.9f);
    gp_disc(&g, 12.1f, 4.7f, 1.9f);
    gp_rrect(&g, 1.0f, 8.4f, 14.0f, 5.8f, 2.9f);
    gp_disc(&g, 3.9f, 11.3f, 1.9f);
    END;
}

GLYPH(moon) {
    BEGIN;
    gp_disc(&g, 8, 8.2f, 6.4f);
    gp_hole(&g, true);
    gp_disc(&g, 11.4f, 5.0f, 5.2f);
    END;
}

GLYPH(share) {
    /* quadrado aberto em cima com seta para cima */
    BEGIN;
    float b[] = {5.4f, 6.0f, 3.2f, 6.0f, 3.2f, 14.6f, 12.8f, 14.6f, 12.8f, 6.0f, 10.6f, 6.0f};
    gp_path(&g, b, 6, false);
    gp_line(&g, 8, 1.4f, 8, 10.0f);
    float h[] = {5.4f, 4.0f, 8, 1.4f, 10.6f, 4.0f};
    gp_path(&g, h, 3, false);
    END;
}

GLYPH(person) {
    BEGIN;
    gp_circle(&g, 8, 4.8f, 3.0f);
    gp_arc(&g, 8, 15.0f, 6.0f, 180, 360);
    gp_line(&g, 2.0f, 15.0f, 14.0f, 15.0f);
    END;
}

GLYPH(star) {
    BEGIN;
    float p[20];
    for (int i = 0; i < 10; i++) {
        float a = -PI_F / 2 + i * PI_F / 5, r = i % 2 ? 3.1f : 7.0f;
        p[2 * i] = 8 + fcos(a) * r; p[2 * i + 1] = 8.6f + fsin(a) * r;
    }
    gp_path(&g, p, 10, true);
    END;
}

GLYPH(bell) {
    BEGIN;
    float p[] = {2.0f, 12.0f, 3.6f, 10.0f, 3.6f, 6.6f};
    gp_path(&g, p, 3, false);
    float q[] = {14.0f, 12.0f, 12.4f, 10.0f, 12.4f, 6.6f};
    gp_path(&g, q, 3, false);
    gp_arc(&g, 8, 6.6f, 4.4f, 180, 360);
    gp_line(&g, 2.0f, 12.0f, 14.0f, 12.0f);
    gp_arc(&g, 8, 13.0f, 2.0f, 0, 180);
    END;
}

GLYPH(pencil) {
    BEGIN;
    float p[] = {10.6f, 2.2f, 13.8f, 5.4f, 5.4f, 13.8f, 1.8f, 14.2f, 2.2f, 10.6f};
    gp_path(&g, p, 5, true);
    gp_line(&g, 9.0f, 3.8f, 12.2f, 7.0f);
    END;
}

GLYPH(play) {
    BEGIN;
    float p[] = {4.2f, 2.4f, 13.4f, 8, 4.2f, 13.6f};
    gp_poly(&g, p, 3);
    gp_weight(&g, 0.8f);
    gp_path(&g, p, 3, true);
    END;
}

GLYPH(pause) {
    BEGIN;
    gp_rrect_fill(&g, 3.6f, 2.4f, 3.0f, 11.2f, 1.0f);
    gp_rrect_fill(&g, 9.4f, 2.4f, 3.0f, 11.2f, 1.0f);
    END;
}

GLYPH(eye) {
    BEGIN;
    float p[2 * 24];
    for (int i = 0; i < 24; i++) {
        float a = i * 2 * PI_F / 24;
        p[2 * i] = 8 + fcos(a) * 7.0f;
        p[2 * i + 1] = 8 + fsin(a) * 4.4f * (fabsf_(fcos(a)) * -0.25f + 1.0f);
    }
    gp_path(&g, p, 24, true);
    gp_disc(&g, 8, 8, 2.4f);
    END;
}
