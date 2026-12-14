/* mOS — teste de host do CSS do motor web: propriedades personalizadas (var()) e layout moderno */
#include "kernel.h"
#include "gfx.h"
#include "web.h"
#include "tools/web_host.h"

typedef struct { doc_t *d; surface_t *s; } pg_t;
int host_write_ppm(const char *path, const u32 *px, int w, int h, int stride);

static pg_t pg(const char *html, int w, int h) {
    pg_t p;
    p.d = doc_parse(html, strlen(html), "http://teste/c.html");
    doc_layout(p.d, w, h, 1.0f);
    p.s = surface_new(w, h);
    ui_t u;
    memset(&u, 0, sizeof u);
    u.s = p.s;
    u.cw = w; u.ch = h;
    gfx_fill(p.s, 0, 0, w, h, RGB(255, 255, 255));
    doc_paint(p.d, &u, rect_make(0, 0, w, h), 0, NULL);
    return p;
}
static void pg_free(pg_t *p) { doc_free(p->d); surface_free(p->s); }
static u32 px(pg_t *p, int x, int y) { return p->s->px[y * p->s->stride + x] & 0xFFFFFF; }

WEB_HOST_CASE(css_var) {
    pg_t p = pg("<html><head><style>"
                ":root { --vermelho: #ff0000; --azul: #0000ff; --via: var(--azul); --larg: 30px }"
                "div { height: 10px; margin: 0 }"
                "#a { background: var(--vermelho) }"
                "#b { background: var(--nada, #00ff00) }"
                "#c { background: var(--via) }"
                ".troca { --azul: #ff00ff }"
                "#d { background: var(--via) }"           /* --via foi resolvida no :root: continua azul */
                "#e { background: var(--azul) }"          /* herdada da .troca */
                "#f { background: #808080; background: var(--nada) }"   /* inválida: fica sem fundo */
                "#g { background: #000000; width: var(--larg) }"
                "#h { background: var(--nada, var(--vermelho)) }"
                "#i { --um: var(--dois); --dois: var(--um); background: var(--um, #00ffff) }"   /* ciclo: reserva */
                "</style></head><body style='margin:0'>"
                "<div id=a></div><div id=b></div><div id=c></div>"
                "<section class=troca><div id=d></div><div id=e></div></section>"
                "<div id=f></div><div id=g></div><div id=h></div><div id=i></div>"
                "<div style='--x: #123456; background: var(--x)'></div>"
                "</body></html>", 100, 120);
    CHECK(px(&p, 5, 5) == 0xFF0000, "var simples: %06x", px(&p, 5, 5));
    CHECK(px(&p, 5, 15) == 0x00FF00, "reserva: %06x", px(&p, 5, 15));
    CHECK(px(&p, 5, 25) == 0x0000FF, "var de var: %06x", px(&p, 5, 25));
    CHECK(px(&p, 5, 35) == 0x0000FF, "resolvida onde foi declarada: %06x", px(&p, 5, 35));
    CHECK(px(&p, 5, 45) == 0xFF00FF, "herança com troca: %06x", px(&p, 5, 45));
    CHECK(px(&p, 5, 55) == 0xFFFFFF, "inválida no cálculo: %06x", px(&p, 5, 55));
    CHECK(px(&p, 5, 65) == 0x000000 && px(&p, 40, 65) == 0xFFFFFF, "largura por var: %06x %06x", px(&p, 5, 65),
          px(&p, 40, 65));
    CHECK(px(&p, 5, 75) == 0xFF0000, "reserva com var: %06x", px(&p, 5, 75));
    CHECK(px(&p, 5, 85) == 0x00FFFF, "ciclo usa a reserva: %06x", px(&p, 5, 85));
    CHECK(px(&p, 5, 95) == 0x123456, "style= com variável: %06x", px(&p, 5, 95));
    pg_free(&p);
}

WEB_HOST_CASE(css_var_muitas) {
    /* :root com centenas de declarações (antes o limite era 96 por regra) */
    sbuf_t b = {0};
    sb_puts(&b, "<html><head><style>:root{");
    for (int i = 0; i < 400; i++) sb_printf(&b, "--v%d: #%06x;", i, i == 399 ? 0x00ff00 : 0x111111);
    sb_puts(&b, "} div{height:10px;background:var(--v399)}</style></head><body style='margin:0'><div></div></body></html>");
    pg_t p = pg(b.p, 50, 20);
    CHECK(px(&p, 5, 5) == 0x00FF00, "400ª variável: %06x", px(&p, 5, 5));
    pg_free(&p);
    sb_free(&b);
}

/* ------------------------------------------------------------ flexbox */
#define FLEXPG(body) pg("<html><head><style>body{margin:0} .r{background:#ff0000} .g{background:#00ff00} .b{background:#0000ff}" \
                        "</style></head><body>" body "</body></html>", 300, 200)

