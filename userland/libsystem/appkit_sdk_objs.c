/*
 * mOS libSystem — classes públicas do AppKit do SDK que o libSystem ainda não tinha (onda 2 de cobertura), parte 2:
 *   Opções e aparência: NSUserInterfaceCompressionOptions (conjunto de identificadores, com as opções padrão),
 *     NSViewCornerRadius / NSViewCornerConfiguration / NSViewCornerRadii (raio fixo, concêntrico ao contêiner e
 *     cápsula, resolvidos contra o tamanho da view), NSViewLayoutRegion, NSScrollEdgeEffectStyle, NSItemBadge.
 *   Views: NSBackgroundExtensionView (põe a contentView na área segura e estende o fundo até a borda),
 *     NSScrubberArrangedView (estados selecionado/realçado, quadro pelos atributos de layout).
 *   Barra de toque: NSPickerTouchBarItem e NSStepperTouchBarItem. O mOS não tem Touch Bar: os itens guardam o
 *     estado e mandam a ação ao alvo quando o valor muda pela API, como faria um toque.
 *   Entrada e feedback: NSAlignmentFeedbackFilter (decide quando o arrasto encaixou numa guia; o mOS não tem
 *     atuador háptico, então performFeedback não produz efeito físico), NSInputServer, NSTextSelectionManager.
 *   Outros: NSColorPicker (base dos seletores do painel de cores), NSMovie (sem QuickTime: QTMovie é nil),
 *     NSOpenGLPixelBuffer (guarda a geometria; não há pbuffer na CGL do mOS), NSRefreshController,
 *     NSStatusItemExpandedInterfaceSession, NSSharingCollaborationModeRestriction, NSWorkspaceAuthorization,
 *     NSTextPreview, NSWritingToolsCoordinatorAnimationParameters, NSWritingToolsCoordinatorContext.
 * Registro: cx_appkit_sdk_objs_init(), chamado do cx_appkit_sdk_init (appkit_sdk_classes.c).
 */
#include "foundation.h"
#include "sys.h"
#include "libc.h"

id objc_msgSend_stret(id self, SEL op, ...);
id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void objc_setAssociatedObject(id obj, const void *key, id value, u64 policy);
id objc_getAssociatedObject(id obj, const void *key);
IMP class_getMethodImplementation(cx_class_t *c, SEL s);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void *CGImageRetain(void *img);
void CGImageRelease(void *img);
id cx_color(double r, double g, double b, double a);
const char *sel_getName(SEL s);
extern id NSApp;

typedef struct { double x, y; } P;
typedef struct { double w, h; } S;
typedef struct { double x, y, w, h; } R;
typedef struct { u64 loc, len; } RG;
typedef struct { double top, left, bottom, right; } EI;   /* NSEdgeInsets */

#define K(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
K(NSUserInterfaceCompressionOptions) K(NSViewCornerRadius) K(NSViewCornerConfiguration) K(NSViewCornerRadii)
K(NSViewLayoutRegion) K(NSScrollEdgeEffectStyle) K(NSItemBadge) K(NSBackgroundExtensionView) K(NSScrubberArrangedView)
K(NSPickerTouchBarItem) K(NSStepperTouchBarItem) K(NSAlignmentFeedbackFilter) K(NSInputServer) K(NSTextSelectionManager)
K(NSColorPicker) K(NSMovie) K(NSOpenGLPixelBuffer) K(NSRefreshController) K(NSStatusItemExpandedInterfaceSession)
K(NSSharingCollaborationModeRestriction) K(NSWorkspaceAuthorization) K(NSTextPreview)
K(NSWritingToolsCoordinatorAnimationParameters) K(NSWritingToolsCoordinatorContext)

static cx_class_t *kls(const char *n) { return cx_class_named(n); }
static SEL sl(const char *n) { return sel_registerName(n); }
static BOOL responds(id o, const char *s) { return o && cx_responds(object_getClass(o), sl(s)); }
static R msg_rect(id o, const char *s) { return ((R (*)(id, SEL))objc_msgSend_stret)(o, sl(s)); }
static IMP super_imp(const char *cls, const char *s) { return class_getMethodImplementation(kls(cls), sl(s)); }
static id mdict(void) { return MSG0(id, (id)kls("NSMutableDictionary"), "dictionary"); }
static u64 count(id a) { return a ? MSG0(u64, a, "count") : 0; }
static id at(id a, u64 i) { return MSG(id, a, "objectAtIndex:", i); }
static void redraw(id v) { if (v && responds(v, "setNeedsDisplay:")) MSG(void, v, "setNeedsDisplay:", (BOOL)YES); }

/* ---- propriedades por objeto num dicionário associado */
static char k_props, k_weak;
static id props(id o) {
    id d = objc_getAssociatedObject(o, &k_props);
    if (!d) { d = mdict(); objc_setAssociatedObject(o, &k_props, d, 1); }
    return d;
}
static id pget(id o, const char *k) { return MSG(id, props(o), "objectForKey:", cx_str(k)); }
static void pset(id o, const char *k, id v) { if (v) MSG(void, props(o), "setObject:forKey:", v, cx_str(k)); else MSG(void, props(o), "removeObjectForKey:", cx_str(k)); }
static void pcopy(id o, const char *k, id v) { id c = v ? MSG(id, v, "copyWithZone:", (void *)0) : 0; pset(o, k, c); if (c) objc_release(c); }
static i64 pgi(id o, const char *k, i64 d) { id v = pget(o, k); return v ? MSG0(i64, v, "longLongValue") : d; }
static double pgd(id o, const char *k, double d) { id v = pget(o, k); return v ? MSG0(double, v, "doubleValue") : d; }
static void psi(id o, const char *k, i64 v) { pset(o, k, cx_num_i(v)); }
static void psd(id o, const char *k, double v) { pset(o, k, cx_num_d(v)); }
static id wget(id o) { return objc_getAssociatedObject(o, &k_weak); }
static void wset(id o, id v) { objc_setAssociatedObject(o, &k_weak, v, 0); }
static void *block_fn(void *b) { return *(void **)((u8 *)b + 16); }
static void *block_of(id v) { return v ? MSG0(void *, v, "pointerValue") : 0; }
static void block_store(id o, const char *k, void *b) {
    void *old = block_of(pget(o, k));
    pset(o, k, b ? MSG(id, (id)kls("NSValue"), "valueWithPointer:", _Block_copy(b)) : 0);
    if (old) _Block_release(old);
}
static id new_of(cx_class_t *k) { return objc_autorelease(MSG0(id, MSG0(id, (id)k, "alloc"), "init")); }
static id copy_zone_self(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }
/* alvo/ação: o seletor fica guardado pelo nome */
static SEL action_of(id o) { id n = pget(o, "action"); return n ? sl(cx_cstr(n)) : 0; }
static void set_action(id o, SEL s) { pset(o, "action", s ? cx_str(sel_getName(s)) : 0); }
static void send_action(id self) {
    SEL a = action_of(self);
    id t = wget(self);
    if (!a) return;
    if (t && cx_responds(object_getClass(t), a)) { ((void (*)(id, SEL, id))objc_msgSend)(t, a, self); return; }
    if (NSApp) MSG(BOOL, NSApp, "sendAction:to:from:", a, t, self);
}

#define OP(fn, key) static id g_##fn(id self, SEL c) { (void)c; return pget(self, key); } static void s_##fn(id self, SEL c, id v) { (void)c; pset(self, key, v); }
#define CP(fn, key) static id g_##fn(id self, SEL c) { (void)c; return pget(self, key); } static void s_##fn(id self, SEL c, id v) { (void)c; pcopy(self, key, v); }
#define IP(fn, key, def) static i64 g_##fn(id self, SEL c) { (void)c; return pgi(self, key, def); } static void s_##fn(id self, SEL c, i64 v) { (void)c; psi(self, key, v); }
#define BP(fn, key, def) static BOOL g_##fn(id self, SEL c) { (void)c; return pgi(self, key, def) != 0; } static void s_##fn(id self, SEL c, BOOL v) { (void)c; psi(self, key, v); }
#define ADD(k, s, f) cx_add_method(k, s, (void *)(f))
#define CADD(k, s, f) cx_add_cmethod(k, s, (void *)(f))
#define PROP(k, get, set, fn) ADD(k, get, g_##fn); ADD(k, set, s_##fn)
static cx_class_t *ensure(cx_class_t *k, cx_class_t *m, const char *name, const char *super) {
    cx_class_t *e = kls(name);
    if (e) return e;
    cx_class_t *s = kls(super);
    return cx_define_class(k, m, name, s ? s : kls("NSObject"), 0);
}
/* alvo e ação comuns aos itens com controle */
static id g_target(id self, SEL c) { (void)c; return wget(self); }
static void s_target(id self, SEL c, id t) { (void)c; wset(self, t); }
static SEL g_action(id self, SEL c) { (void)c; return action_of(self); }
static void s_action(id self, SEL c, SEL a) { (void)c; set_action(self, a); }

/* ================================================================ NSUserInterfaceCompressionOptions
 * "ids": NSSet dos identificadores. As opções padrão são as quatro do AppKit. */
