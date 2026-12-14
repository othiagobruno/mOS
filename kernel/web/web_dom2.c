/* mOS — DOM do motor web, parte 2: liga os membros escritos em JS (web_dom2.js, embutido em web_dom2_js.h) aos
 * protótipos do reino. Cada método ou getter que o js_dom.c ainda não tem vira um trampolim nativo: na primeira
 * chamada a página carrega o pacote e o trampolim passa a chamada adiante. Os construtores e objetos globais (Range,
 * TreeWalker, Selection, visualViewport...) são propriedades preguiçosas do global, como as do CSSOM: o primeiro acesso
 * carrega o pacote e troca a propriedade pelo valor. Uma página que não usa nada disso não paga a análise do JS. */
#include "js_int.h"
#include "web.h"
#include "web_dom2_js.h"

#define NATIVE(name) static jsv name(jsv thisv, int argc, jsv *argv, jsobj *self, int flags)
#define UNUSED_ARGS (void)thisv; (void)argc; (void)argv; (void)self; (void)flags

/* interface (construtor global; "Window" é o próprio global, "Navigator" o protótipo de navigator), membro, número de
   argumentos e tipo: 'm' método, 'g' getter, 'a' getter e setter (o setter é M['Iface.nome=']) */
static const struct { const char *iface, *name; int nargs; char kind; } members[] = {
    {"Node", "compareDocumentPosition", 1, 'm'}, {"Node", "isEqualNode", 1, 'm'}, {"Node", "isSameNode", 1, 'm'},
    {"Node", "normalize", 0, 'm'}, {"Node", "lookupNamespaceURI", 1, 'm'}, {"Node", "lookupPrefix", 1, 'm'},
    {"Node", "isDefaultNamespace", 1, 'm'}, {"Node", "replaceChildren", 0, 'm'},
    {"CharacterData", "substringData", 2, 'm'}, {"CharacterData", "appendData", 1, 'm'},
    {"CharacterData", "insertData", 2, 'm'}, {"CharacterData", "deleteData", 2, 'm'},
    {"CharacterData", "replaceData", 3, 'm'}, {"Text", "splitText", 1, 'm'},
    {"Element", "getAttributeNames", 0, 'm'}, {"Element", "hasAttributes", 0, 'm'}, {"Element", "getAttributeNS", 2, 'm'},
    {"Element", "hasAttributeNS", 2, 'm'}, {"Element", "removeAttributeNS", 2, 'm'}, {"Element", "setAttributeNS", 3, 'm'},
    {"Element", "getAttributeNodeNS", 2, 'm'}, {"Element", "getElementsByTagNameNS", 2, 'm'},
    {"Element", "webkitMatchesSelector", 1, 'm'}, {"Element", "getClientRects", 0, 'm'}, {"Element", "scroll", 0, 'm'},
    {"Element", "scrollTo", 0, 'm'}, {"Element", "scrollBy", 0, 'm'}, {"Element", "checkVisibility", 0, 'm'},
    {"Element", "setPointerCapture", 1, 'm'}, {"Element", "releasePointerCapture", 1, 'm'},
    {"Element", "hasPointerCapture", 1, 'm'}, {"Element", "requestFullscreen", 0, 'm'},
    {"Element", "requestPointerLock", 0, 'm'}, {"Element", "getHTML", 0, 'm'}, {"Element", "setHTMLUnsafe", 1, 'm'},
    {"Element", "animate", 1, 'm'}, {"Element", "getAnimations", 0, 'm'},
    {"ShadowRoot", "getHTML", 0, 'm'}, {"ShadowRoot", "setHTMLUnsafe", 1, 'm'},
    {"Document", "importNode", 1, 'm'}, {"Document", "adoptNode", 1, 'm'}, {"Document", "createAttribute", 1, 'm'},
    {"Document", "createAttributeNS", 2, 'm'}, {"Document", "createCDATASection", 1, 'm'},
    {"Document", "createEvent", 1, 'm'}, {"Document", "createTreeWalker", 1, 'm'},
    {"Document", "createNodeIterator", 1, 'm'}, {"Document", "createRange", 0, 'm'}, {"Document", "getSelection", 0, 'm'},
    {"Document", "getElementsByTagNameNS", 2, 'm'}, {"Document", "execCommand", 1, 'm'},
    {"Document", "queryCommandSupported", 1, 'm'}, {"Document", "queryCommandEnabled", 1, 'm'},
    {"Document", "queryCommandState", 1, 'm'}, {"Document", "queryCommandIndeterm", 1, 'm'},
    {"Document", "queryCommandValue", 1, 'm'}, {"Document", "exitFullscreen", 0, 'm'},
    {"Document", "exitPointerLock", 0, 'm'}, {"Document", "caretPositionFromPoint", 2, 'm'},
    {"Document", "caretRangeFromPoint", 2, 'm'}, {"Document", "getAnimations", 0, 'm'},
    {"Document", "implementation", 0, 'g'}, {"Document", "timeline", 0, 'g'}, {"Document", "fullscreenElement", 0, 'g'},
    {"Document", "fullscreenEnabled", 0, 'g'}, {"Document", "fullscreen", 0, 'g'}, {"Document", "pointerLockElement", 0, 'g'},
    {"Document", "pictureInPictureEnabled", 0, 'g'}, {"Document", "pictureInPictureElement", 0, 'g'},
    {"HTMLElement", "showPopover", 0, 'm'}, {"HTMLElement", "hidePopover", 0, 'm'}, {"HTMLElement", "togglePopover", 0, 'm'},
    {"HTMLElement", "popover", 0, 'a'},
    {"%Iterator%", "map", 1, 'm'}, {"%Iterator%", "filter", 1, 'm'}, {"%Iterator%", "take", 1, 'm'},
    {"%Iterator%", "drop", 1, 'm'}, {"%Iterator%", "flatMap", 1, 'm'}, {"%Iterator%", "reduce", 1, 'm'},
    {"%Iterator%", "toArray", 0, 'm'}, {"%Iterator%", "forEach", 1, 'm'}, {"%Iterator%", "some", 1, 'm'},
    {"%Iterator%", "every", 1, 'm'}, {"%Iterator%", "find", 1, 'm'},
    {"Window", "getSelection", 0, 'm'}, {"Window", "stop", 0, 'm'}, {"Window", "close", 0, 'm'}, {"Window", "blur", 0, 'm'},
    {"Window", "find", 0, 'm'},
    {"Navigator", "permissions", 0, 'g'}, {"Navigator", "locks", 0, 'g'}, {"Navigator", "geolocation", 0, 'g'},
    {"Navigator", "storage", 0, 'g'},
    {"Navigator", "serviceWorker", 0, 'g'},
};