WEB_HOST_CASE(flex_linha) {
    pg_t p = FLEXPG("<div style='display:flex'><div class=r style='width:50px;height:10px'></div>"
                    "<div class=g style='width:50px;height:10px'></div><div class=b style='width:50px;height:10px'></div></div>");
    CHECK(px(&p, 25, 5) == 0xFF0000 && px(&p, 75, 5) == 0x00FF00 && px(&p, 125, 5) == 0x0000FF && px(&p, 175, 5) == 0xFFFFFF,
          "lado a lado: %06x %06x %06x %06x", px(&p, 25, 5), px(&p, 75, 5), px(&p, 125, 5), px(&p, 175, 5));
    CHECK(px(&p, 25, 15) == 0xFFFFFF, "container com a altura dos itens: %06x", px(&p, 25, 15));
    pg_free(&p);
}

WEB_HOST_CASE(flex_grow_shrink) {
    pg_t p = FLEXPG("<div style='display:flex;height:10px'><div class=r style='flex:1'></div><div class=g style='flex:2'></div></div>"
                    "<div style='display:flex;height:10px'><div class=r style='width:200px'></div><div class=b style='width:200px'></div></div>"
                    "<div style='display:flex;height:10px'><div class=g style='width:100px;flex-shrink:0'></div><div class=b style='flex:1'></div></div>");
    CHECK(px(&p, 95, 5) == 0xFF0000 && px(&p, 105, 5) == 0x00FF00 && px(&p, 295, 5) == 0x00FF00, "flex 1:2: %06x %06x %06x",
          px(&p, 95, 5), px(&p, 105, 5), px(&p, 295, 5));
    CHECK(px(&p, 145, 15) == 0xFF0000 && px(&p, 155, 15) == 0x0000FF && px(&p, 295, 15) == 0x0000FF, "encolhe por igual: %06x %06x",
          px(&p, 145, 15), px(&p, 155, 15));
    CHECK(px(&p, 95, 25) == 0x00FF00 && px(&p, 105, 25) == 0x0000FF && px(&p, 295, 25) == 0x0000FF, "resto para o flex:1: %06x %06x",
          px(&p, 95, 25), px(&p, 105, 25));
    pg_free(&p);
}

WEB_HOST_CASE(flex_justify_align) {
    pg_t p = FLEXPG("<div style='display:flex;justify-content:space-between;height:10px'><div class=r style='width:50px'></div>"
                    "<div class=g style='width:50px'></div><div class=b style='width:50px'></div></div>"
                    "<div style='display:flex;justify-content:center;align-items:center;height:60px'>"
                    "<div class=r style='width:20px;height:20px'></div></div>"
                    "<div style='display:flex;height:10px'><div class=r style='width:20px'></div>"
                    "<div class=b style='width:20px;margin-left:auto'></div></div>");
    CHECK(px(&p, 25, 5) == 0xFF0000 && px(&p, 150, 5) == 0x00FF00 && px(&p, 275, 5) == 0x0000FF && px(&p, 100, 5) == 0xFFFFFF,
          "space-between: %06x %06x %06x", px(&p, 25, 5), px(&p, 150, 5), px(&p, 275, 5));
    CHECK(px(&p, 150, 40) == 0xFF0000 && px(&p, 150, 22) == 0xFFFFFF && px(&p, 135, 40) == 0xFFFFFF,
          "centro nos dois eixos: %06x %06x %06x", px(&p, 150, 40), px(&p, 150, 22), px(&p, 135, 40));
    CHECK(px(&p, 10, 75) == 0xFF0000 && px(&p, 290, 75) == 0x0000FF && px(&p, 150, 75) == 0xFFFFFF,
          "margin-left auto: %06x %06x", px(&p, 10, 75), px(&p, 290, 75));
    pg_free(&p);
}

WEB_HOST_CASE(flex_stretch_coluna) {
    pg_t p = FLEXPG("<div style='display:flex;height:40px'><div class=r style='width:20px'></div>"
                    "<div class=g style='width:20px;height:10px'></div></div>"
                    "<div style='display:flex;flex-direction:column;gap:10px'><div class=r style='height:10px'></div>"
                    "<div class=b style='height:10px;width:30px'></div></div>");
    CHECK(px(&p, 10, 35) == 0xFF0000, "stretch na altura do container: %06x", px(&p, 10, 35));
    CHECK(px(&p, 30, 5) == 0x00FF00 && px(&p, 30, 15) == 0xFFFFFF, "altura própria não estica: %06x", px(&p, 30, 15));
    CHECK(px(&p, 250, 45) == 0xFF0000 && px(&p, 10, 55) == 0xFFFFFF && px(&p, 10, 65) == 0x0000FF && px(&p, 40, 65) == 0xFFFFFF,
          "coluna com gap: %06x %06x %06x %06x", px(&p, 250, 45), px(&p, 10, 55), px(&p, 10, 65), px(&p, 40, 65));
    pg_free(&p);
}

