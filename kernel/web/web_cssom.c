/* mOS — CSSOM do motor web: carrega a implementação em JS (web_cssom.js, embutida em web_cssom_js.h) na primeira vez
 * que a página usa document.styleSheets, elemento.sheet ou um dos construtores (CSSStyleSheet, CSSRule...), e guarda
 * o texto que o CSSOM escreve numa folha (insertRule, deleteRule, cssText das regras): enquanto houver texto do CSSOM,
 * é ele, e não o conteúdo do <style> ou o CSS baixado do <link>, que entra na cascata (CSS Object Model, 6.1). */
#include "js_int.h"
#include "web.h"
#include "web_cssom_js.h"

#define NATIVE(name) static jsv name(jsv thisv, int argc, jsv *argv, jsobj *self, int flags)
#define UNUSED_ARGS (void)thisv; (void)argc; (void)argv; (void)self; (void)flags

/* ------------------------------------------------------------ texto escrito pelo CSSOM, por nó */
typedef struct { doc_t *d; node_t *n; char *p; int len; u32 src_h; } cssom_ov_t;   /* src_h: hash do texto do DOM ao escrever */
static cssom_ov_t *ovs;
static int nov, cov;

static cssom_ov_t *ov_find(node_t *n) {
    for (int i = 0; i < nov; i++) if (ovs[i].n == n) return &ovs[i];
    return NULL;
}

/* hash do CSS que o DOM dá ao nó (texto do <style>, CSS baixado do <link>) */
static u32 dom_css_hash(node_t *n) {
    u32 h = 2166136261u;
    if (n->tag == T_LINK) { for (int i = 0; n->text && i < n->len; i++) h = (h ^ (u8)n->text[i]) * 16777619u; return h; }
    for (node_t *t = n->first; t; t = t->next)
        if (t->type == N_TEXT) for (int i = 0; i < t->len; i++) h = (h ^ (u8)t->text[i]) * 16777619u;
    return h;
}

void web_cssom_drop(node_t *n);

/* texto do CSSOM do nó; NULL se não há (ou se o texto do DOM mudou depois: a folha volta a ser ele, CSSOM 6.1) */
const char *web_cssom_text(node_t *n, int *len) {
    if (!nov) return NULL;
    cssom_ov_t *o = ov_find(n);
    if (!o) return NULL;
    if (dom_css_hash(n) != o->src_h) { web_cssom_drop(n); return NULL; }
    *len = o->len;
    return o->p ? o->p : "";
}

/* o texto do <style> mudou pelo DOM: a folha volta a ser o conteúdo dele */
void web_cssom_drop(node_t *n) {
    for (int i = 0; i < nov; i++)
        if (ovs[i].n == n) { kfree(ovs[i].p); ovs[i] = ovs[--nov]; return; }
}

/* adoptedStyleSheets (CSSOM 6.1, DocumentOrShadowRoot): o texto juntado das folhas construídas, por raiz */
typedef struct { doc_t *d; node_t *root; char *p; int len; } cssom_adopt_t;
static cssom_adopt_t *ads;
static int nad, cad;

const char *web_cssom_adopted(node_t *root, int *len) {
    for (int i = 0; i < nad; i++) if (ads[i].root == root) { *len = ads[i].len; return ads[i].p; }
    return NULL;
}

static bool adopt_set(doc_t *d, node_t *root, const char *s, int len) {
    int i = 0;
    while (i < nad && ads[i].root != root) i++;
    if (!len) {
        if (i < nad) { kfree(ads[i].p); ads[i] = ads[--nad]; }
        return true;
    }
    if (i == nad) {
        if (nad == cad) {
            int nc = cad ? cad * 2 : 8;
            cssom_adopt_t *na = kmalloc(sizeof(cssom_adopt_t) * (usize)nc);
            if (!na) return false;
            if (ads) { memcpy(na, ads, sizeof(cssom_adopt_t) * (usize)nad); kfree(ads); }
            ads = na;
            cad = nc;
        }
        ads[nad].d = d; ads[nad].root = root; ads[nad].p = NULL; ads[nad].len = 0;
        nad++;
    }
    char *p = kmalloc((usize)len + 1);
    if (!p) return false;
    memcpy(p, s, (usize)len);
    p[len] = 0;
    kfree(ads[i].p);
    ads[i].p = p;
    ads[i].len = len;
    return true;
}

