/* mOS — teste de host das interfaces dos elementos HTML (kernel/web/js_dom.c): cada elemento tem o protótipo da sua
 * interface, como no índice "Element interfaces" do HTML Standard (HTMLScriptElement, HTMLDivElement...), herdando de
 * HTMLElement e de Element; nomes desconhecidos são HTMLUnknownElement e nomes com hífen são HTMLElement. Inclui o
 * document.currentScript que o Next.js confere com instanceof HTMLScriptElement. */
#include "kernel.h"
#include "gfx.h"
#include "web.h"
#include "js.h"
#include "tools/web_host.h"

typedef struct { doc_t *d; js_page_t *js; } dg_t;

static const char *run(dg_t *g, const char *code) {
    static sbuf_t o;
    if (o.p) sb_free(&o);
    memset(&o, 0, sizeof o);
    int t = js_page_eval_value(g->js, code, (int)strlen(code), &o);
    if (t == JS_WK_EXCEPTION) { static char b[600]; snprintf(b, sizeof b, "EXC:%s", o.p ? o.p : ""); return b; }
    return o.p ? o.p : "";
}
#define EQ(code, want) do { const char *r_ = run(&g, code); CHECK(!strcmp(r_, want), "%s -> [%s], esperado [%s]", code, r_, want); } while (0)

WEB_HOST_CASE(dom_html_interfaces) {
    const char *html =
        "<html><body><div id=d></div><p id=p></p><a id=a href=x>x</a><video id=v></video><canvas id=c></canvas>"
        "<img id=i><foo-bar id=fb></foo-bar><blink id=bl></blink>"
        "<script id=s1>var cs1 = document.currentScript; var ok1 = cs1 instanceof HTMLScriptElement;</script>"
        "</body></html>";
    dg_t g;
    g.d = doc_parse(html, strlen(html), "http://teste/dom.html");
    g.js = js_page_new2(g.d, "http://teste/dom.html", 300, 200, NULL, NULL);
    for (int i = 0; i < 5; i++) js_page_tick(g.js);
    EQ("[ok1, cs1 && cs1.id, document.currentScript].join()", "true,s1,");
    EQ("var $ = function(i){return document.getElementById(i)}; "
       "[$('d') instanceof HTMLDivElement, $('p') instanceof HTMLParagraphElement, $('a') instanceof HTMLAnchorElement,"
       " $('d') instanceof HTMLElement, $('d') instanceof Element, $('d') instanceof Node, $('d') instanceof HTMLScriptElement].join()",
       "true,true,true,true,true,true,false");
    EQ("[$('v') instanceof HTMLVideoElement, $('v') instanceof HTMLMediaElement, $('c') instanceof HTMLCanvasElement,"
       " $('c') instanceof HTMLElement, $('i') instanceof HTMLImageElement, $('i') instanceof HTMLElement].join()",
       "true,true,true,true,true,true");
    EQ("[$('fb') instanceof HTMLUnknownElement, $('fb') instanceof HTMLElement, $('bl') instanceof HTMLUnknownElement].join()",
       "false,true,true");
    EQ("[Object.prototype.toString.call($('d')), Object.prototype.toString.call(document.createElement('script')),"
       " Object.getPrototypeOf(HTMLElement.prototype) === Element.prototype,"
       " Object.getPrototypeOf(HTMLDivElement.prototype) === HTMLElement.prototype, HTMLElement === Element].join()",
       "[object HTMLDivElement],[object HTMLScriptElement],true,true,false");
    EQ("[document.createElement('table') instanceof HTMLTableElement, document.createElement('td') instanceof HTMLTableCellElement,"
       " document.createElement('h3') instanceof HTMLHeadingElement, document.createElement('xmp') instanceof HTMLPreElement,"
       " document.createElementNS('http://www.w3.org/2000/svg','svg') instanceof HTMLElement].join()",
       "true,true,true,true,false");
    EQ("typeof HTMLScriptElement + ' ' + typeof HTMLTemplateElement + ' ' + typeof HTMLDialogElement", "function function function");
    js_page_free(g.js);
    doc_free(g.d);
}