WEB_HOST_CASE(flex_wrap_ordem) {
    pg_t p = FLEXPG("<div style='display:flex;flex-wrap:wrap;column-gap:10px'>"
                    "<div class=r style='width:120px;height:10px'></div><div class=g style='width:120px;height:10px'></div>"
                    "<div class=b style='width:120px;height:10px'></div></div>"
                    "<div style='display:flex;height:10px'><div class=r style='width:30px;order:2'></div>"
                    "<div class=b style='width:30px;order:1'></div></div>"
                    "<div style='display:flex;flex-direction:row-reverse;height:10px'><div class=g style='width:30px'></div></div>");
    CHECK(px(&p, 60, 5) == 0xFF0000 && px(&p, 125, 5) == 0xFFFFFF && px(&p, 190, 5) == 0x00FF00 && px(&p, 60, 15) == 0x0000FF,
          "quebra de linha: %06x %06x %06x %06x", px(&p, 60, 5), px(&p, 125, 5), px(&p, 190, 5), px(&p, 60, 15));
    CHECK(px(&p, 15, 25) == 0x0000FF && px(&p, 45, 25) == 0xFF0000, "order: %06x %06x", px(&p, 15, 25), px(&p, 45, 25));
    CHECK(px(&p, 285, 35) == 0x00FF00 && px(&p, 15, 35) == 0xFFFFFF, "row-reverse: %06x %06x", px(&p, 285, 35), px(&p, 15, 35));
    pg_free(&p);
}

WEB_HOST_CASE(flex_texto_e_inline) {
    /* links e texto solto viram itens; inline-flex encolhe no conteúdo */
    pg_t p = FLEXPG("<nav style='display:flex;gap:20px;height:20px'><a class=r style='width:40px'>a</a><span class=g style='width:40px'>b</span></nav>"
                    "<div><span style='display:inline-flex;background:#0000ff;height:10px'><span style='width:30px'></span></span>"
                    "<span style='display:inline-block;width:10px;height:10px;background:#ff0000'></span></div>");
    CHECK(px(&p, 20, 15) == 0xFF0000 && px(&p, 50, 15) == 0xFFFFFF && px(&p, 80, 15) == 0x00FF00,
          "inline vira item com largura: %06x %06x %06x", px(&p, 20, 15), px(&p, 50, 15), px(&p, 80, 15));
    bool azul15 = false, azul50 = false;
    for (int y = 20; y < 50; y++) { azul15 |= px(&p, 15, y) == 0x0000FF; azul50 |= px(&p, 50, y) == 0x0000FF; }
    CHECK(azul15 && !azul50, "inline-flex encolhe: %d %d", azul15, azul50);
    pg_free(&p);
}

/* ------------------------------------------------------------ position */
WEB_HOST_CASE(position_absolute) {
    pg_t p = FLEXPG("<div style='position:relative;height:50px;background:#00ff00'>"
                    "<div class=r style='position:absolute;right:10px;top:10px;width:20px;height:20px'></div>"
                    "<span class=b style='position:absolute;left:0;bottom:0;width:30px;height:10px'></span>texto</div>"
                    "<div class=b style='height:10px'></div>"
                    "<div style='position:absolute;top:150px;left:100px;width:10px;height:10px;background:#ff0000'></div>");
    CHECK(px(&p, 280, 20) == 0xFF0000 && px(&p, 265, 20) == 0x00FF00, "top/right: %06x %06x", px(&p, 280, 20), px(&p, 265, 20));
    CHECK(px(&p, 15, 45) == 0x0000FF && px(&p, 35, 45) != 0x0000FF, "left/bottom do span: %06x %06x", px(&p, 15, 45), px(&p, 35, 45));
    CHECK(px(&p, 150, 55) == 0x0000FF, "fora do fluxo, o irmão sobe: %06x", px(&p, 150, 55));
    CHECK(px(&p, 105, 155) == 0xFF0000, "contido pela janela: %06x", px(&p, 105, 155));
    pg_free(&p);
}

