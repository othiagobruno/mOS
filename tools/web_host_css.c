/* mOS — teste de host do CSS do motor web: propriedades personalizadas (var()) e layout moderno */
#include "kernel.h"
#include "gfx.h"
#include "web.h"
#include "tools/web_host.h"

typedef struct { doc_t *d; surface_t *s; } pg_t;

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
