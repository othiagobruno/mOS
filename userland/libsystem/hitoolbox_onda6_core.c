/*
 * mOS libSystem — HIToolbox (onda 6): núcleo comum (hitoolbox_onda6.h).
 *   Tabela de registros por endereço do HIObjectRef, propriedades, contagem dos objetos só do Carbon, cadeia de
 *   construtores das classes do HIObject, conversões de coordenadas e de strings.
 */
#include "hitoolbox_onda6.h"
#include "../../kernel/include/compat_gui.h"

/* ================================================================ tabela de registros */
typedef struct { const void *k; h6_rec *v; } h6_slot;
static h6_slot *g_tab;
static usize g_cap, g_used, g_dead;
#define H6_DEAD ((h6_rec *)1)
/* o CFRetain/CFRelease de qualquer thread consulta a tabela (h6_cf_retain/h6_cf_release): trava curta em volta dela */
static volatile int g_trava;
static void trava(void) { while (__atomic_exchange_n(&g_trava, 1, __ATOMIC_ACQUIRE)) {}; }
static void destrava(void) { __atomic_store_n(&g_trava, 0, __ATOMIC_RELEASE); }

static usize hkey(const void *k, usize cap) {
    u64 x = (u64)k;
    x ^= x >> 33; x *= 0xff51afd7ed558ccdULL; x ^= x >> 33;
    return (usize)(x & (cap - 1));
}
static int grow(void) {
    usize nc = g_cap ? g_cap * 2 : 256;
    h6_slot *n = calloc(nc, sizeof *n);
    if (!n) return -1;
    for (usize i = 0; i < g_cap; i++) {
        if (!g_tab[i].v || g_tab[i].v == H6_DEAD) continue;
        usize j = hkey(g_tab[i].k, nc);
        while (n[j].v) j = (j + 1) & (nc - 1);
        n[j] = g_tab[i];
    }
    free(g_tab);
    g_tab = n; g_cap = nc; g_dead = 0;
    return 0;
}
static h6_rec *find_sem_trava(const void *ref) {
    if (!ref || !g_cap) return 0;
    for (usize j = hkey(ref, g_cap), n = 0; n < g_cap; j = (j + 1) & (g_cap - 1), n++) {
        if (!g_tab[j].v) return 0;
        if (g_tab[j].v != H6_DEAD && g_tab[j].k == ref) return g_tab[j].v;
    }
    return 0;
}
h6_rec *h6_find(const void *ref) {
    if (!ref || !g_cap) return 0;
    trava();
    h6_rec *r = find_sem_trava(ref);
    destrava();
    return r;
}
static int put_sem_trava(const void *ref, h6_rec *r) {
    if ((g_used + g_dead + 1) * 4 >= g_cap * 3 && grow()) return -1;
    usize j = hkey(ref, g_cap);
    while (g_tab[j].v && g_tab[j].v != H6_DEAD) j = (j + 1) & (g_cap - 1);
    if (g_tab[j].v == H6_DEAD) g_dead--;
    g_tab[j].k = ref; g_tab[j].v = r;
    g_used++;
    return 0;
}
static void del_sem_trava(const void *ref) {
    if (!ref || !g_cap) return;
    for (usize j = hkey(ref, g_cap), n = 0; n < g_cap; j = (j + 1) & (g_cap - 1), n++) {
        if (!g_tab[j].v) return;
        if (g_tab[j].v != H6_DEAD && g_tab[j].k == ref) { g_tab[j].v = H6_DEAD; g_tab[j].k = 0; g_used--; g_dead++; return; }
    }
}
static int put(const void *ref, h6_rec *r) { trava(); int e = put_sem_trava(ref, r); destrava(); return e; }
static void del(const void *ref) { if (!ref || !g_cap) return; trava(); del_sem_trava(ref); destrava(); }

void h6_each(int kind, h6_each_fn fn, void *ctx) {
    for (usize i = 0; i < g_cap; i++) {
        h6_rec *r = g_tab[i].v;
        if (!r || r == H6_DEAD || (kind >= 0 && r->kind != kind)) continue;
        if (fn(r, ctx)) return;
    }
}