static id set_with(id ids) { return ids ? MSG(id, (id)kls("NSSet"), "setWithSet:", ids) : MSG0(id, (id)kls("NSSet"), "set"); }
static id uco_ids(id self) { id s = pget(self, "ids"); return s ? s : MSG0(id, (id)kls("NSSet"), "set"); }
static id uco_init_ids(id self, id ids) { self = ((id (*)(id, SEL))super_imp("NSObject", "init"))(self, sl("init")); if (self) pset(self, "ids", set_with(ids)); return self; }
static id uco_init(id self, SEL c) { (void)c; return uco_init_ids(self, 0); }
static id uco_init_ident(id self, SEL c, id ident) { (void)c; return uco_init_ids(self, ident ? MSG(id, (id)kls("NSSet"), "setWithObject:", ident) : 0); }
static id uco_init_options(id self, SEL c, id options) {
    (void)c;
    id all = MSG0(id, (id)kls("NSMutableSet"), "set");
    id arr = options ? MSG0(id, options, "allObjects") : 0;
    for (u64 i = 0; i < count(arr); i++) MSG(void, all, "unionSet:", uco_ids(at(arr, i)));
    return uco_init_ids(self, all);
}
static id uco_init_coder(id self, SEL c, id coder) {
    (void)c;
    id ids = coder && responds(coder, "decodeObjectForKey:") ? MSG(id, coder, "decodeObjectForKey:", cx_str("NSIdentifiers")) : 0;
    if (ids && responds(ids, "allObjects")) ids = MSG(id, (id)kls("NSSet"), "setWithArray:", MSG0(id, ids, "allObjects"));
    else if (ids && responds(ids, "objectAtIndex:")) ids = MSG(id, (id)kls("NSSet"), "setWithArray:", ids);
    return uco_init_ids(self, ids);
}
static void uco_encode(id self, SEL c, id coder) { (void)c; if (coder && responds(coder, "encodeObject:forKey:")) MSG(void, coder, "encodeObject:forKey:", MSG0(id, uco_ids(self), "allObjects"), cx_str("NSIdentifiers")); }
static BOOL uco_contains(id self, SEL c, id o) { (void)c; return o && MSG(BOOL, uco_ids(o), "isSubsetOfSet:", uco_ids(self)); }
static BOOL uco_intersects(id self, SEL c, id o) { (void)c; return o && MSG(BOOL, uco_ids(self), "intersectsSet:", uco_ids(o)); }
static BOOL uco_empty(id self, SEL c) { (void)c; return count(uco_ids(self)) == 0; }
static id uco_with(id self, id other, int add) {
    id s = MSG0(id, uco_ids(self), "mutableCopy");
    if (other) MSG(void, s, add ? "unionSet:" : "minusSet:", uco_ids(other));
    id o = objc_autorelease(uco_init_ids(MSG0(id, (id)object_getClass(self), "alloc"), s));
    objc_release(s);
    return o;
}
static id uco_adding(id self, SEL c, id o) { (void)c; return uco_with(self, o, 1); }
static id uco_removing(id self, SEL c, id o) { (void)c; return uco_with(self, o, 0); }
static BOOL uco_equal(id self, SEL c, id o) { (void)c; return o && object_getClass(o) == object_getClass(self) && MSG(BOOL, uco_ids(self), "isEqualToSet:", uco_ids(o)); }
static u64 uco_hash(id self, SEL c) { (void)c; return MSG0(u64, uco_ids(self), "hash"); }
static id uco_named(cx_class_t *k, const char *ident) { return objc_autorelease(uco_init_ident(MSG0(id, (id)k, "alloc"), 0, cx_str(ident))); }
static id uco_hide_images(id k, SEL c) { (void)c; return uco_named((cx_class_t *)k, "NSUserInterfaceCompressionOptionHideImages"); }
static id uco_hide_text(id k, SEL c) { (void)c; return uco_named((cx_class_t *)k, "NSUserInterfaceCompressionOptionHideText"); }
static id uco_reduce(id k, SEL c) { (void)c; return uco_named((cx_class_t *)k, "NSUserInterfaceCompressionOptionReduceMetrics"); }
static id uco_break(id k, SEL c) { (void)c; return uco_named((cx_class_t *)k, "NSUserInterfaceCompressionOptionBreakEqualWidths"); }
static id uco_standard(id k, SEL c) {
    (void)c;
    id s = MSG0(id, (id)kls("NSMutableSet"), "set");
    const char *n[] = {"NSUserInterfaceCompressionOptionHideImages", "NSUserInterfaceCompressionOptionHideText",
                       "NSUserInterfaceCompressionOptionReduceMetrics", "NSUserInterfaceCompressionOptionBreakEqualWidths"};
    for (int i = 0; i < 4; i++) MSG(void, s, "addObject:", cx_str(n[i]));
    return objc_autorelease(uco_init_ids(MSG0(id, k, "alloc"), s));
}
static id uco_desc(id self, SEL c) { (void)c; id a = MSG0(id, uco_ids(self), "allObjects"); return MSG(id, a, "componentsJoinedByString:", cx_str(", ")); }

/* ================================================================ cantos
 * NSViewCornerRadius: "kind" 0 fixo ("r"), 1 concêntrico ao contêiner ("min"). Concêntrico = raio do canto do
 * contêiner (a janela: WIN_RADIUS 10 do window server) menos a distância da view até a borda dele. */
#define WINDOW_CORNER 10.0
static id cr_make(id k, int kind, double v) { id o = new_of((cx_class_t *)k); psi(o, "kind", kind); psd(o, kind ? "min" : "r", v); return o; }
static id cr_fixed(id k, SEL c, double r) { (void)c; return cr_make(k, 0, r < 0 ? 0 : r); }
static id cr_concentric_min(id k, SEL c, double m) { (void)c; return cr_make(k, 1, m < 0 ? 0 : m); }
static id cr_concentric(id k, SEL c) { (void)c; return cr_make(k, 1, 0); }
static double cr_resolve(id r, double inset, double cap) {
    if (!r) return 0;
    double v = pgi(r, "kind", 0) ? WINDOW_CORNER - inset : pgd(r, "r", 0);
    double mn = pgd(r, "min", 0);
    if (v < mn) v = mn;
    if (v > cap) v = cap;
    return v < 0 ? 0 : v;
}
static BOOL cr_equal(id self, SEL c, id o) { (void)c; return o && object_getClass(o) == object_getClass(self) && pgi(o, "kind", 0) == pgi(self, "kind", 0) && pgd(o, "r", 0) == pgd(self, "r", 0) && pgd(o, "min", 0) == pgd(self, "min", 0); }
/* NSViewCornerConfiguration: "tl","tr","bl","br" (NSViewCornerRadius) ou "capsule" com "capMax" */
static id cc_make(id k, id tl, id tr, id bl, id br) {
    id o = new_of((cx_class_t *)k);
    pset(o, "tl", tl); pset(o, "tr", tr); pset(o, "bl", bl); pset(o, "br", br);
    return o;
}
static id cc_radius(id k, SEL c, id r) { (void)c; return cc_make(k, r, r, r, r); }
static id cc_four(id k, SEL c, id tl, id tr, id bl, id br) { (void)c; return cc_make(k, tl, tr, bl, br); }
static id cc_uniform_four(id k, SEL c, id u, id tl, id tr, id bl, id br) { (void)c; return cc_make(k, tl ? tl : u, tr ? tr : u, bl ? bl : u, br ? br : u); }
static id cc_top_bottom(id k, SEL c, id t, id b) { (void)c; return cc_make(k, t, t, b, b); }
static id cc_left_right(id k, SEL c, id l, id r) { (void)c; return cc_make(k, l, r, l, r); }
static id cc_top_bl_br(id k, SEL c, id t, id bl, id br) { (void)c; return cc_make(k, t, t, bl, br); }
static id cc_bottom_tl_tr(id k, SEL c, id b, id tl, id tr) { (void)c; return cc_make(k, tl, tr, b, b); }
static id cc_left_tr_br(id k, SEL c, id l, id tr, id br) { (void)c; return cc_make(k, l, tr, l, br); }
static id cc_right_tl_bl(id k, SEL c, id r, id tl, id bl) { (void)c; return cc_make(k, tl, r, bl, r); }
static id cc_capsule_max(id k, SEL c, double mx) { (void)c; id o = new_of((cx_class_t *)k); psi(o, "capsule", 1); psd(o, "capMax", mx > 0 ? mx : 1e9); return o; }
static id cc_capsule(id k, SEL c) { return cc_capsule_max(k, c, 0); }
/* raios efetivos para um tamanho (o NSView usa para effectiveCornerRadii) */
static id radii_new(double tl, double tr, double bl, double br) {
    id o = new_of(&NSViewCornerRadii_c);
    psd(o, "tl", tl); psd(o, "tr", tr); psd(o, "bl", bl); psd(o, "br", br);
    return o;
}
static id cc_radii_for_size(id self, SEL c, S z, double inset) {
    (void)c;
    double cap = (z.w < z.h ? z.w : z.h) / 2;
    if (pgi(self, "capsule", 0)) { double r = pgd(self, "capMax", 1e9); if (r > cap) r = cap; return radii_new(r, r, r, r); }
    return radii_new(cr_resolve(pget(self, "tl"), inset, cap), cr_resolve(pget(self, "tr"), inset, cap),
                     cr_resolve(pget(self, "bl"), inset, cap), cr_resolve(pget(self, "br"), inset, cap));
}
static double rd_tl(id self, SEL c) { (void)c; return pgd(self, "tl", 0); }
static double rd_tr(id self, SEL c) { (void)c; return pgd(self, "tr", 0); }
static double rd_bl(id self, SEL c) { (void)c; return pgd(self, "bl", 0); }
static double rd_br(id self, SEL c) { (void)c; return pgd(self, "br", 0); }
static BOOL rd_equal(id self, SEL c, id o) { (void)c; return o && object_getClass(o) == object_getClass(self) && rd_tl(o, 0) == rd_tl(self, 0) && rd_tr(o, 0) == rd_tr(self, 0) && rd_bl(o, 0) == rd_bl(self, 0) && rd_br(o, 0) == rd_br(self, 0); }

