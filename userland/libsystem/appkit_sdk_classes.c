/*
 * mOS libSystem — classes públicas do AppKit do SDK que o libSystem ainda não tinha (onda 2 de cobertura), parte 1:
 *   Controles e janelas: NSFormCell (NSActionCell: título à esquerda e campo à direita) e NSForm (NSMatrix de uma
 *     coluna de NSFormCell, com edição por um NSTextField posto sobre o campo), NSDrawer (painel filho preso a uma
 *     borda da janela-mãe, com estados, delegate e notificações).
 *   Imagem: NSCachedImageRep (bitmap fora da tela, ou a cópia de um retângulo de uma janela).
 *   Coleção: NSCollectionViewLayoutInvalidationContext, NSCollectionViewUpdateItem, NSCollectionViewTransitionLayout
 *     (interpola os atributos de dois layouts pelo progresso).
 *   Diffable: _NSDiffableDataSourceSnapshot (a classe ObjC por trás do NSDiffableDataSourceSnapshot: seções e itens
 *     em ordem, com inserir/apagar/mover/recarregar), NSCollectionViewDiffableDataSource e
 *     NSTableViewDiffableDataSource (fontes de dados que servem o snapshot pelos blocos do app).
 *   Bindings e nib: NSBindingSelectionMarker, NSDictionaryControllerKeyValuePair, NSNibConnector,
 *     NSNibOutletConnector e NSNibControlConnector (KVC e alvo/ação, como o carregador de nib faz).
 *   Documento e PDF: NSPersistentDocument (NSDocument sobre o Core Data do mOS), NSPDFInfo, NSPDFPanel (pede o
 *     destino num NSSavePanel).
 * O resto das classes da onda está em appkit_sdk_objs.c (cx_appkit_sdk_objs_init, chamado daqui).
 * Registro: cx_appkit_sdk_init(), chamado do cx_appkit_input_init antes do cx_appkit_more2_init (o
 * NSCollectionViewFlowLayoutInvalidationContext de lá herda do contexto daqui).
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
const char *sel_getName(SEL s);
const char *class_getName(cx_class_t *c);
cx_class_t *class_getSuperclass(cx_class_t *c);
id cx_color(double r, double g, double b, double a);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
extern id NSApp;
extern id NSFontAttributeName, NSForegroundColorAttributeName;

typedef struct { double x, y; } P;
typedef struct { double w, h; } S;
typedef struct { double x, y, w, h; } R;
void NSRectFill(R r);
void NSFrameRect(R r);
#define NOT_FOUND ((i64)0x7fffffffffffffffLL)   /* NSNotFound */

#define K(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
K(NSFormCell) K(NSForm) K(NSDrawer) K(NSCachedImageRep) K(NSCollectionViewLayoutInvalidationContext)
K(NSCollectionViewUpdateItem) K(NSCollectionViewTransitionLayout) K(_NSDiffableDataSourceSnapshot)
K(NSCollectionViewDiffableDataSource) K(NSTableViewDiffableDataSource) K(NSBindingSelectionMarker)
K(NSDictionaryControllerKeyValuePair) K(NSNibConnector) K(NSNibOutletConnector) K(NSNibControlConnector)
K(NSPersistentDocument) K(NSPDFInfo) K(NSPDFPanel)
/* o nome público do snapshot: subclasse sem símbolo próprio (o SDK só exporta a classe com sublinhado) */
static cx_class_t snap_pub_c, snap_pub_m;

static cx_class_t *kls(const char *n) { return cx_class_named(n); }
static SEL sl(const char *n) { return sel_registerName(n); }
static BOOL responds(id o, const char *s) { return o && cx_responds(object_getClass(o), sl(s)); }
static R msg_rect(id o, const char *s) { return ((R (*)(id, SEL))objc_msgSend_stret)(o, sl(s)); }
static S msg_size(id o, const char *s) { return ((S (*)(id, SEL))objc_msgSend)(o, sl(s)); }
static IMP super_imp(const char *cls, const char *s) { return class_getMethodImplementation(kls(cls), sl(s)); }
static void redraw(id v) { if (v && responds(v, "setNeedsDisplay:")) MSG(void, v, "setNeedsDisplay:", (BOOL)YES); }
static id arr(void) { return MSG0(id, (id)kls("NSMutableArray"), "array"); }
static id mdict(void) { return MSG0(id, (id)kls("NSMutableDictionary"), "dictionary"); }
static u64 count(id a) { return a ? MSG0(u64, a, "count") : 0; }
static id at(id a, u64 i) { return MSG(id, a, "objectAtIndex:", i); }
static id nsval_size(S z) { return MSG(id, (id)kls("NSValue"), "valueWithSize:", z); }
static id nsval_rect(R r) { return MSG(id, (id)kls("NSValue"), "valueWithRect:", r); }
static id nsval_point(P p) { return MSG(id, (id)kls("NSValue"), "valueWithPoint:", p); }
static S size_of(id v, S d) { return v ? ((S (*)(id, SEL))objc_msgSend)(v, sl("sizeValue")) : d; }
static R rect_of(id v, R d) { return v ? ((R (*)(id, SEL))objc_msgSend_stret)(v, sl("rectValue")) : d; }
static P point_of(id v, P d) { return v ? ((P (*)(id, SEL))objc_msgSend)(v, sl("pointValue")) : d; }

/* ---- propriedades por objeto num dicionário associado */
static char k_props, k_weak, k_weak2;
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
/* referências fracas (delegate, alvo, janela-mãe): associação sem retenção */
static id wget(id o) { return objc_getAssociatedObject(o, &k_weak); }
static void wset(id o, id v) { objc_setAssociatedObject(o, &k_weak, v, 0); }
static id wget2(id o) { return objc_getAssociatedObject(o, &k_weak2); }
static void wset2(id o, id v) { objc_setAssociatedObject(o, &k_weak2, v, 0); }
/* blocos guardados num NSValue (cópia no heap) */
static void *block_fn(void *b) { return *(void **)((u8 *)b + 16); }
static id block_box(void *b) { return b ? MSG(id, (id)kls("NSValue"), "valueWithPointer:", _Block_copy(b)) : 0; }
static void *block_of(id v) { return v ? MSG0(void *, v, "pointerValue") : 0; }
static void block_store(id o, const char *k, void *b) {
    void *old = block_of(pget(o, k));
    pset(o, k, block_box(b));
    if (old) _Block_release(old);
}
static id ret_self(id s, SEL c) { (void)c; return s; }
static id copy_zone_self(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }

/* getter/setter genéricos */
#define OP(fn, key) static id g_##fn(id self, SEL c) { (void)c; return pget(self, key); } static void s_##fn(id self, SEL c, id v) { (void)c; pset(self, key, v); }
#define CP(fn, key) static id g_##fn(id self, SEL c) { (void)c; return pget(self, key); } static void s_##fn(id self, SEL c, id v) { (void)c; pcopy(self, key, v); }
#define IP(fn, key, def) static i64 g_##fn(id self, SEL c) { (void)c; return pgi(self, key, def); } static void s_##fn(id self, SEL c, i64 v) { (void)c; psi(self, key, v); }
#define DP(fn, key, def) static double g_##fn(id self, SEL c) { (void)c; return pgd(self, key, def); } static void s_##fn(id self, SEL c, double v) { (void)c; psd(self, key, v); }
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

/* ---- texto */
static id sysfont(double sz) { return MSG(id, (id)kls("NSFont"), "systemFontOfSize:", sz); }
static id attrs(id font, id color) {
    id d = mdict();
    MSG(void, d, "setObject:forKey:", font ? font : sysfont(13), NSFontAttributeName);
    MSG(void, d, "setObject:forKey:", color ? color : cx_color(0, 0, 0, 1), NSForegroundColorAttributeName);
    return d;
}
static S text_size(id s, id at_) { return s ? ((S (*)(id, SEL, id))objc_msgSend)(s, sl("sizeWithAttributes:"), at_) : (S){0, 0}; }
static void draw_text(id s, R box, int align, id at_) {
    if (!s || !MSG0(u64, s, "length")) return;
    S z = text_size(s, at_);
    double x = box.x + (align == 1 ? box.w - z.w : align == 2 ? (box.w - z.w) / 2 : 0);
    if (x < box.x) x = box.x;
    ((void (*)(id, SEL, R, id))objc_msgSend)(s, sl("drawInRect:withAttributes:"), (R){x, box.y + (box.h - z.h) / 2, box.w - (x - box.x), z.h}, at_);
}

/* ================================================================ NSFormCell
 * Título (rótulo) à esquerda numa coluna de titleWidth, campo de texto à direita. O valor é o stringValue do NSCell;
 * o título é separado (no NSCell comum, título e valor são o mesmo texto). */
#define FC_GAP 4.0
static id fc_setup(id self) {
    if (!self) return 0;
    if (!pget(self, "title")) pset(self, "title", cx_str("Field:"));
    if (responds(self, "setEditable:")) MSG(void, self, "setEditable:", (BOOL)YES);
    if (responds(self, "setBezeled:")) MSG(void, self, "setBezeled:", (BOOL)YES);
    return self;
}
static id fc_init(id self, SEL c) { (void)c; return fc_setup(((id (*)(id, SEL, id))super_imp("NSActionCell", "initTextCell:"))(self, sl("initTextCell:"), cx_str(""))); }
static id fc_init_text(id self, SEL c, id s) { (void)c; return fc_setup(((id (*)(id, SEL, id))super_imp("NSActionCell", "initTextCell:"))(self, sl("initTextCell:"), s ? s : cx_str(""))); }
static id fc_init_image(id self, SEL c, id img) { (void)img; return fc_init(self, c); }   /* NSFormCell é só de texto */
static id fc_init_coder(id self, SEL c, id coder) {
    self = fc_init(self, c);
    if (self && coder && responds(coder, "decodeObjectForKey:")) {
        id t = MSG(id, coder, "decodeObjectForKey:", cx_str("NSTitle"));
        if (t) pcopy(self, "title", t);
        id v = MSG(id, coder, "decodeObjectForKey:", cx_str("NSContents"));
        if (v && responds(self, "setStringValue:")) MSG(void, self, "setStringValue:", v);
    }
    return self;
}
static id fc_title(id self, SEL c) { (void)c; id t = pget(self, "title"); return t ? t : cx_str(""); }
static id fc_font(id self) { id f = responds(self, "font") ? MSG0(id, self, "font") : 0; return f ? f : sysfont(13); }
static id fc_title_font(id self, SEL c) { (void)c; id f = pget(self, "titleFont"); return f ? f : fc_font(self); }
static void fc_set_title(id self, SEL c, id t) { (void)c; pcopy(self, "title", t); pset(self, "attributedTitle", 0); redraw(responds(self, "controlView") ? MSG0(id, self, "controlView") : 0); }
static void fc_set_title_font(id self, SEL c, id f) { (void)c; pset(self, "titleFont", f); }
static id fc_attr_title(id self, SEL c) {
    (void)c;
    id a = pget(self, "attributedTitle");
    if (a) return a;
    return objc_autorelease(MSG(id, MSG0(id, (id)kls("NSAttributedString"), "alloc"), "initWithString:attributes:", fc_title(self, 0), attrs(fc_title_font(self, 0), 0)));
}
static void fc_set_attr_title(id self, SEL c, id a) { (void)c; pcopy(self, "attributedTitle", a); pcopy(self, "title", a ? MSG0(id, a, "string") : 0); }
/* "&Nome:" → "Nome:" (o mnemônico não tem uso no Mac) */
static void fc_set_title_mnemonic(id self, SEL c, id s) {
    (void)c;
    if (!s) { fc_set_title(self, 0, 0); return; }
    const char *src = cx_cstr(s);
    u64 n = strlen(src);
    char *b = malloc(n + 1), *o = b;
    if (!b) return;
    for (u64 i = 0; i < n; i++) { if (src[i] == '&' && src[i + 1] != '&') continue; if (src[i] == '&') i++; *o++ = src[i]; }
    *o = 0;
    fc_set_title(self, 0, cx_str(b));
    free(b);
}
/* largura natural do título: texto + respiro; titleWidth fixado pelo app vence */
static double fc_natural_title_w(id self) {
    id a = fc_attr_title(self, 0);
    S z = a ? msg_size(a, "size") : (S){0, 0};
    return z.w > 0 ? z.w + FC_GAP : 0;
}
static double fc_title_w(id self, SEL c) { (void)c; id v = pget(self, "titleWidth"); return v ? MSG0(double, v, "doubleValue") : fc_natural_title_w(self); }
static void fc_set_title_w(id self, SEL c, double w) { (void)c; psd(self, "titleWidth", w < 0 ? 0 : w); }
static double fc_title_w_for(id self, SEL c, S z) { (void)c; double w = fc_title_w(self, 0); return z.w > 0 && w > z.w ? z.w : w; }
IP(fcTitleAlign, "titleAlignment", 1) IP(fcTitleDir, "titleDir", -1) DP(fcPreferredW, "preferredW", -1)
CP(fcPlaceholder, "placeholder") CP(fcPlaceholderAttr, "placeholderAttr")
static BOOL fc_opaque(id self, SEL c) { (void)c; return fc_title_w(self, 0) <= 0 && responds(self, "isBezeled") && MSG0(BOOL, self, "isBezeled"); }
static S fc_cell_size(id self, SEL c) {
    (void)c;
    id at_ = attrs(fc_font(self), 0);
    id v = responds(self, "stringValue") ? MSG0(id, self, "stringValue") : 0;
    S t = text_size(v && MSG0(u64, v, "length") ? v : cx_str("Wg"), at_);
    double field = pgd(self, "preferredW", -1);
    if (field <= 0) field = t.w + 8 < 40 ? 40 : t.w + 8;
    return (S){fc_title_w(self, 0) + field, t.h + 6};
}
static R fc_field_rect(id self, R f) { double tw = fc_title_w_for(self, 0, (S){f.w, f.h}); return (R){f.x + tw, f.y, f.w - tw, f.h}; }
static void fc_draw(id self, SEL c, R f, id view) {
    (void)c; (void)view;
    double tw = fc_title_w_for(self, 0, (S){f.w, f.h});
    BOOL enabled = !responds(self, "isEnabled") || MSG0(BOOL, self, "isEnabled");
    if (tw > 0) {
        id ta = attrs(fc_title_font(self, 0), cx_color(0, 0, 0, enabled ? 1 : 0.4));
        draw_text(fc_title(self, 0), (R){f.x, f.y, tw - FC_GAP, f.h}, (int)pgi(self, "titleAlignment", 1), ta);
    }
    R fr = fc_field_rect(self, f);
    if (fr.w <= 2 || fr.h <= 2) return;
    if (responds(self, "isBezeled") && MSG0(BOOL, self, "isBezeled")) {
        MSG0(void, cx_color(1, 1, 1, 1), "setFill"); NSRectFill(fr);
        MSG0(void, cx_color(0.70, 0.70, 0.72, 1), "set"); NSFrameRect(fr);
    } else if (responds(self, "isBordered") && MSG0(BOOL, self, "isBordered")) { MSG0(void, cx_color(0, 0, 0, 1), "set"); NSFrameRect(fr); }
    id v = responds(self, "stringValue") ? MSG0(id, self, "stringValue") : 0;
    id col = cx_color(0, 0, 0, enabled ? 1 : 0.4);
    if ((!v || !MSG0(u64, v, "length")) && pget(self, "placeholder")) { v = pget(self, "placeholder"); col = cx_color(0, 0, 0, 0.3); }
    i64 align = responds(self, "alignment") ? MSG0(i64, self, "alignment") : 0;
    draw_text(v, (R){fr.x + 3, fr.y, fr.w - 6, fr.h}, (int)align, attrs(fc_font(self), col));
}