/* ================================================================ tipos do AppKit */
cx_class_t *h6_cls(const char *n) { return cx_class_named(n); }
int h6_is_kind_of(const void *o, const char *cls) {
    cx_class_t *k = cx_class_named(cls);
    if (!o || !k) return 0;
    h6_rec *r = h6_find(o);
    if (r && r->pure) return 0;
    return cx_is_subclass(object_getClass((id)o), k);
}
int h6_is_window(const void *o) { return h6_is_kind_of(o, "NSWindow"); }
int h6_is_view(const void *o) { return h6_is_kind_of(o, "NSView"); }
int h6_is_menu(const void *o) { return h6_is_kind_of(o, "NSMenu"); }
int h6_is_pure(const void *ref) { h6_rec *r = h6_find(ref); return r && r->pure; }

void *h6_window_of_view(void *view) { return h6_is_view(view) ? (void *)MSG0(id, (id)view, "window") : 0; }

/* pai do alvo: janela → aplicação; vista → supervista, senão a janela; menu → aplicação */
static void refresh_parent(h6_rec *r) {
    if (r->pure) return;
    if (r->kind == H6_K_WIN || r->kind == H6_K_MENU) { r->tgt.parent = GetApplicationEventTarget(); return; }
    if (r->kind == H6_K_VIEW) {
        id sup = MSG0(id, (id)r->key, "superview");
        if (sup) { h6_rec *p = h6_get(sup, H6_K_VIEW); r->tgt.parent = p ? &p->tgt : 0; return; }
        id w = MSG0(id, (id)r->key, "window");
        if (w) { h6_rec *p = h6_get(w, H6_K_WIN); r->tgt.parent = p ? &p->tgt : 0; return; }
        r->tgt.parent = 0;
    }
}

h6_rec *h6_get(void *ref, int kind) {
    if (!ref) return 0;
    h6_rec *r = h6_find(ref);
    if (!r) {
        r = calloc(1, sizeof *r);
        if (!r) return 0;
        r->magic = H6_MAGIC; r->pure = H6_AK; r->kind = (u8)kind; r->key = ref; r->refs = 1;
        if (put(ref, r)) { free(r); return 0; }
    }
    if (!r->pure && r->kind == H6_K_OBJ && kind != H6_K_OBJ) r->kind = (u8)kind;   /* visto antes só como HIObject */
    if (!r->pure) refresh_parent(r);
    return r;
}
h6_rec *h6_new_pure(int kind, usize extra) {
    h6_rec *r = calloc(1, sizeof *r);
    if (!r) return 0;
    r->magic = H6_MAGIC; r->pure = H6_PURE; r->kind = (u8)kind; r->key = r; r->refs = 1;
    if (extra) {
        r->ext = calloc(1, extra);
        if (!r->ext) { free(r); return 0; }
    }
    if (put(r, r)) { free(r->ext); free(r); return 0; }
    return r;
}
static void free_props(h6_rec *r) {
    for (h6_prop *p = r->props, *n; p; p = n) { n = p->next; free(p); }
    r->props = 0;
}
void h6_forget(const void *ref) {
    h6_rec *r = h6_find(ref);
    if (!r) return;
    del(ref);
    for (int i = 0; i < r->nhandlers; i++) if (r->handlers[i]) RemoveEventHandler(r->handlers[i]);
    free(r->handlers);
    free(r->inst);
    free_props(r);
    for (h6_deleg *d = r->dlist, *n; d; d = n) { n = d->next; free(d); }
    if (r->ext && r->ext_free) r->ext_free(r->ext);
    else free(r->ext);
    if (r->cls) r->cls->instances--;
    free(r);
}
void *h6_retain(void *ref) {
    if (!ref) return 0;
    h6_rec *r = h6_find(ref);
    if (r && r->pure) { r->refs++; return ref; }
    return objc_retain((id)ref);
}
void h6_release(void *ref) {
    if (!ref) return;
    h6_rec *r = h6_find(ref);
    if (r && r->pure) {
        if (--r->refs > 0) return;
        if (r->cls) h6_send_simple(ref, H6_kEventClassHIObject, 3 /* kEventHIObjectDestruct */);
        h6_forget(ref);
        return;
    }
    objc_release((id)ref);
}

/* CFRetain/CFRelease (darwin.c) num objeto que só existe no Carbon (HIObject, toolbar, grupo de janelas, sem isa): a
 * contagem é a do registro, como no CF. Devolve 0 quando o objeto não é desses (o chamador segue com o objc). Sem
 * nenhum objeto do Carbon criado (g_cap == 0), não custa nada além do teste. */