/* ================================================================ NSViewLayoutRegion
 * "kind": 0 área segura, 1 margens; "axis": NSViewLayoutRegionAdaptivityAxis (None 0, Horizontal 1, Vertical 2).
 * O NSView responde layoutGuideForLayoutRegion:, edgeInsetsForLayoutRegion: e rectForLayoutRegion: (registrados
 * aqui sobre o NSView): a região segura vem do safeAreaInsets; as margens somam o layoutMargins padrão (20). */
static id lr_make(id k, int kind, i64 axis) { id o = new_of((cx_class_t *)k); psi(o, "kind", kind); psi(o, "axis", axis); return o; }
static id lr_safe(id k, SEL c, i64 axis) { (void)c; return lr_make(k, 0, axis); }
static id lr_margins(id k, SEL c, i64 axis) { (void)c; return lr_make(k, 1, axis); }
static EI view_insets_for(id view, id region) {
    EI e = {0, 0, 0, 0};
    if (!view) return e;
    if (responds(view, "safeAreaInsets")) e = ((EI (*)(id, SEL))objc_msgSend_stret)(view, sl("safeAreaInsets"));
    if (region && pgi(region, "kind", 0) == 1) { e.top += 20; e.left += 20; e.bottom += 20; e.right += 20; }
    /* adaptação aos cantos: o eixo pedido recua o raio do canto da janela, para o conteúdo não encostar na curva */
    i64 axis = region ? pgi(region, "axis", 0) : 0;
    if (axis == 1) { if (e.left < WINDOW_CORNER) e.left = WINDOW_CORNER; if (e.right < WINDOW_CORNER) e.right = WINDOW_CORNER; }
    if (axis == 2) { if (e.top < WINDOW_CORNER) e.top = WINDOW_CORNER; if (e.bottom < WINDOW_CORNER) e.bottom = WINDOW_CORNER; }
    return e;
}
static EI v_insets_region(id self, SEL c, id region) { (void)c; return view_insets_for(self, region); }
static R v_rect_region(id self, SEL c, id region) {
    (void)c;
    R b = msg_rect(self, "bounds");
    EI e = view_insets_for(self, region);
    BOOL flipped = responds(self, "isFlipped") && MSG0(BOOL, self, "isFlipped");
    R r = {b.x + e.left, b.y + (flipped ? e.top : e.bottom), b.w - e.left - e.right, b.h - e.top - e.bottom};
    if (r.w < 0) r.w = 0;
    if (r.h < 0) r.h = 0;
    return r;
}
static id v_guide_region(id self, SEL c, id region) {
    (void)c;
    /* sem adaptação de canto, os guias que o NSView já mantém respondem pela região */
    if (region && pgi(region, "axis", 0) == 0) {
        const char *g = pgi(region, "kind", 0) ? "layoutMarginsGuide" : "safeAreaLayoutGuide";
        if (responds(self, g)) return MSG0(id, self, g);
    }
    if (!kls("NSLayoutGuide")) return 0;
    id guide = objc_autorelease(MSG0(id, MSG0(id, (id)kls("NSLayoutGuide"), "alloc"), "init"));
    if (responds(self, "addLayoutGuide:")) MSG(void, self, "addLayoutGuide:", guide);
    R r = v_rect_region(self, 0, region);
    if (responds(guide, "setFrame:")) MSG(void, guide, "setFrame:", r);
    return guide;
}
static id v_corner_config(id self, SEL c) { (void)c; return pget(self, "cornerConfiguration"); }
static void v_set_corner_config(id self, SEL c, id cfg) {
    (void)c;
    pset(self, "cornerConfiguration", cfg);
    if (responds(self, "viewDidChangeEffectiveCornerRadii")) MSG0(void, self, "viewDidChangeEffectiveCornerRadii");
    redraw(self);
}
static id v_effective_radii(id self, SEL c) {
    (void)c;
    id cfg = pget(self, "cornerConfiguration");
    if (!cfg) return 0;
    R b = msg_rect(self, "bounds");
    /* distância até a borda da janela, para o raio concêntrico */
    double inset = 0;
    id win = MSG0(id, self, "window");
    if (win) {
        R f = ((R (*)(id, SEL, R, id))objc_msgSend_stret)(self, sl("convertRect:toView:"), b, (id)0);
        id cv = MSG0(id, win, "contentView");
        R wb = cv ? msg_rect(cv, "bounds") : f;
        double l = f.x - wb.x, bt = f.y - wb.y, r = wb.x + wb.w - (f.x + f.w), t = wb.y + wb.h - (f.y + f.h);
        inset = l < bt ? l : bt;
        if (r < inset) inset = r;
        if (t < inset) inset = t;
        if (inset < 0) inset = 0;
    }
    return ((id (*)(id, SEL, S, double))objc_msgSend)(cfg, sl("_radiiForSize:inset:"), (S){b.w, b.h}, inset);
}
static void v_did_change_radii(id self, SEL c) { (void)self; (void)c; }   /* ponto de extensão das subclasses */

/* ================================================================ NSScrollEdgeEffectStyle e NSItemBadge */
static id ses_style(int which) {
    static id s[3];
    if (!s[which]) { s[which] = cx_alloc_instance(&NSScrollEdgeEffectStyle_c); psi(s[which], "style", which); }
    return s[which];
}
static id ses_auto(id k, SEL c) { (void)k; (void)c; return ses_style(0); }
static id ses_soft(id k, SEL c) { (void)k; (void)c; return ses_style(1); }
static id ses_hard(id k, SEL c) { (void)k; (void)c; return ses_style(2); }
static id ses_desc(id self, SEL c) { (void)c; i64 s = pgi(self, "style", 0); return cx_str(s == 1 ? "soft" : s == 2 ? "hard" : "automatic"); }
static id ib_make(id k, id text, i64 kind) { id o = new_of((cx_class_t *)k); pcopy(o, "text", text); psi(o, "kind", kind); return o; }
static id ib_count(id k, SEL c, i64 n) { (void)c; char b[24]; snprintf(b, sizeof b, "%lld", (long long)n); return ib_make(k, cx_str(b), 1); }
static id ib_text(id k, SEL c, id t) { (void)c; return ib_make(k, t ? t : cx_str(""), 2); }
static id ib_indicator(id k, SEL c) { (void)c; return ib_make(k, cx_str(""), 0); }
static id ib_get_text(id self, SEL c) { (void)c; id t = pget(self, "text"); return t ? t : cx_str(""); }

/* ================================================================ NSBackgroundExtensionView */
static id bev_init_frame(id self, SEL c, R f) {
    (void)c;
    self = ((id (*)(id, SEL, R))super_imp("NSView", "initWithFrame:"))(self, sl("initWithFrame:"), f);
    if (self) psi(self, "autoPlace", 1);
    return self;
}
static id bev_content(id self, SEL c) { (void)c; return pget(self, "content"); }
static void bev_layout(id self, SEL c) {
    (void)c;
    ((void (*)(id, SEL))super_imp("NSView", "layout"))(self, sl("layout"));
    id cv = pget(self, "content");
    if (cv && pgi(self, "autoPlace", 1)) MSG(void, cv, "setFrame:", v_rect_region(self, 0, 0));   /* área segura */
}
static void bev_set_content(id self, SEL c, id v) {
    (void)c;
    id old = pget(self, "content");
    if (old == v) return;
    if (old) MSG0(void, old, "removeFromSuperview");
    pset(self, "content", v);
    if (v) MSG(void, self, "addSubview:", v);
    bev_layout(self, 0);
}
static BOOL bev_auto(id self, SEL c) { (void)c; return pgi(self, "autoPlace", 1) != 0; }
static void bev_set_auto(id self, SEL c, BOOL b) { (void)c; psi(self, "autoPlace", b); bev_layout(self, 0); }
/* estende o fundo: espelha a faixa de borda da contentView até a borda desta view (desenho do conteúdo
 * ampliado, recortado fora da área segura) */