static void reg_drop_doc(doc_t *d);
void web_cssom_doc_free(doc_t *d) {
    reg_drop_doc(d);
    for (int i = 0; i < nad;)
        if (ads[i].d == d) { kfree(ads[i].p); ads[i] = ads[--nad]; }
        else i++;
    for (int i = 0; i < nov;)
        if (ovs[i].d == d) { kfree(ovs[i].p); ovs[i] = ovs[--nov]; }
        else i++;
}

static bool ov_set(doc_t *d, node_t *n, const char *s, int len) {
    cssom_ov_t *o = ov_find(n);
    if (!o) {
        if (nov == cov) {
            int nc = cov ? cov * 2 : 16;
            cssom_ov_t *na = kmalloc(sizeof(cssom_ov_t) * (usize)nc);
            if (!na) return false;
            if (ovs) { memcpy(na, ovs, sizeof(cssom_ov_t) * (usize)nov); kfree(ovs); }
            ovs = na;
            cov = nc;
        }
        o = &ovs[nov++];
        o->d = d; o->n = n; o->p = NULL; o->len = 0;
    }
    char *p = kmalloc((usize)len + 1);
    if (!p) return false;
    memcpy(p, s, (usize)len);
    p[len] = 0;
    kfree(o->p);
    o->p = p;
    o->len = len;
    o->src_h = dom_css_hash(n);
    return true;
}

/* ------------------------------------------------------------ nativos do pacote */
static node_t *host_node(jsv v, struct js_page **pg) {
    if (!jv_iscls(v, CL_NODE)) return NULL;
    if (pg) *pg = jv_o(v)->u.host.page;
    return jv_o(v)->u.host.node;
}

/* CSS da folha: o do CSSOM, senão o texto do <style> ou o CSS baixado do <link> */
NATIVE(n_text) {
    UNUSED_ARGS;
    node_t *n = host_node(ARG(0), NULL);
    if (!n) return JS_NULL;
    int l;
    const char *o = web_cssom_text(n, &l);
    if (o) return jv_str(js_strn(o, l));
    if (n->tag == T_LINK) return n->text ? jv_str(js_strn(n->text, n->len)) : jv_str(js_strz(""));
    sbuf_t b = {0};
    for (node_t *t = n->first; t; t = t->next) if (t->type == N_TEXT) sb_putn(&b, t->text, t->len);
    jsv r = jv_str(js_strn(b.p ? b.p : "", b.len));
    sb_free(&b);
    return r;
}

/* N.hashOf(nó): hash do CSS atual da folha (para reaproveitar o objeto sem copiar o texto) */
NATIVE(n_hash) {
    UNUSED_ARGS;
    node_t *n = host_node(ARG(0), NULL);
    if (!n) return JS_NULL;
    int l;
    const char *o = web_cssom_text(n, &l);
    u32 h = 2166136261u;
    if (o) { for (int i = 0; i < l; i++) h = (h ^ (u8)o[i]) * 16777619u; h ^= 0x5bd1e995u; }
    else h = dom_css_hash(n);
    return jv_num((double)h);
}

/* N.calcSpec(valor): calc() simplificado como valor especificado (CSS Values 4, 10.12) */
NATIVE(n_calcspec) {
    UNUSED_ARGS;
    jsstr *s = js_tostr(ARG(0));
    if (!s) return JS_EXC;
    if (s->len > 1000) return jv_str(s);
    char b[1024];
    int l = css_calc_spec(s->d, (int)s->len, b, sizeof b);
    return jv_str(js_strn(b, l));
}

NATIVE(n_set) {
    UNUSED_ARGS;
    struct js_page *pg = NULL;
    node_t *n = host_node(ARG(0), &pg);
    jsstr *s = js_tostr(ARG(1));
    if (!s) return JS_EXC;
    if (!n || !pg) return JS_UNDEF;
    doc_t *d = js_page_doc(pg);
    if (!ov_set(d, n, s->d, (int)s->len)) return js_throw_err(E_RANGE, "CSSOM: memória esgotada");
    js_dom_restyle(pg);
    return JS_UNDEF;
}