static const char *globals[] = {
    "NodeFilter", "TreeWalker", "NodeIterator", "AbstractRange", "StaticRange", "Range", "Selection", "DOMImplementation",
    "Option", "Audio", "CaretPosition", "AnimationTimeline", "DocumentTimeline", "AnimationEffect", "KeyframeEffect",
    "Animation", "AnimationPlaybackEvent", "MediaQueryList", "VisualViewport", "visualViewport", "Scheduler", "scheduler",
    "TaskController", "TaskSignal", "Permissions", "PermissionStatus", "LockManager", "Lock", "Geolocation",
    "GeolocationPosition", "GeolocationCoordinates", "GeolocationPositionError", "StorageManager", "Notification", "ServiceWorkerContainer", "Iterator",
};

static int open_popovers;   /* quantos popovers abertos: sem nenhum, o despacho não carrega o pacote */

/* N.setPopover(el, aberto) / N.popoverOpen(el): o estado que o seletor :popover-open lê */
NATIVE(n_popover) {
    UNUSED_ARGS;
    node_t *n = js_dom_node(ARG(0));
    if (!n) return JS_FALSE;
    if (self->u.nat.magic) return jv_bool(n->popopen);
    bool o = js_truthy(ARG(1));
    if (o != (n->popopen != 0)) {
        open_popovers += o ? 1 : -1;
        if (open_popovers < 0) open_popovers = 0;
        n->popopen = o;
        js_dom_dirty(n);
    }
    return JS_UNDEF;
}

/* um nó sai da árvore: os popovers abertos nele fecham sem eventos (HTML 6.12, "removing steps") */
static void pop_removed(node_t *n, int depth) {
    if (n->popopen) { n->popopen = 0; if (open_popovers > 0) open_popovers--; }
    for (node_t *c = n->first; c && depth < 256 && open_popovers; c = c->next) if (c->type == N_ELEM) pop_removed(c, depth + 1);
}
static int watchers;   /* Range vivos e NodeIterator criados: sem nenhum, remoção e inserção não chamam o pacote */
static jsv bundle(void);
/* os Range e NodeIterator vivem no pacote da janela que os criou, e a mutação pode vir de outra (um iframe mexido pelo
   pai): chama o gancho em cada realm que já carregou o pacote, com o nó embrulhado naquele realm */
