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