/* N.setAdopted(raiz, texto): document ou ShadowRoot */
NATIVE(n_adopt) {
    UNUSED_ARGS;
    struct js_page *pg = NULL;
    node_t *n = host_node(ARG(0), &pg);
    jsstr *s = js_tostr(ARG(1));
    if (!s) return JS_EXC;
    if (!n || !pg) return JS_UNDEF;
    if (!adopt_set(js_page_doc(pg), n, s->d, (int)s->len)) return js_throw_err(E_RANGE, "CSSOM: memória esgotada");
    js_dom_restyle(pg);
    return JS_UNDEF;
}

/* pula comentário ou string em s[i] */
static int skip_atom(const char *s, int n, int i) {
    if (s[i] == '/' && i + 1 < n && s[i + 1] == '*') {
        for (int j = i + 2; j + 1 < n; j++) if (s[j] == '*' && s[j + 1] == '/') return j + 2;
        return n;
    }
    if (s[i] == '"' || s[i] == '\'') {
        char q = s[i];
        for (int j = i + 1; j < n; j++) {
            if (s[j] == '\\') { j++; continue; }
            if (s[j] == q || s[j] == '\n') return j + 1;
        }
        return n;
    }
    return i;
}
static bool is_sp(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }

/* texto sem comentários, com espaços nas pontas aparados */
static jsv str_clean(const char *s, int a, int b) {
    sbuf_t o = {0};
    for (int i = a; i < b;) {
        int j = skip_atom(s, b, i);
        if (j != i) {
            if (s[i] == '/') { sb_putc(&o, ' '); } else sb_putn(&o, s + i, j - i);
            i = j;
            continue;
        }
        sb_putc(&o, s[i++]);
    }
    int x = 0, y = o.len;
    while (x < y && is_sp(o.p[x])) x++;
    while (y > x && is_sp(o.p[y - 1])) y--;
    jsv r = jv_str(js_strn(o.p ? o.p + x : "", y - x));
    sb_free(&o);
    return r;
}

/* N.split(texto): regras de nível de cima, [prelúdio, corpo | null]... (corpo null: regra-@ de instrução) */
NATIVE(n_split) {
    UNUSED_ARGS;
    jsstr *t = js_tostr(ARG(0));
    if (!t) return JS_EXC;
    const char *s = t->d;
    int n = (int)t->len, i = 0;
    jsobj *out = js_newarr(0);
    while (i < n) {
        while (i < n && is_sp(s[i])) i++;
        int j0 = skip_atom(s, n, i);
        if (j0 != i && s[i] == '/') { i = j0; continue; }
        if (i + 4 <= n && !memcmp(s + i, "<!--", 4)) { i += 4; continue; }
        if (i + 3 <= n && !memcmp(s + i, "-->", 3)) { i += 3; continue; }
        if (i >= n) break;
        int st = i, depth = 0, pe = -1, bs = -1;
        bool at = s[st] == '@';
        while (i < n) {
            int j = skip_atom(s, n, i);
            if (j != i) { i = j; continue; }
            char c = s[i];
            if (c == '(' || c == '[') depth++;
            else if (c == ')' || c == ']') depth--;
            else if (depth <= 0 && c == ';' && at) { pe = i; i++; break; }
            else if (depth <= 0 && c == '{') { pe = i; bs = ++i; break; }
            else if (depth <= 0 && c == '}') { i++; st = i; while (st < n && is_sp(s[st])) st++; at = st < n && s[st] == '@'; continue; }
            i++;
        }
        if (pe < 0) break;
        jsobj *pair = js_newarr(0);
        js_arr_push(pair, str_clean(s, st, pe));
        if (bs < 0) { js_arr_push(pair, JS_NULL); js_arr_push(out, jv_obj(pair)); continue; }
        int lvl = 1;
        while (i < n && lvl) {
            int j = skip_atom(s, n, i);
            if (j != i) { i = j; continue; }
            if (s[i] == '{') lvl++; else if (s[i] == '}') lvl--;
            i++;
        }
        js_arr_push(pair, jv_str(js_strn(s + bs, (lvl ? i : i - 1) - bs)));
        js_arr_push(out, jv_obj(pair));
    }
    return jv_obj(out);
}