static void bev_draw(id self, SEL c, R dirty) {
    (void)c; (void)dirty;
    id cv = pget(self, "content");
    if (!cv || !responds(cv, "bitmapImageRepForCachingDisplayInRect:")) return;
    R cb = msg_rect(cv, "bounds"), cf = msg_rect(cv, "frame"), b = msg_rect(self, "bounds");
    if (cb.w <= 0 || cb.h <= 0 || (cf.x <= b.x && cf.y <= b.y && cf.x + cf.w >= b.x + b.w && cf.y + cf.h >= b.y + b.h)) return;
    id rep = ((id (*)(id, SEL, R))objc_msgSend)(cv, sl("bitmapImageRepForCachingDisplayInRect:"), cb);
    if (!rep) return;
    ((void (*)(id, SEL, R, id))objc_msgSend)(cv, sl("cacheDisplayInRect:toBitmapImageRep:"), cb, rep);
    id img = MSG(id, MSG0(id, (id)kls("NSImage"), "alloc"), "initWithSize:", ((S){cb.w, cb.h}));
    if (!img) return;
    MSG(void, img, "addRepresentation:", rep);
    ((void (*)(id, SEL, R, R, u64, double))objc_msgSend)(img, sl("drawInRect:fromRect:operation:fraction:"), b, (R){0, 0, 0, 0}, (u64)2, 1.0);
    objc_release(img);
}

/* ================================================================ NSScrubberArrangedView */
static BOOL sav_selected(id self, SEL c) { (void)c; return pgi(self, "selected", 0) != 0; }
static void sav_set_selected(id self, SEL c, BOOL b) { (void)c; psi(self, "selected", b); redraw(self); }
static BOOL sav_highlighted(id self, SEL c) { (void)c; return pgi(self, "highlighted", 0) != 0; }
static void sav_set_highlighted(id self, SEL c, BOOL b) { (void)c; psi(self, "highlighted", b); redraw(self); }
static void sav_apply(id self, SEL c, id attrs) {
    (void)c;
    if (!attrs) return;
    if (responds(attrs, "frame")) MSG(void, self, "setFrame:", msg_rect(attrs, "frame"));
    if (responds(attrs, "alpha") && responds(self, "setAlphaValue:")) MSG(void, self, "setAlphaValue:", MSG0(double, attrs, "alpha"));
}

/* ================================================================ NSPickerTouchBarItem
 * NSPickerTouchBarItemSelectionMode: SelectOne 0, SelectAny 1, Momentary 2. "sel" guarda os índices marcados
 * (NSMutableIndexSet) para SelectAny; selectedIndex vale para os três modos (-1 = nenhum). */
static id pk_options(id self) { id a = pget(self, "options"); if (!a) { a = MSG0(id, (id)kls("NSMutableArray"), "array"); pset(self, "options", a); } return a; }
static id pk_opt(id self, i64 i) {
    id a = pk_options(self);
    if (i < 0) return 0;
    while ((i64)count(a) <= i) MSG(void, a, "addObject:", mdict());
    return at(a, (u64)i);
}
static id pk_make(id k, id ident, id items, int images, i64 mode, id target, SEL action) {
    id o = objc_autorelease(MSG(id, MSG0(id, k, "alloc"), "initWithIdentifier:", ident));
    if (!o) return 0;
    for (u64 i = 0; i < count(items); i++) MSG(void, pk_opt(o, (i64)i), "setObject:forKey:", at(items, i), cx_str(images ? "image" : "label"));
    psi(o, "mode", mode); psi(o, "selected", -1); psi(o, "enabled", 1);
    wset(o, target); set_action(o, action);
    return o;
}
static id pk_with_labels(id k, SEL c, id ident, id labels, i64 mode, id t, SEL a) { (void)c; return pk_make(k, ident, labels, 0, mode, t, a); }
static id pk_with_images(id k, SEL c, id ident, id images, i64 mode, id t, SEL a) { (void)c; return pk_make(k, ident, images, 1, mode, t, a); }
IP(pkRep, "rep", 0) CP(pkCollLabel, "collLabel") OP(pkCollImage, "collImage") CP(pkSelColor, "selColor") IP(pkMode, "mode", 0)
static i64 pk_selected(id self, SEL c) { (void)c; return pgi(self, "selected", -1); }
static void pk_set_selected(id self, SEL c, i64 i) {
    (void)c;
    if (i >= (i64)count(pk_options(self))) i = -1;
    psi(self, "selected", i);
    if (pgi(self, "mode", 0) == 1 && i >= 0) {
        id s = pget(self, "marked");
        if (!s) { s = MSG0(id, (id)kls("NSMutableIndexSet"), "indexSet"); pset(self, "marked", s); }
        if (MSG(BOOL, s, "containsIndex:", (u64)i)) MSG(void, s, "removeIndex:", (u64)i); else MSG(void, s, "addIndex:", (u64)i);
    }
}
/* escolher uma opção (o que um toque faria): seleciona e manda a ação; no modo momentâneo volta a -1 */
static void pk_choose(id self, SEL c, i64 i) {
    (void)c;
    if (!pgi(self, "enabled", 1) || i < 0 || i >= (i64)count(pk_options(self))) return;
    id o = pk_opt(self, i);
    id en = MSG(id, o, "objectForKey:", cx_str("enabled"));
    if (en && !MSG0(BOOL, en, "boolValue")) return;
    pk_set_selected(self, 0, i);
    send_action(self);
    if (pgi(self, "mode", 0) == 2) psi(self, "selected", -1);
}
static i64 pk_n(id self, SEL c) { (void)c; return (i64)count(pk_options(self)); }
static void pk_set_n(id self, SEL c, i64 n) {
    (void)c;
    id a = pk_options(self);
    if (n < 0) n = 0;
    while ((i64)count(a) > n) MSG0(void, a, "removeLastObject");
    if (n > 0) pk_opt(self, n - 1);
    if (pgi(self, "selected", -1) >= n) psi(self, "selected", -1);
}
static void pk_set_obj(id self, const char *key, id v, i64 i) { id o = pk_opt(self, i); if (!o) return; if (v) MSG(void, o, "setObject:forKey:", v, cx_str(key)); else MSG(void, o, "removeObjectForKey:", cx_str(key)); }
static id pk_get_obj(id self, const char *key, i64 i) { return i >= 0 && i < (i64)count(pk_options(self)) ? MSG(id, at(pk_options(self), (u64)i), "objectForKey:", cx_str(key)) : 0; }
static void pk_set_image(id self, SEL c, id img, i64 i) { (void)c; pk_set_obj(self, "image", img, i); }
static id pk_image(id self, SEL c, i64 i) { (void)c; return pk_get_obj(self, "image", i); }
static void pk_set_label(id self, SEL c, id l, i64 i) { (void)c; pk_set_obj(self, "label", l, i); }
static id pk_label(id self, SEL c, i64 i) { (void)c; return pk_get_obj(self, "label", i); }
static void pk_set_enabled_at(id self, SEL c, BOOL b, i64 i) { (void)c; pk_set_obj(self, "enabled", cx_num_i(b), i); }
static BOOL pk_enabled_at(id self, SEL c, i64 i) { (void)c; id v = pk_get_obj(self, "enabled", i); return !v || MSG0(BOOL, v, "boolValue"); }
BP(tbEnabled, "enabled", 1)
static id tb_custom_label(id self, SEL c) {
    (void)c;
    id l = pget(self, "customLabel");
    if (l) return l;
    l = pget(self, "collLabel");
    return l ? l : cx_str("");
}
static void tb_set_custom_label(id self, SEL c, id l) { (void)c; pcopy(self, "customLabel", l); }

/* ================================================================ NSStepperTouchBarItem */
static id st_make(id k, id ident) {
    id o = objc_autorelease(MSG(id, MSG0(id, k, "alloc"), "initWithIdentifier:", ident));
    if (o) { psd(o, "max", 59); psd(o, "min", 0); psd(o, "inc", 1); psd(o, "value", 0); }   /* os padrões do NSStepper */
    return o;
}
static id st_formatter(id k, SEL c, id ident, id fmt) { (void)c; id o = st_make(k, ident); if (o) pset(o, "formatter", fmt); return o; }
static id st_drawing(id k, SEL c, id ident, void *handler) { (void)c; id o = st_make(k, ident); if (o) block_store(o, "drawing", handler); return o; }
static double st_clamp(id self, double v) { double mn = pgd(self, "min", 0), mx = pgd(self, "max", 59); return v < mn ? mn : v > mx ? mx : v; }
static double st_max(id self, SEL c) { (void)c; return pgd(self, "max", 59); }
static void st_set_max(id self, SEL c, double v) { (void)c; psd(self, "max", v); psd(self, "value", st_clamp(self, pgd(self, "value", 0))); }
static double st_min(id self, SEL c) { (void)c; return pgd(self, "min", 0); }
static void st_set_min(id self, SEL c, double v) { (void)c; psd(self, "min", v); psd(self, "value", st_clamp(self, pgd(self, "value", 0))); }
static double st_inc(id self, SEL c) { (void)c; return pgd(self, "inc", 1); }
static void st_set_inc(id self, SEL c, double v) { (void)c; psd(self, "inc", v); }
static double st_value(id self, SEL c) { (void)c; return pgd(self, "value", 0); }
static void st_set_value(id self, SEL c, double v) { (void)c; psd(self, "value", st_clamp(self, v)); }
/* passo (o toque nas setas): soma o incremento, respeita os limites e manda a ação */
static void st_step(id self, SEL c, i64 dir) {
    (void)c;
    double v = st_clamp(self, pgd(self, "value", 0) + (dir < 0 ? -1 : 1) * pgd(self, "inc", 1));
    if (v == pgd(self, "value", 0)) return;
    psd(self, "value", v);
    send_action(self);
}
/* texto mostrado: o formatter, ou o bloco de desenho num NSImage */
static id st_display(id self, SEL c) {
    (void)c;
    id f = pget(self, "formatter");
    return f ? MSG(id, f, "stringForObjectValue:", cx_num_d(pgd(self, "value", 0))) : 0;
}
static void st_draw(id self, SEL c, R r) {
    (void)c;
    void *b = block_of(pget(self, "drawing"));
    if (b) ((void (*)(void *, R, double))block_fn(b))(b, r, pgd(self, "value", 0));
}