/* ================================================================ NSForm
 * Uma coluna de NSFormCell. Os títulos ficam alinhados pela maior largura (o NSForm iguala os titleWidth). Clicar no
 * campo abre um NSTextField por cima dele; Enter ou sair do campo grava o texto na célula e manda a ação. */
static void form_align_titles(id self) {
    id cells = MSG0(id, self, "cells");
    double w = 0;
    for (u64 i = 0; i < count(cells); i++) { id cl = at(cells, i); if (object_getClass(cl) && responds(cl, "titleWidth")) { double tw = fc_natural_title_w(cl); if (tw > w) w = tw; } }
    for (u64 i = 0; i < count(cells); i++) { id cl = at(cells, i); if (responds(cl, "setTitleWidth:")) MSG(void, cl, "setTitleWidth:", w); }
    redraw(self);
}
static id form_setup(id self) {
    if (!self) return 0;
    MSG(void, self, "setCellClass:", (id)&NSFormCell_c);
    MSG(void, self, "setIntercellSpacing:", ((S){0, 8}));
    R b = msg_rect(self, "bounds");
    MSG(void, self, "setCellSize:", ((S){b.w > 0 ? b.w : 200, 22}));
    return self;
}
static id form_init_frame(id self, SEL c, R f) { (void)c; return form_setup(((id (*)(id, SEL, R))super_imp("NSMatrix", "initWithFrame:"))(self, sl("initWithFrame:"), f)); }
static id form_init(id self, SEL c) { return form_init_frame(self, c, (R){0, 0, 200, 22}); }
static id form_init_coder(id self, SEL c, id coder) { (void)coder; return form_init(self, c); }
static id form_cell_at(id self, SEL c, i64 i) { (void)c; return MSG(id, self, "cellAtRow:column:", i, (i64)0); }
static i64 form_n(id self) { return MSG0(i64, self, "numberOfRows"); }
static id form_insert_entry(id self, SEL c, id title, i64 i) {
    (void)c;
    if (i < 0 || i > form_n(self)) return 0;
    if (MSG0(i64, self, "numberOfColumns") == 0 && form_n(self) == 0) {
        /* matriz vazia: a primeira linha cria a coluna */
        id cell = objc_autorelease(MSG0(id, MSG0(id, (id)&NSFormCell_c, "alloc"), "init"));
        MSG(void, cell, "setTitle:", title);
        id cells = MSG(id, (id)kls("NSArray"), "arrayWithObject:", cell);
        MSG(void, self, "addRowWithCells:", cells);
        if (responds(cell, "setControlView:")) MSG(void, cell, "setControlView:", self);
        form_align_titles(self);
        return cell;
    }
    MSG(void, self, "insertRow:", i);
    id cell = form_cell_at(self, 0, i);
    if (cell && responds(cell, "setTitle:")) MSG(void, cell, "setTitle:", title);
    form_align_titles(self);
    return cell;
}
static id form_add_entry(id self, SEL c, id title) { return form_insert_entry(self, c, title, form_n(self)); }
static void form_remove_entry(id self, SEL c, i64 i) { (void)c; if (i >= 0 && i < form_n(self)) { MSG(void, self, "removeRow:", i); form_align_titles(self); } }
static i64 form_index_of_tag(id self, SEL c, i64 tag) {
    (void)c;
    for (i64 i = 0; i < form_n(self); i++) { id cl = form_cell_at(self, 0, i); if (cl && responds(cl, "tag") && MSG0(i64, cl, "tag") == tag) return i; }
    return -1;
}
static i64 form_selected(id self, SEL c) { (void)c; i64 r = MSG0(i64, self, "selectedRow"); return r; }
static void form_each(id self, const char *sel, id obj) {
    for (i64 i = 0; i < form_n(self); i++) { id cl = form_cell_at(self, 0, i); if (cl && responds(cl, sel)) MSG(void, cl, sel, obj); }
    redraw(self);
}
static void form_each_i(id self, const char *sel, i64 v) {
    for (i64 i = 0; i < form_n(self); i++) { id cl = form_cell_at(self, 0, i); if (cl && responds(cl, sel)) MSG(void, cl, sel, v); }
    redraw(self);
}
static void form_each_b(id self, const char *sel, BOOL v) {
    for (i64 i = 0; i < form_n(self); i++) { id cl = form_cell_at(self, 0, i); if (cl && responds(cl, sel)) MSG(void, cl, sel, v); }
    redraw(self);
}
static void form_set_entry_w(id self, SEL c, double w) { (void)c; S z = msg_size(self, "cellSize"); MSG(void, self, "setCellSize:", ((S){w, z.h})); }
static void form_set_spacing(id self, SEL c, double sp) { (void)c; MSG(void, self, "setIntercellSpacing:", ((S){0, sp})); }
static void form_set_bordered(id self, SEL c, BOOL b) { (void)c; form_each_b(self, "setBordered:", b); }
static void form_set_bezeled(id self, SEL c, BOOL b) { (void)c; form_each_b(self, "setBezeled:", b); }
static void form_set_title_align(id self, SEL c, i64 a) { (void)c; form_each_i(self, "setTitleAlignment:", a); }
static void form_set_text_align(id self, SEL c, i64 a) { (void)c; form_each_i(self, "setAlignment:", a); }
static void form_set_title_font(id self, SEL c, id f) { (void)c; form_each(self, "setTitleFont:", f); form_align_titles(self); }
static void form_set_text_font(id self, SEL c, id f) { (void)c; form_each(self, "setFont:", f); }
static void form_set_title_dir(id self, SEL c, i64 d) { (void)c; form_each_i(self, "setTitleBaseWritingDirection:", d); }
static void form_set_text_dir(id self, SEL c, i64 d) { (void)c; form_each_i(self, "setBaseWritingDirection:", d); }
static void form_draw_cell_at(id self, SEL c, i64 i) {
    (void)c;
    id cl = form_cell_at(self, 0, i);
    if (!cl) return;
    R f = ((R (*)(id, SEL, i64, i64))objc_msgSend_stret)(self, sl("cellFrameAtRow:column:"), i, (i64)0);
    MSG(void, cl, "drawWithFrame:inView:", f, self);
}
static void form_set_frame_size(id self, SEL c, S z) {
    (void)c;
    ((void (*)(id, SEL, S))super_imp("NSMatrix", "setFrameSize:"))(self, sl("setFrameSize:"), z);
    S cs = msg_size(self, "cellSize");
    MSG(void, self, "setCellSize:", ((S){z.w, cs.h}));   /* a coluna acompanha a largura do formulário */
}
DP(formPreferredW, "preferredW", -1)
/* ---- edição: um NSTextField sobre o campo da célula */
static cx_class_t form_tgt_c, form_tgt_m;
static void form_end_edit(id self, BOOL commit) {
    id tf = pget(self, "editor");
    if (!tf) return;
    i64 row = pgi(self, "editRow", -1);
    id cl = row >= 0 ? form_cell_at(self, 0, row) : 0;
    if (commit && cl) MSG(void, cl, "setStringValue:", MSG0(id, tf, "stringValue"));
    objc_retain(tf);
    pset(self, "editor", 0);
    MSG0(void, tf, "removeFromSuperview");
    objc_release(tf);
    redraw(self);
    if (commit && cl && responds(self, "sendAction")) MSG0(BOOL, self, "sendAction");
}
static void ft_done(id tgt, SEL c, id sender) { (void)c; (void)sender; id form = wget(tgt); if (form) form_end_edit(form, YES); }
static void form_select_text(id self, SEL c, i64 i) {
    (void)c;
    id cl = form_cell_at(self, 0, i);
    if (!cl) return;
    form_end_edit(self, YES);
    MSG(void, self, "selectCellAtRow:column:", i, (i64)0);
    R f = ((R (*)(id, SEL, i64, i64))objc_msgSend_stret)(self, sl("cellFrameAtRow:column:"), i, (i64)0);
    R fr = fc_field_rect(cl, f);
    id tf = MSG(id, MSG0(id, (id)kls("NSTextField"), "alloc"), "initWithFrame:", fr);
    if (!tf) return;
    id v = MSG0(id, cl, "stringValue");
    MSG(void, tf, "setStringValue:", v ? v : cx_str(""));
    if (responds(cl, "font")) MSG(void, tf, "setFont:", fc_font(cl));
    if (!form_tgt_c.isa) cx_define_class(&form_tgt_c, &form_tgt_m, "_MOSFormFieldTarget", kls("NSObject"), 0), cx_add_method(&form_tgt_c, "cxFormFieldDone:", (void *)ft_done);
    id tgt = pget(self, "editTarget");
    if (!tgt) { tgt = objc_autorelease(cx_alloc_instance(&form_tgt_c)); pset(self, "editTarget", tgt); wset(tgt, self); }
    MSG(void, tf, "setTarget:", tgt);
    MSG(void, tf, "setAction:", sl("cxFormFieldDone:"));
    MSG(void, self, "addSubview:", tf);
    pset(self, "editor", tf);
    psi(self, "editRow", i);
    objc_release(tf);
    id win = MSG0(id, self, "window");
    if (win) MSG(BOOL, win, "makeFirstResponder:", tf);
}
static void form_mouse_down(id self, SEL c, id ev) {
    P w = ((P (*)(id, SEL))objc_msgSend)(ev, sl("locationInWindow"));
    P p = ((P (*)(id, SEL, P, id))objc_msgSend)(self, sl("convertPoint:fromView:"), w, (id)0);
    i64 r = -1, k = -1;
    if (((BOOL (*)(id, SEL, i64 *, i64 *, P))objc_msgSend)(self, sl("getRow:column:forPoint:"), &r, &k, p) && r >= 0) {
        id cl = form_cell_at(self, 0, r);
        R f = ((R (*)(id, SEL, i64, i64))objc_msgSend_stret)(self, sl("cellFrameAtRow:column:"), r, (i64)0);
        BOOL editable = cl && (!responds(cl, "isEditable") || MSG0(BOOL, cl, "isEditable")) && (!responds(cl, "isEnabled") || MSG0(BOOL, cl, "isEnabled"));
        if (editable && p.x >= fc_field_rect(cl, f).x) { form_select_text(self, c, r); return; }
    }
    ((void (*)(id, SEL, id))super_imp("NSMatrix", "mouseDown:"))(self, sl("mouseDown:"), ev);
}