WEB_HOST_CASE(position_relativa_e_oculta) {
    pg_t p = FLEXPG("<div class=r style='position:relative;left:20px;top:5px;width:20px;height:10px'></div>"
                    "<div class=g style='height:10px'></div>"
                    "<button style='height:20px'><span>ícone</span><span style='position:absolute;width:1px;height:1px;overflow:hidden'>"
                    "Rótulo escondido</span></button>");
    CHECK(px(&p, 30, 8) == 0xFF0000 && px(&p, 10, 8) == 0xFFFFFF, "relative desloca: %06x %06x", px(&p, 30, 8), px(&p, 10, 8));
    CHECK(px(&p, 10, 13) == 0x00FF00, "irmão não se move: %06x", px(&p, 10, 13));
    int larg = 0;
    for (int x = 0; x < 300; x++) if (px(&p, x, 30) != 0xFFFFFF) larg = x;
    CHECK(larg < 120, "botão sem o rótulo escondido: até x=%d", larg);
    pg_free(&p);
}

WEB_HOST_CASE(media_calc_e_intervalo) {
    /* a página do host tem 300px de largura */
    pg_t p = FLEXPG("<style>.a,.b,.c,.d{height:10px;background:#ff0000}"
                    "@media screen and (max-width:calc(320px - 1px)){.a{background:#00ff00}}"
                    "@media screen and (min-width:calc(20rem)){.b{background:#00ff00}}"
                    "@media (width < 301px){.c{background:#00ff00}}"
                    "@media (200px <= width <= 250px){.d{background:#00ff00}}</style>"
                    "<div class=a></div><div class=b></div><div class=c></div><div class=d></div>");
    CHECK(px(&p, 5, 5) == 0x00FF00, "max-width:calc(): %06x", px(&p, 5, 5));
    CHECK(px(&p, 5, 15) == 0xFF0000, "min-width:calc(20rem) não vale em 300px: %06x", px(&p, 5, 15));
    CHECK(px(&p, 5, 25) == 0x00FF00, "width < 301px: %06x", px(&p, 5, 25));
    CHECK(px(&p, 5, 35) == 0xFF0000, "200px <= width <= 250px não vale: %06x", px(&p, 5, 35));
    pg_free(&p);
}

/* ------------------------------------------------------------ float */
WEB_HOST_CASE(float_direita_e_texto) {
    pg_t p = FLEXPG("<div class=r style='float:right;width:100px;height:60px'></div>"
                    "<p style='margin:0;color:#0000ff'>palavra palavra palavra palavra palavra palavra palavra palavra palavra "
                    "palavra palavra palavra palavra palavra palavra palavra</p>"
                    "<div class=g style='clear:both;height:10px'></div>");
    CHECK(px(&p, 250, 10) == 0xFF0000, "float à direita: %06x", px(&p, 250, 10));
    /* nenhum texto azul dentro do float */
    int azul_no_float = 0, azul_embaixo = 0;
    for (int y = 0; y < 60; y++) for (int x = 200; x < 300; x++) azul_no_float += (px(&p, x, y) & 0xFFFF00) == 0 && px(&p, x, y) != 0;
    for (int y = 60; y < 120; y++) for (int x = 200; x < 300; x++) azul_embaixo += px(&p, x, y) != 0xFFFFFF && px(&p, x, y) != 0x00FF00;
    CHECK(azul_no_float == 0, "texto passa por cima do float: %d px", azul_no_float);
    CHECK(azul_embaixo > 0, "texto volta à largura toda abaixo do float");
    /* clear:both desce abaixo do float */
    int gy = -1;
    for (int y = 0; y < 200 && gy < 0; y++) if (px(&p, 5, y) == 0x00FF00) gy = y;
    CHECK(gy >= 60, "clear abaixo do float: y=%d", gy);
    pg_free(&p);
}

WEB_HOST_CASE(float_esquerda_lado_a_lado_e_contem) {
    pg_t p = FLEXPG("<div style='overflow:hidden;background:#00ff00'>"
                    "<div class=r style='float:left;width:50px;height:40px'></div>"
                    "<div class=b style='float:left;width:50px;height:20px'></div></div>"
                    "<div class=r style='height:5px'></div>");
    CHECK(px(&p, 25, 10) == 0xFF0000 && px(&p, 75, 10) == 0x0000FF, "lado a lado: %06x %06x", px(&p, 25, 10), px(&p, 75, 10));
    CHECK(px(&p, 150, 30) == 0x00FF00, "overflow:hidden contém os floats: %06x", px(&p, 150, 30));
    CHECK(px(&p, 150, 42) == 0xFF0000, "irmão depois do contêiner: %06x", px(&p, 150, 42));
    pg_free(&p);
}