/* ================================================================ NSAlignmentFeedbackFilter
 * Um token é devolvido quando o ponto encaixou (alinhado == padrão) e o anterior não estava alinhado: é o
 * momento em que o Mac daria o toque háptico. O mOS não tem atuador; performFeedback não tem efeito físico. */
static u64 aff_mask(id k, SEL c) { (void)k; (void)c; return (1ull << 1) | (1ull << 2) | (1ull << 6) | (1ull << 29); }   /* LeftMouseDown, LeftMouseUp, LeftMouseDragged, Gesture */
static void aff_update_event(id self, SEL c, id ev) { (void)c; if (ev) psd(self, "ts", MSG0(double, ev, "timestamp")); }
static void aff_update_pan(id self, SEL c, id pan) { (void)c; (void)pan; psd(self, "ts", pgd(self, "ts", 0)); }
static id aff_token(id self, double prev, double aligned, double def) {
    (void)self;
    double d0 = prev - aligned, d1 = def - aligned;
    if (d0 < 0) d0 = -d0;
    if (d1 < 0) d1 = -d1;
    if (d1 > 0.5 || d0 <= 0.5) return 0;   /* não encaixou agora */
    return new_of(kls("NSObject"));
}
static id aff_move(id self, SEL c, id view, P prev, P al, P def) {
    (void)c; (void)view;
    id t = aff_token(self, prev.x, al.x, def.x);
    return t ? t : aff_token(self, prev.y, al.y, def.y);
}
static id aff_h(id self, SEL c, id view, double p, double a, double d) { (void)c; (void)view; return aff_token(self, p, a, d); }
static id aff_v(id self, SEL c, id view, double p, double a, double d) { (void)c; (void)view; return aff_token(self, p, a, d); }
static void aff_perform(id self, SEL c, id tokens, i64 when) {
    (void)c; (void)when;
    /* o NSHapticFeedbackManager do mOS (se houver) é quem decide; sem atuador, só conta */
    psi(self, "performed", pgi(self, "performed", 0) + (i64)count(tokens));
    id mgr = kls("NSHapticFeedbackManager") ? MSG0(id, (id)kls("NSHapticFeedbackManager"), "defaultPerformer") : 0;
    if (mgr && count(tokens) && responds(mgr, "performFeedbackPattern:performanceTime:")) MSG(void, mgr, "performFeedbackPattern:performanceTime:", (i64)1, when);
}

/* ================================================================ NSInputServer e NSTextSelectionManager */
static id is_init(id self, SEL c, id delegate, id name) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    wset(self, delegate); pcopy(self, "name", name);
    return self;
}
/* NSInputServiceProvider: repassa ao delegate o que ele implementa */
static void is_insert_text(id self, SEL c, id text, i64 client) {
    (void)c;
    id d = wget(self);
    if (d && responds(d, "insertText:client:")) MSG(void, d, "insertText:client:", text, client);
}
/* perguntas sim/não do protocolo: o delegate responde se implementar; senão, os padrões do AppKit */
static BOOL is_ask(id self, const char *sel, BOOL def) { id d = wget(self); return d && responds(d, sel) ? MSG0(BOOL, d, sel) : def; }
static BOOL is_mouse(id self, SEL c) { (void)c; return is_ask(self, "wantsToHandleMouseEvents", NO); }
static BOOL is_all_keys(id self, SEL c) { (void)c; return is_ask(self, "wantsToInterpretAllKeystrokes", NO); }
static BOOL is_can_be_disabled(id self, SEL c) { (void)c; return is_ask(self, "canBeDisabled", YES); }
static BOOL is_delay(id self, SEL c) { (void)c; return is_ask(self, "wantsToDelayTextChangeNotifications", NO); }
static void is_terminate(id self, SEL c, id client) { (void)c; id d = wget(self); if (d && responds(d, "terminate:")) MSG(void, d, "terminate:", client); }
static void is_activate(id self, SEL c, id client) { (void)c; psi(self, "active", 1); id d = wget(self); if (d && responds(d, "inputClientBecomeActive:")) MSG(void, d, "inputClientBecomeActive:", client); }
static void is_deactivate(id self, SEL c, id client) { (void)c; psi(self, "active", 0); id d = wget(self); if (d && responds(d, "inputClientResignActive:")) MSG(void, d, "inputClientResignActive:", client); }
IP(tsmMode, "mode", 0) OP(tsmSource, "source")
static id tsm_delegate(id self, SEL c) { (void)c; return wget(self); }
static void tsm_set_delegate(id self, SEL c, id d) { (void)c; wset(self, d); }
static id tsm_gestures(id self, SEL c) { (void)c; id g = pget(self, "gestures"); return g ? g : MSG0(id, (id)kls("NSArray"), "array"); }

/* ================================================================ NSColorPicker */
static id cp_init(id self, SEL c, u64 mask, id panel) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    pset(self, "panel", panel); psi(self, "mask", (i64)mask);
    return self;
}
static id cp_panel(id self, SEL c) { (void)c; id p = pget(self, "panel"); return p ? p : kls("NSColorPanel") ? MSG0(id, (id)kls("NSColorPanel"), "sharedColorPanel") : 0; }
/* imagem do botão do seletor: amostra da cor atual do painel */
static id cp_button_image(id self, SEL c) {
    (void)c;
    id img = pget(self, "buttonImage");
    if (img) return img;
    img = objc_autorelease(MSG(id, MSG0(id, (id)kls("NSImage"), "alloc"), "initWithSize:", ((S){32, 32})));
    if (!img) return 0;
    id panel = cp_panel(self, 0);
    id col = panel && responds(panel, "color") ? MSG0(id, panel, "color") : cx_color(0.5, 0.5, 0.5, 1);
    MSG0(void, img, "lockFocus");
    MSG0(void, col, "setFill");
    id path = MSG(id, (id)kls("NSBezierPath"), "bezierPathWithOvalInRect:", ((R){4, 4, 24, 24}));
    MSG0(void, path, "fill");
    MSG0(void, img, "unlockFocus");
    pset(self, "buttonImage", img);
    return img;
}
static void cp_insert_image(id self, SEL c, id img, id cell) { (void)self; (void)c; if (cell && responds(cell, "setImage:")) MSG(void, cell, "setImage:", img); }
static void cp_size_changed(id self, SEL c, id sender) { (void)self; (void)c; (void)sender; }   /* o seletor base não tem layout próprio */
static void cp_attach(id self, SEL c, id list) {
    (void)c;
    id a = pget(self, "lists");
    if (!a) { a = MSG0(id, (id)kls("NSMutableArray"), "array"); pset(self, "lists", a); }
    if (list && !MSG(BOOL, a, "containsObject:", list)) MSG(void, a, "addObject:", list);
}
static void cp_detach(id self, SEL c, id list) { (void)c; id a = pget(self, "lists"); if (a && list) MSG(void, a, "removeObject:", list); }
static void cp_set_mode(id self, SEL c, i64 m) { (void)c; psi(self, "mode", m); }
static id cp_tooltip(id self, SEL c) { (void)c; return MSG0(id, (id)object_getClass(self), "description"); }
static S cp_min_size(id self, SEL c) { (void)self; (void)c; return (S){200, 200}; }
static i64 cp_ident(id self, SEL c) { (void)c; return pgi(self, "mode", 0); }
static BOOL cp_supports_mode(id self, SEL c, i64 m) { (void)c; return m == pgi(self, "mode", m); }

