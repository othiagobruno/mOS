/*
 * mOS libSystem — classes e funções privadas do AppKit que os navegadores WebKit (e outros apps que copiam o
 * ScrollbarThemeMac/ScrollingEffects do WebKit) ligam por nome (docs/lacunas/beatriz.md):
 *   - _NSScrollingMomentumCalculator: a inércia depois de soltar o trackpad (posição e velocidade no tempo, destino
 *     ajustável), pela física de appkit_scroll_core.c;
 *   - _NSScrollingPredominantAxisFilter: trava a rolagem num eixo quando o gesto é quase reto;
 *   - _NSElasticDeltaForTimeDelta, _NSElasticDeltaForReboundDelta, _NSReboundDeltaForElasticDelta: a borracha das
 *     bordas;
 *   - NSScrollerImp / NSScrollerImpPair: a barra de rolagem desenhada pelo app (geometria das partes, botão e trilha
 *     no contexto corrente, alfa, expandida, estilo) e o par horizontal/vertical de uma área de rolagem. O par guarda
 *     o estado; as animações de aparecer/sumir das barras sobrepostas não existem (o mOS usa o estilo clássico);
 *   - _NSRecommendedScrollerStyle, _NSPathForSystemFramework, _NSResetKillRingOperationFlag, NSDrawMenuBackground,
 *     NSInitializeCGFocusRingStyleForTime;
 *   - -[NSWindow windowRef] / -initWithWindowRef: (o WindowRef do mOS é o próprio NSWindow);
 *   - classes internas sem comportamento próprio além da superclasse: NSColorPopoverController, NSPopoverColorWell,
 *     NSServicesRolloverButtonCell, NSTextTouchBarItemController, NSToolbarItemViewer, NSToolbarView.
 * As assinaturas são as que o WebKit declara para essas SPI; os números da física são do mOS.
 * Registro: cx_appkit_privado_init(), chamado no fim do cx_appkit_input_init (as superclasses já existem).
 */
#include "foundation.h"
#include "sys.h"
#include "libc.h"
#include "appkit_scroll_core.h"

id objc_msgSend_stret(id self, SEL op, ...);
id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
id cx_color(double r, double g, double b, double a);

typedef struct { double x, y; } P;
typedef struct { double w, h; } S;
typedef struct { double x, y, w, h; } R;
void NSRectFill(R r);

#define K(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
K(_NSScrollingMomentumCalculator) K(_NSScrollingPredominantAxisFilter) K(NSScrollerImp) K(NSScrollerImpPair)
K(NSColorPopoverController) K(NSPopoverColorWell) K(NSServicesRolloverButtonCell) K(NSTextTouchBarItemController)
K(NSToolbarItemViewer) K(NSToolbarView)

static cx_class_t *kls(const char *n) { return cx_class_named(n); }
#define ADD(k, s, f) cx_add_method(k, s, (void *)(f))
#define CADD(k, s, f) cx_add_cmethod(k, s, (void *)(f))

/* estado de cada classe logo depois das ivars da superclasse (deslocamento guardado no registro) */
static u32 off_mom, off_axis, off_imp, off_pair;
#define ST(T, self, off) ((T *)((u8 *)(self) + (off)))

static cx_class_t *def(cx_class_t *c, cx_class_t *m, const char *name, const char *super, u32 extra, u32 *off) {
    cx_class_t *e = kls(name);
    if (e) { if (off) *off = 0; return 0; }   /* já existe (outro módulo): não redefine */
    cx_class_t *s = kls(super);
    if (!s) s = kls("NSObject");
    if (off) *off = cx_instance_size(s);
    return cx_define_class(c, m, name, s, extra);
}