/* ================================================================ NSDrawer
 * Janela sem borda, filha da janela-mãe, colada à borda pedida. NSDrawerState: 0 fechado, 1 abrindo, 2 aberto,
 * 3 fechando (a transição é imediata). NSRectEdge: MinX 0, MinY 1, MaxX 2, MaxY 3. */
extern const void *NSDrawerWillOpenNotification, *NSDrawerDidOpenNotification, *NSDrawerWillCloseNotification, *NSDrawerDidCloseNotification;
static void dr_note(id self, const void *name, const char *dsel) {
    id note = objc_autorelease(cx_note((id)name, self, 0));
    id d = pget(self, "delegateW") ? wget2(self) : 0;
    if (d && responds(d, dsel)) MSG(void, d, dsel, note);
    MSG(void, MSG0(id, (id)kls("NSNotificationCenter"), "defaultCenter"), "postNotification:", note);
}
static BOOL dr_ask(id self, const char *dsel) {
    id d = pget(self, "delegateW") ? wget2(self) : 0;
    return !(d && responds(d, dsel)) || MSG(BOOL, d, dsel, self);
}
static S dr_clamp(id self, S z) {
    S mn = size_of(pget(self, "minSize"), (S){0, 0}), mx = size_of(pget(self, "maxSize"), (S){1e9, 1e9});
    if (z.w < mn.w) z.w = mn.w;
    if (z.h < mn.h) z.h = mn.h;
    if (mx.w > 0 && z.w > mx.w) z.w = mx.w;
    if (mx.h > 0 && z.h > mx.h) z.h = mx.h;
    return z;
}
static R dr_frame(id self, id parent, i64 edge) {
    R pf = msg_rect(parent, "frame");
    S z = dr_clamp(self, size_of(pget(self, "contentSize"), (S){150, 150}));
    double lead = pgd(self, "leading", 0), trail = pgd(self, "trailing", 0);
    switch (edge) {
    case 0: return (R){pf.x - z.w, pf.y + trail, z.w, pf.h - lead - trail};          /* esquerda: o "leading" é o topo */
    case 2: return (R){pf.x + pf.w, pf.y + trail, z.w, pf.h - lead - trail};
    case 1: return (R){pf.x + lead, pf.y - z.h, pf.w - lead - trail, z.h};
    default: return (R){pf.x + lead, pf.y + pf.h, pf.w - lead - trail, z.h};
    }
}
static id dr_init(id self, SEL c, S z, i64 edge) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    pset(self, "contentSize", nsval_size(z));
    psi(self, "preferredEdge", edge);
    psi(self, "edge", edge);
    psi(self, "state", 0);
    return self;
}
static id dr_parent(id self, SEL c) { (void)c; return wget(self); }
static void dr_close(id self, SEL c);
static void dr_set_parent(id self, SEL c, id w) { (void)c; if (pgi(self, "state", 0) && w != wget(self)) dr_close(self, 0); wset(self, w); }
static id dr_content(id self, SEL c) {
    (void)c;
    id v = pget(self, "contentView");
    if (!v) {
        S z = size_of(pget(self, "contentSize"), (S){150, 150});
        v = objc_autorelease(MSG(id, MSG0(id, (id)kls("NSView"), "alloc"), "initWithFrame:", ((R){0, 0, z.w, z.h})));
        pset(self, "contentView", v);
    }
    return v;
}
static void dr_set_content(id self, SEL c, id v) {
    (void)c;
    pset(self, "contentView", v);
    id win = pget(self, "window");
    if (win && v) MSG(void, win, "setContentView:", v);
}
static void dr_open_on(id self, SEL c, i64 edge) {
    (void)c;
    i64 st = pgi(self, "state", 0);
    if (st == 1 || st == 2) return;
    id parent = wget(self);
    if (!parent || !dr_ask(self, "drawerShouldOpen:")) return;
    psi(self, "edge", edge);
    psi(self, "state", 1);
    dr_note(self, NSDrawerWillOpenNotification, "drawerWillOpen:");
    id win = pget(self, "window");
    R f = dr_frame(self, parent, edge);
    if (!win) {
        win = ((id (*)(id, SEL, R, u64, u64, BOOL))objc_msgSend)(MSG0(id, (id)kls("NSWindow"), "alloc"), sl("initWithContentRect:styleMask:backing:defer:"), f, (u64)0, (u64)2, NO);
        if (!win) { psi(self, "state", 0); return; }
        MSG(void, win, "setReleasedWhenClosed:", (BOOL)NO);
        pset(self, "window", win);
        objc_release(win);
    }
    MSG(void, win, "setContentView:", dr_content(self, 0));
    ((void (*)(id, SEL, R, BOOL))objc_msgSend)(win, sl("setFrame:display:"), f, YES);
    MSG(void, parent, "addChildWindow:ordered:", win, (i64)-1);   /* NSWindowBelow: acompanha a mãe, atrás dela */
    MSG(void, win, "orderFront:", (id)0);
    psi(self, "state", 2);
    dr_note(self, NSDrawerDidOpenNotification, "drawerDidOpen:");
}
static void dr_open(id self, SEL c) { dr_open_on(self, c, pgi(self, "preferredEdge", 0)); }
static void dr_close(id self, SEL c) {
    (void)c;
    i64 st = pgi(self, "state", 0);
    if (st == 0 || st == 3) return;
    if (!dr_ask(self, "drawerShouldClose:")) return;
    psi(self, "state", 3);
    dr_note(self, NSDrawerWillCloseNotification, "drawerWillClose:");
    id win = pget(self, "window"), parent = wget(self);
    if (win) {
        if (parent) MSG(void, parent, "removeChildWindow:", win);
        MSG(void, win, "orderOut:", (id)0);
    }
    psi(self, "state", 0);
    dr_note(self, NSDrawerDidCloseNotification, "drawerDidClose:");
}
static void dr_open_s(id self, SEL c, id s) { (void)s; dr_open(self, c); }
static void dr_close_s(id self, SEL c, id s) { (void)s; dr_close(self, c); }
static void dr_toggle(id self, SEL c, id s) { (void)s; i64 st = pgi(self, "state", 0); if (st == 0 || st == 3) dr_open(self, c); else dr_close(self, c); }
static i64 dr_state(id self, SEL c) { (void)c; return pgi(self, "state", 0); }
static i64 dr_edge(id self, SEL c) { (void)c; return pgi(self, "edge", pgi(self, "preferredEdge", 0)); }
IP(drPrefEdge, "preferredEdge", 0)
static id dr_delegate(id self, SEL c) { (void)c; return pget(self, "delegateW") ? wget2(self) : 0; }
static void dr_set_delegate(id self, SEL c, id d) { (void)c; wset2(self, d); psi(self, "delegateW", d != 0); }
static void dr_relayout(id self) { id win = pget(self, "window"), parent = wget(self); if (win && parent && pgi(self, "state", 0) == 2) ((void (*)(id, SEL, R, BOOL))objc_msgSend)(win, sl("setFrame:display:"), dr_frame(self, parent, dr_edge(self, 0)), YES); }
static S dr_content_size(id self, SEL c) { (void)c; return dr_clamp(self, size_of(pget(self, "contentSize"), (S){150, 150})); }
static void dr_set_content_size(id self, SEL c, S z) {
    (void)c;
    id d = dr_delegate(self, 0);
    if (d && responds(d, "drawerWillResizeContents:toSize:")) z = ((S (*)(id, SEL, id, S))objc_msgSend)(d, sl("drawerWillResizeContents:toSize:"), self, z);
    pset(self, "contentSize", nsval_size(z));
    dr_relayout(self);
}
static S dr_min(id self, SEL c) { (void)c; return size_of(pget(self, "minSize"), (S){0, 0}); }
static void dr_set_min(id self, SEL c, S z) { (void)c; pset(self, "minSize", nsval_size(z)); dr_relayout(self); }
static S dr_max(id self, SEL c) { (void)c; return size_of(pget(self, "maxSize"), (S){0, 0}); }
static void dr_set_max(id self, SEL c, S z) { (void)c; pset(self, "maxSize", nsval_size(z)); dr_relayout(self); }
static double dr_lead(id self, SEL c) { (void)c; return pgd(self, "leading", 0); }
static void dr_set_lead(id self, SEL c, double v) { (void)c; psd(self, "leading", v); dr_relayout(self); }
static double dr_trail(id self, SEL c) { (void)c; return pgd(self, "trailing", 0); }
static void dr_set_trail(id self, SEL c, double v) { (void)c; psd(self, "trailing", v); dr_relayout(self); }
static id dr_ax_role(id self, SEL c) { (void)self; (void)c; return cx_str("AXDrawer"); }

/* ================================================================ NSCachedImageRep
 * Os pixels ficam num NSBitmapImageRep (RGBA pré-multiplicado). initWithWindow:rect: copia o retângulo do
 * conteúdo da janela (cacheDisplayInRect: da contentView). */
static id cir_bitmap(double w, double h) {
    i64 pw = (i64)(w + 0.5), ph = (i64)(h + 0.5);
    if (pw < 1) pw = 1;
    if (ph < 1) ph = 1;
    id rep = MSG0(id, (id)kls("NSBitmapImageRep"), "alloc");
    return ((id (*)(id, SEL, u8 **, i64, i64, i64, i64, BOOL, BOOL, id, i64, i64))objc_msgSend)(rep,
        sl("initWithBitmapDataPlanes:pixelsWide:pixelsHigh:bitsPerSample:samplesPerPixel:hasAlpha:isPlanar:colorSpaceName:bytesPerRow:bitsPerPixel:"),
        (u8 **)0, pw, ph, (i64)8, (i64)4, (BOOL)YES, (BOOL)NO, cx_str("NSCalibratedRGBColorSpace"), pw * 4, (i64)32);
}
static id cir_init_size(id self, SEL c, S z, int depth, BOOL separate, BOOL alpha) {
    (void)c; (void)depth; (void)separate;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    id rep = cir_bitmap(z.w, z.h);
    if (!rep) return 0;
    pset(self, "rep", rep);
    objc_release(rep);
    pset(self, "size", nsval_size(z));
    pset(self, "rect", nsval_rect((R){0, 0, z.w, z.h}));
    psi(self, "alpha", alpha);
    return self;
}
static id cir_init_window(id self, SEL c, id win, R r) {
    self = cir_init_size(self, c, (S){r.w, r.h}, 0, NO, YES);
    if (!self) return 0;
    pset(self, "window", win);
    pset(self, "rect", nsval_rect(r));
    id cv = win ? MSG0(id, win, "contentView") : 0;
    if (cv && responds(cv, "cacheDisplayInRect:toBitmapImageRep:"))
        ((void (*)(id, SEL, R, id))objc_msgSend)(cv, sl("cacheDisplayInRect:toBitmapImageRep:"), r, pget(self, "rep"));
    return self;
}
static id cir_window(id self, SEL c) { (void)c; return pget(self, "window"); }
static R cir_rect(id self, SEL c) { (void)c; S z = size_of(pget(self, "size"), (S){0, 0}); return rect_of(pget(self, "rect"), (R){0, 0, z.w, z.h}); }
static S cir_size(id self, SEL c) { (void)c; return size_of(pget(self, "size"), (S){0, 0}); }
static void cir_set_size(id self, SEL c, S z) { (void)c; pset(self, "size", nsval_size(z)); }
static i64 cir_px_w(id self, SEL c) { (void)c; id r = pget(self, "rep"); return r ? MSG0(i64, r, "pixelsWide") : 0; }
static i64 cir_px_h(id self, SEL c) { (void)c; id r = pget(self, "rep"); return r ? MSG0(i64, r, "pixelsHigh") : 0; }
static BOOL cir_has_alpha(id self, SEL c) { (void)c; return pgi(self, "alpha", 1) != 0; }
static id cir_bitmap_rep(id self, SEL c) { (void)c; return pget(self, "rep"); }
static BOOL cir_draw_in(id self, SEL c, R r) {
    (void)c;
    id rep = pget(self, "rep");
    void *cg = rep && responds(rep, "CGImage") ? MSG0(void *, rep, "CGImage") : 0;
    if (!cg) return NO;
    S z = cir_size(self, 0);
    id img = ((id (*)(id, SEL, void *, S))objc_msgSend)(MSG0(id, (id)kls("NSImage"), "alloc"), sl("initWithCGImage:size:"), cg, z);
    if (!img) return NO;
    ((void (*)(id, SEL, R, R, u64, double))objc_msgSend)(img, sl("drawInRect:fromRect:operation:fraction:"), r, (R){0, 0, 0, 0}, (u64)2, 1.0);
    objc_release(img);
    return YES;
}
static BOOL cir_draw(id self, SEL c) { S z = cir_size(self, 0); return cir_draw_in(self, c, (R){0, 0, z.w, z.h}); }
static BOOL cir_draw_at(id self, SEL c, P p) { S z = cir_size(self, 0); return cir_draw_in(self, c, (R){p.x, p.y, z.w, z.h}); }