/* ------------------------------------------------------------ página real com scripts (manual)
 * WEB_HOST_DIR=<site espelhado> WEB_HOST_JSPAGE=<arquivo no site>: carrega a página como http://teste/<arquivo>, roda os
 * scripts (os <script src> vêm do mesmo diretório) e faz o layout. Sem WEB_HOST_JSPAGE o caso não faz nada. Serve para
 * reproduzir no host falhas de sites reais (aplicações Next.js/React) com o motor compilado com os sanitizadores. */
WEB_HOST_CASE(pagina_js) {
    const char *f = getenv("WEB_HOST_JSPAGE"), *dir = getenv("WEB_HOST_DIR");
    if (!f || !dir) return;
    char path[1024], url[1024];
    snprintf(path, sizeof path, "%s/%s", dir, f);
    snprintf(url, sizeof url, "http://teste/%s", f);
    usize n = 0;
    char *buf = (char *)host_read_file(path, &n);
    CHECK(buf != NULL, "abrir %s", path);
    if (!buf) return;
    extern int web_host_verbose;
    web_host_verbose = getenv("WEB_HOST_VERBOSE") != NULL;   /* o console da página (JS erro/aviso) vai para o stderr */
    dg_t g;
    g.d = doc_parse(buf, n, url);
    int vw = getenv("WEB_HOST_W") ? atoi(getenv("WEB_HOST_W")) : 1280;   /* largura da janela (breakpoints da página) */
    g.js = js_page_new2(g.d, url, vw, 900, NULL, NULL);
    int ticks = getenv("WEB_HOST_TICKS") ? atoi(getenv("WEB_HOST_TICKS")) : 300;
    /* WEB_HOST_TICK_MS: pausa entre os passos, para os timers e os iframes andarem (o passo sozinho leva microssegundos) */
    int tick_ms = getenv("WEB_HOST_TICK_MS") ? atoi(getenv("WEB_HOST_TICK_MS")) : 0;
    frames_set_owner_js(g.d, g.js);   /* os <iframe> carregam (frame.c), como no navegador */
    for (int i = 0; i < ticks; i++) {
        doc_pump_images(g.d);
        js_page_tick(g.js);
        if (g.d->need_layout || g.d->need_style || !g.d->rootbox) doc_layout(g.d, vw, 900, 1.0f);
        frames_pump(g.d);
        if (tick_ms > 0) host_sleep_ms(tick_ms);
    }
    doc_layout(g.d, vw, 900, 1.0f);
    host_printf("  pagina_js: %s, altura %d\n", url, g.d->height);
    const char *probe = getenv("WEB_HOST_EVAL");
    if (probe) host_printf("  pagina_js: %s -> %s\n", probe, run(&g, probe));
    /* WEB_HOST_PNG=arquivo.ppm: a página pintada (largura WEB_HOST_W, altura do documento até 4000) */
    const char *png = getenv("WEB_HOST_PNG");
    if (png) {
        doc_layout(g.d, vw, 900, 1.0f);
        int ph = g.d->height < 200 ? 200 : g.d->height > 4000 ? 4000 : g.d->height;
        surface_t *sf = surface_new(vw, ph);
        if (sf) {
            ui_t u;
            memset(&u, 0, sizeof u);
            u.s = sf;
            u.cw = vw; u.ch = ph;
            gfx_fill(sf, 0, 0, vw, ph, RGB(255, 255, 255));
            doc_paint(g.d, &u, rect_make(0, 0, vw, ph), 0, NULL);
            int host_write_ppm(const char *path, const u32 *px, int w, int h, int stride);
            host_write_ppm(png, sf->px, sf->w, sf->h, sf->stride);
            surface_free(sf);
        }
    }
    web_host_verbose = 0;
    js_page_free(g.js);
    doc_free(g.d);
}