void *h6_cf_retain(const void *ref) {
    if (!g_cap) return 0;
    h6_rec *r = h6_find(ref);
    if (!r || !r->pure) return 0;
    return h6_retain((void *)ref);
}
int h6_cf_release(const void *ref) {
    if (!g_cap) return 0;
    h6_rec *r = h6_find(ref);
    if (!r || !r->pure) return 0;
    h6_release((void *)ref);
    return 1;
}

/* ================================================================ propriedades */
static h6_prop **find_prop(h6_rec *r, u32 item, u32 creator, u32 tag) {
    for (h6_prop **pp = &r->props; *pp; pp = &(*pp)->next)
        if ((*pp)->item == item && (*pp)->creator == creator && (*pp)->tag == tag) return pp;
    return 0;
}
OSStatus h6_prop_set(h6_rec *r, u32 item, u32 creator, u32 tag, usize size, const void *data) {
    if (!r || (size && !data)) return paramErr;
    h6_prop **pp = find_prop(r, item, creator, tag);
    u32 attrs = 0;
    if (pp) { h6_prop *old = *pp; attrs = old->attrs; *pp = old->next; free(old); }
    h6_prop *p = malloc(sizeof *p + size);
    if (!p) return h6_memFullErr;
    p->creator = creator; p->tag = tag; p->item = item; p->attrs = attrs; p->size = size;
    if (size) memcpy(p->data, data, size);
    p->next = r->props; r->props = p;
    return noErr;
}
OSStatus h6_prop_get(h6_rec *r, u32 item, u32 creator, u32 tag, usize cap, usize *out_size, void *data, OSStatus notfound) {
    h6_prop **pp = r ? find_prop(r, item, creator, tag) : 0;
    if (!pp) return notfound;
    h6_prop *p = *pp;
    if (out_size) *out_size = p->size;
    if (data) {
        /* o Carbon falha com errDataSizeMismatch quando o buffer é menor que o valor */
        if (cap < p->size) return -30603 /* errDataSizeMismatch */;
        memcpy(data, p->data, p->size);
    }
    return noErr;
}
OSStatus h6_prop_size(h6_rec *r, u32 item, u32 creator, u32 tag, usize *out_size, OSStatus notfound) {
    h6_prop **pp = r ? find_prop(r, item, creator, tag) : 0;
    if (!pp) return notfound;
    if (out_size) *out_size = (*pp)->size;
    return noErr;
}
OSStatus h6_prop_remove(h6_rec *r, u32 item, u32 creator, u32 tag, OSStatus notfound) {
    h6_prop **pp = r ? find_prop(r, item, creator, tag) : 0;
    if (!pp) return notfound;
    h6_prop *p = *pp; *pp = p->next; free(p);
    return noErr;
}
OSStatus h6_prop_attrs(h6_rec *r, u32 item, u32 creator, u32 tag, u32 set, u32 clear, u32 *out, OSStatus notfound) {
    h6_prop **pp = r ? find_prop(r, item, creator, tag) : 0;
    if (!pp) return notfound;
    (*pp)->attrs = ((*pp)->attrs | set) & ~clear;
    if (out) *out = (*pp)->attrs;
    return noErr;
}
void h6_prop_shift_items(h6_rec *r, u32 from, int delta) {
    if (!r) return;
    for (h6_prop **pp = &r->props; *pp;) {
        h6_prop *p = *pp;
        if (p->item && p->item >= from) {
            if (delta < 0 && p->item < from + (u32)(-delta)) { *pp = p->next; free(p); continue; }   /* itens removidos */
            p->item = (u32)((int)p->item + delta);
        }
        pp = &p->next;
    }
}