/* ------------------------------------------------------------ background-image e mask-image */
WEB_HOST_CASE(mask_image_icone_svg) {
    /* o padrão dos ícones do Vector/Codex: cor de fundo + SVG em data URL como máscara */
    pg_t p = FLEXPG("<style>.i{width:20px;height:20px;background-color:#0000ff;"
                    "-webkit-mask-image:url(\"data:image/svg+xml;utf8,<svg xmlns=\\\"http://www.w3.org/2000/svg\\\" width=\\\"20\\\" height=\\\"20\\\">"
                    "<rect x=\\\"0\\\" y=\\\"0\\\" width=\\\"10\\\" height=\\\"20\\\" fill=\\\"%23000\\\"/></svg>\");"
                    "mask-image:url(\"data:image/svg+xml;utf8,<svg xmlns=\\\"http://www.w3.org/2000/svg\\\" width=\\\"20\\\" height=\\\"20\\\">"
                    "<rect x=\\\"0\\\" y=\\\"0\\\" width=\\\"10\\\" height=\\\"20\\\" fill=\\\"%23000\\\"/></svg>\");"
                    "mask-repeat:no-repeat;mask-size:20px}</style><div class=i></div>");
    CHECK(px(&p, 4, 10) == 0x0000FF, "metade com máscara pinta: %06x", px(&p, 4, 10));
    CHECK(px(&p, 15, 10) == 0xFFFFFF, "metade sem máscara fica vazia: %06x", px(&p, 15, 10));
    pg_free(&p);
}

WEB_HOST_CASE(background_image_svg_repetido) {
    pg_t p = FLEXPG("<div style=\"width:40px;height:10px;background:url('data:image/svg+xml,%3Csvg xmlns=%22http://www.w3.org/2000/svg%22 "
                    "width=%2210%22 height=%2210%22%3E%3Crect width=%225%22 height=%2210%22 fill=%22red%22/%3E%3C/svg%3E') repeat-x left top\"></div>");
    CHECK(px(&p, 2, 5) == 0xFF0000 && px(&p, 7, 5) == 0xFFFFFF && px(&p, 12, 5) == 0xFF0000,
          "ladrilhos em x: %06x %06x %06x", px(&p, 2, 5), px(&p, 7, 5), px(&p, 12, 5));
    CHECK(px(&p, 45, 5) == 0xFFFFFF, "fora da caixa: %06x", px(&p, 45, 5));
    pg_free(&p);
}

/* ------------------------------------------------------------ grid */
WEB_HOST_CASE(grid_colunas_fr_e_gap) {
    pg_t p = FLEXPG("<div style='display:grid;grid-template-columns:100px 1fr 2fr;gap:10px'>"
                    "<div class=r style='height:10px'></div><div class=g style='height:10px'></div><div class=b style='height:10px'></div>"
                    "<div class=b style='height:20px'></div></div><div class=r style='height:5px'></div>");
    /* 300 - 100 - 20 = 180: 60 e 120 */
    CHECK(px(&p, 50, 5) == 0xFF0000 && px(&p, 105, 5) == 0xFFFFFF, "coluna fixa e gap: %06x %06x", px(&p, 50, 5), px(&p, 105, 5));
    CHECK(px(&p, 140, 5) == 0x00FF00 && px(&p, 175, 5) == 0xFFFFFF, "1fr = 60px: %06x %06x", px(&p, 140, 5), px(&p, 175, 5));
    CHECK(px(&p, 290, 5) == 0x0000FF, "2fr = 120px: %06x", px(&p, 290, 5));
    CHECK(px(&p, 50, 25) == 0x0000FF, "segunda linha automática: %06x", px(&p, 50, 25));
    CHECK(px(&p, 150, 22) == 0xFFFFFF, "linha da altura do maior item, item estica: %06x", px(&p, 150, 22));
    CHECK(px(&p, 50, 42) == 0xFF0000, "depois do grid (10 + 10 + 20): %06x", px(&p, 50, 42));
    pg_free(&p);
}

WEB_HOST_CASE(grid_areas_e_linhas) {
    pg_t p = FLEXPG("<style>.gr{display:grid;grid-template:'top top' 20px 'side main' 30px / 50px minmax(0,1fr);"
                    "grid-template-areas:'top top' 'side main'}</style>"
                    "<div class=gr><div class=b style='grid-area:main'></div><div class=r style='grid-area:top'></div>"
                    "<div class=g style='grid-area:side'></div></div>"
                    "<div style='display:grid;grid-template-columns:repeat(3,1fr)'><div class=r style='grid-column:2 / -1;height:10px'></div></div>"
                    "<div style='display:grid;grid-template-columns:repeat(auto-fill,minmax(100px,1fr))'>"
                    "<div class=r style='height:10px'></div><div class=g style='height:10px'></div><div class=b style='height:10px'></div>"
                    "<div class=r style='height:10px'></div></div>");
    CHECK(px(&p, 200, 10) == 0xFF0000, "top cruza as duas colunas: %06x", px(&p, 200, 10));
    CHECK(px(&p, 20, 35) == 0x00FF00 && px(&p, 200, 35) == 0x0000FF, "side e main: %06x %06x", px(&p, 20, 35), px(&p, 200, 35));
    CHECK(px(&p, 50, 55) == 0xFFFFFF && px(&p, 150, 55) == 0xFF0000 && px(&p, 290, 55) == 0xFF0000, "grid-column 2 / -1: %06x %06x %06x",
          px(&p, 50, 55), px(&p, 150, 55), px(&p, 290, 55));
    /* 300px cabe 3 colunas de 100: o quarto item desce */
    CHECK(px(&p, 50, 65) == 0xFF0000 && px(&p, 150, 65) == 0x00FF00 && px(&p, 250, 65) == 0x0000FF, "auto-fill 3 colunas: %06x %06x %06x",
          px(&p, 50, 65), px(&p, 150, 65), px(&p, 250, 65));
    CHECK(px(&p, 50, 75) == 0xFF0000, "quarto item na linha seguinte: %06x", px(&p, 50, 75));
    pg_free(&p);
}