/* ================================================================ _NSScrollingMomentumCalculator */
static id mom_init(id self, SEL c, P origin, P velocity, R doc, P clip_origin, S clip, S tol) {
    (void)c;
    if (!self || !off_mom) return self;
    sk_momentum_init(ST(sk_momentum, self, off_mom), (sk_pt){origin.x, origin.y}, (sk_pt){velocity.x, velocity.y},
                     (sk_rect){doc.x, doc.y, doc.w, doc.h}, (sk_pt){clip_origin.x, clip_origin.y}, clip.w, clip.h, tol.w, tol.h);
    return self;
}
static P mom_pos(id self, SEL c, double t) {
    (void)c;
    sk_pt p = sk_momentum_position(ST(sk_momentum, self, off_mom), t);
    return (P){p.x, p.y};
}
static P mom_vel(id self, SEL c, double t) {
    (void)c;
    sk_pt p = sk_momentum_velocity(ST(sk_momentum, self, off_mom), t);
    return (P){p.x, p.y};
}
static P mom_dest(id self, SEL c) { (void)c; sk_momentum *m = ST(sk_momentum, self, off_mom); return (P){m->dest.x, m->dest.y}; }
static void mom_set_dest(id self, SEL c, P d) { (void)c; sk_momentum_set_destination(ST(sk_momentum, self, off_mom), (sk_pt){d.x, d.y}); }
static double mom_duration(id self, SEL c) { (void)c; return ST(sk_momentum, self, off_mom)->duration; }
static BOOL yes_m(id s, SEL c) { (void)s; (void)c; return YES; }
static BOOL no_m(id s, SEL c) { (void)s; (void)c; return NO; }
static void noop(id s, SEL c) { (void)s; (void)c; }
static void noop1(id s, SEL c, id a) { (void)s; (void)c; (void)a; }

/* ================================================================ _NSScrollingPredominantAxisFilter */
static id axis_init(id self, SEL c) {
    (void)c;
    if (self && off_axis) sk_axis_reset(ST(sk_axis_filter, self, off_axis));
    return self;
}
static P axis_filter(id self, SEL c, P d, double ts) {
    (void)c;
    sk_pt o = sk_axis_filter_delta(ST(sk_axis_filter, self, off_axis), (sk_pt){d.x, d.y}, ts);
    return (P){o.x, o.y};
}
static void axis_reset(id self, SEL c) { (void)c; sk_axis_reset(ST(sk_axis_filter, self, off_axis)); }

/* ================================================================ borracha */
double _NSElasticDeltaForTimeDelta(double initial_position, double initial_velocity, double dt) {
    return sk_elastic_for_time(initial_position, initial_velocity, dt);
}
double _NSElasticDeltaForReboundDelta(double delta) { return sk_elastic_for_rebound(delta); }
double _NSReboundDeltaForElasticDelta(double delta) { return sk_rebound_for_elastic(delta); }

/* ================================================================ NSScrollerImp */
typedef struct {
    long style, control_size;
    BOOL horizontal, enabled, expanded, use_presentation, tracking;
    double proportion, value, presentation_value;
    double knob_alpha, track_alpha, ui_progress, expansion_progress;
    long knob_style;
    S bounds;
    id delegate;   /* não retido, como no AppKit */
} imp_t;

/* larguras do estilo clássico (NSScrollerStyleLegacy) e do sobreposto, por tamanho de controle */
static double imp_track_width(const imp_t *s) {
    static const double legacy[3] = {15, 11, 11}, overlay[3] = {16, 14, 14};
    long cs = s->control_size >= 0 && s->control_size <= 2 ? s->control_size : 0;
    return s->style == 1 ? overlay[cs] : legacy[cs];
}
static sk_scroller imp_geom(const imp_t *s) {
    sk_scroller g;
    g.w = s->bounds.w; g.h = s->bounds.h;
    if (g.w <= 0 || g.h <= 0) {
        double tw = imp_track_width(s);
        g.w = s->horizontal ? 100 : tw;
        g.h = s->horizontal ? tw : 100;
    }
    g.horizontal = s->horizontal;
    g.proportion = s->proportion > 0 ? s->proportion : 1;
    g.value = s->use_presentation ? s->presentation_value : s->value;
    g.min_knob = s->control_size ? 14 : 18;
    g.inset = s->style == 1 ? 3 : 2;
    return g;
}
static imp_t *imp_of(id self) { return off_imp ? ST(imp_t, self, off_imp) : 0; }
static id imp_init(id self, SEL c) {
    (void)c;
    imp_t *s = self ? imp_of(self) : 0;
    if (s) { s->enabled = YES; s->knob_alpha = 1; s->track_alpha = 1; s->proportion = 1; }
    return self;
}
/* +scrollerImpWithStyle:controlSize:horizontal:replacingScrollerImp: */
static id imp_with_style(id cls, SEL c, long style, long cs, BOOL horiz, id old) {
    (void)c;
    id o = MSG0(id, MSG0(id, cls, "alloc"), "init");
    imp_t *s = o ? imp_of(o) : 0;
    if (!s) return o ? objc_autorelease(o) : 0;
    s->style = style; s->control_size = cs; s->horizontal = horiz;
    imp_t *p = old && object_getClass(old) && cx_is_subclass(object_getClass(old), &NSScrollerImp_c) ? imp_of(old) : 0;
    if (p) {   /* troca de estilo: mantém valor, proporção, limites e delegate */
        s->value = p->value; s->proportion = p->proportion; s->bounds = p->bounds; s->delegate = p->delegate;
        s->enabled = p->enabled; s->presentation_value = p->presentation_value; s->use_presentation = p->use_presentation;
    }
    return objc_autorelease(o);
}
#define IMP_PROP_D(get, set, field) \
    static double get(id self, SEL c) { (void)c; imp_t *s = imp_of(self); return s ? s->field : 0; } \
    static void set(id self, SEL c, double v) { (void)c; imp_t *s = imp_of(self); if (s) s->field = v; }