static const char *names[] = {
    "StyleSheet", "CSSStyleSheet", "StyleSheetList", "CSSRuleList", "MediaList", "CSSRule", "CSSStyleRule", "CSSGroupingRule",
    "CSSConditionRule", "CSSMediaRule", "CSSSupportsRule", "CSSContainerRule", "CSSLayerBlockRule", "CSSLayerStatementRule",
    "CSSFontFaceRule", "CSSPageRule", "CSSKeyframesRule", "CSSKeyframeRule", "CSSImportRule", "CSSNamespaceRule", "CSSScopeRule",
    "FontFace", "FontFaceSet", "FontFaceSetLoadEvent",
};

static jsv bundle(void) {
    jsobj *g = J.realm->global;
    jsstr *k = js_intern("\x01" "cssom", -1);
    jsprop *p = js_ownprop(g, k);
    if (p && jv_isobj(p->v)) return p->v;
    jsstr *err = NULL;
    jsscript *sc = js_parse(web_cssom_src, (int)sizeof web_cssom_src - 1, "cssom", 1, &err);
    if (!sc) return js_throw_err(E_SYNTAX, "cssom: %s", err ? err->d : "erro de sintaxe");
    jsv fn = js_run_script(sc);
    if (fn == JS_EXC) return JS_EXC;
    jsobj *nat = js_newobj(J.realm->p_object);
    js_defnative(nat, "textOf", n_text, 1, 0);
    js_defnative(nat, "setText", n_set, 2, 0);
    js_defnative(nat, "split", n_split, 1, 0);
    js_defnative(nat, "hashOf", n_hash, 1, 0);
    js_defnative(nat, "calcSpec", n_calcspec, 1, 0);
    js_defnative(nat, "setAdopted", n_adopt, 2, 0);
    jsv a[2] = { jv_obj(g), jv_obj(nat) };
    jsv b = js_call(fn, JS_UNDEF, 2, a);
    if (b == JS_EXC) return JS_EXC;
    js_defprop(g, k, b, PF_NOENUM);
    jsv tags = js_getn(b, "tags");
    for (u32 i = 0; i < ARRAY_LEN(names); i++) {
        jsstr *nm = js_intern(names[i], -1);
        js_delprop(g, nm);
        js_defprop(g, nm, js_getk(tags, nm), PF_NOENUM);
    }
    return b;
}

NATIVE(lazy_get) {
    UNUSED_ARGS;
    jsv b = bundle();
    if (b == JS_EXC) return JS_EXC;
    return js_getn(jv_obj(J.realm->global), names[self->u.nat.magic]);
}

NATIVE(lazy_set) {
    UNUSED_ARGS;
    jsobj *g = J.realm->global;
    jsstr *n = js_intern(names[self->u.nat.magic], -1);
    js_delprop(g, n);
    js_defprop(g, n, ARG(0), PF_NOENUM);
    return JS_UNDEF;
}

/* elemento.sheet: a folha do <style>/<link rel=stylesheet> (null fora do documento); undefined nos outros elementos */
NATIVE(el_sheet) {
    UNUSED_ARGS;
    node_t *n = host_node(thisv, NULL);
    if (!n || (n->tag != T_STYLE && n->tag != T_LINK)) return JS_UNDEF;
    jsv b = bundle();
    if (b == JS_EXC) return JS_EXC;
    return js_call(js_getn(b, "sheetFor"), JS_UNDEF, 1, &thisv);
}

/* document.adoptedStyleSheets / shadowRoot.adoptedStyleSheets: magia 0 lê, 1 escreve */
NATIVE(adopted_acc) {
    UNUSED_ARGS;
    jsv b = bundle();
    if (b == JS_EXC) return JS_EXC;
    if (self->u.nat.magic) { jsv a[2] = {thisv, ARG(0)}; return js_call(js_getn(b, "adoptedSet"), JS_UNDEF, 2, a); }
    return js_call(js_getn(b, "adoptedGet"), JS_UNDEF, 1, &thisv);
}

/* document.fonts (CSS Font Loading 3, 4.1) */
NATIVE(doc_fonts) {
    UNUSED_ARGS;
    jsv b = bundle();
    if (b == JS_EXC) return JS_EXC;
    return js_call(js_getn(b, "fontsOf"), JS_UNDEF, 1, &thisv);
}

