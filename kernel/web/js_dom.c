/* mOS — motor JavaScript "Brisa": DOM, janela, eventos, temporizadores, console e armazenamento local;
 * implementa a interface pública js.h usada pelo Horizonte. */
#include "js_int.h"
#include "selector.h"
#include "cookies.h"

#define NATIVE(name) static jsv name(jsv thisv, int argc, jsv *argv, jsobj *self, int flags)
#define TRYV(x) do { if ((x) == JS_EXC) return JS_EXC; } while (0)
#define UNUSED_ARGS (void)thisv; (void)argc; (void)argv; (void)self; (void)flags

bool js_enabled = true;

typedef struct { int id; u64 due; u32 interval; jsv fn; jsobj *args; bool live; } jtimer_t;
typedef struct { node_t *n; http_req_t *req; char url[512]; char *text; int len; int state; bool module; jsv job; } jscript_t; /* 0 novo, 1 baixando, 2 pronto, 3 feito */
/* requisição de rede de fetch()/XMLHttpRequest, avançada no tick */
typedef struct {
    http_req_t *req;
    jsobj *target;           /* promessa (fetch) ou objeto XHR */
    int kind;                /* 2 módulo ES (fetch e XHR ficam em web_fetch.c) */
    int state;               /* 0 em andamento (http), 1 pronto, 2 erro */
    int status;
    char url[1024];
    char ctype[96];
    char err[128];
    char *body;
    int blen;
} jnet_t;

struct js_page {
    jsrealm *realm;
    doc_t *doc;
    char url[1024];
    char origin[256];
    int vw, vh, scroll;
    node_t **wkeys;
    jsobj **wvals;
    u32 wcap, wn;
    jsobj *document, *location, *winlist, *storage, *session, *keep;
    jsobj *imgdec;              /* img.decode() pendentes: [elemento, promessa, ...] */
    bool img_scan;              /* <img> do documento já registrados para o load da janela */
    u64 load_wait;              /* quando o load da janela começou a esperar os iframes (0 = ainda não) */
    doc_t **xdocs;              /* documentos de DOMParser, createHTMLDocument e XHR document, vivos até a página fechar */
    int xdocs_cap;
    /* History API: estados por id (vetor JS); com anfitrião (WebView), as entradas ficam no histórico dele */
    jsobj *hstates;
    jsobj *hobj;                /* o objeto history deste reino (métodos chamados de outra janela acham a página) */
    int hcur;                   /* id do estado atual (-1 = estado nulo) */
    bool hhost, hscroll_manual;
    int hlen;                   /* tamanho do histórico informado pelo anfitrião */
    struct { char url[1024]; int sid; } hl[64];   /* histórico local (iframes, sem anfitrião) */
    int hln, hlpos;
    struct { int op, arg; char url[1024]; } hops[8];   /* 1 push, 2 replace, 3 go */
    int nhops;
    int sbox;                   /* iframe sandbox: JS_SB_* (0 = sem sandbox) */
    jsobj *fpol;                /* document.featurePolicy (Permissions Policy do atributo allow) */
    js_init_fn frame_init;      /* anfitrião: preparo das páginas dos iframes (WKUserScript em todos os quadros...) */
    void *frame_ctx;
    jsobj *xwin;                /* WindowProxy entre origens: só postMessage, location (escrita), frames, parent, top... */
    struct js_page *kids[32];   /* janelas dos iframes, em ordem do documento (window[i], window.length) */
    int nkids;
    char popup[1024];           /* window.open pedido ao anfitrião (\x01 = sem URL) */
    bool popup_pending;
    int nxdocs;
    jtimer_t *timers;
    int ntimers, ctimers, next_timer;
    jnet_t *nets;
    int nnets, cnets;
    jscript_t *scripts;
    int nscripts, cscripts, spos, mpos;
    node_t *cur_script;
    bool dcl, loaded, dirty, in_script;
    sbuf_t console;
    int errors;
    char nav[1024];
    bool nav_pending, nav_reload;
    int scroll_req;
    bool scroll_ev;       /* a rolagem da janela mudou: o evento scroll sai no próximo tick (CSSOM View, 13.1) */
    node_t *submit_req;
    node_t *focus;
    u64 t0;
    char cookie[1024];
    /* WKWebView (kernel/web/webview.c): window.webkit.messageHandlers.<nome>.postMessage(x) chama wk_post */
    void (*wk_post)(void *ctx, const char *name, const char *body, int len, int type);
    void *wk_ctx;
    /* iframes: página do pai e o <iframe> dono; mensagens de postMessage a entregar */
    struct js_page *parent;
    node_t *frame_el;
    struct pmsg *msgs, *msgs_tail;
    js_dialog_fn dialog;
    void *dialog_ctx;
    struct js_page *next;
};
typedef struct pmsg { struct pmsg *next; jsv val; char origin[256]; jsobj *source; } pmsg_t;   /* val: clone estruturado */


static js_page_t *cur_page(void) { return J.realm ? J.realm->page : NULL; }
static node_t *node_of(jsv v);
static void page_dirty(js_page_t *p, node_t *n);
node_t *js_dom_node(jsv v) { return node_of(v); }
static jsv wrapv(js_page_t *p, node_t *n);
jsv js_dom_wrap(node_t *n) { js_page_t *p = cur_page(); return p ? wrapv(p, n) : JS_NULL; }
void js_dom_dirty(node_t *n) { js_page_t *p = cur_page(); if (p && n) page_dirty(p, n); }
static jsobj *fpol_of(js_page_t *p);
static bool policy_allows(js_page_t *p, const char *f, const char *o);
static bool sb_denies(js_page_t *p, int allow) { return p && (p->sbox & JS_SB_ON) && !(p->sbox & allow); }

/* ============================================================ console */
void js_console_log(int level, const char *msg) {
    static const char *tags[] = {"log", "info", "aviso", "erro"};
    js_page_t *p = cur_page();
    if (level < 0) { if (p) p->console.len = 0, p->console.p ? (p->console.p[0] = 0) : 0; return; }
    if (level > 3) level = 3;
    kprintf("JS %s: %s\n", tags[level], msg);
    if (!p) return;
    if (p->console.len > 48 * 1024) {
        int cut = p->console.len / 2;
        while (cut < p->console.len && p->console.p[cut] != '\n') cut++;
        memmove(p->console.p, p->console.p + cut, (usize)(p->console.len - cut));
        p->console.len -= cut;
        p->console.p[p->console.len] = 0;
    }
    if (level >= 2) sb_printf(&p->console, "[%s] ", tags[level]);
    sb_puts(&p->console, msg);
    sb_putc(&p->console, '\n');
}

static bool fire_error_event(jsv e, const char *msg, const char *file, int line);

void js_report_exception(void) {
    if (!js_pending()) return;
    jsv e = js_catch();
    jsstr *s = js_exc_string(e);
    char buf[512];
    int line = 0;
    if (jv_isobj(e)) {
        jsprop *lp = js_ownprop(jv_o(e), A[A_lineNumber]);
        if (lp && jv_isnum(lp->v)) line = (int)jv_n(lp->v);
    }
    if (!line) line = J.line;
    snprintf(buf, sizeof buf, "Uncaught %s", s ? s->d : "?");
    if (fire_error_event(e, buf, J.srcname ? J.srcname->d : "", line)) return;   /* cancelado: não vai ao console */
    snprintf(buf, sizeof buf, "Uncaught %s (%s:%d)", s ? s->d : "?", J.srcname ? J.srcname->d : "script", line);
    js_console_log(3, buf);
    /* no log do kernel, as primeiras linhas "at" da pilha dizem onde foi (callbacks não têm nome de script);
       o console fica com uma linha só, que o evento error do Worker usa como message */
    if (jv_isobj(e)) {
        jsprop *sp = js_ownprop(jv_o(e), A[A_stack]);
        const char *st = sp && jv_isstr(sp->v) ? jv_s(sp->v)->d : NULL;
        const char *at = st ? strstr(st, "\n    at ") : NULL;
        int bl = (int)strlen(buf), base = bl;
        for (int k = 0; at && k < 3 && bl < (int)sizeof buf - 8; k++) {
            const char *nx = strstr(at + 1, "\n    at ");
            int l = nx ? (int)(nx - at) : (int)strlen(at);
            if (l > (int)sizeof buf - 2 - bl) l = (int)sizeof buf - 2 - bl;
            memcpy(buf + bl, at, (usize)l);
            bl += l;
            buf[bl] = 0;
            at = nx;
        }
        if (bl > base) kprintf("JS pilha:%s\n", buf + base);
    }
    js_page_t *p = cur_page();
    if (p) p->errors++;
}

/* ============================================================ invólucros de nós */
/* elemento -> interface, do índice "Element interfaces" do HTML Standard (mais os obsoletos de 16.3) */
static const struct { const char *tag, *iface; } html_tag_iface[] = {
    {"a", "HTMLAnchorElement"}, {"abbr", "HTMLElement"}, {"acronym", "HTMLElement"}, {"address", "HTMLElement"},
    {"area", "HTMLAreaElement"}, {"article", "HTMLElement"}, {"aside", "HTMLElement"},
    {"audio", "HTMLAudioElement"}, {"b", "HTMLElement"}, {"base", "HTMLBaseElement"}, {"basefont", "HTMLElement"},
    {"bdi", "HTMLElement"}, {"bdo", "HTMLElement"}, {"big", "HTMLElement"}, {"blockquote", "HTMLQuoteElement"},
    {"body", "HTMLBodyElement"}, {"br", "HTMLBRElement"}, {"button", "HTMLButtonElement"},
    {"canvas", "HTMLCanvasElement"}, {"caption", "HTMLTableCaptionElement"}, {"center", "HTMLElement"},
    {"cite", "HTMLElement"}, {"code", "HTMLElement"}, {"col", "HTMLTableColElement"},
    {"colgroup", "HTMLTableColElement"}, {"data", "HTMLDataElement"}, {"datalist", "HTMLDataListElement"},
    {"dd", "HTMLElement"}, {"del", "HTMLModElement"}, {"details", "HTMLDetailsElement"}, {"dfn", "HTMLElement"},
    {"dialog", "HTMLDialogElement"}, {"dir", "HTMLDirectoryElement"}, {"div", "HTMLDivElement"},
    {"dl", "HTMLDListElement"}, {"dt", "HTMLElement"}, {"em", "HTMLElement"}, {"embed", "HTMLEmbedElement"},
    {"fieldset", "HTMLFieldSetElement"}, {"figcaption", "HTMLElement"}, {"figure", "HTMLElement"},
    {"font", "HTMLFontElement"}, {"footer", "HTMLElement"}, {"form", "HTMLFormElement"},
    {"frame", "HTMLFrameElement"}, {"frameset", "HTMLFrameSetElement"}, {"h1", "HTMLHeadingElement"},
    {"h2", "HTMLHeadingElement"}, {"h3", "HTMLHeadingElement"}, {"h4", "HTMLHeadingElement"},
    {"h5", "HTMLHeadingElement"}, {"h6", "HTMLHeadingElement"}, {"head", "HTMLHeadElement"},
    {"header", "HTMLElement"}, {"hgroup", "HTMLElement"}, {"hr", "HTMLHRElement"}, {"html", "HTMLHtmlElement"},
    {"i", "HTMLElement"}, {"iframe", "HTMLIFrameElement"}, {"image", "HTMLElement"}, {"img", "HTMLImageElement"},
    {"input", "HTMLInputElement"}, {"ins", "HTMLModElement"}, {"kbd", "HTMLElement"},
    {"label", "HTMLLabelElement"}, {"legend", "HTMLLegendElement"}, {"li", "HTMLLIElement"},
    {"link", "HTMLLinkElement"}, {"listing", "HTMLPreElement"}, {"main", "HTMLElement"}, {"map", "HTMLMapElement"},
    {"mark", "HTMLElement"}, {"marquee", "HTMLMarqueeElement"}, {"menu", "HTMLMenuElement"},
    {"meta", "HTMLMetaElement"}, {"meter", "HTMLMeterElement"}, {"nav", "HTMLElement"}, {"nobr", "HTMLElement"},
    {"noembed", "HTMLElement"}, {"noframes", "HTMLElement"}, {"noscript", "HTMLElement"},
    {"object", "HTMLObjectElement"}, {"ol", "HTMLOListElement"}, {"optgroup", "HTMLOptGroupElement"},
    {"option", "HTMLOptionElement"}, {"output", "HTMLOutputElement"}, {"p", "HTMLParagraphElement"},
    {"picture", "HTMLPictureElement"}, {"plaintext", "HTMLPreElement"}, {"pre", "HTMLPreElement"},
    {"progress", "HTMLProgressElement"}, {"q", "HTMLQuoteElement"}, {"rb", "HTMLElement"}, {"rp", "HTMLElement"},
    {"rt", "HTMLElement"}, {"rtc", "HTMLElement"}, {"ruby", "HTMLElement"}, {"s", "HTMLElement"},
    {"samp", "HTMLElement"}, {"script", "HTMLScriptElement"}, {"search", "HTMLElement"},
    {"section", "HTMLElement"}, {"select", "HTMLSelectElement"}, {"selectedcontent", "HTMLSelectedContentElement"},
    {"slot", "HTMLSlotElement"}, {"small", "HTMLElement"}, {"source", "HTMLSourceElement"},
    {"span", "HTMLSpanElement"}, {"strike", "HTMLElement"}, {"strong", "HTMLElement"},
    {"style", "HTMLStyleElement"}, {"sub", "HTMLElement"}, {"summary", "HTMLElement"}, {"sup", "HTMLElement"},
    {"table", "HTMLTableElement"}, {"tbody", "HTMLTableSectionElement"}, {"td", "HTMLTableCellElement"},
    {"template", "HTMLTemplateElement"}, {"textarea", "HTMLTextAreaElement"}, {"tfoot", "HTMLTableSectionElement"},
    {"th", "HTMLTableCellElement"}, {"thead", "HTMLTableSectionElement"}, {"time", "HTMLTimeElement"},
    {"title", "HTMLTitleElement"}, {"tr", "HTMLTableRowElement"}, {"track", "HTMLTrackElement"},
    {"tt", "HTMLElement"}, {"u", "HTMLElement"}, {"ul", "HTMLUListElement"}, {"var", "HTMLElement"},
    {"video", "HTMLVideoElement"}, {"wbr", "HTMLElement"}, {"xmp", "HTMLPreElement"},
};

static jsobj *tag_proto(jsrealm *r, node_t *n) {
    if (n->ns || !n->name) return r->p_elem;
    for (int i = 0; i < r->ntag; i++) if (!strcmp(r->tagname[i], n->name)) return r->tagproto[i];
    /* nome válido de elemento personalizado (tem hífen) é HTMLElement; o resto é HTMLUnknownElement */
    if (strchr(n->name, '-')) return r->p_html ? r->p_html : r->p_elem;
    return r->p_unknown ? r->p_unknown : r->p_elem;
}

static jsobj *wrap(js_page_t *p, node_t *n) {
    if (!n) return NULL;
    if (p->wn * 2 >= p->wcap) {
        u32 nc = p->wcap ? p->wcap * 2 : 256;
        node_t **nk = kcalloc(nc, sizeof(node_t *));
        jsobj **nv = kcalloc(nc, sizeof(jsobj *));
        if (!nk || !nv) { kfree(nk); kfree(nv); return NULL; }
        for (u32 i = 0; i < p->wcap; i++) {
            if (!p->wkeys[i]) continue;
            u32 h = (u32)(((uptr)p->wkeys[i] >> 3) * 2654435761u) & (nc - 1);
            while (nk[h]) h = (h + 1) & (nc - 1);
            nk[h] = p->wkeys[i];
            nv[h] = p->wvals[i];
        }
        kfree(p->wkeys);
        kfree(p->wvals);
        p->wkeys = nk;
        p->wvals = nv;
        p->wcap = nc;
    }
    u32 m = p->wcap - 1, h = (u32)(((uptr)n >> 3) * 2654435761u) & m;
    while (p->wkeys[h]) {
        if (p->wkeys[h] == n) return p->wvals[h];
        h = (h + 1) & m;
    }
    jsrealm *r = p->realm;
    /* DOM 4.5: os documentos XML de DOMParser e createDocument são XMLDocument; o da página e os HTML, HTMLDocument */
    bool xmld = n->type == N_DOC && n->odoc && n->odoc->xml && n->odoc != p->doc && r->p_xmldoc;
    jsobj *o = js_newobj_cls(CL_NODE, xmld ? r->p_xmldoc : n->type == N_DOC ? (r->p_htmldoc ? r->p_htmldoc : r->p_doc) :
                                      n->type == N_DOCTYPE && r->p_doctype ? r->p_doctype :
                                      n->type == N_ATTR && r->p_attr ? r->p_attr :
                                      n->type == N_COMMENT && n->name && r->p_pi ? r->p_pi :
                                      n->type == N_COMMENT && r->p_comment ? r->p_comment :
                                      n->type == N_TEXT || n->type == N_COMMENT ? r->p_text :
                                      n->type != N_ELEM ? r->p_elem :
                                      n->tag == T_UNKNOWN && r->p_frag && n->name && !strcmp(n->name, "#fragment") ?
                                          (n->shadow_mode ? r->p_shadowroot : r->p_frag) :
                                      n->tag == T_CANVAS && r->p_canvas && !n->ns ? r->p_canvas :
                                      n->tag == T_IMG && r->p_img && !n->ns ? r->p_img : tag_proto(r, n));
    o->u.host.page = p;
    o->u.host.node = n;
    o->u.host.extra = JS_UNDEF;
    p->wkeys[h] = n;
    p->wvals[h] = o;
    p->wn++;
    return o;
}

static jsobj *find_wrap(js_page_t *p, node_t *n) {
    if (!p->wcap) return NULL;
    u32 m = p->wcap - 1, h = (u32)(((uptr)n >> 3) * 2654435761u) & m;
    while (p->wkeys[h]) {
        if (p->wkeys[h] == n) return p->wvals[h];
        h = (h + 1) & m;
    }
    return NULL;
}

static jsv wrapv(js_page_t *p, node_t *n) { jsobj *o = n ? wrap(p, n) : NULL; return o ? jv_obj(o) : JS_NULL; }

static node_t *node_of(jsv v) {
    if (jv_iscls(v, CL_NODE)) return jv_o(v)->u.host.node;
    return NULL;
}

static js_page_t *pages;
static js_page_t *page_of(jsv v) {
    if (jv_isobj(v) && jv_o(v)->cls >= CL_NODE && jv_o(v)->cls <= CL_HOST) return jv_o(v)->u.host.page;
    js_page_t *c = cur_page();
    /* objeto global de outra janela (contentWindow.addEventListener...) */
    if (jv_isobj(v) && (!c || !c->realm || jv_obj(c->realm->global) != v))
        for (js_page_t *q = pages; q; q = q->next) if (q->realm && jv_obj(q->realm->global) == v) return q;
    return c;
}

void js_mark_page(js_page_t *p) {
    for (u32 i = 0; i < p->wcap; i++) if (p->wkeys[i]) gc_mark_ptr(p->wvals[i]);
    gc_mark_ptr(p->document);
    gc_mark_ptr(p->location);
    gc_mark_ptr(p->winlist);
    gc_mark_ptr(p->storage);
    gc_mark_ptr(p->session);
    gc_mark_ptr(p->keep);
    gc_mark_ptr(p->imgdec);
    gc_mark_ptr(p->hstates);
    gc_mark_ptr(p->xwin);
    gc_mark_ptr(p->hobj);
    gc_mark_ptr(p->fpol);
    for (int i = 0; i < p->ntimers; i++) { gc_mark_val(p->timers[i].fn); gc_mark_ptr(p->timers[i].args); }
    for (int i = 0; i < p->nnets; i++) gc_mark_ptr(p->nets[i].target);
    for (int i = 0; i < p->nscripts; i++) gc_mark_val(p->scripts[i].job);
    for (pmsg_t *m = p->msgs; m; m = m->next) { gc_mark_ptr(m->source); gc_mark_val(m->val); }
}

void js_mark_pages(void) { for (js_page_t *p = pages; p; p = p->next) js_mark_page(p); }

/* ============================================================ mutações */
static void collapse(const char *s, int n, char *out, int cap) {
    int k = 0;
    bool sp = false;
    for (int i = 0; i < n && k < cap - 2; i++) {
        if (isspace((u8)s[i])) { sp = k > 0; continue; }
        if (sp) { out[k++] = ' '; sp = false; }
        out[k++] = s[i];
    }
    out[k] = 0;
}

static void page_dirty(js_page_t *p, node_t *n);

/* elementos que recebem foco (HTML, "focusable area"): controles habilitados, links, tabindex, contenteditable */
static bool focusable(node_t *n) {
    if (!n || n->type != N_ELEM) return false;
    if (node_attr(n, "tabindex") || node_attr(n, "contenteditable")) return true;
    switch (n->tag) {
    case T_INPUT: { const char *t = node_attr(n, "type"); if (t && !strcasecmp(t, "hidden")) return false; }
    /* fallthrough */
    case T_SELECT: case T_TEXTAREA: case T_BUTTON: return !node_attr(n, "disabled");
    case T_A: return node_attr(n, "href") != NULL;
    case T_IFRAME: return true;
    default: return false;
    }
}

/* troca o elemento com foco e marca a cadeia de ancestrais para :focus e :focus-within */
static void set_focus(js_page_t *p, node_t *n) {
    if (p->focus == n) return;
    if (p->focus) { for (node_t *a = p->focus; a; a = a->parent) a->focus = 0; page_dirty(p, p->focus); }
    p->focus = n;
    if (n) { n->focus = 1; for (node_t *a = n->parent; a; a = a->parent) a->focus = 2; page_dirty(p, n); }
}

void js_dom_restyle(js_page_t *p) {
    doc_t *d = p->doc;
    if (d->sheet) { css_free(d->sheet); d->sheet = NULL; }
    d->need_style = true;
    d->need_layout = true;
    p->dirty = true;
}

static void page_dirty(js_page_t *p, node_t *n) {
    doc_t *d = p->doc;
    js_dom_gen++;   /* coleções vivas refazem o cache */
    d->need_style = true;
    d->need_layout = true;
    p->dirty = true;
    for (node_t *a = n; a; a = a->parent) {
        if (a->type == N_ELEM && a->tag == T_SVG && a->ns) a->svgdirty = 1;   /* SVG inline: redesenha da subárvore */
        if (a->type == N_ELEM && (a->tag == T_STYLE || a->tag == T_LINK)) { if (d->sheet) { css_free(d->sheet); d->sheet = NULL; } }
        if (a->type == N_ELEM && a->tag == T_BUTTON && a->ctrl) {
            sbuf_t t = {0};
            node_text_content(a, &t);
            collapse(t.p ? t.p : "", t.len, a->ctrl->label, sizeof a->ctrl->label);
            sb_free(&t);
        }
        if (a->type == N_ELEM && a->tag == T_TITLE) {
            sbuf_t t = {0};
            node_text_content(a, &t);
            collapse(t.p ? t.p : "", t.len, d->title, sizeof d->title);
            sb_free(&t);
        }
    }
}

static bool contains_style(node_t *n) {
    if (n->type == N_ELEM && (n->tag == T_STYLE || n->tag == T_LINK)) return true;
    for (node_t *c = n->first; c; c = c->next) if (contains_style(c)) return true;
    return false;
}

static int ce_count;   /* definições registradas (em todas as páginas): 0 = nada a fazer nos ganchos */
static void ce_tree_removed(node_t *n);
static void ce_tree_inserted(node_t *n);
static void ce_attr_changed(node_t *n, const char *name, const char *old, const char *nv, int nvlen);

static void detach(node_t *n) {
    node_t *par = n->parent;
    if (!par) return;
    if (ce_count) ce_tree_removed(n);
    js_dom2_removed(n);
    if (n->focus) {   /* sai da árvore o elemento com foco (ou um ancestral dele): o foco volta para o documento */
        js_page_t *fp = cur_page();
        if (fp) set_focus(fp, NULL);
    }
    js_mo_child(par, NULL, n, n->prev, n->next);
    if (n->prev) n->prev->next = n->next; else par->first = n->next;
    if (n->next) n->next->prev = n->prev; else par->last = n->prev;
    n->parent = n->prev = n->next = NULL;
}

static void adopt_tree(node_t *n, doc_t *d, int depth);
static void insert_before(node_t *par, node_t *n, node_t *ref) {
    if (ref == n) ref = n->next;   /* antes de si mesmo: sem isso o detach deixaria ref solto e a lista em ciclo */
    detach(n);
    n->parent = par;
    if (!ref) {
        n->prev = par->last;
        n->next = NULL;
        if (par->last) par->last->next = n; else par->first = n;
        par->last = n;
    } else {
        n->next = ref;
        n->prev = ref->prev;
        if (ref->prev) ref->prev->next = n; else par->first = n;
        ref->prev = n;
    }
    js_mo_child(par, n, NULL, n->prev, n->next);
    { node_t *top = par; while (top->parent) top = top->parent; if (top->odoc) adopt_tree(n, top->odoc, 0); }
    js_dom2_inserted(n);
    if (ce_count) ce_tree_inserted(n);
}

static node_t *new_node(doc_t *d, int type) {
    node_t *n = arena_alloc(&d->arena, sizeof(node_t));
    if (!n) return NULL;
    n->type = (u8)type;
    n->odoc = d;
    n->ay = -1;
    n->index = d->node_count++;
    return n;
}

static node_t *new_elem(doc_t *d, const char *name, int len) {
    node_t *n = new_node(d, N_ELEM);
    if (!n) return NULL;
    char low[64];
    int k = 0;
    for (int i = 0; i < len && k < 63; i++) low[k++] = (char)tolower((u8)name[i]);
    low[k] = 0;
    n->tag = (u16)tag_lookup(low);
    const char *tn = html_tag_name(n->tag);
    n->name = tn;
    if (!tn) {   /* nome sem tag conhecida: minúsculas ASCII do nome inteiro (custom elements podem passar de 63) */
        char *nm = arena_strndup(&d->arena, name, len);
        if (nm) for (int i = 0; i < len; i++) nm[i] = (char)tolower((u8)nm[i]);
        n->name = nm ? nm : arena_strndup(&d->arena, low, k);
    }
    if (d->ctype[0] && js_mime_is_xml(d->ctype)) {   /* DOM 4.5 createElement num documento XML: o nome como veio */
        n->name = arena_strndup(&d->arena, name, len);
        n->noprefix = 1;
        if (strcmp(d->ctype, "application/xhtml+xml")) { n->ns = 2; n->nsuri = ""; n->tag = T_UNKNOWN; }
    }
    return n;
}

static node_t *new_text(doc_t *d, const char *s, int len) {
    node_t *n = new_node(d, N_TEXT);
    if (!n) return NULL;
    n->text = arena_strndup(&d->arena, s, len);
    n->len = len;
    return n;
}

/* <img>: escolhe a imagem de novo; URLs blob: vêm direto do registro da página */
static void img_refresh(js_page_t *p, node_t *n) {
    img_update_node(p->doc, n, p->vw, 1.0f);
    img_t *im = n->img;
    if (!im || im->state != IMG_PENDING || strncmp(im->url, "blob:", 5)) return;
    const u8 *b;
    u32 len;
    if (js_blob_bytes(js_blob_from_url(im->url), &b, &len, NULL) && len) img_set_data(im, b, len);
    im->state = im->surf ? IMG_OK : IMG_ERROR;
}

/* ============================================================ atributos (DOM 4.9) */
static doc_t *doc_for(js_page_t *p, node_t *n);

static const char *attr_local(const attr_t *a) { return a->pfx ? a->name + strlen(a->pfx) + 1 : a->name; }
static bool ns_eq(const char *a, const char *b) { return a ? b && !strcmp(a, b) : !b; }
/* elemento HTML num documento HTML: "get an attribute by name" compara com o nome em minúsculas ASCII */
static bool attr_html_case(node_t *n) { return n->type == N_ELEM && n->ns == 0 && !(n->odoc && n->odoc->xml); }

static bool qname_eq(const char *a, const char *q, bool lower) {
    for (; *a && *q; a++, q++) {
        char c = *q;
        if (lower && c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (*a != c) return false;
    }
    return *a == *q;
}

static int attr_by_qname(node_t *n, const char *q) {
    bool lc = attr_html_case(n);
    for (int i = 0; i < n->nattrs; i++) if (qname_eq(n->attrs[i].name, q, lc)) return i;
    return -1;
}

static int attr_by_ns(node_t *n, const char *ns, const char *local) {
    for (int i = 0; i < n->nattrs; i++)
        if (ns_eq(n->attrs[i].ns, ns) && !strcmp(attr_local(&n->attrs[i]), local)) return i;
    return -1;
}

/* o Attr vivo do i-ésimo atributo (DOM 4.9.2): um nó N_ATTR com o elemento como dono, criado na primeira vez */
static node_t *attr_live(js_page_t *p, node_t *el, int i) {
    attr_t *a = &el->attrs[i];
    if (a->an) return a->an;
    doc_t *d = el->odoc ? el->odoc : doc_for(p, el);
    node_t *an = new_node(d, N_ATTR);
    if (!an) return NULL;
    an->name = a->name;
    an->nsuri = a->ns;
    an->pfx = a->pfx;
    an->owner = el;
    a->an = an;
    return an;
}

static int attr_index_of(node_t *an) {
    node_t *el = an->owner;
    if (el) for (int i = 0; i < el->nattrs; i++) if (el->attrs[i].an == an) return i;
    return -1;
}

static const char *attr_value_of(node_t *an) {
    int i = attr_index_of(an);
    if (i >= 0) return an->owner->attrs[i].value;
    return an->text ? an->text : "";
}

/* o atributo sai do elemento: o Attr vivo fica solto e guarda o valor */
static void attr_detach(attr_t *a) {
    node_t *an = a->an;
    if (!an) return;
    doc_t *d = an->odoc;
    int l = (int)strlen(a->value ? a->value : "");
    an->text = d ? arena_strndup(&d->arena, a->value ? a->value : "", l) : (char *)"";
    an->len = l;
    an->owner = NULL;
}

/* efeitos de um atributo mudado: <canvas> recria o bitmap (mesmo com o mesmo valor), <img> pede a imagem */
static void attr_hooks(js_page_t *p, node_t *n, const char *name, bool removed) {
    if (n->tag == T_CANVAS && !n->ns && (!strcmp(name, "width") || !strcmp(name, "height"))) js_canvas_attr_changed(p, n);
    if (n->tag == T_IMG && !n->ns && (!strcmp(name, "src") || !strcmp(name, "srcset") || (!removed && !strcmp(name, "sizes"))))
        img_refresh(p, n);
}

/* "change an attribute" (DOM 4.9) */
static void attr_change_at(js_page_t *p, node_t *n, int i, const char *val, int vlen) {
    doc_t *d = n->odoc ? n->odoc : p->doc;
    attr_t *a = &n->attrs[i];
    const char *name = a->name;
    if (n->tag == T_IFRAME && !n->ns && (!strcmp(name, "src") || !strcmp(name, "srcdoc"))) frame_navigate(n, NULL);
    js_mo_attr(n, name, a->value);
    const char *oldv = a->value;
    if ((int)strlen(oldv) == vlen && !memcmp(oldv, val, (usize)vlen)) {
        if (n->ce_state == 1) ce_attr_changed(n, name, oldv, val, vlen);
        attr_hooks(p, n, name, false);
        return;
    }
    a->value = arena_strndup(&d->arena, val, vlen);
    if (n->ce_state == 1) ce_attr_changed(n, name, oldv, val, vlen);
    page_dirty(p, n);
    attr_hooks(p, n, name, false);
}

/* "append an attribute": qname é o nome qualificado; an, o Attr que entra (setAttributeNode) ou NULL */
static int attr_append(js_page_t *p, node_t *n, const char *qname, const char *ns, const char *pfx,
                       const char *val, int vlen, node_t *an) {
    doc_t *d = n->odoc ? n->odoc : p->doc;
    if (n->tag == T_IFRAME && !n->ns && !ns && (!strcmp(qname, "src") || !strcmp(qname, "srcdoc"))) frame_navigate(n, NULL);
    if (n->nattrs == n->acap) {
        int nc = n->acap ? n->acap * 2 : 4;
        attr_t *na = arena_alloc(&d->arena, sizeof(attr_t) * (usize)nc);
        if (!na) return -1;
        if (n->attrs) memcpy(na, n->attrs, sizeof(attr_t) * (usize)n->nattrs);
        n->attrs = na;
        n->acap = nc;
    }
    js_mo_attr(n, qname, NULL);
    int i = n->nattrs++;
    n->attrs[i] = (attr_t){ .name = arena_strndup(&d->arena, qname, (int)strlen(qname)), .value = arena_strndup(&d->arena, val, vlen),
                            .ns = ns ? arena_strndup(&d->arena, ns, (int)strlen(ns)) : NULL,
                            .pfx = pfx ? arena_strndup(&d->arena, pfx, (int)strlen(pfx)) : NULL, .an = an };
    if (an) an->owner = n;
    if (n->ce_state == 1) ce_attr_changed(n, n->attrs[i].name, NULL, val, vlen);
    page_dirty(p, n);
    attr_hooks(p, n, n->attrs[i].name, false);
    return i;
}

/* "remove an attribute" */
static void attr_remove_at(js_page_t *p, node_t *n, int i) {
    attr_t a = n->attrs[i];
    js_mo_attr(n, a.name, a.value);
    attr_detach(&n->attrs[i]);
    memmove(&n->attrs[i], &n->attrs[i + 1], sizeof(attr_t) * (usize)(n->nattrs - i - 1));
    n->nattrs--;
    if (n->ce_state == 1) ce_attr_changed(n, a.name, a.value, NULL, 0);
    page_dirty(p, n);
    attr_hooks(p, n, a.name, true);
}

/* setAttribute interno: nome exato, sem namespace */
static void set_attr(js_page_t *p, node_t *n, const char *name, const char *val, int vlen) {
    for (int i = 0; i < n->nattrs; i++) if (!strcmp(n->attrs[i].name, name)) { attr_change_at(p, n, i, val, vlen); return; }
    attr_append(p, n, name, NULL, NULL, val, vlen, NULL);
}

static void remove_attr(js_page_t *p, node_t *n, const char *name) {
    for (int i = 0; i < n->nattrs; i++) if (!strcmp(n->attrs[i].name, name)) { attr_remove_at(p, n, i); return; }
}

static void remove_children(js_page_t *p, node_t *n) {
    bool st = contains_style(n);
    while (n->first) detach(n->first);
    if (st && p->doc->sheet) { css_free(p->doc->sheet); p->doc->sheet = NULL; }
    page_dirty(p, n);
}

static int queue_script(js_page_t *p, node_t *n);
static void script_inserted(js_page_t *p, node_t *n);
static bool is_connected(js_page_t *p, node_t *n);

static void set_text(js_page_t *p, node_t *n, jsstr *s) {
    if (n->type == N_TEXT || n->type == N_COMMENT) {
        js_mo_data(n, n->text ? n->text : "");
        js_dom2_data(n, s);   /* "replace data" (DOM 4.10) com offset 0: os Range vivos dentro do texto */
        n->text = arena_strndup(&p->doc->arena, s->d, (int)s->len);
        n->len = (int)s->len;
        page_dirty(p, n->parent ? n->parent : n);
        return;
    }
    js_mo_batch(1);   /* um registro só, como nos navegadores */
    remove_children(p, n);
    if (s->len) {
        node_t *t = new_text(p->doc, s->d, (int)s->len);
        if (t) insert_before(n, t, NULL);
    }
    js_mo_batch(-1);
    if (n->type == N_ELEM && n->tag == T_SCRIPT && !n->started && is_connected(p, n)) script_inserted(p, n);
    page_dirty(p, n);
}


/* <script> que entram no documento pela inserção de n ou de um ancestral (HTML 4.12.1.1, "becomes connected"), em
   ordem da árvore; o script pode mexer na árvore enquanto roda */
static void insert_scripts(js_page_t *p, node_t *n, int depth) {
    if (n->type != N_ELEM || depth > 256) return;
    if (n->tag == T_SCRIPT) { script_inserted(p, n); return; }
    if (n->tag == T_SVG || n->tag == T_TEMPLATE) return;
    for (node_t *c = n->first; c;) { node_t *nx = c->next; insert_scripts(p, c, depth + 1); c = nx; }
}

static void unstart_scripts(node_t *n, int depth) {
    for (node_t *c = n->first; c && depth < 256; c = c->next) {
        if (c->type != N_ELEM) continue;
        if (c->tag == T_SCRIPT) c->started = 0;
        else unstart_scripts(c, depth + 1);
    }
}

static bool has_iframe(node_t *n) {
    if (n->type != N_ELEM) return false;
    if (n->tag == T_IFRAME) return true;
    for (node_t *c = n->first; c; c = c->next) if (has_iframe(c)) return true;
    return false;
}

static void after_insert(js_page_t *p, node_t *n) {
    if (contains_style(n) && p->doc->sheet) { css_free(p->doc->sheet); p->doc->sheet = NULL; }
    if (n->type == N_ELEM && is_connected(p, n)) { insert_scripts(p, n, 0); if (has_iframe(n)) frames_ensure(p->doc); }
    else if (n->type == N_TEXT && n->parent && n->parent->type == N_ELEM && n->parent->tag == T_SCRIPT && !n->parent->started &&
             is_connected(p, n->parent))
        script_inserted(p, n->parent);   /* HTML 4.12.1: "children changed steps" do script conectado e ainda não iniciado */
    page_dirty(p, n);
}

/* nós vindos de innerHTML, outerHTML e insertAdjacentHTML: os <script> deles nunca executam (HTML, "already started") */
static void ce_html_inserted(js_page_t *p, node_t *n);
static void after_insert_html(js_page_t *p, node_t *n) {
    if (contains_style(n) && p->doc->sheet) { css_free(p->doc->sheet); p->doc->sheet = NULL; }
    page_dirty(p, n);
}

/* Shadow DOM: a raiz de sombra não tem pai; o caminho "composto" sobe dela para o hospedeiro */
static inline bool is_shadow_root(const node_t *n) { return n->shadow_mode != 0; }
static inline node_t *composed_parent(node_t *n) { return n->parent ? n->parent : is_shadow_root(n) ? n->shadow : NULL; }

static bool is_connected(js_page_t *p, node_t *n) {
    for (node_t *u; (u = composed_parent(n)); ) n = u;
    return n == p->doc->root;
}

/* ============================================================ Custom Elements (HTML Standard 4.13)
 * As definições ficam num objeto escondido do global (nome -> {ctor, name, localName, cc, dc, adc, ac, oa, stack}).
 * O elemento customizado guarda a definição no próprio embrulho (que é único por nó). As reações vão para uma fila
 * (vetor escondido do global) e rodam ao fim da chamada nativa que as criou, como [CEReactions]; o upgrade de um
 * elemento roda as reações dele em seguida (fila por elemento do padrão). */
#define CE_DEFS "\001ce"
#define CE_QUEUE "\001ceq"
#define CE_WAIT "\001cew"
#define CE_DEF "\001cedef"

static bool ce_valid_name(const char *s) {
    if (!s || !(s[0] >= 'a' && s[0] <= 'z')) return false;
    bool dash = false;
    for (const char *q = s; *q; q++) {
        u8 c = (u8)*q;
        if (c == '-') dash = true;
        else if (c >= 'A' && c <= 'Z') return false;
        else if (c < 0x80 && !(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '.' && c != '_') return false;
    }
    if (!dash) return false;
    static const char *res[] = {"annotation-xml", "color-profile", "font-face", "font-face-src", "font-face-uri",
                                "font-face-format", "font-face-name", "missing-glyph", NULL};
    for (int i = 0; res[i]; i++) if (!strcmp(s, res[i])) return false;
    return true;
}

static jsobj *ce_hidden(js_page_t *p, const char *key, bool arr) {
    jsobj *g = p->realm->global;
    jsprop *pp = js_ownprop(g, js_intern(key, -1));
    if (pp && jv_isobj(pp->v)) return jv_o(pp->v);
    jsobj *o = arr ? js_newarr(0) : js_newobj(NULL);
    js_defprop(g, js_intern(key, -1), jv_obj(o), PF_NOENUM);
    return o;
}

static jsv ce_def_by_name(js_page_t *p, const char *name) {
    jsprop *pp = js_ownprop(ce_hidden(p, CE_DEFS, false), js_intern(name, -1));
    return pp ? pp->v : JS_UNDEF;
}

static jsv ce_def_by_ctor(js_page_t *p, jsv ctor) {
    jsobj *d = ce_hidden(p, CE_DEFS, false);
    for (u32 i = 0; i < d->nprops; i++) if (js_getn(d->props[i].v, "ctor") == ctor) return d->props[i].v;
    return JS_UNDEF;
}

/* a definição que vale para o elemento (autônomo pelo nome; embutido customizado pelo atributo is) */
static jsv ce_def_for(js_page_t *p, node_t *n) {
    if (!ce_count || n->type != N_ELEM || n->ns || !n->name) return JS_UNDEF;
    const char *is = node_attr(n, "is");
    const char *nm = is && *is ? is : n->name;
    if (!strchr(nm, '-')) return JS_UNDEF;
    jsv def = ce_def_by_name(p, nm);
    if (!jv_isobj(def)) return JS_UNDEF;
    jsv ln = js_getn(def, "localName");
    if (!jv_isstr(ln) || strcmp(jv_s(ln)->d, n->name)) return JS_UNDEF;
    return def;
}

static void ce_push(js_page_t *p, jsv a, jsv b, jsv c, jsv d, jsv e) {
    jsobj *it = js_newarr(0);
    js_arr_push(it, a); js_arr_push(it, b); js_arr_push(it, c); js_arr_push(it, d); js_arr_push(it, e);
    js_arr_push(ce_hidden(p, CE_QUEUE, true), jv_obj(it));
    js_ce_pending++;
}

/* reação de callback: item = [embrulho, função, arg0, arg1, arg2] */
static void ce_enqueue_cb(js_page_t *p, node_t *n, jsv def, const char *which, jsv a0, jsv a1, jsv a2) {
    jsv fn = js_getn(def, which);
    if (!js_iscallable(fn)) return;
    jsobj *w = wrap(p, n);
    if (w) ce_push(p, jv_obj(w), fn, a0, a1, a2);
}

static jsv cstr_or_null(const char *s, int len) { return s ? jv_str(js_strn(s, len < 0 ? (int)strlen(s) : len)) : JS_NULL; }

static bool ce_observes(jsv def, const char *name) {
    jsv oa = js_getn(def, "oa");
    if (!jv_isobj(oa)) return false;
    jsobj *a = jv_o(oa);
    for (u32 i = 0; i < a->alen; i++) if (jv_isstr(a->arr[i]) && !strcmp(jv_s(a->arr[i])->d, name)) return true;
    return false;
}

static jsv ce_def_of(js_page_t *p, node_t *n) {
    jsobj *w = find_wrap(p, n);
    if (!w) return JS_UNDEF;
    jsprop *pp = js_ownprop(w, js_intern(CE_DEF, -1));
    return pp ? pp->v : JS_UNDEF;
}

NATIVE(script_supports) {
    UNUSED_ARGS;
    jsstr *t = js_tostr(ARG(0));
    if (!t) return JS_EXC;
    return jv_bool(!strcmp(t->d, "classic") || !strcmp(t->d, "module") || !strcmp(t->d, "importmap"));
}

/* a página dona do nó: a do documento em que ele está ligado, ou (fora da árvore) a que tem o embrulho dele.
   Nunca cur_page(): o script que mexe no DOM pode ser de outra janela (o pai mexendo no iframe). */
static js_page_t *ce_page_of(node_t *n, bool need_connected) {
    node_t *r = n;
    for (node_t *u; (u = composed_parent(r)); ) r = u;
    for (js_page_t *q = pages; q; q = q->next) if (q->doc && q->doc->root == r) return q;
    if (need_connected) return NULL;
    for (js_page_t *q = pages; q; q = q->next) if (q->realm && find_wrap(q, n)) return q;
    return NULL;
}

static void ce_attr_changed(node_t *n, const char *name, const char *old, const char *nv, int nvlen) {
    js_page_t *p = ce_page_of(n, false);
    if (!p || !p->realm) return;
    jsv def = ce_def_of(p, n);
    if (!jv_isobj(def) || !ce_observes(def, name)) return;
    ce_enqueue_cb(p, n, def, "ac", jv_str(js_strz(name)), cstr_or_null(old, -1), cstr_or_null(nv, nvlen));
}

/* percorre a subárvore (com as árvores de sombra) em ordem de documento */
static void ce_walk(js_page_t *p, node_t *n, void (*f)(js_page_t *, node_t *)) {
    if (n->type == N_ELEM) f(p, n);
    if (n->type == N_ELEM && n->shadow && !is_shadow_root(n)) ce_walk(p, n->shadow, f);
    for (node_t *c = n->first; c; c = c->next) ce_walk(p, c, f);
}

static void ce_on_removed(js_page_t *p, node_t *n) {
    if (n->ce_state != 1) return;
    jsv def = ce_def_of(p, n);
    if (jv_isobj(def)) ce_enqueue_cb(p, n, def, "dc", JS_UNDEF, JS_UNDEF, JS_UNDEF);
}

static void ce_on_inserted(js_page_t *p, node_t *n) {
    if (n->ce_state == 1) {
        jsv def = ce_def_of(p, n);
        if (jv_isobj(def)) ce_enqueue_cb(p, n, def, "cc", JS_UNDEF, JS_UNDEF, JS_UNDEF);
        return;
    }
    if (n->ce_state) return;
    jsv def = ce_def_for(p, n);   /* "try to upgrade" */
    jsobj *w = jv_isobj(def) ? wrap(p, n) : NULL;
    if (w) ce_push(p, jv_obj(w), JS_NULL, def, JS_UNDEF, JS_UNDEF);
}

static void ce_tree_removed(node_t *n) {
    js_page_t *p = ce_page_of(n, true);
    if (p && p->realm) ce_walk(p, n, ce_on_removed);
}

/* innerHTML: os filhos de n vêm do parser de fragmento, ligados sem insert_before */
static void ce_html_inserted(js_page_t *p, node_t *n) {
    if (!is_connected(p, n)) return;
    for (node_t *c = n->first; c; c = c->next) ce_walk(p, c, ce_on_inserted);
}

static void ce_tree_inserted(node_t *n) {
    js_page_t *p = ce_page_of(n, true);
    if (p && p->realm) ce_walk(p, n, ce_on_inserted);
}

/* HTML 4.13.5 "upgrade an element": constrói com a pilha de construção apontando para o elemento existente,
   depois as reações do próprio elemento (atributos observados e connectedCallback) */
static void ce_upgrade(js_page_t *p, node_t *n, jsv def) {
    if (n->ce_state) return;
    jsobj *w = wrap(p, n);
    if (!w) return;
    jsv ctor = js_getn(def, "ctor"), sv = js_getn(def, "stack");
    if (!jv_isobj(sv)) return;
    jsobj *stk = jv_o(sv);
    js_defprop(w, js_intern(CE_DEF, -1), def, PF_NOENUM);
    js_arr_push(stk, jv_obj(w));
    js_push_root(jv_obj(w));
    jsv r = js_construct(ctor, 0, NULL, ctor);
    js_pop_roots(1);
    if (stk->alen) stk->alen--;
    if (r == JS_EXC || !jv_isobj(r) || jv_o(r) != w) {
        n->ce_state = 2;
        js_delprop(w, js_intern(CE_DEF, -1));
        if (r != JS_EXC) js_throw_err(E_TYPE, "O construtor do custom element não devolveu o elemento");
        js_report_exception();
        return;
    }
    n->ce_state = 1;
    page_dirty(p, n);   /* :defined mudou */
    for (int i = 0; i < n->nattrs; i++)
        if (ce_observes(def, n->attrs[i].name))
            ce_enqueue_cb(p, n, def, "ac", jv_str(js_strz(n->attrs[i].name)), JS_NULL, jv_str(js_strz(n->attrs[i].value)));
    if (is_connected(p, n)) ce_enqueue_cb(p, n, def, "cc", JS_UNDEF, JS_UNDEF, JS_UNDEF);
}

static int ce_running;
static void ce_flush_now(void) {
    if (ce_running || js_pending()) return;
    js_page_t *p = cur_page();
    if (!p || !p->realm) { js_ce_pending = 0; return; }
    ce_running = 1;
    jsobj *q = ce_hidden(p, CE_QUEUE, true);
    for (int guard = 0; q->alen && guard < 100000; guard++) {
        jsv it = q->arr[0];
        memmove(q->arr, q->arr + 1, sizeof(jsv) * (q->alen - 1));
        q->alen--;
        if (!jv_isobj(it)) continue;
        js_push_root(it);
        jsobj *a = jv_o(it);
        jsv w = a->arr[0], fn = a->arr[1];
        node_t *n = node_of(w);
        if (fn == JS_NULL) { if (n) ce_upgrade(p, n, a->arr[2]); }
        else {
            int na = a->arr[2] == JS_UNDEF ? 0 : 3;
            jsv r = js_call(fn, w, na, a->arr + 2);
            if (r == JS_EXC) js_report_exception();
        }
        js_pop_roots(1);
    }
    js_ce_pending = 0;
    ce_running = 0;
}

/* o construtor de HTMLElement e das interfaces de elemento: só vale pelo super() de um custom element definido */
NATIVE(html_ctor) {
    UNUSED_ARGS;
    js_page_t *p = cur_page();
    if (!(flags & NF_NEW) || !p || !p->doc) return js_throw_err(E_TYPE, "Construtor ilegal");
    jsv nt = J.newtarget;
    jsv def = ce_def_by_ctor(p, nt);
    if (!jv_isobj(def)) return js_throw_err(E_TYPE, "Construtor ilegal");
    jsobj *proto = jv_o(thisv)->proto;
    jsobj *stk = jv_o(js_getn(def, "stack"));
    if (!stk->alen) {   /* new MeuElemento(): elemento novo, já customizado */
        jsv ln = js_getn(def, "localName"), nm = js_getn(def, "name");
        node_t *n = new_elem(p->doc, jv_s(ln)->d, (int)jv_s(ln)->len);
        if (!n) return js_throw_err(E_RANGE, "sem memória");
        if (strcmp(jv_s(ln)->d, jv_s(nm)->d)) set_attr(p, n, "is", jv_s(nm)->d, (int)jv_s(nm)->len);
        jsobj *w = wrap(p, n);
        if (!w) return js_throw_err(E_RANGE, "sem memória");
        if (proto) w->proto = proto;
        js_defprop(w, js_intern(CE_DEF, -1), def, PF_NOENUM);
        n->ce_state = 1;
        return jv_obj(w);
    }
    jsv top = stk->arr[stk->alen - 1];
    if (!jv_isobj(top)) return js_throw_err(E_TYPE, "O custom element já foi construído");   /* marcador "already constructed" */
    if (proto) jv_o(top)->proto = proto;
    stk->arr[stk->alen - 1] = JS_NULL;
    return top;
}

NATIVE(ce_method) {
    UNUSED_ARGS;
    js_page_t *p = cur_page();
    if (!p || !p->realm) return JS_UNDEF;
    int m = self->u.nat.magic;
    if (m == 0) {   /* define(name, ctor, options) */
        jsstr *name = js_tostr(ARG(0));
        if (!name) return JS_EXC;
        jsv ctor = ARG(1);
        if (!js_isctor(ctor)) return js_throw_err(E_TYPE, "customElements.define: o segundo argumento não é um construtor");
        if (!ce_valid_name(name->d)) return js_throw_dom("SyntaxError", "Nome de custom element inválido");
        if (jv_isobj(ce_def_by_name(p, name->d))) return js_throw_dom("NotSupportedError", "Este nome já foi definido");
        if (jv_isobj(ce_def_by_ctor(p, ctor))) return js_throw_dom("NotSupportedError", "Este construtor já foi usado numa definição");
        jsstr *local = name;
        if (jv_isobj(ARG(2))) {
            jsv ex = js_getn(ARG(2), "extends");
            TRYV(ex);
            if (ex != JS_UNDEF) {
                jsstr *es = js_tostr(ex);
                if (!es) return JS_EXC;
                if (ce_valid_name(es->d)) return js_throw_dom("NotSupportedError", "extends não pode ser um custom element");
                if (tag_lookup(es->d) == T_UNKNOWN) return js_throw_dom("NotSupportedError", "extends: elemento HTML desconhecido");
                local = es;
            }
        }
        jsv proto = js_getk(ctor, A[A_prototype]);
        TRYV(proto);
        if (!jv_isobj(proto)) return js_throw_err(E_TYPE, "customElements.define: prototype não é um objeto");
        jsobj *def = js_newobj(NULL);
        js_push_root(jv_obj(def));
        js_defn(def, "ctor", ctor, 0);
        js_defn(def, "name", jv_str(name), 0);
        js_defn(def, "localName", jv_str(local), 0);
        static const char *cbn[] = {"connectedCallback", "cc", "disconnectedCallback", "dc", "adoptedCallback", "adc",
                                    "attributeChangedCallback", "ac"};
        for (int i = 0; i < 8; i += 2) {
            jsv f = js_getn(proto, cbn[i]);
            if (f == JS_EXC) { js_pop_roots(1); return JS_EXC; }
            if (f != JS_UNDEF && !js_iscallable(f)) { js_pop_roots(1); return js_throw_err(E_TYPE, "%s não é uma função", cbn[i]); }
            js_defn(def, cbn[i + 1], f, 0);
        }
        jsobj *oa = js_newarr(0);
        js_defn(def, "oa", jv_obj(oa), 0);
        if (js_iscallable(js_getn(jv_obj(def), "ac"))) {
            jsv lst = js_getn(ctor, "observedAttributes");
            if (lst == JS_EXC) { js_pop_roots(1); return JS_EXC; }
            if (lst != JS_UNDEF) {
                u32 len = js_lengthof(lst);
                for (u32 i = 0; i < len && i < 4096; i++) {
                    jsv v = js_getidx(lst, i);
                    jsstr *vs = v == JS_EXC ? NULL : js_tostr(v);
                    if (!vs) { js_pop_roots(1); return JS_EXC; }
                    js_arr_push(oa, jv_str(vs));
                }
            }
        }
        js_defn(def, "stack", jv_obj(js_newarr(0)), 0);
        js_defprop(ce_hidden(p, CE_DEFS, false), js_intern(name->d, -1), jv_obj(def), 0);
        ce_count++;
        /* elementos já no documento com esse nome: upgrade em ordem de documento */
        if (p->doc && p->doc->root) ce_walk(p, p->doc->root, ce_on_inserted);
        /* whenDefined */
        jsprop *wp = js_ownprop(ce_hidden(p, CE_WAIT, false), js_intern(name->d, -1));
        if (wp && jv_isobj(wp->v)) js_promise_resolve(jv_o(wp->v), ctor);
        js_pop_roots(1);
        return JS_UNDEF;
    }
    if (m == 1) {   /* get(name) */
        jsstr *name = js_tostr(ARG(0));
        if (!name) return JS_EXC;
        jsv def = ce_def_by_name(p, name->d);
        return jv_isobj(def) ? js_getn(def, "ctor") : JS_UNDEF;
    }
    if (m == 2) {   /* whenDefined(name) */
        jsstr *name = js_tostr(ARG(0));
        if (!name) return JS_EXC;
        jsobj *pr = js_promise_new();
        if (!ce_valid_name(name->d)) {
            jsv e = js_throw_dom("SyntaxError", "Nome de custom element inválido");
            (void)e;
            jsv ex = js_catch();
            js_promise_reject(pr, ex);
            return jv_obj(pr);
        }
        jsv def = ce_def_by_name(p, name->d);
        if (jv_isobj(def)) { js_promise_resolve(pr, js_getn(def, "ctor")); return jv_obj(pr); }
        jsobj *w = ce_hidden(p, CE_WAIT, false);
        jsprop *wp = js_ownprop(w, js_intern(name->d, -1));
        if (wp && jv_isobj(wp->v)) return wp->v;
        js_defprop(w, js_intern(name->d, -1), jv_obj(pr), 0);
        return jv_obj(pr);
    }
    if (m == 3) {   /* upgrade(root) */
        node_t *n = node_of(ARG(0));
        if (n) ce_walk(p, n, ce_on_inserted);
        return JS_UNDEF;
    }
    return JS_UNDEF;
}

/* :defined (HTML 4.16.3 / Selectors): falso só num custom element (nome válido ou is) ainda sem upgrade */
bool web_node_defined(node_t *n) {
    if (!n || n->type != N_ELEM || n->ns || n->ce_state == 1) return true;
    const char *is = node_attr(n, "is");
    if (is && *is) return !ce_valid_name(is);
    return !(n->name && ce_valid_name(n->name));
}

/* ============================================================ serialização */
static bool is_void_tag(int t) {
    return t == T_AREA || t == T_BASE || t == T_BR || t == T_COL || t == T_EMBED || t == T_HR || t == T_IMG || t == T_INPUT ||
           t == T_LINK || t == T_META || t == T_PARAM || t == T_SOURCE || t == T_TRACK || t == T_WBR;
}

static void esc(sbuf_t *sb, const char *s, int n, bool attr) {
    for (int i = 0; i < n; i++) {
        char c = s[i];
        if (c == '&') sb_puts(sb, "&amp;");
        else if (c == '<' && !attr) sb_puts(sb, "&lt;");
        else if (c == '>' && !attr) sb_puts(sb, "&gt;");
        else if (c == '"' && attr) sb_puts(sb, "&quot;");
        else sb_putc(sb, c);
    }
}

/* elementos de documento XML: o fragmento vira XML (mesmo namespace do pai, salvo <svg>) */
static void xml_adopt(node_t *n, const char *uri) {
    for (node_t *c = n->first; c; c = c->next) {
        if (c->type != N_ELEM) continue;
        if (c->ns == 1 && c->tag == T_SVG) continue;
        c->ns = 2;
        c->nsuri = uri;
        xml_adopt(c, uri);
    }
}

static void serialize(sbuf_t *sb, node_t *n, bool outer) {
    if (n->type == N_ELEM && n->ns == 2 && outer) { node_xml(n, sb); return; }   /* elemento de documento XML */
    if (n->type == N_TEXT) {
        bool raw = n->parent && n->parent->type == N_ELEM && (n->parent->tag == T_SCRIPT || n->parent->tag == T_STYLE);
        if (raw) sb_putn(sb, n->text, n->len); else esc(sb, n->text, n->len, false);
        return;
    }
    if (n->type == N_DOCTYPE) { sb_puts(sb, "<!DOCTYPE "); sb_puts(sb, n->name ? n->name : ""); sb_putc(sb, '>'); return; }   /* HTML 13.3 */
    if (n->type == N_COMMENT && n->name) { sb_puts(sb, "<?"); sb_puts(sb, n->name); sb_putc(sb, ' '); sb_putn(sb, n->text, n->len); sb_puts(sb, "?>"); return; }
    if (n->type == N_COMMENT) { sb_puts(sb, "<!--"); sb_putn(sb, n->text, n->len); sb_puts(sb, "-->"); return; }
    if (outer && n->type == N_ELEM) {
        sb_printf(sb, "<%s", n->name);
        for (int i = 0; i < n->nattrs; i++) {
            sb_printf(sb, " %s=\"", n->attrs[i].name);
            esc(sb, n->attrs[i].value, (int)strlen(n->attrs[i].value), true);
            sb_putc(sb, '"');
        }
        sb_putc(sb, '>');
        if (is_void_tag(n->tag)) return;
    }
    node_t *kids = n->type == N_ELEM && n->tag == T_TEMPLATE && n->tcontent ? n->tcontent->first : n->first;   /* HTML 13.3 */
    for (node_t *c = kids; c; c = c->next) serialize(sb, c, true);
    if (outer && n->type == N_ELEM) sb_printf(sb, "</%s>", n->name);
}

/* ============================================================ seletores (kernel/web/selector.c) */
static doc_t *doc_for(js_page_t *p, node_t *n);
static node_t *prev_el(node_t *n) { for (n = n->prev; n; n = n->prev) if (n->type == N_ELEM) return n; return NULL; }
static node_t *next_el(node_t *n) { for (n = n->next; n; n = n->next) if (n->type == N_ELEM) return n; return NULL; }

/* seletores compilados recentes: o mesmo texto se repete muito (laços, frameworks); NULL guardado = inválido */
#define SEL_CACHE 64
static struct { char *src; int len; sel_list *l; u32 use; } sel_cache[SEL_CACHE];
static u32 sel_clock;

static sel_list *sel_get(const char *src, int len, bool *invalid) {
    *invalid = false;
    for (int i = 0; i < SEL_CACHE; i++)
        if (sel_cache[i].src && sel_cache[i].len == len && !memcmp(sel_cache[i].src, src, (usize)len)) {
            sel_cache[i].use = ++sel_clock;
            *invalid = !sel_cache[i].l;
            return sel_cache[i].l;
        }
    sel_list *l = sel_parse(src, len);
    *invalid = !l;
    int v = 0;
    for (int i = 1; i < SEL_CACHE && sel_cache[v].src; i++) if (!sel_cache[i].src || sel_cache[i].use < sel_cache[v].use) v = i;
    char *cp = kmalloc((usize)len + 1);
    if (!cp) return l;   /* sem lugar no cache: o seletor fica sem dono (vaza); só acontece sem memória */
    memcpy(cp, src, (usize)len);
    cp[len] = 0;
    kfree(sel_cache[v].src);
    sel_free(sel_cache[v].l);
    sel_cache[v].src = cp;
    sel_cache[v].len = len;
    sel_cache[v].l = l;
    sel_cache[v].use = ++sel_clock;
    return l;
}

/* descendentes de root em ordem da árvore (root fora) que casam l */
static node_t *qs_walk(node_t *root, const sel_list *l, const sel_ctx *c, jsobj *all, js_page_t *p) {
    node_t *q = root->first;
    while (q) {
        if (q->type == N_ELEM) {
            if (sel_match(l, q, c)) {
                if (!all) return q;
                js_arr_push(all, jv_obj(wrap(p, q)));
            }
            if (q->first) { q = q->first; continue; }
        }
        while (q && q != root && !q->next) q = q->parent;
        if (!q || q == root) break;
        q = q->next;
    }
    return NULL;
}

/* contexto do casamento: :scope, quirks e :target (o elemento cujo id é o fragmento do URL do documento) */
static void sel_ctx_init(js_page_t *p, node_t *n, sel_ctx *c) {
    doc_t *d = doc_for(p, n);
    c->scope = n;
    c->quirks = sel_quirks(d);
    c->target = NULL;
    const char *h = d ? strchr(d->url, '#') : NULL;
    if (!h || !h[1] || !d->root) return;
    h++;
    node_t *q = d->root->first;
    while (q) {
        if (q->type == N_ELEM) {
            const char *id = node_attr(q, "id");
            if (id && !strcmp(id, h)) { c->target = q; return; }
            if (q->first) { q = q->first; continue; }
        }
        while (q && q != d->root && !q->next) q = q->parent;
        if (!q || q == d->root) break;
        q = q->next;
    }
}

static jsv query(js_page_t *p, node_t *root, jsv selv, bool all) {
    jsstr *s = js_tostr(selv);
    if (!s) return JS_EXC;
    bool bad;
    sel_list *l = sel_get(s->d, (int)s->len, &bad);
    if (!l) return js_throw_dom("SyntaxError", bad ? "seletor inválido" : "sem memória para o seletor");
    sel_ctx c;
    sel_ctx_init(p, root, &c);
    jsobj *a = all ? js_newarr(0) : NULL;
    node_t *f = qs_walk(root, l, &c, a, p);
    if (all && p->realm->p_nodelist) a->proto = p->realm->p_nodelist;
    return all ? jv_obj(a) : wrapv(p, f);
}

/* coleção interna (document.forms, form.elements...) por um seletor fixo e válido */
static jsv qs_fixed(js_page_t *p, node_t *root, const char *sel) {
    bool bad;
    sel_list *l = sel_get(sel, (int)strlen(sel), &bad);
    jsobj *a = js_newarr(0);
    if (l) { sel_ctx c = { .scope = root }; qs_walk(root, l, &c, a, p); }
    return jv_obj(a);
}

/* ============================================================ geometria */
static void page_navigate(js_page_t *p, const char *rel, bool replace);
typedef struct { int x0, y0, x1, y1; bool any; } rect_acc;

static void acc_add(rect_acc *r, int x, int y, int w, int h) {
    if (!r->any) { r->x0 = x; r->y0 = y; r->x1 = x + w; r->y1 = y + h; r->any = true; return; }
    if (x < r->x0) r->x0 = x;
    if (y < r->y0) r->y0 = y;
    if (x + w > r->x1) r->x1 = x + w;
    if (y + h > r->y1) r->y1 = y + h;
}

static bool is_desc(node_t *a, node_t *n) { for (; a; a = a->parent) if (a == n) return true; return false; }

/* ox/oy: translação (transform/translate) acumulada dos ancestrais */
static void box_rect(box_t *b, node_t *n, rect_acc *r, int depth, int ox, int oy) {
    if (!b || depth > 300) return;
    int dx, dy;
    box_translation(b, &dx, &dy);
    ox += dx; oy += dy;
    if (b->node == n) { acc_add(r, b->x + ox, b->y + oy, b->w, b->h); return; }
    if (b->kind == B_LINES) {
        for (int i = 0; i < b->nfrags; i++) {
            frag_t *f = &b->frags[i];
            if (f->atom) box_rect(f->atom, n, r, depth + 1, ox, oy);
            else if (f->node && is_desc(f->node, n)) acc_add(r, f->x + ox, f->y + oy, f->w, f->h);
        }
    }
    for (box_t *c = b->first; c; c = c->next) box_rect(c, n, r, depth + 1, ox, oy);
}

static void ensure_layout(js_page_t *p) {
    doc_t *d = p->doc;
    /* antes do primeiro layout (script durante a carga) vale a largura da página: o navegador calcula o estilo na hora */
    int w = d->layout_w > 0 ? d->layout_w : p->vw;
    if ((d->need_layout || d->need_style || !d->rootbox) && w > 0) doc_layout(d, w, d->vh ? d->vh : p->vh, d->zoom > 0 ? d->zoom : 1.0f);
}

static rect_acc node_rect(js_page_t *p, node_t *n) {
    rect_acc r = {0};
    ensure_layout(p);
    box_rect(p->doc->rootbox, n, &r, 0, 0, 0);
    return r;
}

static node_t *hit(box_t *b, int x, int y, int depth) {
    if (!b || depth > 300) return NULL;
    { int dx, dy; box_translation(b, &dx, &dy); x -= dx; y -= dy; }
    node_t *best = NULL;
    if (x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h && b->node) best = b->node;
    if (b->kind == B_LINES) {
        for (int i = 0; i < b->nfrags; i++) {
            frag_t *f = &b->frags[i];
            if (x < f->x || x >= f->x + f->w || y < f->y || y >= f->y + f->h) continue;
            if (f->atom) { node_t *r = hit(f->atom, x, y, depth + 1); if (r) best = r; }
            else if (f->node) best = f->node;
        }
    }
    for (box_t *c = b->first; c; c = c->next) {
        node_t *r = hit(c, x, y, depth + 1);
        if (r) best = r;
    }
    return best;
}

node_t *js_hit_node(doc_t *d, int x, int y) {
    if (!d || !d->rootbox) return d ? d->body : NULL;
    node_t *n = hit(d->rootbox, x, y, 0);
    /* texto e pseudo-elementos (::before/::after) não são alvos: vale o elemento dono */
    while (n && (n->type != N_ELEM || (n->name && n->name[0] == ':' && n->name[1] == ':'))) n = n->parent;
    return n ? n : d->body;
}

/* ============================================================ estilo inline */
static void camel_to_kebab(jsstr *k, char *out, int cap) {
    int j = 0;
    for (u32 i = 0; i < k->len && j < cap - 2; i++) {
        char c = k->d[i];
        if (c >= 'A' && c <= 'Z') { out[j++] = '-'; out[j++] = (char)(c + 32); }
        else out[j++] = c;
    }
    out[j] = 0;
    if (!strncmp(out, "webkit-", 7) || !strncmp(out, "moz-", 4) || !strncmp(out, "ms-", 3)) {
        memmove(out + 1, out, (usize)j + 1);
        out[0] = '-';
    }
    if (!strcmp(out, "css-float")) strcpy(out, "float");
}

/* procura "prop: valor" no atributo style; devolve início/fim do valor */
static bool style_find(const char *s, const char *prop, int *vs, int *ve, int *ds, int *de) {
    int i = 0, n = (int)strlen(s), pl = (int)strlen(prop);
    while (i < n) {
        int st = i;
        while (i < n && isspace((u8)s[i])) i++;
        int ns = i;
        while (i < n && s[i] != ':' && s[i] != ';') i++;
        int ne = i;
        while (ne > ns && isspace((u8)s[ne - 1])) ne--;
        if (i >= n || s[i] == ';') { i++; continue; }
        i++;
        int a = i;
        int paren = 0;
        while (i < n && (s[i] != ';' || paren)) { if (s[i] == '(') paren++; else if (s[i] == ')') paren--; i++; }
        int b = i;
        if (i < n) i++;
        while (a < b && isspace((u8)s[a])) a++;
        while (b > a && isspace((u8)s[b - 1])) b--;
        if (ne - ns == pl && !strncasecmp(s + ns, prop, (usize)pl)) { *vs = a; *ve = b; *ds = st; *de = i; return true; }
    }
    return false;
}

static bool memmem_ci(const char *s, int n, const char *w) {
    int wl = (int)strlen(w);
    for (int i = 0; i + wl <= n; i++) if (!strncasecmp(s + i, w, (usize)wl)) return true;
    return false;
}

static jsv style_get(node_t *n, const char *prop) {
    const char *s = node_attr(n, "style");
    int vs, ve, ds, de;
    if (!s || !style_find(s, prop, &vs, &ve, &ds, &de)) return jv_str(A[A_empty]);
    int e = ve;
    const char *imp = NULL;
    for (int i = vs; i + 9 < ve + 1; i++) if (s[i] == '!') { imp = s + i; break; }
    if (imp) { e = (int)(imp - s); while (e > vs && isspace((u8)s[e - 1])) e--; }
    if (e - vs > 5 && memmem_ci(s + vs, e - vs, "calc(")) {   /* calc() simplificado, como o valor especificado do CSSOM */
        char tb[1024];
        int tl = css_calc_spec(s + vs, e - vs, tb, sizeof tb);
        return jv_str(js_strn(tb, tl));
    }
    return jv_str(js_strn(s + vs, e - vs));
}

static void style_set(js_page_t *p, node_t *n, const char *prop, jsstr *val) {
    const char *s = node_attr(n, "style");
    sbuf_t sb = {0};
    int vs, ve, ds, de;
    if (s && style_find(s, prop, &vs, &ve, &ds, &de)) {
        sb_putn(&sb, s, ds);
        if (val->len) { sb_printf(&sb, "%s%s: ", ds && sb.p && sb.p[sb.len - 1] != ' ' ? " " : "", prop); sb_putn(&sb, val->d, (int)val->len); sb_puts(&sb, ";"); }
        sb_puts(&sb, s + de);
    } else {
        if (!val->len) return;
        if (s) {
            sb_puts(&sb, s);
            int l = (int)strlen(s);
            while (l > 0 && isspace((u8)s[l - 1])) l--;
            if (l > 0 && s[l - 1] != ';') sb_putc(&sb, ';');
            if (l > 0) sb_putc(&sb, ' ');
        }
        sb_printf(&sb, "%s: ", prop);
        sb_putn(&sb, val->d, (int)val->len);
        sb_putc(&sb, ';');
    }
    set_attr(p, n, "style", sb.p ? sb.p : "", sb.len);
    sb_free(&sb);
}

enum { LV_OP, LV_S, LV_NS, LV_ANY, LV_CACHE, LV_GEN, LV_N };
static bool is_live(jsobj *o);
static jsv dataset_get(jsobj *o, jsstr *k, bool *found);
static jsobj *live_items(jsobj *o);
static jsv live_get(jsobj *o, jsstr *k, bool *found);
#define WINPROPS_TAG jv_int(7)   /* u.host.extra do objeto WindowProperties (CL_DATASET) */
static jsobj *mkhost(js_page_t *p, int cls, jsobj *proto, node_t *n) {
    jsobj *o = js_newobj_cls(cls, proto);
    o->u.host.page = p;
    o->u.host.node = n;
    o->u.host.extra = JS_UNDEF;
    return o;
}

/* ============================================================ armazenamento local (em memória, por origem) */
typedef struct sitem { char *k, *v; struct sitem *next; } sitem_t;
typedef struct sarea { char origin[260]; sitem_t *items; int n; struct sarea *next; } sarea_t;
static sarea_t *areas;

static sarea_t *area_for(const char *origin) {
    for (sarea_t *a = areas; a; a = a->next) if (!strcmp(a->origin, origin)) return a;
    sarea_t *a = kcalloc(1, sizeof(sarea_t));
    if (!a) return NULL;
    strncpy(a->origin, origin, sizeof a->origin - 1);
    a->next = areas;
    areas = a;
    return a;
}

static sarea_t *storage_area(jsobj *o) {
    js_page_t *p = o->u.host.page;
    char key[300];
    snprintf(key, sizeof key, "%s%s", o->u.host.extra == JS_TRUE ? "sessao:" : "", p ? p->origin : "");
    return area_for(key);
}

static sitem_t *sfind(sarea_t *a, const char *k) {
    for (sitem_t *i = a->items; i; i = i->next) if (!strcmp(i->k, k)) return i;
    return NULL;
}

static void sset(sarea_t *a, const char *k, const char *v) {
    sitem_t *i = sfind(a, k);
    if (i) { kfree(i->v); i->v = strdup(v); return; }
    i = kcalloc(1, sizeof(sitem_t));
    if (!i) return;
    i->k = strdup(k);
    i->v = strdup(v);
    sitem_t **pp = &a->items;
    while (*pp) pp = &(*pp)->next;
    *pp = i;
    a->n++;
}

static void sdel(sarea_t *a, const char *k) {
    for (sitem_t **pp = &a->items; *pp; pp = &(*pp)->next) {
        if (!strcmp((*pp)->k, k)) {
            sitem_t *i = *pp;
            *pp = i->next;
            kfree(i->k); kfree(i->v); kfree(i);
            a->n--;
            return;
        }
    }
}

NATIVE(stor_op) {
    UNUSED_ARGS;
    if (!jv_iscls(thisv, CL_STORAGE)) return js_throw_err(E_TYPE, "Storage: objeto incompatível");
    sarea_t *a = storage_area(jv_o(thisv));
    if (!a) return JS_UNDEF;
    jsstr *k = NULL;
    int op = self->u.nat.magic;
    if (op <= 2) { k = js_tostr(ARG(0)); if (!k) return JS_EXC; }
    switch (op) {
    case 0: { sitem_t *i = sfind(a, k->d); return i ? jv_str(js_strz(i->v)) : JS_NULL; }
    case 1: { jsstr *v = js_tostr(ARG(1)); if (!v) return JS_EXC; sset(a, k->d, v->d); return JS_UNDEF; }
    case 2: sdel(a, k->d); return JS_UNDEF;
    case 3: while (a->items) sdel(a, a->items->k); return JS_UNDEF;
    case 4: {
        double idx = js_tointeger(ARG(0));
        int n = 0;
        for (sitem_t *i = a->items; i; i = i->next, n++) if (n == (int)idx) return jv_str(js_strz(i->k));
        return JS_NULL;
    }
    }
    return JS_UNDEF;
}

/* ============================================================ eventos */
enum { LF_CAPTURE = 1, LF_ONCE = 2, LF_PROP = 4, LF_ATTR = 8 };

static jsobj *listeners_of(js_page_t *p, jsv target, bool create) {
    if (jv_iscls(target, CL_NODE)) {
        jsobj *o = jv_o(target);
        if (o->u.host.extra == JS_UNDEF) { if (!create) return NULL; o->u.host.extra = jv_obj(js_newarr(0)); }
        return jv_o(o->u.host.extra);
    }
    if (jv_isobj(target) && target != jv_obj(p->realm->global)) {
        /* EventTarget criado pelo script (new EventTarget, subclasses) ou objeto de plataforma: lista própria */
        jsstr *k = js_intern("\001etl", -1);
        jsprop *pr = js_ownprop(jv_o(target), k);
        if (pr && jv_isobj(pr->v)) return jv_o(pr->v);
        if (!create) return NULL;
        jsobj *l = js_newarr(0);
        js_defprop(jv_o(target), k, jv_obj(l), PF_NOENUM);
        return l;
    }
    if (!p->winlist && create) p->winlist = js_newarr(0);
    return p->winlist;
}

static void add_listener(jsobj *l, jsstr *type, jsv fn, int fl) {
    for (u32 i = 0; i + 3 < l->alen + 1 && i < l->alen; i += 4)
        if (js_str_eq(jv_s(l->arr[i]), type) && l->arr[i + 1] == fn && ((int)jv_n(l->arr[i + 2]) & LF_CAPTURE) == (fl & LF_CAPTURE)) return;
    js_arr_push(l, jv_str(type));
    js_arr_push(l, fn);
    js_arr_push(l, jv_int(fl));
    js_arr_push(l, JS_UNDEF);
}

static void remove_listener(jsobj *l, jsstr *type, jsv fn, int capflag) {
    for (u32 i = 0; i < l->alen; i += 4) {
        if (js_str_eq(jv_s(l->arr[i]), type) && l->arr[i + 1] == fn && ((int)jv_n(l->arr[i + 2]) & (LF_CAPTURE | LF_PROP)) == capflag) {
            memmove(l->arr + i, l->arr + i + 4, sizeof(jsv) * (l->alen - i - 4));
            l->alen -= 4;
            return;
        }
    }
}

static void set_prop_handler(js_page_t *p, jsv target, jsstr *type, jsv fn) {
    jsobj *l = listeners_of(p, target, true);
    for (u32 i = 0; i < l->alen; i += 4) {
        if (((int)jv_n(l->arr[i + 2]) & LF_PROP) && js_str_eq(jv_s(l->arr[i]), type)) {
            if (js_iscallable(fn)) l->arr[i + 1] = fn;
            else { memmove(l->arr + i, l->arr + i + 4, sizeof(jsv) * (l->alen - i - 4)); l->alen -= 4; }
            return;
        }
    }
    if (js_iscallable(fn)) add_listener(l, type, fn, LF_PROP);
}

static jsv get_prop_handler(js_page_t *p, jsv target, jsstr *type) {
    jsobj *l = listeners_of(p, target, false);
    if (!l) return JS_NULL;
    for (u32 i = 0; i < l->alen; i += 4)
        if (((int)jv_n(l->arr[i + 2]) & LF_PROP) && js_str_eq(jv_s(l->arr[i]), type)) return l->arr[i + 1];
    return JS_NULL;
}

static bool ev_flag(jsobj *ev, const char *name) {
    jsprop *pr = js_ownprop(ev, js_intern(name, -1));
    return pr && js_truthy(pr->v);
}

/* compila (com cache) o atributo on<tipo> de um elemento */
static jsv attr_handler(js_page_t *p, node_t *n, jsstr *type) {
    char an[48];
    snprintf(an, sizeof an, "on%s", type->d);
    const char *code = node_attr(n, an);
    if (!code || sb_denies(p, JS_SB_SCRIPTS)) return JS_UNDEF;
    jsobj *w = wrap(p, n);
    jsobj *l = listeners_of(p, jv_obj(w), true);
    for (u32 i = 0; i < l->alen; i += 4) {
        if (((int)jv_n(l->arr[i + 2]) & LF_ATTR) && js_str_eq(jv_s(l->arr[i]), type)) {
            jsstr *src = jv_isstr(l->arr[i + 3]) ? jv_s(l->arr[i + 3]) : NULL;
            if (src && !strcmp(src->d, code)) return l->arr[i + 1];
            memmove(l->arr + i, l->arr + i + 4, sizeof(jsv) * (l->alen - i - 4));
            l->alen -= 4;
            break;
        }
    }
    sbuf_t sb = {0};
    sb_puts(&sb, "(function(event){\n");
    sb_puts(&sb, code);
    sb_puts(&sb, "\n})");
    jsstr *err = NULL;
    jsrealm *saved_realm = J.realm;
    J.realm = p->realm;   /* o atributo pertence à janela do elemento */
    jsscript *s = js_parse(sb.p, sb.len, an, 0, &err);
    sb_free(&sb);
    if (s) s->realm = p->realm;
    if (!s) {
        J.realm = saved_realm;
        char b[300];
        snprintf(b, sizeof b, "SyntaxError no atributo %s: %s", an, err ? err->d : "?");
        js_console_log(3, b);
        p->errors++;
        return JS_UNDEF;
    }
    jsv f = js_run_script(s);
    J.realm = saved_realm;
    if (f == JS_EXC) { js_report_exception(); return JS_UNDEF; }
    js_arr_push(l, jv_str(type));
    js_arr_push(l, f);
    js_arr_push(l, jv_int(LF_ATTR));
    js_arr_push(l, jv_str(js_strz(code)));
    return f;
}

static void call_handler(jsv fn, jsv thisv, jsobj *ev, bool retfalse_prevents) {
    jsv a[1] = {jv_obj(ev)};
    jsv r;
    J.interrupted = false;
    js_set_budget(JS_TASK_MS);
    if (js_iscallable(fn)) r = js_call(fn, thisv, 1, a);
    else if (jv_isobj(fn)) {
        jsv he = js_getk(fn, A[A_handleEvent]);
        r = he == JS_EXC ? JS_EXC : js_iscallable(he) ? js_call(he, fn, 1, a) : JS_UNDEF;
    } else return;
    if (r == JS_EXC) js_report_exception();
    else if (r == JS_FALSE && retfalse_prevents) js_defprop(ev, js_intern("defaultPrevented", -1), JS_TRUE, 0);
}

static void invoke_at(js_page_t *p, jsv target, node_t *n, jsobj *ev, jsstr *type, int phase) {
    /* phase: 1 captura, 2 alvo, 3 borbulha */
    js_defprop(ev, js_intern("currentTarget", -1), target, 0);
    js_defprop(ev, js_intern("eventPhase", -1), jv_int(phase), 0);
    if (phase != 1) {
        if (n) attr_handler(p, n, type);
        else if (target == jv_obj(p->realm->global)) {
            /* window.on<tipo> como propriedade do objeto global */
            char an[48];
            snprintf(an, sizeof an, "on%s", type->d);
            jsprop *pr = js_ownprop(p->realm->global, js_intern(an, -1));
            if (pr && js_iscallable(pr->v) && !strcmp(type->d, "error") && ev->proto == p->realm->p_evi[12]) {
                /* HTML 8.1.8.1: OnErrorEventHandler recebe (message, source, lineno, colno, error); true cancela */
                jsv a[5] = {js_getn(jv_obj(ev), "message"), js_getn(jv_obj(ev), "filename"), js_getn(jv_obj(ev), "lineno"),
                            js_getn(jv_obj(ev), "colno"), js_getn(jv_obj(ev), "error")};
                J.interrupted = false;
                js_set_budget(JS_TASK_MS);
                jsv rv = js_call(pr->v, target, 5, a);
                if (rv == JS_EXC) js_report_exception();
                else if (rv == JS_TRUE) js_defprop(ev, js_intern("defaultPrevented", -1), JS_TRUE, 0);
            } else if (pr && js_iscallable(pr->v)) call_handler(pr->v, target, ev, true);
            if (!strcmp(type->d, "load") && p->doc->body) {
                const char *code = node_attr(p->doc->body, "onload");
                if (code) { jsv f = attr_handler(p, p->doc->body, type); if (f != JS_UNDEF) call_handler(f, target, ev, true); }
            }
        }
    }
    jsobj *l = listeners_of(p, target, false);
    if (!l || !l->alen) return;
    /* copia, pois os tratadores podem alterar a lista */
    jsobj *copy = js_arr_from(l->arr, (int)l->alen);
    for (u32 i = 0; i < copy->alen; i += 4) {
        if (!js_str_eq(jv_s(copy->arr[i]), type)) continue;
        int fl = (int)jv_n(copy->arr[i + 2]);
        bool cap = fl & LF_CAPTURE;
        if ((phase == 1 && !cap) || (phase == 3 && cap)) continue;
        jsv fn = copy->arr[i + 1];
        if (fl & LF_ONCE) remove_listener(l, type, fn, fl & LF_CAPTURE);
        call_handler(fn, target, ev, (fl & (LF_PROP | LF_ATTR)) != 0);
        if (ev_flag(ev, "\x01stopimm")) break;
    }
}

static jsobj *new_event(js_page_t *p, jsstr *type, bool bubbles) {
    jsobj *ev = js_newobj(p->realm->p_event);
    js_defprop(ev, A[A_type], jv_str(type), 0);
    js_defprop(ev, js_intern("bubbles", -1), jv_bool(bubbles), 0);
    js_defprop(ev, js_intern("cancelable", -1), JS_TRUE, 0);
    js_defprop(ev, js_intern("defaultPrevented", -1), JS_FALSE, 0);
    js_defprop(ev, js_intern("timeStamp", -1), jv_num((double)(timer_ticks() - p->t0)), 0);
    js_defprop(ev, js_intern("isTrusted", -1), JS_TRUE, 0);
    return ev;
}

/* despacha ev em target (nó, ou NULL = window); devolve true se preventDefault */
static bool dispatch(js_page_t *p, node_t *target, jsobj *ev) {
    jsprop *tp = js_ownprop(ev, A[A_type]);
    if (!tp || !jv_isstr(tp->v)) return false;
    jsstr *type = jv_s(tp->v);
    bool bubbles = ev_flag(ev, "bubbles");
    jsv win = jv_obj(p->realm->global);
    node_t *path[512];
    int n = 0;
    for (node_t *x = target; x && n < 512; x = composed_parent(x)) path[n++] = x;   /* os eventos de UI são composed */
    js_defprop(ev, A[A_target], target ? jv_obj(wrap(p, target)) : win, 0);
    jsobj *cp = js_newarr(0);
    js_defprop(ev, js_intern("\x01path", -1), jv_obj(cp), PF_NOENUM);
    for (int i = 0; i < n; i++) js_arr_push(cp, jv_obj(wrap(p, path[i])));
    js_arr_push(cp, win);
    js_defprop(ev, js_intern("\x01disp", -1), JS_TRUE, PF_NOENUM);
    invoke_at(p, win, NULL, ev, type, 1);
    for (int i = n - 1; i >= 1 && !ev_flag(ev, "\x01stop"); i--) invoke_at(p, jv_obj(wrap(p, path[i])), path[i], ev, type, 1);
    if (!ev_flag(ev, "\x01stop")) {
        if (target) invoke_at(p, jv_obj(wrap(p, target)), target, ev, type, 2);
        else invoke_at(p, win, NULL, ev, type, 2);
    }
    if (bubbles && target) {
        for (int i = 1; i < n && !ev_flag(ev, "\x01stop"); i++) invoke_at(p, jv_obj(wrap(p, path[i])), path[i], ev, type, 3);
        if (!ev_flag(ev, "\x01stop")) invoke_at(p, win, NULL, ev, type, 3);
    }
    js_defprop(ev, js_intern("\x01disp", -1), JS_FALSE, PF_NOENUM);
    js_defprop(ev, js_intern("currentTarget", -1), JS_NULL, 0);
    js_defprop(ev, js_intern("eventPhase", -1), jv_int(0), 0);
    bool prevented = ev_flag(ev, "defaultPrevented");
    if (!prevented && target) js_dom2_after_dispatch(jv_obj(wrap(p, target)), target, type, ev);   /* popovertarget, light dismiss */
    return prevented;
}

NATIVE(ev_method) {
    UNUSED_ARGS;
    if (!jv_isobj(thisv)) return JS_UNDEF;
    jsobj *ev = jv_o(thisv);
    switch (self->u.nat.magic) {
    case 0: if (ev_flag(ev, "cancelable")) js_defprop(ev, js_intern("defaultPrevented", -1), JS_TRUE, 0); break;
    case 2: js_defprop(ev, js_intern("\x01stopimm", -1), JS_TRUE, PF_NOENUM); /* fallthrough */
    case 1: js_defprop(ev, js_intern("\x01stop", -1), JS_TRUE, PF_NOENUM); js_defprop(ev, js_intern("cancelBubble", -1), JS_TRUE, 0); break;
    case 3: {   /* initEvent(type, bubbles, cancelable) (DOM 2.2, legado): nada durante o despacho */
        if (ev_flag(ev, "\x01disp")) break;
        jsstr *t = js_tostr(ARG(0));
        if (!t) return JS_EXC;
        js_defprop(ev, A[A_type], jv_str(t), 0);
        js_defprop(ev, js_intern("bubbles", -1), jv_bool(js_truthy(ARG(1))), 0);
        js_defprop(ev, js_intern("cancelable", -1), jv_bool(js_truthy(ARG(2))), 0);
        js_defprop(ev, js_intern("defaultPrevented", -1), JS_FALSE, 0);
        js_defprop(ev, js_intern("\x01stop", -1), JS_FALSE, PF_NOENUM);
        js_defprop(ev, js_intern("\x01stopimm", -1), JS_FALSE, PF_NOENUM);
        js_defprop(ev, js_intern("cancelBubble", -1), JS_FALSE, 0);
        js_defprop(ev, A[A_target], JS_NULL, 0);
        break;
    }
    case 4: {   /* composedPath(): o caminho do despacho em curso; vazio fora dele */
        jsprop *pp = js_ownprop(ev, js_intern("\x01path", -1));
        if (pp && jv_isobj(pp->v) && ev_flag(ev, "\x01disp")) return jv_obj(js_arr_from(jv_o(pp->v)->arr, (int)jv_o(pp->v)->alen));
        return jv_obj(js_newarr(0));
    }
    }
    return JS_UNDEF;
}

/* initUIEvent, initMouseEvent e initKeyboardEvent (UI Events, apêndice "legacy"): os argumentos na ordem da IDL */
NATIVE(ev_initlegacy) {
    UNUSED_ARGS;
    if (!jv_isobj(thisv)) return JS_UNDEF;
    jsobj *ev = jv_o(thisv);
    if (ev_flag(ev, "\x01disp")) return JS_UNDEF;
    static const char *const ui[] = {"view", "detail", NULL};
    static const char *const mouse[] = {"view", "detail", "screenX", "screenY", "clientX", "clientY", "ctrlKey", "altKey",
                                        "shiftKey", "metaKey", "button", "relatedTarget", NULL};
    static const char *const key[] = {"view", "key", "location", "ctrlKey", "altKey", "shiftKey", "metaKey", NULL};
    const char *const *names = self->u.nat.magic == 1 ? mouse : self->u.nat.magic == 2 ? key : ui;
    jsstr *t = js_tostr(ARG(0));
    if (!t) return JS_EXC;
    js_defprop(ev, A[A_type], jv_str(t), 0);
    js_defprop(ev, js_intern("bubbles", -1), jv_bool(js_truthy(ARG(1))), 0);
    js_defprop(ev, js_intern("cancelable", -1), jv_bool(js_truthy(ARG(2))), 0);
    js_defprop(ev, js_intern("defaultPrevented", -1), JS_FALSE, 0);
    for (int i = 0; names[i]; i++) {
        jsv v = 3 + i < argc ? argv[3 + i] : JS_UNDEF;
        const char *n = names[i];
        if (!strcmp(n, "view") || !strcmp(n, "relatedTarget")) v = jv_isobj(v) ? v : JS_NULL;
        else if (!strcmp(n, "key")) { jsstr *k = v == JS_UNDEF ? A[A_empty] : js_tostr(v); if (!k) return JS_EXC; v = jv_str(k); }
        else if (n[strlen(n) - 1] == 'y' && strstr(n, "Key")) v = jv_bool(js_truthy(v));
        else { double d = v == JS_UNDEF ? 0 : js_tonum(v); v = jv_num(d != d ? 0 : (double)(long long)d); }
        js_defn(ev, n, v, 0);
    }
    if (self->u.nat.magic == 1) {
        jsv cx = js_getn(jv_obj(ev), "clientX"), cy = js_getn(jv_obj(ev), "clientY");
        js_defn(ev, "pageX", cx, 0); js_defn(ev, "pageY", cy, 0);
        js_defn(ev, "x", cx, 0); js_defn(ev, "y", cy, 0);
        js_defn(ev, "offsetX", cx, 0); js_defn(ev, "offsetY", cy, 0);
    }
    return JS_UNDEF;
}

/* Event e as interfaces derivadas (DOM 2.2, UI Events, HTML, CSSOM...): nome, pai na tabela e os membros do
   dicionário de inicialização com o tipo (b booleano, n número, s texto, o objeto ou null, u qualquer valor, a vetor) */
static const struct { const char *name; int parent; const char *members; } ev_ifaces[] = {
    /* 0 */ {"Event", -1, "bbubbles bcancelable bcomposed"},
    /* 1 */ {"CustomEvent", 0, "udetail"},
    /* 2 */ {"UIEvent", 0, "oview ndetail nwhich"},
    /* 3 */ {"MouseEvent", 2, "nscreenX nscreenY nclientX nclientY bctrlKey bshiftKey baltKey bmetaKey nbutton nbuttons "
                             "orelatedTarget nmovementX nmovementY"},
    /* 4 */ {"WheelEvent", 3, "ndeltaX ndeltaY ndeltaZ ndeltaMode"},
    /* 5 */ {"PointerEvent", 3, "npointerId nwidth nheight npressure ntangentialPressure ntiltX ntiltY ntwist "
                               "naltitudeAngle nazimuthAngle spointerType bisPrimary"},
    /* 6 */ {"DragEvent", 3, "odataTransfer"},
    /* 7 */ {"KeyboardEvent", 2, "skey scode nlocation bctrlKey bshiftKey baltKey bmetaKey brepeat bisComposing ncharCode nkeyCode"},
    /* 8 */ {"FocusEvent", 2, "orelatedTarget"},
    /* 9 */ {"InputEvent", 2, "odata bisComposing sinputType odataTransfer"},
    /* 10 */ {"CompositionEvent", 2, "sdata"},
    /* 11 */ {"TouchEvent", 2, "atouches atargetTouches achangedTouches bctrlKey bshiftKey baltKey bmetaKey"},
    /* 12 */ {"ErrorEvent", 0, "smessage sfilename nlineno ncolno uerror"},
    /* 13 */ {"PromiseRejectionEvent", 0, "upromise ureason"},
    /* 14 */ {"HashChangeEvent", 0, "soldURL snewURL"},
    /* 15 */ {"PopStateEvent", 0, "ostate bhasUAVisualTransition"},
    /* 16 */ {"PageTransitionEvent", 0, "bpersisted"},
    /* 17 */ {"StorageEvent", 0, "okey ooldValue onewValue surl ostorageArea"},
    /* 18 */ {"CloseEvent", 0, "bwasClean ncode sreason"},
    /* 19 */ {"SubmitEvent", 0, "osubmitter"},
    /* 20 */ {"FormDataEvent", 0, "oformData"},
    /* 21 */ {"AnimationEvent", 0, "sanimationName nelapsedTime spseudoElement"},
    /* 22 */ {"TransitionEvent", 0, "spropertyName nelapsedTime spseudoElement"},
    /* 23 */ {"ClipboardEvent", 0, "oclipboardData"},
    /* 24 */ {"BeforeUnloadEvent", 0, ""},
    /* 25 */ {"ToggleEvent", 0, "soldState snewState"},
    /* 26 */ {"MediaQueryListEvent", 0, "smedia bmatches"},
    /* 27 */ {"SecurityPolicyViolationEvent", 0, "sdocumentURI sreferrer sblockedURI sviolatedDirective "
                                                  "seffectiveDirective soriginalPolicy ssourceFile ssample sdisposition "
                                                  "nstatusCode nlineNumber ncolumnNumber"},
    /* 28 */ {"MessageEvent", 0, "udata sorigin slastEventId osource aports"},
};
#define EVI_COUNT ((int)ARRAY_LEN(ev_ifaces))

/* aplica os membros do dicionário de idx e dos pais; sem init, só os valores padrão */
static bool ev_init_members(jsobj *ev, int idx, jsv init) {
    for (int k = idx; k >= 0; k = ev_ifaces[k].parent) {
        for (const char *m = ev_ifaces[k].members; *m;) {
            char kind = *m++;
            char name[40];
            int nl = 0;
            while (*m && *m != ' ' && nl < 39) name[nl++] = *m++;
            name[nl] = 0;
            while (*m == ' ') m++;
            jsstr *key = js_intern(name, -1);
            if (k == idx || !js_ownprop(ev, key) || jv_isobj(init)) {
                jsv v = JS_UNDEF;
                if (jv_isobj(init)) { v = js_getk(init, key); if (v == JS_EXC) return false; }
                jsv out;
                switch (kind) {
                case 'b': out = jv_bool(v != JS_UNDEF && js_truthy(v)); break;
                case 'n': {
                    double d = v == JS_UNDEF ? (!strcmp(name, "width") || !strcmp(name, "height") ? 1 : 0) : js_tonum(v);
                    if (js_pending()) return false;
                    out = jv_num(d);
                    break;
                }
                case 's': {
                    if (v == JS_UNDEF) { out = jv_str(A[A_empty]); break; }
                    jsstr *t = js_tostr(v);
                    if (!t) return false;
                    out = jv_str(t);
                    break;
                }
                case 'a': out = v == JS_UNDEF ? jv_obj(js_newarr(0)) : v; break;
                case 'o': out = v == JS_UNDEF ? JS_NULL : v; break;
                default: out = v; break;
                }
                if (kind == 'u' && !strcmp(name, "detail") && v == JS_UNDEF) out = JS_NULL;
                js_defprop(ev, key, out, 0);
            }
        }
    }
    /* atributos derivados do MouseEvent (CSSOM View 11) */
    bool mouse = false;
    for (int k = idx; k >= 0; k = ev_ifaces[k].parent) if (k == 3) mouse = true;
    if (mouse) {
        jsv cx = js_getn(jv_obj(ev), "clientX"), cy = js_getn(jv_obj(ev), "clientY");
        js_defn(ev, "pageX", cx, 0); js_defn(ev, "pageY", cy, 0);
        js_defn(ev, "x", cx, 0); js_defn(ev, "y", cy, 0);
        js_defn(ev, "offsetX", cx, 0); js_defn(ev, "offsetY", cy, 0);
    }
    return true;
}

/* evento confiável criado pelo motor já com o protótipo e os valores padrão da interface */
static void ev_set_iface(js_page_t *p, jsobj *ev, int idx) {
    if (idx < 0 || idx >= EVI_COUNT || !p->realm->p_evi[idx]) return;
    ev->proto = p->realm->p_evi[idx];
    bool c = ev_flag(ev, "cancelable"), b = ev_flag(ev, "bubbles");
    ev_init_members(ev, idx, JS_UNDEF);
    js_defprop(ev, js_intern("bubbles", -1), jv_bool(b), 0);
    js_defprop(ev, js_intern("cancelable", -1), jv_bool(c), 0);
    js_defprop(ev, js_intern("composed", -1), JS_TRUE, 0);
    js_defprop(ev, js_intern("view", -1), jv_obj(p->realm->global), 0);
}

NATIVE(ev_ctor) {
    UNUSED_ARGS;
    int idx = self->u.nat.magic;
    if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "O construtor %s precisa de 'new'", ev_ifaces[idx].name);
    if (idx == 24) return js_throw_err(E_TYPE, "Construtor ilegal");
    js_page_t *p = cur_page();
    if (!p) return JS_UNDEF;
    if (argc < 1) return js_throw_err(E_TYPE, "%s: falta o argumento type", ev_ifaces[idx].name);
    jsstr *type = js_tostr(ARG(0));
    if (!type) return JS_EXC;
    jsv opts = ARG(1);
    if (opts != JS_UNDEF && opts != JS_NULL && !jv_isobj(opts)) return js_throw_err(E_TYPE, "%s: o segundo argumento não é um dicionário", ev_ifaces[idx].name);
    jsobj *ev = new_event(p, type, false);
    js_push_root(jv_obj(ev));
    bool ok = ev_init_members(ev, idx, opts);
    js_pop_roots(1);
    if (!ok) return JS_EXC;
    js_defprop(ev, js_intern("isTrusted", -1), JS_FALSE, 0);
    js_defprop(ev, js_intern("eventPhase", -1), jv_int(0), 0);
    js_defprop(ev, js_intern("currentTarget", -1), JS_NULL, 0);
    js_defprop(ev, A[A_target], JS_NULL, 0);
    if (jv_isobj(thisv)) ev->proto = jv_o(thisv)->proto;
    return jv_obj(ev);
}

NATIVE(et_ctor) {
    UNUSED_ARGS;
    if (!(flags & NF_NEW) || !jv_isobj(thisv)) return js_throw_err(E_TYPE, "O construtor EventTarget precisa de 'new'");
    js_defprop(jv_o(thisv), js_intern("\001etl", -1), jv_obj(js_newarr(0)), PF_NOENUM);
    return thisv;
}

/* HTMLCollection.item(i) (DOM 4.2.10.2): o i-ésimo ou null */
NATIVE(hcoll_item) {
    UNUSED_ARGS;
    if (!jv_isobj(thisv)) return JS_NULL;
    double d = js_tonum(ARG(0));
    if (js_pending()) return JS_EXC;
    u32 i = (u32)(i64)d;   /* "unsigned long": módulo 2^32 */
    jsobj *a = jv_o(thisv);
    if (is_live(a)) a = live_items(a);
    return i < a->alen && a->arr[i] != JS_HOLE ? a->arr[i] : JS_NULL;
}

/* HTMLCollection.namedItem (DOM 4.2.10.2): o primeiro com aquele id, ou name (só nos do espaço HTML) */
NATIVE(hcoll_named) {
    UNUSED_ARGS;
    jsstr *k = js_tostr(ARG(0));
    if (!k) return JS_EXC;
    if (!jv_isobj(thisv) || !k->len) return JS_NULL;
    jsobj *a = jv_o(thisv);
    if (is_live(a)) a = live_items(a);
    for (u32 i = 0; a->cls == CL_ARRAY && i < a->alen; i++) {
        node_t *n = node_of(a->arr[i]);
        if (!n) continue;
        const char *id = node_attr(n, "id"), *nm = node_attr(n, "name");
        if ((id && !strcmp(id, k->d)) || (nm && !strcmp(nm, k->d))) return a->arr[i];
    }
    return JS_NULL;
}

/* CustomEvent.initCustomEvent(type, bubbles, cancelable, detail) (DOM 2.4, legado) */
NATIVE(ev_initcustom) {
    UNUSED_ARGS;
    if (!jv_isobj(thisv)) return JS_UNDEF;
    jsstr *t = js_tostr(ARG(0));
    if (!t) return JS_EXC;
    jsobj *ev = jv_o(thisv);
    js_defprop(ev, A[A_type], jv_str(t), 0);
    js_defprop(ev, js_intern("bubbles", -1), jv_bool(js_truthy(ARG(1))), 0);
    js_defprop(ev, js_intern("cancelable", -1), jv_bool(js_truthy(ARG(2))), 0);
    js_defprop(ev, A[A_detail], argc > 3 ? ARG(3) : JS_NULL, 0);
    return JS_UNDEF;
}

/* DOMRectReadOnly / DOMRect (Geometry Interfaces 1, 4): x, y, width, height e os lados derivados */
static void rect_fill(jsobj *o, double x, double y, double w, double h) {
    js_defn(o, "x", jv_num(x), 0);
    js_defn(o, "y", jv_num(y), 0);
    js_defn(o, "width", jv_num(w), 0);
    js_defn(o, "height", jv_num(h), 0);
    js_defn(o, "top", jv_num(h < 0 ? y + h : y), 0);
    js_defn(o, "bottom", jv_num(h < 0 ? y : y + h), 0);
    js_defn(o, "left", jv_num(w < 0 ? x + w : x), 0);
    js_defn(o, "right", jv_num(w < 0 ? x : x + w), 0);
}

static bool num_args(int argc, jsv *argv, double *out, int n, const double *defs) {
    for (int i = 0; i < n; i++) {
        out[i] = defs[i];
        if (i < argc && argv[i] != JS_UNDEF) { out[i] = js_tonum(argv[i]); if (js_pending()) return false; }
    }
    return true;
}

static bool dict_nums(jsv d, const char *const *names, double *out, int n, const double *defs) {
    for (int i = 0; i < n; i++) {
        out[i] = defs[i];
        if (!jv_isobj(d)) continue;
        jsv v = js_getn(d, names[i]);
        if (v == JS_EXC) return false;
        if (v != JS_UNDEF) { out[i] = js_tonum(v); if (js_pending()) return false; }
    }
    return true;
}

/* magia: bit 0 = mutável (DOMRect); bit 1 = fromRect */
NATIVE(rect_ctor) {
    UNUSED_ARGS;
    int m = self->u.nat.magic;
    jsrealm *r = J.realm;
    double v[4];
    static const double z[4] = {0, 0, 0, 0};
    static const char *const nm[4] = {"x", "y", "width", "height"};
    if (m & 2) { if (!dict_nums(ARG(0), nm, v, 4, z)) return JS_EXC; }
    else {
        if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "O construtor precisa de 'new'");
        if (!num_args(argc, argv, v, 4, z)) return JS_EXC;
    }
    jsobj *o = (flags & NF_NEW) && jv_isobj(thisv) ? jv_o(thisv) : js_newobj((m & 1) ? r->p_domrectw : r->p_domrect);
    rect_fill(o, v[0], v[1], v[2], v[3]);
    return jv_obj(o);
}

NATIVE(rect_json) {
    UNUSED_ARGS;
    jsobj *o = js_newobj(J.realm->p_object);
    static const char *const k[8] = {"x", "y", "width", "height", "top", "right", "bottom", "left"};
    for (int i = 0; i < 8; i++) { jsv v = js_getn(thisv, k[i]); if (v == JS_EXC) return JS_EXC; js_defn(o, k[i], v, 0); }
    return jv_obj(o);
}

/* DOMPointReadOnly / DOMPoint (Geometry Interfaces 1, 2) */
NATIVE(point_ctor) {
    UNUSED_ARGS;
    int m = self->u.nat.magic;
    double v[4];
    static const double d[4] = {0, 0, 0, 1};
    static const char *const nm[4] = {"x", "y", "z", "w"};
    if (m & 2) { if (!dict_nums(ARG(0), nm, v, 4, d)) return JS_EXC; }
    else {
        if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "O construtor precisa de 'new'");
        if (!num_args(argc, argv, v, 4, d)) return JS_EXC;
    }
    jsobj *o = (flags & NF_NEW) && jv_isobj(thisv) ? jv_o(thisv) : js_newobj(J.realm->p_dompoint);
    for (int i = 0; i < 4; i++) js_defn(o, nm[i], jv_num(v[i]), 0);
    return jv_obj(o);
}

NATIVE(point_json) {
    UNUSED_ARGS;
    jsobj *o = js_newobj(J.realm->p_object);
    static const char *const k[4] = {"x", "y", "z", "w"};
    for (int i = 0; i < 4; i++) { jsv v = js_getn(thisv, k[i]); if (v == JS_EXC) return JS_EXC; js_defn(o, k[i], v, 0); }
    return jv_obj(o);
}

static int add_timer(js_page_t *p, jsv fn, double delay, bool repeat, int argc, jsv *argv);

/* ---------- erros (HTML 8.1.4.6 "report an exception" e 8.1.4.7 rejeições não tratadas) */
static int err_depth;

static bool fire_error_event(jsv e, const char *msg, const char *file, int line) {
    js_page_t *p = cur_page();
    if (!p || !p->realm || !p->realm->p_evi[12] || err_depth > 0) return false;
    err_depth++;
    js_push_root(e);
    jsobj *ev = new_event(p, js_intern("error", -1), false);
    js_push_root(jv_obj(ev));
    ev_set_iface(p, ev, 12);
    js_defprop(ev, js_intern("cancelable", -1), JS_TRUE, 0);
    js_defprop(ev, js_intern("composed", -1), JS_FALSE, 0);
    js_defn(ev, "message", jv_str(js_strz(msg)), 0);
    js_defn(ev, "filename", jv_str(js_strz(file)), 0);
    js_defn(ev, "lineno", jv_int(line), 0);
    js_defn(ev, "colno", jv_int(0), 0);
    js_defn(ev, "error", e, 0);
    bool prevented = dispatch(p, NULL, ev);
    js_pop_roots(2);
    err_depth--;
    if (prevented) p->errors++;
    return prevented;
}

static bool unhandled_fire(jsobj *promise, jsv reason);

/* a tarefa enfileirada: se a promessa ganhou tratador nesse meio-tempo, nada; senão o evento e, sem cancelar, o console */
NATIVE(unhandled_task) {
    UNUSED_ARGS;
    jsobj *pr = jv_o(self->u.nat.data);
    if (pr->u.prom.handled) return JS_UNDEF;
    if (unhandled_fire(pr, pr->u.prom.value)) return JS_UNDEF;
    jsstr *s = js_exc_string(pr->u.prom.value);
    char b[400];
    snprintf(b, sizeof b, "Uncaught (in promise) %s", s ? s->d : "?");
    js_console_log(3, b);
    return JS_UNDEF;
}

static bool unhandled_event(jsobj *promise, jsv reason) {
    (void)reason;
    js_page_t *p = cur_page();
    if (!p || !p->realm || !p->realm->p_evi[13]) return false;
    jsobj *t = js_newnative(unhandled_task, "", 0, 0);
    t->u.nat.data = jv_obj(promise);
    return add_timer(p, jv_obj(t), 0, false, 0, NULL) != 0;   /* HTML 8.1.7.3: numa tarefa à parte */
}

static bool unhandled_fire(jsobj *promise, jsv reason) {
    js_page_t *p = cur_page();
    if (!p || !p->realm || !p->realm->p_evi[13] || err_depth > 0) return false;
    err_depth++;
    jsobj *ev = new_event(p, js_intern("unhandledrejection", -1), false);
    js_push_root(jv_obj(ev));
    ev_set_iface(p, ev, 13);
    js_defprop(ev, js_intern("cancelable", -1), JS_TRUE, 0);
    js_defprop(ev, js_intern("composed", -1), JS_FALSE, 0);
    js_defn(ev, "promise", jv_obj(promise), 0);
    js_defn(ev, "reason", reason, 0);
    bool prevented = dispatch(p, NULL, ev);
    js_pop_roots(1);
    err_depth--;
    return prevented;
}

/* reportError(e) (HTML 8.1.4.6): relata como uma exceção não capturada, sem interromper quem chamou */
NATIVE(w_reporterror) {
    UNUSED_ARGS;
    js_throw(ARG(0));
    js_report_exception();
    return JS_UNDEF;
}

/* requestIdleCallback (Cooperative Scheduling of Background Tasks): aqui o ocioso é o próximo tique livre;
   o prazo dá 50 ms, como o limite da especificação */
NATIVE(idle_remaining) {
    UNUSED_ARGS;
    jsv t0 = js_getn(thisv, "\001t0");
    double left = 50 - ((double)timer_ticks() - (jv_isnum(t0) ? jv_n(t0) : 0));
    return jv_num(left > 0 ? left : 0);
}

NATIVE(idle_run) {
    UNUSED_ARGS;
    jsv fn = self->u.nat.data;
    jsobj *dl = js_newobj(J.realm->p_object);
    js_defprop(dl, js_intern("\001t0", -1), jv_num((double)timer_ticks()), PF_NOENUM);
    js_defnative(dl, "timeRemaining", idle_remaining, 0, 0);
    js_defn(dl, "didTimeout", JS_FALSE, 0);
    jsv a[1] = {jv_obj(dl)};
    return js_call(fn, JS_UNDEF, 1, a);
}

NATIVE(w_idle) {
    UNUSED_ARGS;
    js_page_t *p = cur_page();
    if (!p) return JS_UNDEF;
    if (self->u.nat.magic) {   /* cancelIdleCallback */
        int id = (int)js_tointeger(ARG(0));
        for (int i = 0; i < p->ntimers; i++) if (p->timers[i].id == id) p->timers[i].live = false;
        return JS_UNDEF;
    }
    if (!js_iscallable(ARG(0))) return js_throw_err(E_TYPE, "requestIdleCallback: o argumento não é uma função");
    jsobj *run = js_newnative(idle_run, "", 0, 0);
    run->u.nat.data = ARG(0);
    return jv_int(add_timer(p, jv_obj(run), 1, false, 0, NULL));
}

NATIVE(dom_illegal) { UNUSED_ARGS; return js_throw_err(E_TYPE, "Construtor ilegal"); }

/* new Text(data) / new Comment(data) (DOM 4.11 e 4.14): nó no documento associado à janela */
/* a janela do construtor ("current global" do WebIDL): a do protótipo do new.target, que tem o CharacterData dela */
static js_page_t *page_of_proto(jsv thisv, js_page_t *dflt) {
    if (!jv_isobj(thisv)) return dflt;
    for (jsobj *o = jv_o(thisv)->proto; o; o = o->proto)
        for (js_page_t *q = pages; q; q = q->next) if (q->realm && q->realm->p_chardata == o) return q;
    return dflt;
}

NATIVE(chardata_ctor) {
    UNUSED_ARGS;
    js_page_t *p = page_of_proto(thisv, cur_page());
    if (!p || !(flags & NF_NEW)) return js_throw_err(E_TYPE, "O construtor precisa de 'new'");
    jsstr *d = argc > 0 && ARG(0) != JS_UNDEF ? js_tostr(ARG(0)) : A[A_empty];
    if (!d) return JS_EXC;
    node_t *n;
    if (self->u.nat.magic) {
        n = new_node(p->doc, N_COMMENT);
        if (n) { n->text = arena_strndup(&p->doc->arena, d->d, (int)d->len); n->len = (int)d->len; }
    } else n = new_text(p->doc, d->d, (int)d->len);
    if (!n) return js_throw_err(E_RANGE, "memória insuficiente");
    jsobj *o = wrap(p, n);
    if (jv_isobj(thisv) && jv_o(thisv)->proto) o->proto = jv_o(thisv)->proto;
    return jv_obj(o);
}

/* interface de fachada: constructor ilegal (ou o dado), protótipo com toStringTag e herança estática do pai */
/* new Document() (DOM 4.5): um documento XML vazio, feito pelo pacote dom2 */
NATIVE(doc_ctor) {
    UNUSED_ARGS;
    if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "O construtor Document precisa de 'new'");
    return js_dom2_call("Document.constructor", thisv, argc, argv);
}

static jsobj *iface(jsrealm *r, const char *name, jsobj *proto, jsobj *parent_ctor, jsnative ctor, int nargs, int magic) {
    jsobj *c = js_newctor(ctor ? ctor : dom_illegal, name, nargs, proto);
    c->u.nat.magic = magic;
    if (!ctor) c->is_class = 0;
    if (parent_ctor) c->proto = parent_ctor;
    js_defprop(proto, A[A_sym_toStringTag], jv_str(js_strz(name)), PF_NOENUM | PF_RO);
    js_defn(r->global, name, jv_obj(c), PF_NOENUM);
    return c;
}

static jsobj *ctor_of(jsrealm *r, const char *name) {
    jsv v = js_getn(jv_obj(r->global), name);
    return jv_isobj(v) ? jv_o(v) : NULL;
}

/* expõe as interfaces do WebIDL que faltavam sobre os objetos que já existiam (protótipos e herança) */
static void dom_ifaces(jsrealm *r, js_page_t *p) {
    jsobj *g = r->global, *op = r->p_object;
    /* eventos */
    jsobj *ctors[EVI_COUNT];
    for (int i = 0; i < EVI_COUNT; i++) {
        jsobj *pp = i == 0 ? r->p_event : js_newobj(r->p_evi[ev_ifaces[i].parent]);
        if (i == 28 && r->p_msgevent) { pp = r->p_msgevent; pp->proto = r->p_evi[0]; }   /* o de web_plat.c (postMessage) */
        r->p_evi[i] = pp;
        ctors[i] = iface(r, ev_ifaces[i].name, pp, i ? ctors[ev_ifaces[i].parent] : NULL, ev_ctor, 1, i);
        ctors[i]->is_class = 1;
    }
    js_defnative(r->p_evi[1], "initCustomEvent", ev_initcustom, 4, 0);
    if (r->p_evi[2]) js_defnative(r->p_evi[2], "initUIEvent", ev_initlegacy, 1, 0);
    if (r->p_evi[3]) js_defnative(r->p_evi[3], "initMouseEvent", ev_initlegacy, 1, 1);
    if (r->p_evi[7]) js_defnative(r->p_evi[7], "initKeyboardEvent", ev_initlegacy, 1, 2);
    jsobj *etc = ctor_of(r, "EventTarget");
    /* Node e família (DOM 4) */
    jsobj *nodec = ctor_of(r, "Node");
    if (etc && nodec) nodec->proto = etc;
    r->p_chardata = js_newobj(r->p_node);
    r->p_text->proto = r->p_chardata;
    r->p_comment = js_newobj(r->p_chardata);
    jsobj *cdc = iface(r, "CharacterData", r->p_chardata, nodec, NULL, 0, 0);
    jsobj *textc = iface(r, "Text", r->p_text, cdc, chardata_ctor, 0, 0);
    iface(r, "CDATASection", js_newobj(r->p_text), textc, NULL, 0, 0);
    iface(r, "Comment", r->p_comment, cdc, chardata_ctor, 0, 1);
    r->p_pi = js_newobj(r->p_chardata);
    iface(r, "ProcessingInstruction", r->p_pi, cdc, NULL, 0, 0);
    jsobj *docc = iface(r, "Document", r->p_doc, nodec, doc_ctor, 0, 0);
    r->p_htmldoc = js_newobj(r->p_doc);
    iface(r, "HTMLDocument", r->p_htmldoc, docc, NULL, 0, 0);
    r->p_xmldoc = js_newobj(r->p_doc);
    iface(r, "XMLDocument", r->p_xmldoc, docc, NULL, 0, 0);
    r->p_doctype = js_newobj(r->p_node);
    iface(r, "DocumentType", r->p_doctype, nodec, NULL, 0, 0);
    r->p_attr = js_newobj(r->p_node);
    iface(r, "Attr", r->p_attr, nodec, NULL, 0, 0);
    jsobj *elc = ctor_of(r, "Element");
    if (elc && nodec) elc->proto = nodec;
    jsobj *fragc = ctor_of(r, "DocumentFragment");
    if (fragc && nodec) fragc->proto = nodec;
    jsobj *src = ctor_of(r, "ShadowRoot");
    if (src && fragc) src->proto = fragc;
    jsobj *htmlc = ctor_of(r, "HTMLElement");
    if (htmlc && elc) htmlc->proto = elc;
    /* coleções: os vetores devolvidos herdam de NodeList.prototype (que herda de Array.prototype) */
    r->p_nodelist = js_newobj(r->p_array);
    iface(r, "NodeList", r->p_nodelist, NULL, NULL, 0, 0);
    /* HTMLCollection (DOM 4.2.10.2): herda de Object.prototype, só length/item/namedItem e o iterador de índices */
    r->p_hcoll = js_newobj(op);
    js_defprop(r->p_hcoll, A[A_sym_iterator], js_getn(jv_obj(r->p_array), "values"), PF_NOENUM);
    js_defnative(r->p_hcoll, "namedItem", hcoll_named, 1, 0);
    js_defnative(r->p_hcoll, "item", hcoll_item, 1, 0);
    iface(r, "HTMLCollection", r->p_hcoll, NULL, NULL, 0, 0);
    iface(r, "RadioNodeList", js_newobj(r->p_nodelist), ctor_of(r, "NodeList"), NULL, 0, 0);
    iface(r, "DOMStringMap", js_newobj(op), NULL, NULL, 0, 0);
    iface(r, "DOMStringList", js_newobj(r->p_array), NULL, NULL, 0, 0);
    /* janela (HTML 7.2): o global herda de Window.prototype, que herda de EventTarget.prototype */
    if (etc) {
        jsv etp = js_getk(jv_obj(etc), A[A_prototype]);
        if (jv_isobj(etp)) {
            r->p_window = js_newobj(jv_o(etp));
            iface(r, "Window", r->p_window, etc, NULL, 0, 0);
            g->proto = r->p_window;
            if (p) {
                jsobj *wp = mkhost(p, CL_DATASET, jv_o(etp), NULL);
                wp->u.host.extra = WINPROPS_TAG;
                r->p_window->proto = wp;
            }
        }
    }
    if (p && p->location && p->location->proto) { r->p_location = p->location->proto; iface(r, "Location", r->p_location, NULL, NULL, 0, 0); }
    if (p && p->document && p->document->proto == r->p_doc) p->document->proto = r->p_htmldoc;
    struct { const char *g, *iface; } objs[] = {
        {"navigator", "Navigator"}, {"screen", "Screen"}, {"performance", "Performance"},
    };
    for (u32 i = 0; i < ARRAY_LEN(objs); i++) {
        jsv o = js_getn(jv_obj(g), objs[i].g);
        if (!jv_isobj(o)) continue;
        jsobj *pp = js_newobj(jv_o(o)->proto ? jv_o(o)->proto : op);
        jv_o(o)->proto = pp;
        iface(r, objs[i].iface, pp, etc && i ? etc : NULL, NULL, 0, 0);
    }
    if (r->p_storage) iface(r, "Storage", r->p_storage, NULL, NULL, 0, 0);
    /* geometria */
    if (r->p_domrect) {
        js_defnative(r->p_domrect, "toJSON", rect_json, 0, 0);
        jsobj *rro = iface(r, "DOMRectReadOnly", r->p_domrect, NULL, rect_ctor, 0, 0);
        rro->is_class = 1;
        js_defnative(rro, "fromRect", rect_ctor, 0, 2);
        r->p_domrectw = js_newobj(r->p_domrect);
        jsobj *rc = iface(r, "DOMRect", r->p_domrectw, rro, rect_ctor, 0, 1);
        rc->is_class = 1;
        js_defnative(rc, "fromRect", rect_ctor, 0, 3);
        iface(r, "DOMRectList", js_newobj(r->p_array), NULL, NULL, 0, 0);
    }
    jsobj *ppro = js_newobj(op);
    js_defnative(ppro, "toJSON", point_json, 0, 0);
    jsobj *pro = iface(r, "DOMPointReadOnly", ppro, NULL, point_ctor, 0, 0);
    pro->is_class = 1;
    js_defnative(pro, "fromPoint", point_ctor, 0, 2);
    r->p_dompoint = js_newobj(ppro);
    jsobj *pc = iface(r, "DOMPoint", r->p_dompoint, pro, point_ctor, 0, 1);
    pc->is_class = 1;
    js_defnative(pc, "fromPoint", point_ctor, 0, 3);
    if (r->p_style) iface(r, "CSSStyleDeclaration", r->p_style, NULL, NULL, 0, 0);
    (void)p;
}

static js_page_t *page_of_global(jsv g);

NATIVE(et_listen) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    if (!p) return JS_UNDEF;
    jsstr *type = js_tostr(ARG(0));
    if (!type) return JS_EXC;
    jsv fn = ARG(1);
    if (!js_iscallable(fn) && !jv_isobj(fn)) return JS_UNDEF;
    int fl = 0;
    jsv o = ARG(2);
    if (o == JS_TRUE) fl |= LF_CAPTURE;
    else if (jv_isobj(o)) {
        jsv c = js_getk(o, A[A_capture]);
        TRYV(c);
        jsv on = js_getk(o, A[A_once]);
        TRYV(on);
        if (js_truthy(c)) fl |= LF_CAPTURE;
        if (js_truthy(on)) fl |= LF_ONCE;
    }
    jsv target = jv_isobj(thisv) ? thisv : jv_obj(p->realm->global);
    if (!jv_iscls(target, CL_NODE) && page_of_global(target)) target = jv_obj(page_of_global(target)->realm->global);
    jsobj *l = listeners_of(p, target, true);
    if (self->u.nat.magic) remove_listener(l, type, fn, fl & LF_CAPTURE);
    else add_listener(l, type, fn, fl);
    return JS_UNDEF;
}

NATIVE(et_dispatch) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    if (!p || !jv_isobj(ARG(0))) return js_throw_err(E_TYPE, "dispatchEvent: o argumento não é um evento");
    jsobj *ev = jv_o(ARG(0));
    if (jv_isobj(thisv) && !jv_iscls(thisv, CL_NODE) && !page_of_global(thisv)) {
        /* alvo sem árvore (EventTarget do script): só a fase do alvo (DOM 2.9 "dispatch") */
        jsprop *tp = js_ownprop(ev, A[A_type]);
        if (!tp || !jv_isstr(tp->v)) return JS_TRUE;
        jsstr *type = jv_s(tp->v);   /* tp aponta para a tabela do evento, que os defprop abaixo podem realocar */
        js_defprop(ev, A[A_target], thisv, 0);
        jsobj *cp = js_newarr(0);
        js_arr_push(cp, thisv);
        js_defprop(ev, js_intern("\x01path", -1), jv_obj(cp), PF_NOENUM);
        js_defprop(ev, js_intern("\x01disp", -1), JS_TRUE, PF_NOENUM);
        invoke_at(p, thisv, NULL, ev, type, 2);
        js_defprop(ev, js_intern("\x01disp", -1), JS_FALSE, PF_NOENUM);
        js_defprop(ev, js_intern("currentTarget", -1), JS_NULL, 0);
        js_defprop(ev, js_intern("eventPhase", -1), jv_int(0), 0);
        return jv_bool(!ev_flag(ev, "defaultPrevented"));
    }
    bool prevented = dispatch(p, node_of(thisv), ev);
    return jv_bool(!prevented);
}

/* ============================================================ temporizadores */
static int add_timer(js_page_t *p, jsv fn, double delay, bool repeat, int argc, jsv *argv) {
    if (p->ntimers == p->ctimers) {
        int nc = p->ctimers ? p->ctimers * 2 : 16;
        jtimer_t *nt = krealloc(p->timers, sizeof(jtimer_t) * (usize)nc);
        if (!nt) return 0;
        p->timers = nt;
        p->ctimers = nc;
    }
    if (!(delay >= 0)) delay = 0;
    if (delay > 2e9) delay = 2e9;
    u32 ms = (u32)delay;
    if (repeat && ms < 10) ms = 10;
    jtimer_t *t = &p->timers[p->ntimers++];
    t->id = ++p->next_timer;
    t->due = timer_ticks() + ms;
    t->interval = repeat ? ms : 0;
    t->fn = fn;
    t->args = argc > 0 ? js_arr_from(argv, argc) : NULL;
    t->live = true;
    return t->id;
}

NATIVE(w_settimeout) {
    UNUSED_ARGS;
    js_page_t *p = cur_page();
    if (!p) return JS_UNDEF;
    jsv fn = ARG(0);
    if (!js_iscallable(fn)) { jsstr *s = js_tostr(fn); if (!s) return JS_EXC; fn = jv_str(s); }
    double d = js_tonum(ARG(1));
    if (js_pending()) return JS_EXC;
    int mode = self->u.nat.magic;   /* 0 timeout, 1 interval, 2 requestAnimationFrame */
    if (mode == 2) d = 16;
    return jv_int(add_timer(p, fn, d, mode == 1, mode == 2 ? 0 : argc > 2 ? argc - 2 : 0, argv + 2));
}

NATIVE(w_cleartimeout) {
    UNUSED_ARGS;
    js_page_t *p = cur_page();
    if (!p) return JS_UNDEF;
    int id = (int)js_tointeger(ARG(0));
    for (int i = 0; i < p->ntimers; i++) if (p->timers[i].id == id) p->timers[i].live = false;
    return JS_UNDEF;
}

/* Prazo das tarefas. O navegador não mata scripts lentos; aqui o limite só existe porque o app roda no núcleo sob o
 * vigia de 10 s do appguard. Cada tarefa (script, timer, evento, microtarefa, resposta de rede) tem JS_TASK_MS; e um
 * tique para de começar tarefas novas depois de JS_TICK_MS, para a janela continuar respondendo (numa VM em TCG o
 * mesmo React leva dezenas de vezes mais tempo que no hardware). */
static u64 tick_t0;
static bool tick_busy(void) { return tick_t0 && timer_ticks() - tick_t0 > JS_TICK_MS; }

static int run_timers(js_page_t *p) {
    u64 now = timer_ticks();
    int fired = 0;
    for (int round = 0; round < 64; round++) {
        if (tick_busy()) break;   /* o resto dos timers vencidos sai no próximo tique, na mesma ordem */
        int best = -1;
        for (int i = 0; i < p->ntimers; i++)
            if (p->timers[i].live && p->timers[i].due <= now && (best < 0 || p->timers[i].due < p->timers[best].due)) best = i;
        if (best < 0) break;
        jtimer_t *t = &p->timers[best];
        jsv fn = t->fn;
        jsobj *args = t->args;
        int id = t->id;
        bool raf = false;
        if (t->interval) { t->due += t->interval; if (t->due <= now) t->due = now + t->interval; }
        else t->live = false;
        (void)id;
        J.interrupted = false;
        js_set_budget(JS_TASK_MS);
        J.line = 0;
        jsv r;
        if (jv_isstr(fn)) r = js_eval_string(jv_s(fn), "setTimeout");
        else if (raf) { jsv a[1] = {jv_num((double)(now - p->t0))}; r = js_call(fn, JS_UNDEF, 1, a); }
        else r = js_call(fn, JS_UNDEF, args ? (int)args->alen : 0, args ? args->arr : NULL);
        if (r == JS_EXC) js_report_exception();
        js_run_jobs();
        fired++;
    }
    /* compacta */
    int k = 0;
    for (int i = 0; i < p->ntimers; i++) if (p->timers[i].live) p->timers[k++] = p->timers[i];
    p->ntimers = k;
    return fired;
}

/* ============================================================ scripts */
static int queue_script(js_page_t *p, node_t *n) {
    if (sb_denies(p, JS_SB_SCRIPTS)) return -1;   /* sandbox sem allow-scripts */
    if (n->started) return -1;
    for (int i = 0; i < p->nscripts; i++) if (p->scripts[i].n == n) return -1;
    n->started = 1;
    const char *type = node_attr(n, "type");
    bool module = type && !strcasecmp(type, "module");
    if (type && !strcasecmp(type, "importmap")) {
        /* HTML 8.1.5.4 "register an import map": só inline, antes dos módulos (que são adiados) */
        for (int i = 0; i < p->nscripts; i++) if (p->scripts[i].n == n) return -1;
        if (node_attr(n, "src")) { js_console_log(3, "importmap externo não é suportado pela especificação"); return -1; }
        node_t *t = n->first;
        if (t && t->type == N_TEXT && p->realm) {
            jsrealm *saved = J.realm;
            J.realm = p->realm;
            js_module_add_importmap(t->text, t->len, p->doc->base);
            J.realm = saved;
        }
        /* marca como visto, para não registrar de novo */
        if (p->nscripts == p->cscripts) {
            int nc = p->cscripts ? p->cscripts * 2 : 16;
            jscript_t *ns = krealloc(p->scripts, sizeof(jscript_t) * (usize)nc);
            if (!ns) return -1;
            p->scripts = ns;
            p->cscripts = nc;
        }
        jscript_t *s = &p->scripts[p->nscripts++];
        memset(s, 0, sizeof *s);
        s->n = n;
        s->state = 3;
        s->job = JS_UNDEF;
        return -1;
    }
    if (type && *type && !module) {
        char t[64];
        int k = 0;
        for (; type[k] && k < 63; k++) t[k] = (char)tolower((u8)type[k]);
        t[k] = 0;
        if (strcmp(t, "text/javascript") && strcmp(t, "application/javascript") && strcmp(t, "application/x-javascript") &&
            strcmp(t, "text/ecmascript") && strcmp(t, "application/ecmascript") && strcmp(t, "text/jscript")) { n->started = 0; return -1; }
    }
    if (p->nscripts == p->cscripts) {
        int nc = p->cscripts ? p->cscripts * 2 : 16;
        jscript_t *ns = krealloc(p->scripts, sizeof(jscript_t) * (usize)nc);
        if (!ns) return -1;
        p->scripts = ns;
        p->cscripts = nc;
    }
    int idx = p->nscripts++;
    jscript_t *s = &p->scripts[idx];
    memset(s, 0, sizeof *s);
    s->n = n;
    s->module = module;
    s->job = JS_UNDEF;
    const char *src = node_attr(n, "src");
    if (src && *src) url_resolve(p->doc->base, src, s->url, sizeof s->url);
    return idx;
}

static void exec_source(js_page_t *p, const char *src, int len, const char *name, node_t *n);

/* script inserido pelo DOM: o clássico inline roda já, dentro da inserção (HTML 4.12.1.1, "prepare the script element",
   passo 32); o externo e o módulo entram na fila */
static void script_inserted(js_page_t *p, node_t *n) {
    if (!p->realm) return;
    int i = queue_script(p, n);
    if (i < 0) return;
    jscript_t *s = &p->scripts[i];
    if (s->module || s->url[0] || node_attr(n, "src")) return;
    sbuf_t src = {0};
    for (node_t *t = n->first; t; t = t->next) if (t->type == N_TEXT) sb_putn(&src, t->text, t->len);
    if (!src.len) {   /* sem texto: não inicia (passo 7 de "prepare"); roda quando o texto chegar */
        n->started = 0;
        if (i == p->nscripts - 1) p->nscripts--;
        sb_free(&src);
        return;
    }
    s->state = 3;
    if (src.len) {
        node_t *cs = p->cur_script;
        bool ins = p->in_script;
        char name[64];
        snprintf(name, sizeof name, "script inline %d", i + 1);
        exec_source(p, src.p, src.len, name, n);
        p->cur_script = cs;
        p->in_script = ins;
    }
    sb_free(&src);
}

static void collect_scripts(js_page_t *p, node_t *n) {
    for (node_t *c = n->first; c; c = c->next) {
        if (c->type != N_ELEM) continue;
        if (c->tag == T_SCRIPT) queue_script(p, c);
        else if (c->tag == T_NOSCRIPT) { if (!node_attr(c, "hidden")) set_attr(p, c, "hidden", "", 0); }
        else if (c->tag != T_SVG && c->tag != T_TEMPLATE) collect_scripts(p, c);
    }
}

static void exec_source(js_page_t *p, const char *src, int len, const char *name, node_t *n) {
    jsstr *err = NULL;
    J.interrupted = false;
    jsscript *s = js_parse(src, len, name, 1, &err);
    if (!s) {
        char b[400];
        snprintf(b, sizeof b, "SyntaxError: %s (%s)", err ? err->d : "erro de sintaxe", name);
        js_console_log(3, b);
        p->errors++;
        return;
    }
    p->cur_script = n;
    p->in_script = true;
    js_set_budget(JS_TASK_MS);
    jsv r = js_run_script(s);
    p->in_script = false;
    p->cur_script = NULL;
    if (r == JS_EXC) { jsstr *sv = J.srcname; J.srcname = s->name; js_report_exception(); J.srcname = sv; }
    js_run_jobs();
}

static void fire_simple(js_page_t *p, node_t *target, const char *type, bool bubbles) {
    jsobj *ev = new_event(p, js_intern(type, -1), bubbles);
    dispatch(p, target, ev);
    js_run_jobs();
}

/* ---------- iframes: postMessage entre janelas (clone por JSON) */
static js_page_t *page_of_global(jsv g) {
    if (!jv_isobj(g)) return NULL;
    for (js_page_t *q = pages; q; q = q->next) if ((q->realm && jv_obj(q->realm->global) == g) || (q->xwin && jv_obj(q->xwin) == g)) return q;
    return NULL;
}

/* mesma origem: origens opacas ("null", sandbox sem allow-same-origin) nunca são iguais a nada */
static bool same_origin(js_page_t *a, js_page_t *b) {
    return a && b && (a == b || (strcmp(a->origin, "null") && !strcmp(a->origin, b->origin)));
}

static jsv win_for(js_page_t *viewer, js_page_t *t);
static jsobj *xwin_of(js_page_t *t);

/* WindowProxy entre origens: magic 0 window/self/frames 1 parent 2 top 3 length 4 closed 5 location(get) 6 location(set)
 * 7 close/focus/blur; postMessage reaproveita w_postmessage (page_of_global reconhece o proxy) */
NATIVE(xwin_get) {
    UNUSED_ARGS;
    int m = self->u.nat.magic;
    js_page_t *t = page_of_global(m == 8 || m == 9 ? self->u.nat.data : thisv), *v = cur_page();
    if (m == 10) return js_throw_dom("SecurityError", "Bloqueado o acesso a uma janela de outra origem");
    if (!t) return JS_UNDEF;
    switch (m) {
    case 0: return win_for(v, t);
    case 1: return win_for(v, t->parent ? t->parent : t);
    case 2: { js_page_t *top = t; while (top->parent) top = top->parent; return win_for(v, top); }
    case 3: return jv_int(t->nkids);
    case 4: return JS_FALSE;
    case 5: {
        /* Location entre origens: só replace() e href (escrita) */
        jsobj *l = js_newobj(NULL);
        jsv lw = jv_obj(xwin_of(t));
        jsobj *rf = js_newnative(xwin_get, "replace", 1, 8);
        rf->u.nat.data = lw;
        js_defprop(l, js_intern("replace", -1), jv_obj(rf), PF_NOENUM);
        jsobj *hs = js_newnative(xwin_get, "href", 1, 9);
        hs->u.nat.data = lw;
        js_defaccessor(l, js_intern("href", -1), jv_obj(js_newnative(xwin_get, "href", 0, 10)), jv_obj(hs), 0);
        return jv_obj(l);
    }
    case 6: case 8: case 9: {
        if (v && (v->sbox & JS_SB_ON) && !(v->sbox & (JS_SB_TOP_NAV | JS_SB_TOP_NAV_USER)) && !t->parent && v != t)
            return js_throw_dom("SecurityError", "sandbox: o iframe não pode navegar a janela de cima");
        jsstr *u = js_tostr(ARG(0));
        if (!u) return JS_EXC;
        page_navigate(t, u->d, m == 8);
        return JS_UNDEF;
    }
    }
    return JS_UNDEF;
}

static jsobj *xwin_of(js_page_t *t) {
    if (t->xwin) return t->xwin;
    jsobj *o = js_newobj(NULL);
    t->xwin = o;
    static const char *gs[] = { "window", "self", "frames", "parent", "top", "length", "closed" };
    static const int gm[] = { 0, 0, 0, 1, 2, 3, 4 };
    for (u32 i = 0; i < ARRAY_LEN(gs); i++) js_defgetter(o, gs[i], xwin_get, gm[i]);
    js_defaccessor(o, js_intern("location", -1), jv_obj(js_newnative(xwin_get, "location", 0, 5)), jv_obj(js_newnative(xwin_get, "location", 1, 6)), 0);
    js_defprop(o, js_intern("postMessage", -1), js_getn(jv_obj(t->realm->global), "postMessage"), PF_NOENUM);
    static const char *fs[] = { "close", "focus", "blur" };
    for (u32 i = 0; i < ARRAY_LEN(fs); i++) js_defnative(o, fs[i], xwin_get, 0, 7);
    return o;
}

/* o que a janela viewer enxerga de t: o objeto global (mesma origem) ou o WindowProxy restrito */
static jsv win_for(js_page_t *viewer, js_page_t *t) {
    if (!t || !t->realm) return JS_NULL;
    if (!viewer || same_origin(viewer, t)) return jv_obj(t->realm->global);
    return jv_obj(xwin_of(t));
}

/* window[i] e window.length: o hospedeiro informa as páginas dos iframes em ordem do documento */
void js_page_set_frames(js_page_t *p, js_page_t **kids, int n) {
    if (!p || !p->realm) return;
    if (n > (int)ARRAY_LEN(p->kids)) n = (int)ARRAY_LEN(p->kids);
    if (n == p->nkids && !memcmp(p->kids, kids, sizeof(js_page_t *) * (usize)n)) return;
    jsobj *g = p->realm->global;
    char k[12];
    for (int i = n; i < p->nkids; i++) { snprintf(k, sizeof k, "%d", i); js_delprop(g, js_intern(k, -1)); }
    for (int i = 0; i < n; i++) {
        snprintf(k, sizeof k, "%d", i);
        js_defprop(g, js_intern(k, -1), win_for(p, kids[i]), PF_NOENUM | PF_RO);
        p->kids[i] = kids[i];
    }
    p->nkids = n;
}

/* preparo das páginas de iframe pelo anfitrião da página de cima (fases como js_page_new2) */
void js_page_set_frame_init(js_page_t *p, js_init_fn fn, void *ctx) { if (p) { p->frame_init = fn; p->frame_ctx = ctx; } }
void js_page_run_frame_init(js_page_t *c, int phase) {
    js_page_t *t = c ? c->parent : NULL;
    while (t && !t->frame_init) t = t->parent;
    if (t) t->frame_init(c, phase, t->frame_ctx);
}

/* ---------- Permissions Policy (atributo allow do iframe; allowfullscreen) */
static const struct { const char *f; bool all; } pol_feats[] = {   /* all: lista padrão '*'; senão 'self' */
    { "accelerometer", 0 }, { "ambient-light-sensor", 0 }, { "autoplay", 0 }, { "bluetooth", 0 }, { "camera", 0 },
    { "clipboard-read", 0 }, { "clipboard-write", 0 }, { "display-capture", 0 }, { "document-domain", 1 },
    { "encrypted-media", 0 }, { "fullscreen", 0 }, { "gamepad", 0 }, { "geolocation", 0 }, { "gyroscope", 0 },
    { "hid", 0 }, { "idle-detection", 0 }, { "local-fonts", 0 }, { "magnetometer", 0 }, { "microphone", 0 },
    { "midi", 0 }, { "payment", 0 }, { "picture-in-picture", 1 }, { "publickey-credentials-create", 0 },
    { "publickey-credentials-get", 0 }, { "screen-wake-lock", 0 }, { "serial", 0 }, { "storage-access", 1 },
    { "sync-xhr", 1 }, { "usb", 0 }, { "web-share", 0 }, { "window-management", 0 }, { "xr-spatial-tracking", 0 },
};

/* origem de um URL ("https://x.y[:porta]") */
static void origin_of_url(const char *u, char *out, int cap) {
    out[0] = 0;
    const char *s = strstr(u, "://");
    if (!s) return;
    const char *e = s + 3;
    while (*e && *e != '/' && *e != '?' && *e != '#') e++;
    snprintf(out, (usize)cap, "%.*s", (int)(e - u), u);
}

/* a lista do atributo allow para o recurso f: 1 sim, 0 não, -1 não aparece. 'self' = origem do pai, 'src' (padrão) =
 * a do iframe; origem = só ela */
static int allow_attr(js_page_t *p, const char *f) {
    const char *a = node_attr(p->frame_el, "allow");
    if (!strcmp(f, "fullscreen") && node_attr(p->frame_el, "allowfullscreen")) return 1;
    if (!a) return -1;
    usize fl = strlen(f);
    for (const char *d = a; *d;) {
        while (*d == ' ' || *d == ';' || *d == '\t' || *d == '\n') d++;
        const char *de = d;
        while (*de && *de != ';') de++;
        const char *e = d;
        while (e < de && *e != ' ' && *e != '\t') e++;
        if ((usize)(e - d) == fl && !strncasecmp(d, f, fl)) {
            bool any = false;
            for (const char *t = e; t < de;) {
                while (t < de && (*t == ' ' || *t == '\t')) t++;
                const char *te = t;
                while (te < de && *te != ' ' && *te != '\t') te++;
                if (te == t) break;
                any = true;
                int n = (int)(te - t);
                if ((n == 1 && *t == '*') || (n == 5 && !strncmp(t, "'src'", 5))) return 1;
                if (n == 6 && !strncmp(t, "'none'", 6)) return 0;
                if (n == 6 && !strncmp(t, "'self'", 6)) { if (p->parent && !strcmp(p->origin, p->parent->origin)) return 1; }
                else if ((int)strlen(p->origin) == n && !strncmp(t, p->origin, (usize)n)) return 1;
                t = te;
            }
            return any ? 0 : 1;   /* sem lista: 'src' */
        }
        d = de;
    }
    return -1;
}

/* o recurso f vale na página p (para a origem o, se dada) */
static bool policy_allows(js_page_t *p, const char *f, const char *o) {
    int k = -1;
    for (u32 i = 0; i < ARRAY_LEN(pol_feats); i++) if (!strcmp(pol_feats[i].f, f)) k = (int)i;
    if (k < 0) return false;
    if (o && *o && strcmp(o, p->origin) && !pol_feats[k].all) return false;   /* 'self' na própria página */
    if (!p->parent || !p->frame_el) return true;
    if (!policy_allows(p->parent, f, p->parent->origin)) return false;
    int a = allow_attr(p, f);
    if (a >= 0) return a == 1;
    return pol_feats[k].all || same_origin(p, p->parent);
}

/* magic: 0 allowsFeature 1 features 2 allowedFeatures 3 getAllowlistForFeature */
NATIVE(fpol_method) {
    UNUSED_ARGS;
    js_page_t *p = page_of_global(self->u.nat.data);
    if (!p) return JS_UNDEF;
    int m = self->u.nat.magic;
    if (m == 1 || m == 2) {
        jsobj *a = js_newarr(0);
        for (u32 i = 0; i < ARRAY_LEN(pol_feats); i++)
            if (m == 1 || policy_allows(p, pol_feats[i].f, NULL)) js_arr_push(a, jv_str(js_strz(pol_feats[i].f)));
        return jv_obj(a);
    }
    jsstr *f = js_tostr(ARG(0));
    if (!f) return JS_EXC;
    if (m == 0) {
        char o[256] = "";
        if (argc > 1 && !jv_isnullish(argv[1])) {
            jsstr *u = js_tostr(argv[1]);
            if (!u) return JS_EXC;
            origin_of_url(u->d, o, sizeof o);
            if (!o[0]) snprintf(o, sizeof o, "%s", u->d);
        }
        return jv_bool(policy_allows(p, f->d, o[0] ? o : NULL));
    }
    jsobj *a = js_newarr(0);
    int k = -1;
    for (u32 i = 0; i < ARRAY_LEN(pol_feats); i++) if (!strcmp(pol_feats[i].f, f->d)) k = (int)i;
    if (k >= 0 && policy_allows(p, f->d, NULL)) js_arr_push(a, jv_str(js_strz(pol_feats[k].all ? "*" : p->origin)));
    return jv_obj(a);
}

static jsobj *fpol_of(js_page_t *p) {
    if (p->fpol) return p->fpol;
    jsobj *o = js_newobj(J.realm->p_object);
    static const char *nm[] = { "allowsFeature", "features", "allowedFeatures", "getAllowlistForFeature" };
    for (int i = 0; i < 4; i++) {
        jsobj *f = js_newnative(fpol_method, nm[i], i == 0 || i == 3 ? 1 : 0, i);
        f->u.nat.data = jv_obj(p->realm->global);
        js_defprop(o, js_intern(nm[i], -1), jv_obj(f), PF_NOENUM);
    }
    js_defprop(o, A[A_sym_toStringTag], jv_str(js_intern("FeaturePolicy", -1)), PF_NOENUM | PF_RO);
    p->fpol = o;
    return o;
}

/* iframe sandbox: chamado antes dos scripts do filho */
void js_page_set_sandbox(js_page_t *p, int flags) {
    if (!p) return;
    p->sbox = flags;
    if ((flags & JS_SB_ON) && !(flags & JS_SB_SAME_ORIGIN)) snprintf(p->origin, sizeof p->origin, "null");
}
int js_page_sandbox(js_page_t *p) { return p ? p->sbox : 0; }

/* window.open: o anfitrião abre a vista nova (MOS_WEB_EV_NEWWIN); devolve a URL pedida uma vez */
const char *js_page_take_popup(js_page_t *p) {
    if (!p || !p->popup_pending) return NULL;
    p->popup_pending = false;
    return p->popup;
}

NATIVE(w_postmessage) {
    UNUSED_ARGS;
    js_page_t *src = cur_page();
    js_page_t *dst = page_of_global(thisv);
    if (!dst) dst = src;
    if (!dst) return JS_UNDEF;
    jsv t = ARG(1);
    if (jv_isobj(t)) t = js_getn(t, "targetOrigin");
    if (jv_isstr(t)) {
        const char *to = jv_s(t)->d;
        if (strcmp(to, "*") && strcmp(to, "/") && strncmp(to, dst->origin, strlen(dst->origin))) return JS_UNDEF;   /* origem errada: descarta */
        if (!strcmp(to, "/") && src && strcmp(src->origin, dst->origin)) return JS_UNDEF;
    }
    /* clone estruturado agora (instantâneo da mensagem); na entrega, outro clone no reino de destino */
    jsv val = js_structured_clone(ARG(0));
    if (val == JS_EXC) return JS_EXC;
    pmsg_t *m = kcalloc(1, sizeof(pmsg_t));
    if (!m) return JS_UNDEF;
    m->val = val;
    snprintf(m->origin, sizeof m->origin, "%s", src ? src->origin : "null");
    m->source = src && src->realm ? (same_origin(src, dst) ? src->realm->global : xwin_of(src)) : NULL;
    if (dst->msgs_tail) dst->msgs_tail->next = m; else dst->msgs = m;
    dst->msgs_tail = m;
    return JS_UNDEF;
}

static void deliver_messages(js_page_t *p) {
    while (p->msgs) {
        pmsg_t *m = p->msgs;
        p->msgs = m->next;
        if (!p->msgs) p->msgs_tail = NULL;
        jsobj *ev = new_event(p, js_intern("message", -1), false);
        jsv data = js_structured_clone(m->val);
        if (data == JS_EXC) { js_catch(); data = JS_UNDEF; }
        js_defprop(ev, js_intern("data", -1), data, 0);
        js_defprop(ev, js_intern("origin", -1), jv_str(js_strz(m->origin)), 0);
        js_defprop(ev, js_intern("source", -1), m->source ? jv_obj(m->source) : JS_NULL, 0);
        js_defprop(ev, js_intern("lastEventId", -1), jv_str(A[A_empty]), 0);
        js_defprop(ev, js_intern("ports", -1), jv_obj(js_arr_from(NULL, 0)), 0);
        kfree(m);
        dispatch(p, NULL, ev);
        js_run_jobs();
        p->dirty = true;
    }
}

void js_page_fire(js_page_t *p, node_t *target, const char *type, bool bubbles) {
    if (!p) return;
    int frame;
    js_enter(&frame);
    jsrealm *saved = J.realm;
    J.realm = p->realm;
    fire_simple(p, target, type, bubbles);
    J.realm = saved;
    js_leave();
}

void js_page_set_dialog(js_page_t *p, js_dialog_fn fn, void *ctx) { if (p) { p->dialog = fn; p->dialog_ctx = ctx; } }
void *js_suspend_exec(void) { return js_exec_suspend(); }
void js_resume_exec(void *e) { js_exec_resume(e); }
const char *js_page_url(js_page_t *p) { return p ? p->url : ""; }

void js_page_link_frame(js_page_t *c, js_page_t *par, node_t *iframe) {
    if (!c || !par || c == par) return;
    c->parent = par;
    if (!c->dialog) { c->dialog = par->dialog; c->dialog_ctx = par->dialog_ctx; }
    c->frame_el = iframe;
    bool opaque = (c->sbox & JS_SB_ON) && !(c->sbox & JS_SB_SAME_ORIGIN);
    if (!opaque && (!strncmp(c->url, "about:", 6) || !strncmp(c->url, "data:", 5)))
        snprintf(c->origin, sizeof c->origin, "%s", strncmp(c->url, "data:", 5) ? par->origin : "null");
    js_page_t *top = par;
    while (top->parent) top = top->parent;
    jsobj *g = c->realm->global;
    js_defn(g, "parent", win_for(c, par), PF_NOENUM);
    js_defn(g, "top", win_for(c, top), PF_NOENUM);
    js_defn(g, "frameElement", same_origin(c, par) ? jv_obj(wrap(par, iframe)) : JS_NULL, PF_NOENUM);
}

/* executa scripts em ordem; devolve false se está esperando um download */
static void net_start(js_page_t *p, const char *url, const char *method, const char *body, int blen, const char *ctype,
                      int kind, jsobj *target);

static bool pump_scripts(js_page_t *p) {
    while (p->spos < p->nscripts) {
        jscript_t *s = &p->scripts[p->spos];
        if (s->state == 3 || s->module) { p->spos++; continue; }
        if (s->url[0] && s->state < 2) {
            if (!strncmp(s->url, "file:", 5)) {
                char path[512];
                const char *q = s->url + 5;
                if (!strncmp(q, "//", 2)) q += 2;
                url_decode_path(q, path, sizeof path);
                vnode_t *v = vfs_lookup(path);
                if (v && !v->dir) { s->text = kmalloc(v->size + 1); if (s->text) { memcpy(s->text, v->data, v->size); s->len = (int)v->size; } }
                else { char b[600]; snprintf(b, sizeof b, "Falha ao carregar o script %s", s->url); js_console_log(3, b); p->errors++; }
                s->state = 2;
            } else if (!strncmp(s->url, "http", 4)) {
                if (s->state == 0) {
                    s->req = http_get(s->url);
                    s->state = s->req ? 1 : 2;
                    if (!s->req) { char b[600]; snprintf(b, sizeof b, "Falha ao iniciar o download de %s", s->url); js_console_log(3, b); }
                }
                if (s->state == 1) {
                    int st = http_poll(s->req);
                    if (st == 0) return false;
                    if (st > 0 && s->req->body && s->req->status < 400) {
                        usize ul;
                        s->text = charset_to_utf8(s->req->body, s->req->body_len, NULL, &ul);
                        s->len = (int)ul;
                    } else { char b[600]; snprintf(b, sizeof b, "Falha ao baixar o script %s (%s)", s->url, s->req->error); js_console_log(3, b); p->errors++; }
                    http_free(s->req);
                    s->req = NULL;
                    s->state = 2;
                }
            } else s->state = 2;
        }
        s->state = 3;
        int idx = p->spos++;
        if (s->url[0]) {
            /* o script pode inserir outros <script> e realocar p->scripts: nada de s depois daqui */
            char url[sizeof s->url];
            memcpy(url, s->url, sizeof url);
            if (s->text) exec_source(p, s->text, s->len, url, s->n);
        } else {
            node_t *t = s->n->first;
            if (t && t->type == N_TEXT) {
                char name[64];
                snprintf(name, sizeof name, "script inline %d", p->spos);
                exec_source(p, t->text, t->len, name, s->n);
            }
        }
        /* p->scripts pode ter sido realocado durante a execução: pelo índice, não por s */
        kfree(p->scripts[idx].text);
        p->scripts[idx].text = NULL;
        if (tick_busy() && p->spos < p->nscripts) return false;   /* o próximo script fica para o próximo tique */
    }
    /* scripts type="module": adiados (defer) e executados em ordem depois dos clássicos */
    while (p->mpos < p->nscripts) {
        jscript_t *s = &p->scripts[p->mpos];
        if (!s->module || s->state == 3) { p->mpos++; continue; }
        if (s->job == JS_UNDEF) {
            int idx = p->mpos;
            jsv job;
            if (s->url[0]) {
                char url[sizeof s->url];
                memcpy(url, s->url, sizeof url);
                job = js_module_start_script(p, url, NULL, 0);
            } else {
                node_t *t = s->n->first;
                job = js_module_start_script(p, p->url, t && t->type == N_TEXT ? t->text : "", t && t->type == N_TEXT ? t->len : 0);
            }
            p->scripts[idx].job = job;   /* a lista pode ter sido realocada: pelo índice */
            js_run_jobs();
        }
        if (js_module_job_state(p->scripts[p->mpos].job) == 0) return false;
        p->scripts[p->mpos].state = 3;
        p->mpos++;
    }
    return true;
}

void js_net_fetch_module(js_page_t *p, const char *url, jsobj *mod) {
    if (!p) { js_module_fetched(mod, NULL, 0, 0, "sem página"); return; }
    net_start(p, url, "GET", NULL, 0, NULL, 2, mod);
}

const char *js_page_base(js_page_t *p) { return p ? p->doc->base : ""; }

/* <img> do documento: todos ganham img_t (o pedido começa) para o load da janela esperar por eles */
static void scan_imgs(js_page_t *p, node_t *n) {
    for (node_t *c = n->first; c; c = c->next) {
        if (c->type != N_ELEM) continue;
        if (c->tag == T_IMG && !c->img) img_refresh(p, c);
        if (c->first) scan_imgs(p, c);
    }
}

static bool imgs_pending(js_page_t *p) {
    for (img_t *im = p->doc->images; im; im = im->next) {
        if (im->state != IMG_PENDING && im->state != IMG_LOADING) continue;
        for (int i = 0; i < im->nown; i++) if (im->own[i].n->img == im && is_connected(p, im->own[i].n)) return true;
    }
    return false;
}

/* eventos load/error de cada <img> (no documento ou não) e as promessas de img.decode() */
static void img_events(js_page_t *p) {
    for (img_t *im = p->doc->images; im; im = im->next) {
        if (im->state != IMG_OK && im->state != IMG_ERROR) continue;
        for (int i = 0; i < im->nown; i++) {
            if (im->own[i].fired) continue;
            im->own[i].fired = true;
            node_t *n = im->own[i].n;
            if (n->img == im) fire_simple(p, n, im->state == IMG_OK ? "load" : "error", false);
        }
    }
    if (!p->imgdec || !p->imgdec->alen) return;
    jsobj *keep = js_newarr(0);
    for (u32 i = 0; i + 1 < p->imgdec->alen; i += 2) {
        jsv el = js_arr_get(p->imgdec, i), pr = js_arr_get(p->imgdec, i + 1);
        node_t *n = node_of(el);
        img_t *im = n ? n->img : NULL;
        if (im && (im->state == IMG_PENDING || im->state == IMG_LOADING)) { js_arr_push(keep, el); js_arr_push(keep, pr); continue; }
        if (im && im->state == IMG_OK && im->surf) js_promise_resolve(jv_o(pr), JS_UNDEF);
        else {
            jsobj *e = js_newobj(p->realm->p_domexc ? p->realm->p_domexc : p->realm->p_err[E_ERROR]);
            js_defn(e, "name", jv_str(js_strz("EncodingError")), PF_NOENUM);
            js_defn(e, "message", jv_str(js_strz("a imagem não pôde ser decodificada")), PF_NOENUM);
            js_defn(e, "code", jv_int(0), PF_NOENUM);
            js_promise_reject(jv_o(pr), jv_obj(e));
        }
    }
    p->imgdec = keep;
    js_run_jobs();
}

static void maybe_load_events(js_page_t *p) {
    if (p->spos < p->nscripts || p->mpos < p->nscripts) return;
    if (!p->dcl) {
        p->dcl = true;
        fire_simple(p, p->doc->root, "DOMContentLoaded", true);
    }
    if (!p->img_scan) { p->img_scan = true; scan_imgs(p, p->doc->root); }
    img_events(p);
    if (!p->loaded && imgs_pending(p)) return;   /* o load da janela espera as imagens */
    if (!p->loaded && frames_loading(p->doc)) {   /* e os iframes (HTML 7.4.1: o load deles atrasa o do pai), até 15 s */
        if (!p->load_wait) p->load_wait = timer_ticks();
        if (timer_ticks() - p->load_wait < 15000) return;
    }
    if (!p->loaded) {
        p->loaded = true;
        fire_simple(p, NULL, "load", false);
    }
}

/* ============================================================ propriedades do DOM */
static bool keyis(jsstr *k, const char *s) { return k->len == strlen(s) && !memcmp(k->d, s, k->len); }

static jsv str_or_empty(const char *s) { return jv_str(s ? js_strz(s) : A[A_empty]); }

static jsv children_array(js_page_t *p, node_t *n, bool elems) {
    jsobj *a = js_newarr(0);
    for (node_t *c = n->first; c; c = c->next) if (!elems || c->type == N_ELEM) js_arr_push(a, jv_obj(wrap(p, c)));
    jsobj *pp = elems ? p->realm->p_hcoll : p->realm->p_nodelist;
    if (pp) a->proto = pp;
    return jv_obj(a);
}

static node_t *form_of(node_t *n) {
    for (node_t *q = n->parent; q; q = q->parent) if (q->type == N_ELEM && q->tag == T_FORM) return q;
    return NULL;
}

static jsv ctrl_value(node_t *n) {
    ctrl_t *c = n->ctrl;
    if (n->tag == T_SELECT) {
        if (c && c->nopts) return jv_str(js_strz(c->vals[CLAMP(c->sel, 0, c->nopts - 1)]));
        /* sem controle (fora do layout): a <option selected>, senão a primeira */
        node_t *first = NULL;
        for (node_t *o = n->first; o; o = o->next) {
            node_t *opts[2] = { o, NULL };
            if (o->type == N_ELEM && o->tag == T_OPTGROUP) opts[0] = o->first;
            for (node_t *q = opts[0]; q; q = o->tag == T_OPTGROUP ? q->next : NULL) {
                if (q->type != N_ELEM || q->tag != T_OPTION) continue;
                if (!first) first = q;
                if (node_attr(q, "selected")) { first = q; goto achou; }
            }
        }
    achou:
        if (!first) return jv_str(A[A_empty]);
        const char *v = node_attr(first, "value");
        if (v) return jv_str(js_strz(v));
        sbuf_t t = {0};
        node_text_content(first, &t);
        jsv r = jv_str(js_strn(t.p ? t.p : "", t.len));
        sb_free(&t);
        return r;
    }
    if (c && (c->kind == C_TEXT || c->kind == C_PASSWORD || c->kind == C_TEXTAREA || c->kind == C_HIDDEN)) return jv_str(js_strz(c->buf));
    if (n->tag == T_TEXTAREA) {
        sbuf_t t = {0};
        node_text_content(n, &t);
        jsv r = jv_str(js_strn(t.p ? t.p : "", t.len));
        sb_free(&t);
        return r;
    }
    const char *v = node_attr(n, "value");
    if (!v && n->tag == T_INPUT) {
        const char *ty = node_attr(n, "type");
        if (ty && (!strcasecmp(ty, "checkbox") || !strcasecmp(ty, "radio"))) return jv_str(js_strz("on"));
    }
    if (!v && n->tag == T_OPTION) {
        sbuf_t t = {0};
        node_text_content(n, &t);
        jsv r = jv_str(js_strn(t.p ? t.p : "", t.len));
        sb_free(&t);
        return r;
    }
    return str_or_empty(v);
}

static void set_ctrl_value(js_page_t *p, node_t *n, jsstr *v) {
    ctrl_t *c = n->ctrl;
    if (n->tag == T_SELECT) {
        if (c) for (int i = 0; i < c->nopts; i++) if (!strcmp(c->vals[i], v->d)) { c->sel = i; break; }
        for (node_t *o = n->first; o; o = o->next) {}
        p->dirty = true;
        return;
    }
    if (c && (c->kind == C_TEXT || c->kind == C_PASSWORD || c->kind == C_TEXTAREA || c->kind == C_HIDDEN)) {
        strncpy(c->buf, v->d, (usize)c->cap - 1);
        c->buf[c->cap - 1] = 0;
        p->dirty = true;
        return;
    }
    if (c && (c->kind == C_BUTTON || c->kind == C_SUBMIT || c->kind == C_RESET)) {
        strncpy(c->label, v->d, sizeof c->label - 1);
        c->label[sizeof c->label - 1] = 0;
    }
    if (n->tag == T_TEXTAREA) { set_text(p, n, v); return; }
    set_attr(p, n, "value", v->d, (int)v->len);
}

static bool ctrl_checked(node_t *n) { return n->ctrl ? n->ctrl->checked : node_attr(n, "checked") != NULL; }

static void set_checked(js_page_t *p, node_t *n, bool on) {
    ctrl_t *c = n->ctrl;
    if (c) {
        if (on && c->kind == C_RADIO) {
            const char *nm = node_attr(n, "name");
            doc_t *d = p->doc;
            for (int i = 0; i < d->nctrls; i++) {
                ctrl_t *o = d->ctrls[i];
                const char *on2 = node_attr(o->node, "name");
                if (o->kind == C_RADIO && o->form == c->form && nm && on2 && !strcmp(on2, nm)) o->checked = false;
            }
        }
        c->checked = on;
        p->dirty = true;
    } else if (on) set_attr(p, n, "checked", "", 0);
    else remove_attr(p, n, "checked");
}

static jsv geom(js_page_t *p, node_t *n, int what) {
    rect_acc r = node_rect(p, n);
    if (!r.any) return jv_int(0);
    switch (what) {
    case 0: return jv_int(r.x1 - r.x0);
    case 1: return jv_int(r.y1 - r.y0);
    case 2: return jv_int(r.x0);
    case 3: return jv_int(r.y0);
    }
    return jv_int(0);
}

static const char *bool_attrs[] = {"disabled", "hidden", "readonly", "required", "selected", "multiple", "autofocus", "open", NULL};
static const char *str_attrs[] = {"id", "title", "name", "placeholder", "lang", "alt", "rel", "target", "action", "method", "for", "role", NULL};

/* documento dono de um nó: o da página ou um criado por DOMParser/XHR */
static doc_t *doc_for(js_page_t *p, node_t *n) {
    node_t *top = n;
    while (top && top->parent) top = top->parent;
    if (top && top->odoc) return top->odoc;   /* a raiz (Document ou nó solto) sabe o seu documento */
    for (int i = 0; i < p->nxdocs; i++) if (p->xdocs[i]->root == top) return p->xdocs[i];
    return p->doc;
}

/* "adopt" (DOM 4.2.4): a subárvore inserida passa a ter o documento do novo pai */
static void adopt_tree(node_t *n, doc_t *d, int depth) {
    if (!d || n->odoc == d || depth > 512) return;
    n->odoc = d;
    for (node_t *c = n->first; c; c = c->next) adopt_tree(c, d, depth + 1);
    if (n->tcontent) adopt_tree(n->tcontent, d, depth + 1);
}

static node_t *attr_arg(jsv v);
static jsv set_attr_node(js_page_t *p, node_t *el, jsv av);
static jsv ns_arg(jsv v, const char **out);

/* NamedNodeMap de element.attributes (DOM 4.9.1): item, getNamedItem(NS), setNamedItem(NS), removeNamedItem(NS) */
NATIVE(nnm_item) {
    UNUSED_ARGS;
    if (!jv_isobj(thisv)) return JS_NULL;
    jsobj *a = jv_o(thisv);
    if (a->cls != CL_DATASET || a->u.host.extra != JS_TRUE) return js_throw_err(E_TYPE, "NamedNodeMap: objeto inválido");
    node_t *n = a->u.host.node;
    js_page_t *p = a->u.host.page;
    int m = self->u.nat.magic;
    int need = m == 2 || m == 6 ? 2 : 1;
    if (argc < need) return js_throw_err(E_TYPE, "NamedNodeMap: faltam argumentos");
    if (m == 1) {
        double i = js_tonum(ARG(0));
        if (js_pending()) return JS_EXC;
        if (i != i) i = 0;
        return i >= 0 && i < n->nattrs ? wrapv(p, attr_live(p, n, (int)i)) : JS_NULL;
    }
    if (m == 3 || m == 4) return set_attr_node(p, n, ARG(0));
    int i;
    if (m == 2 || m == 6) {
        const char *ns;
        if (ns_arg(ARG(0), &ns) == JS_EXC) return JS_EXC;
        jsstr *l = js_tostr(ARG(1));
        if (!l) return JS_EXC;
        i = attr_by_ns(n, ns, l->d);
    } else {
        jsstr *k = js_tostr(ARG(0));
        if (!k) return JS_EXC;
        i = attr_by_qname(n, k->d);
    }
    if (m == 0 || m == 2) return i >= 0 ? wrapv(p, attr_live(p, n, i)) : JS_NULL;
    if (i < 0) return js_throw_dom("NotFoundError", "removeNamedItem: o atributo não existe");
    node_t *an = attr_live(p, n, i);
    attr_remove_at(p, n, i);
    return wrapv(p, an);
}

static jsv node_get(jsobj *o, jsstr *k, bool *found) {
    js_page_t *p = o->u.host.page;
    node_t *n = o->u.host.node;
    doc_t *d = doc_for(p, n);
    *found = true;
    if (n->type == N_ATTR) {   /* Attr (DOM 4.9.2) */
        const char *local = n->pfx ? n->name + strlen(n->pfx) + 1 : n->name;
        if (keyis(k, "name") || keyis(k, "nodeName")) return jv_str(js_strz(n->name));
        if (keyis(k, "localName")) return jv_str(js_strz(local));
        if (keyis(k, "namespaceURI")) return n->nsuri ? jv_str(js_strz(n->nsuri)) : JS_NULL;
        if (keyis(k, "prefix")) return n->pfx ? jv_str(js_strz(n->pfx)) : JS_NULL;
        if (keyis(k, "value") || keyis(k, "nodeValue") || keyis(k, "textContent")) return jv_str(js_strz(attr_value_of(n)));
        if (keyis(k, "ownerElement")) return n->owner ? wrapv(p, n->owner) : JS_NULL;
        if (keyis(k, "specified")) return JS_TRUE;
        if (keyis(k, "nodeType")) return jv_int(2);
    }
    if (keyis(k, "nodeValue") && (n->type == N_ELEM || n->type == N_DOC)) return JS_NULL;   /* DOM 4.4: só Attr e CharacterData têm */
    if (keyis(k, "nodeType")) return jv_int(n->type == N_DOC ? 9 : n->type == N_TEXT ? 3 : n->type == N_COMMENT ? (n->name ? 7 : 8) : n->type == N_DOCTYPE ? 10 : n->tag == T_UNKNOWN && n->name && !strcmp(n->name, "#fragment") ? 11 : 1);
    if (n->type == N_ELEM && n->tag == T_UNKNOWN && n->name && !strcmp(n->name, "#fragment")) {   /* DocumentFragment e ShadowRoot */
        if (keyis(k, "nodeName")) return jv_str(js_strz("#document-fragment"));
        if (keyis(k, "tagName") || keyis(k, "localName") || keyis(k, "namespaceURI") || keyis(k, "prefix")) return JS_UNDEF;
        if (is_shadow_root(n)) {
            if (keyis(k, "host")) return wrapv(p, n->shadow);
            if (keyis(k, "mode")) return jv_str(js_strz(n->shadow_mode == 1 ? "open" : "closed"));
            if (keyis(k, "delegatesFocus") || keyis(k, "clonable") || keyis(k, "serializable")) return JS_FALSE;
            if (keyis(k, "slotAssignment")) return jv_str(js_strz("named"));
            if (keyis(k, "activeElement") || keyis(k, "fullscreenElement") || keyis(k, "pointerLockElement")) return JS_NULL;
        }
    }
    if (n->type == N_ELEM && n->tag == T_TEMPLATE && !n->ns && keyis(k, "content")) {
        node_t *f = html_template_content(d, n);
        return f ? wrapv(p, f) : JS_NULL;
    }
    if (n->type == N_ELEM && keyis(k, "shadowRoot")) return n->shadow && !is_shadow_root(n) && n->shadow->shadow_mode == 1 ? wrapv(p, n->shadow) : JS_NULL;
    if (n->type != N_DOC && keyis(k, "assignedSlot")) {   /* o <slot> da sombra do pai que recebe este nó */
        node_t *h = n->parent;
        if (!h || !h->shadow || is_shadow_root(h)) return JS_NULL;
        const char *want = n->type == N_ELEM ? node_attr(n, "slot") : NULL;
        if (!want) want = "";
        node_t *stk[256]; int sp = 0;
        for (node_t *c = h->shadow->first; c; c = c->next) if (sp < 256) stk[sp++] = c;
        node_t *found = NULL;
        while (sp && !found) {   /* busca em profundidade (a ordem entre irmãos não importa para achar o primeiro com o nome) */
            node_t *x = stk[--sp];
            if (x->type != N_ELEM) continue;
            if (x->name && !strcmp(x->name, "slot")) { const char *nm = node_attr(x, "name"); if (!strcmp(nm ? nm : "", want)) found = x; continue; }
            for (node_t *c = x->last; c; c = c->prev) if (sp < 256) stk[sp++] = c;
        }
        return found ? wrapv(p, found) : JS_NULL;
    }
    if (keyis(k, "parentNode")) return n->parent ? wrapv(p, n->parent) : JS_NULL;
    if (keyis(k, "parentElement")) return n->parent && n->parent->type == N_ELEM && !(n->parent->tag == T_UNKNOWN && n->parent->name && !strcmp(n->parent->name, "#fragment")) ? wrapv(p, n->parent) : JS_NULL;
    if (keyis(k, "firstChild")) return wrapv(p, n->first);
    if (keyis(k, "lastChild")) return wrapv(p, n->last);
    if (keyis(k, "nextSibling")) return wrapv(p, n->next);
    if (keyis(k, "previousSibling")) return wrapv(p, n->prev);
    if (keyis(k, "childNodes")) return children_array(p, n, false);
    if (keyis(k, "ownerDocument")) return n->type == N_DOC ? JS_NULL : d == p->doc ? jv_obj(p->document) : wrapv(p, d->root);
    if (n->tag == T_IFRAME && keyis(k, "srcdoc")) return str_or_empty(node_attr(n, "srcdoc"));
    if (n->tag == T_IMG) {
        bool c_ = keyis(k, "complete"), nw = keyis(k, "naturalWidth"), nh = keyis(k, "naturalHeight"), cs = keyis(k, "currentSrc");
        bool w_ = keyis(k, "width"), h_ = keyis(k, "height");
        if (c_ || nw || nh || cs || w_ || h_) {
            if (!n->img && (node_attr(n, "src") || node_attr(n, "srcset"))) img_refresh(p, n);
            img_t *im = n->img;
            bool ok = im && im->state == IMG_OK && im->surf;
            if (c_) return jv_bool(!im || im->state == IMG_OK || im->state == IMG_ERROR);
            if (nw) return jv_int(ok ? im->surf->w : 0);
            if (nh) return jv_int(ok ? im->surf->h : 0);
            if (cs) return jv_str(js_strz(im && strncmp(im->url, "about:invalid", 13) ? im->url : ""));
            /* largura/altura: tamanho exibido se estiver no layout; senão o atributo; senão o natural */
            if (is_connected(p, n)) { rect_acc r = node_rect(p, n); if (r.any) return jv_int(w_ ? r.x1 - r.x0 : r.y1 - r.y0); }
            const char *a = node_attr(n, w_ ? "width" : "height");
            if (a && isdigit((u8)*a)) return jv_int(atoi(a));
            return jv_int(ok ? (w_ ? im->surf->w : im->surf->h) : 0);
        }
        if (keyis(k, "srcset") || keyis(k, "sizes") || keyis(k, "decoding") || keyis(k, "loading")) return str_or_empty(node_attr(n, k->d));
        if (keyis(k, "crossOrigin")) { const char *v = node_attr(n, "crossorigin"); return v ? jv_str(js_strz(v)) : JS_NULL; }
    }
    if (n->tag == T_IFRAME && (keyis(k, "contentWindow") || keyis(k, "contentDocument"))) {
        js_page_t *c = frame_page(n);
        if (!c) return JS_NULL;
        if (keyis(k, "contentWindow")) return win_for(p, c);
        return same_origin(c, p) ? jv_obj(c->document) : JS_NULL;   /* mesma origem */
    }
    if (keyis(k, "isConnected")) return jv_bool(is_connected(p, n));
    if (n->type == N_DOCTYPE) {   /* DOM 4.6 */
        if (keyis(k, "name") || keyis(k, "nodeName")) return jv_str(js_strz(n->name ? n->name : ""));
        if (keyis(k, "publicId")) return jv_str(js_strz(node_doctype_id(n, false)));
        if (keyis(k, "systemId")) return jv_str(js_strz(node_doctype_id(n, true)));
        if (keyis(k, "textContent") || keyis(k, "nodeValue")) return JS_NULL;
    }
    if (keyis(k, "textContent") || keyis(k, "innerText")) {
        if (n->type == N_DOC) return JS_NULL;
        if (n->type == N_TEXT || n->type == N_COMMENT) return jv_str(js_strn(n->text, n->len));
        sbuf_t t = {0};
        node_text_content(n, &t);
        jsv r = jv_str(js_strn(t.p ? t.p : "", t.len));
        sb_free(&t);
        return r;
    }
    if (n->type == N_TEXT || n->type == N_COMMENT) {
        if (keyis(k, "data") || keyis(k, "nodeValue") || (n->type == N_TEXT && keyis(k, "wholeText"))) return jv_str(js_strn(n->text, n->len));
        if (keyis(k, "nodeName") || (n->name && keyis(k, "target")))
            return jv_str(js_strz(n->type == N_COMMENT ? (n->name ? n->name : "#comment") : "#text"));
        if (keyis(k, "length")) return jv_int((int)js_strn(n->text, n->len)->ulen);
        if (keyis(k, "nextElementSibling")) return wrapv(p, next_el(n));   /* NonDocumentTypeChildNode (DOM 4.2.7) */
        if (keyis(k, "previousElementSibling")) return wrapv(p, prev_el(n));
        *found = false;
        return JS_UNDEF;
    }
    if (n->type == N_DOC) {
        if (keyis(k, "body")) return wrapv(p, d->body);
        if (keyis(k, "head")) return wrapv(p, d->head);
        if (keyis(k, "documentElement")) {   /* DOM 4.5: o primeiro filho elemento (o script pode trocá-lo) */
            for (node_t *c = n->first; c; c = c->next) if (c->type == N_ELEM) return wrapv(p, c);
            return JS_NULL;
        }
        if (keyis(k, "doctype")) {
            for (node_t *c = n->first; c; c = c->next) if (c->type == N_DOCTYPE) return wrapv(p, c);
            return JS_NULL;
        }
        if (keyis(k, "title")) {   /* HTML 3.1.3: o texto do primeiro <title>, com os espaços juntados */
            node_t *t = node_find_tag(d->root, T_TITLE);
            if (!t) return jv_str(js_strz(d->title));
            sbuf_t tb = {0}, o = {0};
            node_text_content(t, &tb);
            bool sp = false;
            for (int i = 0; i < tb.len; i++) {
                char c = tb.p[i];
                if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f') { sp = o.len > 0; continue; }
                if (sp) { sb_putc(&o, ' '); sp = false; }
                sb_putc(&o, c);
            }
            jsv r = jv_str(js_strn(o.p ? o.p : "", o.len));
            sb_free(&tb);
            sb_free(&o);
            return r;
        }
        /* documentos sem contexto de navegação (DOMParser, createDocument...): URL próprio, sem location nem janela */
        if (keyis(k, "URL") || keyis(k, "documentURI")) return jv_str(js_strz(d == p->doc || !d->url[0] ? p->url : d->url));
        if (keyis(k, "location")) return d == p->doc ? jv_obj(p->location) : JS_NULL;
        if (keyis(k, "inputEncoding")) return jv_str(js_strz("UTF-8"));
        if (keyis(k, "compatMode")) {   /* HTML 13.2.6.4.1: sem <!DOCTYPE html> o documento HTML fica em quirks */
            bool std = d->xml;
            for (node_t *c = n->first; c && !std; c = c->next) if (c->type == N_DOCTYPE) std = true;
            return jv_str(js_strz(std || d != p->doc ? "CSS1Compat" : "BackCompat"));
        }
        if (keyis(k, "readyState")) return jv_str(js_strz(p->loaded || d->xml ? "complete" : p->dcl ? "interactive" : "loading"));
        if (keyis(k, "contentType")) return jv_str(js_strz(d->ctype[0] ? d->ctype : "text/html"));
        if (keyis(k, "xmlVersion")) return d->xml ? jv_str(js_strz("1.0")) : JS_NULL;
        if (keyis(k, "nodeName")) return jv_str(js_strz("#document"));
        if (keyis(k, "defaultView")) return d == p->doc ? jv_obj(p->realm->global) : JS_NULL;
        if (keyis(k, "cookie")) {
            /* http(s): o pote do sistema, sem os HttpOnly (o mesmo que o cliente HTTP manda); outros esquemas: só a página */
            if (!strncmp(d->url, "http://", 7) || !strncmp(d->url, "https://", 8)) {
                char *cb = kmalloc(8192);
                if (!cb) return jv_str(A[A_empty]);
                cookie_header(d->url, false, cookie_now(), cb, 8192);
                jsv r = jv_str(js_strz(cb));
                kfree(cb);
                return r;
            }
            return jv_str(js_strz(p->cookie));
        }
        if (keyis(k, "characterSet") || keyis(k, "charset")) return jv_str(js_strz("UTF-8"));
        if (keyis(k, "referrer")) return jv_str(A[A_empty]);
        if (keyis(k, "domain")) {
            const char *o = strstr(p->origin, "://");
            char h[256] = "";
            if (o) { snprintf(h, sizeof h, "%s", o + 3); char *c = strchr(h, ':'); if (c) *c = 0; }
            return jv_str(js_strz(h));
        }
        if (keyis(k, "featurePolicy") || keyis(k, "permissionsPolicy")) return jv_obj(fpol_of(p));
        if (keyis(k, "fullscreenEnabled")) return jv_bool(policy_allows(p, "fullscreen", NULL));
        if (keyis(k, "currentScript")) return wrapv(p, p->cur_script);
        if (keyis(k, "activeElement")) return wrapv(p, p->focus ? p->focus : d->body);
        if (keyis(k, "children")) return children_array(p, n, true);
        if (keyis(k, "childElementCount")) { int c = 0; for (node_t *q = n->first; q; q = q->next) if (q->type == N_ELEM) c++; return jv_int(c); }
        if (keyis(k, "firstElementChild")) { for (node_t *q = n->first; q; q = q->next) if (q->type == N_ELEM) return wrapv(p, q); return JS_NULL; }
        if (keyis(k, "lastElementChild")) { for (node_t *q = n->last; q; q = q->prev) if (q->type == N_ELEM) return wrapv(p, q); return JS_NULL; }
        if (keyis(k, "forms") || keyis(k, "images") || keyis(k, "links") || keyis(k, "scripts")) {
            const char *q = keyis(k, "forms") ? "form" : keyis(k, "images") ? "img" : keyis(k, "links") ? "a[href], area[href]" : "script";
            return qs_fixed(p, n, q);
        }
        if (keyis(k, "hidden")) return JS_FALSE;
        if (keyis(k, "visibilityState")) return jv_str(js_strz("visible"));
        *found = false;
        return JS_UNDEF;
    }
    /* elementos */
    if (n->pfx && (keyis(k, "tagName") || keyis(k, "nodeName") || keyis(k, "prefix") || keyis(k, "localName"))) {
        if (keyis(k, "prefix")) return jv_str(js_strz(n->pfx));
        if (keyis(k, "localName")) return jv_str(js_strz(n->name));
        char q[256];
        int ql = snprintf(q, sizeof q, "%s:%s", n->pfx, n->name);
        if (ql >= (int)sizeof q) ql = (int)sizeof q - 1;
        bool up = n->ns == 0 && !(n->odoc && n->odoc->ctype[0] && js_mime_is_xml(n->odoc->ctype));
        if (up) for (int i = 0; i < ql; i++) q[i] = (char)toupper((u8)q[i]);
        return jv_str(js_strn(q, ql));
    }
    if ((keyis(k, "tagName") || keyis(k, "nodeName")) && n->ns) return jv_str(js_strz(n->name));   /* SVG e XML: caixa original */
    if (keyis(k, "namespaceURI")) {
        if (n->nsuri) return *n->nsuri ? jv_str(js_strz(n->nsuri)) : JS_NULL;
        return jv_str(js_strz(n->ns == 1 ? "http://www.w3.org/2000/svg" : "http://www.w3.org/1999/xhtml"));
    }
    if (n->ns == 2 && (keyis(k, "localName") || keyis(k, "prefix"))) {
        const char *c = n->noprefix ? NULL : strchr(n->name, ':');
        if (keyis(k, "prefix")) return c ? jv_str(js_strn(n->name, (int)(c - n->name))) : JS_NULL;
        return jv_str(js_strz(c ? c + 1 : n->name));
    }
    if (keyis(k, "prefix")) return JS_NULL;
    if ((keyis(k, "tagName") || keyis(k, "nodeName")) && n->odoc && n->odoc->ctype[0] && js_mime_is_xml(n->odoc->ctype))
        return jv_str(js_strz(n->name));   /* "HTML-uppercased qualified name" só num documento HTML */
    if (keyis(k, "tagName") || keyis(k, "nodeName")) {   /* "HTML-uppercased": só ASCII, o nome inteiro */
        int nl = (int)strlen(n->name);
        char sb[64], *up = nl < (int)sizeof sb ? sb : kmalloc((usize)nl + 1);
        if (!up) return js_throw_err(E_RANGE, "sem memória");
        for (int i = 0; i < nl; i++) up[i] = (char)toupper((u8)n->name[i]);
        jsv r = jv_str(js_strn(up, nl));
        if (up != sb) kfree(up);
        return r;
    }
    if (keyis(k, "localName")) return jv_str(js_strz(n->name));
    if (keyis(k, "className")) return str_or_empty(node_attr(n, "class"));
    if (keyis(k, "classList")) return jv_obj(mkhost(p, CL_CLASSLIST, p->realm->p_classlist, n));
    if (keyis(k, "style")) return jv_obj(mkhost(p, CL_STYLE, p->realm->p_style, n));
    if (keyis(k, "dataset")) return jv_obj(mkhost(p, CL_DATASET, p->realm->p_object, n));
    if (keyis(k, "innerHTML") || keyis(k, "outerHTML")) {
        sbuf_t sb = {0};
        serialize(&sb, n, keyis(k, "outerHTML"));
        jsv r = jv_str(js_strn(sb.p ? sb.p : "", sb.len));
        sb_free(&sb);
        return r;
    }
    if (keyis(k, "children")) return children_array(p, n, true);
    if (keyis(k, "childElementCount")) { int c = 0; for (node_t *q = n->first; q; q = q->next) if (q->type == N_ELEM) c++; return jv_int(c); }
    if (keyis(k, "firstElementChild")) { for (node_t *q = n->first; q; q = q->next) if (q->type == N_ELEM) return wrapv(p, q); return JS_NULL; }
    if (keyis(k, "lastElementChild")) { for (node_t *q = n->last; q; q = q->prev) if (q->type == N_ELEM) return wrapv(p, q); return JS_NULL; }
    if (keyis(k, "nextElementSibling")) return wrapv(p, next_el(n));
    if (keyis(k, "previousElementSibling")) return wrapv(p, prev_el(n));
    if (keyis(k, "value")) return ctrl_value(n);
    if (n->tag == T_OPTION && !n->ns) {   /* HTMLOptionElement (HTML 4.10.10) */
        if (keyis(k, "defaultSelected")) return jv_bool(node_attr(n, "selected") != NULL);
        if (keyis(k, "text") || keyis(k, "label")) {
            const char *l = keyis(k, "label") ? node_attr(n, "label") : NULL;
            if (l && *l) return jv_str(js_strz(l));
            sbuf_t tb = {0}, o = {0};
            node_text_content(n, &tb);
            bool sp = false;
            for (int i = 0; i < tb.len; i++) {
                char c = tb.p[i];
                if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f') { sp = o.len > 0; continue; }
                if (sp) { sb_putc(&o, ' '); sp = false; }
                sb_putc(&o, c);
            }
            jsv r = jv_str(js_strn(o.p ? o.p : "", o.len));
            sb_free(&tb);
            sb_free(&o);
            return r;
        }
        if (keyis(k, "index")) {
            node_t *sel = n->parent;
            if (sel && sel->type == N_ELEM && sel->tag == T_OPTGROUP) sel = sel->parent;
            if (!sel || sel->type != N_ELEM || sel->tag != T_SELECT) return jv_int(0);
            int i = 0;
            for (node_t *q = sel->first; q; q = q->next) {
                if (q == n) return jv_int(i);
                if (q->type != N_ELEM) continue;
                if (q->tag == T_OPTION) i++;
                else if (q->tag == T_OPTGROUP) for (node_t *g2 = q->first; g2; g2 = g2->next) { if (g2 == n) return jv_int(i); if (g2->type == N_ELEM && g2->tag == T_OPTION) i++; }
            }
            return jv_int(0);
        }
    }
    if (keyis(k, "checked")) return jv_bool(ctrl_checked(n));
    if (keyis(k, "defaultValue")) return str_or_empty(node_attr(n, "value"));
    if (keyis(k, "selectedIndex")) return jv_int(n->ctrl ? n->ctrl->sel : 0);
    if (keyis(k, "type")) {
        const char *t = node_attr(n, "type");
        if (n->tag == T_INPUT) return jv_str(js_strz(t && *t ? t : "text"));
        if (n->tag == T_BUTTON) return jv_str(js_strz(t && *t ? t : "submit"));
        if (n->tag == T_SELECT) return jv_str(js_strz("select-one"));
        if (n->tag == T_TEXTAREA) return jv_str(js_strz("textarea"));
        return str_or_empty(t);
    }
    if (keyis(k, "href") || keyis(k, "src")) {
        const char *v = node_attr(n, k->d);
        if (!v) return jv_str(A[A_empty]);
        char abs[1024];
        url_resolve(d->base, v, abs, sizeof abs);
        return jv_str(js_strz(abs));
    }
    if (keyis(k, "form")) return wrapv(p, form_of(n));
    if (keyis(k, "elements") && n->tag == T_FORM)   /* HTML 4.10.3: os "listed elements" (sem o input image) */
        return qs_fixed(p, n, "button, fieldset, input:not([type=image i]), object, output, select, textarea");
    if (keyis(k, "options") && n->tag == T_SELECT) return qs_fixed(p, n, "select > option, select > optgroup > option");
    if (keyis(k, "offsetWidth") || keyis(k, "clientWidth") || keyis(k, "scrollWidth")) return geom(p, n, 0);
    if (keyis(k, "offsetHeight") || keyis(k, "clientHeight") || keyis(k, "scrollHeight")) return geom(p, n, 1);
    if (keyis(k, "offsetLeft")) return geom(p, n, 2);
    if (keyis(k, "offsetTop")) return geom(p, n, 3);
    if (keyis(k, "scrollTop") || keyis(k, "scrollLeft")) return jv_int(0);
    if (keyis(k, "tabIndex")) { const char *v = node_attr(n, "tabindex"); return jv_int(v ? atoi(v) : -1); }
    if (keyis(k, "attributes")) {
        jsobj *a = mkhost(p, CL_DATASET, p->realm->p_nnm ? p->realm->p_nnm : p->realm->p_object, n);
        a->u.host.extra = JS_TRUE;
        return jv_obj(a);
    }
    for (int i = 0; bool_attrs[i]; i++) if (keyis(k, bool_attrs[i])) return jv_bool(node_attr(n, bool_attrs[i]) != NULL);
    if (keyis(k, "htmlFor")) return str_or_empty(node_attr(n, "for"));
    for (int i = 0; str_attrs[i]; i++) if (keyis(k, str_attrs[i])) return str_or_empty(node_attr(n, str_attrs[i]));
    if (k->len > 2 && k->d[0] == 'o' && k->d[1] == 'n') return get_prop_handler(p, jv_obj(o), js_strz(k->d + 2));
    *found = false;
    return JS_UNDEF;
}

static int node_set(jsobj *o, jsstr *k, jsv v) {
    js_page_t *p = o->u.host.page;
    node_t *n = o->u.host.node;
    doc_t *d = p->doc;
    if (n->type == N_ATTR && (keyis(k, "value") || keyis(k, "nodeValue") || keyis(k, "textContent"))) {
        /* "set an existing attribute value": solto, guarda; com dono, "change an attribute" (DOM 4.9.2) */
        jsstr *s = keyis(k, "value") ? js_tostr(v) : jv_isnullish(v) ? A[A_empty] : js_tostr(v);
        if (!s) return -1;
        int i = attr_index_of(n);
        if (i >= 0) attr_change_at(p, n->owner, i, s->d, (int)s->len);
        else {
            doc_t *ad = n->odoc ? n->odoc : d;
            n->text = arena_strndup(&ad->arena, s->d, (int)s->len);
            n->len = (int)s->len;
        }
        return 1;
    }
    if (n->type == N_ATTR && (keyis(k, "name") || keyis(k, "localName") || keyis(k, "namespaceURI") || keyis(k, "prefix") ||
                              keyis(k, "ownerElement") || keyis(k, "specified"))) return 1;   /* só leitura */
    if (k->len > 2 && k->d[0] == 'o' && k->d[1] == 'n' && n->type != N_TEXT && n->type != N_COMMENT) {
        set_prop_handler(p, jv_obj(o), js_strz(k->d + 2), v);
        return 1;
    }
    if (keyis(k, "textContent") || keyis(k, "innerText") || ((n->type == N_TEXT || n->type == N_COMMENT) && (keyis(k, "data") || keyis(k, "nodeValue")))) {
        if (n->type == N_DOC) return 1;
        /* data e innerText: [LegacyNullToEmptyString] (só null vira ""); textContent e nodeValue: DOMString? */
        bool lnull = keyis(k, "data") || keyis(k, "innerText");
        jsstr *s = (lnull ? v == JS_NULL : jv_isnullish(v)) ? A[A_empty] : js_tostr(v);
        if (!s) return -1;
        set_text(p, n, s);
        return 1;
    }
    if (n->type == N_TEXT || n->type == N_COMMENT) return 0;
    if (n->type == N_DOCTYPE) return (keyis(k, "textContent") || keyis(k, "nodeValue")) ? 1 : 0;
    if (n->type == N_DOC) {
        if (keyis(k, "title")) {
            jsstr *s = js_tostr(v);
            if (!s) return -1;
            strncpy(d->title, s->d, sizeof d->title - 1);
            d->title[sizeof d->title - 1] = 0;
            node_t *t = node_find_tag(d->head, T_TITLE);
            if (t) set_text(p, t, s);
            p->dirty = true;
            return 1;
        }
        if (keyis(k, "cookie")) {
            jsstr *s = js_tostr(v);
            if (!s) return -1;
            if (!strncmp(d->url, "http://", 7) || !strncmp(d->url, "https://", 8)) {
                cookie_store(d->url, s->d, false, cookie_now());
                return 1;
            }
            const char *semi = strchr(s->d, ';');
            int l = semi ? (int)(semi - s->d) : (int)s->len;
            int cl = (int)strlen(p->cookie);
            if (cl + l + 3 < (int)sizeof p->cookie) {
                if (cl) { strcat(p->cookie, "; "); cl += 2; }
                memcpy(p->cookie + cl, s->d, (usize)l);
                p->cookie[cl + l] = 0;
            }
            return 1;
        }
        if (keyis(k, "location")) { jsstr *s = js_tostr(v); if (!s) return -1; url_resolve(d->base, s->d, p->nav, sizeof p->nav); p->nav_pending = true; return 1; }
        return 0;
    }
    if (keyis(k, "innerHTML")) {
        jsstr *s = jv_isnullish(v) ? A[A_empty] : js_tostr(v);
        if (!s) return -1;
        js_mo_batch(1);
        remove_children(p, n);
        if (n->tag == T_TEMPLATE && !n->ns && n->tcontent) remove_children(p, n->tcontent);   /* o conteúdo do template */
        if (n->tag == T_SCRIPT || n->tag == T_STYLE || n->tag == T_TEXTAREA) {
            if (s->len) { node_t *t = new_text(d, s->d, (int)s->len); if (t) insert_before(n, t, NULL); }
        } else if (n->ns) {
            html_svg_fragment(d, n, s->d, (int)s->len, &d->node_count);   /* conteúdo SVG e XML é XML */
            if (n->ns == 2) xml_adopt(n, n->nsuri);
            for (node_t *c = n->first; c; c = c->next) js_mo_child(n, c, NULL, c->prev, c->next);
        } else {
            html_parse_fragment(d, n, s->d, (int)s->len);
            for (node_t *c = n->first; c; c = c->next) js_mo_child(n, c, NULL, c->prev, c->next);   /* o parser liga direto */
        }
        js_mo_batch(-1);
        for (node_t *c = n->first; c; c = c->next) after_insert_html(p, c);
        if (ce_count) ce_html_inserted(p, n);
        page_dirty(p, n);
        return 1;
    }
    if (keyis(k, "outerHTML")) {
        jsstr *s = js_tostr(v);
        if (!s) return -1;
        if (!n->parent) return 1;
        node_t *tmp = new_elem(d, "div", 3);
        if (!tmp) return 1;
        html_parse_fragment(d, tmp, s->d, (int)s->len);
        node_t *par = n->parent;
        js_mo_batch(1);
        while (tmp->first) { node_t *c = tmp->first; insert_before(par, c, n); after_insert_html(p, c); }
        detach(n);
        js_mo_batch(-1);
        page_dirty(p, par);
        return 1;
    }
    if (keyis(k, "className")) { jsstr *s = js_tostr(v); if (!s) return -1; set_attr(p, n, "class", s->d, (int)s->len); return 1; }
    if (keyis(k, "value")) { jsstr *s = jv_isnullish(v) ? A[A_empty] : js_tostr(v); if (!s) return -1; set_ctrl_value(p, n, s); return 1; }
    if (keyis(k, "checked")) { set_checked(p, n, js_truthy(v)); return 1; }
    if (n->tag == T_OPTION && !n->ns) {
        if (keyis(k, "defaultSelected")) { if (js_truthy(v)) set_attr(p, n, "selected", "", 0); else remove_attr(p, n, "selected"); return 1; }
        if (keyis(k, "text")) { jsstr *s = js_tostr(v); if (!s) return -1; set_text(p, n, s); return 1; }
        if (keyis(k, "label")) { jsstr *s = js_tostr(v); if (!s) return -1; set_attr(p, n, "label", s->d, (int)s->len); return 1; }
    }
    if (keyis(k, "selectedIndex")) { if (n->ctrl) { n->ctrl->sel = (int)js_tointeger(v); p->dirty = true; } return 1; }
    if (keyis(k, "style")) { jsstr *s = js_tostr(v); if (!s) return -1; set_attr(p, n, "style", s->d, (int)s->len); return 1; }
    if (keyis(k, "htmlFor")) { jsstr *s = js_tostr(v); if (!s) return -1; set_attr(p, n, "for", s->d, (int)s->len); return 1; }
    for (int i = 0; bool_attrs[i]; i++) if (keyis(k, bool_attrs[i])) {
        if (js_truthy(v)) set_attr(p, n, bool_attrs[i], "", 0); else remove_attr(p, n, bool_attrs[i]);
        return 1;
    }
    if (n->tag == T_IFRAME && keyis(k, "srcdoc")) { jsstr *s = js_tostr(v); if (!s) return -1; set_attr(p, n, "srcdoc", s->d, (int)s->len); return 1; }
    if (n->tag == T_IMG && (keyis(k, "width") || keyis(k, "height"))) {
        double x = js_tonum(v);
        if (js_pending()) return -1;
        char b[16];
        snprintf(b, sizeof b, "%u", x == x && x >= 0 && x < 2147483647.0 ? (u32)x : 0u);
        set_attr(p, n, keyis(k, "width") ? "width" : "height", b, (int)strlen(b));
        return 1;
    }
    if (n->tag == T_IMG && (keyis(k, "srcset") || keyis(k, "sizes") || keyis(k, "crossOrigin") || keyis(k, "decoding") || keyis(k, "loading"))) {
        jsstr *s = js_tostr(v);
        if (!s) return -1;
        char an[16];
        snprintf(an, sizeof an, "%s", keyis(k, "crossOrigin") ? "crossorigin" : k->d);
        set_attr(p, n, an, s->d, (int)s->len);
        return 1;
    }
    if (keyis(k, "href") || keyis(k, "src") || keyis(k, "type") || keyis(k, "tabIndex")) {
        jsstr *s = js_tostr(v);
        if (!s) return -1;
        set_attr(p, n, keyis(k, "tabIndex") ? "tabindex" : k->d, s->d, (int)s->len);
        return 1;
    }
    for (int i = 0; str_attrs[i]; i++) if (keyis(k, str_attrs[i])) {
        jsstr *s = js_tostr(v);
        if (!s) return -1;
        set_attr(p, n, str_attrs[i], s->d, (int)s->len);
        return 1;
    }
    if (keyis(k, "scrollTop") || keyis(k, "scrollLeft")) return 1;
    return 0;
}

/* ---------------------------------------------------------------- getComputedStyle (CSSOM 9: valor resolvido) */
static box_t *find_box(box_t *b, node_t *n, int depth);
static void fmt_px(char *b, int cap, float v) {
    char t[32];
    snprintf(t, sizeof t, "%.3f", (double)v);
    int l = (int)strlen(t);
    while (l > 0 && t[l - 1] == '0') t[--l] = 0;
    if (l > 0 && t[l - 1] == '.') t[--l] = 0;
    if (!strcmp(t, "-0")) strcpy(t, "0");
    snprintf(b, (usize)cap, "%spx", t);
}

static void fmt_color(char *b, int cap, u32 c) {
    if (C_A(c) == 255) { snprintf(b, (usize)cap, "rgb(%u, %u, %u)", (c >> 16) & 255, (c >> 8) & 255, c & 255); return; }
    if (C_A(c) == 0) { snprintf(b, (usize)cap, "rgba(0, 0, 0, 0)"); return; }
    u32 m = (C_A(c) * 1000 + 127) / 255, m2 = (C_A(c) * 100 + 127) / 255;
    char a[8];
    if ((m2 * 255 + 50) / 100 == C_A(c)) snprintf(a, sizeof a, "0.%02u", m2);
    else snprintf(a, sizeof a, "0.%03u", m);
    int l = (int)strlen(a);
    while (l > 2 && a[l - 1] == '0') a[--l] = 0;
    snprintf(b, (usize)cap, "rgba(%u, %u, %u, %s)", (c >> 16) & 255, (c >> 8) & 255, c & 255, a);
}

static float root_fs(js_page_t *p) {
    for (node_t *c = p->doc->root->first; c; c = c->next) if (c->type == N_ELEM && c->st) return c->st->size;
    return 16;
}

/* valor em cascata com os comprimentos de cada termo em px e a cor em rgb() (o que os navegadores devolvem) */
static jsv computed_cascade(js_page_t *p, node_t *n, const char *prop) {
    char v[1024];
    float vw = (float)(p->vw ? p->vw : 1024), vh = (float)(p->vh ? p->vh : 640);
    css_cascaded(n, p->doc->sheet, prop, v, sizeof v, vw, vh);
    if (prop[0] == '-' && prop[1] == '-') {   /* personalizada: o texto como está, sem espaços nas pontas */
        const char *s = v;
        while (isspace((u8)*s)) s++;
        int l = (int)strlen(s);
        while (l > 0 && isspace((u8)s[l - 1])) l--;
        return jv_str(js_strn(s, l));
    }
    u32 col;
    if (v[0] && strcasecmp(v, "transparent") && css_color(v, &col)) { char b[48]; fmt_color(b, sizeof b, col); return jv_str(js_strz(b)); }
    if (!strcasecmp(v, "currentcolor") && n->st) { char b[48]; fmt_color(b, sizeof b, n->st->color); return jv_str(js_strz(b)); }
    if (!strcasecmp(v, "transparent")) return jv_str(js_strz("rgba(0, 0, 0, 0)"));
    float fs = n->st ? n->st->size : 16, rfs = root_fs(p);
    sbuf_t sb = {0};
    const char *q = v;
    while (*q) {
        if (isspace((u8)*q) || *q == ',' || *q == '/') { sb_putc(&sb, *q++); continue; }
        const char *s = q;
        int lvl = 0;
        while (*q && (lvl || !(isspace((u8)*q) || *q == ',' || *q == '/'))) { if (*q == '(') lvl++; else if (*q == ')') lvl--; q++; }
        char t[96];
        int tl = (int)(q - s);
        float px;
        bool unit = tl > 0 && tl < (int)sizeof t && isalpha((u8)s[tl - 1]) && (isdigit((u8)s[0]) || s[0] == '.' || s[0] == '-');
        if (unit) { memcpy(t, s, (usize)tl); t[tl] = 0; }
        bool mathf = tl > 4 && tl < (int)sizeof t && (!strncasecmp(s, "calc(", 5) || !strncasecmp(s, "min(", 4) || !strncasecmp(s, "max(", 4) || !strncasecmp(s, "clamp(", 6));
        if (mathf) { memcpy(t, s, (usize)tl); t[tl] = 0; }
        if (unit && css_len_px(t, fs, rfs, vw, vh, &px)) { fmt_px(t, sizeof t, px); sb_puts(&sb, t); }
        else if (mathf && css_calc_text(t, fs, rfs, vw, vh, t, sizeof t)) sb_puts(&sb, t);
        else if (tl > 1 && (s[0] == '.' || (s[0] == '-' && s[1] == '.'))) {   /* .5 -> 0.5 (serialização de <number>) */
            if (s[0] == '-') { sb_puts(&sb, "-0"); sb_putn(&sb, s + 1, tl - 1); }
            else { sb_putc(&sb, '0'); sb_putn(&sb, s, tl); }
        } else sb_putn(&sb, s, tl);
    }
    /* sombras: a cor de cada sombra vai para a frente, em rgb() (ordem canônica de box-shadow/text-shadow) */
    if ((!strcmp(prop, "text-shadow") || !strcmp(prop, "box-shadow")) && sb.p && strcasecmp(sb.p, "none")) {
        sbuf_t o = {0};
        const char *q2 = sb.p;
        while (*q2) {
            const char *ie = q2;
            int lvl = 0;
            while (*ie && (lvl || *ie != ',')) { if (*ie == '(') lvl++; else if (*ie == ')') lvl--; ie++; }
            char colb[48] = "";
            sbuf_t rest = {0};
            for (const char *a = q2; a < ie;) {
                while (a < ie && isspace((u8)*a)) a++;
                if (a >= ie) break;
                const char *s = a;
                int l2 = 0;
                while (a < ie && (l2 || !isspace((u8)*a))) { if (*a == '(') l2++; else if (*a == ')') l2--; a++; }
                char t[96];
                int tl = (int)(a - s);
                snprintf(t, sizeof t, "%.*s", tl < 95 ? tl : 95, s);
                u32 cc;
                if (!colb[0] && !isdigit((u8)t[0]) && t[0] != '-' && t[0] != '.' && strcasecmp(t, "inset") && css_color(t, &cc)) fmt_color(colb, sizeof colb, cc);
                else { if (rest.len) sb_putc(&rest, ' '); sb_puts(&rest, t); }
            }
            if (!colb[0]) fmt_color(colb, sizeof colb, n->st ? n->st->color : 0xFF000000u);
            if (o.len) sb_puts(&o, ", ");
            sb_puts(&o, colb);
            if (rest.len) { sb_putc(&o, ' '); sb_putn(&o, rest.p, rest.len); }
            sb_free(&rest);
            q2 = *ie ? ie + 1 : ie;
        }
        sb_free(&sb);
        sb = o;
    }
    jsv r = jv_str(js_strn(sb.p ? sb.p : "", sb.len));
    sb_free(&sb);
    return r;
}

static jsv computed_get(js_page_t *p, node_t *n, const char *prop) {
    style_t *st = n->st;
    char b[64];
    if (!strcmp(prop, "display")) {
        static const char *dn[] = {"inline", "block", "inline-block", "list-item", "none", "table", "inline-table", "table-row-group", "table-row", "table-cell", "table-caption", "table-column"};
        if (st && st->display != D_NONE && st->contents) return jv_str(js_strz("contents"));
        if (st && (st->grid || st->flex) && (st->display == D_BLOCK || st->display == D_INLINE_BLOCK))
            return jv_str(js_strz(st->display == D_INLINE_BLOCK ? (st->grid ? "inline-grid" : "inline-flex") : (st->grid ? "grid" : "flex")));
        return jv_str(js_strz(st && st->display < ARRAY_LEN(dn) ? dn[st->display] : "inline"));
    }
    if (!st) return computed_cascade(p, n, prop);
    if (!strcmp(prop, "color")) { fmt_color(b, sizeof b, st->color); return jv_str(js_strz(b)); }
    if (!strcmp(prop, "background-color")) { fmt_color(b, sizeof b, st->bg); return jv_str(js_strz(b)); }
    if (!strcmp(prop, "font-size")) { fmt_px(b, sizeof b, st->size); return jv_str(js_strz(b)); }
    if (!strcmp(prop, "font-weight")) {   /* número (CSS Fonts 4, 2.2): normal 400, bold 700; bolder/lighter pela tabela */
        char v[64];
        css_cascaded(n, p->doc->sheet, prop, v, sizeof v, 0, 0);
        static const int wv[] = {400, 500, 600, 700};
        if (!v[0] || !strcasecmp(v, "normal")) strcpy(v, "400");
        else if (!strcasecmp(v, "bold")) strcpy(v, "700");
        else if (!isdigit((u8)v[0])) snprintf(v, sizeof v, "%d", wv[st->weight < 4 ? st->weight : 0]);
        return jv_str(js_strz(v));
    }
    if (!strcmp(prop, "font-style")) return jv_str(js_strz(st->italic ? "italic" : "normal"));
    if (!strcmp(prop, "position")) {
        static const char *pn[] = {"static", "relative", "absolute", "fixed", "sticky"};
        return jv_str(js_strz(st->position < 5 ? pn[st->position] : "static"));
    }
    if (!strcmp(prop, "line-height")) {
        if (st->lh_mode == 0) return jv_str(js_strz("normal"));
        fmt_px(b, sizeof b, st->lh_mode == 1 ? st->lh * st->size : st->lh);
        return jv_str(js_strz(b));
    }
    if (!strcmp(prop, "box-sizing")) return jv_str(js_strz(st->border_box ? "border-box" : "content-box"));
    if (!strcmp(prop, "row-gap") || !strcmp(prop, "column-gap")) {
        float g = prop[0] == 'r' ? st->gap_row : st->gap_col;
        if (g <= 0 && !st->flex && !st->grid) return jv_str(js_strz("normal"));
        fmt_px(b, sizeof b, g);
        return jv_str(js_strz(b));
    }
    if (!strncmp(prop, "border-", 7) && strstr(prop, "-color")) {
        static const char *sd[] = {"top", "right", "bottom", "left"};
        for (int i = 0; i < 4; i++) if (!strncmp(prop + 7, sd[i], strlen(sd[i])) && !strcmp(prop + 7 + strlen(sd[i]), "-color")) {
            fmt_color(b, sizeof b, st->bc[i]); return jv_str(js_strz(b));
        }
    }
    /* caixa: margens, paddings, bordas e tamanho são os valores usados do layout */
    box_t *bx = p->doc->rootbox && st->display != D_NONE ? find_box(p->doc->rootbox, n, 0) : NULL;
    if (bx) {
        static const char *sd[] = {"top", "right", "bottom", "left"};
        for (int i = 0; i < 4; i++) {
            char nm[40];
            snprintf(nm, sizeof nm, "margin-%s", sd[i]);
            if (!strcmp(prop, nm)) { fmt_px(b, sizeof b, bx->m[i]); return jv_str(js_strz(b)); }
            snprintf(nm, sizeof nm, "padding-%s", sd[i]);
            if (!strcmp(prop, nm)) { fmt_px(b, sizeof b, bx->p[i]); return jv_str(js_strz(b)); }
            snprintf(nm, sizeof nm, "border-%s-width", sd[i]);
            if (!strcmp(prop, nm)) { fmt_px(b, sizeof b, bx->b[i]); return jv_str(js_strz(b)); }
        }
        /* left/top de caixa posicionada: o deslocamento usado até o bloco de contenção (CSSOM 9, valor resolvido) */
        if ((st->position == 2 || st->position == 3) && (!strcmp(prop, "left") || !strcmp(prop, "top"))) {
            bool l = prop[0] == 'l';
            float cb = 0;
            if (st->position == 2)
                for (node_t *a = n->parent; a && a->type == N_ELEM; a = a->parent)
                    if (a->st && a->st->position) {
                        box_t *ab = find_box(p->doc->rootbox, a, 0);
                        if (ab) cb = l ? ab->x + ab->b[3] : ab->y + ab->b[0];
                        break;
                    }
            if (st->position == 3) cb = l ? 0 : (float)p->scroll;
            fmt_px(b, sizeof b, (l ? bx->x - bx->m[3] : bx->y - bx->m[0]) - cb);
            return jv_str(js_strz(b));
        }
        /* inset de caixa relativa: o valor usado (CSSOM 9). % sobre o bloco de contenção (o conteúdo do pai);
           auto vira o oposto negado, ou 0px (CSS 2.2 9.4.3) */
        if (st->position == 1 && (!strcmp(prop, "top") || !strcmp(prop, "bottom") || !strcmp(prop, "left") || !strcmp(prop, "right"))) {
            bool vert = prop[0] == 't' || prop[0] == 'b';
            const char *opp = !strcmp(prop, "top") ? "bottom" : !strcmp(prop, "bottom") ? "top" : !strcmp(prop, "left") ? "right" : "left";
            float basis = 0;
            box_t *pb = n->parent && n->parent->type == N_ELEM ? find_box(p->doc->rootbox, n->parent, 0) : NULL;
            if (pb) basis = vert ? pb->h - pb->p[0] - pb->p[2] - pb->b[0] - pb->b[2] : pb->w - pb->p[1] - pb->p[3] - pb->b[1] - pb->b[3];
            if (basis < 0) basis = 0;
            float fs = st->size, rfs = root_fs(p), px = 0;
            int vw2 = p->vw ? p->vw : 1024, vh2 = p->vh ? p->vh : 640;
            char v[160];
            css_cascaded(n, p->doc->sheet, prop, v, sizeof v, vw2, vh2);
            bool ok = false;
            if (v[0] && strcasecmp(v, "auto")) ok = css_lp_px(v, fs, rfs, vw2, vh2, basis, &px);
            else {
                css_cascaded(n, p->doc->sheet, opp, v, sizeof v, vw2, vh2);
                if (v[0] && strcasecmp(v, "auto") && css_lp_px(v, fs, rfs, vw2, vh2, basis, &px)) px = -px;
                else px = 0;
                ok = true;
            }
            if (ok) { fmt_px(b, sizeof b, px); return jv_str(js_strz(b)); }
        }
        if (!strcmp(prop, "width") || !strcmp(prop, "height")) {
            bool w = prop[0] == 'w';
            float v = w ? (float)bx->w : (float)bx->h;
            if (!st->border_box) v -= w ? bx->p[1] + bx->p[3] + bx->b[1] + bx->b[3] : bx->p[0] + bx->p[2] + bx->b[0] + bx->b[2];
            fmt_px(b, sizeof b, v < 0 ? 0 : v);
            return jv_str(js_strz(b));
        }
    }
    return computed_cascade(p, n, prop);
}

static jsv style_obj_get(jsobj *o, jsstr *k, bool *found) {
    node_t *n = o->u.host.node;
    *found = true;
    if (keyis(k, "cssText")) return str_or_empty(node_attr(n, "style"));
    if (keyis(k, "length")) {
        const char *s = node_attr(n, "style");
        int c = 0;
        for (; s && *s; s++) if (*s == ':') c++;
        return jv_int(c);
    }
    if (js_findprop(o->proto, k, NULL)) { *found = false; return JS_UNDEF; }
    if (o->u.host.extra == JS_TRUE) {
        if (keyis(k, "cssFloat")) return computed_get(o->u.host.page, n, "float");
        char prop[96];
        camel_to_kebab(k, prop, sizeof prop);
        return computed_get(o->u.host.page, n, prop);
    }
    char prop[96];
    camel_to_kebab(k, prop, sizeof prop);
    return style_get(n, prop);
}

static int style_obj_set(jsobj *o, jsstr *k, jsv v) {
    js_page_t *p = o->u.host.page;
    node_t *n = o->u.host.node;
    if (o->u.host.extra == JS_TRUE) return 1;
    jsstr *s = jv_isnullish(v) ? A[A_empty] : js_tostr(v);
    if (!s) return -1;
    if (keyis(k, "cssText")) { set_attr(p, n, "style", s->d, (int)s->len); return 1; }
    char prop[96];
    camel_to_kebab(k, prop, sizeof prop);
    style_set(p, n, prop, s);
    return 1;
}

NATIVE(style_method) {
    UNUSED_ARGS;
    if (!jv_iscls(thisv, CL_STYLE)) return js_throw_err(E_TYPE, "CSSStyleDeclaration: objeto incompatível");
    jsobj *o = jv_o(thisv);
    jsstr *prop = js_tostr(ARG(0));
    if (!prop) return JS_EXC;
    switch (self->u.nat.magic) {
    case 0: { jsstr *v = js_tostr(ARG(1)); if (!v) return JS_EXC; style_set(o->u.host.page, o->u.host.node, prop->d, v); return JS_UNDEF; }
    case 1:
        if (o->u.host.extra == JS_TRUE) {   /* estilo calculado: o nome vem em kebab-case (ou --nome) */
            char pn[96];
            int l = 0;
            for (const char *q = prop->d; *q && l < 95; q++) pn[l++] = (prop->d[0] == '-' && prop->d[1] == '-') ? *q : (char)tolower((u8)*q);
            pn[l] = 0;
            return computed_get(o->u.host.page, o->u.host.node, pn);
        }
        return style_get(o->u.host.node, prop->d);
    case 2: { jsv old = style_get(o->u.host.node, prop->d); style_set(o->u.host.page, o->u.host.node, prop->d, A[A_empty]); return old; }
    }
    return JS_UNDEF;
}

/* classList */
static int cls_tokens(const char *s, char tok[][64], int max) {
    int n = 0;
    while (s && *s && n < max) {
        while (*s && isspace((u8)*s)) s++;
        if (!*s) break;
        int k = 0;
        while (*s && !isspace((u8)*s)) { if (k < 63) tok[n][k++] = *s; s++; }
        tok[n][k] = 0;
        bool dup = false;
        for (int i = 0; i < n; i++) if (!strcmp(tok[i], tok[n])) dup = true;
        if (!dup) n++;
    }
    return n;
}

static void cls_write(js_page_t *p, node_t *n, char tok[][64], int nt) {
    sbuf_t sb = {0};
    for (int i = 0; i < nt; i++) { if (i) sb_putc(&sb, ' '); sb_puts(&sb, tok[i]); }
    set_attr(p, n, "class", sb.p ? sb.p : "", sb.len);
    sb_free(&sb);
}

NATIVE(cl_method) {
    UNUSED_ARGS;
    if (!jv_iscls(thisv, CL_CLASSLIST)) return js_throw_err(E_TYPE, "DOMTokenList: objeto incompatível");
    js_page_t *p = jv_o(thisv)->u.host.page;
    node_t *n = jv_o(thisv)->u.host.node;
    static char tok[64][64];
    int nt = cls_tokens(node_attr(n, "class"), tok, 64);
    int op = self->u.nat.magic;
    if (op == 5) { /* item */
        int i = (int)js_tointeger(ARG(0));
        return i >= 0 && i < nt ? jv_str(js_strz(tok[i])) : JS_NULL;
    }
    if (op == 6) return str_or_empty(node_attr(n, "class"));
    jsstr *c = js_tostr(ARG(0));
    if (!c) return JS_EXC;
    int idx = -1;
    for (int i = 0; i < nt; i++) if (!strcmp(tok[i], c->d)) idx = i;
    switch (op) {
    case 0: /* add */
        for (int a = 0; a < argc; a++) {
            jsstr *x = js_tostr(argv[a]);
            if (!x) return JS_EXC;
            bool have = false;
            for (int i = 0; i < nt; i++) if (!strcmp(tok[i], x->d)) have = true;
            if (!have && nt < 64 && x->len) { strncpy(tok[nt], x->d, 63); tok[nt][63] = 0; nt++; }
        }
        cls_write(p, n, tok, nt);
        return JS_UNDEF;
    case 1: /* remove */
        for (int a = 0; a < argc; a++) {
            jsstr *x = js_tostr(argv[a]);
            if (!x) return JS_EXC;
            for (int i = 0; i < nt; i++) if (!strcmp(tok[i], x->d)) { memmove(tok[i], tok[i + 1], (usize)(nt - i - 1) * 64); nt--; i--; }
        }
        cls_write(p, n, tok, nt);
        return JS_UNDEF;
    case 2: { /* toggle */
        bool want = argc > 1 ? js_truthy(argv[1]) : idx < 0;
        if (want && idx < 0 && nt < 64) { strncpy(tok[nt], c->d, 63); tok[nt][63] = 0; nt++; }
        else if (!want && idx >= 0) { memmove(tok[idx], tok[idx + 1], (usize)(nt - idx - 1) * 64); nt--; }
        cls_write(p, n, tok, nt);
        return jv_bool(want);
    }
    case 3: return jv_bool(idx >= 0);   /* contains */
    case 4: { /* replace */
        jsstr *nw = js_tostr(ARG(1));
        if (!nw) return JS_EXC;
        if (idx < 0) return JS_FALSE;
        strncpy(tok[idx], nw->d, 63);
        tok[idx][63] = 0;
        cls_write(p, n, tok, nt);
        return JS_TRUE;
    }
    }
    return JS_UNDEF;
}

static jsv classlist_get(jsobj *o, jsstr *k, bool *found) {
    *found = false;
    if (keyis(k, "length") || keyis(k, "value")) {
        static char tok[64][64];
        const char *v = node_attr(o->u.host.node, "class");
        *found = true;
        if (keyis(k, "value")) return str_or_empty(v);
        return jv_int(cls_tokens(v, tok, 64));
    }
    u32 idx;
    if (js_str_isindex(k, &idx)) {
        static char tok[64][64];
        int nt = cls_tokens(node_attr(o->u.host.node, "class"), tok, 64);
        *found = true;
        return (int)idx < nt ? jv_str(js_strz(tok[idx])) : JS_UNDEF;
    }
    return JS_UNDEF;
}

/* dataset */
static void data_attr_name(jsstr *k, char *out, int cap) {
    int j = snprintf(out, (usize)cap, "data-");
    for (u32 i = 0; i < k->len && j < cap - 2; i++) {
        char c = k->d[i];
        if (c >= 'A' && c <= 'Z') { out[j++] = '-'; out[j++] = (char)(c + 32); }
        else out[j++] = c;
    }
    out[j] = 0;
}

/* element.attributes: NamedNodeMap vivo (CL_DATASET com extra = true), sempre o estado atual do nó */
static jsv attrs_get(jsobj *o, jsstr *k, bool *found) {
    node_t *n = o->u.host.node;
    js_page_t *p = o->u.host.page;
    *found = true;
    if (keyis(k, "length")) return jv_int(n->nattrs);
    bool num = k->len > 0 && k->len < 10;
    for (u32 i = 0; i < k->len && num; i++) num = k->d[i] >= '0' && k->d[i] <= '9';
    if (num) {
        int i = atoi(k->d);
        if (i < n->nattrs) return wrapv(p, attr_live(p, n, i));
        *found = false;
        return JS_UNDEF;
    }
    if (!js_findprop(o->proto, k, NULL)) {   /* nomes suportados: os qualificados (sem maiúsculas num elemento HTML) */
        bool up = false;
        if (attr_html_case(n)) for (u32 i = 0; i < k->len; i++) if (k->d[i] >= 'A' && k->d[i] <= 'Z') up = true;
        int i = up ? -1 : attr_by_qname(n, k->d);
        if (i >= 0) return wrapv(p, attr_live(p, n, i));
    }
    *found = false;
    return JS_UNDEF;
}

/* chaves próprias de element.attributes (DOM 4.9.1): os índices e os nomes qualificados suportados, sem repetir */
static void dom_host_keys(jsobj *o, jsobj *out, bool only_enum) {
    if (is_live(o)) {
        jsobj *a = live_items(o);
        char b[16];
        for (u32 i = 0; i < a->alen; i++) { snprintf(b, sizeof b, "%u", i); js_arr_push(out, jv_str(js_strz(b))); }
        if (only_enum || (int)jv_n(jv_o(o->u.host.extra)->arr[LV_OP]) == 2) return;
        /* nomes suportados (não enumeráveis): id e depois name de cada elemento, sem repetir */
        jsobj *seen = js_newarr(0);
        for (u32 i = 0; i < a->alen; i++) {
            node_t *n = node_of(a->arr[i]);
            if (!n) continue;
            const char *cand[2] = { node_attr(n, "id"), n->ns ? NULL : node_attr(n, "name") };
            for (int c = 0; c < 2; c++) {
                if (!cand[c] || !*cand[c]) continue;
                bool dup = false;
                for (u32 j = 0; j < seen->alen && !dup; j++) dup = !strcmp(jv_s(seen->arr[j])->d, cand[c]);
                if (!dup) { jsv sv = jv_str(js_strz(cand[c])); js_arr_push(seen, sv); js_arr_push(out, sv); }
            }
        }
        return;
    }
    if (o->cls == CL_DATASET && o->u.host.extra == JS_UNDEF && o->u.host.node) {
        /* DOMStringMap (HTML 3.2.6.6): cada data-* sem maiúscula, com "-x" virando "X" */
        node_t *n = o->u.host.node;
        for (int i = 0; i < n->nattrs; i++) {
            const attr_t *at = &n->attrs[i];
            if (at->ns || strncmp(at->name, "data-", 5)) continue;
            bool up = false;
            for (const char *c = at->name; *c; c++) if (*c >= 'A' && *c <= 'Z') up = true;
            if (up) continue;
            sbuf_t sb = {0};
            for (const char *c = at->name + 5; *c; c++) {
                if (*c == '-' && c[1] >= 'a' && c[1] <= 'z') { sb_putc(&sb, (char)(c[1] - 32)); c++; }
                else sb_putc(&sb, *c);
            }
            js_arr_push(out, jv_str(js_strn(sb.p ? sb.p : "", (int)sb.len)));
            sb_free(&sb);
        }
        return;
    }
    if (o->cls != CL_DATASET || o->u.host.extra != JS_TRUE) return;
    node_t *n = o->u.host.node;
    char b[16];
    for (int i = 0; i < n->nattrs; i++) { snprintf(b, sizeof b, "%d", i); js_arr_push(out, jv_str(js_strz(b))); }
    if (only_enum) return;   /* [LegacyUnenumerableNamedProperties]: os nomes não entram no for-in nem no Object.keys */
    bool hc = attr_html_case(n);
    for (int i = 0; i < n->nattrs; i++) {
        const char *nm = n->attrs[i].name;
        bool up = false, dup = false;
        if (hc) for (const char *c = nm; *c; c++) if (*c >= 'A' && *c <= 'Z') up = true;
        for (int j = 0; j < i && !dup; j++) dup = !strcmp(n->attrs[j].name, nm);
        if (!up && !dup) js_arr_push(out, jv_str(js_strz(nm)));
    }
}

/* descritor das propriedades de element.attributes (WebIDL 3.9.1): índices enumeráveis, nomes não */
static jsv dom_host_desc(jsobj *o, jsstr *k) {
    bool live = is_live(o);
    if (o->cls == CL_DATASET && o->u.host.extra == JS_UNDEF && o->u.host.node) {   /* dataset: enumerável e gravável */
        bool f = false;
        jsv v = dataset_get(o, k, &f);
        if (!f) return JS_UNDEF;
        jsobj *d = js_newobj(J.realm->p_object);
        js_defprop(d, A[A_value], v, 0);
        js_defprop(d, A[A_writable], JS_TRUE, 0);
        js_defprop(d, A[A_enumerable], JS_TRUE, 0);
        js_defprop(d, A[A_configurable], JS_TRUE, 0);
        return jv_obj(d);
    }
    if (o->cls != CL_DATASET || (o->u.host.extra != JS_TRUE && !live)) return JS_UNDEF;
    if (live && k == A[A_length]) return JS_UNDEF;   /* length é acessor do protótipo */
    bool found = false;
    jsv v = live ? live_get(o, k, &found) : attrs_get(o, k, &found);
    if (!found || v == JS_EXC) return JS_UNDEF;
    bool num = k->len > 0;
    for (u32 i = 0; i < k->len && num; i++) num = k->d[i] >= '0' && k->d[i] <= '9';
    jsobj *d = js_newobj(J.realm->p_object);
    js_defprop(d, A[A_value], v, 0);
    js_defprop(d, A[A_writable], JS_FALSE, 0);
    js_defprop(d, A[A_enumerable], jv_bool(num), 0);
    js_defprop(d, A[A_configurable], JS_TRUE, 0);
    return jv_obj(d);
}

/* propriedades nomeadas da janela (HTML 7.2.2.3, o objeto WindowProperties entre Window.prototype e
   EventTarget.prototype): o iframe de nome k, senão o elemento com id k ou embed/form/img/object com name k; mais
   de um vira HTMLCollection. Um nome que já existe mais acima na cadeia não aparece (visibilidade do WebIDL) */
static jsv win_named(jsobj *o, jsstr *k, bool *found) {
    js_page_t *p = o->u.host.page;
    if (!k->len || k->sym || !p->doc || !p->doc->root || js_findprop(o->proto, k, NULL)) return JS_UNDEF;
    node_t *first = NULL;
    jsobj *many = NULL;
    for (node_t *q = p->doc->root->first; q;) {
        if (q->type == N_ELEM) {
            if (!q->ns && q->tag == T_IFRAME) {
                const char *nm = node_attr(q, "name");
                js_page_t *c = nm && !strcmp(nm, k->d) ? frame_page(q) : NULL;
                if (c) { *found = true; return win_for(p, c); }
            }
            const char *id = node_attr(q, "id");
            bool hit = id && !strcmp(id, k->d);
            if (!hit && !q->ns && (q->tag == T_EMBED || q->tag == T_FORM || q->tag == T_IMG || q->tag == T_OBJECT)) {
                const char *nm = node_attr(q, "name");
                hit = nm && !strcmp(nm, k->d);
            }
            if (hit) {
                if (!first) first = q;
                else {
                    if (!many) { many = js_newarr(0); js_arr_push(many, jv_obj(wrap(p, first))); }
                    js_arr_push(many, jv_obj(wrap(p, q)));
                }
            }
            if (q->first) { q = q->first; continue; }
        }
        while (q && !q->next) q = q->parent;
        if (!q) break;
        q = q->next;
    }
    if (!first) return JS_UNDEF;
    *found = true;
    if (many) { if (p->realm->p_hcoll) many->proto = p->realm->p_hcoll; return jv_obj(many); }
    return jv_obj(wrap(p, first));
}

static jsv dataset_get(jsobj *o, jsstr *k, bool *found) {
    if (o->u.host.extra == WINPROPS_TAG) return win_named(o, k, found);
    if (is_live(o)) return live_get(o, k, found);
    if (o->u.host.extra == JS_TRUE) return attrs_get(o, k, found);
    char an[96];
    data_attr_name(k, an, sizeof an);
    const char *v = node_attr(o->u.host.node, an);
    *found = v != NULL;
    return v ? jv_str(js_strz(v)) : JS_UNDEF;
}

/* location */
static void url_parts(const char *url, char *proto, char *host, char *path, char *search, char *hash) {
    proto[0] = host[0] = path[0] = search[0] = hash[0] = 0;
    const char *c = strstr(url, "://");
    const char *rest = url;
    if (c) {
        int l = (int)(c - url) + 1;
        snprintf(proto, 32, "%.*s", l, url);
        rest = c + 3;
        const char *sl = rest;
        while (*sl && *sl != '/' && *sl != '?' && *sl != '#') sl++;
        snprintf(host, 256, "%.*s", (int)(sl - rest), rest);
        rest = sl;
    } else if (strchr(url, ':')) {
        const char *q = strchr(url, ':');
        snprintf(proto, 32, "%.*s", (int)(q - url) + 1, url);
        rest = q + 1;
    }
    const char *h = strchr(rest, '#');
    const char *q = strchr(rest, '?');
    if (q && h && q > h) q = NULL;
    int plen = (int)(q ? q - rest : h ? h - rest : (long long)strlen(rest));
    snprintf(path, 1024, "%.*s", plen, rest);
    if (q) snprintf(search, 1024, "%.*s", (int)(h ? h - q : (long long)strlen(q)), q);
    if (h && h[1]) snprintf(hash, 512, "%s", h);
}

static jsv location_get(jsobj *o, jsstr *k, bool *found) {
    js_page_t *p = o->u.host.page;
    static char proto[32], host[256], path[1024], search[1024], hash[512];
    url_parts(p->url, proto, host, path, search, hash);
    *found = true;
    if (keyis(k, "href")) return jv_str(js_strz(p->url));
    if (keyis(k, "protocol")) return jv_str(js_strz(proto));
    if (keyis(k, "host")) return jv_str(js_strz(host));
    if (keyis(k, "hostname")) { char *c = strchr(host, ':'); if (c) *c = 0; return jv_str(js_strz(host)); }
    if (keyis(k, "port")) { char *c = strchr(host, ':'); return jv_str(js_strz(c ? c + 1 : "")); }
    if (keyis(k, "pathname")) return jv_str(js_strz(path[0] ? path : "/"));
    if (keyis(k, "search")) return jv_str(js_strz(search));
    if (keyis(k, "hash")) return jv_str(js_strz(hash));
    if (keyis(k, "origin")) return jv_str(js_strz(p->origin));
    *found = false;
    return JS_UNDEF;
}

static int location_set(jsobj *o, jsstr *k, jsv v) {
    js_page_t *p = o->u.host.page;
    jsstr *s = js_tostr(v);
    if (!s) return -1;
    if (keyis(k, "href")) { page_navigate(p, s->d, false); return 1; }
    if (keyis(k, "hash")) {
        char base[1024], u[1100];
        strncpy(base, p->url, sizeof base - 1);
        base[sizeof base - 1] = 0;
        char *h = strchr(base, '#');
        if (h) *h = 0;
        snprintf(u, sizeof u, "%s%s%s", base, s->d[0] == '#' ? "" : "#", s->d);
        page_navigate(p, u, false);
        return 1;
    }
    if (keyis(k, "search")) {
        char base[1024];
        strncpy(base, p->url, sizeof base - 1);
        base[sizeof base - 1] = 0;
        char *q = strchr(base, '?');
        if (!q) q = strchr(base, '#');
        if (q) *q = 0;
        snprintf(p->nav, sizeof p->nav, "%s%s%s", base, s->d[0] == '?' ? "" : "?", s->d);
        p->nav_pending = true;
        return 1;
    }
    return 1;
}

/* ============================================================ History API e navegação por fragmento */
static bool same_doc_url(const char *a, const char *b) {
    const char *ha = strchr(a, '#'), *hb = strchr(b, '#');
    usize la = ha ? (usize)(ha - a) : strlen(a), lb = hb ? (usize)(hb - b) : strlen(b);
    return la == lb && !strncmp(a, b, la);
}

static void hist_op(js_page_t *p, int op, int arg, const char *url) {
    if (p->nhops < (int)ARRAY_LEN(p->hops)) {
        p->hops[p->nhops].op = op;
        p->hops[p->nhops].arg = arg;
        snprintf(p->hops[p->nhops].url, sizeof p->hops[0].url, "%s", url ? url : "");
        p->nhops++;
    }
}

/* entrada nova (push) ou trocada (replace) no histórico */
/* histórico local começa com a entrada do documento; chamar antes de trocar p->url */
static void hist_init(js_page_t *p) {
    if (p->hhost || p->hln) return;
    snprintf(p->hl[0].url, sizeof p->hl[0].url, "%s", p->url);
    p->hl[0].sid = -1;
    p->hln = 1;
    p->hlpos = 0;
}

static void hist_record(js_page_t *p, const char *url, int sid, bool replace) {
    if (p->hhost) { hist_op(p, replace ? 2 : 1, sid, url); return; }
    hist_init(p);
    if (!replace) {
        p->hln = p->hlpos + 1;   /* descarta as entradas à frente */
        if (p->hln == (int)ARRAY_LEN(p->hl)) { memmove(p->hl, p->hl + 1, sizeof p->hl[0] * (ARRAY_LEN(p->hl) - 1)); p->hln--; p->hlpos--; }
        p->hlpos = p->hln++;
    }
    snprintf(p->hl[p->hlpos].url, sizeof p->hl[0].url, "%s", url);
    p->hl[p->hlpos].sid = sid;
}

/* rola até a âncora do fragmento (id ou name) */
static void scroll_to_fragment(js_page_t *p, const char *url) {
    const char *h = strchr(url, '#');
    if (!h || !h[1]) { p->scroll_req = 0; return; }
    char frag[256];
    url_decode_path(h + 1, frag, sizeof frag);
    node_t *n = NULL, *byname = NULL;
    for (node_t *c = p->doc->root; c && !n; ) {
        if (c->type == N_ELEM) {
            const char *v = node_attr(c, "id");
            if (v && !strcmp(v, frag)) n = c;
            else if (!byname && c->tag == T_A && (v = node_attr(c, "name")) && !strcmp(v, frag)) byname = c;
        }
        if (c->first) c = c->first;
        else { while (c && !c->next) c = c->parent; if (c) c = c->next; }
    }
    if (!n) n = byname;
    if (!n) return;
    rect_acc r = node_rect(p, n);
    if (r.any) p->scroll_req = r.y0;
}

/* tarefa: popstate e/ou hashchange; data = [estado, url antiga, url nova, popstate?] */
NATIVE(hist_task) {
    UNUSED_ARGS;
    jsobj *a = jv_o(self->u.nat.data);
    js_page_t *p = page_of_global(js_arr_get(a, 4));   /* a janela dona, não a que está rodando */
    if (!p) return JS_UNDEF;
    jsv state = js_arr_get(a, 0), ou = js_arr_get(a, 1), nu = js_arr_get(a, 2);
    if (js_truthy(js_arr_get(a, 3))) {
        jsobj *ev = new_event(p, js_intern("popstate", -1), false);
        ev_set_iface(p, ev, 15);
        js_defprop(ev, js_intern("cancelable", -1), JS_FALSE, 0);
        js_defprop(ev, js_intern("state", -1), state, 0);
        js_defprop(ev, js_intern("hasUAVisualTransition", -1), JS_FALSE, 0);
        dispatch(p, NULL, ev);
    }
    const char *o = jv_isstr(ou) ? jv_s(ou)->d : "", *n = jv_isstr(nu) ? jv_s(nu)->d : "";
    const char *ho = strchr(o, '#'), *hn = strchr(n, '#');
    if (same_doc_url(o, n) && strcmp(ho ? ho : "", hn ? hn : "")) {
        jsobj *ev = new_event(p, js_intern("hashchange", -1), false);
        ev_set_iface(p, ev, 14);
        js_defprop(ev, js_intern("cancelable", -1), JS_FALSE, 0);
        js_defprop(ev, js_intern("oldURL", -1), ou, 0);
        js_defprop(ev, js_intern("newURL", -1), nu, 0);
        dispatch(p, NULL, ev);
    }
    js_run_jobs();
    p->dirty = true;
    return JS_UNDEF;
}

static void hist_events(js_page_t *p, const char *old, const char *nu, jsv state, bool pop) {
    jsv a[5] = { state, jv_str(js_strz(old)), jv_str(js_strz(nu)), jv_bool(pop), jv_obj(p->realm->global) };
    jsobj *t = js_newnative(hist_task, "historico", 0, 0);
    t->u.nat.data = jv_obj(js_arr_from(a, 5));
    add_timer(p, jv_obj(t), 0, false, 0, NULL);
}

static jsv state_of(js_page_t *p, int sid) {
    if (sid < 0 || !p->hstates || (u32)sid >= p->hstates->alen) return JS_NULL;
    jsv c = js_structured_clone(js_arr_get(p->hstates, (u32)sid));
    if (c == JS_EXC) { js_catch(); return JS_NULL; }
    return c;
}

/* volta/avança para uma entrada do mesmo documento: URL, estado e eventos */
void js_page_hist_restore(js_page_t *p, const char *url, int sid) {
    if (!p) return;
    jsrealm *saved = J.realm;
    J.realm = p->realm;
    char old[1024];
    snprintf(old, sizeof old, "%s", p->url);
    snprintf(p->url, sizeof p->url, "%s", url);
    p->hcur = sid;
    if (strchr(url, '#') && sid < 0) scroll_to_fragment(p, url);
    hist_events(p, old, url, state_of(p, sid), true);
    J.realm = saved;
}

/* navegação pedida pelo script: fragmento do mesmo documento não recarrega */
static void page_navigate(js_page_t *p, const char *rel, bool replace) {
    char url[1024];
    url_resolve(p->doc->base, rel, url, sizeof url);
    if (strchr(url, '#') && same_doc_url(url, p->url)) {
        char old[1024];
        snprintf(old, sizeof old, "%s", p->url);
        if (!strcmp(old, url)) { scroll_to_fragment(p, url); return; }
        hist_init(p);
        snprintf(p->url, sizeof p->url, "%s", url);
        p->hcur = -1;
        hist_record(p, url, -1, replace);
        scroll_to_fragment(p, url);
        hist_events(p, old, url, JS_NULL, true);
        return;
    }
    snprintf(p->nav, sizeof p->nav, "%s", url);
    p->nav_pending = true;
}

static bool hist_same_origin(js_page_t *p, const char *url) {
    usize n = strlen(p->origin);
    if (!strcmp(p->origin, "null") || !n) return same_doc_url(url, p->url);
    return !strncmp(url, p->origin, n) && (url[n] == '/' || url[n] == 0 || url[n] == '?' || url[n] == '#');
}

/* magic: 0 pushState 1 replaceState 2 go 3 back 4 forward 5 length 6 state 7 scrollRestoration(get) 8 (set) */
NATIVE(hist_method) {
    UNUSED_ARGS;
    js_page_t *p = NULL;
    for (js_page_t *q = pages; q && !p; q = q->next) if (q->hobj && jv_obj(q->hobj) == thisv) p = q;
    if (!p) p = cur_page();
    if (!p) return JS_UNDEF;
    int m = self->u.nat.magic;
    switch (m) {
    case 0: case 1: {
        if (argc < 2) return js_throw_err(E_TYPE, "%s: são necessários 2 argumentos", m ? "replaceState" : "pushState");
        jsv st = js_structured_clone(ARG(0));
        if (st == JS_EXC) return JS_EXC;
        char url[1024];
        snprintf(url, sizeof url, "%s", p->url);
        if (!jv_isnullish(ARG(2))) {
            jsstr *u = js_tostr(ARG(2));
            if (!u) return JS_EXC;
            if (!web_url_parse(u->d, p->url, url, sizeof url)) return js_throw_dom("SecurityError", "history: URL inválido");
            if (!hist_same_origin(p, url)) return js_throw_dom("SecurityError", "history: o URL precisa ser da mesma origem");
        }
        if (!p->hstates) p->hstates = js_newarr(0);
        js_arr_push(p->hstates, st);
        int sid = (int)p->hstates->alen - 1;
        hist_init(p);
        snprintf(p->url, sizeof p->url, "%s", url);
        p->hcur = sid;
        hist_record(p, url, sid, m == 1);
        return JS_UNDEF;
    }
    case 2: case 3: case 4: {
        int delta = m == 3 ? -1 : m == 4 ? 1 : (argc ? js_toint32(ARG(0)) : 0);
        if (js_pending()) return JS_EXC;
        if (!delta) { p->nav_pending = true; p->nav_reload = true; snprintf(p->nav, sizeof p->nav, "%s", p->url); return JS_UNDEF; }
        if (p->hhost) { hist_op(p, 3, delta, NULL); return JS_UNDEF; }
        if (!p->hln) return JS_UNDEF;
        int t = p->hlpos + delta;
        if (t < 0 || t >= p->hln) return JS_UNDEF;
        p->hlpos = t;
        js_page_hist_restore(p, p->hl[t].url, p->hl[t].sid);
        return JS_UNDEF;
    }
    case 5: return jv_int(p->hhost ? (p->hlen > 0 ? p->hlen : 1) : (p->hln ? p->hln : 1));
    case 6: return state_of(p, p->hcur);
    case 7: return jv_str(js_strz(p->hscroll_manual ? "manual" : "auto"));
    case 8: {
        jsstr *v = js_tostr(ARG(0));
        if (!v) return JS_EXC;
        if (!strcmp(v->d, "manual")) p->hscroll_manual = true; else if (!strcmp(v->d, "auto")) p->hscroll_manual = false;
        return JS_UNDEF;
    }
    }
    return JS_UNDEF;
}

void js_page_set_history_host(js_page_t *p, bool host) { if (p) p->hhost = host; }
void js_page_set_hist_len(js_page_t *p, int n) { if (p) p->hlen = n; }
bool js_page_take_hist_op(js_page_t *p, int *op, int *arg, char *url, int cap) {
    if (!p || !p->nhops) return false;
    *op = p->hops[0].op;
    *arg = p->hops[0].arg;
    snprintf(url, (usize)cap, "%s", p->hops[0].url);
    memmove(p->hops, p->hops + 1, sizeof p->hops[0] * (usize)(p->nhops - 1));
    p->nhops--;
    return true;
}

NATIVE(loc_method) {
    UNUSED_ARGS;
    js_page_t *p = jv_isobj(thisv) && jv_o(thisv)->cls == CL_LOCATION ? jv_o(thisv)->u.host.page : cur_page();
    if (!p) return JS_UNDEF;
    int op = self->u.nat.magic;
    if (op == 2) { p->nav_pending = true; p->nav_reload = true; strncpy(p->nav, p->url, sizeof p->nav - 1); return JS_UNDEF; }
    if (op == 3) return jv_str(js_strz(p->url));
    jsstr *s = js_tostr(ARG(0));
    if (!s) return JS_EXC;
    page_navigate(p, s->d, op == 1);   /* assign / replace */
    return JS_UNDEF;
}

static jsv storage_get(jsobj *o, jsstr *k, bool *found) {
    *found = false;
    if (js_findprop(o->proto, k, NULL)) return JS_UNDEF;
    sarea_t *a = storage_area(o);
    if (!a) return JS_UNDEF;
    if (keyis(k, "length")) { *found = true; return jv_int(a->n); }
    sitem_t *i = sfind(a, k->d);
    if (!i) return JS_UNDEF;
    *found = true;
    return jv_str(js_strz(i->v));
}

static int storage_set(jsobj *o, jsstr *k, jsv v) {
    if (js_findprop(o->proto, k, NULL)) return 0;
    sarea_t *a = storage_area(o);
    jsstr *s = js_tostr(v);
    if (!s) return -1;
    if (a) sset(a, k->d, s->d);
    return 1;
}

jsv js_dom_get(jsobj *o, jsstr *k, bool *found) {
    *found = false;
    if (!o->u.host.page) return JS_UNDEF;
    switch (o->cls) {
    case CL_NODE: return node_get(o, k, found);
    case CL_STYLE: return style_obj_get(o, k, found);
    case CL_CLASSLIST: return classlist_get(o, k, found);
    case CL_DATASET: return dataset_get(o, k, found);
    case CL_LOCATION: return location_get(o, k, found);
    case CL_STORAGE: return storage_get(o, k, found);
    }
    return JS_UNDEF;
}

int js_dom_set(jsobj *o, jsstr *k, jsv v) {
    if (!o->u.host.page) return 0;
    switch (o->cls) {
    case CL_NODE: return node_set(o, k, v);
    case CL_STYLE: return style_obj_set(o, k, v);
    case CL_DATASET: {
        if (is_live(o)) {   /* índices e length são só leitura (sem setter indexado): a atribuição some */
            u32 idx;
            return (js_str_isindex(k, &idx) || k == A[A_length]) ? 1 : 0;
        }
        if (o->u.host.extra != JS_UNDEF) return 0;   /* attributes e WindowProperties: atribuição comum */
        char an[96];
        data_attr_name(k, an, sizeof an);
        jsstr *s = js_tostr(v);
        if (!s) return -1;
        set_attr(o->u.host.page, o->u.host.node, an, s->d, (int)s->len);
        return 1;
    }
    case CL_LOCATION: return location_set(o, k, v);
    case CL_STORAGE: return storage_set(o, k, v);
    }
    return 0;
}

/* ============================================================ métodos de nós */
static node_t *this_node(jsv thisv, const char *m) {
    node_t *n = node_of(thisv);
    if (!n) js_throw_err(E_TYPE, "%s chamado em algo que não é nó", m);
    return n;
}

static node_t *arg_node(jsv v, const char *m) {
    node_t *n = node_of(v);
    if (!n) js_throw_err(E_TYPE, "%s: o argumento não é um Node", m);
    return n;
}

static node_t *to_insertable(js_page_t *p, jsv v) {
    node_t *n = node_of(v);
    if (n) return n;
    jsstr *s = js_tostr(v);
    if (!s) return NULL;
    return new_text(p->doc, s->d, (int)s->len);
}

static bool is_frag(node_t *n) { return n->type == N_ELEM && n->name && !strcmp(n->name, "#fragment"); }

/* "ensure pre-insertion validity" (DOM 4.2.3): NULL se pode, senão a mensagem da HierarchyRequestError */
static doc_t *doc_for(js_page_t *p, node_t *n);
static const char *pre_insert_err(node_t *par, node_t *n, node_t *ref) {
    if (par->type != N_DOC && par->type != N_ELEM) return "o pai não pode ter filhos";
    if (n->type == N_DOC) return "um Document não pode ser inserido";
    if (n->type == N_TEXT && par->type == N_DOC) return "um Text não pode ser filho do Document";
    if (n->type == N_DOCTYPE && par->type != N_DOC) return "um DocumentType só pode ser filho do Document";
    if (par->type != N_DOC) return NULL;
    int elems = 0, kids_el = 0;
    bool dt_after = false, el_before = false, has_dt = false;
    for (node_t *c = par->first; c; c = c->next) {
        if (c->type == N_ELEM && c != n) elems++;
        if (c->type == N_DOCTYPE && c != n) has_dt = true;
    }
    if (ref) {
        for (node_t *c = ref; c; c = c->next) if (c->type == N_DOCTYPE && c != n) dt_after = true;
        for (node_t *c = par->first; c && c != ref; c = c->next) if (c->type == N_ELEM && c != n) el_before = true;
    } else el_before = elems > 0;
    if (is_frag(n)) {
        for (node_t *c = n->first; c; c = c->next) {
            if (c->type == N_TEXT) return "um Text não pode ser filho do Document";
            if (c->type == N_ELEM) kids_el++;
        }
        if (kids_el > 1) return "o Document só pode ter um elemento";
        if (kids_el == 1 && (elems || dt_after)) return "o Document já tem um elemento";
        return NULL;
    }
    if (n->type == N_ELEM && (elems || dt_after)) return "o Document já tem um elemento";
    if (n->type == N_DOCTYPE && (has_dt || el_before)) return "o DocumentType tem de vir antes do elemento e ser único";
    return NULL;
}

static jsv do_insert(js_page_t *p, node_t *par, node_t *n, node_t *ref) {
    if (n == par || is_desc(par, n)) return js_throw_dom("HierarchyRequestError", "o nó não pode ser inserido aqui (é ancestral do pai)");
    if (ref && ref->parent != par) return js_throw_dom("NotFoundError", "o nó de referência não é filho deste nó");
    const char *pe = pre_insert_err(par, n, ref);
    if (pe) return js_throw_dom("HierarchyRequestError", pe);
    if (ref == n) ref = n->next;   /* DOM 4.2.3 "pre-insert", passo 3: antes de si mesmo = depois do irmão */
    if (is_frag(n)) {
        while (n->first) { node_t *c = n->first; insert_before(par, c, ref); after_insert(p, c); }
        return JS_UNDEF;
    }
    insert_before(par, n, ref);
    if (par->type == N_DOC && n->type == N_ELEM) {   /* elemento raiz novo: o layout e document.body/head passam a ser os dele */
        doc_t *dd = doc_for(p, par);
        if (dd && dd->root == par) {
            dd->html = n;
            node_t *h = NULL, *b = NULL;
            for (node_t *c = n->first; c; c = c->next) if (c->type == N_ELEM) { if (!h && c->tag == T_HEAD) h = c; if (!b && c->tag == T_BODY) b = c; }
            if (h) dd->head = h;
            if (b) dd->body = b;
        }
    }
    after_insert(p, n);
    return JS_UNDEF;
}

NATIVE(nd_append) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *par = this_node(thisv, "appendChild");
    if (!par) return JS_EXC;
    node_t *n = arg_node(ARG(0), "appendChild");
    if (!n) return JS_EXC;
    TRYV(do_insert(p, par, n, NULL));
    return ARG(0);
}

NATIVE(nd_insertbefore) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *par = this_node(thisv, "insertBefore");
    if (!par) return JS_EXC;
    node_t *n = arg_node(ARG(0), "insertBefore");
    if (!n) return JS_EXC;
    node_t *ref = jv_isnullish(ARG(1)) ? NULL : node_of(ARG(1));
    TRYV(do_insert(p, par, n, ref));
    return ARG(0);
}

NATIVE(nd_removechild) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *par = this_node(thisv, "removeChild");
    if (!par) return JS_EXC;
    node_t *n = arg_node(ARG(0), "removeChild");
    if (!n) return JS_EXC;
    if (n->parent != par) return js_throw_dom("NotFoundError", "o nó não é filho deste nó");
    bool st = contains_style(n);
    detach(n);
    if (st && p->doc->sheet) { css_free(p->doc->sheet); p->doc->sheet = NULL; }
    page_dirty(p, par);
    return ARG(0);
}

NATIVE(nd_replacechild) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *par = this_node(thisv, "replaceChild");
    if (!par) return JS_EXC;
    node_t *nw = arg_node(ARG(0), "replaceChild"), *old = nw ? arg_node(ARG(1), "replaceChild") : NULL;
    if (!old) return JS_EXC;
    /* DOM 4.2.3 "replace": as validações nesta ordem */
    if (par->type != N_DOC && par->type != N_ELEM) return js_throw_dom("HierarchyRequestError", "o pai não pode ter filhos");
    if (nw == par || is_desc(par, nw)) return js_throw_dom("HierarchyRequestError", "o nó é ancestral do pai");
    if (old->parent != par) return js_throw_dom("NotFoundError", "o nó não é filho deste nó");
    if (nw->type == N_DOC) return js_throw_dom("HierarchyRequestError", "um Document não pode ser inserido");
    if (nw->type == N_TEXT && par->type == N_DOC) return js_throw_dom("HierarchyRequestError", "um Text não pode ser filho do Document");
    if (nw->type == N_DOCTYPE && par->type != N_DOC) return js_throw_dom("HierarchyRequestError", "um DocumentType só pode ser filho do Document");
    if (par->type == N_DOC) {
        bool el_other = false, dt_other = false, dt_after = false, el_before = false;
        for (node_t *c = par->first; c; c = c->next) {
            if (c->type == N_ELEM && c != old) el_other = true;
            if (c->type == N_DOCTYPE && c != old) dt_other = true;
        }
        for (node_t *c = old->next; c; c = c->next) if (c->type == N_DOCTYPE) dt_after = true;
        for (node_t *c = par->first; c && c != old; c = c->next) if (c->type == N_ELEM) el_before = true;
        const char *e = NULL;
        if (is_frag(nw)) {
            int ne = 0;
            for (node_t *c = nw->first; c; c = c->next) { if (c->type == N_TEXT) e = "um Text não pode ser filho do Document"; if (c->type == N_ELEM) ne++; }
            if (!e && ne > 1) e = "o Document só pode ter um elemento";
            if (!e && ne == 1 && (el_other || dt_after)) e = "o Document já tem um elemento";
        } else if (nw->type == N_ELEM && (el_other || dt_after)) e = "o Document já tem um elemento";
        else if (nw->type == N_DOCTYPE && (dt_other || el_before)) e = "o DocumentType tem de vir antes do elemento e ser único";
        if (e) return js_throw_dom("HierarchyRequestError", e);
    }
    node_t *ref = old->next == nw ? nw->next : old->next;
    if (old != nw) detach(old);
    if (is_frag(nw)) { while (nw->first) { node_t *c = nw->first; insert_before(par, c, ref); after_insert(p, c); } }
    else { insert_before(par, nw, ref); after_insert(p, nw); }
    if (par->type == N_DOC && nw->type == N_ELEM) { doc_t *dd = doc_for(p, par); if (dd && dd->root == par) dd->html = nw; }
    page_dirty(p, par);
    return ARG(1);
}

NATIVE(nd_remove) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *n = this_node(thisv, "remove");
    if (!n) return JS_EXC;
    node_t *par = n->parent;
    if (!par) return JS_UNDEF;
    bool st = contains_style(n);
    detach(n);
    if (st && p->doc->sheet) { css_free(p->doc->sheet); p->doc->sheet = NULL; }
    page_dirty(p, par);
    return JS_UNDEF;
}

/* append/prepend/before/after/replaceWith (aceitam nós e strings) */
NATIVE(nd_multi) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *n = this_node(thisv, "append");
    if (!n) return JS_EXC;
    int op = self->u.nat.magic;
    node_t *par = op <= 1 ? n : n->parent;
    if (!par) return JS_UNDEF;
    /* DOM 4.2.6 (ParentNode/ChildNode): o irmão "viável" é procurado fora dos argumentos, antes de mexer na árvore */
    #define IN_ARGS(x) ({ bool _in = false; for (int _i = 0; _i < argc && !_in; _i++) if (node_of(argv[_i]) == (x)) _in = true; _in; })
    node_t *vprev = NULL, *vnext = NULL;
    if (op == 2) { vprev = n->prev; while (vprev && IN_ARGS(vprev)) vprev = vprev->prev; }
    if (op >= 3) { vnext = n->next; while (vnext && IN_ARGS(vnext)) vnext = vnext->next; }
    #undef IN_ARGS
    /* "convert nodes into a node": um só argumento vai direto; vários vão para um DocumentFragment novo */
    node_t *node;
    if (argc == 1) {
        node = to_insertable(p, argv[0]);
        if (!node) return JS_EXC;
    } else {
        node = new_node(doc_for(p, par), N_ELEM);
        if (!node) return js_throw_err(E_RANGE, "sem memória");
        node->name = "#fragment"; node->tag = T_UNKNOWN;
        for (int i = 0; i < argc; i++) {
            node_t *c = to_insertable(p, argv[i]);
            if (!c) return JS_EXC;
            TRYV(do_insert(p, node, c, NULL));
        }
    }
    if (argc == 0) return op == 4 && n->parent ? (detach(n), page_dirty(p, par), JS_UNDEF) : JS_UNDEF;
    node_t *ref = op == 0 ? NULL : op == 1 ? n->first : op == 2 ? (vprev ? vprev->next : par->first) : vnext;
    if (op == 4 && n->parent == par) {   /* replaceWith: troca o filho; se ele foi para o fragmento, só insere */
        TRYV(do_insert(p, par, node, n));
        detach(n);
        page_dirty(p, par);
        return JS_UNDEF;
    }
    TRYV(do_insert(p, par, node, ref));
    return JS_UNDEF;
}

doc_t *js_xdoc_new(js_page_t *p, bool xml, const char *url, const char *ctype);
static node_t *clone(doc_t *d, node_t *n, bool deep) {
    node_t *c = new_node(d, n->type);
    if (!c) return NULL;
    c->tag = n->tag;
    c->name = n->name;
    c->ns = n->ns;              /* DOM 4.5 "clone a node": namespace, prefixo e localName vão junto */
    c->nsuri = n->nsuri;
    c->noprefix = n->noprefix;
    c->pfx = n->pfx;
    c->odoc = d;
    c->started = n->started;   /* "cloning steps" do <script> (HTML 4.12.1) */
    if (n->type == N_TEXT || n->type == N_COMMENT) { c->text = arena_strndup(&d->arena, n->text, n->len); c->len = n->len; }
    if (n->type == N_ATTR) {
        const char *v = attr_value_of(n);
        c->len = (int)strlen(v);
        c->text = arena_strndup(&d->arena, v, c->len);
        return c;
    }
    if (n->nattrs) {
        c->attrs = arena_alloc(&d->arena, sizeof(attr_t) * (usize)n->nattrs);
        if (c->attrs) {
            memcpy(c->attrs, n->attrs, sizeof(attr_t) * (usize)n->nattrs);
            c->nattrs = c->acap = n->nattrs;
            for (int i = 0; i < c->nattrs; i++) c->attrs[i].an = NULL;
        }
    }
    if (deep) for (node_t *k = n->first; k; k = k->next) { node_t *kc = clone(d, k, true); if (kc) insert_before(c, kc, NULL); }
    if (deep && n->tag == T_TEMPLATE && n->tcontent && n->tcontent->first) {   /* "cloning steps" do template (HTML 4.12.3) */
        node_t *f = html_template_content(d, c);
        if (f) for (node_t *k = n->tcontent->first; k; k = k->next) { node_t *kc = clone(d, k, true); if (kc) insert_before(f, kc, NULL); }
    }
    return c;
}

NATIVE(nd_clone) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *n = this_node(thisv, "cloneNode");
    if (!n) return JS_EXC;
    bool deep = js_truthy(ARG(0));
    doc_t *src = doc_for(p, n);
    if (n->type == N_DOC) {   /* DOM 4.5: um documento novo do mesmo tipo, com o tipo do conteúdo e o URL */
        doc_t *d = js_xdoc_new(p, src && src->xml, src && src->url[0] ? src->url : p->url, src ? src->ctype : "text/html");
        if (!d) return js_throw_err(E_RANGE, "sem memória para o documento");
        if (deep) for (node_t *k = n->first; k; k = k->next) { node_t *kc = clone(d, k, true); if (kc) insert_before(d->root, kc, NULL); }
        for (node_t *k = d->root->first; k; k = k->next) if (k->type == N_ELEM) { d->html = k; break; }
        if (d->html && !d->xml)
            for (node_t *k = d->html->first; k; k = k->next) if (k->type == N_ELEM) { if (!d->head && k->tag == T_HEAD) d->head = k; if (!d->body && k->tag == T_BODY) d->body = k; }
        return wrapv(p, d->root);
    }
    return wrapv(p, clone(src ? src : p->doc, n, deep));
}

NATIVE(frag_by_id) {
    UNUSED_ARGS;
    node_t *n = this_node(thisv, "getElementById");
    if (!n) return JS_EXC;
    jsstr *id = js_tostr(ARG(0));
    if (!id) return JS_EXC;
    if (!id->len) return JS_NULL;
    node_t *f = node_by_id(n, id->d);
    return f && f != n ? wrapv(jv_o(thisv)->u.host.page, f) : JS_NULL;
}

NATIVE(frag_ctor) {   /* new DocumentFragment() */
    UNUSED_ARGS;
    js_page_t *p = cur_page();
    if (!p) return js_throw_err(E_TYPE, "DocumentFragment: sem documento");
    node_t *r = new_node(p->doc, N_ELEM);
    if (!r) return js_throw_err(E_RANGE, "memória insuficiente");
    r->name = "#fragment";
    r->tag = T_UNKNOWN;
    return wrapv(p, r);
}

/* Element.attachShadow (DOM 4.2.14): só elementos autônomos com hífen e a lista do padrão; uma sombra por elemento */
NATIVE(el_attach_shadow) {
    UNUSED_ARGS;
    node_t *n = this_node(thisv, "attachShadow");
    if (!n) return JS_EXC;
    js_page_t *p = jv_o(thisv)->u.host.page;
    jsv init = ARG(0);
    if (!jv_isobj(init)) return js_throw_err(E_TYPE, "attachShadow: o argumento deve ser um objeto { mode }");
    jsv mv = js_getn(init, "mode");
    if (mv == JS_EXC) return JS_EXC;
    jsstr *ms = jv_isstr(mv) ? jv_s(mv) : NULL;
    int mode = ms && !strcmp(ms->d, "open") ? 1 : ms && !strcmp(ms->d, "closed") ? 2 : 0;
    if (!mode) return js_throw_err(E_TYPE, "attachShadow: mode deve ser 'open' ou 'closed'");
    static const char *ok[] = {"article", "aside", "blockquote", "body", "div", "footer", "h1", "h2", "h3", "h4", "h5", "h6",
                               "header", "main", "nav", "p", "section", "span"};
    bool allowed = n->type == N_ELEM && n->name && n->ns == 0 && strchr(n->name, '-') != NULL;
    for (u32 i = 0; !allowed && n->type == N_ELEM && n->name && i < ARRAY_LEN(ok); i++) allowed = !strcmp(n->name, ok[i]);
    if (!allowed) return js_throw_dom("NotSupportedError", "este elemento não aceita uma raiz de sombra");
    if (n->shadow) return js_throw_dom("NotSupportedError", "o elemento já tem uma raiz de sombra");
    node_t *r = new_node(p->doc, N_ELEM);
    if (!r) return js_throw_err(E_RANGE, "memória insuficiente");
    r->name = "#fragment";
    r->tag = T_UNKNOWN;
    r->shadow_mode = (u8)mode;
    r->shadow = n;
    n->shadow = r;
    page_dirty(p, n);
    return wrapv(p, r);
}

/* Node.getRootNode({composed}): a raiz da árvore; com composed, atravessa as sombras até o documento */
NATIVE(nd_root_node) {
    UNUSED_ARGS;
    node_t *n = this_node(thisv, "getRootNode");
    if (!n) return JS_EXC;
    js_page_t *p = jv_o(thisv)->u.host.page;
    bool composed = false;
    if (jv_isobj(ARG(0))) { jsv c = js_getn(ARG(0), "composed"); if (c == JS_EXC) return JS_EXC; composed = js_truthy(c); }
    for (;;) {
        if (n->parent) n = n->parent;
        else if (composed && is_shadow_root(n)) n = n->shadow;
        else break;
    }
    if (n == p->doc->root) return jv_obj(p->document);
    return wrapv(p, n);
}

/* HTMLSlotElement.assignedNodes / assignedElements ({flatten} ignorado: sem slots aninhados de outra sombra) */
NATIVE(slot_assigned) {
    UNUSED_ARGS;
    node_t *s = this_node(thisv, "assignedNodes");
    if (!s) return JS_EXC;
    js_page_t *p = jv_o(thisv)->u.host.page;
    jsobj *out = js_newarr(0);
    node_t *r = s;
    while (r->parent) r = r->parent;
    if (!is_shadow_root(r) || !s->name || strcmp(s->name, "slot")) return jv_obj(out);
    const char *nm = node_attr(s, "name");
    if (!nm) nm = "";
    for (node_t *c = r->shadow->first; c; c = c->next) {
        if (self->u.nat.magic && c->type != N_ELEM) continue;
        if (c->type != N_ELEM && c->type != N_TEXT) continue;
        if (c->type == N_TEXT && *nm) continue;
        const char *cs = c->type == N_ELEM ? node_attr(c, "slot") : NULL;
        if (!strcmp(cs ? cs : "", nm)) js_arr_push(out, wrapv(p, c));
    }
    return jv_obj(out);
}

NATIVE(nd_contains) {
    UNUSED_ARGS;
    node_t *n = this_node(thisv, "contains");
    if (!n) return JS_EXC;
    node_t *o = node_of(ARG(0));
    return jv_bool(o && is_desc(o, n));
}

NATIVE(nd_haschild) {
    UNUSED_ARGS;
    node_t *n = this_node(thisv, "hasChildNodes");
    if (!n) return JS_EXC;
    return jv_bool(n->first != NULL);
}

static bool validate_extract(const char *ns, const char *q, u32 ql, int *pl, bool attr);

/* "valid attribute local name" (DOM 1.4): não vazio, sem espaço ASCII, NUL, '/', '=' nem '>' */
static bool valid_attr_local(const char *s, u32 n) {
    if (!n) return false;
    for (u32 i = 0; i < n; i++) {
        u8 c = (u8)s[i];
        if (!c || c == '/' || c == '=' || c == '>' || c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r') return false;
    }
    return true;
}

/* namespace de um argumento: null, undefined e "" viram NULL */
static jsv ns_arg(jsv v, const char **out) {
    *out = NULL;
    if (jv_isnullish(v)) return JS_UNDEF;
    jsstr *s = js_tostr(v);
    if (!s) return JS_EXC;
    if (s->len) *out = s->d;
    return JS_UNDEF;
}

static node_t *attr_arg(jsv v) {
    node_t *a = node_of(v);
    return a && a->type == N_ATTR ? a : NULL;
}

/* "set an attribute" (DOM 4.9): setAttributeNode(NS) e setNamedItem(NS) */
static jsv set_attr_node(js_page_t *p, node_t *el, jsv av) {
    node_t *an = attr_arg(av);
    if (!an) return js_throw_err(E_TYPE, "setAttributeNode: o argumento não é um Attr");
    if (an->owner && an->owner != el) return js_throw_dom("InUseAttributeError", "o Attr já pertence a outro elemento");
    const char *local = an->pfx ? an->name + strlen(an->pfx) + 1 : an->name;
    int i = attr_by_ns(el, an->nsuri, local);
    if (i >= 0 && el->attrs[i].an == an) return av;
    if (i < 0) {
        attr_append(p, el, an->name, an->nsuri, an->pfx, an->text ? an->text : "", an->text ? an->len : 0, an);
        return JS_NULL;
    }
    /* "replace an attribute": o novo toma o lugar do antigo, que sai solto com o valor dele */
    node_t *old = attr_live(p, el, i);
    attr_t *a = &el->attrs[i];
    const char *oldv = a->value;
    js_mo_attr(el, a->name, oldv);
    attr_detach(a);
    doc_t *d = el->odoc ? el->odoc : p->doc;
    *a = (attr_t){ .name = an->name, .value = arena_strndup(&d->arena, an->text ? an->text : "", an->text ? an->len : 0),
                   .ns = an->nsuri, .pfx = an->pfx, .an = an };
    an->owner = el;
    if (el->ce_state == 1) ce_attr_changed(el, a->name, oldv, a->value, (int)strlen(a->value));
    page_dirty(p, el);
    attr_hooks(p, el, a->name, false);
    return wrapv(p, old);
}

/* o nome do setAttribute/toggleAttribute: em minúsculas ASCII num elemento HTML de documento HTML */
static char *attr_qname_for(node_t *n, jsstr *k, char *sb, usize sbn) {
    char *b = k->len < sbn ? sb : kmalloc(k->len + 1);
    if (!b) return NULL;
    bool lc = attr_html_case(n);
    for (u32 i = 0; i < k->len; i++) b[i] = lc && k->d[i] >= 'A' && k->d[i] <= 'Z' ? (char)(k->d[i] + 32) : k->d[i];
    b[k->len] = 0;
    return b;
}

/* Element: getAttribute(0) setAttribute(1) removeAttribute(2) hasAttribute(3) toggleAttribute(4) getAttributeNode(5)
   setAttributeNode(6) removeAttributeNode(7) getAttributeNS(8) setAttributeNS(9) removeAttributeNS(10)
   hasAttributeNS(11) getAttributeNodeNS(12) setAttributeNodeNS(13) getAttributeNames(14) hasAttributes(15) */
NATIVE(el_attr) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *n = this_node(thisv, "getAttribute");
    if (!n) return JS_EXC;
    int m = self->u.nat.magic;
    static const u8 need[16] = { 1, 2, 1, 1, 1, 1, 1, 1, 2, 3, 2, 2, 2, 1, 0, 0 };
    if (argc < need[m]) return js_throw_err(E_TYPE, "Element: faltam argumentos");
    if (n->type != N_ELEM) return m == 14 ? jv_obj(js_newarr(0)) : m == 15 || m == 3 || m == 11 ? JS_FALSE : JS_NULL;
    if (m == 14) {
        jsobj *a = js_newarr(0);
        for (int i = 0; i < n->nattrs; i++) js_arr_push(a, jv_str(js_strz(n->attrs[i].name)));
        return jv_obj(a);
    }
    if (m == 15) return jv_bool(n->nattrs > 0);
    if (m == 6 || m == 13) return set_attr_node(p, n, ARG(0));
    if (m == 7) {
        node_t *an = attr_arg(ARG(0));
        if (!an) return js_throw_err(E_TYPE, "removeAttributeNode: o argumento não é um Attr");
        int i = an->owner == n ? attr_index_of(an) : -1;
        if (i < 0) return js_throw_dom("NotFoundError", "removeAttributeNode: o Attr não pertence a este elemento");
        attr_remove_at(p, n, i);
        return ARG(0);
    }
    if (m >= 8) {   /* variantes com namespace */
        const char *ns;
        if (ns_arg(ARG(0), &ns) == JS_EXC) return JS_EXC;
        jsstr *l = js_tostr(ARG(1));
        if (!l) return JS_EXC;
        if (m == 9) {
            int pl;
            if (!validate_extract(ns, l->d, l->len, &pl, true)) return JS_EXC;
            jsstr *v = js_tostr(ARG(2));
            if (!v) return JS_EXC;
            const char *local = pl >= 0 ? l->d + pl + 1 : l->d;
            int i = attr_by_ns(n, ns, local);
            if (i >= 0) { attr_change_at(p, n, i, v->d, (int)v->len); return JS_UNDEF; }
            char pb[64], *pfx = NULL;
            if (pl >= 0) {
                pfx = pl < (int)sizeof pb ? pb : kmalloc((usize)pl + 1);
                if (!pfx) return js_throw_err(E_RANGE, "sem memória");
                memcpy(pfx, l->d, (usize)pl);
                pfx[pl] = 0;
            }
            attr_append(p, n, l->d, ns, pfx, v->d, (int)v->len, NULL);
            if (pfx && pfx != pb) kfree(pfx);
            return JS_UNDEF;
        }
        int i = attr_by_ns(n, ns, l->d);
        switch (m) {
        case 8: return i >= 0 ? jv_str(js_strz(n->attrs[i].value)) : JS_NULL;
        case 10: if (i >= 0) attr_remove_at(p, n, i); return JS_UNDEF;
        case 11: return jv_bool(i >= 0);
        case 12: return i >= 0 ? wrapv(p, attr_live(p, n, i)) : JS_NULL;
        }
        return JS_UNDEF;
    }
    jsstr *k = js_tostr(ARG(0));
    if (!k) return JS_EXC;
    int i = attr_by_qname(n, k->d);
    switch (m) {
    case 0: return i >= 0 ? jv_str(js_strz(n->attrs[i].value)) : JS_NULL;
    case 2: if (i >= 0) attr_remove_at(p, n, i); return JS_UNDEF;
    case 3: return jv_bool(i >= 0);
    case 5: return i >= 0 ? wrapv(p, attr_live(p, n, i)) : JS_NULL;
    case 1: case 4: {
        if (!valid_attr_local(k->d, k->len))
            return js_throw_dom("InvalidCharacterError", m == 1 ? "setAttribute: nome de atributo inválido" : "toggleAttribute: nome de atributo inválido");
        if (m == 4) {
            bool has_force = argc > 1 && argv[1] != JS_UNDEF, force = has_force && js_truthy(argv[1]);
            if (i >= 0) { if (has_force && force) return JS_TRUE; attr_remove_at(p, n, i); return JS_FALSE; }
            if (has_force && !force) return JS_FALSE;
        }
        jsstr *v = m == 1 ? js_tostr(ARG(1)) : A[A_empty];
        if (!v) return JS_EXC;
        if (i >= 0) attr_change_at(p, n, i, v->d, (int)v->len);
        else {
            char sb[64];
            char *q = attr_qname_for(n, k, sb, sizeof sb);
            if (!q) return js_throw_err(E_RANGE, "sem memória");
            attr_append(p, n, q, NULL, NULL, v->d, (int)v->len, NULL);
            if (q != sb) kfree(q);
        }
        if (m == 1 && !n->ns && !strcmp(n->attrs[i >= 0 ? i : n->nattrs - 1].name, "value") && n->ctrl &&
            (n->ctrl->kind == C_BUTTON || n->ctrl->kind == C_SUBMIT || n->ctrl->kind == C_RESET))
            strncpy(n->ctrl->label, v->d, sizeof n->ctrl->label - 1);
        return m == 4 ? JS_TRUE : JS_UNDEF;
    }
    }
    return JS_UNDEF;
}

/* document.createAttribute(local) e createAttributeNS(ns, qname) (DOM 4.5): um Attr solto */
NATIVE(doc_create_attr) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *dn = node_of(thisv);
    if (!p || !dn) return js_throw_err(E_TYPE, "createAttribute: não é um Document");
    doc_t *d = doc_for(p, dn);
    int m = self->u.nat.magic;
    if (argc < (m ? 2 : 1)) return js_throw_err(E_TYPE, "createAttribute: faltam argumentos");
    const char *ns = NULL;
    if (m && ns_arg(ARG(0), &ns) == JS_EXC) return JS_EXC;
    jsstr *q = js_tostr(ARG(m ? 1 : 0));
    if (!q) return JS_EXC;
    int pl = -1;
    if (m) { if (!validate_extract(ns, q->d, q->len, &pl, true)) return JS_EXC; }
    else if (!valid_attr_local(q->d, q->len)) return js_throw_dom("InvalidCharacterError", "createAttribute: nome inválido");
    node_t *an = new_node(d, N_ATTR);
    if (!an) return js_throw_err(E_RANGE, "sem memória");
    char *nm = arena_strndup(&d->arena, q->d, (int)q->len);
    if (!m && !d->xml) for (char *c = nm; *c; c++) if (*c >= 'A' && *c <= 'Z') *c = (char)(*c + 32);
    an->name = nm;
    an->nsuri = ns ? arena_strndup(&d->arena, ns, (int)strlen(ns)) : NULL;
    an->pfx = pl >= 0 ? arena_strndup(&d->arena, q->d, pl) : NULL;
    an->text = (char *)"";
    return wrapv(p, an);
}

NATIVE(el_query) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *n = this_node(thisv, "querySelector");
    if (!n) return JS_EXC;
    if (argc < 1) return js_throw_err(E_TYPE, "querySelector: falta o seletor");
    return query(p, n, ARG(0), self->u.nat.magic == 1);
}

#define NS_HTML "http://www.w3.org/1999/xhtml"
#define NS_SVG "http://www.w3.org/2000/svg"
/* nome qualificado, localName e namespace de um elemento (as mesmas regras dos getters tagName/localName/namespaceURI) */
static const char *el_local(node_t *n) {
    if (n->pfx) return n->name;
    if (n->ns == 2 && !n->noprefix) { const char *c = strchr(n->name, ':'); if (c) return c + 1; }
    return n->name;
}
static const char *el_ns(node_t *n) {
    if (n->nsuri) return *n->nsuri ? n->nsuri : NULL;
    return n->ns == 1 ? NS_SVG : NS_HTML;
}
static bool el_qname_eq(node_t *n, const char *q, bool lower) {
    if (!n->pfx) return qname_eq(n->name, q, lower);
    usize pl = strlen(n->pfx);
    for (usize i = 0; i < pl; i++) {
        char c = q[i];
        if (!c) return false;
        if (lower && c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (n->pfx[i] != c) return false;
    }
    return q[pl] == ':' && qname_eq(n->name, q + pl + 1, lower);
}

static bool ascii_ws(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r'; }

/* o elemento tem todas as classes da lista (tokens separados por espaço ASCII); quirks: sem caixa */
static bool has_classes(node_t *n, const char *want, bool ci) {
    const char *cl = node_attr(n, "class");
    if (!cl) return false;
    for (const char *w = want; *w;) {
        while (*w && ascii_ws(*w)) w++;
        if (!*w) break;
        const char *we = w;
        while (*we && !ascii_ws(*we)) we++;
        usize wl = (usize)(we - w);
        bool hit = false;
        for (const char *c = cl; *c && !hit;) {
            while (*c && ascii_ws(*c)) c++;
            const char *ce = c;
            while (*ce && !ascii_ws(*ce)) ce++;
            if ((usize)(ce - c) == wl) hit = ci ? !strncasecmp(c, w, wl) : !memcmp(c, w, wl);
            c = ce;
        }
        if (!hit) return false;
        w = we;
    }
    return true;
}

/* os descendentes de n que casam a consulta getElementsBy*: op 0 nome qualificado, 1 classes, 2 name, 3 namespace +
   localName; vai para o vetor a, em ordem da árvore */
static void bytag_collect(js_page_t *p, node_t *n, int op, const char *s, u32 slen, const char *ns, bool anyns, jsobj *a) {
    bool all = slen == 1 && s[0] == '*';
    bool quirks = op == 1 && sel_quirks(doc_for(p, n));
    bool blank = true;
    for (u32 i = 0; i < slen; i++) if (!ascii_ws(s[i])) blank = false;
    if (op == 1 && blank) return;
    for (node_t *q = n->first; q;) {
        if (q->type == N_ELEM) {
            bool ok;
            switch (op) {
            case 0: ok = all || el_qname_eq(q, s, attr_html_case(q)); break;
            case 1: ok = has_classes(q, s, quirks); break;
            case 2: { const char *v = q->ns ? NULL : node_attr(q, "name"); ok = v && !strcmp(v, s); break; }
            default: ok = (anyns || ns_eq(el_ns(q), ns)) && (all || !strcmp(el_local(q), s)); break;
            }
            if (ok) js_arr_push(a, jv_obj(wrap(p, q)));
            if (q->first) { q = q->first; continue; }
        }
        while (q && q != n && !q->next) q = q->parent;
        if (!q || q == n) break;
        q = q->next;
    }
}

/* coleção viva (DOM 4.2.10): CL_DATASET cujo extra é o vetor [op, s, ns, anyns, cache, geração]; o cache é refeito
   quando o DOM mudou desde a última leitura (js_dom_gen sobe em toda mutação e a cada entrada no JS) */
static bool is_live(jsobj *o) {
    return o->cls == CL_DATASET && jv_isobj(o->u.host.extra) && jv_o(o->u.host.extra)->cls == CL_ARRAY &&
           jv_o(o->u.host.extra)->alen == LV_N;
}
static jsobj *live_items(jsobj *o) {
    jsobj *sp = jv_o(o->u.host.extra);
    if (jv_isobj(sp->arr[LV_CACHE]) && sp->arr[LV_GEN] == jv_int((int)(js_dom_gen & 0x3fffffff))) return jv_o(sp->arr[LV_CACHE]);
    jsobj *a = js_newarr(0);
    sp->arr[LV_CACHE] = jv_obj(a);
    jsstr *str = jv_s(sp->arr[LV_S]);
    bytag_collect(o->u.host.page, o->u.host.node, (int)jv_n(sp->arr[LV_OP]), str->d, str->len,
                  jv_isstr(sp->arr[LV_NS]) ? jv_s(sp->arr[LV_NS])->d : NULL, sp->arr[LV_ANY] == JS_TRUE, a);
    sp->arr[LV_GEN] = jv_int((int)(js_dom_gen & 0x3fffffff));
    return a;
}
static jsv live_get(jsobj *o, jsstr *k, bool *found) {
    jsobj *a = live_items(o);
    if (k == A[A_length]) { *found = true; return jv_int((int)a->alen); }
    u32 idx;
    if (js_str_isindex(k, &idx)) { if (idx < a->alen) { *found = true; return a->arr[idx]; } return JS_UNDEF; }
    if (!k->len || k->sym || js_ownprop(o, k) || js_findprop(o->proto, k, NULL)) return JS_UNDEF;
    if ((int)jv_n(jv_o(o->u.host.extra)->arr[LV_OP]) == 2) return JS_UNDEF;   /* NodeList: sem nomes */
    for (u32 i = 0; i < a->alen; i++) {   /* nomes suportados do HTMLCollection: id, ou name nos do espaço HTML */
        node_t *n = node_of(a->arr[i]);
        const char *id = n ? node_attr(n, "id") : NULL, *nm = n && !n->ns ? node_attr(n, "name") : NULL;
        if ((id && !strcmp(id, k->d)) || (nm && !strcmp(nm, k->d))) { *found = true; return a->arr[i]; }
    }
    return JS_UNDEF;
}

/* getElementsByTagName(0), getElementsByClassName(1), getElementsByName(2), getElementsByTagNameNS(3) (DOM 4.2.6, HTML
   3.1.5): coleção viva dos descendentes em ordem da árvore */
NATIVE(el_bytag) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *n = this_node(thisv, "getElementsByTagName");
    if (!n) return JS_EXC;
    int op = self->u.nat.magic;
    if (argc < (op == 3 ? 2 : 1)) return js_throw_err(E_TYPE, "getElementsBy*: faltam argumentos");
    jsv ns = JS_NULL;
    bool anyns = false;
    if (op == 3) {
        if (!jv_isnullish(ARG(0))) {
            jsstr *x = js_tostr(ARG(0));
            if (!x) return JS_EXC;
            if (x->len == 1 && x->d[0] == '*') anyns = true; else if (x->len) ns = jv_str(x);
        }
    }
    jsstr *s = js_tostr(ARG(op == 3 ? 1 : 0));
    if (!s) return JS_EXC;
    jsobj *sp = js_newarr(0);
    js_arr_push(sp, jv_int(op));
    js_arr_push(sp, jv_str(s));
    js_arr_push(sp, ns);
    js_arr_push(sp, jv_bool(anyns));
    js_arr_push(sp, JS_UNDEF);
    js_arr_push(sp, JS_UNDEF);
    jsobj *proto = op == 2 ? (p->realm->p_nodelist ? p->realm->p_nodelist : p->realm->p_array)
                           : (p->realm->p_hcoll ? p->realm->p_hcoll : p->realm->p_array);
    jsobj *o = mkhost(p, CL_DATASET, proto, n);
    o->u.host.extra = jv_obj(sp);
    return jv_obj(o);
}

NATIVE(el_matches) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *n = this_node(thisv, "matches");
    if (!n) return JS_EXC;
    if (argc < 1) return js_throw_err(E_TYPE, "matches: falta o seletor");
    jsstr *s = js_tostr(ARG(0));
    if (!s) return JS_EXC;
    bool bad;
    sel_list *l = sel_get(s->d, (int)s->len, &bad);
    if (!l) return js_throw_dom("SyntaxError", bad ? "seletor inválido" : "sem memória para o seletor");
    sel_ctx c;
    sel_ctx_init(p, n, &c);
    if (self->u.nat.magic == 0) return jv_bool(n->type == N_ELEM && sel_match(l, n, &c));
    for (node_t *q = n; q; q = q->parent) if (q->type == N_ELEM && sel_match(l, q, &c)) return wrapv(p, q);   /* closest */
    return JS_NULL;
}

NATIVE(el_rect) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *n = this_node(thisv, "getBoundingClientRect");
    if (!n) return JS_EXC;
    rect_acc r = node_rect(p, n);
    jsobj *o = js_newobj(p->realm->p_object);
    int y0 = r.any ? r.y0 - p->scroll : 0, y1 = r.any ? r.y1 - p->scroll : 0;
    int x0 = r.any ? r.x0 : 0, x1 = r.any ? r.x1 : 0;
    js_defn(o, "x", jv_int(x0), 0);
    js_defn(o, "y", jv_int(y0), 0);
    js_defn(o, "left", jv_int(x0), 0);
    js_defn(o, "top", jv_int(y0), 0);
    js_defn(o, "right", jv_int(x1), 0);
    js_defn(o, "bottom", jv_int(y1), 0);
    js_defn(o, "width", jv_int(x1 - x0), 0);
    js_defn(o, "height", jv_int(y1 - y0), 0);
    if (p->realm->p_domrectw) o->proto = p->realm->p_domrectw;
    return jv_obj(o);
}

/* passos de atualização do foco (HTML 6.6.4): blur e focusout no antigo (o foco já saiu dele), depois focus e
   focusin no novo; FocusEvent com relatedTarget, blur/focus sem borbulhar */
static void fire_focus(js_page_t *p, node_t *t, const char *type, bool bubbles, node_t *rel) {
    jsobj *ev = new_event(p, js_intern(type, -1), bubbles);
    ev_set_iface(p, ev, 8);
    js_defprop(ev, js_intern("cancelable", -1), JS_FALSE, 0);
    js_defn(ev, "relatedTarget", wrapv(p, rel), 0);
    dispatch(p, t, ev);
}
static void focus_move(js_page_t *p, node_t *n) {
    node_t *old = p->focus;
    if (old == n) return;
    if (old) {
        set_focus(p, NULL);
        fire_focus(p, old, "blur", false, n);
        fire_focus(p, old, "focusout", true, n);
        if (p->focus) return;   /* um ouvinte do blur moveu o foco: vale o dele */
    }
    if (!n) return;
    set_focus(p, n);
    fire_focus(p, n, "focus", false, old);
    if (p->focus == n) fire_focus(p, n, "focusin", true, old);
}

NATIVE(el_misc) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *n = this_node(thisv, "focus");
    if (!n) return JS_EXC;
    switch (self->u.nat.magic) {
    case 0: if (focusable(n)) focus_move(p, n); break;           /* focus */
    case 1: if (p->focus == n) focus_move(p, NULL); break;        /* blur */
    case 2: {                                                     /* click */
        jsobj *ev = new_event(p, js_intern("click", -1), true);
        ev_set_iface(p, ev, 5);   /* HTML "click()": um PointerEvent sintético */
        js_defprop(ev, js_intern("isTrusted", -1), JS_FALSE, 0);
        dispatch(p, n, ev);
        break;
    }
    case 3: {                                                     /* scrollIntoView */
        rect_acc r = node_rect(p, n);
        if (r.any) p->scroll_req = MAX(0, r.y0 - 10);
        break;
    }
    case 4: if (n->tag == T_FORM) p->submit_req = n; break;       /* submit */
    case 5: {                                                     /* reset */
        doc_t *d = p->doc;
        for (int i = 0; i < d->nctrls; i++) {
            ctrl_t *c = d->ctrls[i];
            if (c->form != n) continue;
            const char *v = node_attr(c->node, "value");
            if (c->kind == C_TEXT || c->kind == C_PASSWORD) strncpy(c->buf, v ? v : "", (usize)c->cap - 1);
            if (c->kind == C_CHECK || c->kind == C_RADIO) c->checked = node_attr(c->node, "checked") != NULL;
        }
        p->dirty = true;
        break;
    }
    case 6: {                                                     /* requestSubmit */
        jsobj *ev = new_event(p, js_intern("submit", -1), true);
        ev_set_iface(p, ev, 19);
        if (!dispatch(p, n, ev)) p->submit_req = n;
        break;
    }
    case 7: {                                                     /* select (texto) */
        break;
    }
    }
    return JS_UNDEF;
}

NATIVE(el_adjacent) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *n = this_node(thisv, "insertAdjacentHTML");
    if (!n) return JS_EXC;
    jsstr *pos = js_tostr(ARG(0));
    if (!pos) return JS_EXC;
    jsv what = ARG(1);
    int op = self->u.nat.magic;   /* 0 HTML, 1 elemento, 2 texto */
    /* DOM 4.9 "insert adjacent": a posição primeiro (SyntaxError antes de mexer em qualquer nó) */
    node_t *par, *ref;
    if (!strcasecmp(pos->d, "beforebegin")) { par = n->parent; ref = n; }
    else if (!strcasecmp(pos->d, "afterbegin")) { par = n; ref = n->first; }
    else if (!strcasecmp(pos->d, "beforeend")) { par = n; ref = NULL; }
    else if (!strcasecmp(pos->d, "afterend")) { par = n->parent; ref = n->next; }
    else return js_throw_dom("SyntaxError", "insertAdjacent: posição inválida");
    if (op == 1) {
        node_t *e = arg_node(what, "insertAdjacentElement");
        if (!e) return JS_EXC;
        if (!par) return JS_NULL;
        if (ref == e) ref = e->next;
        TRYV(do_insert(p, par, e, ref));
        return what;
    }
    if (op == 2) {
        jsstr *s = js_tostr(what);
        if (!s) return JS_EXC;
        if (!par) return JS_UNDEF;
        node_t *t = new_text(doc_for(p, n), s->d, (int)s->len);
        if (!t) return js_throw_err(E_RANGE, "sem memória");
        TRYV(do_insert(p, par, t, ref));
        return JS_UNDEF;
    }
    if (!par || par->type == N_DOC) return par ? js_throw_dom("NoModificationAllowedError", "insertAdjacentHTML: o pai é o documento") : JS_UNDEF;
    jsstr *s = js_tostr(what);
    if (!s) return JS_EXC;
    node_t *tmp = new_elem(p->doc, "div", 3);
    if (!tmp) return JS_UNDEF;
    html_parse_fragment(p->doc, tmp, s->d, (int)s->len);
    while (tmp->first) { node_t *c = tmp->first; insert_before(par, c, ref); after_insert_html(p, c); }
    page_dirty(p, par);
    return JS_UNDEF;
}

/* document */
NATIVE(doc_byid) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    if (!p) return JS_NULL;
    jsstr *s = js_tostr(ARG(0));
    if (!s) return JS_EXC;
    if (!s->len) return JS_NULL;   /* DOM 4.2.4: id vazio nunca casa */
    node_t *root = node_of(thisv);
    if (!root) root = p->doc->root;
    for (node_t *n = root->first; n;) {
        if (n->type == N_ELEM) {
            const char *v = node_attr(n, "id");
            if (v && !strcmp(v, s->d)) return wrapv(p, n);
        }
        if (n->first) n = n->first;
        else {
            while (n && !n->next && n != root) n = n->parent;
            if (!n || n == root) break;
            n = n->next;
        }
    }
    return JS_NULL;
}

/* "valid element local name" (DOM 4.9, regra de 2025): começa com letra ASCII e depois nada de espaço, NUL, '/' ou '>';
   senão começa com ':', '_' ou não ASCII e segue com alfanumérico, '-', '.', ':', '_' ou não ASCII */
static bool valid_elem_local(const char *s, u32 n) {
    if (!n) return false;
    u8 c0 = (u8)s[0];
    if (isalpha(c0)) {
        for (u32 i = 1; i < n; i++) {
            u8 c = (u8)s[i];
            if (c == 0 || c == '/' || c == '>' || c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r') return false;
        }
        return true;
    }
    if (!(c0 == ':' || c0 == '_' || c0 >= 0x80)) return false;
    for (u32 i = 1; i < n; i++) {
        u8 c = (u8)s[i];
        if (!(isalnum(c) || c == '-' || c == '.' || c == ':' || c == '_' || c >= 0x80)) return false;
    }
    return true;
}

/* uso interno de createDocument/createHTMLDocument (DOM 4.5.1): URL "about:blank" e o tipo do conteúdo */
NATIVE(doc_seturl) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    node_t *n = node_of(thisv);
    doc_t *d = p && n ? doc_for(p, n) : NULL;
    if (!d || d == p->doc) return JS_UNDEF;
    jsstr *u = js_tostr(ARG(0));
    if (!u) return JS_EXC;
    snprintf(d->url, sizeof d->url, "%s", u->d);
    if (argc > 1 && jv_isstr(argv[1])) snprintf(d->ctype, sizeof d->ctype, "%s", jv_s(argv[1])->d);
    return JS_UNDEF;
}

NATIVE(doc_create) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    if (!p) return JS_NULL;
    node_t *dn = node_of(thisv);
    doc_t *dd = dn ? doc_for(p, dn) : p->doc;   /* o documento em que o método foi chamado (DOMParser, createHTMLDocument) */
    jsstr *s = js_tostr(ARG(0));
    if (!s) return JS_EXC;
    node_t *n;
    switch (self->u.nat.magic) {
    case 0:
        if (!valid_elem_local(s->d, s->len)) return js_throw_dom("InvalidCharacterError", "createElement: o nome não é um nome de elemento válido");
        n = new_elem(dd, s->d, (int)s->len);
        if (n && ce_count) {   /* createElement(nome, {is}) de um custom element definido: construído na hora */
            if (jv_isobj(ARG(1))) {
                jsv is = js_getn(ARG(1), "is");
                TRYV(is);
                if (jv_isstr(is)) set_attr(p, n, "is", jv_s(is)->d, (int)jv_s(is)->len);
            }
            jsv def = ce_def_for(p, n);
            if (jv_isobj(def)) { ce_upgrade(p, n, def); if (js_pending()) return JS_EXC; }
        }
        break;
    case 1: n = new_text(dd, s->d, (int)s->len); break;
    case 2: n = new_node(dd, N_ELEM); if (n) { n->name = "#fragment"; n->tag = T_UNKNOWN; } break;
    case 5: {   /* DOMImplementation.createDocumentType(nome, publicId, systemId) (DOM 4.5.1); o nome já validado no pacote */
        jsstr *pu = js_tostr(ARG(1)), *sy = pu ? js_tostr(ARG(2)) : NULL;
        if (!sy) return JS_EXC;
        n = node_new_doctype(dd, s->d, (int)s->len, pu->d, (int)pu->len, sy->d, (int)sy->len);
        break;
    }
    case 4: {   /* createProcessingInstruction(target, data) (DOM 4.5) */
        jsstr *dt = js_tostr(ARG(1));
        if (!dt) return JS_EXC;
        bool okname = s->len > 0;
        for (u32 i = 0; i < s->len && okname; i++) {
            u8 c = (u8)s->d[i];
            bool start = isalpha(c) || c == '_' || c == ':' || c >= 0x80;
            if (!(start || (i && (isdigit(c) || c == '-' || c == '.')))) okname = false;
        }
        if (!okname) return js_throw_dom("InvalidCharacterError", "createProcessingInstruction: o target não é um nome válido");
        if (strstr(dt->d, "?>")) return js_throw_dom("InvalidCharacterError", "createProcessingInstruction: os dados contêm '?>'");
        n = new_node(dd, N_COMMENT);
        if (n) {
            n->name = arena_strndup(&dd->arena, s->d, (int)s->len);
            n->text = arena_strndup(&dd->arena, dt->d, (int)dt->len);
            n->len = (int)dt->len;
        }
        break;
    }
    default: n = new_node(dd, N_COMMENT); if (n) { n->text = arena_strndup(&dd->arena, s->d, (int)s->len); n->len = (int)s->len; } break;
    }
    return wrapv(p, n);
}

/* new Image(largura?, altura?): <img> fora do documento */
NATIVE(img_ctor) {
    UNUSED_ARGS;
    js_page_t *p = cur_page();
    if (!p) return js_throw_err(E_TYPE, "Image: sem documento");
    node_t *n = new_elem(p->doc, "img", 3);
    if (!n) return js_throw_err(E_RANGE, "sem memória");
    const char *names[2] = { "width", "height" };
    for (int i = 0; i < 2 && i < argc; i++) {
        if (argv[i] == JS_UNDEF) continue;
        double x = js_tonum(argv[i]);
        if (js_pending()) return JS_EXC;
        char b[16];
        snprintf(b, sizeof b, "%u", x == x && x >= 0 && x < 2147483647.0 ? (u32)x : 0u);
        set_attr(p, n, names[i], b, (int)strlen(b));
    }
    return wrapv(p, n);
}

NATIVE(img_decode) {
    UNUSED_ARGS;
    node_t *n = node_of(thisv);
    js_page_t *p = page_of(thisv);
    if (!n || !p || n->tag != T_IMG) return js_throw_err(E_TYPE, "decode: não é um HTMLImageElement");
    jsobj *pr = js_promise_new();
    if (!n->img && (node_attr(n, "src") || node_attr(n, "srcset"))) img_refresh(p, n);
    if (!p->imgdec) p->imgdec = js_newarr(0);
    js_arr_push(p->imgdec, thisv);
    js_arr_push(p->imgdec, jv_obj(pr));
    return jv_obj(pr);
}

/* createElementNS (DOM 4.5): "validate and extract" (DOM 4.9) e o elemento no namespace pedido */
#define NS_HTML "http://www.w3.org/1999/xhtml"
#define NS_SVG "http://www.w3.org/2000/svg"
#define NS_XML "http://www.w3.org/XML/1998/namespace"
#define NS_XMLNS "http://www.w3.org/2000/xmlns/"
static bool valid_ns_prefix(const char *s, u32 n) {
    if (!n) return false;
    for (u32 i = 0; i < n; i++) {
        u8 c = (u8)s[i];
        if (c == 0 || c == '/' || c == '>' || c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r') return false;
    }
    return true;
}

/* devolve false com a exceção já lançada; *pl = tamanho do prefixo (-1 = sem prefixo) */
static bool validate_extract(const char *ns, const char *q, u32 ql, int *pl, bool attr) {
    const char *c = NULL;
    for (u32 i = 0; i < ql && !c; i++) if (q[i] == ':') c = q + i;
    *pl = c ? (int)(c - q) : -1;
    const char *loc = c ? c + 1 : q;
    u32 ll = c ? ql - (u32)(c - q) - 1 : ql;
    if (*pl >= 0 && !valid_ns_prefix(q, (u32)*pl)) { js_throw_dom("InvalidCharacterError", "createElementNS: prefixo inválido"); return false; }
    if (attr ? !valid_attr_local(loc, ll) : !valid_elem_local(loc, ll)) { js_throw_dom("InvalidCharacterError", "nome local inválido"); return false; }
    bool pxml = *pl == 3 && !memcmp(q, "xml", 3), pxmlns = *pl == 5 && !memcmp(q, "xmlns", 5);
    bool qxmlns = ql == 5 && !memcmp(q, "xmlns", 5);
    const char *err = NULL;
    if (*pl >= 0 && !ns) err = "prefixo sem namespace";
    else if (pxml && strcmp(ns, NS_XML)) err = "o prefixo xml exige o namespace XML";
    else if ((qxmlns || pxmlns) && (!ns || strcmp(ns, NS_XMLNS))) err = "xmlns exige o namespace XMLNS";
    else if (ns && !strcmp(ns, NS_XMLNS) && !qxmlns && !pxmlns) err = "o namespace XMLNS exige xmlns";
    if (err) { js_throw_dom("NamespaceError", err); return false; }
    return true;
}

NATIVE(doc_create_ns) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    if (!p) return JS_NULL;
    node_t *dn = node_of(thisv);
    doc_t *dd = dn ? doc_for(p, dn) : p->doc;
    jsstr *nss = jv_isnullish(ARG(0)) ? NULL : js_tostr(ARG(0));
    if (!jv_isnullish(ARG(0)) && !nss) return JS_EXC;
    const char *ns = nss && nss->len ? nss->d : NULL;   /* "" vira null */
    jsstr *q = js_tostr(ARG(1));
    if (!q) return JS_EXC;
    int pl;
    if (!validate_extract(ns, q->d, q->len, &pl, false)) return JS_EXC;
    const char *loc = pl >= 0 ? q->d + pl + 1 : q->d;
    int ll = pl >= 0 ? (int)q->len - pl - 1 : (int)q->len;
    node_t *n = new_node(dd, N_ELEM);
    if (!n) return js_throw_err(E_RANGE, "sem memória");
    n->name = arena_strndup(&dd->arena, loc, ll);
    n->pfx = pl >= 0 ? arena_strndup(&dd->arena, q->d, pl) : NULL;
    n->noprefix = 1;
    if (ns && !strcmp(ns, NS_HTML)) {
        n->tag = (u16)tag_lookup(n->name);   /* sensível à caixa: createElementNS(html, "DIV") é HTMLUnknownElement */
        if (pl < 0 && html_tag_name(n->tag)) n->name = html_tag_name(n->tag);
    } else if (ns && !strcmp(ns, NS_SVG)) {
        n->ns = 1;
        n->tag = (u16)(!strcmp(n->name, "svg") ? T_SVG : T_UNKNOWN);
    } else {
        n->ns = 2;
        n->tag = T_UNKNOWN;
        n->nsuri = ns ? arena_strndup(&dd->arena, ns, (int)strlen(ns)) : "";
    }
    return wrapv(p, n);
}

NATIVE(doc_write) {
    UNUSED_ARGS;
    js_page_t *p = cur_page();
    if (!p) return JS_UNDEF;
    sbuf_t sb = {0};
    for (int i = 0; i < argc; i++) { jsstr *s = js_tostr(argv[i]); if (!s) { sb_free(&sb); return JS_EXC; } sb_putn(&sb, s->d, (int)s->len); }
    if (self->u.nat.magic) sb_putc(&sb, '\n');
    if (!p->in_script || !p->cur_script || !p->cur_script->parent) {
        js_console_log(2, "document.write ignorado (fora do carregamento da página)");
        sb_free(&sb);
        return JS_UNDEF;
    }
    node_t *tmp = new_elem(p->doc, "div", 3);
    if (tmp && sb.len) {
        html_parse_fragment(p->doc, tmp, sb.p, sb.len);
        unstart_scripts(tmp, 0);   /* document.write: os scripts escritos rodam, ao contrário dos do innerHTML */
        node_t *par = p->cur_script->parent, *ref = p->cur_script->next;
        while (tmp->first) { node_t *c = tmp->first; insert_before(par, c, ref); after_insert(p, c); }
    }
    sb_free(&sb);
    return JS_UNDEF;
}

/* window.length: número de iframes */
NATIVE(w_frames_len) {
    UNUSED_ARGS;
    js_page_t *p = page_of_global(thisv);
    if (!p) p = cur_page();
    return jv_int(p ? p->nkids : 0);
}

/* window.open(url, target, features): iframe com nome → navega o iframe; _self/_parent/_top → navega a janela;
 * senão pede ao anfitrião uma vista nova (createWebViewWithConfiguration) */
NATIVE(w_open) {
    UNUSED_ARGS;
    js_page_t *p = cur_page();
    if (!p) return JS_NULL;
    char url[1024] = "";
    if (argc && !jv_isnullish(argv[0])) {
        jsstr *u = js_tostr(argv[0]);
        if (!u) return JS_EXC;
        if (u->len && !web_url_parse(u->d, p->doc->base, url, sizeof url)) return js_throw_dom("SyntaxError", "window.open: URL inválido");
    }
    char tgt[128] = "_blank";
    if (argc > 1 && !jv_isnullish(argv[1])) {
        jsstr *t = js_tostr(argv[1]);
        if (!t) return JS_EXC;
        if (t->len) snprintf(tgt, sizeof tgt, "%s", t->d);
    }
    bool noopener = false;
    if (argc > 2 && !jv_isnullish(argv[2])) {
        jsstr *f = js_tostr(argv[2]);
        if (!f) return JS_EXC;
        noopener = strstr(f->d, "noopener") || strstr(f->d, "noreferrer");
    }
    js_page_t *dst = NULL;
    if (!strcasecmp(tgt, "_self")) dst = p;
    else if (!strcasecmp(tgt, "_parent")) dst = p->parent ? p->parent : p;
    else if (!strcasecmp(tgt, "_top")) { dst = p; while (dst->parent) dst = dst->parent; }
    else if (strcasecmp(tgt, "_blank")) {
        /* iframe com esse nome, na própria janela ou acima */
        for (js_page_t *q = p; q && !dst; q = q->parent)
            for (int i = 0; i < q->nkids && !dst; i++) {
                const char *nm = q->kids[i]->frame_el ? node_attr(q->kids[i]->frame_el, "name") : NULL;
                if (nm && !strcmp(nm, tgt)) dst = q->kids[i];
            }
    }
    if (dst) {
        if (dst != p && !dst->parent && sb_denies(p, JS_SB_TOP_NAV | JS_SB_TOP_NAV_USER)) return JS_NULL;
        if (url[0]) page_navigate(dst, url, false);
        return noopener ? JS_NULL : win_for(p, dst);
    }
    if (sb_denies(p, JS_SB_POPUPS)) return JS_NULL;   /* sandbox sem allow-popups: bloqueado */
    snprintf(p->popup, sizeof p->popup, "%s", url[0] ? url : "about:blank");
    p->popup_pending = true;
    return JS_NULL;   /* a vista nova é do anfitrião; sem opener entre vistas */
}

/* window */
NATIVE(w_alert) {
    UNUSED_ARGS;
    jsstr *s = argc && argv[0] != JS_UNDEF ? js_tostr(argv[0]) : A[A_empty];
    if (!s) return JS_EXC;
    js_page_t *dp = cur_page();
    if (sb_denies(dp, JS_SB_MODALS)) return self->u.nat.magic == 1 ? JS_FALSE : self->u.nat.magic == 2 ? JS_NULL : JS_UNDEF;
    if (dp && dp->dialog) {
        int kind = self->u.nat.magic == 1 ? JS_DLG_CONFIRM : self->u.nat.magic == 2 ? JS_DLG_PROMPT : JS_DLG_ALERT;
        jsstr *def = NULL;
        if (kind == JS_DLG_PROMPT && argc > 1 && argv[1] != JS_UNDEF) { def = js_tostr(argv[1]); if (!def) return JS_EXC; }
        sbuf_t out = {0};
        /* a string da mensagem fica viva na pilha suspensa (varrida pelo coletor) */
        int ok = dp->dialog(dp->dialog_ctx, dp, kind, s->d, def ? def->d : NULL, &out);
        jsv r = JS_UNDEF;
        if (kind == JS_DLG_CONFIRM) r = jv_bool(ok);
        else if (kind == JS_DLG_PROMPT) r = ok ? jv_str(js_strn(out.p ? out.p : "", out.len)) : JS_NULL;
        sb_free(&out);
        return r;
    }
    char b[400];
    snprintf(b, sizeof b, "%s", s->d);
    js_page_t *p = cur_page();
    char host[128] = "";
    if (p) url_host(p->url, host, sizeof host);
    char title[160];
    snprintf(title, sizeof title, "%s %s", self->u.nat.magic == 1 ? "Confirmação da página" : "Alerta da página", host);
    notify(title, b);
    kprintf("JS alert: %s\n", b);
    if (self->u.nat.magic == 1) return JS_TRUE;
    if (self->u.nat.magic == 2) return argc > 1 ? js_tostrv(argv[1]) : JS_NULL;
    return JS_UNDEF;
}

NATIVE(w_getter) {
    UNUSED_ARGS;
    js_page_t *p = page_of_global(thisv);   /* janela consultada (outra, via contentWindow) */
    if (!p) p = cur_page();
    if (!p) return JS_UNDEF;
    switch (self->u.nat.magic) {
    case 0: return jv_int(p->vw ? p->vw : 1024);
    case 1: return jv_int(p->vh ? p->vh : 640);
    case 2: return jv_int(p->scroll);
    case 3: return jv_int(0);
    case 4: return jv_obj(p->location);
    case 5: return jv_num(1);
    }
    return JS_UNDEF;
}

NATIVE(w_setlocation) {
    UNUSED_ARGS;
    js_page_t *p = page_of_global(thisv);
    if (!p) p = cur_page();
    if (!p) return JS_UNDEF;
    jsstr *s = js_tostr(ARG(0));
    if (!s) return JS_EXC;
    page_navigate(p, s->d, false);
    return JS_UNDEF;
}

NATIVE(w_scrollto) {
    UNUSED_ARGS;
    js_page_t *p = cur_page();
    if (!p) return JS_UNDEF;
    jsv y = argc > 1 ? argv[1] : JS_UNDEF;
    if (argc == 1 && jv_isobj(argv[0])) { y = js_getn(argv[0], "top"); TRYV(y); }
    double d = js_tonum(y);
    if (js_pending()) return JS_EXC;
    if (d == d) {
        double want = self->u.nat.magic ? p->scroll + d : d;
        ensure_layout(p);
        if (p->doc && p->doc->height > 0) { int maxs = p->doc->height > p->vh ? p->doc->height - p->vh : 0; if (want > maxs) want = maxs; }
        if (want < 0) want = 0;
        p->scroll_req = (int)want;
        if ((int)want != p->scroll) { p->scroll = (int)want; p->scroll_ev = true; }   /* scrollY já vale o novo valor */
    }
    return JS_UNDEF;
}

NATIVE(w_perfnow) { UNUSED_ARGS; js_page_t *p = cur_page(); return jv_num(p ? (double)(timer_ticks() - p->t0) : 0); }

/* ---- User Timing (W3C User Timing 3) e a linha do tempo de Performance Timeline 2 ----
   As entradas ficam num vetor escondido do objeto performance, em ordem de startTime. */
static double perf_now(void) { js_page_t *p = cur_page(); return p ? (double)(timer_ticks() - p->t0) : 0; }

static jsobj *perf_list(jsv perf) {
    jsv l = js_getn(perf, "\001entries");
    if (jv_isobj(l)) return jv_o(l);
    jsobj *a = js_newarr(0);
    if (jv_isobj(perf)) js_defprop(jv_o(perf), js_intern("\001entries", -1), jv_obj(a), PF_NOENUM);
    return a;
}

static void perf_insert(jsobj *list, jsobj *e, double t) {
    u32 i = list->alen;
    while (i > 0) {
        jsv st = js_getn(list->arr[i - 1], "startTime");
        if (!jv_isnum(st) || jv_n(st) <= t) break;
        i--;
    }
    js_arr_push(list, JS_UNDEF);
    memmove(list->arr + i + 1, list->arr + i, sizeof(jsv) * (list->alen - 1 - i));
    list->arr[i] = jv_obj(e);
}

/* o startTime de uma marca pelo nome (a última com esse nome) ou um número; -1 = SyntaxError */
static double perf_mark_time(jsv perf, jsv v, bool *bad) {
    if (jv_isnum(v)) {
        double d = jv_n(v);
        if (d < 0) { *bad = true; js_throw_err(E_TYPE, "performance: tempo negativo"); }
        return d;
    }
    jsstr *nm = js_tostr(v);
    if (!nm) { *bad = true; return 0; }
    jsobj *l = perf_list(perf);
    for (u32 i = l->alen; i > 0; i--) {
        jsv e = l->arr[i - 1];
        jsv en = js_getn(e, "name"), ty = js_getn(e, "entryType");
        if (jv_isstr(en) && js_str_eq(jv_s(en), nm) && jv_isstr(ty) && !strcmp(jv_s(ty)->d, "mark")) return jv_n(js_getn(e, "startTime"));
    }
    if (!strcmp(nm->d, "navigationStart") || !strcmp(nm->d, "fetchStart")) return 0;
    *bad = true;
    js_throw_dom("SyntaxError", "A marca não existe");
    return 0;
}

static jsobj *perf_entry(const char *type, jsv name, double start, double dur, jsv detail) {
    jsobj *e = js_newobj(J.realm->p_object);
    js_defn(e, "name", name, 0);
    js_defn(e, "entryType", jv_str(js_strz(type)), 0);
    js_defn(e, "startTime", jv_num(start), 0);
    js_defn(e, "duration", jv_num(dur), 0);
    js_defn(e, "detail", detail == JS_UNDEF ? JS_NULL : detail, 0);
    return e;
}

NATIVE(w_perf) {
    UNUSED_ARGS;
    int m = self->u.nat.magic;
    jsobj *l = perf_list(thisv);
    if (m == 0) {   /* mark(name, {startTime, detail}) */
        jsstr *nm = js_tostr(ARG(0));
        if (!nm) return JS_EXC;
        double t = perf_now();
        jsv detail = JS_NULL;
        if (jv_isobj(ARG(1))) {
            jsv st = js_getn(ARG(1), "startTime");
            if (st != JS_UNDEF) { t = js_tonum(st); if (js_pending()) return JS_EXC; if (t < 0) return js_throw_err(E_TYPE, "performance.mark: startTime negativo"); }
            detail = js_getn(ARG(1), "detail");
            if (detail == JS_UNDEF) detail = JS_NULL;
        }
        jsobj *e = perf_entry("mark", jv_str(nm), t, 0, detail);
        perf_insert(l, e, t);
        return jv_obj(e);
    }
    if (m == 1) {   /* measure(name, startOrOptions, endMark) */
        jsstr *nm = js_tostr(ARG(0));
        if (!nm) return JS_EXC;
        bool bad = false;
        double end = perf_now(), start = 0;
        jsv detail = JS_NULL;
        if (jv_isobj(ARG(1))) {
            jsv o = ARG(1), st = js_getn(o, "start"), en = js_getn(o, "end"), du = js_getn(o, "duration");
            detail = js_getn(o, "detail");
            if (detail == JS_UNDEF) detail = JS_NULL;
            if (en != JS_UNDEF) end = perf_mark_time(thisv, en, &bad);
            if (bad) return JS_EXC;
            if (st != JS_UNDEF) start = perf_mark_time(thisv, st, &bad);
            if (bad) return JS_EXC;
            if (du != JS_UNDEF) {
                double d = js_tonum(du);
                if (st != JS_UNDEF && en == JS_UNDEF) end = start + d;
                else if (en != JS_UNDEF && st == JS_UNDEF) start = end - d;
            }
        } else {
            if (argc > 1 && ARG(1) != JS_UNDEF) { start = perf_mark_time(thisv, ARG(1), &bad); if (bad) return JS_EXC; }
            if (argc > 2 && ARG(2) != JS_UNDEF) { end = perf_mark_time(thisv, ARG(2), &bad); if (bad) return JS_EXC; }
        }
        jsobj *e = perf_entry("measure", jv_str(nm), start, end - start, detail);
        perf_insert(l, e, start);
        return jv_obj(e);
    }
    if (m == 2 || m == 3 || m == 4) {   /* getEntries / getEntriesByName(name, type) / getEntriesByType(type) */
        jsstr *nm = m == 3 ? js_tostr(ARG(0)) : NULL;
        jsstr *ty = m == 4 ? js_tostr(ARG(0)) : m == 3 && argc > 1 && ARG(1) != JS_UNDEF ? js_tostr(ARG(1)) : NULL;
        if (js_pending()) return JS_EXC;
        jsobj *out = js_newarr(0);
        for (u32 i = 0; i < l->alen; i++) {
            jsv e = l->arr[i], en = js_getn(e, "name"), et = js_getn(e, "entryType");
            if (nm && !(jv_isstr(en) && js_str_eq(jv_s(en), nm))) continue;
            if (ty && !(jv_isstr(et) && js_str_eq(jv_s(et), ty))) continue;
            js_arr_push(out, e);
        }
        return jv_obj(out);
    }
    if (m == 5 || m == 6) {   /* clearMarks(name) / clearMeasures(name) */
        const char *ty = m == 5 ? "mark" : "measure";
        jsstr *nm = argc > 0 && ARG(0) != JS_UNDEF ? js_tostr(ARG(0)) : NULL;
        u32 k = 0;
        for (u32 i = 0; i < l->alen; i++) {
            jsv e = l->arr[i], en = js_getn(e, "name"), et = js_getn(e, "entryType");
            bool drop = jv_isstr(et) && !strcmp(jv_s(et)->d, ty) && (!nm || (jv_isstr(en) && js_str_eq(jv_s(en), nm)));
            if (!drop) l->arr[k++] = e;
        }
        l->alen = k;
        return JS_UNDEF;
    }
    if (m == 7) {   /* toJSON */
        jsobj *o = js_newobj(J.realm->p_object);
        js_defn(o, "timeOrigin", js_getn(thisv, "timeOrigin"), 0);
        return jv_obj(o);
    }
    return JS_UNDEF;
}

/* PerformanceObserver: aceita observe/disconnect; as entradas de user timing não são entregues a ele ainda */
NATIVE(w_perfobs) {
    UNUSED_ARGS;
    if (self->u.nat.magic == 3) { jsobj *a = js_newarr(0); js_arr_push(a, jv_str(js_strz("mark"))); js_arr_push(a, jv_str(js_strz("measure"))); return jv_obj(a); }
    if (self->u.nat.magic == 2) return jv_obj(js_newarr(0));
    return JS_UNDEF;
}

/* document.elementFromPoint / elementsFromPoint (CSSOM View 6.1): coordenadas do viewport */
NATIVE(doc_frompoint) {
    UNUSED_ARGS;
    js_page_t *p = page_of(thisv);
    if (!p || !p->doc) return self->u.nat.magic ? jv_obj(js_newarr(0)) : JS_NULL;
    double x = js_tonum(ARG(0)), y = js_tonum(ARG(1));
    if (js_pending()) return JS_EXC;
    int vw = p->vw ? p->vw : 1024, vh = p->vh ? p->vh : 640;
    if (x != x || y != y || x < 0 || y < 0 || x >= vw || y >= vh) return self->u.nat.magic ? jv_obj(js_newarr(0)) : JS_NULL;
    ensure_layout(p);
    node_t *n = js_hit_node(p->doc, (int)x, (int)y + p->scroll);
    if (!self->u.nat.magic) return n ? wrapv(p, n) : JS_NULL;
    jsobj *out = js_newarr(0);
    for (; n && n->type == N_ELEM; n = n->parent) js_arr_push(out, wrapv(p, n));
    return jv_obj(out);
}

NATIVE(w_computed) {
    UNUSED_ARGS;
    js_page_t *p = cur_page();
    node_t *n = node_of(ARG(0));
    if (!p || !n) return js_throw_err(E_TYPE, "getComputedStyle: o argumento não é um elemento");
    ensure_layout(p);
    jsobj *o = mkhost(p, CL_STYLE, p->realm->p_style, n);
    o->u.host.extra = JS_TRUE;
    return jv_obj(o);
}

static const char b64c[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

NATIVE(w_btoa) {
    UNUSED_ARGS;
    jsstr *s = js_tostr(ARG(0));
    if (!s) return JS_EXC;
    /* converte para Latin-1 */
    sbuf_t raw = {0};
    for (int i = 0; i < (int)s->len;) {
        u32 c = js_utf8_get(s->d, (int)s->len, &i);
        if (c > 255) { sb_free(&raw); return js_throw_dom("InvalidCharacterError", "caractere fora do Latin-1 em btoa"); }
        sb_putc(&raw, (char)c);
    }
    sbuf_t sb = {0};
    const u8 *d = (const u8 *)(raw.p ? raw.p : "");
    for (int i = 0; i < raw.len; i += 3) {
        u32 v = (u32)d[i] << 16 | (i + 1 < raw.len ? (u32)d[i + 1] << 8 : 0) | (i + 2 < raw.len ? d[i + 2] : 0);
        sb_putc(&sb, b64c[v >> 18 & 63]);
        sb_putc(&sb, b64c[v >> 12 & 63]);
        sb_putc(&sb, i + 1 < raw.len ? b64c[v >> 6 & 63] : '=');
        sb_putc(&sb, i + 2 < raw.len ? b64c[v & 63] : '=');
    }
    jsstr *r = js_strn(sb.p ? sb.p : "", sb.len);
    sb_free(&sb);
    sb_free(&raw);
    return jv_str(r);
}

NATIVE(w_atob) {
    UNUSED_ARGS;
    jsstr *s = js_tostr(ARG(0));
    if (!s) return JS_EXC;
    sbuf_t sb = {0};
    u32 acc = 0;
    int bits = 0;
    for (u32 i = 0; i < s->len; i++) {
        char c = s->d[i];
        const char *q = c ? strchr(b64c, c) : NULL;
        if (c == '=' || isspace((u8)c)) continue;
        if (!q) { sb_free(&sb); return js_throw_dom("InvalidCharacterError", "base64 inválido"); }
        acc = acc << 6 | (u32)(q - b64c);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            u32 b = (acc >> bits) & 255;
            char t[4];
            sb_putn(&sb, t, js_utf8_put(t, b));
        }
    }
    jsstr *r = js_strn(sb.p ? sb.p : "", sb.len);
    sb_free(&sb);
    return jv_str(r);
}

NATIVE(w_noop) { UNUSED_ARGS; return JS_UNDEF; }

/* ============================================================ rede: fetch() e XMLHttpRequest */
static jnet_t *net_add(js_page_t *p) {
    if (p->nnets == p->cnets) {
        int nc = p->cnets ? p->cnets * 2 : 8;
        jnet_t *nn = krealloc(p->nets, sizeof(jnet_t) * (usize)nc);
        if (!nn) return NULL;
        p->nets = nn;
        p->cnets = nc;
    }
    jnet_t *n = &p->nets[p->nnets++];
    memset(n, 0, sizeof *n);
    return n;
}

/* inicia uma requisição (URL já resolvida); a conclusão é entregue no próximo tick */
static void net_start(js_page_t *p, const char *url, const char *method, const char *body, int blen, const char *ctype,
                      int kind, jsobj *target) {
    jnet_t *n = net_add(p);
    if (!n) return;
    n->kind = kind;
    n->target = target;
    strncpy(n->url, url, sizeof n->url - 1);
    if (!strncmp(url, "file:", 5)) {
        char path[512];
        const char *q = url + 5;
        if (!strncmp(q, "//", 2)) q += 2;
        char clean[1024];
        strncpy(clean, q, sizeof clean - 1);
        clean[sizeof clean - 1] = 0;
        for (char *cut = clean; *cut; cut++) if (*cut == '?' || *cut == '#') { *cut = 0; break; }
        url_decode_path(clean, path, sizeof path);
        vnode_t *v = vfs_lookup(path);
        n->state = 1;
        if (v && !v->dir) {
            n->status = 200;
            n->body = kmalloc(v->size + 1);
            if (n->body) { memcpy(n->body, v->data, v->size); n->body[v->size] = 0; n->blen = (int)v->size; }
            const char *e = strrchr(v->name, '.');
            strcpy(n->ctype, e && !strcasecmp(e, ".json") ? "application/json" : e && (!strcasecmp(e, ".html") || !strcasecmp(e, ".htm")) ? "text/html" :
                             e && !strcasecmp(e, ".js") ? "text/javascript" : "text/plain");
        } else {
            n->status = 404;
            n->body = NULL;
        }
        return;
    }
    if (!strncmp(url, "http:", 5) || !strncmp(url, "https:", 6)) {
        bool post = method && strcasecmp(method, "GET") && strcasecmp(method, "HEAD");
        n->req = post ? http_post(url, ctype && *ctype ? ctype : "text/plain;charset=UTF-8", body ? body : "", (u32)(body ? blen : 0)) : http_get(url);
        if (!n->req) { n->state = 2; snprintf(n->err, sizeof n->err, "não foi possível iniciar a conexão"); }
        return;
    }
    n->state = 2;
    snprintf(n->err, sizeof n->err, "esquema de URL não suportado");
}

static void net_deliver(js_page_t *p, jnet_t *n) {
    (void)p;
    /* só módulos ES passam por aqui; fetch e XMLHttpRequest ficam em web_fetch.c */
    js_module_fetched(n->target, n->body, n->blen, n->status, n->state == 2 ? n->err : NULL);
}

/* avança as requisições pendentes; devolve true se entregou alguma */
static bool pump_nets(js_page_t *p) {
    bool any = false;
    for (int i = 0; i < p->nnets;) {
        jnet_t *n = &p->nets[i];
        if (n->state == 0 && n->req) {
            int st = http_poll(n->req);
            if (st == 0) { i++; continue; }
            http_req_t *r = n->req;
            if (st > 0) {
                n->state = 1;
                n->status = r->status;
                strncpy(n->ctype, r->content_type, sizeof n->ctype - 1);
                if (r->body && r->body_len) {
                    n->body = kmalloc(r->body_len + 1);
                    if (n->body) { memcpy(n->body, r->body, r->body_len); n->body[r->body_len] = 0; n->blen = (int)r->body_len; }
                }
            } else {
                n->state = 2;
                snprintf(n->err, sizeof n->err, "%s", r->error[0] ? r->error : "erro de rede");
            }
            http_free(r);
            n->req = NULL;
        }
        /* retira da lista antes de entregar (o script pode iniciar novas requisições) */
        jnet_t done = *n;
        memmove(&p->nets[i], &p->nets[i + 1], sizeof(jnet_t) * (usize)(p->nnets - i - 1));
        p->nnets--;
        J.interrupted = false;
        js_set_budget(JS_TASK_MS);
        jsobj *volatile keep = done.target;
        net_deliver(p, &done);
        (void)keep;
        kfree(done.body);
        js_run_jobs();
        any = true;
    }
    return any;
}

/* ============================================================ montagem do reino */
static jsv domparser_ctor(jsv thisv, int argc, jsv *argv, jsobj *self, int flags);
static jsv domparser_parse(jsv thisv, int argc, jsv *argv, jsobj *self, int flags);
static jsv xmlser_ctor(jsv thisv, int argc, jsv *argv, jsobj *self, int flags);
static jsv xmlser_str(jsv thisv, int argc, jsv *argv, jsobj *self, int flags);

static jsobj *html_iface(jsobj *g, const char *name, jsobj *proto) {
    jsobj *c = js_newctor(html_ctor, name, 0, proto);   /* construtor só pelo super() de um custom element */
    js_defn(g, name, jv_obj(c), PF_NOENUM);
    js_defprop(proto, A[A_sym_toStringTag], jv_str(js_intern(name, -1)), PF_NOENUM | PF_RO);
    return c;
}

/* HTMLElement e as interfaces dos elementos (HTMLScriptElement, HTMLDivElement...), cada uma com o próprio
   protótipo herdando de HTMLElement.prototype, como no HTML Standard; HTMLAudio/VideoElement herdam de
   HTMLMediaElement. HTMLImageElement e HTMLCanvasElement ganham os protótipos que já têm métodos. */
static void html_ifaces(jsrealm *r, jsobj *g, jsobj *ep) {
    r->p_html = js_newobj(ep);
    html_iface(g, "HTMLElement", r->p_html);
    r->p_unknown = js_newobj(r->p_html);
    html_iface(g, "HTMLUnknownElement", r->p_unknown);
    jsobj *media = js_newobj(r->p_html);
    html_iface(g, "HTMLMediaElement", media);
    r->p_img = js_newobj(r->p_html);
    r->ntag = 0;
    for (u32 i = 0; i < ARRAY_LEN(html_tag_iface) && r->ntag < (int)ARRAY_LEN(r->tagproto); i++) {
        const char *ifn = html_tag_iface[i].iface;
        jsobj *pr = NULL;
        if (!strcmp(ifn, "HTMLElement")) pr = r->p_html;
        else if (!strcmp(ifn, "HTMLImageElement")) pr = r->p_img;   /* o construtor vem depois, com Image */
        else if (!strcmp(ifn, "HTMLCanvasElement")) continue;        /* canvas_js.c */
        else {
            for (u32 j = 0; j < i && !pr; j++)
                if (!strcmp(html_tag_iface[j].iface, ifn))
                    for (int k = 0; k < r->ntag; k++) if (!strcmp(r->tagname[k], html_tag_iface[j].tag)) { pr = r->tagproto[k]; break; }
            if (!pr) {
                bool is_media = !strcmp(ifn, "HTMLAudioElement") || !strcmp(ifn, "HTMLVideoElement");
                pr = js_newobj(is_media ? media : r->p_html);
                html_iface(g, ifn, pr);
            }
        }
        r->tagname[r->ntag] = html_tag_iface[i].tag;
        r->tagproto[r->ntag++] = pr;
    }
}

/* window.matchMedia (CSSOM View): MediaQueryList com matches avaliado na hora pelo mesmo avaliador do @media.
 * O mOS não reavalia as consultas quando a janela muda de tamanho, então "change" nunca dispara. */
NATIVE(mql_matches) {
    UNUSED_ARGS;
    jsv m = js_getn(thisv, "media");
    TRYV(m);
    jsstr *q = js_tostr(m);
    if (!q) return JS_EXC;
    js_page_t *p = cur_page();
    int vw = p && p->vw ? p->vw : 1024;
    if (!strcmp(q->d, "not all")) return JS_FALSE;
    return jv_bool(css_media_ok(q->d, vw));
}

NATIVE(mql_listen) {   /* addListener/removeListener/addEventListener/removeEventListener: aceitos, nunca disparam */
    UNUSED_ARGS;
    return JS_UNDEF;
}

NATIVE(mql_dispatch) { UNUSED_ARGS; return JS_TRUE; }

NATIVE(w_matchmedia) {
    UNUSED_ARGS;
    if (argc < 1) return js_throw_err(E_TYPE, "matchMedia: 1 argumento exigido");
    jsstr *q = js_tostr(ARG(0));
    if (!q) return JS_EXC;
    static jsobj *mql_proto;
    static jsrealm *mql_realm;
    if (!mql_proto || mql_realm != J.realm) {
        mql_proto = js_newobj(J.realm->p_object);
        mql_realm = J.realm;
        js_defaccessor(mql_proto, js_intern("matches", -1), jv_obj(js_newnative(mql_matches, "get matches", 0, 0)), JS_HOLE, PF_NOENUM);
        static const char *ls[] = {"addListener", "removeListener", "addEventListener", "removeEventListener"};
        for (int i = 0; i < 4; i++) js_defnative(mql_proto, ls[i], mql_listen, i < 2 ? 1 : 2, i);
        js_defnative(mql_proto, "dispatchEvent", mql_dispatch, 1, 0);
        js_defprop(mql_proto, A[A_sym_toStringTag], jv_str(js_strz("MediaQueryList")), PF_NOENUM | PF_RO);
        js_defn(J.realm->global, "MediaQueryList", jv_obj(js_newctor(mql_dispatch, "MediaQueryList", 0, mql_proto)), PF_NOENUM);   /* mantém o protótipo vivo */
    }
    /* serialização: espaços repetidos viram um, como o CSSOM */
    sbuf_t sb = {0};
    bool sp = false;
    for (u32 i = 0; i < q->len; i++) {
        char c = q->d[i];
        if (c == ' ' || c == '\t' || c == '\n') { sp = sb.len > 0; continue; }
        if (sp) { sb_puts(&sb, " "); sp = false; }
        char t[2] = {c, 0};
        sb_puts(&sb, t);
    }
    jsobj *o = js_newobj(mql_proto);
    js_defn(o, "media", jv_str(js_strn(sb.p ? sb.p : "", sb.len)), 0);
    js_defn(o, "onchange", JS_NULL, 0);
    sb_free(&sb);
    return jv_obj(o);
}

void js_dom_init(jsrealm *r) {
    js_host_keys_hook = dom_host_keys;
    js_host_desc_hook = dom_host_desc;
    js_page_t *p = r->page;
    jsobj *g = r->global, *op = r->p_object;
    jsobj *et = js_newobj(op);   /* EventTarget */
    js_defnative(et, "addEventListener", et_listen, 2, 0);
    js_defnative(et, "removeEventListener", et_listen, 2, 1);
    js_defnative(et, "dispatchEvent", et_dispatch, 1, 0);
    r->p_node = js_newobj(et);
    jsobj *np = r->p_node;
    js_defnative(np, "appendChild", nd_append, 1, 0);
    js_defnative(np, "insertBefore", nd_insertbefore, 2, 0);
    js_defnative(np, "removeChild", nd_removechild, 1, 0);
    js_defnative(np, "replaceChild", nd_replacechild, 2, 0);
    js_defnative(np, "cloneNode", nd_clone, 1, 0);
    js_defnative(np, "contains", nd_contains, 1, 0);
    js_defnative(np, "getRootNode", nd_root_node, 0, 0);
    js_defnative(np, "hasChildNodes", nd_haschild, 0, 0);
    js_defnative(np, "remove", nd_remove, 0, 0);
    js_defnative(np, "append", nd_multi, 1, 0);
    js_defnative(np, "prepend", nd_multi, 1, 1);
    js_defnative(np, "before", nd_multi, 1, 2);
    js_defnative(np, "after", nd_multi, 1, 3);
    js_defnative(np, "replaceWith", nd_multi, 1, 4);
    js_defnative(np, "querySelector", el_query, 1, 0);
    js_defnative(np, "querySelectorAll", el_query, 1, 1);
    js_defnative(np, "getElementsByTagName", el_bytag, 1, 0);
    js_defnative(np, "getElementsByClassName", el_bytag, 1, 1);
    js_defnative(np, "getElementsByTagNameNS", el_bytag, 2, 3);
    r->p_elem = js_newobj(np);
    jsobj *ep = r->p_elem;
    js_defnative(ep, "getAttribute", el_attr, 1, 0);
    js_defnative(ep, "setAttribute", el_attr, 2, 1);
    js_defnative(ep, "removeAttribute", el_attr, 1, 2);
    js_defnative(ep, "hasAttribute", el_attr, 1, 3);
    js_defnative(ep, "toggleAttribute", el_attr, 1, 4);
    js_defnative(ep, "getAttributeNode", el_attr, 1, 5);
    js_defnative(ep, "setAttributeNode", el_attr, 1, 6);
    js_defnative(ep, "removeAttributeNode", el_attr, 1, 7);
    js_defnative(ep, "getAttributeNS", el_attr, 2, 8);
    js_defnative(ep, "setAttributeNS", el_attr, 3, 9);
    js_defnative(ep, "removeAttributeNS", el_attr, 2, 10);
    js_defnative(ep, "hasAttributeNS", el_attr, 2, 11);
    js_defnative(ep, "getAttributeNodeNS", el_attr, 2, 12);
    js_defnative(ep, "setAttributeNodeNS", el_attr, 1, 13);
    js_defnative(ep, "getAttributeNames", el_attr, 0, 14);
    js_defnative(ep, "hasAttributes", el_attr, 0, 15);
    js_defnative(ep, "matches", el_matches, 1, 0);
    js_defnative(ep, "closest", el_matches, 1, 1);
    js_defnative(ep, "attachShadow", el_attach_shadow, 1, 0);
    js_defnative(ep, "assignedNodes", slot_assigned, 0, 0);
    js_defnative(ep, "assignedElements", slot_assigned, 0, 1);
    js_defnative(ep, "getBoundingClientRect", el_rect, 0, 0);
    js_defnative(ep, "focus", el_misc, 0, 0);
    js_defnative(ep, "blur", el_misc, 0, 1);
    js_defnative(ep, "click", el_misc, 0, 2);
    js_defnative(ep, "scrollIntoView", el_misc, 0, 3);
    js_defnative(ep, "submit", el_misc, 0, 4);
    js_defnative(ep, "reset", el_misc, 0, 5);
    js_defnative(ep, "requestSubmit", el_misc, 0, 6);
    js_defnative(ep, "select", el_misc, 0, 7);
    js_defnative(ep, "insertAdjacentHTML", el_adjacent, 2, 0);
    js_defnative(ep, "insertAdjacentElement", el_adjacent, 2, 1);
    js_defnative(ep, "insertAdjacentText", el_adjacent, 2, 2);
    r->p_text = js_newobj(np);
    r->p_doc = js_newobj(np);
    jsobj *dp = r->p_doc;
    js_defnative(dp, "getElementById", doc_byid, 1, 0);
    js_defnative(dp, "createElement", doc_create, 1, 0);
    js_defnative(dp, "elementFromPoint", doc_frompoint, 2, 0);
    js_defnative(dp, "elementsFromPoint", doc_frompoint, 2, 1);
    js_defnative(dp, "createTextNode", doc_create, 1, 1);
    js_defnative(dp, "createDocumentFragment", doc_create, 0, 2);
    js_defnative(dp, "createComment", doc_create, 1, 3);
    js_defnative(dp, "createProcessingInstruction", doc_create, 2, 4);
    js_defprop(dp, js_intern("\x01" "doctype", -1), jv_obj(js_newnative(doc_create, "createDocumentType", 3, 5)), PF_NOENUM);
    js_defprop(dp, js_intern("\x01" "seturl", -1), jv_obj(js_newnative(doc_seturl, "seturl", 2, 0)), PF_NOENUM);
    js_defnative(dp, "createElementNS", doc_create_ns, 2, 0);
    js_defnative(dp, "createAttribute", doc_create_attr, 1, 0);
    js_defnative(dp, "createAttributeNS", doc_create_attr, 2, 1);
    js_defnative(dp, "getElementsByName", el_bytag, 1, 2);
    js_defnative(dp, "write", doc_write, 1, 0);
    js_defnative(dp, "writeln", doc_write, 1, 1);
    js_defnative(dp, "hasFocus", w_noop, 0, 0);
    r->p_style = js_newobj(op);
    js_defnative(r->p_style, "setProperty", style_method, 2, 0);
    js_defnative(r->p_style, "getPropertyValue", style_method, 1, 1);
    js_defnative(r->p_style, "removeProperty", style_method, 1, 2);
    r->p_classlist = js_newobj(op);
    js_defnative(r->p_classlist, "add", cl_method, 1, 0);
    js_defnative(r->p_classlist, "remove", cl_method, 1, 1);
    js_defnative(r->p_classlist, "toggle", cl_method, 1, 2);
    js_defnative(r->p_classlist, "contains", cl_method, 1, 3);
    js_defnative(r->p_classlist, "replace", cl_method, 2, 4);
    js_defnative(r->p_classlist, "item", cl_method, 1, 5);
    js_defnative(r->p_classlist, "toString", cl_method, 0, 6);
    {
        jsobj *dtl = js_newctor(w_noop, "DOMTokenList", 0, r->p_classlist);
        dtl->is_class = 0;
        js_defn(r->global, "DOMTokenList", jv_obj(dtl), PF_NOENUM);
    }
    r->p_event = js_newobj(op);
    js_defnative(r->p_event, "preventDefault", ev_method, 0, 0);
    js_defnative(r->p_event, "stopPropagation", ev_method, 0, 1);
    js_defnative(r->p_event, "stopImmediatePropagation", ev_method, 0, 2);
    js_defnative(r->p_event, "initEvent", ev_method, 1, 3);
    js_defnative(r->p_event, "composedPath", ev_method, 0, 4);
    /* construtores "de fachada" para instanceof */
    jsobj *nodec = js_newctor(w_noop, "Node", 0, np);
    nodec->is_class = 0;
    js_defn(g, "Node", jv_obj(nodec), PF_NOENUM);
    jsobj *elc = js_newctor(w_noop, "Element", 0, ep);
    elc->is_class = 0;
    js_defn(g, "Element", jv_obj(elc), PF_NOENUM);
    html_ifaces(r, g, ep);
    {
        jsobj *cep = js_newobj(op);
        js_defnative(cep, "define", ce_method, 2, 0);
        js_defnative(cep, "get", ce_method, 1, 1);
        js_defnative(cep, "whenDefined", ce_method, 1, 2);
        js_defnative(cep, "upgrade", ce_method, 1, 3);
        js_defprop(cep, A[A_sym_toStringTag], jv_str(js_strz("CustomElementRegistry")), PF_NOENUM | PF_RO);
        jsobj *cerc = js_newctor(w_noop, "CustomElementRegistry", 0, cep);
        cerc->is_class = 0;
        js_defn(g, "CustomElementRegistry", jv_obj(cerc), PF_NOENUM);
        js_defn(g, "customElements", jv_obj(js_newobj(cep)), PF_NOENUM);
        /* HTMLScriptElement.supports (HTML 4.12.1): os tipos de script que este motor executa */
        jsv hse = js_getn(jv_obj(g), "HTMLScriptElement");
        if (jv_isobj(hse)) js_defnative(jv_o(hse), "supports", script_supports, 1, 0);
        js_ce_flush = ce_flush_now;
    }
    /* DocumentFragment e ShadowRoot: herdam os métodos de Element (querySelector, append, children, innerHTML...) */
    r->p_frag = js_newobj(ep);
    js_defnative(r->p_frag, "getElementById", frag_by_id, 1, 0);
    js_defprop(r->p_frag, A[A_sym_toStringTag], jv_str(js_strz("DocumentFragment")), PF_NOENUM | PF_RO);
    jsobj *fragc = js_newctor(frag_ctor, "DocumentFragment", 0, r->p_frag);
    js_defn(g, "DocumentFragment", jv_obj(fragc), PF_NOENUM);
    r->p_shadowroot = js_newobj(r->p_frag);
    js_defprop(r->p_shadowroot, A[A_sym_toStringTag], jv_str(js_strz("ShadowRoot")), PF_NOENUM | PF_RO);
    jsobj *src_ = js_newctor(w_noop, "ShadowRoot", 0, r->p_shadowroot);
    src_->is_class = 0;
    js_defn(g, "ShadowRoot", jv_obj(src_), PF_NOENUM);
    /* NamedNodeMap de element.attributes */
    r->p_nnm = js_newobj(r->p_object);
    js_defnative(r->p_nnm, "getNamedItem", nnm_item, 1, 0);
    js_defnative(r->p_nnm, "item", nnm_item, 1, 1);
    js_defnative(r->p_nnm, "getNamedItemNS", nnm_item, 2, 2);
    js_defnative(r->p_nnm, "setNamedItem", nnm_item, 1, 3);
    js_defnative(r->p_nnm, "setNamedItemNS", nnm_item, 1, 4);
    js_defnative(r->p_nnm, "removeNamedItem", nnm_item, 1, 5);
    js_defnative(r->p_nnm, "removeNamedItemNS", nnm_item, 2, 6);
    js_defprop(r->p_nnm, A[A_sym_iterator], js_getn(jv_obj(r->p_array), "values"), PF_NOENUM);
    js_defprop(r->p_nnm, A[A_sym_toStringTag], jv_str(js_strz("NamedNodeMap")), PF_NOENUM | PF_RO);
    jsobj *nnmc = js_newctor(w_noop, "NamedNodeMap", 0, r->p_nnm);
    nnmc->is_class = 0;
    js_defn(g, "NamedNodeMap", jv_obj(nnmc), PF_NOENUM);
    /* HTMLImageElement / Image */
    js_defnative(r->p_img, "decode", img_decode, 0, 0);
    jsobj *imgk = js_newctor(img_ctor, "Image", 0, r->p_img);
    js_defn(g, "Image", jv_obj(imgk), PF_NOENUM);
    jsobj *imgc = js_newctor(w_noop, "HTMLImageElement", 0, r->p_img);   /* por último: é o constructor do protótipo */
    imgc->is_class = 0;
    js_defn(g, "HTMLImageElement", jv_obj(imgc), PF_NOENUM);
    jsobj *etc = js_newctor(et_ctor, "EventTarget", 0, et);   /* DOM 2.7: constructível e extensível */
    js_defn(g, "EventTarget", jv_obj(etc), PF_NOENUM);
    /* janela */
    js_defnative(g, "addEventListener", et_listen, 2, 0);
    js_defnative(g, "removeEventListener", et_listen, 2, 1);
    js_defnative(g, "dispatchEvent", et_dispatch, 1, 0);
    js_defn(g, "window", jv_obj(g), PF_NOENUM);
    js_defn(g, "self", jv_obj(g), PF_NOENUM);
    js_defn(g, "top", jv_obj(g), PF_NOENUM);
    js_defn(g, "parent", jv_obj(g), PF_NOENUM);
    js_defn(g, "frames", jv_obj(g), PF_NOENUM);
    js_defn(g, "frameElement", JS_NULL, PF_NOENUM);
    js_defnative(g, "postMessage", w_postmessage, 2, 0);
    js_defnative(g, "open", w_open, 0, 0);
    js_defgetter(g, "length", w_frames_len, 0);
    p->document = wrap(p, p->doc->root);
    js_defn(g, "document", jv_obj(p->document), PF_NOENUM);
    p->location = mkhost(p, CL_LOCATION, js_newobj(op), NULL);
    js_defnative(p->location->proto, "assign", loc_method, 1, 0);
    js_defnative(p->location->proto, "replace", loc_method, 1, 1);
    js_defnative(p->location->proto, "reload", loc_method, 0, 2);
    js_defnative(p->location->proto, "toString", loc_method, 0, 3);
    js_defaccessor(g, js_intern("location", -1), jv_obj(js_newnative(w_getter, "location", 0, 4)),
                   jv_obj(js_newnative(w_setlocation, "location", 1, 0)), PF_NOENUM);
    js_defgetter(g, "innerWidth", w_getter, 0);
    js_defgetter(g, "innerHeight", w_getter, 1);
    js_defgetter(g, "outerWidth", w_getter, 0);
    js_defgetter(g, "outerHeight", w_getter, 1);
    js_defgetter(g, "scrollY", w_getter, 2);
    js_defgetter(g, "pageYOffset", w_getter, 2);
    js_defgetter(g, "scrollX", w_getter, 3);
    js_defgetter(g, "pageXOffset", w_getter, 3);
    js_defgetter(g, "devicePixelRatio", w_getter, 5);
    js_defnative(g, "alert", w_alert, 1, 0);
    js_defnative(g, "confirm", w_alert, 1, 1);
    js_defnative(g, "prompt", w_alert, 2, 2);
    js_defnative(g, "setTimeout", w_settimeout, 2, 0);
    js_defnative(g, "setInterval", w_settimeout, 2, 1);
    js_defnative(g, "requestAnimationFrame", w_settimeout, 1, 2);
    js_defnative(g, "clearTimeout", w_cleartimeout, 1, 0);
    js_defnative(g, "clearInterval", w_cleartimeout, 1, 0);
    js_defnative(g, "cancelAnimationFrame", w_cleartimeout, 1, 0);
    js_defnative(g, "scrollTo", w_scrollto, 2, 0);
    js_defnative(g, "scroll", w_scrollto, 2, 0);
    js_defnative(g, "scrollBy", w_scrollto, 2, 1);
    js_defnative(g, "getComputedStyle", w_computed, 1, 0);
    js_defnative(g, "matchMedia", w_matchmedia, 1, 0);
    js_defnative(g, "btoa", w_btoa, 1, 0);
    js_defnative(g, "atob", w_atob, 1, 0);
    js_defnative(g, "focus", w_noop, 0, 0);
    js_defnative(g, "print", w_noop, 0, 0);
    jsobj *perf = js_newobj(op);
    js_defnative(perf, "now", w_perfnow, 0, 0);
    js_defnative(perf, "mark", w_perf, 1, 0);
    js_defnative(perf, "measure", w_perf, 1, 1);
    js_defnative(perf, "getEntries", w_perf, 0, 2);
    js_defnative(perf, "getEntriesByName", w_perf, 1, 3);
    js_defnative(perf, "getEntriesByType", w_perf, 1, 4);
    js_defnative(perf, "clearMarks", w_perf, 0, 5);
    js_defnative(perf, "clearMeasures", w_perf, 0, 6);
    js_defnative(perf, "clearResourceTimings", w_noop, 0, 0);
    js_defnative(perf, "setResourceTimingBufferSize", w_noop, 1, 0);
    js_defnative(perf, "toJSON", w_perf, 0, 7);
    js_defn(perf, "timeOrigin", jv_num(0), 0);
    js_defn(g, "performance", jv_obj(perf), PF_NOENUM);
    jsobj *pop = js_newobj(op);
    js_defnative(pop, "observe", w_perfobs, 1, 0);
    js_defnative(pop, "disconnect", w_perfobs, 0, 1);
    js_defnative(pop, "takeRecords", w_perfobs, 0, 2);
    jsobj *poc = js_newctor(w_noop, "PerformanceObserver", 1, pop);
    js_defgetter(poc, "supportedEntryTypes", w_perfobs, 3);
    js_defn(g, "PerformanceObserver", jv_obj(poc), PF_NOENUM);
    jsobj *nav = js_newobj(op);
    js_defn(nav, "userAgent", jv_str(js_strz("Mozilla/5.0 (mOS; x86_64) Horizonte/1.1 Brisa/1.0")), 0);
    js_defn(nav, "language", jv_str(js_strz("pt-BR")), 0);
    jsv langs[2] = {jv_str(js_strz("pt-BR")), jv_str(js_strz("pt"))};
    js_defn(nav, "languages", jv_obj(js_arr_from(langs, 2)), 0);
    js_defn(nav, "platform", jv_str(js_strz("mOS")), 0);
    js_defn(nav, "vendor", jv_str(js_strz("mOS")), 0);
    js_defn(nav, "cookieEnabled", JS_TRUE, 0);
    js_defn(nav, "onLine", jv_bool(net_configured()), 0);
    js_defn(g, "navigator", jv_obj(nav), PF_NOENUM);
    jsobj *hp = js_newobj(op);
    js_defnative(hp, "pushState", hist_method, 2, 0);
    js_defnative(hp, "replaceState", hist_method, 2, 1);
    js_defnative(hp, "go", hist_method, 0, 2);
    js_defnative(hp, "back", hist_method, 0, 3);
    js_defnative(hp, "forward", hist_method, 0, 4);
    js_defgetter(hp, "length", hist_method, 5);
    js_defgetter(hp, "state", hist_method, 6);
    js_defaccessor(hp, js_intern("scrollRestoration", -1), jv_obj(js_newnative(hist_method, "scrollRestoration", 0, 7)),
                   jv_obj(js_newnative(hist_method, "scrollRestoration", 1, 8)), 0);
    js_defprop(hp, A[A_sym_toStringTag], jv_str(js_intern("History", -1)), PF_NOENUM | PF_RO);
    js_defn(g, "History", jv_obj(js_newctor(w_noop, "History", 0, hp)), PF_NOENUM);
    jsobj *ho = js_newobj(hp);
    if (r->page) r->page->hobj = ho;
    js_defn(g, "history", jv_obj(ho), PF_NOENUM);
    jsobj *sp = js_newobj(op);
    js_defnative(sp, "getItem", stor_op, 1, 0);
    js_defnative(sp, "setItem", stor_op, 2, 1);
    js_defnative(sp, "removeItem", stor_op, 1, 2);
    js_defnative(sp, "clear", stor_op, 0, 3);
    js_defnative(sp, "key", stor_op, 1, 4);
    r->p_storage = sp;
    p->storage = mkhost(p, CL_STORAGE, sp, NULL);
    p->session = mkhost(p, CL_STORAGE, sp, NULL);
    p->session->u.host.extra = JS_TRUE;
    js_defn(g, "localStorage", jv_obj(p->storage), PF_NOENUM);
    js_defn(g, "sessionStorage", jv_obj(p->session), PF_NOENUM);
    jsobj *scr = js_newobj(op);
    js_defn(scr, "width", jv_int(1280), 0);
    js_defn(scr, "height", jv_int(800), 0);
    js_defn(g, "screen", jv_obj(scr), PF_NOENUM);
    js_blob_init(r);
    js_url_init(r);
    js_fetch_init(r);   /* fetch, Headers, Request, Response, FormData, AbortController, XMLHttpRequest */
    js_plat_init(r);    /* structuredClone, MessageChannel, crypto */
    js_obs_init(r);     /* MutationObserver, ResizeObserver, IntersectionObserver */
    js_worker_init(r);  /* Worker, BroadcastChannel */
    js_stream_init(r);  /* ReadableStream e companhia (carregados na primeira vez) */
    js_net_init(r);     /* WebSocket (carregado na primeira vez) */
    js_cssom_init(r);   /* CSSOM (carregado na primeira vez) */
    jsobj *dpp = js_newobj(op);
    js_defnative(dpp, "parseFromString", domparser_parse, 2, 0);
    jsobj *xsp = js_newobj(op);
    js_defnative(xsp, "serializeToString", xmlser_str, 1, 0);
    js_defn(g, "XMLSerializer", jv_obj(js_newctor(xmlser_ctor, "XMLSerializer", 0, xsp)), PF_NOENUM);
    js_defn(g, "DOMParser", jv_obj(js_newctor(domparser_ctor, "DOMParser", 0, dpp)), PF_NOENUM);
    dom_ifaces(r, p);
    js_defnative(g, "reportError", w_reporterror, 1, 0);
    js_defnative(g, "requestIdleCallback", w_idle, 1, 0);
    js_defnative(g, "cancelIdleCallback", w_idle, 1, 1);
    jsobj *idp = js_newobj(op);
    iface(r, "IdleDeadline", idp, NULL, NULL, 0, 0);
    js_unhandled_hook = unhandled_event;
    js_canvas_init(r);
    if (r->p_canvas && r->ntag < (int)ARRAY_LEN(r->tagproto)) { r->tagname[r->ntag] = "canvas"; r->tagproto[r->ntag++] = r->p_canvas; }
    js_dom2_init(r);   /* Range, Selection, TreeWalker, métodos de Node que faltam... (carregados na primeira vez) */
}

/* tipo MIME de XML: text/xml, application/xml ou terminado em +xml */
bool js_mime_is_xml(const char *m) {
    usize n = strlen(m);
    return !strcmp(m, "text/xml") || !strcmp(m, "application/xml") || (n > 4 && !strcmp(m + n - 4, "+xml"));
}

/* HTML ou XML → Document separado (DOMParser, XHR responseType "document", responseXML) */
/* documento vazio (sem filhos) guardado na página: cloneNode de Document */
doc_t *js_xdoc_new(js_page_t *p, bool xml, const char *url, const char *ctype) {
    if (p->nxdocs == p->xdocs_cap) {
        if (p->xdocs_cap >= 16384) return NULL;
        int nc = p->xdocs_cap ? p->xdocs_cap * 2 : 16;
        doc_t **nx = krealloc(p->xdocs, sizeof(doc_t *) * (usize)nc);
        if (!nx) return NULL;
        p->xdocs = nx;
        p->xdocs_cap = nc;
    }
    doc_t *d = xml ? xml_parse_doc("<x/>", 4, url) : doc_parse("", 0, url);
    if (!d) return NULL;
    while (d->root->first) detach(d->root->first);
    d->html = d->head = d->body = NULL;
    snprintf(d->ctype, sizeof d->ctype, "%s", ctype && *ctype ? ctype : xml ? "application/xml" : "text/html");
    snprintf(d->url, sizeof d->url, "%s", url ? url : "about:blank");
    p->xdocs[p->nxdocs++] = d;
    return d;
}

jsv js_dom_parse_document(const char *url, jsstr *src, const char *mime) {
    js_page_t *p = cur_page();
    if (!p) return JS_NULL;
    if (p->nxdocs == p->xdocs_cap) {
        if (p->xdocs_cap >= 16384) return js_throw_err(E_RANGE, "documentos demais criados por DOMParser nesta página");
        int nc = p->xdocs_cap ? p->xdocs_cap * 2 : 16;
        doc_t **nx = krealloc(p->xdocs, sizeof(doc_t *) * (usize)nc);
        if (!nx) return js_throw_err(E_RANGE, "sem memória para o documento");
        p->xdocs = nx;
        p->xdocs_cap = nc;
    }
    bool xml = mime && js_mime_is_xml(mime);
    doc_t *d = xml ? xml_parse_doc(src->d, (int)src->len, url && *url ? url : p->url) : doc_parse(src->d, src->len, url && *url ? url : p->url);
    if (d) snprintf(d->ctype, sizeof d->ctype, "%s", mime && *mime ? mime : "text/html");
    if (!d) return js_throw_err(E_RANGE, "sem memória para o documento");
    p->xdocs[p->nxdocs++] = d;
    jsobj *o = wrap(p, d->root);
    return o ? jv_obj(o) : JS_NULL;
}

/* XMLSerializer.serializeToString: XML; elemento HTML de cima ganha o xmlns do XHTML */
NATIVE(xmlser_ctor) {
    UNUSED_ARGS;
    if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "O construtor XMLSerializer exige 'new'");
    return jv_obj(js_newobj(jv_isobj(thisv) && jv_o(thisv)->proto ? jv_o(thisv)->proto : J.realm->p_object));
}
NATIVE(xmlser_str) {
    UNUSED_ARGS;
    node_t *n = node_of(ARG(0));
    if (!n) return js_throw_err(E_TYPE, "serializeToString: o argumento precisa ser um Node");
    sbuf_t sb = { 0 };
    if (n->type == N_DOC) { for (node_t *c = n->first; c; c = c->next) node_xml(c, &sb); }
    else {
        node_xml(n, &sb);
        if (n->type == N_ELEM && n->ns == 0 && sb.p && !node_attr(n, "xmlns")) {
            int at = 1 + (int)strlen(n->name);
            sbuf_t o = { 0 };
            sb_putn(&o, sb.p, at);
            sb_puts(&o, " xmlns=\"http://www.w3.org/1999/xhtml\"");
            sb_putn(&o, sb.p + at, sb.len - at);
            sb_free(&sb);
            sb = o;
        }
    }
    jsv r = jv_str(js_strn(sb.p ? sb.p : "", sb.len));
    sb_free(&sb);
    return r;
}

NATIVE(domparser_ctor) {
    UNUSED_ARGS;
    if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "O construtor DOMParser exige 'new'");
    return jv_obj(js_newobj(jv_isobj(thisv) && jv_o(thisv)->proto ? jv_o(thisv)->proto : J.realm->p_object));
}

NATIVE(domparser_parse) {
    UNUSED_ARGS;
    if (argc < 2) return js_throw_err(E_TYPE, "parseFromString: são necessários 2 argumentos");
    jsstr *src = js_tostr(ARG(0));
    if (!src) return JS_EXC;
    jsstr *t = js_tostr(ARG(1));
    if (!t) return JS_EXC;
    static const char *ok[] = { "text/html", "text/xml", "application/xml", "application/xhtml+xml", "image/svg+xml" };
    bool valid = false;
    for (u32 i = 0; i < ARRAY_LEN(ok); i++) if (!strcmp(t->d, ok[i])) valid = true;
    if (!valid) return js_throw_err(E_TYPE, "parseFromString: tipo '%s' não suportado", t->d);
    js_page_t *p = cur_page();
    return js_dom_parse_document(p ? p->url : "about:blank", src, t->d);
}

/* entradas de um <form> para FormData (ordem do documento, regras de envio do HTML) */
static void form_walk(js_page_t *p, node_t *form, node_t *n, node_t *submitter, jsobj *list) {
    for (node_t *c = n->first; c; c = c->next) {
        if (c->type != N_ELEM) continue;
        if (c->tag == T_INPUT || c->tag == T_SELECT || c->tag == T_TEXTAREA || c->tag == T_BUTTON) {
            const char *name = node_attr(c, "name");
            const char *ty = node_attr(c, "type");
            bool disabled = node_attr(c, "disabled") != NULL;
            for (node_t *a = c->parent; a && a != form; a = a->parent) if (a->tag == T_FIELDSET && node_attr(a, "disabled")) disabled = true;
            bool is_btn = c->tag == T_BUTTON || (ty && (!strcasecmp(ty, "submit") || !strcasecmp(ty, "button") || !strcasecmp(ty, "reset") || !strcasecmp(ty, "image")));
            if (disabled || (is_btn && c != submitter)) { if (c->first) form_walk(p, form, c, submitter, list); continue; }
            if (ty && (!strcasecmp(ty, "checkbox") || !strcasecmp(ty, "radio")) && !ctrl_checked(c)) continue;
            if (c->tag == T_INPUT && ty && !strcasecmp(ty, "image") && name) {
                char nb[300];
                snprintf(nb, sizeof nb, "%s.x", name); js_arr_push(list, jv_str(js_strz(nb))); js_arr_push(list, jv_str(js_strz("0")));
                snprintf(nb, sizeof nb, "%s.y", name); js_arr_push(list, jv_str(js_strz(nb))); js_arr_push(list, jv_str(js_strz("0")));
                continue;
            }
            if (!name || !*name) continue;
            if (c->tag == T_INPUT && ty && !strcasecmp(ty, "file")) {
                /* sem arquivo escolhido: File vazio, como os navegadores */
                jsobj *f = js_blob_new(NULL, 0, "application/octet-stream");
                jsv ctor = js_getn(jv_obj(p->realm->global), "File"), parts = jv_obj(js_arr_from((jsv[]){ jv_obj(f) }, 1));
                jsobj *opt = js_newobj(p->realm->p_object);
                js_defn(opt, "type", jv_str(js_strz("application/octet-stream")), 0);
                jsv a[3] = { parts, jv_str(A[A_empty]), jv_obj(opt) };
                jsv file = js_construct(ctor, 3, a, ctor);
                if (file == JS_EXC) { js_catch(); continue; }
                js_arr_push(list, jv_str(js_strz(name)));
                js_arr_push(list, file);
                continue;
            }
            if (c->tag == T_SELECT && node_attr(c, "multiple") && c->ctrl) {
                /* só a opção marcada no controle; sem controle, as <option selected> */
                js_arr_push(list, jv_str(js_strz(name)));
                js_arr_push(list, ctrl_value(c));
                continue;
            }
            if (c->tag == T_SELECT && node_attr(c, "multiple")) {
                for (node_t *o = c->first; o; o = o->next)
                    if (o->type == N_ELEM && o->tag == T_OPTION && node_attr(o, "selected")) { js_arr_push(list, jv_str(js_strz(name))); js_arr_push(list, ctrl_value(o)); }
                continue;
            }
            jsv v = ctrl_value(c);
            if (c->tag == T_INPUT && ty && !strcasecmp(ty, "hidden") && !strcasecmp(name, "_charset_")) v = jv_str(js_strz("UTF-8"));
            js_arr_push(list, jv_str(js_strz(name)));
            js_arr_push(list, v);
            continue;
        }
        if (c->first) form_walk(p, form, c, submitter, list);
    }
}

bool js_form_entries(jsv form, jsv submitter, jsobj *list) {
    node_t *f = node_of(form);
    js_page_t *p = page_of(form);
    if (!f || !p || f->tag != T_FORM) return false;
    node_t *s = submitter == JS_UNDEF || submitter == JS_NULL ? NULL : node_of(submitter);
    if (s && form_of(s) != f) { js_throw_dom("NotFoundError", "FormData: o submitter não pertence ao formulário"); return false; }
    form_walk(p, f, f, s, list);
    return true;
}

/* ponte para o Canvas 2D (canvas_js.c) */
jsv js_dom_wrapv(js_page_t *p, node_t *n) { return wrapv(p, n); }
doc_t *js_page_doc(js_page_t *p) { return p ? p->doc : NULL; }
void js_page_repaint(js_page_t *p) { if (p) p->dirty = true; }
js_page_t *js_cur_page(void) { return cur_page(); }
node_t *js_page_focus(js_page_t *p) { return p ? p->focus : NULL; }
int js_page_add_timer(js_page_t *p, jsv fn, double ms) { return p ? add_timer(p, fn, ms, false, 0, NULL) : 0; }
const char *js_page_origin(js_page_t *p) { return p ? p->origin : "null"; }
jsrealm *js_page_realm(js_page_t *p) { return p ? p->realm : NULL; }
void js_page_set_origin(js_page_t *p, const char *o) { if (p) snprintf(p->origin, sizeof p->origin, "%s", o); }

/* mensagem para a janela de uma página (worker): val já é um clone; outro clone sai no reino de destino */
void js_page_post_message(js_page_t *dst, jsv val, const char *origin) {
    pmsg_t *m = kcalloc(1, sizeof(pmsg_t));
    if (!m) return;
    m->val = val;
    snprintf(m->origin, sizeof m->origin, "%s", origin ? origin : "");
    if (dst->msgs_tail) dst->msgs_tail->next = m; else dst->msgs = m;
    dst->msgs_tail = m;
}

/* script de módulo com fonte pronta (worker type=module) */
void js_page_add_module_source(js_page_t *p, const char *src, int len) {
    node_t *s = new_elem(p->doc, "script", 6);
    if (!s) return;
    set_attr(p, s, "type", "module", 6);
    node_t *t = new_text(p->doc, src, len);
    if (t) insert_before(s, t, NULL);
    insert_before(p->doc->root, s, NULL);
    queue_script(p, s);
}

static box_t *find_box(box_t *b, node_t *n, int depth) {
    if (!b || depth > 300) return NULL;
    if (b->node == n) return b;
    for (box_t *c = b->first; c; c = c->next) { box_t *r = find_box(c, n, depth + 1); if (r) return r; }
    if (b->kind == B_LINES) for (int i = 0; i < b->nfrags; i++) if (b->frags[i].atom) { box_t *r = find_box(b->frags[i].atom, n, depth + 1); if (r) return r; }
    return NULL;
}

bool js_node_geom(js_page_t *p, node_t *n, float g[10]) {
    if (!p || !n || !is_connected(p, n)) return false;
    rect_acc r = node_rect(p, n);
    if (!r.any) return false;
    g[0] = (float)r.x0; g[1] = (float)r.y0; g[2] = (float)(r.x1 - r.x0); g[3] = (float)(r.y1 - r.y0);
    box_t *b = find_box(p->doc->rootbox, n, 0);
    float l = 0, t = 0, rr = 0, bt = 0;
    g[8] = b ? b->p[3] : 0; g[9] = b ? b->p[0] : 0;   /* padding esquerdo e de cima */
    if (b) { l = b->b[3] + b->p[3]; t = b->b[0] + b->p[0]; rr = b->b[1] + b->p[1]; bt = b->b[2] + b->p[2]; }
    g[4] = g[0] + l; g[5] = g[1] + t;
    g[6] = g[2] - l - rr; g[7] = g[3] - t - bt;
    if (g[6] < 0) g[6] = 0;
    if (g[7] < 0) g[7] = 0;
    return true;
}

void js_page_viewport_rect(js_page_t *p, int *x, int *y, int *w, int *h) {
    *x = 0; *y = p ? p->scroll : 0;
    *w = p && p->vw ? p->vw : 1024; *h = p && p->vh ? p->vh : 640;
}

/* ============================================================ interface pública */
static void page_origin(const char *url, char *out, int cap) {
    char host[256];
    char sch[16] = "";
    url_scheme(url, sch, sizeof sch);
    if (url_host(url, host, sizeof host)) snprintf(out, (usize)cap, "%s://%s", sch, host);
    else snprintf(out, (usize)cap, "%s://", sch[0] ? sch : "file");
}

js_page_t *js_page_new(doc_t *d, const char *url, int vw, int vh) {
    if (!js_enabled) return NULL;
    return js_page_new2(d, url, vw, vh, NULL, NULL);
}

/* como js_page_new, sem olhar o js_enabled do Horizonte (o WKWebView tem a preferência própria). init é chamado
 * com fase 0 antes dos scripts da página (WKUserScriptInjectionTimeAtDocumentStart, messageHandlers) e com fase 1
 * depois dos scripts inline, antes do load (AtDocumentEnd) */
js_page_t *js_page_new2(doc_t *d, const char *url, int vw, int vh, void (*init)(js_page_t *p, int phase, void *ctx), void *ctx) {
    if (!d) return NULL;
    js_page_t *p = kcalloc(1, sizeof(js_page_t));
    if (!p) return NULL;
    int frame;
    js_enter(&frame);
    js_core_init();
    p->doc = d;
    strncpy(p->url, url, sizeof p->url - 1);
    page_origin(url, p->origin, sizeof p->origin);
    p->vw = vw;
    p->vh = vh;
    p->scroll_req = -1;
    p->hcur = -1;
    p->t0 = timer_ticks();
    p->next = pages;
    pages = p;
    jsrealm *saved = J.realm;
    jsrealm *r = kcalloc(1, sizeof(jsrealm));
    if (!r) { js_leave(); pages = p->next; kfree(p); return NULL; }
    r->page = p;
    p->realm = r;
    r->next = J.realms;
    J.realms = r;
    J.realm = r;
    js_lib_init(r);
    js_dom_init(r);
    if (init) init(p, 0, ctx);
    if (!d->frames_js) d->frames_js = p;   /* os <iframe> do parser já têm janela quando os scripts rodam (HTML 4.8.5) */
    frames_ensure(d);
    collect_scripts(p, d->root);
    bool ready = pump_scripts(p);
    if (init) init(p, 1, ctx);
    if (ready) maybe_load_events(p);
    p->dirty = false;
    J.realm = saved ? saved : r;
    js_leave();
    return p;
}

void js_page_free(js_page_t *p) {
    if (!p) return;
    /* toda página viva está na lista: fora dela, já foi liberada (liberar de novo corromperia o heap) */
    bool found = false;
    for (js_page_t **pp = &pages; *pp; pp = &(*pp)->next) if (*pp == p) { *pp = p->next; found = true; break; }
    if (!found) {
        kprintf("js_page_free: página %p já liberada (chamado de %p)\n", p, __builtin_return_address(0));
        return;
    }
    for (int i = 0; i < p->nscripts; i++) { if (p->scripts[i].req) http_free(p->scripts[i].req); kfree(p->scripts[i].text); }
    for (int i = 0; i < p->nnets; i++) { if (p->nets[i].req) http_free(p->nets[i].req); kfree(p->nets[i].body); }
    kfree(p->nets);
    web_fetch_drop(p);
    web_net_drop(p);
    web_worker_drop(p);
    web_bc_realm_gone(p->realm);
    for (int i = 0; i < p->nxdocs; i++) doc_free(p->xdocs[i]);
    kfree(p->xdocs);
    p->xdocs = NULL; p->nxdocs = p->xdocs_cap = 0;
    while (p->msgs) { pmsg_t *m = p->msgs; p->msgs = m->next; kfree(m); }
    for (js_page_t *q = pages; q; q = q->next) if (q->parent == p) q->parent = NULL;
    kfree(p->scripts);
    kfree(p->timers);
    kfree(p->wkeys);
    kfree(p->wvals);
    sb_free(&p->console);
    jsrealm *r = p->realm;
    r->page = NULL;
    for (jsrealm **pp = &J.realms; *pp; pp = &(*pp)->next) if (*pp == r) { *pp = r->next; break; }
    if (J.realm == r) J.realm = J.realms;
    kfree(r);
    kfree(p);
    if (J.entry == 0) gc_collect();
}

bool js_page_tick(js_page_t *p) {
    if (!p) return false;
    int frame;
    js_enter(&frame);
    jsrealm *saved = J.realm;
    J.realm = p->realm;
    tick_t0 = timer_ticks();
    if (p->msgs) deliver_messages(p);
    if (p->spos < p->nscripts || p->mpos < p->nscripts) { if (pump_scripts(p)) maybe_load_events(p); }
    if (p->spos >= p->nscripts && p->mpos >= p->nscripts) maybe_load_events(p);   /* imagens e load da janela */
    run_timers(p);
    if (p->scroll_ev && p->doc && p->doc->root) { p->scroll_ev = false; fire_simple(p, p->doc->root, "scroll", true); }
    if (p->nnets) pump_nets(p);
    web_fetch_pump(p);
    web_net_pump(p);      /* WebSocket */
    web_worker_pump(p);   /* workers desta página e as mensagens deles */
    js_run_jobs();
    web_obs_tick(p);   /* ResizeObserver e IntersectionObserver, depois do layout */
    js_run_jobs();
    gc_maybe();
    J.realm = saved;
    tick_t0 = 0;
    js_leave();
    bool d = p->dirty;
    p->dirty = false;
    return d;
}

int js_page_next_ms(js_page_t *p) {
    if (!p) return -1;
    if (p->spos < p->nscripts || p->mpos < p->nscripts || p->nnets || web_fetch_pending(p) || web_net_pending(p) || web_worker_busy(p)) return 10;
    u64 now = timer_ticks();
    int best = -1;
    for (int i = 0; i < p->ntimers; i++) {
        if (!p->timers[i].live) continue;
        int ms = p->timers[i].due <= now ? 0 : (int)(p->timers[i].due - now);
        if (best < 0 || ms < best) best = ms;
    }
    return best;
}

void js_page_viewport(js_page_t *p, int w, int h, int scroll) {
    if (!p) return;
    p->vw = w;
    p->vh = h;
    if (scroll != p->scroll) p->scroll_ev = true;
    p->scroll = scroll;
}

void js_key_name(int key, char *out, int cap) {
    const char *n = NULL;
    switch (key) {
    case KEY_ENTER: case '\r': n = "Enter"; break;
    case KEY_BACKSPACE: n = "Backspace"; break;
    case KEY_TAB: n = "Tab"; break;
    case KEY_ESC: n = "Escape"; break;
    case KEY_UP: n = "ArrowUp"; break;
    case KEY_DOWN: n = "ArrowDown"; break;
    case KEY_LEFT: n = "ArrowLeft"; break;
    case KEY_RIGHT: n = "ArrowRight"; break;
    case KEY_HOME: n = "Home"; break;
    case KEY_END: n = "End"; break;
    case KEY_PGUP: n = "PageUp"; break;
    case KEY_PGDN: n = "PageDown"; break;
    case KEY_DELETE: n = "Delete"; break;
    case KEY_INSERT: n = "Insert"; break;
    case ' ': n = " "; break;
    }
    if (n) { snprintf(out, (usize)cap, "%s", n); return; }
    if (key >= KEY_F1 && key <= KEY_F12) { snprintf(out, (usize)cap, "F%d", key - KEY_F1 + 1); return; }
    if (key > 0 && key < 0x100) { char t[4]; int l = js_utf8_put(t, (u32)key); snprintf(out, (usize)cap, "%.*s", l, t); return; }
    snprintf(out, (usize)cap, "Unidentified");
}

static int key_code(int key) {
    switch (key) {
    case KEY_ENTER: return 13;
    case KEY_BACKSPACE: return 8;
    case KEY_TAB: return 9;
    case KEY_ESC: return 27;
    case KEY_LEFT: return 37;
    case KEY_UP: return 38;
    case KEY_RIGHT: return 39;
    case KEY_DOWN: return 40;
    case KEY_DELETE: return 46;
    }
    if (key >= 'a' && key <= 'z') return key - 32;
    if (key > 0 && key < 128) return key;
    return 0;
}

bool js_page_event(js_page_t *p, node_t *target, int type, int key, u16 mods) {
    if (!p || !target) return false;
    static const char *names[] = {"click", "input", "change", "submit", "keydown", "keyup", "focus", "blur"};
    if (type < 0 || type > JSE_BLUR) return false;
    int frame;
    js_enter(&frame);
    jsrealm *saved = J.realm;
    J.realm = p->realm;
    bool bubbles = type != JSE_FOCUS && type != JSE_BLUR;
    jsobj *ev = new_event(p, js_intern(names[type], -1), bubbles);
    /* a interface de cada evento de entrada (UI Events; HTML "fire a click event" usa PointerEvent) */
    static const int ifc[] = {5, 9, 0, 19, 7, 7, 8, 8};
    ev_set_iface(p, ev, ifc[type]);
    if (type == JSE_FOCUS || type == JSE_BLUR || type == JSE_INPUT || type == JSE_CHANGE)
        js_defprop(ev, js_intern("cancelable", -1), JS_FALSE, 0);
    if (type == JSE_CLICK) { js_defn(ev, "pointerType", jv_str(js_strz("mouse")), 0); js_defn(ev, "isPrimary", JS_TRUE, 0); }
    if (type == JSE_INPUT) js_defn(ev, "inputType", jv_str(js_strz("insertText")), 0);
    if (type == JSE_KEYDOWN || type == JSE_KEYUP) {
        char kn[32];
        js_key_name(key, kn, sizeof kn);
        js_defprop(ev, A[A_key], jv_str(js_strz(kn)), 0);
        js_defn(ev, "code", jv_str(js_strz(kn)), 0);
        js_defn(ev, "keyCode", jv_int(key_code(key)), 0);
        js_defn(ev, "which", jv_int(key_code(key)), 0);
    }
    if (type == JSE_CLICK) {
        js_defn(ev, "button", jv_int(0), 0);
        js_defn(ev, "detail", jv_int(1), 0);
    }
    if (type == JSE_FOCUS && p->focus && p->focus != target) {
        node_t *old = p->focus;
        set_focus(p, NULL);
        fire_focus(p, old, "blur", false, target);
        fire_focus(p, old, "focusout", true, target);
    }
    if (type == JSE_FOCUS) set_focus(p, target);
    if (type == JSE_BLUR && p->focus == target) set_focus(p, NULL);
    js_defn(ev, "shiftKey", jv_bool(mods & MOD_SHIFT), 0);
    js_defn(ev, "ctrlKey", jv_bool(mods & MOD_CTRL), 0);
    js_defn(ev, "altKey", jv_bool(mods & MOD_ALT), 0);
    js_defn(ev, "metaKey", jv_bool(mods & MOD_CMD), 0);
    bool prevented = dispatch(p, target, ev);
    js_run_jobs();
    J.realm = saved;
    js_leave();
    return prevented;
}

void js_page_eval_url(js_page_t *p, const char *code) {
    if (!p || sb_denies(p, JS_SB_SCRIPTS)) return;
    int frame;
    js_enter(&frame);
    jsrealm *saved = J.realm;
    J.realm = p->realm;
    char dec[2048];
    url_decode_path(code, dec, sizeof dec);
    exec_source(p, dec, (int)strlen(dec), "javascript:", NULL);
    J.realm = saved;
    js_leave();
}

/* Editor de Script: avalia um programa inteiro (sem decodificar como URL nem limitar o tamanho) */
void js_page_eval(js_page_t *p, const char *code, int len, const char *name) {
    if (!p || !code) return;
    int frame;
    js_enter(&frame);
    jsrealm *saved = J.realm;
    J.realm = p->realm;
    exec_source(p, code, len < 0 ? (int)strlen(code) : len, name ? name : "script", NULL);
    J.realm = saved;
    js_leave();
}

const char *js_page_take_nav(js_page_t *p, bool *reload) {
    if (!p || !p->nav_pending) return NULL;
    p->nav_pending = false;
    if (reload) *reload = p->nav_reload;
    p->nav_reload = false;
    return p->nav;
}

int js_page_take_scroll(js_page_t *p) {
    if (!p) return -1;
    int s = p->scroll_req;
    p->scroll_req = -1;
    return s;
}

node_t *js_page_take_submit(js_page_t *p) {
    if (!p) return NULL;
    node_t *f = p->submit_req;
    p->submit_req = NULL;
    return f;
}

const char *js_page_console(js_page_t *p) { return p && p->console.p ? p->console.p : ""; }
int js_page_errors(js_page_t *p) { return p ? p->errors : 0; }

/* ============================================================ WKWebView (kernel/web/webview.c)
 * Valores que saem do JavaScript para o app: o tipo (JS_WK_*) e um texto. String e número vão crus, objetos e arrays
 * como JSON (o framework monta NSDictionary/NSArray). Funções, símbolos, nós do DOM e promessas não têm forma
 * serializável: JS_WK_UNSUPPORTED, como o "unsupported type" do WebKit. */
static int wk_value(jsv v, sbuf_t *out) {
    if (v == JS_UNDEF) return JS_WK_UNDEFINED;
    if (v == JS_NULL) return JS_WK_NULL;
    if (jv_isbool(v)) { sb_puts(out, v == JS_TRUE ? "true" : "false"); return JS_WK_BOOL; }
    if (jv_isnum(v) || jv_isbig(v)) {
        jsstr *s = js_tostr(v);
        if (!s) { js_catch(); return JS_WK_UNSUPPORTED; }
        sb_putn(out, s->d, (int)s->len);
        return JS_WK_NUMBER;
    }
    if (jv_isstr(v)) {
        if (jv_s(v)->sym) return JS_WK_UNSUPPORTED;
        sb_putn(out, jv_s(v)->d, (int)jv_s(v)->len);
        return JS_WK_STRING;
    }
    if (!jv_isobj(v)) return JS_WK_UNSUPPORTED;
    int cls = jv_o(v)->cls;
    if (cls == CL_FUNCTION || cls == CL_NATIVE || cls == CL_BOUND || cls == CL_PROMISE || cls == CL_SYMBOL ||
        (cls >= CL_NODE && cls <= CL_HOST))
        return JS_WK_UNSUPPORTED;
    if (cls == CL_STRING || cls == CL_NUMBER || cls == CL_BOOLEAN) {   /* new String(...) e afins: o valor primitivo */
        jsv pv = js_toprim(v, 0);
        if (pv == JS_EXC) { js_catch(); return JS_WK_UNSUPPORTED; }
        return wk_value(pv, out);
    }
    if (cls == CL_DATE) {   /* o WebKit entrega NSDate; aqui vai o número de ms, que o framework converte */
        jsv n = js_tonumv(v);
        if (n == JS_EXC) { js_catch(); return JS_WK_UNSUPPORTED; }
        wk_value(n, out);
        return JS_WK_DATE;
    }
    jsv j = js_json_stringify(v, JS_UNDEF, JS_UNDEF);
    if (j == JS_EXC) { js_catch(); return JS_WK_UNSUPPORTED; }   /* ciclo, BigInt dentro... */
    if (!jv_isstr(j)) return JS_WK_UNSUPPORTED;
    sb_putn(out, jv_s(j)->d, (int)jv_s(j)->len);
    return JS_WK_JSON;
}

/* avalia um programa e devolve o valor da última expressão (evaluateJavaScript:). Exceção: JS_WK_EXCEPTION, com a
 * mensagem ("TypeError: ...") em out. */
int js_page_eval_value(js_page_t *p, const char *code, int len, sbuf_t *out) {
    if (!p || !code) return JS_WK_EXCEPTION;
    int frame;
    js_enter(&frame);
    jsrealm *saved = J.realm;
    J.realm = p->realm;
    jsstr *err = NULL;
    J.interrupted = false;
    int type;
    jsscript *s = js_parse(code, len < 0 ? (int)strlen(code) : len, "evaluateJavaScript", 1, &err);
    if (!s) {
        sb_printf(out, "SyntaxError: %s", err ? err->d : "erro de sintaxe");
        type = JS_WK_EXCEPTION;
    } else {
        p->in_script = true;
        js_set_budget(JS_TASK_MS);
        jsv r = js_run_script(s);
        p->in_script = false;
        if (r == JS_EXC) {
            jsv e = js_catch();
            jsstr *m = js_exc_string(e);
            sb_puts(out, m ? m->d : "Error");
            type = JS_WK_EXCEPTION;
        } else type = wk_value(r, out);
        js_run_jobs();
    }
    J.realm = saved;
    js_leave();
    return type;
}

/* postMessage de window.webkit.messageHandlers.<nome>: o nome fica na propriedade escondida __mosName do objeto */
static jsv wk_post_message(jsv thisv, int argc, jsv *argv, jsobj *self, int flags) {
    (void)self; (void)flags;
    js_page_t *p = cur_page();
    if (!p || !p->wk_post) return JS_UNDEF;
    jsv nm = jv_isobj(thisv) ? js_getn(thisv, "__mosName") : JS_UNDEF;
    if (!jv_isstr(nm)) return js_throw_err(E_TYPE, "postMessage: o manipulador não existe mais");
    sbuf_t out = {0};
    int type = wk_value(ARG(0), &out);
    if (type == JS_WK_UNSUPPORTED) { sb_free(&out); return js_throw_err(E_TYPE, "postMessage: o valor não pode ser serializado"); }
    p->wk_post(p->wk_ctx, jv_s(nm)->d, out.p ? out.p : "", out.len, type);
    sb_free(&out);
    return JS_UNDEF;
}

void js_page_wk_bridge(js_page_t *p, void (*post)(void *ctx, const char *name, const char *body, int len, int type), void *ctx) {
    if (!p) return;
    p->wk_post = post;
    p->wk_ctx = ctx;
}

/* acrescenta (on) ou tira window.webkit.messageHandlers.<nome> */
void js_page_wk_handler(js_page_t *p, const char *name, bool on) {
    if (!p || !name || !*name) return;
    int frame;
    js_enter(&frame);
    jsrealm *saved = J.realm;
    J.realm = p->realm;
    jsobj *g = p->realm->global, *op = p->realm->p_object;
    jsv wk = js_getn(jv_obj(g), "webkit");
    if (!jv_isobj(wk)) {
        jsobj *o = js_newobj(op);
        js_defn(o, "messageHandlers", jv_obj(js_newobj(op)), 0);
        js_defn(g, "webkit", jv_obj(o), PF_NOENUM);
        wk = jv_obj(o);
    }
    jsv mh = js_getn(wk, "messageHandlers");
    if (jv_isobj(mh)) {
        if (on) {
            jsobj *h = js_newobj(op);
            js_defnative(h, "postMessage", wk_post_message, 1, 0);
            js_defn(h, "__mosName", jv_str(js_strz(name)), PF_NOENUM);
            js_setn(mh, name, jv_obj(h));
        } else {
            jsv h = js_getn(mh, name);
            if (jv_isobj(h)) js_setn(h, "__mosName", JS_UNDEF);   /* referências guardadas pela página param de mandar */
            js_delprop(jv_o(mh), js_strz(name));
        }
    }
    if (js_pending()) js_catch();
    J.realm = saved;
    js_leave();
}

/* o WKWebView precisa saber se o documento ainda não chegou ao evento load (scripts externos baixando) para o
 * didFinishNavigation; fetch/XHR em andamento não contam, como no WebKit (uma página com long-polling termina) */
bool js_page_busy(js_page_t *p) {
    if (!p) return false;
    if (p->spos < p->nscripts) return true;
    return !p->loaded;
}
