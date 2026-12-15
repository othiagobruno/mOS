/* mOS — teste de host dos cookies no motor web: document.cookie sobre o pote do sistema (kernel/net/cookies.c), sem os
 * HttpOnly; fetch com credentials omit/same-origin/include e XMLHttpRequest com e sem withCredentials (o shim responde
 * em /__cookie o Cookie que o cliente HTTP do kernel mandaria). */
#include "kernel.h"
#include "gfx.h"
#include "web.h"
#include "js.h"
#include "cookies.h"
#include "tools/web_host.h"

typedef struct { doc_t *d; js_page_t *js; } cg_t;
static void tick(cg_t *g, int n) { for (int i = 0; i < n; i++) js_page_tick(g->js); }
static cg_t cg_open(const char *url) {
    static const char *html = "<html><body><script>var r=[];</script></body></html>";
    cg_t g;
    g.d = doc_parse(html, strlen(html), url);
    g.js = js_page_new2(g.d, url, 300, 200, NULL, NULL);
    tick(&g, 3);
    return g;
}
static void cg_close(cg_t *g) { js_page_free(g->js); doc_free(g->d); }
static const char *run(cg_t *g, const char *code) {
    static sbuf_t o;
    if (o.p) sb_free(&o);
    memset(&o, 0, sizeof o);
    int t = js_page_eval_value(g->js, code, (int)strlen(code), &o);
    if (t == JS_WK_EXCEPTION) { static char b[700]; snprintf(b, sizeof b, "EXC:%s", o.p ? o.p : ""); return b; }
    return o.p ? o.p : "";
}
#define EQ(code, want) do { const char *r_ = run(&g, code); CHECK(!strcmp(r_, want), "%s -> [%s], esperado [%s]", code, r_, want); } while (0)

WEB_HOST_CASE(cookies_document) {
    cookie_clear_all();
    cg_t g = cg_open("http://teste/pasta/c.html");
    EQ("document.cookie", "");
    EQ("document.cookie='a=1'; document.cookie='b=2; path=/'; document.cookie", "a=1; b=2");
    EQ("document.cookie='a=um'; document.cookie", "a=um; b=2");
    EQ("document.cookie='b=; max-age=0; path=/'; document.cookie", "a=um");
    EQ("document.cookie='s=1; secure'; document.cookie", "a=um");          /* Secure por http: recusado */
    EQ("document.cookie='h=1; HttpOnly'; document.cookie", "a=um");        /* document.cookie não cria HttpOnly */
    run(&g, "fetch('/__setcookie?sess%3Dxyz%3B%20Path%3D%2F%3B%20HttpOnly').then(function(x){return x.text()}).then(function(t){r.push(t)})");
    tick(&g, 3);
    EQ("document.cookie", "a=um");                                          /* o HttpOnly do servidor não aparece */
    run(&g, "r=[]; fetch('/pasta/__cookie').then(function(x){return x.text()}).then(function(t){r.push(t)})");
    tick(&g, 3);
    EQ("r.join()", "cookie:a=um; sess=xyz");                                /* mas vai no pedido */
    cg_close(&g);
    /* outra página da mesma origem enxerga o mesmo pote; outro caminho não vê o cookie de /pasta */
    g = cg_open("http://teste/outra.html");
    EQ("document.cookie", "");
    cg_close(&g);
    g = cg_open("http://teste/pasta/x.html");
    EQ("document.cookie", "a=um");
    cg_close(&g);
    /* about:/file: continuam com o cookie só da página */
    g = cg_open("about:blank");
    EQ("document.cookie='loc=1'; document.cookie", "loc=1");
    cg_close(&g);
    cookie_clear_all();
}

WEB_HOST_CASE(cookies_fetch_xhr_credenciais) {
    cookie_clear_all();
    cg_t g = cg_open("http://teste/p.html");
    run(&g, "document.cookie='meu=1'");
    run(&g, "function pega(u,o){ return fetch(u,o).then(function(x){return x.text()}) }"
            "Promise.all([pega('/__cookie'), pega('/__cookie',{credentials:'omit'}), pega('http://outro/__cookie'),"
            " pega('http://outro/__setcookie?dele%3D2',{credentials:'include'})]).then(function(v){ r.push(v.join('|')) })");
    tick(&g, 4);
    EQ("r.join()", "cookie:meu=1|cookie:-|cookie:-|cookie:-");
    run(&g, "r=[]; Promise.all([pega('http://outro/__cookie',{credentials:'include'}), pega('http://outro/__cookie')]).then(function(v){ r.push(v.join('|')) })");
    tick(&g, 4);
    EQ("r.join()", "cookie:dele=2|cookie:-");
    run(&g, "r=[]; function xg(u,cred){ var x=new XMLHttpRequest(); x.open('GET',u); x.withCredentials=cred; x.onload=function(){ r.push(x.responseText) }; x.send() }"
            "xg('/__cookie',false); xg('http://outro/__cookie',false); xg('http://outro/__cookie',true);");
    tick(&g, 4);
    EQ("r.join('|')", "cookie:meu=1|cookie:-|cookie:dele=2");
    cg_close(&g);
    cookie_clear_all();
}