#define IMP_PROP_B(get, set, field) \
    static BOOL get(id self, SEL c) { (void)c; imp_t *s = imp_of(self); return s ? s->field : NO; } \
    static void set(id self, SEL c, BOOL v) { (void)c; imp_t *s = imp_of(self); if (s) s->field = v; }
#define IMP_PROP_L(get, set, field) \
    static long get(id self, SEL c) { (void)c; imp_t *s = imp_of(self); return s ? s->field : 0; } \
    static void set(id self, SEL c, long v) { (void)c; imp_t *s = imp_of(self); if (s) s->field = v; }
IMP_PROP_D(i_prop, i_set_prop, proportion)
IMP_PROP_D(i_value, i_set_value, value)
IMP_PROP_D(i_pvalue, i_set_pvalue, presentation_value)
IMP_PROP_D(i_kalpha, i_set_kalpha, knob_alpha)
IMP_PROP_D(i_talpha, i_set_talpha, track_alpha)
IMP_PROP_D(i_uiprog, i_set_uiprog, ui_progress)
IMP_PROP_D(i_exprog, i_set_exprog, expansion_progress)
IMP_PROP_B(i_horiz, i_set_horiz, horizontal)
IMP_PROP_B(i_enabled, i_set_enabled, enabled)
IMP_PROP_B(i_expanded, i_set_expanded, expanded)
IMP_PROP_B(i_usepv, i_set_usepv, use_presentation)
IMP_PROP_B(i_tracking, i_set_tracking, tracking)
IMP_PROP_L(i_style, i_set_style, style)
IMP_PROP_L(i_csize, i_set_csize, control_size)
IMP_PROP_L(i_kstyle, i_set_kstyle, knob_style)
static S i_bounds(id self, SEL c) { (void)c; imp_t *s = imp_of(self); return s ? s->bounds : (S){0, 0}; }
static void i_set_bounds(id self, SEL c, S b) { (void)c; imp_t *s = imp_of(self); if (s) s->bounds = b; }
static id i_delegate(id self, SEL c) { (void)c; imp_t *s = imp_of(self); return s ? s->delegate : 0; }
static void i_set_delegate(id self, SEL c, id d) { (void)c; imp_t *s = imp_of(self); if (s) s->delegate = d; }
static double i_track_width(id self, SEL c) { (void)c; imp_t *s = imp_of(self); return s ? imp_track_width(s) : 15; }
static double i_knob_min(id self, SEL c) { (void)c; imp_t *s = imp_of(self); return s && s->control_size ? 14 : 18; }
static double i_inset(id self, SEL c) { (void)c; imp_t *s = imp_of(self); return s && s->style == 1 ? 3 : 2; }
static double i_zero(id self, SEL c) { (void)self; (void)c; return 0; }