/* ================================================================ NSMovie, NSOpenGLPixelBuffer */
static id mv_init(id self, SEL c) { (void)c; return ((id (*)(id, SEL))super_imp("NSObject", "init"))(self, sl("init")); }
/* o QuickTime (QTKit) não existe no mOS: o filme não tem QTMovie e initWithMovie: falha, como no macOS sem QTKit */
static id mv_init_movie(id self, SEL c, id movie) { (void)c; if (!movie) { objc_release(self); return 0; } self = mv_init(self, 0); if (self) pset(self, "qt", movie); return self; }
static id mv_init_coder(id self, SEL c, id coder) { (void)coder; return mv_init(self, c); }
static id mv_qt(id self, SEL c) { (void)c; return pget(self, "qt"); }
static void mv_encode(id self, SEL c, id coder) { (void)self; (void)c; (void)coder; }   /* sem QTMovie, nada a gravar */
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE_RECTANGLE_EXT 0x84F5
#define GL_TEXTURE_CUBE_MAP 0x8513
#define GL_RGB 0x1907
#define GL_RGBA 0x1908
#define GL_DEPTH_COMPONENT 0x1902
static id pb_init(id self, SEL c, u32 target, u32 fmt, i32 maxLevel, i32 w, i32 h) {
    (void)c;
    /* os mesmos testes do CGLCreatePBuffer: alvo e formato conhecidos, tamanho positivo, retângulo sem mipmap,
     * 2D/cubo em potência de dois (fora disso o pbuffer não é criado e o init devolve nil) */
    BOOL pow2 = w > 0 && h > 0 && !(w & (w - 1)) && !(h & (h - 1));
    BOOL ok = w > 0 && h > 0 && (fmt == GL_RGB || fmt == GL_RGBA || fmt == GL_DEPTH_COMPONENT) &&
              ((target == GL_TEXTURE_RECTANGLE_EXT && maxLevel == 0) || ((target == GL_TEXTURE_2D || target == GL_TEXTURE_CUBE_MAP) && pow2)) &&
              (target != GL_TEXTURE_CUBE_MAP || w == h);
    if (!ok) { objc_release(self); return 0; }
    self = MSG0(id, self, "init");
    if (!self) return 0;
    psi(self, "target", target); psi(self, "fmt", fmt); psi(self, "maxLevel", maxLevel); psi(self, "w", w); psi(self, "h", h);
    return self;
}
/* a CGL do mOS não cria CGLPBufferObj: sem objeto de origem, o init falha */
static id pb_init_cgl(id self, SEL c, void *pb) { (void)c; if (!pb) { objc_release(self); return 0; } self = MSG0(id, self, "init"); if (self) pset(self, "cgl", MSG(id, (id)kls("NSValue"), "valueWithPointer:", pb)); return self; }
static void *pb_cgl(id self, SEL c) { (void)c; return block_of(pget(self, "cgl")); }
static i32 pb_w(id self, SEL c) { (void)c; return (i32)pgi(self, "w", 0); }
static i32 pb_h(id self, SEL c) { (void)c; return (i32)pgi(self, "h", 0); }
static u32 pb_target(id self, SEL c) { (void)c; return (u32)pgi(self, "target", 0); }
static u32 pb_fmt(id self, SEL c) { (void)c; return (u32)pgi(self, "fmt", 0); }
static i32 pb_level(id self, SEL c) { (void)c; return (i32)pgi(self, "maxLevel", 0); }

/* ================================================================ NSRefreshController e sessões */
OP(rcTint, "tint") CP(rcTitle, "title")
static BOOL rc_refreshing(id self, SEL c) { (void)c; return pgi(self, "refreshing", 0) != 0; }
static void rc_begin(id self, SEL c) { (void)c; if (pgi(self, "refreshing", 0)) return; psi(self, "refreshing", 1); send_action(self); }
static void rc_end(id self, SEL c) { (void)c; psi(self, "refreshing", 0); }
static void sie_cancel(id self, SEL c) {
    (void)c;
    if (pgi(self, "cancelled", 0)) return;
    psi(self, "cancelled", 1);
    void *b = block_of(pget(self, "onCancel"));
    if (b) ((void (*)(void *, id))block_fn(b))(b, self);
}
static BOOL sie_cancelled(id self, SEL c) { (void)c; return pgi(self, "cancelled", 0) != 0; }
/* NSSharingCollaborationModeRestriction (NSSharingCollaborationMode: SendCopy 0, Collaborate 1) */
static id scr_init_full(id self, SEL c, i64 mode, id title, id msg, id dismiss, id recovery, id url) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    psi(self, "mode", mode); pcopy(self, "title", title); pcopy(self, "msg", msg); pcopy(self, "dismiss", dismiss);
    pcopy(self, "recovery", recovery); pcopy(self, "url", url);
    return self;
}
static id scr_init(id self, SEL c, i64 mode) { return scr_init_full(self, c, mode, 0, 0, 0, 0, 0); }
static id scr_init_alert(id self, SEL c, i64 mode, id t, id m) { return scr_init_full(self, c, mode, t, m, 0, 0, 0); }
static id scr_init_dismiss(id self, SEL c, i64 mode, id t, id m, id d) { return scr_init_full(self, c, mode, t, m, d, 0, 0); }
static i64 scr_mode(id self, SEL c) { (void)c; return pgi(self, "mode", 0); }
static id scr_title(id self, SEL c) { (void)c; return pget(self, "title"); }
static id scr_msg(id self, SEL c) { (void)c; return pget(self, "msg"); }
static id scr_dismiss(id self, SEL c) { (void)c; return pget(self, "dismiss"); }
static id scr_recovery(id self, SEL c) { (void)c; return pget(self, "recovery"); }
static id scr_url(id self, SEL c) { (void)c; return pget(self, "url"); }
static BOOL scr_secure(id k, SEL c) { (void)k; (void)c; return YES; }
static void scr_encode(id self, SEL c, id coder) {
    (void)c;
    if (!coder || !responds(coder, "encodeObject:forKey:")) return;
    MSG(void, coder, "encodeInteger:forKey:", pgi(self, "mode", 0), cx_str("disabledMode"));
    const char *k[] = {"title", "msg", "dismiss", "recovery", "url"};
    for (int i = 0; i < 5; i++) MSG(void, coder, "encodeObject:forKey:", pget(self, k[i]), cx_str(k[i]));
}
static id scr_init_coder(id self, SEL c, id coder) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self || !coder || !responds(coder, "decodeObjectForKey:")) return self;
    psi(self, "mode", MSG(i64, coder, "decodeIntegerForKey:", cx_str("disabledMode")));
    const char *k[] = {"title", "msg", "dismiss", "recovery", "url"};
    for (int i = 0; i < 5; i++) pcopy(self, k[i], MSG(id, coder, "decodeObjectForKey:", cx_str(k[i])));
    return self;
}

/* ================================================================ Writing Tools e NSTextPreview */
static id tp_init_full(id self, SEL c, void *img, R frame, id rects) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    if (img) { CGImageRetain(img); pset(self, "img", MSG(id, (id)kls("NSValue"), "valueWithPointer:", img)); }
    pset(self, "frame", MSG(id, (id)kls("NSValue"), "valueWithRect:", frame));
    pcopy(self, "rects", rects);
    return self;
}
static id tp_init(id self, SEL c, void *img, R frame) {
    id r = MSG(id, (id)kls("NSValue"), "valueWithRect:", frame);
    return tp_init_full(self, c, img, frame, MSG(id, (id)kls("NSArray"), "arrayWithObject:", r));
}
static void *tp_image(id self, SEL c) { (void)c; return block_of(pget(self, "img")); }
static R tp_frame(id self, SEL c) { (void)c; id v = pget(self, "frame"); return v ? ((R (*)(id, SEL))objc_msgSend_stret)(v, sl("rectValue")) : (R){0, 0, 0, 0}; }
static id tp_rects(id self, SEL c) { (void)c; id r = pget(self, "rects"); return r ? r : MSG0(id, (id)kls("NSArray"), "array"); }
static void tp_dealloc(id self, SEL c) {
    (void)c;
    void *img = block_of(pget(self, "img"));
    if (img) CGImageRelease(img);
    ((void (*)(id, SEL))super_imp("NSObject", "dealloc"))(self, sl("dealloc"));
}
/* parâmetros de animação: duração e atraso padrão do AppKit para as transições do Writing Tools */
static id wap_init(id self, SEL c) { (void)c; self = ((id (*)(id, SEL))super_imp("NSObject", "init"))(self, sl("init")); if (self) { psd(self, "duration", 0.25); psd(self, "delay", 0); } return self; }
static double wap_duration(id self, SEL c) { (void)c; return pgd(self, "duration", 0.25); }
static double wap_delay(id self, SEL c) { (void)c; return pgd(self, "delay", 0); }
static void *wap_progress(id self, SEL c) { (void)c; return block_of(pget(self, "progress")); }
static void wap_set_progress(id self, SEL c, void *b) { (void)c; block_store(self, "progress", b); }
static void *wap_completion(id self, SEL c) { (void)c; return block_of(pget(self, "completion")); }
static void wap_set_completion(id self, SEL c, void *b) { (void)c; block_store(self, "completion", b); }
static id wtc_init(id self, SEL c, id str, RG r) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    pcopy(self, "str", str ? str : objc_autorelease(MSG0(id, MSG0(id, (id)kls("NSAttributedString"), "alloc"), "init")));
    u64 len = str ? MSG0(u64, str, "length") : 0;
    if (r.loc > len) r.loc = len;
    if (r.loc + r.len > len) r.len = len - r.loc;
    psi(self, "loc", (i64)r.loc); psi(self, "len", (i64)r.len);
    id uuid = kls("NSUUID") ? MSG0(id, (id)kls("NSUUID"), "UUID") : 0;
    pset(self, "uuid", uuid);
    return self;
}
static id wtc_str(id self, SEL c) { (void)c; return pget(self, "str"); }
static RG wtc_range(id self, SEL c) { (void)c; return (RG){(u64)pgi(self, "loc", 0), (u64)pgi(self, "len", 0)}; }
/* sem Writing Tools no mOS, ninguém estreita o trecho: o resolvido é o pedido */
static RG wtc_resolved(id self, SEL c) { (void)c; id l = pget(self, "rloc"); return l ? (RG){(u64)pgi(self, "rloc", 0), (u64)pgi(self, "rlen", 0)} : wtc_range(self, 0); }
static id wtc_uuid(id self, SEL c) { (void)c; return pget(self, "uuid"); }