static void dom_hook2(const char *key, node_t *n, int argc2, jsv a2) {
    jsrealm *saved = J.realm;
    jsstr *k = js_intern("\x01" "dom2", -1);
    for (jsrealm *r = J.realms; r; r = r->next) {
        if (!r->page) continue;
        jsprop *bp = js_ownprop(r->global, k);
        if (!bp || !jv_isobj(bp->v)) continue;
        J.realm = r;
        jsv f = js_getn(js_getn(bp->v, "m"), key);
        jsv a[2] = { js_dom_wrap(n), a2 };
        if (js_iscallable(f) && a[0] != JS_NULL && js_call(f, JS_UNDEF, 1 + argc2, a) == JS_EXC) js_report_exception();
    }
    J.realm = saved;
}
static void dom_hook(const char *key, node_t *n) { dom_hook2(key, n, 0, JS_UNDEF); }
static void dom_hook3(const char *key, node_t *n, jsv *a3) {
    jsrealm *saved = J.realm;
    jsstr *k = js_intern("\x01" "dom2", -1);
    for (jsrealm *r = J.realms; r; r = r->next) {
        if (!r->page) continue;
        jsprop *bp = js_ownprop(r->global, k);
        if (!bp || !jv_isobj(bp->v)) continue;
        J.realm = r;
        jsv f = js_getn(js_getn(bp->v, "m"), key);
        jsv a[4] = { js_dom_wrap(n), a3[0], a3[1], a3[2] };
        if (js_iscallable(f) && a[0] != JS_NULL && js_call(f, JS_UNDEF, 4, a) == JS_EXC) js_report_exception();
    }
    J.realm = saved;
}

void js_dom2_removed(node_t *n) {
    if (open_popovers && n->type == N_ELEM) pop_removed(n, 0);
    if (watchers) dom_hook("_removing", n);
}

void js_dom2_inserted(node_t *n) { if (watchers) dom_hook("_inserted", n); }

static int data_quiet;   /* N.replaceData já avisou os pacotes com o trecho exato: a troca do texto não repete */
void js_dom2_data(node_t *n, jsstr *nv) {
    if (!watchers || data_quiet) return;
    jsv a[3] = { jv_int(0), JS_UNDEF, jv_int((int)nv->ulen) };
    js_push_root(jv_str(nv));
    jsv d = js_getn(js_dom_wrap(n), "length");
    js_pop_roots(1);
    a[1] = d;
    dom_hook3("_data", n, a);
}

/* N.replaceData(nó, offset, count, len, textoNovo): "replace data" (DOM 4.10) — os Range de todas as janelas, depois a troca */
NATIVE(n_replace) {
    UNUSED_ARGS;
    node_t *n = js_dom_node(ARG(0));
    if (!n) return js_throw_err(E_TYPE, "replaceData: não é um nó");
    if (watchers) { jsv a[3] = { ARG(1), ARG(2), ARG(3) }; dom_hook3("_data", n, a); }
    data_quiet++;
    bool ok = js_setn(ARG(0), "data", ARG(4)) >= 0 && !js_pending();
    data_quiet--;
    return ok ? JS_UNDEF : JS_EXC;
}

/* é um Node de qualquer janela (a marca do objeto, não o instanceof do realm: WebIDL "implements") */
NATIVE(n_isnode) { UNUSED_ARGS; return jv_bool(js_dom_node(ARG(0)) != NULL); }

NATIVE(n_watch) { UNUSED_ARGS; watchers += (int)js_tonum(ARG(0)); if (watchers < 0) watchers = 0; return JS_UNDEF; }