/* NSScrollerPart: 0 nenhuma, 1 página anterior, 2 botão, 3 página seguinte, 4/5 linha (sem setas: vazio), 6 trilha */
static R part_rect(imp_t *s, long part) {
    sk_scroller g = imp_geom(s);
    sk_rect t = sk_scroller_track(&g), k = sk_scroller_knob(&g);
    switch (part) {
    case 2: return (R){k.x, k.y, k.w, k.h};
    case 6: return (R){0, 0, g.w, g.h};
    case 1: return g.horizontal ? (R){t.x, t.y, k.x - t.x, t.h} : (R){t.x, t.y, t.w, k.y - t.y};
    case 3: return g.horizontal ? (R){k.x + k.w, t.y, t.x + t.w - (k.x + k.w), t.h} : (R){t.x, k.y + k.h, t.w, t.y + t.h - (k.y + k.h)};
    default: return (R){0, 0, 0, 0};
    }
}
static R i_rect_for_part(id self, SEL c, long part) { (void)c; imp_t *s = imp_of(self); return s ? part_rect(s, part) : (R){0, 0, 0, 0}; }
static long i_test_part(id self, SEL c, P p) {
    (void)c;
    imp_t *s = imp_of(self);
    if (!s) return 0;
    static const long order[] = {2, 1, 3};
    for (int i = 0; i < 3; i++) {
        R r = part_rect(s, order[i]);
        if (r.w > 0 && r.h > 0 && p.x >= r.x && p.y >= r.y && p.x < r.x + r.w && p.y < r.y + r.h) return order[i];
    }
    return 0;
}
/* desenho no contexto corrente: botão arredondado escuro (claro no knobStyle 2), trilha clara */
static void rounded(R r, double rad) {
    id path = ((id (*)(id, SEL, R, double, double))objc_msgSend)((id)kls("NSBezierPath"),
        sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), r, rad, rad);
    if (path) MSG0(void, path, "fill");
    else NSRectFill(r);
}
static void paint_knob(imp_t *s) {
    R k = part_rect(s, 2);
    if (k.w <= 0 || k.h <= 0 || !s->enabled) return;
    double a = s->knob_alpha * (s->style == 1 ? 0.5 : 0.45);
    double w = s->knob_style == 2 ? 1.0 : 0.0;
    MSG0(void, cx_color(w, w, w, a), "setFill");
    rounded(k, (k.w < k.h ? k.w : k.h) / 2);
}
static void i_paint_knob(id self, SEL c) { (void)c; imp_t *s = imp_of(self); if (s) paint_knob(s); }
static void i_draw_knob(id self, SEL c) { i_paint_knob(self, c); }
static void paint_slot(imp_t *s, R r) {
    if (s->style == 1 && !s->expanded && s->track_alpha <= 0) return;
    MSG0(void, cx_color(0.98, 0.98, 0.98, s->track_alpha), "setFill");
    NSRectFill(r);
    /* linha de separação do lado do conteúdo */
    MSG0(void, cx_color(0.85, 0.85, 0.86, s->track_alpha), "setFill");
    NSRectFill(s->horizontal ? (R){r.x, r.y, r.w, 1} : (R){r.x, r.y, 1, r.h});
}
static void i_draw_slot(id self, SEL c, R r, BOOL highlight) { (void)c; (void)highlight; imp_t *s = imp_of(self); if (s) paint_slot(s, r); }
static void i_paint_track(id self, SEL c) { (void)c; imp_t *s = imp_of(self); if (s) paint_slot(s, part_rect(s, 6)); }
/* mouseEnteredScroller / mouseExitedScroller: o estilo sobreposto expande a barra sob o ponteiro */
static void i_entered(id self, SEL c) { (void)c; imp_t *s = imp_of(self); if (s && s->style == 1) { s->expanded = YES; s->track_alpha = 1; } }
static void i_exited(id self, SEL c) { (void)c; imp_t *s = imp_of(self); if (s && s->style == 1) { s->expanded = NO; } }