/* ================================================================ contexto de invalidação e item de atualização */
static id set_new(void) { return MSG0(id, (id)kls("NSMutableSet"), "set"); }
static BOOL ic_everything(id self, SEL c) { (void)c; return pgi(self, "everything", 0) != 0; }
static BOOL ic_counts(id self, SEL c) { (void)c; return pgi(self, "counts", 0) != 0; }
/* o NSCollectionView liga os dois ao invalidar tudo / mudar a fonte de dados (setters privados, como no AppKit) */
static void ic_set_everything(id self, SEL c, BOOL b) { (void)c; psi(self, "everything", b); if (b) psi(self, "counts", 1); }
static void ic_set_counts(id self, SEL c, BOOL b) { (void)c; psi(self, "counts", b); }
static void ic_inv_items(id self, SEL c, id ips) {
    (void)c;
    id s = pget(self, "items");
    if (!s) { s = set_new(); pset(self, "items", s); }
    if (ips) MSG(void, s, "unionSet:", ips);
}
static void ic_inv_kind(id self, const char *key, id kind, id ips) {
    if (!kind) return;
    id d = pget(self, key);
    if (!d) { d = mdict(); pset(self, key, d); }
    id s = MSG(id, d, "objectForKey:", kind);
    if (!s) { s = set_new(); MSG(void, d, "setObject:forKey:", s, kind); }
    if (ips) MSG(void, s, "unionSet:", ips);
}
static void ic_inv_supp(id self, SEL c, id kind, id ips) { (void)c; ic_inv_kind(self, "supp", kind, ips); }
static void ic_inv_deco(id self, SEL c, id kind, id ips) { (void)c; ic_inv_kind(self, "deco", kind, ips); }
static id ic_items(id self, SEL c) { (void)c; return pget(self, "items"); }
static id ic_supp(id self, SEL c) { (void)c; return pget(self, "supp"); }
static id ic_deco(id self, SEL c) { (void)c; return pget(self, "deco"); }
static P ic_offset(id self, SEL c) { (void)c; return point_of(pget(self, "offset"), (P){0, 0}); }
static void ic_set_offset(id self, SEL c, P p) { (void)c; pset(self, "offset", nsval_point(p)); }
static S ic_size_adj(id self, SEL c) { (void)c; return size_of(pget(self, "sizeAdj"), (S){0, 0}); }
static void ic_set_size_adj(id self, SEL c, S z) { (void)c; pset(self, "sizeAdj", nsval_size(z)); }

/* NSCollectionUpdateAction: Insert 0, Delete 1, Reload 2, Move 3, None 4 */
static id ui_init(id self, SEL c, id before, id after, i64 action) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    pset(self, "before", before); pset(self, "after", after); psi(self, "action", action);
    return self;
}
static id ui_before(id self, SEL c) { (void)c; return pget(self, "before"); }
static id ui_after(id self, SEL c) { (void)c; return pget(self, "after"); }
static i64 ui_action(id self, SEL c) { (void)c; return pgi(self, "action", 4); }

/* ================================================================ NSCollectionViewTransitionLayout */
static id tl_init(id self, SEL c, id cur, id next) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    pset(self, "current", cur); pset(self, "next", next);
    return self;
}
static id tl_current(id self, SEL c) { (void)c; return pget(self, "current"); }
static id tl_next(id self, SEL c) { (void)c; return pget(self, "next"); }
static double tl_progress(id self, SEL c) { (void)c; return pgd(self, "progress", 0); }
static void tl_set_progress(id self, SEL c, double p) {
    (void)c;
    psd(self, "progress", p < 0 ? 0 : p > 1 ? 1 : p);
    if (responds(self, "invalidateLayout")) MSG0(void, self, "invalidateLayout");
}
static void tl_update_value(id self, SEL c, double v, id key) {
    (void)c;
    if (!key) return;
    id d = pget(self, "animated");
    if (!d) { d = mdict(); pset(self, "animated", d); }
    MSG(void, d, "setObject:forKey:", cx_num_d(v), key);
}
static double tl_value_for(id self, SEL c, id key) { (void)c; id d = pget(self, "animated"); id v = d && key ? MSG(id, d, "objectForKey:", key) : 0; return v ? MSG0(double, v, "doubleValue") : 0; }
static void tl_prepare(id self, SEL c) {
    (void)c;
    id cv = responds(self, "collectionView") ? MSG0(id, self, "collectionView") : 0;
    id ls[2] = {pget(self, "current"), pget(self, "next")};
    for (int i = 0; i < 2; i++) {
        if (!ls[i]) continue;
        if (cv && responds(ls[i], "setCollectionView:")) MSG(void, ls[i], "setCollectionView:", cv);
        MSG0(void, ls[i], "prepareLayout");
    }
}
static double lerp(double a, double b, double t) { return a + (b - a) * t; }
/* atributo interpolado: cópia do de partida com frame e alfa a caminho do de chegada */
static id tl_mix(id from, id to, double t) {
    if (!from) return to;
    id m = objc_autorelease(MSG(id, from, "copyWithZone:", (void *)0));
    if (!to) return m;
    R a = msg_rect(from, "frame"), b = msg_rect(to, "frame");
    MSG(void, m, "setFrame:", ((R){lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.w, b.w, t), lerp(a.h, b.h, t)}));
    if (responds(from, "alpha") && responds(m, "setAlpha:")) MSG(void, m, "setAlpha:", lerp(MSG0(double, from, "alpha"), MSG0(double, to, "alpha"), t));
    return m;
}
static S tl_content(id self, SEL c) {
    (void)c;
    id a = pget(self, "current"), b = pget(self, "next");
    S za = a ? msg_size(a, "collectionViewContentSize") : (S){0, 0}, zb = b ? msg_size(b, "collectionViewContentSize") : za;
    double t = pgd(self, "progress", 0);
    return (S){lerp(za.w, zb.w, t), lerp(za.h, zb.h, t)};
}
static id tl_attrs_item(id self, SEL c, id ip) {
    (void)c;
    id a = pget(self, "current"), b = pget(self, "next");
    id fa = a ? MSG(id, a, "layoutAttributesForItemAtIndexPath:", ip) : 0, fb = b ? MSG(id, b, "layoutAttributesForItemAtIndexPath:", ip) : 0;
    return tl_mix(fa ? fa : fb, fb, pgd(self, "progress", 0));
}
static id tl_elements(id self, SEL c, R r) {
    (void)c;
    id a = pget(self, "current"), b = pget(self, "next");
    double t = pgd(self, "progress", 0);
    R all = {-1e7, -1e7, 2e7, 2e7};   /* o elemento pode entrar no retângulo no meio do caminho */
    id from = a ? ((id (*)(id, SEL, R))objc_msgSend)(a, sl("layoutAttributesForElementsInRect:"), all) : 0;
    id out = arr(), seen = set_new();
    for (u64 i = 0; i < count(from); i++) {
        id fa = at(from, i), ip = responds(fa, "indexPath") ? MSG0(id, fa, "indexPath") : 0;
        id fb = b && ip ? MSG(id, b, "layoutAttributesForItemAtIndexPath:", ip) : 0;
        id m = tl_mix(fa, fb, t);
        R f = msg_rect(m, "frame");
        if (f.x < r.x + r.w && f.x + f.w > r.x && f.y < r.y + r.h && f.y + f.h > r.y) MSG(void, out, "addObject:", m);
        if (ip) MSG(void, seen, "addObject:", ip);
    }
    /* os que só existem no layout de chegada aparecem com o alfa do progresso */
    id to = b ? ((id (*)(id, SEL, R))objc_msgSend)(b, sl("layoutAttributesForElementsInRect:"), r) : 0;
    for (u64 i = 0; i < count(to); i++) {
        id fb = at(to, i), ip = responds(fb, "indexPath") ? MSG0(id, fb, "indexPath") : 0;
        if (ip && MSG(BOOL, seen, "containsObject:", ip)) continue;
        id m = objc_autorelease(MSG(id, fb, "copyWithZone:", (void *)0));
        if (responds(m, "setAlpha:")) MSG(void, m, "setAlpha:", t);
        MSG(void, out, "addObject:", m);
    }
    return out;
}

/* ================================================================ _NSDiffableDataSourceSnapshot
 * "sections": NSMutableArray dos identificadores de seção; "items": NSMutableArray paralelo de NSMutableArray. */