static jsv bundle(void) {
    jsobj *g = J.realm->global;
    jsstr *k = js_intern("\x01" "dom2", -1);
    jsprop *p = js_ownprop(g, k);
    if (p && jv_isobj(p->v)) return p->v;
    jsstr *err = NULL;
    jsscript *sc = js_parse(web_dom2_src, (int)sizeof web_dom2_src - 1, "dom2", 1, &err);
    if (!sc) return js_throw_err(E_SYNTAX, "dom2: %s", err ? err->d : "erro de sintaxe");
    jsv fn = js_run_script(sc);
    if (fn == JS_EXC) return JS_EXC;
    jsobj *nat = js_newobj(J.realm->p_object);
    js_push_root(jv_obj(nat));
    js_defnative(nat, "setPopover", n_popover, 2, 0);
    js_defnative(nat, "popoverOpen", n_popover, 1, 1);
    js_defnative(nat, "watch", n_watch, 1, 0);
    js_defnative(nat, "isNode", n_isnode, 1, 0);
    js_defnative(nat, "replaceData", n_replace, 5, 0);
    jsv a[2] = { jv_obj(g), jv_obj(nat) };
    jsv b = js_call(fn, JS_UNDEF, 2, a);
    js_pop_roots(1);
    if (b == JS_EXC) return JS_EXC;
    js_defprop(g, k, b, PF_NOENUM);
    jsv tags = js_getn(b, "tags");
    for (u32 i = 0; i < ARRAY_LEN(globals); i++) {
        jsstr *nm = js_intern(globals[i], -1);
        jsprop *gp = js_ownprop(g, nm);
        if (!gp || !(gp->flags & PF_ACCESSOR)) continue;   /* a página já trocou o valor (lazy_set) */
        js_delprop(g, nm);
        js_defprop(g, nm, js_getk(tags, nm), PF_NOENUM);
    }
    return b;
}

/* trampolim: magia = índice em members[] */
NATIVE(tramp) {
    UNUSED_ARGS;
    jsv b = bundle();
    if (b == JS_EXC) return JS_EXC;
    char key[96];
    int i = self->u.nat.magic;
    snprintf(key, sizeof key, "%s.%s", members[i].iface, members[i].name);
    jsv f = js_getn(js_getn(b, "m"), key);
    if (!js_iscallable(f)) return js_throw_err(E_TYPE, "dom2: falta %s", key);
    return js_call(f, thisv, argc, argv);
}

NATIVE(tramp_set) {
    UNUSED_ARGS;
    jsv b = bundle();
    if (b == JS_EXC) return JS_EXC;
    char key[96];
    int i = self->u.nat.magic;
    snprintf(key, sizeof key, "%s.%s=", members[i].iface, members[i].name);
    jsv f = js_getn(js_getn(b, "m"), key);
    if (!js_iscallable(f)) return js_throw_err(E_TYPE, "dom2: falta %s", key);
    return js_call(f, thisv, argc, argv);
}

/* fim de um despacho não cancelado: a ativação dos botões com popovertarget e o "light dismiss" (clique fora ou Esc)
   dos popovers auto (HTML 6.12) */
void js_dom2_after_dispatch(jsv target, node_t *n, jsstr *type, jsobj *ev) {
    bool click = !strcmp(type->d, "click"), key = !strcmp(type->d, "keydown");
    if (!click && !key) return;
    if (!open_popovers) {
        if (key) return;
        bool inv = false;
        for (node_t *x = n; x && !inv; x = x->parent) if (x->type == N_ELEM && node_attr(x, "popovertarget")) inv = true;
        if (!inv) return;
    }
    jsv b = bundle();
    if (b == JS_EXC) { js_report_exception(); return; }
    jsv f = js_getn(js_getn(b, "m"), "_after");
    if (!js_iscallable(f)) return;
    jsv a[3] = { target, jv_str(type), jv_obj(ev) };
    if (js_call(f, JS_UNDEF, 3, a) == JS_EXC) js_report_exception();
}

/* chama M[key] do pacote (para os nativos do js_dom.c que delegam a ele) */
jsv js_dom2_call(const char *key, jsv thisv, int argc, jsv *argv) {
    jsv b = bundle();
    if (b == JS_EXC) return JS_EXC;
    jsv f = js_getn(js_getn(b, "m"), key);
    if (!js_iscallable(f)) return js_throw_err(E_TYPE, "dom2: falta %s", key);
    return js_call(f, thisv, argc, argv);
}

NATIVE(lazy_get) {
    UNUSED_ARGS;
    jsv b = bundle();
    if (b == JS_EXC) return JS_EXC;
    return js_getn(jv_obj(J.realm->global), globals[self->u.nat.magic]);
}

