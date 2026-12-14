/* mOS — símbolos (brancos, sobre o quadrado colorido) dos painéis acrescentados aos Ajustes. Arte original,
 * só com primitivas do gfx. Incluído por prefs.c. */
extern void glyph_focus_moon(surface_t *s, int x, int y, int sz, u32 c);

#define LW(z) MAX(1.3f, (z) * 0.08f)

static void g_vpn(surface_t *s, int x, int y, int z, u32 c) {
    /* globo com o cadeado na frente; o cadeado é vazado no globo (gp_hole) para separar */
    gpath_t g;
    gp_begin(&g, s, x, y, z, c);
    gp_circle(&g, 7.0f, 7.0f, 5.6f);
    gp_line(&g, 1.6f, 7.0f, 12.4f, 7.0f);
    float m[] = {7.0f, 1.4f, 4.6f, 4.4f, 4.6f, 9.6f, 7.0f, 12.6f};
    gp_path(&g, m, 4, false);
    float n[] = {7.0f, 1.4f, 9.4f, 4.4f, 9.4f, 9.6f, 7.0f, 12.6f};
    gp_path(&g, n, 4, false);
    gp_hole(&g, true);
    gp_rrect_fill(&g, 7.6f, 7.4f, 8.0f, 8.2f, 1.6f);
    gp_end(&g);
    gp_begin(&g, s, x, y, z, c);            /* cadeado, num caminho à parte (o furo vale para o caminho todo) */
    gp_rrect_fill(&g, 8.8f, 10.4f, 5.8f, 4.4f, 1.0f);
    gp_weight(&g, 0.85f);
    gp_arc(&g, 11.7f, 10.0f, 1.8f, 180, 360);
    gp_line(&g, 9.9f, 10.0f, 9.9f, 10.6f);
    gp_line(&g, 13.5f, 10.0f, 13.5f, 10.6f);
    gp_end(&g);
}
static void g_moon(surface_t *s, int x, int y, int z, u32 c) { glyph_focus_moon(s, x + z / 10, y + z / 10, z - z / 5, c); }
static void g_ampulheta(surface_t *s, int x, int y, int z, u32 c) {
    gpath_t g;
    gp_begin(&g, s, x, y, z, c);
    /* ampulheta: tampas, vidro e a areia embaixo */
    gp_line(&g, 3.4f, 2.0f, 12.6f, 2.0f);
    gp_line(&g, 3.4f, 14.0f, 12.6f, 14.0f);
    float v[] = {4.6f, 2.0f, 4.6f, 4.4f, 7.2f, 8.0f, 4.6f, 11.6f, 4.6f, 14.0f, 11.4f, 14.0f, 11.4f, 11.6f, 8.8f, 8.0f, 11.4f, 4.4f, 11.4f, 2.0f};
    gp_path(&g, v, 10, true);
    float a[] = {5.6f, 13.2f, 8.0f, 10.6f, 10.4f, 13.2f};
    gp_poly(&g, a, 3);
    gp_end(&g);
}
static void g_acess(surface_t *s, int x, int y, int z, u32 c) {
    gpath_t g;
    gp_begin(&g, s, x, y, z, c);
    /* pessoa de braços abertos (acessibilidade) */
    gp_disc(&g, 8.0f, 2.8f, 1.6f);
    gp_weight(&g, 1.25f);
    gp_line(&g, 2.8f, 5.8f, 13.2f, 5.8f);
    gp_line(&g, 8.0f, 5.8f, 8.0f, 9.4f);
    float p[] = {5.2f, 14.2f, 8.0f, 9.2f, 10.8f, 14.2f};
    gp_path(&g, p, 3, false);
    gp_end(&g);
}
static void g_chaves(surface_t *s, int x, int y, int z, u32 c) {
    gpath_t g;
    gp_begin(&g, s, x, y, z, c);
    /* dois interruptores: o de cima vazado com o botão à direita, o de baixo cheio com o botão vazado à esquerda */
    gp_rrect(&g, 1.6f, 2.4f, 12.8f, 5.0f, 2.5f);
    gp_disc(&g, 11.9f, 4.9f, 1.4f);
    gp_rrect_fill(&g, 1.6f, 8.8f, 12.8f, 5.0f, 2.5f);
    gp_hole(&g, true);
    gp_disc(&g, 4.1f, 11.3f, 1.5f);
    gp_end(&g);
}
static void g_lupa(surface_t *s, int x, int y, int z, u32 c) { glyph_search(s, x + z / 8, y + z / 8, z - z / 4, c); }
static void g_bateria(surface_t *s, int x, int y, int z, u32 c) {
    gpath_t g;
    gp_begin(&g, s, x, y, z, c);
    /* bateria: corpo, polo e a carga */
    gp_rrect(&g, 1.2f, 5.0f, 12.0f, 6.0f, 1.6f);
    gp_rrect_fill(&g, 13.6f, 6.8f, 1.4f, 2.4f, 0.6f);
    gp_rrect_fill(&g, 2.8f, 6.6f, 6.4f, 2.8f, 0.8f);
    gp_end(&g);
}
static void g_chave(surface_t *s, int x, int y, int z, u32 c) {
    gpath_t g;
    gp_begin(&g, s, x, y, z, c);
    /* chave: argola e haste com dois dentes */
    gp_weight(&g, 1.2f);
    gp_circle(&g, 5.2f, 5.6f, 2.9f);
    gp_line(&g, 7.3f, 7.7f, 13.2f, 13.6f);
    gp_line(&g, 10.6f, 11.0f, 12.2f, 9.4f);
    gp_line(&g, 12.0f, 12.4f, 13.6f, 10.8f);
    gp_end(&g);
}
static void g_arroba(surface_t *s, int x, int y, int z, u32 c) {
    gpath_t g;
    gp_begin(&g, s, x, y, z, c);
    /* envelope com a aba */
    gp_rrect(&g, 1.8f, 3.6f, 12.4f, 8.8f, 1.4f);
    float v[] = {2.4f, 4.4f, 8.0f, 8.8f, 13.6f, 4.4f};
    gp_path(&g, v, 3, false);
    gp_end(&g);
}
static void g_mouse(surface_t *s, int x, int y, int z, u32 c) {
    gpath_t g;
    gp_begin(&g, s, x, y, z, c);
    gp_rrect(&g, 4.4f, 1.6f, 7.2f, 12.8f, 3.6f);
    gp_line(&g, 8.0f, 3.6f, 8.0f, 6.0f);
    gp_end(&g);
}
static void g_trackpad(surface_t *s, int x, int y, int z, u32 c) {
    gpath_t g;
    gp_begin(&g, s, x, y, z, c);
    gp_rrect(&g, 1.8f, 2.8f, 12.4f, 10.4f, 1.8f);
    gp_disc(&g, 6.6f, 7.8f, 1.0f);
    gp_disc(&g, 9.4f, 7.8f, 1.0f);
    gp_end(&g);
}
static void g_impressora(surface_t *s, int x, int y, int z, u32 c) {
    gpath_t g;
    gp_begin(&g, s, x, y, z, c);
    /* impressora: papel em cima, corpo e a folha saindo, com as linhas vazadas */
    gp_rrect_fill(&g, 4.4f, 1.8f, 7.2f, 3.6f, 0.6f);
    gp_rrect_fill(&g, 1.6f, 5.4f, 12.8f, 6.0f, 1.4f);
    gp_hole(&g, true);
    gp_rrect_fill(&g, 4.0f, 8.6f, 8.0f, 6.2f, 0.4f);
    gp_end(&g);
    gp_begin(&g, s, x, y, z, c);            /* folha saindo, num caminho à parte */
    gp_rrect_fill(&g, 4.8f, 9.4f, 6.4f, 4.8f, 0.6f);
    gp_hole(&g, true);
    gp_rrect_fill(&g, 5.8f, 10.8f, 4.4f, 0.9f, 0.4f);
    gp_rrect_fill(&g, 5.8f, 12.3f, 3.2f, 0.9f, 0.4f);
    gp_end(&g);
}
static void g_airdrop(surface_t *s, int x, int y, int z, u32 c) {
    /* AirDrop: ponto central e três ondas fechadas em volta (círculos concêntricos), as de fora mais leves */
    gpath_t g;
    for (int i = 1; i >= 0; i--) {
        gp_begin(&g, s, x, y, z, WITH_ALPHA(c, C_A(c) * (100 - i * 30) / 100));
        gp_weight(&g, 1.15f);
        gp_circle(&g, 8, 8, 3.6f + i * 3.0f);
        gp_end(&g);
    }
    gp_begin(&g, s, x, y, z, c);
    gp_disc(&g, 8, 8, 1.6f);
    gp_end(&g);
}
static void g_compart(surface_t *s, int x, int y, int z, u32 c) {
    gpath_t g;
    gp_begin(&g, s, x, y, z, c);
    /* pasta cheia com a seta para cima vazada */
    float f[] = {1.4f, 4.2f, 1.4f, 3.4f, 2.2f, 2.6f, 6.0f, 2.6f, 7.4f, 4.0f, 13.8f, 4.0f, 14.6f, 4.8f, 14.6f, 12.6f, 13.8f, 13.4f, 2.2f, 13.4f, 1.4f, 12.6f};
    gp_poly(&g, f, 11);
    gp_hole(&g, true);
    gp_weight(&g, 1.1f);
    gp_line(&g, 8.0f, 6.6f, 8.0f, 11.6f);
    float a[] = {5.8f, 8.6f, 8.0f, 6.4f, 10.2f, 8.6f};
    gp_path(&g, a, 3, false);
    gp_end(&g);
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