static id sn_sections(id self) { id a = pget(self, "sections"); if (!a) { a = arr(); pset(self, "sections", a); } return a; }
static id sn_items(id self) { id a = pget(self, "items"); if (!a) { a = arr(); pset(self, "items", a); } return a; }
static i64 sn_sec_index(id self, id sec) { if (!sec) return -1; u64 i = MSG(u64, sn_sections(self), "indexOfObject:", sec); return i >= count(sn_sections(self)) ? -1 : (i64)i; }
/* seção e posição de um item */
static BOOL sn_find(id self, id item, i64 *sec, i64 *pos) {
    id its = sn_items(self);
    for (u64 s = 0; item && s < count(its); s++) {
        id a = at(its, s);
        u64 i = MSG(u64, a, "indexOfObject:", item);
        if (i < count(a)) { if (sec) *sec = (i64)s; if (pos) *pos = (i64)i; return YES; }
    }
    return NO;
}
static i64 sn_num_items(id self, SEL c) { (void)c; i64 n = 0; id its = sn_items(self); for (u64 s = 0; s < count(its); s++) n += (i64)count(at(its, s)); return n; }
static i64 sn_num_sections(id self, SEL c) { (void)c; return (i64)count(sn_sections(self)); }
static id sn_section_ids(id self, SEL c) { (void)c; return objc_autorelease(MSG0(id, sn_sections(self), "copy")); }
static id sn_item_ids(id self, SEL c) {
    (void)c;
    id out = arr(), its = sn_items(self);
    for (u64 s = 0; s < count(its); s++) MSG(void, out, "addObjectsFromArray:", at(its, s));
    return out;
}
static i64 sn_num_in(id self, SEL c, id sec) { (void)c; i64 s = sn_sec_index(self, sec); return s < 0 ? NOT_FOUND : (i64)count(at(sn_items(self), (u64)s)); }
static id sn_items_in(id self, SEL c, id sec) { (void)c; i64 s = sn_sec_index(self, sec); return s < 0 ? MSG0(id, (id)kls("NSArray"), "array") : objc_autorelease(MSG0(id, at(sn_items(self), (u64)s), "copy")); }
static id sn_section_of(id self, SEL c, id item) { (void)c; i64 s; return sn_find(self, item, &s, 0) ? at(sn_sections(self), (u64)s) : 0; }
static i64 sn_index_of_item(id self, SEL c, id item) {
    (void)c;
    i64 s, p;
    if (!sn_find(self, item, &s, &p)) return NOT_FOUND;
    i64 n = 0;
    for (i64 k = 0; k < s; k++) n += (i64)count(at(sn_items(self), (u64)k));
    return n + p;
}
static i64 sn_index_of_section(id self, SEL c, id sec) { (void)c; i64 s = sn_sec_index(self, sec); return s < 0 ? NOT_FOUND : s; }
static void sn_append_into(id self, SEL c, id ids, id sec) {
    (void)c;
    i64 s = sn_sec_index(self, sec);
    if (s < 0 || !ids) return;
    MSG(void, at(sn_items(self), (u64)s), "addObjectsFromArray:", ids);
}
static void sn_append(id self, SEL c, id ids) {
    u64 n = count(sn_sections(self));
    if (n) sn_append_into(self, c, ids, at(sn_sections(self), n - 1));
}
static void sn_insert_rel(id self, id ids, id ref, int after) {
    i64 s, p;
    if (!ids || !sn_find(self, ref, &s, &p)) return;
    id a = at(sn_items(self), (u64)s);
    u64 pos = (u64)p + (after ? 1 : 0);
    for (u64 i = 0; i < count(ids); i++) MSG(void, a, "insertObject:atIndex:", at(ids, i), pos + i);
}
static void sn_insert_before(id self, SEL c, id ids, id ref) { (void)c; sn_insert_rel(self, ids, ref, 0); }
static void sn_insert_after(id self, SEL c, id ids, id ref) { (void)c; sn_insert_rel(self, ids, ref, 1); }
static void sn_delete_items(id self, SEL c, id ids) {
    (void)c;
    id its = sn_items(self);
    for (u64 s = 0; ids && s < count(its); s++) MSG(void, at(its, s), "removeObjectsInArray:", ids);
}
static void sn_delete_all(id self, SEL c) { (void)c; MSG0(void, sn_items(self), "removeAllObjects"); MSG0(void, sn_sections(self), "removeAllObjects"); }
static void sn_move_item(id self, id from, id to, int after) {
    i64 s, p;
    if (!from || !to || MSG(BOOL, from, "isEqual:", to) || !sn_find(self, from, &s, &p)) return;
    id keep = objc_retain(from);
    MSG(void, at(sn_items(self), (u64)s), "removeObjectAtIndex:", (u64)p);
    i64 ts, tp;
    if (sn_find(self, to, &ts, &tp)) MSG(void, at(sn_items(self), (u64)ts), "insertObject:atIndex:", keep, (u64)tp + (after ? 1 : 0));
    else MSG(void, at(sn_items(self), (u64)s), "insertObject:atIndex:", keep, (u64)p);   /* destino sumiu: volta ao lugar */
    objc_release(keep);
}
static void sn_move_before(id self, SEL c, id from, id to) { (void)c; sn_move_item(self, from, to, 0); }
static void sn_move_after(id self, SEL c, id from, id to) { (void)c; sn_move_item(self, from, to, 1); }
static void sn_mark(id self, const char *key, id ids) {
    id s = pget(self, key);
    if (!s) { s = set_new(); pset(self, key, s); }
    if (ids) MSG(void, s, "addObjectsFromArray:", ids);
}
static void sn_reload_items(id self, SEL c, id ids) { (void)c; sn_mark(self, "reloadedItems", ids); }
static void sn_reload_sections(id self, SEL c, id ids) { (void)c; sn_mark(self, "reloadedSections", ids); }
static void sn_append_sections(id self, SEL c, id ids) {
    (void)c;
    for (u64 i = 0; i < count(ids); i++) {
        id s = at(ids, i);
        if (sn_sec_index(self, s) >= 0) continue;   /* identificador repetido: o AppKit recusa; aqui fica o primeiro */
        MSG(void, sn_sections(self), "addObject:", s);
        MSG(void, sn_items(self), "addObject:", arr());
    }
}
static void sn_insert_sections(id self, id ids, id ref, int after) {
    i64 r = sn_sec_index(self, ref);
    if (r < 0) return;
    u64 pos = (u64)r + (after ? 1 : 0);
    for (u64 i = 0; i < count(ids); i++) {
        id s = at(ids, i);
        if (sn_sec_index(self, s) >= 0) continue;
        MSG(void, sn_sections(self), "insertObject:atIndex:", s, pos);
        MSG(void, sn_items(self), "insertObject:atIndex:", arr(), pos);
        pos++;
    }
}
static void sn_insert_sections_before(id self, SEL c, id ids, id ref) { (void)c; sn_insert_sections(self, ids, ref, 0); }
static void sn_insert_sections_after(id self, SEL c, id ids, id ref) { (void)c; sn_insert_sections(self, ids, ref, 1); }
static void sn_delete_sections(id self, SEL c, id ids) {
    (void)c;
    for (u64 i = 0; i < count(ids); i++) {
        i64 s = sn_sec_index(self, at(ids, i));
        if (s < 0) continue;
        MSG(void, sn_sections(self), "removeObjectAtIndex:", (u64)s);
        MSG(void, sn_items(self), "removeObjectAtIndex:", (u64)s);
    }
}
static void sn_move_section(id self, id from, id to, int after) {
    i64 f = sn_sec_index(self, from);
    if (f < 0 || !to || MSG(BOOL, from, "isEqual:", to)) return;
    id sec = objc_retain(at(sn_sections(self), (u64)f)), its = objc_retain(at(sn_items(self), (u64)f));
    MSG(void, sn_sections(self), "removeObjectAtIndex:", (u64)f);
    MSG(void, sn_items(self), "removeObjectAtIndex:", (u64)f);
    i64 t = sn_sec_index(self, to);
    u64 pos = t < 0 ? (u64)f : (u64)t + (after ? 1 : 0);
    MSG(void, sn_sections(self), "insertObject:atIndex:", sec, pos);
    MSG(void, sn_items(self), "insertObject:atIndex:", its, pos);
    objc_release(sec); objc_release(its);
}
static void sn_move_section_before(id self, SEL c, id from, id to) { (void)c; sn_move_section(self, from, to, 0); }
static void sn_move_section_after(id self, SEL c, id from, id to) { (void)c; sn_move_section(self, from, to, 1); }
static id sn_copy(id self, SEL c, void *z) {
    (void)c; (void)z;
    id o = MSG0(id, MSG0(id, (id)object_getClass(self), "alloc"), "init");
    if (!o) return 0;
    MSG(void, sn_sections(o), "addObjectsFromArray:", sn_sections(self));
    id its = sn_items(self);
    for (u64 s = 0; s < count(its); s++) { id a = MSG0(id, at(its, s), "mutableCopy"); MSG(void, sn_items(o), "addObject:", a); objc_release(a); }
    return o;
}
static id sn_desc(id self, SEL c) {
    (void)c;
    char b[96];
    snprintf(b, sizeof b, "<NSDiffableDataSourceSnapshot: %lld seções, %lld itens>", (long long)sn_num_sections(self, 0), (long long)sn_num_items(self, 0));
    return cx_str(b);
}
static id snap_new(void) { return objc_autorelease(MSG0(id, MSG0(id, (id)(snap_pub_c.isa ? &snap_pub_c : &_NSDiffableDataSourceSnapshot_c), "alloc"), "init")); }

/* ================================================================ NSCollectionViewDiffableDataSource */
static id dds_snapshot(id self) { id s = pget(self, "snapshot"); if (!s) { s = snap_new(); pset(self, "snapshot", s); } return s; }
static id cvd_init(id self, SEL c, id cv, void *provider) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    wset(self, cv);
    block_store(self, "provider", provider);
    if (cv) MSG(void, cv, "setDataSource:", self);
    return self;
}
static id dds_snapshot_copy(id self, SEL c) { (void)c; return objc_autorelease(MSG(id, dds_snapshot(self), "copyWithZone:", (void *)0)); }
static void cvd_apply(id self, SEL c, id snap, BOOL animate) {
    (void)c; (void)animate;
    id copy = snap ? MSG(id, snap, "copyWithZone:", (void *)0) : 0;
    pset(self, "snapshot", copy ? copy : snap_new());
    if (copy) objc_release(copy);
    id cv = wget(self);
    if (cv) MSG0(void, cv, "reloadData");
}
static id cvd_item_for(id self, SEL c, id ip) {
    (void)c;
    if (!ip) return 0;
    i64 sec = MSG0(i64, ip, "section"), item = MSG0(i64, ip, "item");
    id its = sn_items(dds_snapshot(self));
    if (sec < 0 || (u64)sec >= count(its)) return 0;
    id a = at(its, (u64)sec);
    return item >= 0 && (u64)item < count(a) ? at(a, (u64)item) : 0;
}
static id cvd_ip_for(id self, SEL c, id item) {
    (void)c;
    i64 s, p;
    if (!sn_find(dds_snapshot(self), item, &s, &p)) return 0;
    return MSG(id, (id)kls("NSIndexPath"), "indexPathForItem:inSection:", p, s);
}
static void *cvd_supp(id self, SEL c) { (void)c; return block_of(pget(self, "supp")); }
static void cvd_set_supp(id self, SEL c, void *b) { (void)c; block_store(self, "supp", b); }
static i64 cvd_n_sections(id self, SEL c, id cv) { (void)c; (void)cv; return (i64)count(sn_sections(dds_snapshot(self))); }
static i64 cvd_n_items(id self, SEL c, id cv, i64 sec) {
    (void)c; (void)cv;
    id its = sn_items(dds_snapshot(self));
    return sec >= 0 && (u64)sec < count(its) ? (i64)count(at(its, (u64)sec)) : 0;
}
static id cvd_item_view(id self, SEL c, id cv, id ip) {
    (void)c;
    void *b = block_of(pget(self, "provider"));
    id item = cvd_item_for(self, 0, ip);
    return b && item ? ((id (*)(void *, id, id, id))block_fn(b))(b, cv, ip, item) : 0;
}
static id cvd_supp_view(id self, SEL c, id cv, id kind, id ip) {
    (void)c;
    void *b = block_of(pget(self, "supp"));
    return b ? ((id (*)(void *, id, id, id))block_fn(b))(b, cv, kind, ip) : 0;
}

/* ================================================================ NSTableViewDiffableDataSource
 * Linhas = itens em ordem; com sectionHeaderViewProvider, cada seção ganha uma linha de cabeçalho antes dos itens. */