NATIVE(lazy_set) {
    UNUSED_ARGS;
    jsobj *g = J.realm->global;
    jsstr *n = js_intern(globals[self->u.nat.magic], -1);
    js_delprop(g, n);
    js_defprop(g, n, ARG(0), PF_NOENUM);
    return JS_UNDEF;
}

/* o membro já existe em o ou na cadeia de protótipos (sem chamar getters) */
static bool has_member(jsobj *o, jsstr *k) {
    for (int d = 0; o && d < 64; o = o->proto, d++) if (js_ownprop(o, k)) return true;
    return false;
}

static jsobj *iface_proto(jsrealm *r, const char *iface) {
    if (!strcmp(iface, "Window")) return r->global;
    if (!strcmp(iface, "%Iterator%")) return r->p_iter;   /* %IteratorPrototype% */
    if (!strcmp(iface, "Navigator")) {
        jsprop *np = js_ownprop(r->global, js_intern("navigator", -1));
        if (!np || !jv_isobj(np->v)) return NULL;
        jsobj *nav = jv_o(np->v);
        return nav->proto && nav->proto != r->p_object ? nav->proto : nav;
    }
    jsprop *cp = js_ownprop(r->global, js_intern(iface, -1));
    if (!cp || !jv_isobj(cp->v)) return NULL;
    jsv pr = js_getn(cp->v, "prototype");
    return jv_isobj(pr) ? jv_o(pr) : NULL;
}

void js_dom2_init(jsrealm *r) {
    /* constantes de Node (DOM 4.4): tipos de nó e posições de compareDocumentPosition */
    static const struct { const char *n; int v; } nconst[] = {
        {"ELEMENT_NODE", 1}, {"ATTRIBUTE_NODE", 2}, {"TEXT_NODE", 3}, {"CDATA_SECTION_NODE", 4}, {"ENTITY_REFERENCE_NODE", 5},
        {"ENTITY_NODE", 6}, {"PROCESSING_INSTRUCTION_NODE", 7}, {"COMMENT_NODE", 8}, {"DOCUMENT_NODE", 9},
        {"DOCUMENT_TYPE_NODE", 10}, {"DOCUMENT_FRAGMENT_NODE", 11}, {"NOTATION_NODE", 12},
        {"DOCUMENT_POSITION_DISCONNECTED", 1}, {"DOCUMENT_POSITION_PRECEDING", 2}, {"DOCUMENT_POSITION_FOLLOWING", 4},
        {"DOCUMENT_POSITION_CONTAINS", 8}, {"DOCUMENT_POSITION_CONTAINED_BY", 16}, {"DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC", 32},
    };
    jsprop *ncp = js_ownprop(r->global, js_intern("Node", -1));
    if (ncp && jv_isobj(ncp->v)) {
        jsobj *nc = jv_o(ncp->v), *np = r->p_node;
        for (u32 i = 0; i < ARRAY_LEN(nconst); i++) {
            jsstr *k = js_intern(nconst[i].n, -1);
            if (!js_ownprop(nc, k)) js_defprop(nc, k, jv_int(nconst[i].v), PF_RO | PF_NOCONF);
            if (np && !js_ownprop(np, k)) js_defprop(np, k, jv_int(nconst[i].v), PF_RO | PF_NOCONF);
        }
    }
    for (u32 i = 0; i < ARRAY_LEN(members); i++) {
        jsobj *o = iface_proto(r, members[i].iface);
        if (!o) continue;
        jsstr *k = js_intern(members[i].name, -1);
        if (has_member(o, k)) continue;
        jsobj *fn = js_newnative(tramp, members[i].name, members[i].nargs, (int)i);
        if (members[i].kind == 'g') js_defaccessor(o, k, jv_obj(fn), JS_UNDEF, 0);
        else if (members[i].kind == 'a')
            js_defaccessor(o, k, jv_obj(fn), jv_obj(js_newnative(tramp_set, members[i].name, 1, (int)i)), 0);
        else js_defprop(o, k, jv_obj(fn), PF_NOENUM);
    }
    jsobj *g = r->global;
    for (u32 i = 0; i < ARRAY_LEN(globals); i++) {
        jsstr *k = js_intern(globals[i], -1);
        if (has_member(g, k)) continue;
        js_defaccessor(g, k, jv_obj(js_newnative(lazy_get, globals[i], 0, (int)i)),
                       jv_obj(js_newnative(lazy_set, globals[i], 1, (int)i)), PF_NOENUM);
    }
}