/* ================================================================ HIObject: eventos */
static u32 direct_type(h6_rec *r) {
    if (!r) return H6_typeHIObjectRef;
    switch (r->kind) {
    case H6_K_WIN: return 0x77696e64u;    /* typeWindowRef 'wind' */
    case H6_K_VIEW: return 0x6374726cu;   /* typeControlRef 'ctrl' */
    case H6_K_MENU: return 0x6d656e75u;   /* typeMenuRef 'menu' */
    case H6_K_TOOLBAR: return 0x74626172u;   /* typeHIToolbarRef 'tbar' */
    case H6_K_TBITEM: return 0x74626974u;    /* typeHIToolbarItemRef 'tbit' */
    default: return H6_typeHIObjectRef;
    }
}
OSStatus h6_send_simple(void *ref, u32 cls, u32 kind) {
    h6_rec *r = h6_find(ref);
    if (!r) return paramErr;
    cc_event *e = cc_event_new(cls, kind, GetCurrentEventTime(), 0);
    if (!e) return h6_memFullErr;
    void *v = ref;
    cc_event_set(e, 0x2d2d2d2du /* '----' */, direct_type(r), sizeof v, &v);
    /* delegados de antes, o objeto, delegados de depois (HIObjectAddDelegate) */
    OSStatus rc = h6_eventNotHandledErr;
    for (h6_deleg *d = r->dlist; d && rc == h6_eventNotHandledErr; d = d->next) {
        h6_rec *dr = d->position != 2 /* kHIDelegateBefore e kHIDelegateAll */ ? h6_find(d->obj) : 0;
        if (dr) rc = SendEventToEventTargetWithOptions(e, &dr->tgt, 1 /* kEventTargetDontPropagate */);
    }
    if (rc == h6_eventNotHandledErr) rc = SendEventToEventTarget(e, &r->tgt);
    for (h6_deleg *d = r->dlist; d && rc == h6_eventNotHandledErr; d = d->next) {
        h6_rec *dr = d->position == 2 /* kHIDelegateAfter */ ? h6_find(d->obj) : 0;
        if (dr) rc = SendEventToEventTargetWithOptions(e, &dr->tgt, 1);
    }
    cc_event_release(e);
    return rc;
}

/* ================================================================ HIObject: classes registradas e construção */
static h6_class *g_classes;
h6_class *h6_class_find(id class_id) {
    if (!class_id) return 0;
    for (h6_class *c = g_classes; c; c = c->next)
        if (c->class_id == class_id || MSG(BOOL, c->class_id, "isEqualToString:", class_id)) return c;
    return 0;
}
/* para HIObjectRegisterSubclass (hitoolbox_onda6_obj.c) */
void h6_class_link(h6_class *c) { c->next = g_classes; g_classes = c; }
void h6_class_unlink(h6_class *c) {
    for (h6_class **pp = &g_classes; *pp; pp = &(*pp)->next) if (*pp == c) { *pp = c->next; return; }
}
OSStatus h6_construct(h6_rec *r, h6_class *cls, cc_event *init) {
    if (!r || !cls) return paramErr;
    h6_class *chain[32];
    int n = 0;
    for (h6_class *c = cls; c && n < 32; c = c->base) chain[n++] = c;
    r->inst = calloc((usize)n, sizeof(void *));
    r->handlers = calloc((usize)n, sizeof(void *));
    if (!r->inst || !r->handlers) return h6_memFullErr;
    r->ninst = n;
    r->cls = cls;
    cls->instances++;
    for (int i = n - 1; i >= 0; i--) {   /* da base para a subclasse: a subclasse fica por cima na pilha de tratadores */
        h6_class *c = chain[i];
        cc_event *e = cc_event_new(H6_kEventClassHIObject, 1 /* kEventHIObjectConstruct */, GetCurrentEventTime(), 0);
        if (!e) return h6_memFullErr;
        void *self = r->key;
        cc_event_set(e, H6_kEventParamHIObjectInstance, H6_typeHIObjectRef, sizeof self, &self);
        OSStatus rc = c->construct ? c->construct(0, e, c->construct_data) : noErr;
        void *inst = 0;
        cc_event_get(e, H6_kEventParamHIObjectInstance, H6_typeVoidPtr, 0, sizeof inst, 0, &inst);
        cc_event_release(e);
        if (rc != noErr && rc != h6_eventNotHandledErr) return rc;
        r->inst[n - 1 - i] = inst;
        if (c->construct) {
            void *h = 0;
            OSStatus ir = InstallEventHandler(&r->tgt, c->construct, c->nevents, c->events, inst, &h);
            if (ir) return ir;
            r->handlers[r->nhandlers++] = h;
        }
    }
    /* kEventHIObjectInitialize: o evento de quem criou (ou um vazio) */
    cc_event *ie = init ? cc_event_copy(init) : cc_event_new(H6_kEventClassHIObject, 2, GetCurrentEventTime(), 0);
    if (!ie) return h6_memFullErr;
    ie->cls = H6_kEventClassHIObject; ie->kind = 2 /* kEventHIObjectInitialize */;
    OSStatus rc = SendEventToEventTarget(ie, &r->tgt);
    cc_event_release(ie);
    return rc == h6_eventNotHandledErr ? noErr : rc;
}