/* ================================================================ NSScrollerImpPair */
typedef struct { id horizontal, vertical, delegate; long style; BOOL live_resize; } pair_t;
static pair_t *pair_of(id self) { return off_pair ? ST(pair_t, self, off_pair) : 0; }
long _NSRecommendedScrollerStyle(void) {
    cx_class_t *sc = kls("NSScroller");
    return sc && cx_responds(sc->isa, sel_registerName("preferredScrollerStyle")) ? MSG0(long, (id)sc, "preferredScrollerStyle") : 0;
}
static id pair_init(id self, SEL c) { (void)c; pair_t *p = self ? pair_of(self) : 0; if (p) p->style = _NSRecommendedScrollerStyle(); return self; }
static id p_h(id self, SEL c) { (void)c; pair_t *p = pair_of(self); return p ? p->horizontal : 0; }
static id p_v(id self, SEL c) { (void)c; pair_t *p = pair_of(self); return p ? p->vertical : 0; }
static void p_set_h(id self, SEL c, id v) { (void)c; pair_t *p = pair_of(self); if (!p || p->horizontal == v) return; if (v) objc_retain(v); if (p->horizontal) objc_release(p->horizontal); p->horizontal = v; }
static void p_set_v(id self, SEL c, id v) { (void)c; pair_t *p = pair_of(self); if (!p || p->vertical == v) return; if (v) objc_retain(v); if (p->vertical) objc_release(p->vertical); p->vertical = v; }
static id p_delegate(id self, SEL c) { (void)c; pair_t *p = pair_of(self); return p ? p->delegate : 0; }
static void p_set_delegate(id self, SEL c, id d) { (void)c; pair_t *p = pair_of(self); if (p) p->delegate = d; }
static long p_style(id self, SEL c) { (void)c; pair_t *p = pair_of(self); return p ? p->style : 0; }
static void p_set_style(id self, SEL c, long st) {
    (void)c;
    pair_t *p = pair_of(self);
    if (!p) return;
    p->style = st;
    /* as barras trocam de estilo junto (scrollerImpWithStyle:...replacingScrollerImp:) */
    for (int i = 0; i < 2; i++) {
        id old = i ? p->vertical : p->horizontal;
        if (!old) continue;
        imp_t *s = imp_of(old);
        if (s) s->style = st;
    }
}
static BOOL p_live(id self, SEL c) { (void)c; pair_t *p = pair_of(self); return p && p->live_resize; }
static void p_start_live(id self, SEL c) { (void)c; pair_t *p = pair_of(self); if (p) p->live_resize = YES; }
static void p_end_live(id self, SEL c) { (void)c; pair_t *p = pair_of(self); if (p) p->live_resize = NO; }
static void p_dir(id self, SEL c, P d) { (void)self; (void)c; (void)d; }
static void p_moved(id self, SEL c, P d) { (void)self; (void)c; (void)d; }
static void p_dealloc(id self, SEL c) {
    pair_t *p = pair_of(self);
    if (p) { if (p->horizontal) objc_release(p->horizontal); if (p->vertical) objc_release(p->vertical); p->horizontal = p->vertical = 0; }
    IMP sup = cx_lookup(kls("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(self, c);
}
static void p_update_all(id cls, SEL c, long st) { (void)cls; (void)c; (void)st; }

/* ================================================================ funções */
/* caminho de um framework do sistema pelo nome ("WebKit" ou "WebKit.framework") */
id _NSPathForSystemFramework(id name) {
    if (!name || !cx_is_str(name)) return 0;
    const char *n = cx_cstr(name);
    usize l = strlen(n);
    char buf[512];
    int has_ext = l > 10 && !strcmp(n + l - 10, ".framework");
    snprintf(buf, sizeof buf, "/System/Library/Frameworks/%s%s", n, has_ext ? "" : ".framework");
    return cx_str(buf);
}
/* o mOS não tem kill ring (⌃K/⌃Y do Emacs) no NSTextView: não há marca de operação para zerar */
void _NSResetKillRingOperationFlag(void) {}
/* fundo de menu: o cinza claro translúcido dos menus do mOS no retângulo, recortado ao clipRect */
void NSDrawMenuBackground(R bounds, R clip, id view) {
    (void)view;
    R r = bounds;
    if (clip.w > 0 && clip.h > 0) {
        double x0 = r.x > clip.x ? r.x : clip.x, y0 = r.y > clip.y ? r.y : clip.y;
        double x1 = r.x + r.w < clip.x + clip.w ? r.x + r.w : clip.x + clip.w;
        double y1 = r.y + r.h < clip.y + clip.h ? r.y + r.h : clip.y + clip.h;
        if (x1 <= x0 || y1 <= y0) return;
        r = (R){x0, y0, x1 - x0, y1 - y0};
    }
    MSG0(void, cx_color(0.965, 0.965, 0.97, 0.97), "setFill");
    NSRectFill(r);
}
/* CGFocusRingStyle: o mOS preenche só a versão e a ordem (NSFocusRingOnly 0 → só o anel, Below 1, Above 2); o resto
 * do struct é ignorado pelo CG do mOS, que desenha o anel de foco do tema */
void NSInitializeCGFocusRingStyleForTime(u64 placement, void *style, double t) {
    (void)t;
    if (!style) return;
    u32 *f = (u32 *)style;
    f[0] = 0;
    f[1] = (u32)(placement <= 2 ? placement : 0);
}

/* WindowRef do Carbon: o mOS não tem janelas Carbon; o NSWindow é o próprio WindowRef (IsWindowVisible e afins, em
 * appkit_carbon2.c, aceitam o NSWindow) */
static id w_window_ref(id self, SEL c) { (void)c; return self; }
static id w_init_with_ref(id self, SEL c, id ref) {
    (void)c;
    cx_class_t *k = kls("NSWindow");
    if (ref && k && cx_is_subclass(object_getClass(ref), k)) { objc_release(self); return objc_retain(ref); }
    objc_release(self);
    return 0;
}

/* ================================================================ registro */
void cx_ax_chart_init(void);
void cx_appkit_privado_init(void) {
    cx_class_t *k;
    cx_ax_chart_init();   /* ax_chart.c: descritores de gráfico do Accessibility */
    if ((k = kls("NSWindow"))) {
        if (!cx_responds(k, sel_registerName("windowRef"))) ADD(k, "windowRef", w_window_ref);
        if (!cx_responds(k, sel_registerName("initWithWindowRef:"))) ADD(k, "initWithWindowRef:", w_init_with_ref);
    }
    if ((k = def(&_NSScrollingMomentumCalculator_c, &_NSScrollingMomentumCalculator_m, "_NSScrollingMomentumCalculator",
                 "NSObject", (u32)sizeof(sk_momentum), &off_mom))) {
        ADD(k, "initWithInitialOrigin:velocity:documentFrame:constrainedClippingOrigin:clippingSize:tolerance:", mom_init);
        ADD(k, "positionAtTime:", mom_pos);
        ADD(k, "velocityAtTime:", mom_vel);
        ADD(k, "destinationOrigin", mom_dest);
        ADD(k, "setDestinationOrigin:", mom_set_dest);
        ADD(k, "durationUntilStop", mom_duration);
        ADD(k, "retargetsToNearestDestination", no_m);
    }
    if ((k = def(&_NSScrollingPredominantAxisFilter_c, &_NSScrollingPredominantAxisFilter_m, "_NSScrollingPredominantAxisFilter",
                 "NSObject", (u32)sizeof(sk_axis_filter), &off_axis))) {
        ADD(k, "init", axis_init);
        ADD(k, "filterInputDelta:timestamp:", axis_filter);
        ADD(k, "reset", axis_reset);
    }
    if ((k = def(&NSScrollerImp_c, &NSScrollerImp_m, "NSScrollerImp", "NSObject", (u32)sizeof(imp_t), &off_imp))) {
        ADD(k, "init", imp_init);
        CADD(k, "scrollerImpWithStyle:controlSize:horizontal:replacingScrollerImp:", imp_with_style);
        ADD(k, "knobProportion", i_prop); ADD(k, "setKnobProportion:", i_set_prop);
        ADD(k, "doubleValue", i_value); ADD(k, "setDoubleValue:", i_set_value);
        ADD(k, "presentationValue", i_pvalue); ADD(k, "setPresentationValue:", i_set_pvalue);
        ADD(k, "usePresentationValue", i_usepv); ADD(k, "setUsePresentationValue:", i_set_usepv);
        ADD(k, "knobAlpha", i_kalpha); ADD(k, "setKnobAlpha:", i_set_kalpha);
        ADD(k, "trackAlpha", i_talpha); ADD(k, "setTrackAlpha:", i_set_talpha);
        ADD(k, "uiStateTransitionProgress", i_uiprog); ADD(k, "setUiStateTransitionProgress:", i_set_uiprog);
        ADD(k, "expansionTransitionProgress", i_exprog); ADD(k, "setExpansionTransitionProgress:", i_set_exprog);
        ADD(k, "isHorizontal", i_horiz); ADD(k, "setHorizontal:", i_set_horiz);
        ADD(k, "isEnabled", i_enabled); ADD(k, "setEnabled:", i_set_enabled);
        ADD(k, "isExpanded", i_expanded); ADD(k, "setExpanded:", i_set_expanded);
        ADD(k, "isTracking", i_tracking); ADD(k, "setTracking:", i_set_tracking);
        ADD(k, "scrollerStyle", i_style); ADD(k, "setScrollerStyle:", i_set_style);
        ADD(k, "controlSize", i_csize); ADD(k, "setControlSize:", i_set_csize);
        ADD(k, "knobStyle", i_kstyle); ADD(k, "setKnobStyle:", i_set_kstyle);
        ADD(k, "boundsSize", i_bounds); ADD(k, "setBoundsSize:", i_set_bounds);
        ADD(k, "delegate", i_delegate); ADD(k, "setDelegate:", i_set_delegate);
        ADD(k, "trackWidth", i_track_width); ADD(k, "trackBoxWidth", i_track_width);
        ADD(k, "knobMinLength", i_knob_min);
        ADD(k, "knobEndInset", i_inset); ADD(k, "trackEndInset", i_inset);
        ADD(k, "knobOverlapEndInset", i_zero); ADD(k, "trackOverlapEndInset", i_zero);
        ADD(k, "rectForPart:", i_rect_for_part);
        ADD(k, "testPart:", i_test_part);
        ADD(k, "paintKnob", i_paint_knob); ADD(k, "drawKnob", i_draw_knob);
        ADD(k, "drawKnobSlotInRect:highlight:", i_draw_slot); ADD(k, "paintTrack", i_paint_track);
        ADD(k, "mouseEnteredScroller", i_entered); ADD(k, "mouseExitedScroller", i_exited);
        ADD(k, "setNeedsDisplay:", noop1);
    }
    if ((k = def(&NSScrollerImpPair_c, &NSScrollerImpPair_m, "NSScrollerImpPair", "NSObject", (u32)sizeof(pair_t), &off_pair))) {
        ADD(k, "init", pair_init);
        ADD(k, "dealloc", p_dealloc);
        ADD(k, "horizontalScrollerImp", p_h); ADD(k, "setHorizontalScrollerImp:", p_set_h);
        ADD(k, "verticalScrollerImp", p_v); ADD(k, "setVerticalScrollerImp:", p_set_v);
        ADD(k, "delegate", p_delegate); ADD(k, "setDelegate:", p_set_delegate);
        ADD(k, "scrollerStyle", p_style); ADD(k, "setScrollerStyle:", p_set_style);
        ADD(k, "inLiveResize", p_live); ADD(k, "startLiveResize", p_start_live); ADD(k, "endLiveResize", p_end_live);
        ADD(k, "overlayScrollerStateIsLocked", no_m);
        ADD(k, "lockOverlayScrollerState:", noop1); ADD(k, "unlockOverlayScrollerState", noop);
        ADD(k, "flashScrollers", noop); ADD(k, "hideOverlayScrollers", noop);
        ADD(k, "contentAreaScrolled", noop); ADD(k, "contentAreaScrolledInDirection:", p_dir);
        ADD(k, "contentAreaWillDraw", noop); ADD(k, "contentAreaDidResize", noop); ADD(k, "contentAreaDidHide", noop);
        ADD(k, "beginScrollGesture", noop); ADD(k, "endScrollGesture", noop);
        ADD(k, "mouseEnteredContentArea", noop); ADD(k, "mouseExitedContentArea", noop);
        ADD(k, "mouseMovedInContentArea", noop); ADD(k, "mouseLocationInContentAreaChanged:", p_moved);
        ADD(k, "windowOrderedIn", noop); ADD(k, "windowOrderedOut", noop);
        ADD(k, "removeHorizontalScrollerImpIfVisible", noop); ADD(k, "removeVerticalScrollerImpIfVisible", noop);
        ADD(k, "isScrollerVisible:", yes_m);
        CADD(k, "_updateAllScrollerImpPairsForNewRecommendedScrollerStyle:", p_update_all);
    }
    def(&NSColorPopoverController_c, &NSColorPopoverController_m, "NSColorPopoverController", "NSViewController", 0, 0);
    def(&NSPopoverColorWell_c, &NSPopoverColorWell_m, "NSPopoverColorWell", "NSColorWell", 0, 0);
    def(&NSServicesRolloverButtonCell_c, &NSServicesRolloverButtonCell_m, "NSServicesRolloverButtonCell", "NSButtonCell", 0, 0);
    def(&NSTextTouchBarItemController_c, &NSTextTouchBarItemController_m, "NSTextTouchBarItemController", "NSObject", 0, 0);
    def(&NSToolbarItemViewer_c, &NSToolbarItemViewer_m, "NSToolbarItemViewer", "NSView", 0, 0);
    def(&NSToolbarView_c, &NSToolbarView_m, "NSToolbarView", "NSView", 0, 0);
}

/* NSSolariumEnabled(): o AppKit diz se o visual de vidro do macOS 26+ (Liquid Glass) está ligado. O mOS desenha o
 * visual anterior, então responde NO, como o macOS com o recurso desligado; o app segue pelo caminho sem vidro. */
BOOL NSSolariumEnabled(void) { return NO; }