static BOOL tvd_headers(id self) { return pget(self, "header") != 0; }
/* linha → (seção, item); item -1 = cabeçalho */
static BOOL tvd_locate(id self, i64 row, i64 *sec, i64 *item) {
    id its = sn_items(dds_snapshot(self));
    BOOL h = tvd_headers(self);
    for (u64 s = 0; row >= 0 && s < count(its); s++) {
        i64 n = (i64)count(at(its, s)) + (h ? 1 : 0);
        if (row < n) { *sec = (i64)s; *item = h ? row - 1 : row; return YES; }
        row -= n;
    }
    return NO;
}
static i64 tvd_row_of(id self, i64 sec, i64 item) {
    id its = sn_items(dds_snapshot(self));
    BOOL h = tvd_headers(self);
    i64 row = 0;
    for (i64 s = 0; s < sec && (u64)s < count(its); s++) row += (i64)count(at(its, (u64)s)) + (h ? 1 : 0);
    return row + (h ? 1 : 0) + item;
}
static id tvd_init(id self, SEL c, id tv, void *provider) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    wset(self, tv);
    block_store(self, "provider", provider);
    if (tv) MSG(void, tv, "setDataSource:", self);
    return self;
}
static void tvd_apply_c(id self, SEL c, id snap, BOOL animate, void *done) {
    cvd_apply(self, c, snap, animate);
    if (done) ((void (*)(void *))block_fn(done))(done);
}
static void tvd_apply(id self, SEL c, id snap, BOOL animate) { cvd_apply(self, c, snap, animate); }
static id tvd_item_for_row(id self, SEL c, i64 row) {
    (void)c;
    i64 s, i;
    if (!tvd_locate(self, row, &s, &i) || i < 0) return 0;
    return at(at(sn_items(dds_snapshot(self)), (u64)s), (u64)i);
}
static i64 tvd_row_for_item(id self, SEL c, id item) { (void)c; i64 s, p; return sn_find(dds_snapshot(self), item, &s, &p) ? tvd_row_of(self, s, p) : -1; }
static id tvd_section_for_row(id self, SEL c, i64 row) { (void)c; i64 s, i; return tvd_locate(self, row, &s, &i) ? at(sn_sections(dds_snapshot(self)), (u64)s) : 0; }
static i64 tvd_row_for_section(id self, SEL c, id sec) {
    (void)c;
    i64 s = sn_sec_index(dds_snapshot(self), sec);
    if (s < 0) return -1;
    return tvd_row_of(self, s, tvd_headers(self) ? -1 : 0);
}
static void *tvd_row_prov(id self, SEL c) { (void)c; return block_of(pget(self, "rowProv")); }
static void tvd_set_row_prov(id self, SEL c, void *b) { (void)c; block_store(self, "rowProv", b); }
static void *tvd_header(id self, SEL c) { (void)c; return block_of(pget(self, "header")); }
static void tvd_set_header(id self, SEL c, void *b) { (void)c; block_store(self, "header", b); id tv = wget(self); if (tv) MSG0(void, tv, "reloadData"); }
IP(tvdAnim, "anim", 0)
static i64 tvd_n_rows(id self, SEL c, id tv) {
    (void)c; (void)tv;
    id its = sn_items(dds_snapshot(self));
    i64 n = 0;
    for (u64 s = 0; s < count(its); s++) n += (i64)count(at(its, s)) + (tvd_headers(self) ? 1 : 0);
    return n;
}
static id tvd_view(id self, SEL c, id tv, id col, i64 row) {
    (void)c;
    i64 s, i;
    if (!tvd_locate(self, row, &s, &i)) return 0;
    if (i < 0) {
        void *h = block_of(pget(self, "header"));
        return h ? ((id (*)(void *, id, i64, id))block_fn(h))(h, tv, row, at(sn_sections(dds_snapshot(self)), (u64)s)) : 0;
    }
    void *b = block_of(pget(self, "provider"));
    id item = at(at(sn_items(dds_snapshot(self)), (u64)s), (u64)i);
    return b ? ((id (*)(void *, id, id, i64, id))block_fn(b))(b, tv, col, row, item) : 0;
}
static id tvd_row_view(id self, SEL c, id tv, i64 row) {
    (void)c;
    void *b = block_of(pget(self, "rowProv"));
    id ident = tvd_item_for_row(self, 0, row);
    if (!ident) ident = tvd_section_for_row(self, 0, row);
    return b && ident ? ((id (*)(void *, id, i64, id))block_fn(b))(b, tv, row, ident) : 0;
}
static BOOL tvd_is_group(id self, SEL c, id tv, i64 row) { (void)c; (void)tv; i64 s, i; return tvd_headers(self) && tvd_locate(self, row, &s, &i) && i < 0; }

/* ================================================================ NSBindingSelectionMarker */
static id bsm_shared(int which) {
    static id m[3];
    if (!m[which]) m[which] = cx_alloc_instance(&NSBindingSelectionMarker_c);
    return m[which];
}
static id bsm_multiple(id k, SEL c) { (void)k; (void)c; return bsm_shared(0); }
static id bsm_none(id k, SEL c) { (void)k; (void)c; return bsm_shared(1); }
static id bsm_na(id k, SEL c) { (void)k; (void)c; return bsm_shared(2); }
static id g_placeholders;
static id bsm_key(id marker, id cls, id binding) {
    char b[384];
    int which = marker == bsm_shared(0) ? 0 : marker == bsm_shared(1) ? 1 : marker == bsm_shared(2) ? 2 : 9;
    snprintf(b, sizeof b, "%s|%s|%d", cls ? class_getName((cx_class_t *)cls) : "", binding ? cx_cstr(binding) : "", which);
    return cx_str(b);
}
static void bsm_set_default(id k, SEL c, id placeholder, id marker, id cls, id binding) {
    (void)k; (void)c;
    if (!g_placeholders) g_placeholders = objc_retain(mdict());
    id key = bsm_key(marker, cls, binding);
    if (placeholder) MSG(void, g_placeholders, "setObject:forKey:", placeholder, key);
    else MSG(void, g_placeholders, "removeObjectForKey:", key);
}
static id bsm_get_default(id k, SEL c, id marker, id cls, id binding) {
    (void)k; (void)c;
    /* procura na classe e sobe pelas superclasses, como o AppKit */
    for (cx_class_t *cl = (cx_class_t *)cls; g_placeholders && cl; cl = class_getSuperclass(cl)) {
        id v = MSG(id, g_placeholders, "objectForKey:", bsm_key(marker, (id)cl, binding));
        if (v) return v;
    }
    return 0;
}
static id bsm_desc(id self, SEL c) {
    (void)c;
    return cx_str(self == bsm_shared(0) ? "<NSBindingSelectionMarker: múltiplos valores>" : self == bsm_shared(1) ? "<NSBindingSelectionMarker: sem seleção>"
                  : self == bsm_shared(2) ? "<NSBindingSelectionMarker: não se aplica>" : "<NSBindingSelectionMarker>");
}

/* ================================================================ NSDictionaryControllerKeyValuePair */
CP(kvpKey, "key") OP(kvpValue, "value") CP(kvpLocalized, "localizedKey")
static BOOL kvp_explicit(id self, SEL c) { (void)c; return pgi(self, "explicit", 0) != 0; }
static void kvp_set_explicit(id self, SEL c, BOOL b) { (void)c; psi(self, "explicit", b); }   /* o NSDictionaryController liga */

/* ================================================================ NSNibConnector e subclasses */
static id nc_source(id self, SEL c) { (void)c; return wget(self); }
static void nc_set_source(id self, SEL c, id v) { (void)c; wset(self, v); }
static id nc_dest(id self, SEL c) { (void)c; return wget2(self); }
static void nc_set_dest(id self, SEL c, id v) { (void)c; wset2(self, v); }
static id nc_label(id self, SEL c) { (void)c; id l = pget(self, "label"); return l ? l : cx_str(""); }
CP(ncLabel, "label")
static void nc_replace(id self, SEL c, id old, id neu) {
    (void)c;
    if (wget(self) == old) wset(self, neu);
    if (wget2(self) == old) wset2(self, neu);
}
static id nc_init_coder(id self, SEL c, id coder) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self || !coder || !responds(coder, "decodeObjectForKey:")) return self;
    wset(self, MSG(id, coder, "decodeObjectForKey:", cx_str("NSSource")));
    wset2(self, MSG(id, coder, "decodeObjectForKey:", cx_str("NSDestination")));
    pcopy(self, "label", MSG(id, coder, "decodeObjectForKey:", cx_str("NSLabel")));
    return self;
}
static void nc_encode(id self, SEL c, id coder) {
    (void)c;
    if (!coder || !responds(coder, "encodeObject:forKey:")) return;
    MSG(void, coder, "encodeObject:forKey:", wget(self), cx_str("NSSource"));
    MSG(void, coder, "encodeObject:forKey:", wget2(self), cx_str("NSDestination"));
    MSG(void, coder, "encodeObject:forKey:", pget(self, "label"), cx_str("NSLabel"));
}
/* o conector base é abstrato: sem tipo de ligação, não liga nada (as subclasses fazem a ligação) */
static void nc_establish(id self, SEL c) { (void)self; (void)c; }
/* saída: source.label = destination (setter do KVC, que procura setLabel:, _label e label) */
static void noc_establish(id self, SEL c) {
    (void)c;
    id src = wget(self), label = pget(self, "label");
    if (!src || !label || !MSG0(u64, label, "length")) return;
    MSG(void, src, "setValue:forKey:", wget2(self), label);
}
/* controle: alvo = destination, ação = seletor do rótulo */
static void ncc_establish(id self, SEL c) {
    (void)c;
    id src = wget(self), label = pget(self, "label");
    if (!src) return;
    if (responds(src, "setTarget:")) MSG(void, src, "setTarget:", wget2(self));
    if (label && responds(src, "setAction:")) MSG(void, src, "setAction:", sl(cx_cstr(label)));
}

/* ================================================================ NSPersistentDocument */
extern id NSSQLiteStoreType, NSXMLStoreType, NSBinaryStoreType, NSInMemoryStoreType;
static id pd_model(id self, SEL c) {
    (void)c;
    id m = pget(self, "model");
    if (!m && kls("NSManagedObjectModel")) {
        id bundles = MSG(id, (id)kls("NSArray"), "arrayWithObject:", MSG0(id, (id)kls("NSBundle"), "mainBundle"));
        m = MSG(id, (id)kls("NSManagedObjectModel"), "mergedModelFromBundles:", bundles);
        pset(self, "model", m);
    }
    return m;
}
static id pd_context(id self, SEL c) {
    (void)c;
    id ctx = pget(self, "context");
    if (!ctx && kls("NSManagedObjectContext")) {
        id coord = MSG(id, MSG0(id, (id)kls("NSPersistentStoreCoordinator"), "alloc"), "initWithManagedObjectModel:", pd_model(self, 0));
        ctx = MSG0(id, MSG0(id, (id)kls("NSManagedObjectContext"), "alloc"), "init");
        if (ctx) {
            MSG(void, ctx, "setPersistentStoreCoordinator:", coord);
            id um = responds(self, "undoManager") ? MSG0(id, self, "undoManager") : 0;
            if (um && responds(ctx, "setUndoManager:")) MSG(void, ctx, "setUndoManager:", um);
            pset(self, "context", ctx);
            objc_release(ctx);
        }
        if (coord) objc_release(coord);
    }
    return ctx;
}
static void pd_set_context(id self, SEL c, id ctx) { (void)c; pset(self, "context", ctx); pset(self, "hasStore", 0); }
/* o tipo de armazenamento sai do Info.plist (NSPersistentStoreTypeKey do tipo de documento); sem ele, SQLite */
static id pd_store_type(id self, SEL c, id fileType) {
    (void)self; (void)c;
    id info = MSG0(id, MSG0(id, (id)kls("NSBundle"), "mainBundle"), "infoDictionary");
    id types = info ? MSG(id, info, "objectForKey:", cx_str("CFBundleDocumentTypes")) : 0;
    for (u64 i = 0; fileType && i < count(types); i++) {
        id t = at(types, i);
        id name = MSG(id, t, "objectForKey:", cx_str("CFBundleTypeName"));
        id st = MSG(id, t, "objectForKey:", cx_str("NSPersistentStoreTypeKey"));
        if (st && name && MSG(BOOL, name, "isEqualToString:", fileType)) return st;
    }
    if (fileType) {
        const char *f = cx_cstr(fileType);
        if (strstr(f, "XML") || strstr(f, "xml")) return NSXMLStoreType;
        if (strstr(f, "Binary") || strstr(f, "binary")) return NSBinaryStoreType;
        if (strstr(f, "InMemory")) return NSInMemoryStoreType;
    }
    return NSSQLiteStoreType;
}
static BOOL pd_configure_full(id self, SEL c, id url, id fileType, id conf, id opts, id *err) {
    (void)c;
    id ctx = pd_context(self, 0);
    id coord = ctx ? MSG0(id, ctx, "persistentStoreCoordinator") : 0;
    if (!coord) return NO;
    id type = MSG(id, self, "persistentStoreTypeForFileType:", fileType);
    id store = ((id (*)(id, SEL, id, id, id, id, id *))objc_msgSend)(coord, sl("addPersistentStoreWithType:configuration:URL:options:error:"), type, conf, url, opts, err);
    if (store) psi(self, "hasStore", 1);
    return store != 0;
}
static BOOL pd_configure(id self, SEL c, id url, id fileType, id *err) { return pd_configure_full(self, c, url, fileType, 0, 0, err); }
static BOOL pd_read(id self, SEL c, id url, id type, id *err) { (void)c; return pd_configure_full(self, 0, url, type, 0, 0, err); }
static BOOL pd_write(id self, SEL c, id url, id type, i64 op, id orig, id *err) {
    (void)c; (void)op; (void)orig;
    id ctx = pd_context(self, 0);
    if (!ctx) return NO;
    if (!pgi(self, "hasStore", 0) && !pd_configure_full(self, 0, url, type, 0, 0, err)) return NO;
    return MSG(BOOL, ctx, "save:", err);
}
static BOOL pd_revert(id self, SEL c, id url, id type, id *err) {
    (void)c;
    id ctx = pget(self, "context");
    if (ctx && responds(ctx, "reset")) MSG0(void, ctx, "reset");
    pset(self, "context", 0);
    pset(self, "hasStore", 0);
    BOOL ok = pd_read(self, 0, url, type, err);
    if (ok && responds(self, "updateChangeCount:")) MSG(void, self, "updateChangeCount:", (i64)2);   /* NSChangeCleared */
    return ok;
}
static BOOL pd_is_dirty(id self, SEL c) { (void)c; id ctx = pget(self, "context"); return ctx && responds(ctx, "hasChanges") && MSG0(BOOL, ctx, "hasChanges"); }

