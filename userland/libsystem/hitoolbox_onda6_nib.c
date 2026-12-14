/*
 * mOS libSystem — HIToolbox (onda 6): nibs do Interface Builder no formato Carbon (IBCarbonRuntime.h).
 *   CreateNibReference acha <nome>.nib nos recursos do bundle principal (CreateNibReferenceWithCFBundle, no bundle dado)
 *   e lê o objects.xib de dentro dele: o XML do IB com <object class="IBCarbonWindow|IBCarbonMenu|...">, propriedades
 *   (<string name=..>, <int>, <boolean>, <ostype>), <array name="items|subviews"> e o <dictionary name="nameTable">,
 *   que liga os nomes ("MainWindow", "MenuBar") aos objetos por <reference idRef=..>.
 *   CreateWindowFromNib monta a NSWindow (windowRect é o retângulo de conteúdo global, "top left bottom right"),
 *   registra classe e atributos do Carbon e cria os controles do rootControl como vistas; CreateMenuFromNib monta o
 *   NSMenu com os comandos (HICommand) dos itens, e SetMenuBarFromNib instala o menu como barra do app.
 *   Erros como no IBCarbonRuntime.h: -10960 nib ausente ou ilegível, -10961 tipo errado, -10962 nome inexistente.
 *   O comando de um item fica no registro do NSMenuItem (h6_get(item, H6_K_OTHER)->cmd) e no tag; escolher o item manda
 *   kEventCommandProcess (kHICommandFromMenu) ao menu, que propaga ao app.
 */
#include "hitoolbox_onda6.h"

id h6dlg_new_button(h6_R f, id title, int kind);     /* hitoolbox_onda6_dialogs.c */
id h6dlg_new_text(h6_R f, id text, int editable);

enum { H6N_CantFindNibFile = -10960, H6N_ObjectNotOfRequestedType = -10961, H6N_CantFindObject = -10962 };

/* ================================================================ XML mínimo */
typedef struct h6n_node {
    char *name;
    char **attr;                  /* pares nome, valor */
    int nattr;
    char *text;                   /* texto direto, entidades já trocadas */
    struct h6n_node **kid;
    int nkid, capkid;
    struct h6n_node *parent;
} h6n_node;