/* ================================================================ coordenadas */
double h6_screen_h(void) { gui_wininfo_t i = {1440, 876, 0, 0}; SYS1(GUI_SCREEN, &i); return i.h + 24; }
h6_R h6_ns_frame(id o) { h6_R z = {0, 0, 0, 0}; return o ? ((h6_R (*)(id, SEL))objc_msgSend_stret)(o, sel_registerName("frame")) : z; }
h6_R h6_ns_bounds(id o) { h6_R z = {0, 0, 0, 0}; return o ? ((h6_R (*)(id, SEL))objc_msgSend_stret)(o, sel_registerName("bounds")) : z; }
h6_R h6_from_qd(const h6_Rect *r) {
    h6_R o = {0, 0, 0, 0};
    if (!r) return o;
    o.x = r->left; o.y = r->top; o.w = r->right - r->left; o.h = r->bottom - r->top;
    return o;
}
static i16 clamp16(double v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (i16)(v < 0 ? v - 0.5 : v + 0.5); }
h6_Rect h6_to_qd(h6_R r) {
    h6_Rect q;
    q.top = clamp16(r.y); q.left = clamp16(r.x); q.bottom = clamp16(r.y + r.h); q.right = clamp16(r.x + r.w);
    return q;
}
h6_R h6_global_from_cocoa(h6_R r) { r.y = h6_screen_h() - (r.y + r.h); return r; }
h6_R h6_cocoa_from_global(h6_R r) { r.y = h6_screen_h() - (r.y + r.h); return r; }

/* ================================================================ strings */
id h6_cfstr(id s) { return s ? MSG0(id, s, "copy") : 0; }   /* -copy já devolve retido */
id h6_str(const char *s) { return objc_retain(cx_str(s ? s : "")); }
id h6_pstr(const u8 *p) {
    if (!p) return h6_str("");
    char buf[512];
    int n = p[0], k = 0;
    for (int i = 1; i <= n && k < (int)sizeof buf - 3; i++) {
        u8 c = p[i];
        if (c < 0x80) buf[k++] = (char)c;
        else { buf[k++] = (char)(0xC0 | (c >> 6)); buf[k++] = (char)(0x80 | (c & 0x3F)); }   /* Latin-1 → UTF-8 */
    }
    buf[k] = 0;
    return h6_str(buf);
}
void h6_to_pstr(id s, u8 *out, int cap) {
    if (!out || cap < 1) return;
    out[0] = 0;
    const char *c = s ? cx_cstr(s) : 0;
    if (!c) return;
    int k = 0;
    for (const u8 *p = (const u8 *)c; *p && k < cap - 1 && k < 255; p++) {
        u8 ch = *p;
        if (ch < 0x80) out[++k] = ch;
        else if ((ch & 0xE0) == 0xC0 && p[1]) { u32 v = ((u32)(ch & 0x1F) << 6) | (p[1] & 0x3F); p++; out[++k] = v < 256 ? (u8)v : '?'; }
        else { while ((p[1] & 0xC0) == 0x80) p++; out[++k] = '?'; }
    }
    out[0] = (u8)k;
}

/* ================================================================ janelas */
static void win_free(void *p) {
    h6_win *w = p;
    if (w->alt_title) objc_release(w->alt_title);
    if (w->proxy_url) objc_release(w->proxy_url);
    free(w);
}
h6_win *h6_wininfo(void *window) {
    if (!h6_is_window(window)) return 0;
    h6_rec *r = h6_get(window, H6_K_WIN);
    if (!r) return 0;
    if (!r->ext) {
        h6_win *w = calloc(1, sizeof *w);
        if (!w) return 0;
        w->wclass = 6;                   /* kDocumentWindowClass */
        w->activation_scope = 2;         /* kWindowActivationScopeAll (modelo do documento) */
        w->scale = 1.0;
        w->kind = 8;                     /* userKind */
        w->hilited = 1;
        r->ext = w;
        r->ext_free = win_free;
    }
    return r->ext;
}