/* ================================================================ NSPDFInfo / NSPDFPanel */
CP(piURL, "URL") BP(piHidden, "hidden", 0) IP(piOrientation, "orientation", 0)
static id pi_tags(id self, SEL c) { (void)c; id t = pget(self, "tags"); return t ? t : MSG0(id, (id)kls("NSArray"), "array"); }
static void pi_set_tags(id self, SEL c, id t) { (void)c; pcopy(self, "tags", t); }
static S pi_paper(id self, SEL c) { (void)c; return size_of(pget(self, "paper"), (S){612, 792}); }   /* carta, em pontos */
static void pi_set_paper(id self, SEL c, S z) { (void)c; pset(self, "paper", nsval_size(z)); }
static id pi_attrs(id self, SEL c) { (void)c; id d = pget(self, "attrs"); if (!d) { d = mdict(); pset(self, "attrs", d); } return d; }
static id pi_copy(id self, SEL c, void *z) {
    (void)c; (void)z;
    id o = MSG0(id, MSG0(id, (id)object_getClass(self), "alloc"), "init");
    if (!o) return 0;
    pcopy(o, "URL", pget(self, "URL")); psi(o, "hidden", pgi(self, "hidden", 0)); psi(o, "orientation", pgi(self, "orientation", 0));
    pcopy(o, "tags", pget(self, "tags")); pset(o, "paper", pget(self, "paper"));
    id a = MSG0(id, pi_attrs(self, 0), "mutableCopy"); pset(o, "attrs", a); objc_release(a);
    return o;
}
static void pi_encode(id self, SEL c, id coder) {
    (void)c;
    if (!coder || !responds(coder, "encodeObject:forKey:")) return;
    MSG(void, coder, "encodeObject:forKey:", pget(self, "URL"), cx_str("NSURL"));
    MSG(void, coder, "encodeBool:forKey:", (BOOL)(pgi(self, "hidden", 0) != 0), cx_str("NSFileExtensionHidden"));
    MSG(void, coder, "encodeObject:forKey:", pi_tags(self, 0), cx_str("NSTagNames"));
    MSG(void, coder, "encodeInteger:forKey:", pgi(self, "orientation", 0), cx_str("NSOrientation"));
    MSG(void, coder, "encodeSize:forKey:", pi_paper(self, 0), cx_str("NSPaperSize"));
    MSG(void, coder, "encodeObject:forKey:", pi_attrs(self, 0), cx_str("NSAttributes"));
}
static id pi_init_coder(id self, SEL c, id coder) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self || !coder || !responds(coder, "decodeObjectForKey:")) return self;
    pcopy(self, "URL", MSG(id, coder, "decodeObjectForKey:", cx_str("NSURL")));
    psi(self, "hidden", MSG(BOOL, coder, "decodeBoolForKey:", cx_str("NSFileExtensionHidden")));
    pcopy(self, "tags", MSG(id, coder, "decodeObjectForKey:", cx_str("NSTagNames")));
    psi(self, "orientation", MSG(i64, coder, "decodeIntegerForKey:", cx_str("NSOrientation")));
    if (MSG(BOOL, coder, "containsValueForKey:", cx_str("NSPaperSize"))) pset(self, "paper", nsval_size(((S (*)(id, SEL, id))objc_msgSend)(coder, sl("decodeSizeForKey:"), cx_str("NSPaperSize"))));
    id a = MSG(id, coder, "decodeObjectForKey:", cx_str("NSAttributes"));
    if (a) { id m = MSG0(id, a, "mutableCopy"); pset(self, "attrs", m); objc_release(m); }
    return self;
}
static id pp_panel(id k, SEL c) { (void)c; return objc_autorelease(MSG0(id, MSG0(id, k, "alloc"), "init")); }
OP(ppAccessory, "accessory") IP(ppOptions, "options", 0)
static id pp_name(id self, SEL c) { (void)c; id n = pget(self, "name"); return n ? n : cx_str(""); }
static void pp_set_name(id self, SEL c, id n) { (void)c; pcopy(self, "name", n); }
/* NSPDFPanelOptions: ShowsPaperSize 1<<2, ShowsOrientation 1<<3, RequestsParentDirectory 1<<24 */
static void pp_begin(id self, SEL c, id info, id win, void *done) {
    (void)c;
    i64 result = 0;   /* NSModalResponseCancel */
    id sp = MSG0(id, (id)kls("NSSavePanel"), "savePanel");
    if (sp && info) {
        u64 opts = (u64)pgi(self, "options", 0);
        id name = pp_name(self, 0);
        if (!MSG0(u64, name, "length")) {
            id doc = win && responds(win, "title") ? MSG0(id, win, "title") : 0;
            name = doc && MSG0(u64, doc, "length") ? doc : cx_str("Sem título");
        }
        if (!(opts & (1u << 24))) {
            id fname = MSG(id, name, "stringByAppendingPathExtension:", cx_str("pdf"));
            if (fname && responds(sp, "setNameFieldStringValue:")) MSG(void, sp, "setNameFieldStringValue:", fname);
            if (responds(sp, "setAllowedFileTypes:")) { id tipos = MSG(id, (id)kls("NSArray"), "arrayWithObject:", cx_str("pdf")); MSG(void, sp, "setAllowedFileTypes:", tipos); }
        } else if (responds(sp, "setCanCreateDirectories:")) MSG(void, sp, "setCanCreateDirectories:", (BOOL)YES);
        id acc = pget(self, "accessory");
        if (acc && responds(acc, "view") && responds(sp, "setAccessoryView:")) MSG(void, sp, "setAccessoryView:", MSG0(id, acc, "view"));
        /* o painel do mOS roda modal (a folha também bloqueia até a escolha) */
        i64 r = MSG0(i64, sp, "runModal");
        if (r == 1) {
            id url = MSG0(id, sp, "URL");
            if (url && (opts & (1u << 24)) && responds(url, "URLByDeletingLastPathComponent")) url = MSG0(id, url, "URLByDeletingLastPathComponent");
            MSG(void, info, "setURL:", url);
            if (responds(sp, "isExtensionHidden")) MSG(void, info, "setFileExtensionHidden:", MSG0(BOOL, sp, "isExtensionHidden"));
            if (responds(sp, "tagNames")) { id t = MSG0(id, sp, "tagNames"); if (t) MSG(void, info, "setTagNames:", t); }
            result = 1;   /* NSModalResponseOK */
        }
    }
    if (done) ((void (*)(void *, i64))block_fn(done))(done, result);
}