NATIVE(doc_sheets) {
    UNUSED_ARGS;
    jsv b = bundle();
    if (b == JS_EXC) return JS_EXC;
    return js_call(js_getn(b, "sheetsOf"), JS_UNDEF, 1, &thisv);
}

/* ------------------------------------------------------------ CSS.registerProperty: regras @property por documento */
typedef struct { doc_t *d; char *name; char *rule; } cssom_reg_t;
static cssom_reg_t *regs;
static int nreg, creg;

/* texto "@property ..." das propriedades registradas pelo JS (entra no fim da folha do documento) */
void web_cssom_registered(doc_t *d, sbuf_t *out) {
    for (int i = 0; i < nreg; i++) if (regs[i].d == d) { sb_puts(out, regs[i].rule); sb_putc(out, '\n'); }
}

static void reg_drop_doc(doc_t *d) {
    for (int i = 0; i < nreg;)
        if (regs[i].d == d) { kfree(regs[i].name); kfree(regs[i].rule); regs[i] = regs[--nreg]; }
        else i++;
}

static jsv str_prop(jsv o, const char *k, bool *has) {
    jsv v = js_getn(o, k);
    *has = v != JS_UNDEF;
    return v;
}

NATIVE(css_register) {
    UNUSED_ARGS;
    jsv o = ARG(0);
    if (!jv_isobj(o)) return js_throw_err(E_TYPE, "CSS.registerProperty: o argumento precisa ser um objeto");
    bool h;
    jsv nv = str_prop(o, "name", &h);
    if (nv == JS_EXC) return JS_EXC;
    if (!h) return js_throw_err(E_TYPE, "CSS.registerProperty: falta o membro obrigatório 'name'");
    jsstr *name = js_tostr(nv);
    if (!name) return JS_EXC;
    if (name->len < 3 || name->d[0] != '-' || name->d[1] != '-')
        return js_throw_dom("SyntaxError", "O nome precisa ser uma propriedade personalizada (--nome)");
    jsv sv = str_prop(o, "syntax", &h);
    jsstr *syn = h ? js_tostr(sv) : js_strz("*");
    if (!syn) return JS_EXC;
    jsv iv = str_prop(o, "inherits", &h);
    if (!h) return js_throw_err(E_TYPE, "CSS.registerProperty: falta o membro obrigatório 'inherits'");
    bool inh = js_truthy(iv);
    jsv inv = str_prop(o, "initialValue", &h);
    jsstr *ini = h && inv != JS_UNDEF ? js_tostr(inv) : NULL;
    if (h && !ini) return JS_EXC;
    bool universal = syn->len == 1 && syn->d[0] == '*';
    if (!universal && !ini)
        return js_throw_dom("SyntaxError", "initialValue é obrigatório quando a sintaxe não é '*'");
    struct js_page *pg = js_cur_page();
    doc_t *d = pg ? js_page_doc(pg) : NULL;
    if (!d) return JS_UNDEF;
    for (int i = 0; i < nreg; i++)
        if (regs[i].d == d && !strcmp(regs[i].name, name->d))
            return js_throw_dom("InvalidModificationError", "A propriedade já foi registrada");
    if (nreg == creg) {
        int nc = creg ? creg * 2 : 16;
        cssom_reg_t *na = kmalloc(sizeof(cssom_reg_t) * (usize)nc);
        if (!na) return js_throw_err(E_RANGE, "memória esgotada");
        if (regs) { memcpy(na, regs, sizeof(cssom_reg_t) * (usize)nreg); kfree(regs); }
        regs = na;
        creg = nc;
    }
    sbuf_t b = {0};
    sb_printf(&b, "@property %s { syntax: \"%s\"; inherits: %s;", name->d, syn->d, inh ? "true" : "false");
    if (ini) sb_printf(&b, " initial-value: %s;", ini->d);
    sb_puts(&b, " }");
    cssom_reg_t *r = &regs[nreg++];
    r->d = d;
    r->name = kmalloc(name->len + 1);
    if (r->name) memcpy(r->name, name->d, name->len + 1);
    r->rule = b.p;
    js_dom_restyle(pg);
    return JS_UNDEF;
}