/* ================================================================ vistas */
static void view_free(void *p) {
    h6_view *v = p;
    if (v->title) objc_release(v->title);
    if (v->text) objc_release(v->text);
    if (v->more && v->more_free) v->more_free(v->more);
    free(v);
}
h6_view *h6_viewinfo(void *view) {
    if (!h6_is_view(view)) return 0;
    h6_rec *r = h6_get(view, H6_K_VIEW);
    if (!r) return 0;
    if (!r->ext) {
        h6_view *v = calloc(1, sizeof *v);
        if (!v) return 0;
        v->max = 1;              /* como o Carbon: controle novo vai de 0 a 1 se ninguém disser outra coisa */
        r->ext = v;
        r->ext_free = view_free;
    }
    return r->ext;
}
static int sup_flipped(id sup) { return sup && MSG0(BOOL, sup, "isFlipped"); }
h6_R h6_view_frame(void *view) {
    h6_R f = h6_ns_frame((id)view);
    id sup = view ? MSG0(id, (id)view, "superview") : 0;
    if (sup && !sup_flipped(sup)) { h6_R b = h6_ns_bounds(sup); f.y = b.h - (f.y + f.h); }
    return f;
}
void h6_view_set_frame(void *view, h6_R r) {
    if (!view) return;
    id sup = MSG0(id, (id)view, "superview");
    if (sup && !sup_flipped(sup)) { h6_R b = h6_ns_bounds(sup); r.y = b.h - (r.y + r.h); }
    MSG(void, (id)view, "setFrame:", r);
}

OSStatus h6_control_event(void *view, u32 kind, i16 part, u32 opts) {
    h6_rec *r = h6_get(view, H6_K_VIEW);
    if (!r) return paramErr;
    cc_event *e = cc_event_new(H6_kEventClassControl, kind, GetCurrentEventTime(), 0);
    if (!e) return h6_memFullErr;
    void *v = view;
    cc_event_set(e, H6_kEventParamDirectObject, H6_typeControlRef, sizeof v, &v);
    if (part >= 0) cc_event_set(e, H6_kEventParamControlPart, H6_typeControlPartCode, sizeof part, &part);
    OSStatus rc = SendEventToEventTargetWithOptions(e, &r->tgt, opts);
    cc_event_release(e);
    return rc;
}
OSStatus h6_process_command(void *target_ref, const h6_HICommand *cmd) {
    if (!cmd) return paramErr;
    void *t = GetApplicationEventTarget();
    if (target_ref) {
        h6_rec *r = h6_find(target_ref);
        if (!r) r = h6_get(target_ref, h6_is_window(target_ref) ? H6_K_WIN : h6_is_menu(target_ref) ? H6_K_MENU : H6_K_VIEW);
        if (r) t = &r->tgt;
    }
    cc_event *e = cc_event_new(H6_kEventClassCommand, 1 /* kEventCommandProcess */, GetCurrentEventTime(), 0);
    if (!e) return h6_memFullErr;
    cc_event_set(e, H6_kEventParamDirectObject, H6_typeHICommand, sizeof *cmd, cmd);
    u32 mods = 0;
    cc_event_set(e, H6_kEventParamKeyModifiers, H6_typeUInt32, sizeof mods, &mods);
    OSStatus rc = SendEventToEventTarget(e, t);
    cc_event_release(e);
    return rc;
}