/* ================================================================ registro */
void cx_appkit_sdk_objs_init(void) {
    cx_class_t *k;
    k = ensure(&NSUserInterfaceCompressionOptions_c, &NSUserInterfaceCompressionOptions_m, "NSUserInterfaceCompressionOptions", "NSObject");
    ADD(k, "init", uco_init); ADD(k, "initWithIdentifier:", uco_init_ident); ADD(k, "initWithCompressionOptions:", uco_init_options);
    ADD(k, "initWithCoder:", uco_init_coder); ADD(k, "encodeWithCoder:", uco_encode); ADD(k, "copyWithZone:", copy_zone_self);
    ADD(k, "containsOptions:", uco_contains); ADD(k, "intersectsOptions:", uco_intersects); ADD(k, "isEmpty", uco_empty);
    ADD(k, "optionsByAddingOptions:", uco_adding); ADD(k, "optionsByRemovingOptions:", uco_removing);
    ADD(k, "isEqual:", uco_equal); ADD(k, "hash", uco_hash); ADD(k, "description", uco_desc);
    CADD(k, "hideImagesOption", uco_hide_images); CADD(k, "hideTextOption", uco_hide_text); CADD(k, "reduceMetricsOption", uco_reduce);
    CADD(k, "breakEqualWidthsOption", uco_break); CADD(k, "standardOptions", uco_standard);
    k = ensure(&NSViewCornerRadius_c, &NSViewCornerRadius_m, "NSViewCornerRadius", "NSObject");
    CADD(k, "fixedRadius:", cr_fixed); CADD(k, "containerConcentricRadiusWithMinimum:", cr_concentric_min); CADD(k, "containerConcentricRadius", cr_concentric);
    ADD(k, "copyWithZone:", copy_zone_self); ADD(k, "isEqual:", cr_equal);
    k = ensure(&NSViewCornerConfiguration_c, &NSViewCornerConfiguration_m, "NSViewCornerConfiguration", "NSObject");
    CADD(k, "configurationWithRadius:", cc_radius); CADD(k, "configurationWithUniformRadius:", cc_radius);
    CADD(k, "configurationWithTopLeftRadius:topRightRadius:bottomLeftRadius:bottomRightRadius:", cc_four);
    CADD(k, "configurationWithUniformRadius:topLeftRadius:topRightRadius:bottomLeftRadius:bottomRightRadius:", cc_uniform_four);
    CADD(k, "configurationWithUniformTopRadius:bottomRadius:", cc_top_bottom); CADD(k, "configurationWithUniformLeftRadius:rightRadius:", cc_left_right);
    CADD(k, "configurationWithUniformTopRadius:bottomLeftRadius:bottomRightRadius:", cc_top_bl_br);
    CADD(k, "configurationWithUniformBottomRadius:topLeftRadius:topRightRadius:", cc_bottom_tl_tr);
    CADD(k, "configurationWithUniformLeftRadius:topRightRadius:bottomRightRadius:", cc_left_tr_br);
    CADD(k, "configurationWithUniformRightRadius:topLeftRadius:bottomLeftRadius:", cc_right_tl_bl);
    CADD(k, "capsuleCornerConfiguration", cc_capsule); CADD(k, "capsuleCornerConfigurationWithMaximumRadius:", cc_capsule_max);
    ADD(k, "copyWithZone:", copy_zone_self); ADD(k, "_radiiForSize:inset:", cc_radii_for_size);
    k = ensure(&NSViewCornerRadii_c, &NSViewCornerRadii_m, "NSViewCornerRadii", "NSObject");
    ADD(k, "topLeft", rd_tl); ADD(k, "topRight", rd_tr); ADD(k, "bottomLeft", rd_bl); ADD(k, "bottomRight", rd_br);
    ADD(k, "copyWithZone:", copy_zone_self); ADD(k, "isEqual:", rd_equal);
    k = ensure(&NSViewLayoutRegion_c, &NSViewLayoutRegion_m, "NSViewLayoutRegion", "NSObject");
    CADD(k, "safeAreaLayoutRegionWithCornerAdaptation:", lr_safe); CADD(k, "marginsLayoutRegionWithCornerAdaptation:", lr_margins);
    ADD(k, "copyWithZone:", copy_zone_self);
    /* NSView: regiões de layout e configuração de cantos (só onde a view ainda não responde) */
    cx_class_t *v = kls("NSView");
    if (v) {
        if (!cx_responds(v, sl("edgeInsetsForLayoutRegion:"))) ADD(v, "edgeInsetsForLayoutRegion:", v_insets_region);
        if (!cx_responds(v, sl("rectForLayoutRegion:"))) ADD(v, "rectForLayoutRegion:", v_rect_region);
        if (!cx_responds(v, sl("layoutGuideForLayoutRegion:"))) ADD(v, "layoutGuideForLayoutRegion:", v_guide_region);
        if (!cx_responds(v, sl("cornerConfiguration"))) { ADD(v, "cornerConfiguration", v_corner_config); ADD(v, "setCornerConfiguration:", v_set_corner_config); }
        if (!cx_responds(v, sl("effectiveCornerRadii"))) ADD(v, "effectiveCornerRadii", v_effective_radii);
        if (!cx_responds(v, sl("viewDidChangeEffectiveCornerRadii"))) ADD(v, "viewDidChangeEffectiveCornerRadii", v_did_change_radii);
    }
    k = ensure(&NSScrollEdgeEffectStyle_c, &NSScrollEdgeEffectStyle_m, "NSScrollEdgeEffectStyle", "NSObject");
    CADD(k, "automaticStyle", ses_auto); CADD(k, "softStyle", ses_soft); CADD(k, "hardStyle", ses_hard); ADD(k, "description", ses_desc);
    k = ensure(&NSItemBadge_c, &NSItemBadge_m, "NSItemBadge", "NSObject");
    CADD(k, "badgeWithCount:", ib_count); CADD(k, "badgeWithText:", ib_text); CADD(k, "indicatorBadge", ib_indicator); ADD(k, "text", ib_get_text);
    k = ensure(&NSBackgroundExtensionView_c, &NSBackgroundExtensionView_m, "NSBackgroundExtensionView", "NSView");
    ADD(k, "initWithFrame:", bev_init_frame); ADD(k, "contentView", bev_content); ADD(k, "setContentView:", bev_set_content);
    ADD(k, "automaticallyPlacesContentView", bev_auto); ADD(k, "setAutomaticallyPlacesContentView:", bev_set_auto);
    ADD(k, "layout", bev_layout); ADD(k, "drawRect:", bev_draw);
    k = ensure(&NSScrubberArrangedView_c, &NSScrubberArrangedView_m, "NSScrubberArrangedView", "NSView");
    ADD(k, "isSelected", sav_selected); ADD(k, "setSelected:", sav_set_selected); ADD(k, "isHighlighted", sav_highlighted);
    ADD(k, "setHighlighted:", sav_set_highlighted); ADD(k, "applyLayoutAttributes:", sav_apply);
    k = ensure(&NSPickerTouchBarItem_c, &NSPickerTouchBarItem_m, "NSPickerTouchBarItem", "NSTouchBarItem");
    CADD(k, "pickerTouchBarItemWithIdentifier:labels:selectionMode:target:action:", pk_with_labels);
    CADD(k, "pickerTouchBarItemWithIdentifier:images:selectionMode:target:action:", pk_with_images);
    PROP(k, "controlRepresentation", "setControlRepresentation:", pkRep); PROP(k, "collapsedRepresentationLabel", "setCollapsedRepresentationLabel:", pkCollLabel);
    PROP(k, "collapsedRepresentationImage", "setCollapsedRepresentationImage:", pkCollImage); PROP(k, "selectionColor", "setSelectionColor:", pkSelColor);
    PROP(k, "selectionMode", "setSelectionMode:", pkMode); ADD(k, "selectedIndex", pk_selected); ADD(k, "setSelectedIndex:", pk_set_selected);
    ADD(k, "numberOfOptions", pk_n); ADD(k, "setNumberOfOptions:", pk_set_n); ADD(k, "setImage:atIndex:", pk_set_image); ADD(k, "imageAtIndex:", pk_image);
    ADD(k, "setLabel:atIndex:", pk_set_label); ADD(k, "labelAtIndex:", pk_label); ADD(k, "setEnabled:atIndex:", pk_set_enabled_at);
    ADD(k, "isEnabledAtIndex:", pk_enabled_at); PROP(k, "isEnabled", "setEnabled:", tbEnabled);
    ADD(k, "target", g_target); ADD(k, "setTarget:", s_target); ADD(k, "action", g_action); ADD(k, "setAction:", s_action);
    ADD(k, "customizationLabel", tb_custom_label); ADD(k, "setCustomizationLabel:", tb_set_custom_label); ADD(k, "_chooseOptionAtIndex:", pk_choose);
    k = ensure(&NSStepperTouchBarItem_c, &NSStepperTouchBarItem_m, "NSStepperTouchBarItem", "NSTouchBarItem");
    CADD(k, "stepperTouchBarItemWithIdentifier:formatter:", st_formatter); CADD(k, "stepperTouchBarItemWithIdentifier:drawingHandler:", st_drawing);
    ADD(k, "maxValue", st_max); ADD(k, "setMaxValue:", st_set_max); ADD(k, "minValue", st_min); ADD(k, "setMinValue:", st_set_min);
    ADD(k, "increment", st_inc); ADD(k, "setIncrement:", st_set_inc); ADD(k, "value", st_value); ADD(k, "setValue:", st_set_value);
    ADD(k, "target", g_target); ADD(k, "setTarget:", s_target); ADD(k, "action", g_action); ADD(k, "setAction:", s_action);
    ADD(k, "customizationLabel", tb_custom_label); ADD(k, "setCustomizationLabel:", tb_set_custom_label);
    ADD(k, "_step:", st_step); ADD(k, "_displayString", st_display); ADD(k, "_drawInRect:", st_draw);
    k = ensure(&NSAlignmentFeedbackFilter_c, &NSAlignmentFeedbackFilter_m, "NSAlignmentFeedbackFilter", "NSObject");
    CADD(k, "inputEventMask", aff_mask); ADD(k, "updateWithEvent:", aff_update_event); ADD(k, "updateWithPanRecognizer:", aff_update_pan);
    ADD(k, "alignmentFeedbackTokenForMovementInView:previousPoint:alignedPoint:defaultPoint:", aff_move);
    ADD(k, "alignmentFeedbackTokenForHorizontalMovementInView:previousX:alignedX:defaultX:", aff_h);
    ADD(k, "alignmentFeedbackTokenForVerticalMovementInView:previousY:alignedY:defaultY:", aff_v);
    ADD(k, "performFeedback:performanceTime:", aff_perform);
    k = ensure(&NSInputServer_c, &NSInputServer_m, "NSInputServer", "NSObject");
    ADD(k, "initWithDelegate:name:", is_init); ADD(k, "insertText:client:", is_insert_text); ADD(k, "wantsToHandleMouseEvents", is_mouse);
    ADD(k, "wantsToInterpretAllKeystrokes", is_all_keys); ADD(k, "canBeDisabled", is_can_be_disabled); ADD(k, "wantsToDelayTextChangeNotifications", is_delay);
    ADD(k, "terminate:", is_terminate); ADD(k, "inputClientBecomeActive:", is_activate); ADD(k, "inputClientResignActive:", is_deactivate);
    k = ensure(&NSTextSelectionManager_c, &NSTextSelectionManager_m, "NSTextSelectionManager", "NSObject");
    PROP(k, "textSelectionMode", "setTextSelectionMode:", tsmMode); ADD(k, "delegate", tsm_delegate); ADD(k, "setDelegate:", tsm_set_delegate);
    PROP(k, "textSelectionDataSource", "setTextSelectionDataSource:", tsmSource); ADD(k, "gesturesForFailureRequirements", tsm_gestures);
    k = ensure(&NSColorPicker_c, &NSColorPicker_m, "NSColorPicker", "NSObject");
    ADD(k, "initWithPickerMask:colorPanel:", cp_init); ADD(k, "colorPanel", cp_panel); ADD(k, "provideNewButtonImage", cp_button_image);
    ADD(k, "insertNewButtonImage:in:", cp_insert_image); ADD(k, "viewSizeChanged:", cp_size_changed); ADD(k, "attachColorList:", cp_attach);
    ADD(k, "detachColorList:", cp_detach); ADD(k, "setMode:", cp_set_mode); ADD(k, "buttonToolTip", cp_tooltip); ADD(k, "minContentSize", cp_min_size);
    ADD(k, "currentMode", cp_ident); ADD(k, "supportsMode:", cp_supports_mode);
    k = ensure(&NSMovie_c, &NSMovie_m, "NSMovie", "NSObject");
    ADD(k, "init", mv_init); ADD(k, "initWithMovie:", mv_init_movie); ADD(k, "initWithCoder:", mv_init_coder); ADD(k, "QTMovie", mv_qt); ADD(k, "encodeWithCoder:", mv_encode);
    k = ensure(&NSOpenGLPixelBuffer_c, &NSOpenGLPixelBuffer_m, "NSOpenGLPixelBuffer", "NSObject");
    ADD(k, "initWithTextureTarget:textureInternalFormat:textureMaxMipMapLevel:pixelsWide:pixelsHigh:", pb_init);
    ADD(k, "initWithCGLPBufferObj:", pb_init_cgl); ADD(k, "CGLPBufferObj", pb_cgl); ADD(k, "pixelsWide", pb_w); ADD(k, "pixelsHigh", pb_h);
    ADD(k, "textureTarget", pb_target); ADD(k, "textureInternalFormat", pb_fmt); ADD(k, "textureMaxMipMapLevel", pb_level);
    k = ensure(&NSRefreshController_c, &NSRefreshController_m, "NSRefreshController", "NSObject");
    ADD(k, "isRefreshing", rc_refreshing); PROP(k, "tintColor", "setTintColor:", rcTint); PROP(k, "attributedTitle", "setAttributedTitle:", rcTitle);
    ADD(k, "target", g_target); ADD(k, "setTarget:", s_target); ADD(k, "action", g_action); ADD(k, "setAction:", s_action);
    ADD(k, "beginRefreshing", rc_begin); ADD(k, "endRefreshing", rc_end);
    k = ensure(&NSStatusItemExpandedInterfaceSession_c, &NSStatusItemExpandedInterfaceSession_m, "NSStatusItemExpandedInterfaceSession", "NSObject");
    ADD(k, "cancel", sie_cancel); ADD(k, "_isCancelled", sie_cancelled);
    k = ensure(&NSSharingCollaborationModeRestriction_c, &NSSharingCollaborationModeRestriction_m, "NSSharingCollaborationModeRestriction", "NSObject");
    ADD(k, "initWithDisabledMode:", scr_init); ADD(k, "initWithDisabledMode:alertTitle:alertMessage:", scr_init_alert);
    ADD(k, "initWithDisabledMode:alertTitle:alertMessage:alertDismissButtonTitle:", scr_init_dismiss);
    ADD(k, "initWithDisabledMode:alertTitle:alertMessage:alertDismissButtonTitle:alertRecoverySuggestionButtonTitle:alertRecoverySuggestionButtonLaunchURL:", scr_init_full);
    ADD(k, "disabledMode", scr_mode); ADD(k, "alertTitle", scr_title); ADD(k, "alertMessage", scr_msg); ADD(k, "alertDismissButtonTitle", scr_dismiss);
    ADD(k, "alertRecoverySuggestionButtonTitle", scr_recovery); ADD(k, "alertRecoverySuggestionButtonLaunchURL", scr_url);
    ADD(k, "copyWithZone:", copy_zone_self); ADD(k, "encodeWithCoder:", scr_encode); ADD(k, "initWithCoder:", scr_init_coder);
    CADD(k, "supportsSecureCoding", scr_secure);
    /* NSWorkspaceAuthorization: só se obtém do NSWorkspace (requestAuthorizationOfType:completionHandler:); sem
     * métodos públicos próprios */
    ensure(&NSWorkspaceAuthorization_c, &NSWorkspaceAuthorization_m, "NSWorkspaceAuthorization", "NSObject");
    k = ensure(&NSTextPreview_c, &NSTextPreview_m, "NSTextPreview", "NSObject");
    ADD(k, "initWithSnapshotImage:presentationFrame:candidateRects:", tp_init_full); ADD(k, "initWithSnapshotImage:presentationFrame:", tp_init);
    ADD(k, "previewImage", tp_image); ADD(k, "presentationFrame", tp_frame); ADD(k, "candidateRects", tp_rects); ADD(k, "dealloc", tp_dealloc);
    k = ensure(&NSWritingToolsCoordinatorAnimationParameters_c, &NSWritingToolsCoordinatorAnimationParameters_m, "NSWritingToolsCoordinatorAnimationParameters", "NSObject");
    ADD(k, "init", wap_init); ADD(k, "duration", wap_duration); ADD(k, "delay", wap_delay);
    ADD(k, "progressHandler", wap_progress); ADD(k, "setProgressHandler:", wap_set_progress);
    ADD(k, "completionHandler", wap_completion); ADD(k, "setCompletionHandler:", wap_set_completion);
    k = ensure(&NSWritingToolsCoordinatorContext_c, &NSWritingToolsCoordinatorContext_m, "NSWritingToolsCoordinatorContext", "NSObject");
    ADD(k, "initWithAttributedString:range:", wtc_init); ADD(k, "attributedString", wtc_str); ADD(k, "range", wtc_range);
    ADD(k, "resolvedRange", wtc_resolved); ADD(k, "identifier", wtc_uuid);
}
