/* mOS — símbolos (brancos, sobre o quadrado colorido) dos painéis acrescentados aos Ajustes. Arte original,
 * só com primitivas do gfx. Incluído por prefs.c. */
extern void glyph_focus_moon(surface_t *s, int x, int y, int sz, u32 c);

#define LW(z) MAX(1.3f, (z) * 0.08f)

static void g_vpn(surface_t *s, int x, int y, int z, u32 c) {
    glyph_globe(s, x + 1, y + 1, z - 2, c);
    gfx_round_rect(s, x + z * 0.52f, y + z * 0.58f, z * 0.4f, z * 0.32f, z * 0.06f, RGB(10, 132, 255));
    gfx_round_rect(s, x + z * 0.56f, y + z * 0.62f, z * 0.32f, z * 0.24f, z * 0.05f, c);
    /* gfx_ring_arc conta do topo, no sentido horário: a metade de cima é [1.5π, 2π] + [0, 0.5π] */
    gfx_ring_arc(s, x + z * 0.72f, y + z * 0.6f, z * 0.1f, LW(z) * 0.8f, PI_F * 1.5f, 2 * PI_F, c);
    gfx_ring_arc(s, x + z * 0.72f, y + z * 0.6f, z * 0.1f, LW(z) * 0.8f, 0, PI_F * 0.5f, c);
}
static void g_moon(surface_t *s, int x, int y, int z, u32 c) { glyph_focus_moon(s, x + z / 10, y + z / 10, z - z / 5, c); }
static void g_ampulheta(surface_t *s, int x, int y, int z, u32 c) {
    float cx = x + z / 2.0f;
    float top[] = {cx - z * 0.28f, y + z * 0.16f, cx + z * 0.28f, y + z * 0.16f, cx, y + z * 0.5f};
    float bot[] = {cx - z * 0.28f, y + z * 0.84f, cx + z * 0.28f, y + z * 0.84f, cx, y + z * 0.5f};
    gfx_polygon(s, top, 3, c);
    gfx_polygon(s, bot, 3, WITH_ALPHA(c, 170));
    gfx_round_rect(s, cx - z * 0.34f, y + z * 0.1f, z * 0.68f, z * 0.07f, z * 0.03f, c);
    gfx_round_rect(s, cx - z * 0.34f, y + z * 0.83f, z * 0.68f, z * 0.07f, z * 0.03f, c);
}
static void g_acess(surface_t *s, int x, int y, int z, u32 c) {
    float cx = x + z / 2.0f, t = MAX(1.6f, z * 0.1f);
    gfx_circle(s, cx, y + z * 0.18f, z * 0.1f, c);
    gfx_line(s, cx - z * 0.32f, y + z * 0.36f, cx + z * 0.32f, y + z * 0.36f, t, c);
    gfx_line(s, cx, y + z * 0.36f, cx, y + z * 0.58f, t, c);
    gfx_line(s, cx, y + z * 0.58f, cx - z * 0.18f, y + z * 0.88f, t, c);
    gfx_line(s, cx, y + z * 0.58f, cx + z * 0.18f, y + z * 0.88f, t, c);
}
static void g_chaves(surface_t *s, int x, int y, int z, u32 c) {
    /* duas chaves liga/desliga (Central de Controle) */
    gfx_round_rect_stroke(s, x + z * 0.12f, y + z * 0.18f, z * 0.76f, z * 0.26f, z * 0.13f, LW(z), c);
    gfx_circle(s, x + z * 0.74f, y + z * 0.31f, z * 0.08f, c);
    gfx_round_rect(s, x + z * 0.12f, y + z * 0.56f, z * 0.76f, z * 0.26f, z * 0.13f, c);
    gfx_circle(s, x + z * 0.26f, y + z * 0.69f, z * 0.08f, RGB(142, 142, 147));
}
static void g_lupa(surface_t *s, int x, int y, int z, u32 c) { glyph_search(s, x + z / 8, y + z / 8, z - z / 4, c); }
static void g_bateria(surface_t *s, int x, int y, int z, u32 c) {
    gfx_round_rect_stroke(s, x + z * 0.08f, y + z * 0.32f, z * 0.74f, z * 0.36f, z * 0.09f, LW(z), c);
    gfx_round_rect(s, x + z * 0.84f, y + z * 0.43f, z * 0.07f, z * 0.14f, z * 0.03f, c);
    gfx_round_rect(s, x + z * 0.15f, y + z * 0.39f, z * 0.44f, z * 0.22f, z * 0.05f, c);
}
static void g_chave(surface_t *s, int x, int y, int z, u32 c) {
    float t = MAX(1.6f, z * 0.1f);
    gfx_circle_stroke(s, x + z * 0.32f, y + z * 0.36f, z * 0.17f, t, c);
    gfx_line(s, x + z * 0.44f, y + z * 0.48f, x + z * 0.82f, y + z * 0.86f, t, c);
    gfx_line(s, x + z * 0.66f, y + z * 0.7f, x + z * 0.76f, y + z * 0.6f, t, c);
    gfx_line(s, x + z * 0.74f, y + z * 0.78f, x + z * 0.84f, y + z * 0.68f, t, c);
}
static void g_arroba(surface_t *s, int x, int y, int z, u32 c) {
    /* envelope */
    gfx_round_rect_stroke(s, x + z * 0.12f, y + z * 0.24f, z * 0.76f, z * 0.52f, z * 0.07f, LW(z), c);
    gfx_line(s, x + z * 0.16f, y + z * 0.3f, x + z * 0.5f, y + z * 0.54f, LW(z), c);
    gfx_line(s, x + z * 0.84f, y + z * 0.3f, x + z * 0.5f, y + z * 0.54f, LW(z), c);
}
static void g_mouse(surface_t *s, int x, int y, int z, u32 c) {
    gfx_round_rect_stroke(s, x + z * 0.28f, y + z * 0.1f, z * 0.44f, z * 0.8f, z * 0.22f, LW(z), c);
    gfx_line(s, x + z * 0.5f, y + z * 0.2f, x + z * 0.5f, y + z * 0.36f, LW(z), c);
}
static void g_trackpad(surface_t *s, int x, int y, int z, u32 c) {
    gfx_round_rect_stroke(s, x + z * 0.12f, y + z * 0.18f, z * 0.76f, z * 0.64f, z * 0.1f, LW(z), c);
    gfx_circle(s, x + z * 0.42f, y + z * 0.48f, z * 0.06f, c);
    gfx_circle(s, x + z * 0.58f, y + z * 0.48f, z * 0.06f, c);
}
static void g_impressora(surface_t *s, int x, int y, int z, u32 c) {
    gfx_round_rect(s, x + z * 0.28f, y + z * 0.12f, z * 0.44f, z * 0.24f, z * 0.03f, c);
    gfx_round_rect(s, x + z * 0.1f, y + z * 0.34f, z * 0.8f, z * 0.36f, z * 0.08f, c);
    gfx_round_rect(s, x + z * 0.28f, y + z * 0.58f, z * 0.44f, z * 0.3f, z * 0.03f, c);
    gfx_fill(s, x + (int)(z * 0.34f), y + (int)(z * 0.68f), (int)(z * 0.32f), MAX(1, z / 16), RGB(142, 142, 147));
    gfx_fill(s, x + (int)(z * 0.34f), y + (int)(z * 0.77f), (int)(z * 0.24f), MAX(1, z / 16), RGB(142, 142, 147));
}
static void g_airdrop(surface_t *s, int x, int y, int z, u32 c) {
    float cx = x + z / 2.0f, cy = y + z * 0.62f;
    for (int i = 0; i < 3; i++) {   /* ondas abertas para cima: ±0.35π em volta do topo */
        gfx_ring_arc(s, cx, cy, z * (0.14f + i * 0.13f), LW(z), PI_F * 1.65f, 2 * PI_F, WITH_ALPHA(c, 255 - i * 50));
        gfx_ring_arc(s, cx, cy, z * (0.14f + i * 0.13f), LW(z), 0, PI_F * 0.35f, WITH_ALPHA(c, 255 - i * 50));
    }
    gfx_circle(s, cx, cy, z * 0.07f, c);
}
static void g_compart(surface_t *s, int x, int y, int z, u32 c) {
    /* pasta com seta para cima */
    gfx_round_rect(s, x + z * 0.1f, y + z * 0.26f, z * 0.34f, z * 0.14f, z * 0.05f, c);
    gfx_round_rect(s, x + z * 0.1f, y + z * 0.32f, z * 0.8f, z * 0.52f, z * 0.08f, c);
    float cx = x + z / 2.0f;
    float ar[] = {cx, y + z * 0.4f, cx + z * 0.14f, y + z * 0.56f, cx - z * 0.14f, y + z * 0.56f};
    gfx_polygon(s, ar, 3, RGB(142, 142, 147));
    gfx_fill(s, (int)(cx - z * 0.04f), y + (int)(z * 0.55f), MAX(2, (int)(z * 0.08f)), (int)(z * 0.18f), RGB(142, 142, 147));
}
static void g_reset(surface_t *s, int x, int y, int z, u32 c) { glyph_reload(s, x + z / 10, y + z / 10, z - z / 5, c); }
/* orbe de cores sobrepostas (Siri) */
static void g_orbe(surface_t *s, int x, int y, int z, u32 c) {
    float cx = x + z / 2.0f, cy = y + z / 2.0f;
    gfx_circle(s, cx - z * 0.1f, cy - z * 0.06f, z * 0.26f, WITH_ALPHA(RGB(255, 55, 140), 200));
    gfx_circle(s, cx + z * 0.1f, cy - z * 0.04f, z * 0.24f, WITH_ALPHA(RGB(40, 150, 255), 200));
    gfx_circle(s, cx, cy + z * 0.1f, z * 0.22f, WITH_ALPHA(RGB(120, 230, 210), 190));
    gfx_circle(s, cx, cy, z * 0.1f, WITH_ALPHA(c, 220));
}
/* três cartões empilhados (Carteira) */
static void g_carteira(surface_t *s, int x, int y, int z, u32 c) {
    static const u32 cores[] = {RGB(255, 159, 10), RGB(52, 199, 89), RGB(10, 132, 255)};
    for (int i = 0; i < 3; i++)
        gfx_round_rect(s, x + z * 0.12f, y + z * (0.2f + i * 0.13f), z * 0.76f, z * 0.34f, z * 0.06f, cores[i]);
    gfx_round_rect(s, x + z * 0.12f, y + z * 0.6f, z * 0.76f, z * 0.22f, z * 0.06f, c);
}
/* bolhas coloridas (Game Center) */
static void g_bolhas(surface_t *s, int x, int y, int z, u32 c) {
    gfx_circle(s, x + z * 0.36f, y + z * 0.36f, z * 0.2f, WITH_ALPHA(RGB(255, 45, 85), 220));
    gfx_circle(s, x + z * 0.66f, y + z * 0.4f, z * 0.16f, WITH_ALPHA(RGB(255, 204, 0), 220));
    gfx_circle(s, x + z * 0.44f, y + z * 0.68f, z * 0.17f, WITH_ALPHA(RGB(52, 199, 89), 220));
    gfx_circle(s, x + z * 0.7f, y + z * 0.7f, z * 0.11f, WITH_ALPHA(RGB(10, 132, 255), 220));
}
static void g_nuvem(surface_t *s, int x, int y, int z, u32 c) { glyph_sb_cloud(s, x + z / 10, y + z / 10, z - z / 5, c); }
static void g_coracao(surface_t *s, int x, int y, int z, u32 c) { glyph_heart(s, x + z / 6, y + z / 6, z - z / 3, c); }
#undef LW