/* CSS.supports(propriedade, valor) ou CSS.supports(condição) (CSS Conditional 3, 8.1) */
NATIVE(css_supports_fn) {
    UNUSED_ARGS;
    if (argc >= 2) {
        jsstr *p = js_tostr(ARG(0));
        if (!p) return JS_EXC;
        jsstr *v = js_tostr(ARG(1));
        if (!v) return JS_EXC;
        return css_supports_decl(p->d, (int)p->len, v->d, (int)v->len) ? JS_TRUE : JS_FALSE;
    }
    jsstr *c = js_tostr(ARG(0));
    if (!c) return JS_EXC;
    if (css_supports(c->d)) return JS_TRUE;
    /* sem parênteses, a condição vale como se estivesse entre eles */
    sbuf_t b = {0};
    sb_printf(&b, "(%s)", c->d);
    bool r = css_supports(b.p ? b.p : "");
    sb_free(&b);
    return r ? JS_TRUE : JS_FALSE;
}

/* CSS.escape (CSSOM 2.1, serializar um identificador) */
NATIVE(css_escape) {
    UNUSED_ARGS;
    if (argc < 1) return js_throw_err(E_TYPE, "CSS.escape: falta o argumento");
    jsstr *s = js_tostr(ARG(0));
    if (!s) return JS_EXC;
    sbuf_t b = {0};
    const u8 *p = (const u8 *)s->d, *e = p + s->len;
    int idx = 0;
    bool first_dash = s->len > 0 && s->d[0] == '-';
    while (p < e) {
        u32 c = *p;
        int n = 1;
        if (c >= 0x80) {   /* UTF-8: copia o caractere inteiro */
            n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
            if (p + n > e) n = (int)(e - p);
            sb_putn(&b, (const char *)p, n);
            p += n;
            idx++;
            continue;
        }
        if (c == 0) sb_puts(&b, "\xEF\xBF\xBD");
        else if ((c >= 1 && c <= 0x1F) || c == 0x7F) sb_printf(&b, "\\%x ", c);
        else if (idx == 0 && c >= '0' && c <= '9') sb_printf(&b, "\\%x ", c);
        else if (idx == 1 && first_dash && c >= '0' && c <= '9') sb_printf(&b, "\\%x ", c);
        else if (idx == 0 && c == '-' && s->len == 1) sb_puts(&b, "\\-");
        else if (c == '-' || c == '_' || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) sb_putc(&b, (char)c);
        else { sb_putc(&b, '\\'); sb_putc(&b, (char)c); }
        p++;
        idx++;
    }
    jsv r = jv_str(js_strn(b.p ? b.p : "", b.len));
    sb_free(&b);
    return r;
}

void js_cssom_init(jsrealm *r) {
    jsobj *g = r->global;
    for (u32 i = 0; i < ARRAY_LEN(names); i++)
        js_defaccessor(g, js_intern(names[i], -1), jv_obj(js_newnative(lazy_get, names[i], 0, (int)i)),
                       jv_obj(js_newnative(lazy_set, names[i], 1, (int)i)), PF_NOENUM);
    if (r->p_elem) js_defgetter(r->p_elem, "sheet", el_sheet, 0);
    if (r->p_doc) js_defgetter(r->p_doc, "styleSheets", doc_sheets, 0);
    if (r->p_doc) js_defgetter(r->p_doc, "fonts", doc_fonts, 0);
    jsobj *roots[2] = {r->p_doc, r->p_shadowroot};
    for (int i = 0; i < 2; i++)
        if (roots[i])
            js_defaccessor(roots[i], js_intern("adoptedStyleSheets", -1), jv_obj(js_newnative(adopted_acc, "adoptedStyleSheets", 0, 0)),
                           jv_obj(js_newnative(adopted_acc, "adoptedStyleSheets", 1, 1)), 0);
    /* namespace CSS (CSSOM 9; CSS Conditional 3; Properties and Values API 1) */
    jsobj *css = js_newobj(r->p_object);
    js_defnative(css, "supports", css_supports_fn, 1, 0);
    js_defnative(css, "escape", css_escape, 1, 0);
    js_defnative(css, "registerProperty", css_register, 1, 0);
    js_defprop(g, js_intern("CSS", -1), jv_obj(css), PF_NOENUM);
}