/* ------------------------------------------------------------ página real (manual)
 * WEB_HOST_PAGE=<arquivo.html> [WEB_HOST_W=1280] [WEB_HOST_H=900] [WEB_HOST_PPM=<saída.ppm>]: faz o layout e grava o quadro.
 * Sem WEB_HOST_PAGE o caso não faz nada. Serve para olhar sites salvos (com o CSS em <style>) em várias larguras. */
WEB_HOST_CASE(pagina_salva) {
    const char *f = getenv("WEB_HOST_PAGE");
    if (!f) return;
    usize n = 0;
    char *buf = (char *)host_read_file(f, &n);
    CHECK(buf != NULL, "abrir %s", f);
    if (!buf) return;
    int w = getenv("WEB_HOST_W") ? atoi(getenv("WEB_HOST_W")) : 1280, h = getenv("WEB_HOST_H") ? atoi(getenv("WEB_HOST_H")) : 900;
    const char *base = getenv("WEB_HOST_BASE") ? getenv("WEB_HOST_BASE") : "https://pt.wikipedia.org/wiki/Brasil";
    pg_t p;
    p.d = doc_parse(buf, n, base);
    extern int web_host_verbose;
    web_host_verbose = getenv("WEB_HOST_VERBOSE") != NULL;
    doc_layout(p.d, w, h, 1.0f);
    web_host_verbose = 0;
    host_printf("  pagina_salva: layout %d x %d, altura %d, %u ms\n", w, h, p.d->height, p.d->layout_ms);
    p.s = surface_new(w, h);
    ui_t u;
    memset(&u, 0, sizeof u);
    u.s = p.s;
    u.cw = w; u.ch = h;
    int scroll = getenv("WEB_HOST_SCROLL") ? atoi(getenv("WEB_HOST_SCROLL")) : 0;
    doc_paint(p.d, &u, rect_make(0, 0, w, h), scroll, NULL);
    const char *o = getenv("WEB_HOST_PPM");
    if (o) host_write_ppm(o, p.s->px, p.s->w, p.s->h, p.s->stride);
    pg_free(&p);
}

/* ------------------------------------------------------------ box-shadow */
WEB_HOST_CASE(box_shadow_linha_e_deslocada) {
    pg_t p = FLEXPG("<div style='height:20px;box-shadow:0 1px #ff0000'></div><div style='height:20px'></div>"
                    "<div style='width:50px;height:20px;margin-left:20px;box-shadow:10px 5px 0 2px rgba(0,0,255,1),0 0 9px red'></div>"
                    "<div style='height:20px;margin-top:10px;box-shadow:inset 0 0 0 5px red'></div>");
    CHECK(px(&p, 100, 10) == 0xFFFFFF, "o miolo não leva a sombra: %06x", px(&p, 100, 10));
    CHECK(px(&p, 100, 20) == 0xFF0000 && px(&p, 100, 21) == 0xFFFFFF, "linha de 1px embaixo: %06x %06x", px(&p, 100, 20), px(&p, 100, 21));
    /* caixa em x 20..70, y 40..60; sombra em x 28..82, y 43..67 */
    CHECK(px(&p, 75, 50) == 0x0000FF && px(&p, 50, 64) == 0x0000FF, "deslocada com spread: %06x %06x", px(&p, 75, 50), px(&p, 50, 64));
    CHECK(px(&p, 84, 50) == 0xFFFFFF && px(&p, 25, 41) == 0xFFFFFF, "fora dela: %06x %06x", px(&p, 84, 50), px(&p, 25, 41));
    CHECK(px(&p, 100, 80) == 0xFFFFFF, "inset ainda não desenha: %06x", px(&p, 100, 80));
    pg_free(&p);
}