/* _CXHIView: NSView invertido cujo desenho e clique são os eventos do Carbon da própria vista */
static cx_class_t *g_hiview;
static BOOL hv_flipped(id self, SEL c) { (void)self; (void)c; return YES; }
static void hv_draw(id self, SEL c, h6_R dirty) {
    (void)c; (void)dirty;
    h6_rec *r = h6_get(self, H6_K_VIEW);
    if (!r) return;
    id gc = MSG0(id, (id)h6_cls("NSGraphicsContext"), "currentContext");
    void *cg = gc ? MSG0(void *, gc, "CGContext") : 0;
    cc_event *e = cc_event_new(H6_kEventClassControl, 4 /* kEventControlDraw */, GetCurrentEventTime(), 0);
    if (!e) return;
    void *v = self;
    cc_event_set(e, H6_kEventParamDirectObject, H6_typeControlRef, sizeof v, &v);
    if (cg) cc_event_set(e, H6_kEventParamCGContextRef, H6_kEventParamCGContextRef, sizeof cg, &cg);
    SendEventToEventTargetWithOptions(e, &r->tgt, 1 /* kEventTargetDontPropagate */);
    cc_event_release(e);
}
static u32 carbon_mods_of(id ev) {
    u64 ns = ev ? MSG0(u64, ev, "modifierFlags") : 0;
    u32 m = 0;
    if (ns & (1u << 20)) m |= 0x100;    /* cmdKey */
    if (ns & (1u << 17)) m |= 0x200;    /* shiftKey */
    if (ns & (1u << 16)) m |= 0x400;    /* alphaLock */
    if (ns & (1u << 19)) m |= 0x800;    /* optionKey */
    if (ns & (1u << 18)) m |= 0x1000;   /* controlKey */
    return m;
}
static void hv_mouse_down(id self, SEL c, id ev) {
    (void)c;
    h6_rec *r = h6_get(self, H6_K_VIEW);
    h6_view *vi = h6_viewinfo(self);
    if (!r || !vi || vi->disabled || vi->inactive) return;
    h6_P p = MSG0(h6_P, ev, "locationInWindow");
    p = MSG(h6_P, self, "convertPoint:fromView:", p, (id)0);
    u32 mods = carbon_mods_of(ev);
    void *v = self;
    /* kEventControlClick: quem trata decide tudo */
    cc_event *e = cc_event_new(H6_kEventClassControl, 13 /* kEventControlClick */, GetCurrentEventTime(), 0);
    if (!e) return;
    cc_event_set(e, H6_kEventParamDirectObject, H6_typeControlRef, sizeof v, &v);
    cc_event_set(e, H6_kEventParamMouseLocation, H6_typeHIPoint, sizeof p, &p);
    cc_event_set(e, H6_kEventParamKeyModifiers, H6_typeUInt32, sizeof mods, &mods);
    OSStatus rc = SendEventToEventTargetWithOptions(e, &r->tgt, 1);
    cc_event_release(e);
    if (rc != h6_eventNotHandledErr) return;
    /* senão: kEventControlHitTest dá a parte; parte 0 não é clicável, como no Carbon */
    cc_event *ht = cc_event_new(H6_kEventClassControl, 3 /* kEventControlHitTest */, GetCurrentEventTime(), 0);
    if (!ht) return;
    cc_event_set(ht, H6_kEventParamDirectObject, H6_typeControlRef, sizeof v, &v);
    cc_event_set(ht, H6_kEventParamMouseLocation, H6_typeHIPoint, sizeof p, &p);
    i16 part = 0;
    if (SendEventToEventTargetWithOptions(ht, &r->tgt, 1) == noErr)
        cc_event_get(ht, H6_kEventParamControlPart, H6_typeControlPartCode, 0, sizeof part, 0, &part);
    cc_event_release(ht);
    if (part <= 0) return;
    /* o tratador padrão do kEventControlHit é quem manda o comando: se o programa tratou o Hit, não há comando */
    OSStatus hit = h6_control_event(self, 1 /* kEventControlHit */, part, 0);
    if (vi->action) ((void (*)(void *, i16))vi->action)(self, part);
    if (r->cmd && hit == h6_eventNotHandledErr) {
        h6_HICommand cmd;
        memset(&cmd, 0, sizeof cmd);
        cmd.attributes = H6_kHICommandFromControl; cmd.commandID = r->cmd; cmd.menu.menuRef = self;
        h6_process_command(self, &cmd);
    }
}
int h6_is_hiview(const void *view) { return g_hiview && view && !h6_is_pure(view) && cx_is_subclass(object_getClass((id)view), g_hiview); }
id h6_hiview_new(h6_R frame) {
    if (!g_hiview) {
        cx_class_t *nsview = h6_cls("NSView");
        if (!nsview) return 0;
        g_hiview = cx_define_class(calloc(1, sizeof(cx_class_t)), calloc(1, sizeof(cx_class_t)), "_CXHIView", nsview, 0);
        if (!g_hiview) return 0;
        cx_add_method(g_hiview, "isFlipped", (void *)hv_flipped);
        cx_add_method(g_hiview, "drawRect:", (void *)hv_draw);
        cx_add_method(g_hiview, "mouseDown:", (void *)hv_mouse_down);
    }
    id v = MSG(id, MSG0(id, (id)g_hiview, "alloc"), "initWithFrame:", frame);
    h6_view *vi = v ? h6_viewinfo(v) : 0;
    if (vi) vi->custom = 1;
    return v;
}