static void node_free(h6n_node *n) {
    if (!n) return;
    for (int i = 0; i < n->nkid; i++) node_free(n->kid[i]);
    for (int i = 0; i < 2 * n->nattr; i++) free(n->attr[i]);
    free(n->attr); free(n->kid); free(n->name); free(n->text);
    free(n);
}
static char *dupn(const char *s, usize n) {
    char *d = malloc(n + 1);
    if (!d) return 0;
    memcpy(d, s, n); d[n] = 0;
    return d;
}
static int put_utf8(char *o, unsigned cp) {
    if (cp < 0x80) { o[0] = (char)cp; return 1; }
    if (cp < 0x800) { o[0] = (char)(0xC0 | (cp >> 6)); o[1] = (char)(0x80 | (cp & 0x3F)); return 2; }
    if (cp < 0x10000) { o[0] = (char)(0xE0 | (cp >> 12)); o[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); o[2] = (char)(0x80 | (cp & 0x3F)); return 3; }
    o[0] = (char)(0xF0 | (cp >> 18)); o[1] = (char)(0x80 | ((cp >> 12) & 0x3F)); o[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); o[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}
/* trecho com entidades → texto UTF-8 novo */
static char *unescape(const char *s, usize n) {
    char *o = malloc(n + 1), *w = o;
    if (!o) return 0;
    for (usize i = 0; i < n; i++) {
        if (s[i] != '&') { *w++ = s[i]; continue; }
        usize j = i + 1;
        while (j < n && j - i < 12 && s[j] != ';') j++;
        if (j >= n || s[j] != ';') { *w++ = s[i]; continue; }
        const char *e = s + i + 1;
        usize el = j - i - 1;
        if (el == 2 && !memcmp(e, "lt", 2)) *w++ = '<';
        else if (el == 2 && !memcmp(e, "gt", 2)) *w++ = '>';
        else if (el == 3 && !memcmp(e, "amp", 3)) *w++ = '&';
        else if (el == 4 && !memcmp(e, "quot", 4)) *w++ = '"';
        else if (el == 4 && !memcmp(e, "apos", 4)) *w++ = '\'';
        else if (el >= 2 && e[0] == '#') {
            unsigned cp = 0;
            int hex = e[1] == 'x' || e[1] == 'X';
            for (usize k = hex ? 2 : 1; k < el; k++) {
                char c = e[k];
                int d = c >= '0' && c <= '9' ? c - '0' : hex && c >= 'a' && c <= 'f' ? c - 'a' + 10 : hex && c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                if (d < 0) break;
                cp = cp * (hex ? 16 : 10) + (unsigned)d;
            }
            /* o UTF-8 nunca é maior que a entidade ("&#N;" tem 4+ bytes; acima de 0x7F, 6+) */
            if (cp && cp <= 0x10FFFF) w += put_utf8(w, cp);
        } else { memcpy(w, s + i, j - i + 1); w += j - i + 1; }
        i = j;
    }
    *w = 0;
    return o;
}
static int kid_add(h6n_node *p, h6n_node *k) {
    if (p->nkid == p->capkid) {
        int nc = p->capkid ? p->capkid * 2 : 4;
        h6n_node **nk = realloc(p->kid, (usize)nc * sizeof *nk);
        if (!nk) return 0;
        p->kid = nk; p->capkid = nc;
    }
    p->kid[p->nkid++] = k;
    k->parent = p;
    return 1;
}
static void text_add(h6n_node *n, const char *s, usize len) {
    usize i = 0;
    while (i < len && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) i++;
    if (i == len && !n->text) return;   /* só espaço entre elementos */
    char *t = unescape(s, len);
    if (!t) return;
    if (!n->text) { n->text = t; return; }
    usize a = strlen(n->text), b = strlen(t);
    char *m = realloc(n->text, a + b + 1);
    if (m) { memcpy(m + a, t, b + 1); n->text = m; }
    free(t);
}
static int is_name_ch(char c) { return c && c != ' ' && c != '\t' && c != '\n' && c != '\r' && c != '>' && c != '/' && c != '='; }
static h6n_node *xml_parse(const char *s, usize n) {
    h6n_node *doc = calloc(1, sizeof *doc), *cur = doc;
    if (!doc) return 0;
    usize i = 0;
    while (i < n) {
        if (s[i] != '<') {
            usize j = i;
            while (j < n && s[j] != '<') j++;
            text_add(cur, s + i, j - i);
            i = j;
            continue;
        }
        if (i + 4 <= n && !memcmp(s + i, "<!--", 4)) {
            usize j = i + 4;
            while (j + 3 <= n && memcmp(s + j, "-->", 3)) j++;
            i = j + 3;
            continue;
        }
        if (i + 9 <= n && !memcmp(s + i, "<![CDATA[", 9)) {
            usize j = i + 9;
            while (j + 3 <= n && memcmp(s + j, "]]>", 3)) j++;
            char *t = dupn(s + i + 9, (j < n ? j : n) - (i + 9));
            if (t) {
                if (!cur->text) cur->text = t;
                else { usize a = strlen(cur->text), b = strlen(t); char *m = realloc(cur->text, a + b + 1); if (m) { memcpy(m + a, t, b + 1); cur->text = m; } free(t); }
            }
            i = j + 3;
            continue;
        }
        if (s[i + 1] == '?' || s[i + 1] == '!') {   /* <?xml ...?> e <!DOCTYPE ...> */
            usize j = i + 2;
            while (j < n && s[j] != '>') j++;
            i = j + 1;
            continue;
        }
        if (s[i + 1] == '/') {    /* fecha o elemento atual */
            usize j = i + 2;
            while (j < n && s[j] != '>') j++;
            if (cur->parent) cur = cur->parent;
            i = j + 1;
            continue;
        }
        usize j = i + 1;
        while (j < n && is_name_ch(s[j])) j++;
        h6n_node *e = calloc(1, sizeof *e);
        if (!e || !kid_add(cur, e)) { free(e); break; }
        e->name = dupn(s + i + 1, j - i - 1);
        int self_close = 0;
        for (;;) {
            while (j < n && (s[j] == ' ' || s[j] == '\t' || s[j] == '\n' || s[j] == '\r')) j++;
            if (j >= n) break;
            if (s[j] == '/') { self_close = 1; j++; continue; }
            if (s[j] == '>') { j++; break; }
            usize a = j;
            while (j < n && is_name_ch(s[j])) j++;
            usize an = j - a;
            while (j < n && s[j] != '=' && s[j] != '>' && s[j] != '/') j++;
            if (j >= n || s[j] != '=') { if (an == 0) j++; continue; }
            j++;
            while (j < n && (s[j] == ' ' || s[j] == '\n' || s[j] == '\t' || s[j] == '\r')) j++;
            char q = j < n ? s[j] : 0;
            if (q != '"' && q != '\'') continue;
            usize v = ++j;
            while (j < n && s[j] != q) j++;
            char **na = realloc(e->attr, (usize)(e->nattr + 1) * 2 * sizeof *na);
            if (na) {
                e->attr = na;
                na[2 * e->nattr] = dupn(s + a, an);
                na[2 * e->nattr + 1] = unescape(s + v, j - v);
                e->nattr++;
            }
            if (j < n) j++;
        }
        if (!self_close) cur = e;
        i = j;
    }
    return doc;
}
static const char *attr(const h6n_node *n, const char *k) {
    for (int i = 0; n && i < n->nattr; i++) if (n->attr[2 * i] && !strcmp(n->attr[2 * i], k)) return n->attr[2 * i + 1];
    return 0;
}
static int is(const h6n_node *n, const char *name) { return n && n->name && !strcmp(n->name, name); }

/* ================================================================ referência do nib */
typedef struct {
    u32 magic;                    /* 'nibr' */
    h6n_node *doc, *top;          /* top = o <object class="NSIBObjectData"> */
} h6n_ref;
#define H6N_MAGIC 0x6e696272u

static h6n_ref *ref_ok(void *r) { h6n_ref *n = r; return n && n->magic == H6N_MAGIC ? n : 0; }

static char *read_file(const char *path, usize *len) {
    int fd = open(path, 0);
    if (fd < 0) return 0;
    usize cap = 16384, n = 0;
    char *b = malloc(cap + 1);
    while (b) {
        if (n == cap) {
            char *nb = realloc(b, cap * 2 + 1);
            if (!nb) { free(b); b = 0; break; }
            b = nb; cap *= 2;
        }
        ssize_t k = read(fd, b + n, cap - n);
        if (k <= 0) break;
        n += (usize)k;
    }
    close(fd);
    if (!b) return 0;
    b[n] = 0;
    *len = n;
    return b;
}
static h6n_node *find_top(h6n_node *doc) {
    for (int i = 0; doc && i < doc->nkid; i++) if (is(doc->kid[i], "object")) return doc->kid[i];
    return 0;
}
static OSStatus nib_open(id bundle, id name, void **out) {
    if (!name || !out) return paramErr;
    *out = 0;
    if (!bundle) return H6N_CantFindNibFile;
    id path = MSG(id, bundle, "pathForResource:ofType:", name, cx_str("nib"));
    if (!path) return H6N_CantFindNibFile;
    /* o .nib do Carbon é um pacote com objects.xib (data.dependency e info.nib ao lado); um nib "achatado" num
     * arquivo só é lido como está */
    usize len = 0;
    char *xml = read_file(cx_cstr(MSG(id, path, "stringByAppendingPathComponent:", cx_str("objects.xib"))), &len);
    if (!xml) xml = read_file(cx_cstr(path), &len);
    if (!xml) return H6N_CantFindNibFile;
    h6n_node *doc = xml_parse(xml, len);
    free(xml);
    h6n_node *top = find_top(doc);
    if (!top) { node_free(doc); return H6N_CantFindNibFile; }   /* não é um nib do Carbon (o de Cocoa é binário) */
    h6n_ref *r = calloc(1, sizeof *r);
    if (!r) { node_free(doc); return h6_memFullErr; }
    r->magic = H6N_MAGIC; r->doc = doc; r->top = top;
    *out = r;
    return noErr;
}
OSStatus CreateNibReferenceWithCFBundle(id inBundle, id inNibName, void **outNibRef) { return nib_open(inBundle, inNibName, outNibRef); }
OSStatus CreateNibReference(id inNibName, void **outNibRef) {
    return nib_open(MSG0(id, (id)h6_cls("NSBundle"), "mainBundle"), inNibName, outNibRef);
}
void DisposeNibReference(void *inNibRef) {
    h6n_ref *r = ref_ok(inNibRef);
    if (!r) return;
    r->magic = 0;
    node_free(r->doc);
    free(r);
}

/* ---- busca */
static h6n_node *by_id(h6n_node *n, const char *idv) {
    if (!n) return 0;
    if (is(n, "object")) { const char *v = attr(n, "id"); if (v && !strcmp(v, idv)) return n; }
    for (int i = 0; i < n->nkid; i++) { h6n_node *r = by_id(n->kid[i], idv); if (r) return r; }
    return 0;
}
static h6n_node *deref(h6n_ref *r, h6n_node *n) {
    if (is(n, "reference")) { const char *v = attr(n, "idRef"); return v ? by_id(r->top, v) : 0; }
    return n;
}
static h6n_node *lookup(h6n_ref *r, const char *name) {
    for (int i = 0; i < r->top->nkid; i++) {
        h6n_node *d = r->top->kid[i];
        if (!is(d, "dictionary")) continue;
        const char *dn = attr(d, "name");
        if (dn && strcmp(dn, "nameTable")) continue;
        for (int k = 0; k + 1 < d->nkid; k += 2)
            if (is(d->kid[k], "string") && d->kid[k]->text && !strcmp(d->kid[k]->text, name)) return deref(r, d->kid[k + 1]);
    }
    return 0;
}
/* propriedade <tipo name="k">valor</tipo> de um objeto */
static h6n_node *prop(const h6n_node *o, const char *k) {
    for (int i = 0; o && i < o->nkid; i++) { const char *v = attr(o->kid[i], "name"); if (v && !strcmp(v, k)) return o->kid[i]; }
    return 0;
}
static const char *pstr(const h6n_node *o, const char *k) { h6n_node *p = prop(o, k); return p ? (p->text ? p->text : "") : 0; }
static long pint(const h6n_node *o, const char *k, long def) { const char *s = pstr(o, k); return s && *s ? strtol(s, 0, 0) : def; }
static int pbool(const h6n_node *o, const char *k, int def) {
    const char *s = pstr(o, k);
    if (!s) return def;
    return s[0] == 'T' || s[0] == 't' || s[0] == 'Y' || s[0] == 'y' || s[0] == '1';
}
static u32 postype(const h6n_node *o, const char *k) {
    const char *s = pstr(o, k);
    if (!s || !*s) return 0;
    u32 v = 0;
    int n = 0;
    for (; n < 4 && s[n]; n++) v = (v << 8) | (u8)s[n];
    for (; n < 4; n++) v = (v << 8) | ' ';   /* o IB grava 'ok  ' sem os espaços do fim às vezes */
    return v;
}
static const char *pclass(const h6n_node *o) { return attr(o, "class"); }
/* "top left bottom right" */
static int prect(const h6n_node *o, const char *k, h6_Rect *out) {
    const char *s = pstr(o, k);
    if (!s) return 0;
    long v[4];
    char *e = (char *)s;
    for (int i = 0; i < 4; i++) { v[i] = strtol(e, &e, 10); }
    out->top = (i16)v[0]; out->left = (i16)v[1]; out->bottom = (i16)v[2]; out->right = (i16)v[3];
    return 1;
}
static id nsstr(const char *s) { return cx_str(s ? s : ""); }

/* ================================================================ controles */
static void build_views(h6n_ref *r, id parent, h6n_node *list);
static void tag_view(id v, const h6n_node *o) {
    h6_rec *rec = h6_get(v, H6_K_VIEW);
    if (rec) {
        u32 cmd = postype(o, "command");
        if (cmd) rec->cmd = cmd;
        u32 sig = postype(o, "controlSignature");
        if (sig || prop(o, "controlID")) { rec->id_sig = sig; rec->id_num = (i32)pint(o, "controlID", 0); }
    }
    if (pbool(o, "hidden", 0)) MSG(void, v, "setHidden:", (BOOL)YES);
    int off = pbool(o, "disabled", 0) || !pbool(o, "enabled", 1);
    if (off) {
        if (cx_responds(object_getClass(v), sel_registerName("setEnabled:"))) MSG(void, v, "setEnabled:", (BOOL)NO);
        h6_view *vi = h6_viewinfo(v);
        if (vi) vi->disabled = 1;
    }
}
static id make_control(h6n_ref *r, h6n_node *o, h6_R f) {
    const char *cls = pclass(o);
    const char *title = pstr(o, "title");
    id v = 0;
    if (!cls) cls = "";
    if (!strcmp(cls, "IBCarbonButton") || !strcmp(cls, "IBCarbonBevelButton") || !strcmp(cls, "IBCarbonRoundButton")) {
        v = h6dlg_new_button(f, nsstr(title), 0);
    } else if (!strcmp(cls, "IBCarbonCheckBox") || !strcmp(cls, "IBCarbonRadioButton")) {
        v = h6dlg_new_button(f, nsstr(title), cls[9] == 'C' ? 3 : 4);
        long val = pint(o, "initialValue", pint(o, "value", 0));
        if (v && val) MSG(void, v, "setState:", (i64)val);
    } else if (!strcmp(cls, "IBCarbonStaticText")) {
        v = h6dlg_new_text(f, nsstr(title), 0);
    } else if (!strcmp(cls, "IBCarbonEditText")) {
        v = h6dlg_new_text(f, nsstr(title), 1);
    } else if (!strcmp(cls, "IBCarbonGroupBox")) {
        v = MSG(id, MSG0(id, (id)h6_cls("NSBox"), "alloc"), "initWithFrame:", f);
        if (v) MSG(void, v, "setTitle:", nsstr(title));
    } else {
        /* painéis, separadores, abas e o resto: a vista do Carbon (os filhos vão dentro dela) */
        v = h6_hiview_new(f);
        h6_view *vi = v ? h6_viewinfo(v) : 0;
        if (vi) {
            if (prop(o, "initialValue") || prop(o, "value")) vi->value = (i32)pint(o, "initialValue", pint(o, "value", 0));
            if (prop(o, "minimumValue") || prop(o, "maximumValue")) {
                vi->min = (i32)pint(o, "minimumValue", 0); vi->max = (i32)pint(o, "maximumValue", 0); vi->has_minmax = 1;
            }
            if (title) { if (vi->title) objc_release(vi->title); vi->title = h6_str(title); }
        }
    }
    if (!v) return 0;
    tag_view(v, o);
    h6n_node *subs = prop(o, "subviews");
    if (subs) build_views(r, v, subs);
    return v;
}
static void build_views(h6n_ref *r, id parent, h6n_node *list) {
    for (int i = 0; list && i < list->nkid; i++) {
        h6n_node *o = deref(r, list->kid[i]);
        if (!is(o, "object")) continue;
        h6_Rect q = {0, 0, 0, 0};
        prect(o, "bounds", &q);
        h6_R f = h6_from_qd(&q);
        id v = make_control(r, o, f);
        if (!v) continue;
        MSG(void, parent, "addSubview:", v);
        h6_view_set_frame(v, f);  /* relativo à vista-mãe, origem em cima (converte se a mãe não é invertida) */
    }
}

/* ================================================================ janelas */
/* atributos pelas booleanas do IB quando o nib não traz windowAttributes */
static u32 attrs_from_bools(const h6n_node *o) {
    static const struct { const char *k; u32 bit; } t[] = {
        {"hasCloseBox", 1u << 0}, {"hasHorizontalZoom", 1u << 1}, {"hasVerticalZoom", 1u << 2},
        {"hasCollapseBox", 1u << 3}, {"isResizable", 1u << 4}, {"hasSideTitlebar", 1u << 5},
        {"hasToolbarButton", 1u << 6}, {"isMetal", 1u << 8}, {"hasNoTitleBar", 1u << 9},
        {"doesNotCycle", 1u << 15}, {"noActivates", 1u << 17}, {"compositing", 1u << 19},
        {"hasShadow", 0}, {"hideOnSuspend", 1u << 24}, {"standardHandler", 1u << 25},
        {"inWindowMenu", 1u << 27}, {"liveResize", 1u << 28},
    };
    u32 a = 0;
    for (usize i = 0; i < sizeof t / sizeof t[0]; i++) if (t[i].bit && pbool(o, t[i].k, 0)) a |= t[i].bit;
    if (prop(o, "hasShadow") && !pbool(o, "hasShadow", 1)) a |= 1u << 21;   /* kWindowNoShadowAttribute */
    return a;
}
static u64 style_for(u32 wclass, u32 a) {
    int titled = !(a & (1u << 9)) && wclass != 1 /* alerta */ && wclass != 3 /* modal */ && wclass != 13 /* plain */ &&
                 wclass != 14 /* overlay */ && wclass != 18 /* simple */ && wclass != 10 /* help */;
    u64 s = titled ? 1 : 0;
    if (titled && (a & (1u << 0))) s |= 2;
    if (titled && (a & (1u << 3))) s |= 4;
    if (a & (1u << 4)) s |= 8;
    if (wclass == 8 || wclass == 5) s |= 1u << 4;   /* utilitária/flutuante: NSWindowStyleMaskUtilityWindow */
    return s;
}
static void place_on_screen(id w, long method, h6_R g) {
    if (method <= 0) return;      /* kWindowDefaultPosition / sem posição: vale o windowRect */
    double sh = h6_screen_h(), sw = 0;
    h6_R scr = h6_ns_frame(MSG0(id, (id)h6_cls("NSScreen"), "mainScreen"));
    sw = scr.w > 0 ? scr.w : 1440;
    g.x = (sw - g.w) / 2;
    int center = method == 1 || method == 2 || method == 3;
    g.y = 24 + ((sh - 24) - g.h) / (center ? 2 : 3);
    h6_R c = h6_cocoa_from_global(g);
    h6_R f = ((h6_R (*)(id, SEL, h6_R))objc_msgSend_stret)(w, sel_registerName("frameRectForContentRect:"), c);
    ((void (*)(id, SEL, h6_R, BOOL))objc_msgSend)(w, sel_registerName("setFrame:display:"), f, (BOOL)YES);
}
static id make_window(h6n_ref *r, h6n_node *o) {
    h6_Rect q = {44, 50, 344, 450};
    prect(o, "windowRect", &q);
    h6_R g = h6_from_qd(&q);
    u32 wclass = (u32)pint(o, "windowClass", pint(o, "carbonWindowClass", 6));
    u32 a = prop(o, "windowAttributes") ? (u32)pint(o, "windowAttributes", 0) : attrs_from_bools(o);
    h6_R c = h6_cocoa_from_global(g);
    id w = MSG(id, MSG0(id, (id)h6_cls("NSWindow"), "alloc"), "initWithContentRect:styleMask:backing:defer:",
               c, style_for(wclass, a), (u64)2, (BOOL)NO);
    if (!w) return 0;
    MSG(void, w, "setReleasedWhenClosed:", (BOOL)NO);
    const char *title = pstr(o, "title");
    if (title) MSG(void, w, "setTitle:", nsstr(title));
    if (wclass == 5 || wclass == 8) MSG(void, w, "setLevel:", (i64)3);   /* kFloatingWindowClass/Utility: NSFloatingWindowLevel */
    h6_R cr = {0, 0, g.w, g.h};
    id root = h6_hiview_new(cr);
    if (root) MSG(void, w, "setContentView:", root);
    h6_win *wi = h6_wininfo(w);
    h6_rec *wr = h6_find(w);
    if (wi) { wi->wclass = wclass; wi->attrs = a; wi->root = root; }
    if (wr) { wr->wclass = wclass; wr->attrs = a; }
    h6n_node *rc = deref(r, prop(o, "rootControl"));
    if (root && rc) {
        h6n_node *subs = prop(rc, "subviews");
        if (subs) build_views(r, root, subs);
        tag_view(root, rc);
    }
    place_on_screen(w, pint(o, "windowPosition", 0), g);
    return w;
}
OSStatus CreateWindowFromNib(void *inNibRef, id inName, void **outWindow) {
    h6n_ref *r = ref_ok(inNibRef);
    if (!r || !inName || !outWindow) return paramErr;
    *outWindow = 0;
    h6n_node *o = lookup(r, cx_cstr(inName));
    if (!o) return H6N_CantFindObject;
    const char *cls = pclass(o);
    if (!cls || strcmp(cls, "IBCarbonWindow")) return H6N_ObjectNotOfRequestedType;
    id w = make_window(r, o);
    if (!w) return h6_memFullErr;
    *outWindow = w;               /* criada escondida, como no Carbon (ShowWindow mostra) */
    return noErr;
}

/* ================================================================ menus */
static cx_class_t *g_mtcls;
static id g_mt;
static void mt_item(id self, SEL c, id item) {
    (void)self; (void)c;
    if (!item) return;
    id menu = MSG0(id, item, "menu");
    h6_rec *ir = h6_find(item);
    h6_HICommand cmd;
    memset(&cmd, 0, sizeof cmd);
    cmd.attributes = H6_kHICommandFromMenu;
    cmd.commandID = ir ? ir->cmd : (u32)MSG0(i64, item, "tag");
    cmd.menu.menuRef = menu;
    cmd.menu.menuItemIndex = menu ? (u16)(MSG(i64, menu, "indexOfItem:", item) + 1) : 0;
    h6_process_command(menu, &cmd);
}
static id menu_target(void) {
    if (!g_mt) {
        cx_class_t *ns = h6_cls("NSObject");
        if (!ns) return 0;
        g_mtcls = cx_define_class(calloc(1, sizeof(cx_class_t)), calloc(1, sizeof(cx_class_t)), "_CXH6NibMenuTarget", ns, 0);
        if (!g_mtcls) return 0;
        cx_add_method(g_mtcls, "h6MenuItem:", (void *)mt_item);
        g_mt = MSG0(id, MSG0(id, (id)g_mtcls, "alloc"), "init");
    }
    return g_mt;
}
static id make_menu(h6n_ref *r, h6n_node *o, int depth) {
    if (depth > 16) return 0;
    id m = MSG(id, MSG0(id, (id)h6_cls("NSMenu"), "alloc"), "initWithTitle:", nsstr(pstr(o, "title")));
    if (!m) return 0;
    MSG(void, m, "setAutoenablesItems:", (BOOL)NO);   /* o Carbon habilita item a item (EnableMenuItem) */
    h6_get(m, H6_K_MENU);
    h6n_node *items = prop(o, "items");
    for (int i = 0; items && i < items->nkid; i++) {
        h6n_node *it = deref(r, items->kid[i]);
        if (!is(it, "object")) continue;
        id mi;
        if (pbool(it, "separator", 0) || pbool(it, "isSeparator", 0)) {
            mi = MSG0(id, (id)h6_cls("NSMenuItem"), "separatorItem");
            if (mi) MSG(void, m, "addItem:", mi);
            continue;
        }
        const char *key = pstr(it, "keyEquivalent");
        char kb[8] = {0};
        if (key) { usize kl = strlen(key); if (kl > 7) kl = 7; for (usize k = 0; k < kl; k++) kb[k] = (key[k] >= 'A' && key[k] <= 'Z') ? (char)(key[k] + 32) : key[k]; }
        mi = MSG(id, MSG0(id, (id)h6_cls("NSMenuItem"), "alloc"), "initWithTitle:action:keyEquivalent:",
                 nsstr(pstr(it, "title")), sel_registerName("h6MenuItem:"), nsstr(kb));
        if (!mi) continue;
        MSG(void, mi, "setTarget:", menu_target());
        if (key && *key) {
            /* a máscara do IB Carbon é a do NSEvent (comando = 1<<20, o padrão quando ausente); maiúscula = Shift */
            u64 mask = (u64)pint(it, "keyEquivalentModifier", 1L << 20);
            if (key[0] >= 'A' && key[0] <= 'Z') mask |= 1u << 17;
            MSG(void, mi, "setKeyEquivalentModifierMask:", mask);
        }
        u32 cmd = postype(it, "command");
        if (cmd) {
            h6_rec *ir = h6_get(mi, H6_K_OTHER);
            if (ir) ir->cmd = cmd;
            MSG(void, mi, "setTag:", (i64)cmd);
        }
        if (pbool(it, "disabled", 0)) MSG(void, mi, "setEnabled:", (BOOL)NO);
        if (pbool(it, "hidden", 0)) MSG(void, mi, "setHidden:", (BOOL)YES);
        if (pbool(it, "isAlternate", 0) || pbool(it, "alternate", 0)) MSG(void, mi, "setAlternate:", (BOOL)YES);
        h6n_node *sub = deref(r, prop(it, "submenu"));
        if (is(sub, "object")) {
            id sm = make_menu(r, sub, depth + 1);
            if (sm) MSG(void, mi, "setSubmenu:", sm);
        }
        MSG(void, m, "addItem:", mi);
    }
    return m;
}
OSStatus CreateMenuFromNib(void *inNibRef, id inName, void **outMenuRef) {
    h6n_ref *r = ref_ok(inNibRef);
    if (!r || !inName || !outMenuRef) return paramErr;
    *outMenuRef = 0;
    h6n_node *o = lookup(r, cx_cstr(inName));
    if (!o) return H6N_CantFindObject;
    const char *cls = pclass(o);
    if (!cls || strcmp(cls, "IBCarbonMenu")) return H6N_ObjectNotOfRequestedType;
    id m = make_menu(r, o, 0);
    if (!m) return h6_memFullErr;
    *outMenuRef = m;
    return noErr;
}
/* o menu de janelas é o submenu marcado com name="_NSWindowsMenu" (o da maçã, "_NSAppleMenu", é o primeiro) */
static void special_menus(h6n_ref *r, h6n_node *o, id menu) {
    h6n_node *items = prop(o, "items");
    i64 idx = 0;
    for (int i = 0; items && i < items->nkid; i++) {
        h6n_node *it = deref(r, items->kid[i]);
        if (!is(it, "object")) continue;
        h6n_node *sub = deref(r, prop(it, "submenu"));
        const char *nm = sub ? pstr(sub, "name") : 0;
        id mi = MSG(id, menu, "itemAtIndex:", idx);
        id sm = mi ? MSG0(id, mi, "submenu") : 0;
        if (nm && sm) {
            if (!strcmp(nm, "_NSWindowsMenu")) MSG(void, NSApp, "setWindowsMenu:", sm);
            else if (!strcmp(nm, "_NSServicesMenu")) MSG(void, NSApp, "setServicesMenu:", sm);
            else if (!strcmp(nm, "_NSHelpMenu")) MSG(void, NSApp, "setHelpMenu:", sm);
        }
        idx++;
    }
}
OSStatus SetMenuBarFromNib(void *inNibRef, id inName) {
    h6n_ref *r = ref_ok(inNibRef);
    if (!r || !inName) return paramErr;
    h6n_node *o = lookup(r, cx_cstr(inName));
    if (!o) return H6N_CantFindObject;
    const char *cls = pclass(o);
    if (!cls || strcmp(cls, "IBCarbonMenu")) return H6N_ObjectNotOfRequestedType;
    id m = make_menu(r, o, 0);
    if (!m) return h6_memFullErr;
    MSG(void, NSApp, "setMainMenu:", m);
    special_menus(r, o, m);
    return noErr;
}