/* ------------------------------------------------------------ pseudo-classes */
WEB_HOST_CASE(pseudo_is_where_not_enabled) {
    pg_t p = FLEXPG("<style>div{height:10px} :is(.x,.y) {background:#ff0000} :where(#w) {background:#00ff00} .q:not(.x,.y){background:#0000ff}"
                    "button{display:block;width:100px;height:10px;border:0;padding:0;background:#000000}"
                    "button:enabled{background:#ff0000} button:disabled{background:#00ff00}"
                    "span{display:block;height:10px} span:nth-last-child(1){background:#0000ff} p{margin:0;height:10px}"
                    "p:nth-of-type(2){background:#ff0000} :lang(pt) > i{display:block;height:10px;background:#00ff00}</style>"
                    "<div class=y></div><div id=w></div><div class=q></div><div style='overflow:hidden'><button></button></div>"
                    "<div style='overflow:hidden'><button disabled></button></div>"
                    "<section><span></span><span></span></section><section><p></p><span></span><p></p></section><section lang=pt-BR><i></i></section>");
    CHECK(px(&p, 5, 5) == 0xFF0000, ":is(.x,.y): %06x", px(&p, 5, 5));
    CHECK(px(&p, 5, 15) == 0x00FF00, ":where(#w): %06x", px(&p, 5, 15));
    CHECK(px(&p, 5, 25) == 0x0000FF, ":not(.x,.y): %06x", px(&p, 5, 25));
    CHECK(px(&p, 5, 35) == 0xFF0000 && px(&p, 5, 45) == 0x00FF00, ":enabled e :disabled: %06x %06x", px(&p, 5, 35), px(&p, 5, 45));
    CHECK(px(&p, 5, 55) == 0xFFFFFF && px(&p, 5, 65) == 0x0000FF, ":nth-last-child(1): %06x %06x", px(&p, 5, 55), px(&p, 5, 65));
    CHECK(px(&p, 5, 75) == 0xFFFFFF && px(&p, 5, 95) == 0xFF0000, ":nth-of-type(2): %06x %06x", px(&p, 5, 75), px(&p, 5, 95));
    CHECK(px(&p, 5, 105) == 0x00FF00, ":lang(pt): %06x", px(&p, 5, 105));
    pg_free(&p);
}

/* ------------------------------------------------------------ ::before e ::after */
/* texto do ::before/::after (o filho de texto do nó sintético) */
static const char *pse_txt(pg_t *p, const char *id, int k) {
    node_t *n = node_by_id(p->d->root, id);
    if (!n || !n->pse[k] || !n->pse[k]->first || !n->pse[k]->first->text) return "";
    return n->pse[k]->first->text;
}

WEB_HOST_CASE(calc_com_porcentagem_e_funcoes) {
    pg_t p = FLEXPG("<div style='width:200px'>"
                    "<div class=g style='height:10px;width:calc(100% - 50px)'></div>"
                    "<div class=b style='height:10px;width:calc((100% - 20px) / 2 + 10px)'></div>"
                    "<div class=r style='height:10px;width:min(30px, 50px)'></div>"
                    "<div class=g style='height:10px;width:clamp(10px, 500px, 40px);margin-left:calc(40px / 4)'></div>"
                    "<div class=b style='height:10px;width:max(2 * 15px, 1em)'></div></div>");
    CHECK(px(&p, 149, 5) == 0x00FF00 && px(&p, 150, 5) == 0xFFFFFF, "100%% - 50px: %06x %06x", px(&p, 149, 5), px(&p, 150, 5));
    CHECK(px(&p, 99, 15) == 0x0000FF && px(&p, 100, 15) == 0xFFFFFF, "(100%% - 20px) / 2 + 10px: %06x %06x", px(&p, 99, 15), px(&p, 100, 15));
    CHECK(px(&p, 29, 25) == 0xFF0000 && px(&p, 30, 25) == 0xFFFFFF, "min(): %06x %06x", px(&p, 29, 25), px(&p, 30, 25));
    CHECK(px(&p, 9, 35) == 0xFFFFFF && px(&p, 10, 35) == 0x00FF00 && px(&p, 49, 35) == 0x00FF00 && px(&p, 50, 35) == 0xFFFFFF,
          "clamp() e margem calc(): %06x %06x %06x", px(&p, 9, 35), px(&p, 10, 35), px(&p, 50, 35));
    CHECK(px(&p, 29, 45) == 0x0000FF && px(&p, 30, 45) == 0xFFFFFF, "max(2 * 15px, 1em): %06x %06x", px(&p, 29, 45), px(&p, 30, 45));
    pg_free(&p);
}