/* ================================================================ registro */
void cx_appkit_sdk_objs_init(void);
void cx_appkit_sdk_init(void) {
    cx_class_t *k;
    /* NSFormCell / NSForm */
    k = ensure(&NSFormCell_c, &NSFormCell_m, "NSFormCell", "NSActionCell");
    ADD(k, "init", fc_init); ADD(k, "initTextCell:", fc_init_text); ADD(k, "initImageCell:", fc_init_image); ADD(k, "initWithCoder:", fc_init_coder);
    ADD(k, "title", fc_title); ADD(k, "setTitle:", fc_set_title); ADD(k, "titleFont", fc_title_font); ADD(k, "setTitleFont:", fc_set_title_font);
    ADD(k, "attributedTitle", fc_attr_title); ADD(k, "setAttributedTitle:", fc_set_attr_title); ADD(k, "setTitleWithMnemonic:", fc_set_title_mnemonic);
    ADD(k, "titleWidth", fc_title_w); ADD(k, "setTitleWidth:", fc_set_title_w); ADD(k, "titleWidth:", fc_title_w_for);
    PROP(k, "titleAlignment", "setTitleAlignment:", fcTitleAlign); PROP(k, "titleBaseWritingDirection", "setTitleBaseWritingDirection:", fcTitleDir);
    PROP(k, "preferredTextFieldWidth", "setPreferredTextFieldWidth:", fcPreferredW);
    PROP(k, "placeholderString", "setPlaceholderString:", fcPlaceholder); PROP(k, "placeholderAttributedString", "setPlaceholderAttributedString:", fcPlaceholderAttr);
    ADD(k, "isOpaque", fc_opaque); ADD(k, "cellSize", fc_cell_size); ADD(k, "drawWithFrame:inView:", fc_draw);
    k = ensure(&NSForm_c, &NSForm_m, "NSForm", "NSMatrix");
    ADD(k, "init", form_init); ADD(k, "initWithFrame:", form_init_frame); ADD(k, "initWithCoder:", form_init_coder);
    ADD(k, "indexOfSelectedItem", form_selected); ADD(k, "setEntryWidth:", form_set_entry_w); ADD(k, "setInterlineSpacing:", form_set_spacing);
    ADD(k, "setBordered:", form_set_bordered); ADD(k, "setBezeled:", form_set_bezeled); ADD(k, "setTitleAlignment:", form_set_title_align);
    ADD(k, "setTextAlignment:", form_set_text_align); ADD(k, "setTitleFont:", form_set_title_font); ADD(k, "setTextFont:", form_set_text_font);
    ADD(k, "cellAtIndex:", form_cell_at); ADD(k, "drawCellAtIndex:", form_draw_cell_at); ADD(k, "addEntry:", form_add_entry);
    ADD(k, "insertEntry:atIndex:", form_insert_entry); ADD(k, "removeEntryAtIndex:", form_remove_entry); ADD(k, "indexOfCellWithTag:", form_index_of_tag);
    ADD(k, "selectTextAtIndex:", form_select_text); ADD(k, "setFrameSize:", form_set_frame_size);
    ADD(k, "setTitleBaseWritingDirection:", form_set_title_dir); ADD(k, "setTextBaseWritingDirection:", form_set_text_dir);
    PROP(k, "preferredTextFieldWidth", "setPreferredTextFieldWidth:", formPreferredW); ADD(k, "mouseDown:", form_mouse_down);
    /* NSDrawer */
    k = ensure(&NSDrawer_c, &NSDrawer_m, "NSDrawer", "NSResponder");
    ADD(k, "initWithContentSize:preferredEdge:", dr_init); ADD(k, "parentWindow", dr_parent); ADD(k, "setParentWindow:", dr_set_parent);
    ADD(k, "contentView", dr_content); ADD(k, "setContentView:", dr_set_content); PROP(k, "preferredEdge", "setPreferredEdge:", drPrefEdge);
    ADD(k, "delegate", dr_delegate); ADD(k, "setDelegate:", dr_set_delegate); ADD(k, "open", dr_open); ADD(k, "openOnEdge:", dr_open_on);
    ADD(k, "close", dr_close); ADD(k, "open:", dr_open_s); ADD(k, "close:", dr_close_s); ADD(k, "toggle:", dr_toggle);
    ADD(k, "state", dr_state); ADD(k, "edge", dr_edge); ADD(k, "contentSize", dr_content_size); ADD(k, "setContentSize:", dr_set_content_size);
    ADD(k, "minContentSize", dr_min); ADD(k, "setMinContentSize:", dr_set_min); ADD(k, "maxContentSize", dr_max); ADD(k, "setMaxContentSize:", dr_set_max);
    ADD(k, "leadingOffset", dr_lead); ADD(k, "setLeadingOffset:", dr_set_lead); ADD(k, "trailingOffset", dr_trail); ADD(k, "setTrailingOffset:", dr_set_trail);
    ADD(k, "accessibilityRole", dr_ax_role);
    /* NSCachedImageRep */
    k = ensure(&NSCachedImageRep_c, &NSCachedImageRep_m, "NSCachedImageRep", "NSImageRep");
    ADD(k, "initWithWindow:rect:", cir_init_window); ADD(k, "initWithSize:depth:separate:alpha:", cir_init_size);
    ADD(k, "window", cir_window); ADD(k, "rect", cir_rect); ADD(k, "size", cir_size); ADD(k, "setSize:", cir_set_size);
    ADD(k, "pixelsWide", cir_px_w); ADD(k, "pixelsHigh", cir_px_h); ADD(k, "hasAlpha", cir_has_alpha); ADD(k, "_bitmapImageRep", cir_bitmap_rep);
    ADD(k, "draw", cir_draw); ADD(k, "drawAtPoint:", cir_draw_at); ADD(k, "drawInRect:", cir_draw_in);
    /* coleção */
    k = ensure(&NSCollectionViewLayoutInvalidationContext_c, &NSCollectionViewLayoutInvalidationContext_m, "NSCollectionViewLayoutInvalidationContext", "NSObject");
    ADD(k, "invalidateEverything", ic_everything); ADD(k, "invalidateDataSourceCounts", ic_counts);
    ADD(k, "_setInvalidateEverything:", ic_set_everything); ADD(k, "_setInvalidateDataSourceCounts:", ic_set_counts);
    ADD(k, "invalidateItemsAtIndexPaths:", ic_inv_items); ADD(k, "invalidateSupplementaryElementsOfKind:atIndexPaths:", ic_inv_supp);
    ADD(k, "invalidateDecorationElementsOfKind:atIndexPaths:", ic_inv_deco); ADD(k, "invalidatedItemIndexPaths", ic_items);
    ADD(k, "invalidatedSupplementaryIndexPaths", ic_supp); ADD(k, "invalidatedDecorationIndexPaths", ic_deco);
    ADD(k, "contentOffsetAdjustment", ic_offset); ADD(k, "setContentOffsetAdjustment:", ic_set_offset);
    ADD(k, "contentSizeAdjustment", ic_size_adj); ADD(k, "setContentSizeAdjustment:", ic_set_size_adj);
    k = ensure(&NSCollectionViewUpdateItem_c, &NSCollectionViewUpdateItem_m, "NSCollectionViewUpdateItem", "NSObject");
    ADD(k, "initWithInitialIndexPath:finalIndexPath:updateAction:", ui_init);
    ADD(k, "indexPathBeforeUpdate", ui_before); ADD(k, "indexPathAfterUpdate", ui_after); ADD(k, "updateAction", ui_action);
    k = ensure(&NSCollectionViewTransitionLayout_c, &NSCollectionViewTransitionLayout_m, "NSCollectionViewTransitionLayout", "NSCollectionViewLayout");
    ADD(k, "initWithCurrentLayout:nextLayout:", tl_init); ADD(k, "currentLayout", tl_current); ADD(k, "nextLayout", tl_next);
    ADD(k, "transitionProgress", tl_progress); ADD(k, "setTransitionProgress:", tl_set_progress);
    ADD(k, "updateValue:forAnimatedKey:", tl_update_value); ADD(k, "valueForAnimatedKey:", tl_value_for);
    ADD(k, "prepareLayout", tl_prepare); ADD(k, "collectionViewContentSize", tl_content);
    ADD(k, "layoutAttributesForElementsInRect:", tl_elements); ADD(k, "layoutAttributesForItemAtIndexPath:", tl_attrs_item);
    /* diffable */
    k = ensure(&_NSDiffableDataSourceSnapshot_c, &_NSDiffableDataSourceSnapshot_m, "_NSDiffableDataSourceSnapshot", "NSObject");
    ADD(k, "numberOfItems", sn_num_items); ADD(k, "numberOfSections", sn_num_sections); ADD(k, "sectionIdentifiers", sn_section_ids);
    ADD(k, "itemIdentifiers", sn_item_ids); ADD(k, "numberOfItemsInSection:", sn_num_in); ADD(k, "itemIdentifiersInSectionWithIdentifier:", sn_items_in);
    ADD(k, "sectionIdentifierForSectionContainingItemIdentifier:", sn_section_of); ADD(k, "indexOfItemIdentifier:", sn_index_of_item);
    ADD(k, "indexOfSectionIdentifier:", sn_index_of_section); ADD(k, "appendItemsWithIdentifiers:", sn_append);
    ADD(k, "appendItemsWithIdentifiers:intoSectionWithIdentifier:", sn_append_into);
    ADD(k, "insertItemsWithIdentifiers:beforeItemWithIdentifier:", sn_insert_before); ADD(k, "insertItemsWithIdentifiers:afterItemWithIdentifier:", sn_insert_after);
    ADD(k, "deleteItemsWithIdentifiers:", sn_delete_items); ADD(k, "deleteAllItems", sn_delete_all);
    ADD(k, "moveItemWithIdentifier:beforeItemWithIdentifier:", sn_move_before); ADD(k, "moveItemWithIdentifier:afterItemWithIdentifier:", sn_move_after);
    ADD(k, "reloadItemsWithIdentifiers:", sn_reload_items); ADD(k, "appendSectionsWithIdentifiers:", sn_append_sections);
    ADD(k, "insertSectionsWithIdentifiers:beforeSectionWithIdentifier:", sn_insert_sections_before);
    ADD(k, "insertSectionsWithIdentifiers:afterSectionWithIdentifier:", sn_insert_sections_after);
    ADD(k, "deleteSectionsWithIdentifiers:", sn_delete_sections);
    ADD(k, "moveSectionWithIdentifier:beforeSectionWithIdentifier:", sn_move_section_before);
    ADD(k, "moveSectionWithIdentifier:afterSectionWithIdentifier:", sn_move_section_after);
    ADD(k, "reloadSectionsWithIdentifiers:", sn_reload_sections); ADD(k, "copyWithZone:", sn_copy); ADD(k, "description", sn_desc);
    if (!kls("NSDiffableDataSourceSnapshot")) cx_define_class(&snap_pub_c, &snap_pub_m, "NSDiffableDataSourceSnapshot", k, 0);
    k = ensure(&NSCollectionViewDiffableDataSource_c, &NSCollectionViewDiffableDataSource_m, "NSCollectionViewDiffableDataSource", "NSObject");
    ADD(k, "initWithCollectionView:itemProvider:", cvd_init); ADD(k, "snapshot", dds_snapshot_copy);
    ADD(k, "applySnapshot:animatingDifferences:", cvd_apply); ADD(k, "itemIdentifierForIndexPath:", cvd_item_for);
    ADD(k, "indexPathForItemIdentifier:", cvd_ip_for); ADD(k, "supplementaryViewProvider", cvd_supp); ADD(k, "setSupplementaryViewProvider:", cvd_set_supp);
    ADD(k, "numberOfSectionsInCollectionView:", cvd_n_sections); ADD(k, "collectionView:numberOfItemsInSection:", cvd_n_items);
    ADD(k, "collectionView:itemForRepresentedObjectAtIndexPath:", cvd_item_view);
    ADD(k, "collectionView:viewForSupplementaryElementOfKind:atIndexPath:", cvd_supp_view);
    k = ensure(&NSTableViewDiffableDataSource_c, &NSTableViewDiffableDataSource_m, "NSTableViewDiffableDataSource", "NSObject");
    ADD(k, "initWithTableView:cellProvider:", tvd_init); ADD(k, "snapshot", dds_snapshot_copy);
    ADD(k, "applySnapshot:animatingDifferences:", tvd_apply); ADD(k, "applySnapshot:animatingDifferences:completion:", tvd_apply_c);
    ADD(k, "itemIdentifierForRow:", tvd_item_for_row); ADD(k, "rowForItemIdentifier:", tvd_row_for_item);
    ADD(k, "sectionIdentifierForRow:", tvd_section_for_row); ADD(k, "rowForSectionIdentifier:", tvd_row_for_section);
    ADD(k, "rowViewProvider", tvd_row_prov); ADD(k, "setRowViewProvider:", tvd_set_row_prov);
    ADD(k, "sectionHeaderViewProvider", tvd_header); ADD(k, "setSectionHeaderViewProvider:", tvd_set_header);
    PROP(k, "defaultRowAnimation", "setDefaultRowAnimation:", tvdAnim);
    ADD(k, "numberOfRowsInTableView:", tvd_n_rows); ADD(k, "tableView:viewForTableColumn:row:", tvd_view);
    ADD(k, "tableView:rowViewForRow:", tvd_row_view); ADD(k, "tableView:isGroupRow:", tvd_is_group);
    /* bindings e nib */
    k = ensure(&NSBindingSelectionMarker_c, &NSBindingSelectionMarker_m, "NSBindingSelectionMarker", "NSObject");
    CADD(k, "multipleValuesSelectionMarker", bsm_multiple); CADD(k, "noSelectionMarker", bsm_none); CADD(k, "notApplicableSelectionMarker", bsm_na);
    CADD(k, "setDefaultPlaceholder:forMarker:onClass:withBinding:", bsm_set_default);
    CADD(k, "defaultPlaceholderForMarker:onClass:withBinding:", bsm_get_default);
    ADD(k, "copyWithZone:", copy_zone_self); ADD(k, "description", bsm_desc);
    k = ensure(&NSDictionaryControllerKeyValuePair_c, &NSDictionaryControllerKeyValuePair_m, "NSDictionaryControllerKeyValuePair", "NSObject");
    PROP(k, "key", "setKey:", kvpKey); PROP(k, "value", "setValue:", kvpValue); PROP(k, "localizedKey", "setLocalizedKey:", kvpLocalized);
    ADD(k, "isExplicitlyIncluded", kvp_explicit); ADD(k, "_setExplicitlyIncluded:", kvp_set_explicit);
    k = ensure(&NSNibConnector_c, &NSNibConnector_m, "NSNibConnector", "NSObject");
    ADD(k, "source", nc_source); ADD(k, "setSource:", nc_set_source); ADD(k, "destination", nc_dest); ADD(k, "setDestination:", nc_set_dest);
    ADD(k, "label", nc_label); ADD(k, "setLabel:", s_ncLabel); ADD(k, "replaceObject:withObject:", nc_replace);
    ADD(k, "establishConnection", nc_establish); ADD(k, "initWithCoder:", nc_init_coder); ADD(k, "encodeWithCoder:", nc_encode);
    k = ensure(&NSNibOutletConnector_c, &NSNibOutletConnector_m, "NSNibOutletConnector", "NSNibConnector");
    ADD(k, "establishConnection", noc_establish);
    k = ensure(&NSNibControlConnector_c, &NSNibControlConnector_m, "NSNibControlConnector", "NSNibConnector");
    ADD(k, "establishConnection", ncc_establish);
    /* documento persistente e PDF */
    k = ensure(&NSPersistentDocument_c, &NSPersistentDocument_m, "NSPersistentDocument", "NSDocument");
    ADD(k, "managedObjectContext", pd_context); ADD(k, "setManagedObjectContext:", pd_set_context); ADD(k, "managedObjectModel", pd_model);
    ADD(k, "configurePersistentStoreCoordinatorForURL:ofType:modelConfiguration:storeOptions:error:", pd_configure_full);
    ADD(k, "configurePersistentStoreCoordinatorForURL:ofType:error:", pd_configure);
    ADD(k, "persistentStoreTypeForFileType:", pd_store_type); ADD(k, "readFromURL:ofType:error:", pd_read);
    ADD(k, "writeToURL:ofType:forSaveOperation:originalContentsURL:error:", pd_write);
    ADD(k, "revertToContentsOfURL:ofType:error:", pd_revert); ADD(k, "isDocumentEdited", pd_is_dirty);
    k = ensure(&NSPDFInfo_c, &NSPDFInfo_m, "NSPDFInfo", "NSObject");
    PROP(k, "URL", "setURL:", piURL); PROP(k, "isFileExtensionHidden", "setFileExtensionHidden:", piHidden);
    ADD(k, "tagNames", pi_tags); ADD(k, "setTagNames:", pi_set_tags); PROP(k, "orientation", "setOrientation:", piOrientation);
    ADD(k, "paperSize", pi_paper); ADD(k, "setPaperSize:", pi_set_paper); ADD(k, "attributes", pi_attrs);
    ADD(k, "copyWithZone:", pi_copy); ADD(k, "encodeWithCoder:", pi_encode); ADD(k, "initWithCoder:", pi_init_coder);
    k = ensure(&NSPDFPanel_c, &NSPDFPanel_m, "NSPDFPanel", "NSObject");
    CADD(k, "panel", pp_panel); PROP(k, "accessoryController", "setAccessoryController:", ppAccessory); PROP(k, "options", "setOptions:", ppOptions);
    ADD(k, "defaultFileName", pp_name); ADD(k, "setDefaultFileName:", pp_set_name);
    ADD(k, "beginSheetWithPDFInfo:modalForWindow:completionHandler:", pp_begin);
    (void)ret_self;
    cx_appkit_sdk_objs_init();
}