WEB_HOST_CASE(fonte_ahem_de_teste) {
    /* 20px: ascendente 16, descendente 4; X cheio, p só embaixo da linha de base, espaço vazio */
    pg_t p = FLEXPG("<div style=\"font:20px/1 Ahem;color:#0000ff\">X p</div>");
    CHECK(px(&p, 10, 2) == 0x0000FF && px(&p, 10, 18) == 0x0000FF, "X cheio: %06x %06x", px(&p, 10, 2), px(&p, 10, 18));
    CHECK(px(&p, 30, 10) == 0xFFFFFF, "espaço vazio: %06x", px(&p, 30, 10));
    CHECK(px(&p, 50, 10) == 0xFFFFFF && px(&p, 50, 18) == 0x0000FF, "p só embaixo: %06x %06x", px(&p, 50, 10), px(&p, 50, 18));
    CHECK(px(&p, 61, 10) == 0xFFFFFF && px(&p, 10, 21) == 0xFFFFFF, "largura 3em e altura 1em: %06x %06x", px(&p, 61, 10), px(&p, 10, 21));
    pg_free(&p);
}

WEB_HOST_CASE(contadores_css) {
    pg_t p = FLEXPG("<style>body{counter-reset:sec} h2{counter-increment:sec;counter-reset:sub} h2::before{content:counter(sec) '. '}"
                    "h3{counter-increment:sub} h3::before{content:counter(sec) '.' counter(sub, lower-alpha) ' '}"
                    "ol.x{counter-reset:it} ol.x li{counter-increment:it} ol.x li::before{content:counters(it, '.') ':'}"
                    "#z::before{content:counter(nada)} #r::after{content:counter(sec, upper-roman)}"
                    "#v::before{counter-increment:sec 5;content:counter(sec)}</style>"
                    "<h2 id=a>A</h2><h3 id=b>x</h3><h3 id=c>y</h3><h2 id=d>B</h2><h3 id=e>z</h3>"
                    "<ol class=x><li id=f>1<ol class=x><li id=g>a</li><li id=h>b</li></ol></li><li id=i>2</li></ol>"
                    "<p id=z></p><p id=r></p><p id=v></p>");
    const char *exp[][3] = { {"a", "0", "1. "}, {"b", "0", "1.a "}, {"c", "0", "1.b "}, {"d", "0", "2. "}, {"e", "0", "2.a "},
                             {"f", "0", "1:"}, {"g", "0", "1.1:"}, {"h", "0", "1.2:"}, {"i", "0", "2:"},
                             {"z", "0", "0"}, {"r", "1", "II"}, {"v", "0", "7"} };
    for (usize i = 0; i < sizeof exp / sizeof exp[0]; i++) {
        const char *t = pse_txt(&p, exp[i][0], exp[i][1][0] - '0');
        CHECK(!strcmp(t, exp[i][2]), "contador em #%s: '%s' (esperado '%s')", exp[i][0], t, exp[i][2]);
    }
    pg_free(&p);
}

WEB_HOST_CASE(pseudo_elementos_before_after) {
    pg_t p = FLEXPG("<style>.i::before{content:'';display:block;width:20px;height:10px;background:#ff0000}"
                    ".i::after{content:\"\";display:block;width:30px;height:10px;background:#0000ff}"
                    ".t{height:20px}.t::before{content:'\\2022 x';color:#00ff00;font-size:16px}"
                    ".n::before{content:none;display:block;height:10px;background:#ff0000}"
                    ".a{position:relative;height:20px}.a::after{content:'';position:absolute;left:0;right:0;bottom:0;height:2px;background:#00ff00}</style>"
                    "<div class=i><div style='height:10px;background:#000000;width:10px'></div></div>"
                    "<div class=t></div><div class=n style='height:10px'></div><div class=a></div>");
    CHECK(px(&p, 5, 5) == 0xFF0000 && px(&p, 25, 5) == 0xFFFFFF, "::before em bloco: %06x %06x", px(&p, 5, 5), px(&p, 25, 5));
    CHECK(px(&p, 5, 15) == 0x000000, "o filho depois do ::before: %06x", px(&p, 5, 15));
    CHECK(px(&p, 25, 25) == 0x0000FF && px(&p, 35, 25) == 0xFFFFFF, "::after em bloco: %06x %06x", px(&p, 25, 25), px(&p, 35, 25));
    int verde = 0;
    for (int y = 30; y < 50; y++) for (int x = 0; x < 40; x++) if (px(&p, x, y) == 0x00FF00) verde++;
    CHECK(verde > 5, "texto do content com escape: %d px verdes", verde);
    CHECK(px(&p, 5, 55) == 0xFFFFFF, "content:none não gera caixa: %06x", px(&p, 5, 55));
    CHECK(px(&p, 150, 79) == 0x00FF00 && px(&p, 150, 76) == 0xFFFFFF, "::after absoluto embaixo: %06x %06x", px(&p, 150, 79), px(&p, 150, 76));
    pg_free(&p);
}
