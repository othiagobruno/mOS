/*
 * mOS libSystem — HIToolbox (onda 6): vistas e controles. Controls.h, HIView.h, HIButtonViews.h, HITextViews.h,
 * HIImageViews.h, HIScrollView.h, HISegmentedView.h, HIWindowViews.h, HIToolboxDebugging.h e a parte de controles do
 * MacHelp.h, sobre o núcleo de hitoolbox_onda6_core.c.
 *
 * ControlRef/HIViewRef = o próprio NSView. Os controles padrão viram vistas do AppKit: botão e caixa de seleção são
 * NSButton, texto estático é NSTextField rótulo, ícone é NSImageView, HIScrollView é NSScrollView, vista segmentada é
 * NSSegmentedControl. A raiz de uma janela é a contentView. O estado que o AppKit não guarda fica no h6_view do núcleo
 * ou em propriedades internas do registro (criador 'm6vw'; só aparece para quem pede esse criador).
 *
 * Coordenadas: a HIView usa o sistema de cada vista (origem em cima, à esquerda). Os Rect do Control Manager são da
 * janela (porta) quando a janela não é composta e relativos à supervista quando é (kWindowCompositingAttribute), como
 * no Mac OS X. NULL nas conversões da HIView é a raiz da janela.
 *
 * Ordem das subvistas: no Carbon a primeira subvista é a da frente; no AppKit a da frente é a última de -subviews.
 * O foco do teclado anda na ordem de inclusão (a de -subviews).
 */
#include "hitoolbox_onda6.h"
void h6_views_relayout(void *parent);

typedef i16 v6_part;                             /* ControlPartCode / HIViewPartCode */

#define V6FC(a, b, c, d) (((u32)(a) << 24) | ((u32)(b) << 16) | ((u32)(c) << 8) | (u32)(d))
#define V6_CR V6FC('m', '6', 'v', 'w')          /* criador das propriedades internas deste arquivo */
#define V6_errDataSizeMismatch (-30591)
#define V6_errRootAlreadyExists (-30587)
#define V6_kWindowCompositing (1u << 19)

/* eventos de controle (CarbonEvents.h, HIView.h) */
enum {
    V6_Hit = 1, V6_SimulateHit = 2, V6_HitTest = 3, V6_SetFocusPart = 7, V6_Activate = 9, V6_Deactivate = 10,
    V6_SetCursor = 11, V6_TrackEntered = 23, V6_TrackExited = 24, V6_SetData = 103, V6_GetData = 104,
    V6_ValueChanged = 151, V6_AddedSub = 152, V6_RemovingSub = 153, V6_BoundsChanged = 154, V6_VisChanged = 157,
    V6_TitleChanged = 158, V6_OwnerChanged = 159, V6_HiliteChanged = 160, V6_EnabledChanged = 161,
    V6_GetOptimalBounds = 1003
};
#define V6_pAttributes V6FC('a', 't', 't', 'r')
#define V6_pOriginal V6FC('o', 'r', 'c', 't')
#define V6_pPrevious V6FC('p', 'r', 'c', 't')
#define V6_pCurrent V6FC('c', 'r', 'c', 't')
#define V6_pOptimal V6FC('c', 'o', 'b', 'n')
#define V6_pBaseline V6FC('c', 'o', 'b', 'o')
#define V6_pSubControl V6FC('c', 's', 'u', 'b')
#define V6_pPrevPart V6FC('c', 'o', 'p', 'c')
#define V6_pFocusAll V6FC('c', 'f', 'e', 'v')
#define V6_pDataTag V6FC('c', 'd', 't', 'g')
#define V6_pDataBuf V6FC('c', 'd', 'b', 'f')
#define V6_pDataSize V6FC('c', 'd', 'b', 's')
#define V6_pCurWindow V6FC('c', 'c', 'o', 'w')
#define V6_pOrigWindow V6FC('c', 'o', 'o', 'w')
#define V6_pTrackArea V6FC('c', 't', 'r', 'a')
#define V6_pWindowMouse V6FC('w', 'm', 'o', 'u')
#define V6_tEnum V6FC('e', 'n', 'u', 'm')
#define V6_tPtr V6FC('p', 't', 'r', ' ')
#define V6_tSInt32 V6FC('l', 'o', 'n', 'g')

/* partes (Controls.h, ControlDefinitions.h) */
#define V6_kLabelPart 1
#define V6_kEditTextPart 5
#define V6_kIconPart 7
#define V6_kButtonPart 10
#define V6_kCheckBoxPart 11
#define V6_kIndicatorPart 129
#define V6_kInactivePart 255
#define V6_kFocusNext (-1)
#define V6_kFocusPrev (-2)

/* ControlKind (assinatura 'appl') */
#define V6_appl V6FC('a', 'p', 'p', 'l')
#define V6_kPush V6FC('p', 'u', 's', 'h')
#define V6_kCheck V6FC('c', 'b', 'o', 'x')
#define V6_kRadio V6FC('r', 'd', 'i', 'o')
#define V6_kStaticText V6FC('s', 't', 'x', 't')
#define V6_kEditText V6FC('e', 'u', 't', 'x')
#define V6_kIcon V6FC('i', 'c', 'o', 'n')
#define V6_kImage V6FC('i', 'm', 'a', 'g')
#define V6_kScroll V6FC('s', 'c', 'r', 'l')
#define V6_kSegment V6FC('s', 'g', 'm', 't')
#define V6_kSlider V6FC('s', 'l', 'd', 'r')
#define V6_kProgress V6FC('p', 'r', 'g', 'b')
#define V6_kUserPane V6FC('u', 'p', 'a', 'n')
#define V6_kGrowBox V6FC('g', 'r', 'o', 'w')
#define V6_kRoot V6FC('r', 'o', 'o', 't')

/* features (Controls.h; os bits valem também como HIViewFeatures) */
#define V6_fEmbedding (1u << 1)
#define V6_fFocus (1u << 2)
#define V6_fActivate (1u << 4)
#define V6_fTracking (1u << 5)
#define V6_fData (1u << 6)
#define V6_fFocusOnClick (1u << 8)
#define V6_fBestRect (1u << 9)
#define V6_fAutoToggles (1u << 14)

/* tags de SetControlData/GetControlData */
#define V6_tagFont V6FC('f', 'o', 'n', 't')
#define V6_tagContent V6FC('c', 'o', 'n', 't')
#define V6_tagDefault V6FC('d', 'f', 'l', 't')
#define V6_tagCancel V6FC('c', 'n', 'c', 'l')
#define V6_tagCFString V6FC('c', 'f', 's', 't')
#define V6_tagText V6FC('t', 'e', 'x', 't')
#define V6_tagTextHeight V6FC('t', 'h', 'e', 'i')
#define V6_tagTrunc V6FC('t', 'r', 'u', 'n')
#define V6_tagMultiline V6FC('s', 't', 'i', 'm')
#define V6_tagKind V6FC('k', 'i', 'n', 'd')

/* propriedades internas (criador V6_CR) */
#define V6_pxContent V6FC('c', 'o', 'n', 't')
#define V6_pxStyle V6FC('f', 's', 't', 'y')
#define V6_pxAuto V6FC('a', 'u', 't', 'o')
#define V6_pxLayout V6FC('l', 'a', 'y', ' ')
#define V6_pxOrigin V6FC('b', 'o', 'r', 'i')
#define V6_pxText V6FC('t', 'x', 'i', 'n')
#define V6_pxDraw V6FC('d', 'r', 'a', 'w')
#define V6_pxDrag V6FC('d', 'r', 'a', 'g')
#define V6_pxAutoDrag V6FC('a', 'd', 'r', 'g')
#define V6_pxSegs V6FC('s', 'e', 'g', 's')
#define V6_pxGrow V6FC('g', 'b', 't', 'r')
#define V6_pxHelpCb V6FC('h', 'm', 'c', 'b')

/* ---- structs dos headers do HIToolbox (pack 2) */
H6_PACK_BEGIN
typedef struct { i16 contentType; void *ref; } v6_Content;                     /* ControlImageContentInfo */
typedef struct { u16 red, green, blue; } v6_RGB;
typedef struct { i16 flags, font, size, style, mode, just; v6_RGB fore, back; } v6_FontStyle;   /* ControlFontStyleRec */
typedef struct { void *toView; u16 kind; double offset; } v6_Side;            /* HISideBinding */
typedef struct { v6_Side top, left, bottom, right; } v6_Binding;
typedef struct { void *toView; u16 kind; double ratio; } v6_Scale;            /* HIAxisScale */
typedef struct { void *toView; u16 kind; double offset; } v6_Pos;             /* HIAxisPosition */
typedef struct { u32 version; v6_Binding binding; v6_Scale sx, sy; v6_Pos px, py; } v6_Layout;   /* HILayoutInfo */
typedef struct {
    u32 version, state; u16 fontID; u32 hflush, vflush, options, trunc, maxlines; u8 happened, filler; void *font;
} v6_TextInfo;                                                                 /* HIThemeTextInfo */
typedef struct {
    u32 contentType;
    union { id cfstr; u8 pstr[256]; struct { i16 resID, index; } res; void *te; i16 textRes; i16 strRes; } u;
} v6_HMContent;                                                                /* HMHelpContent */
typedef struct { i32 version; h6_Rect absHotRect; i16 tagSide; v6_HMContent content[2]; } v6_HMRec;   /* HMHelpContentRec */
H6_PACK_END
typedef struct { u32 sig; i32 num; } v6_ID;      /* ControlID / HIViewID */
typedef struct { u32 sig, kind; } v6_Kind;       /* ControlKind / HIViewKind */
typedef OSStatus (*v6_hmcb)(void *ctl, h6_Point globalMouse, i16 request, i16 *provided, v6_HMRec *content);

/* estado de layout guardado por vista */
typedef struct { v6_Layout info; int has, suspend; double pw, ph; } v6_lay;
/* estado das partes de texto (HIViewSetText* / HIViewGetThemeTextInfo) */
typedef struct { u32 hflush, vflush, trunc, set; } v6_txt;
/* segmento do Carbon (comportamento, comando, atributos) */
typedef struct { u32 behavior, cmd, attrs; } v6_seg;
/* desenho desligado: alfa de antes */
typedef struct { int off; double alpha; } v6_draw;

/* ---- outros módulos */
const char *cx_iconref_uti(void *ref);
int cx_fdprintf(int fd, const char *fmt, ...);
void CGContextSaveGState(void *c);
void CGContextRestoreGState(void *c);
void CGContextTranslateCTM(void *c, double x, double y);
void CGContextScaleCTM(void *c, double x, double y);
void CGContextDrawImage(void *c, h6_R r, void *img);
usize CGImageGetWidth(void *img);
usize CGImageGetHeight(void *img);
void *CGImageRetain(void *img);
double CTFontGetSize(id f);
id CTFontCopyPostScriptName(id f);
h6_R *HIShapeGetBounds(id s, h6_R *out);
u8 HIShapeContainsPoint(id s, const h6_P *p);
u8 HIShapeIsEmpty(id s);
char **GetResource(u32 type, i16 resid);
long GetHandleSize(char **h);

/* ================================================================ apoio */
static int is_a(const void *o, const char *cls) { return o && h6_is_kind_of(o, cls); }
static int resp(const void *o, const char *sel) { return o && cx_responds(object_getClass((id)o), sel_registerName(sel)); }
static h6_R rect_msg(id o, const char *sel, h6_R r, id other) {
    return ((h6_R (*)(id, SEL, h6_R, id))objc_msgSend_stret)(o, sel_registerName(sel), r, other);
}
static id subs_of(void *v) { return v ? MSG0(id, (id)v, "subviews") : 0; }
static u64 count_of(id arr) { return arr ? MSG0(u64, arr, "count") : 0; }
static id at(id arr, u64 i) { return MSG(id, arr, "objectAtIndex:", i); }
static void *win_of(void *v) { return h6_window_of_view(v); }
static id content_of(void *w) { return w && h6_is_window(w) ? MSG0(id, (id)w, "contentView") : 0; }
static int is_root(void *v) { void *w = win_of(v); return w && (id)v == content_of(w); }
/* supervista no sentido do Carbon: a raiz não tem */
static id sup_of(void *v) { return v && !is_root(v) ? MSG0(id, (id)v, "superview") : 0; }
static int flipped(void *v) { return v && MSG0(BOOL, (id)v, "isFlipped"); }
static int compositing(void *w) { h6_win *wi = h6_wininfo(w); return wi && (wi->attrs & V6_kWindowCompositing); }
static h6_view *peek(void *v) {                          /* h6_view sem criar registro */
    h6_rec *r = h6_find(v);
    return r && !r->pure && r->kind == H6_K_VIEW ? (h6_view *)r->ext : 0;
}
static h6_rec *rec_of(void *v) { return h6_is_view(v) ? h6_get(v, H6_K_VIEW) : 0; }

static int px_get(void *o, int kind, u32 tag, void *out, usize size) {
    h6_rec *r = h6_get(o, kind);
    usize got = 0;
    return r && h6_prop_get(r, 0, V6_CR, tag, size, &got, out, -1) == noErr && got == size;
}
static void px_set(void *o, int kind, u32 tag, const void *d, usize size) {
    h6_rec *r = h6_get(o, kind);
    if (r) h6_prop_set(r, 0, V6_CR, tag, size, d);
}
#define VGET(v, tag, out) px_get((v), H6_K_VIEW, (tag), (out), sizeof *(out))
#define VSET(v, tag, in) px_set((v), H6_K_VIEW, (tag), (in), sizeof *(in))

/* Carbon local (origem em cima) <-> AppKit local da vista */
static h6_P pt_to_ns(void *v, h6_P p) { if (!flipped(v)) { h6_R b = h6_ns_bounds((id)v); p.y = b.y + b.h - p.y; } return p; }
static h6_P pt_from_ns(void *v, h6_P p) { return pt_to_ns(v, p); }   /* a conta é a mesma nos dois sentidos */
static h6_R rc_to_ns(void *v, h6_R r) { if (!flipped(v)) { h6_R b = h6_ns_bounds((id)v); r.y = b.y + b.h - (r.y + r.h); } return r; }
static h6_R rc_from_ns(void *v, h6_R r) { return rc_to_ns(v, r); }

/* evento de controle com parâmetros já postos por quem chama (o '----' vai aqui) */
static cc_event *cev(void *v, u32 kind) {
    cc_event *e = cc_event_new(H6_kEventClassControl, kind, GetCurrentEventTime(), 0);
    if (e) { void *x = v; cc_event_set(e, H6_kEventParamDirectObject, H6_typeControlRef, sizeof x, &x); }
    return e;
}
/* manda o evento (quem chama libera) */
static OSStatus csend(void *v, cc_event *e, u32 opts) {
    h6_rec *r = rec_of(v);
    if (!r || !e) return paramErr;
    return SendEventToEventTargetWithOptions(e, &r->tgt, opts);
}
static void cnotify(void *v, u32 kind) { h6_control_event(v, kind, -1, 0); }
static void redraw(void *v) { if (v) MSG(void, (id)v, "setNeedsDisplay:", (BOOL)YES); }

/* ================================================================ valor, mínimo, máximo */
static int seg_count(void *v) { return is_a(v, "NSSegmentedControl") ? (int)MSG0(i64, (id)v, "segmentCount") : 0; }
static int has_double_value(void *v) {
    return is_a(v, "NSSlider") || is_a(v, "NSProgressIndicator") || is_a(v, "NSStepper") || is_a(v, "NSLevelIndicator");
}
static i32 get_min(void *v) {
    h6_view *vi = h6_viewinfo(v);
    if (is_a(v, "NSSlider")) return (i32)MSG0(double, (id)v, "minValue");
    if (is_a(v, "NSSegmentedControl")) return 0;
    return vi ? vi->min : 0;
}
static i32 get_max(void *v) {
    h6_view *vi = h6_viewinfo(v);
    if (is_a(v, "NSSlider")) return (i32)MSG0(double, (id)v, "maxValue");
    if (is_a(v, "NSSegmentedControl")) return seg_count(v);
    return vi ? vi->max : 0;
}
static i32 get_value(void *v) {
    h6_view *vi = h6_viewinfo(v);
    if (is_a(v, "NSButton")) { i64 s = MSG0(i64, (id)v, "state"); return s < 0 ? 2 : (i32)s; }
    if (is_a(v, "NSSegmentedControl")) return (i32)MSG0(i64, (id)v, "selectedSegment") + 1;
    if (has_double_value(v)) { double d = MSG0(double, (id)v, "doubleValue"); return (i32)(d < 0 ? d - 0.5 : d + 0.5); }
    return vi ? vi->value : 0;
}
static void set_value(void *v, i32 val) {
    h6_view *vi = h6_viewinfo(v);
    if (!vi) return;
    i32 lo = get_min(v), hi = get_max(v);
    if (hi >= lo) { if (val < lo) val = lo; if (val > hi) val = hi; }   /* o Carbon prende o valor no intervalo */
    vi->value = val;
    if (is_a(v, "NSButton")) MSG(void, (id)v, "setState:", (i64)(val == 2 ? -1 : val));
    else if (is_a(v, "NSSegmentedControl")) MSG(void, (id)v, "setSelectedSegment:", (i64)(val - 1));
    else if (has_double_value(v)) MSG(void, (id)v, "setDoubleValue:", (double)val);
    cnotify(v, V6_ValueChanged);
    redraw(v);
}
static void set_min(void *v, i32 m) {
    h6_view *vi = h6_viewinfo(v);
    if (!vi) return;
    vi->min = m; vi->has_minmax = 1;
    if (resp(v, "setMinValue:")) MSG(void, (id)v, "setMinValue:", (double)m);
    if (get_value(v) < m) set_value(v, m);
    redraw(v);
}
static void set_max(void *v, i32 m) {
    h6_view *vi = h6_viewinfo(v);
    if (!vi) return;
    vi->max = m; vi->has_minmax = 1;
    if (resp(v, "setMaxValue:")) MSG(void, (id)v, "setMaxValue:", (double)m);
    if (get_value(v) > m) set_value(v, m);
    redraw(v);
}

/* ================================================================ estado latente (ativo, habilitado, visível) */
static int own_enabled(void *v) { h6_view *vi = peek(v); return !(vi && vi->disabled); }
static int own_active(void *v) { h6_view *vi = peek(v); return !(vi && vi->inactive); }
static int eff_enabled(void *v) { for (void *p = v; p; p = sup_of(p)) if (!own_enabled(p)) return 0; return 1; }
static int eff_active(void *v) { for (void *p = v; p; p = sup_of(p)) if (!own_active(p)) return 0; return 1; }
static int eff_visible(void *v) { for (void *p = v; p; p = sup_of(p)) if (MSG0(BOOL, (id)p, "isHidden")) return 0; return 1; }
/* habilitado no AppKit = habilitado e ativo no Carbon, contando os ancestrais */
static void sync_enabled(void *v) {
    if (is_a(v, "NSControl")) MSG(void, (id)v, "setEnabled:", (BOOL)(eff_enabled(v) && eff_active(v)));
    id s = subs_of(v);
    for (u64 i = 0, n = count_of(s); i < n; i++) sync_enabled(at(s, i));
    redraw(v);
}
static OSStatus set_enabled(void *v, int on) {
    h6_view *vi = h6_viewinfo(v);
    if (!vi) return paramErr;
    int was = !vi->disabled;
    vi->disabled = !on;
    sync_enabled(v);
    if (was != !!on) cnotify(v, V6_EnabledChanged);
    return noErr;
}
static OSStatus set_active(void *v, int on) {
    h6_view *vi = h6_viewinfo(v);
    if (!vi) return paramErr;
    int was = !vi->inactive;
    vi->inactive = !on;
    sync_enabled(v);
    if (was != !!on) cnotify(v, on ? V6_Activate : V6_Deactivate);
    return noErr;
}
static OSStatus set_visible(void *v, int on, int draw) {
    if (!h6_is_view(v)) return paramErr;
    int was = !MSG0(BOOL, (id)v, "isHidden");
    MSG(void, (id)v, "setHidden:", (BOOL)!on);
    if (was != !!on) cnotify(v, V6_VisChanged);
    id sup = MSG0(id, (id)v, "superview");
    if (draw) { redraw(v); if (sup) redraw(sup); }
    return noErr;
}
static void set_hilite(void *v, v6_part part) {
    h6_view *vi = h6_viewinfo(v);
    if (!vi || vi->hilite == part) return;
    v6_part old = vi->hilite;
    vi->hilite = part;
    if (resp(v, "setHighlighted:")) MSG(void, (id)v, "setHighlighted:", (BOOL)(part != 0 && part != V6_kInactivePart));
    cc_event *e = cev(v, V6_HiliteChanged);
    if (e) {
        cc_event_set(e, H6_kEventParamControlPart, H6_typeControlPartCode, sizeof part, &part);
        cc_event_set(e, V6_pPrevPart, H6_typeControlPartCode, sizeof old, &old);
        csend(v, e, 0);
        cc_event_release(e);
    }
    redraw(v);
}

/* ================================================================ moldura e eventos de limites */
static void bounds_changed(void *v, h6_R old, h6_R now) {
    u32 attrs = 0;
    if (old.x != now.x || old.y != now.y) attrs |= 1u << 3;     /* kControlBoundsChangePositionChanged */
    if (old.w != now.w || old.h != now.h) attrs |= 1u << 2;     /* kControlBoundsChangeSizeChanged */
    if (!attrs) return;
    cc_event *e = cev(v, V6_BoundsChanged);
    if (e) {
        h6_Rect o = h6_to_qd(old), c = h6_to_qd(now);
        cc_event_set(e, V6_pAttributes, H6_typeUInt32, sizeof attrs, &attrs);
        cc_event_set(e, V6_pOriginal, H6_typeQDRectangle, sizeof o, &o);
        cc_event_set(e, V6_pPrevious, H6_typeQDRectangle, sizeof o, &o);
        cc_event_set(e, V6_pCurrent, H6_typeQDRectangle, sizeof c, &c);
        csend(v, e, 0);
        cc_event_release(e);
    }
    if (attrs & (1u << 2)) h6_views_relayout(v);
    redraw(v);
}
/* Rect do Control Manager: da janela quando ela não é composta */
static int window_coords(void *c) {
    void *w = win_of(c);
    id cv = content_of(w), sup = c ? MSG0(id, (id)c, "superview") : 0;
    return cv && sup && sup != cv && (id)c != cv && !compositing(w);
}
static h6_R ctl_rect(void *c) {
    if (is_root(c)) { h6_R b = h6_ns_bounds((id)c); b.x = b.y = 0; return b; }
    if (!window_coords(c)) return h6_view_frame(c);
    id cv = content_of(win_of(c)), sup = MSG0(id, (id)c, "superview");
    h6_R f = rect_msg(sup, "convertRect:toView:", h6_ns_frame((id)c), cv);
    return rc_from_ns(cv, f);
}
static void ctl_set_rect(void *c, h6_R r) {
    h6_R old = ctl_rect(c);
    if (window_coords(c)) {
        id cv = content_of(win_of(c)), sup = MSG0(id, (id)c, "superview");
        MSG(void, (id)c, "setFrame:", rect_msg(sup, "convertRect:fromView:", rc_to_ns(cv, r), cv));
    } else if (MSG0(id, (id)c, "superview")) h6_view_set_frame(c, r);
    else MSG(void, (id)c, "setFrame:", r);
    bounds_changed(c, old, ctl_rect(c));
}
static void view_set_frame(void *v, h6_R r) {
    h6_R old = h6_view_frame(v);
    if (MSG0(id, (id)v, "superview")) h6_view_set_frame(v, r); else MSG(void, (id)v, "setFrame:", r);
    bounds_changed(v, old, h6_view_frame(v));
}

/* ================================================================ raiz e criação */
static id root_of(void *w) {
    id cv = content_of(w);
    h6_win *wi = h6_wininfo(w);
    if (cv && wi && !wi->root) {
        wi->root = cv;
        h6_rec *r = h6_get(cv, H6_K_VIEW);
        h6_view *vi = h6_viewinfo(cv);
        if (r) r->features |= V6_fEmbedding;
        if (vi && !vi->ksig) { vi->ksig = V6_appl; vi->kkind = V6_kRoot; }
    }
    return cv;
}
static void kind_set(void *v, u32 kind, u32 features) {
    h6_view *vi = h6_viewinfo(v);
    h6_rec *r = rec_of(v);
    if (vi) { vi->ksig = V6_appl; vi->kkind = kind; }
    if (r) r->features = features;
}
/* põe a vista nova na raiz da janela (que fica dona dela) e aplica o Rect da janela */
static OSStatus place(void *w, id v, const h6_Rect *r, void **out) {
    if (out) *out = 0;
    if (!v) return h6_memFullErr;
    if (w && !h6_is_window(w)) { objc_release(v); return h6_errInvalidWindowRef; }
    if (w) {
        id root = root_of(w);
        if (root) { MSG(void, root, "addSubview:", v); objc_release(v); }
    }
    if (r) ctl_set_rect(v, h6_from_qd(r));
    sync_enabled(v);
    if (out) *out = v;
    return noErr;
}

/* alvo do AppKit dos controles criados aqui: o clique vira kEventControlHit, a ação e o comando do Carbon */
static id g_target;
static cx_class_t *g_target_cls;
static void ctl_hit(void *c, v6_part part, u32 mods) {
    h6_rec *r = rec_of(c);
    h6_view *vi = h6_viewinfo(c);
    if (!r || !vi) return;
    cc_event *e = cev(c, V6_Hit);
    OSStatus rc = h6_eventNotHandledErr;
    if (e) {
        cc_event_set(e, H6_kEventParamControlPart, H6_typeControlPartCode, sizeof part, &part);
        cc_event_set(e, H6_kEventParamKeyModifiers, H6_typeUInt32, sizeof mods, &mods);
        rc = csend(c, e, 0);
        cc_event_release(e);
    }
    if (vi->action) ((void (*)(void *, v6_part))vi->action)(c, part);
    if (rc == h6_eventNotHandledErr && r->cmd) {
        h6_HICommand cmd;
        memset(&cmd, 0, sizeof cmd);
        cmd.attributes = H6_kHICommandFromControl; cmd.commandID = r->cmd; cmd.menu.menuRef = c;
        h6_process_command(c, &cmd);
    }
}
static u32 carbon_mods(void) {
    id ev = NSApp ? MSG0(id, NSApp, "currentEvent") : 0;
    u64 ns = ev ? MSG0(u64, ev, "modifierFlags") : 0;
    u32 m = 0;
    if (ns & (1u << 20)) m |= 0x100;
    if (ns & (1u << 17)) m |= 0x200;
    if (ns & (1u << 16)) m |= 0x400;
    if (ns & (1u << 19)) m |= 0x800;
    if (ns & (1u << 18)) m |= 0x1000;
    return m;
}
static void tg_button(id self, SEL c, id sender) {
    (void)self; (void)c;
    h6_view *vi = h6_viewinfo(sender);
    if (!vi) return;
    v6_part part = V6_kButtonPart;
    if (vi->kkind == V6_kCheck || vi->kkind == V6_kRadio) {
        part = V6_kCheckBoxPart;
        int autotoggle = 0;
        VGET(sender, V6_pxAuto, &autotoggle);
        if (!autotoggle) MSG(void, sender, "setState:", (i64)(vi->value == 2 ? -1 : vi->value));   /* o Carbon não muda o valor */
        else vi->value = get_value(sender);
    }
    ctl_hit(sender, part, carbon_mods());
}
static v6_seg seg_info(void *v, int idx1);
static void tg_segment(id self, SEL c, id sender) {
    (void)self; (void)c;
    i64 s = MSG0(i64, sender, "selectedSegment");
    h6_view *vi = h6_viewinfo(sender);
    if (vi) vi->value = (i32)s + 1;
    v6_part part = (v6_part)(s + 1);
    if (s < 0) return;
    v6_seg g = seg_info(sender, (int)s + 1);
    h6_rec *r = rec_of(sender);
    u32 saved = r ? r->cmd : 0;
    if (r && g.cmd) r->cmd = g.cmd;                                 /* o comando do segmento vence o da vista */
    if (r && g.cmd && (g.attrs & 1u)) {                             /* kHISegmentSendCmdToUserFocus */
        void *w = win_of(sender);
        h6_win *wi = h6_wininfo(w);
        h6_HICommand cmd;
        memset(&cmd, 0, sizeof cmd);
        cmd.attributes = H6_kHICommandFromControl; cmd.commandID = g.cmd; cmd.menu.menuRef = sender;
        u32 keep = r->cmd; r->cmd = 0;
        ctl_hit(sender, part, carbon_mods());
        r->cmd = keep;
        h6_process_command(wi && wi->focus ? wi->focus : w, &cmd);
    } else ctl_hit(sender, part, carbon_mods());
    if (r) r->cmd = saved;
}
static id target(void) {
    if (g_target) return g_target;
    if (!g_target_cls) {
        g_target_cls = cx_define_class(calloc(1, sizeof(cx_class_t)), calloc(1, sizeof(cx_class_t)), "_CXHIControlTarget",
                                       h6_cls("NSObject"), 0);
        if (!g_target_cls) return 0;
        cx_add_method(g_target_cls, "h6button:", (void *)tg_button);
        cx_add_method(g_target_cls, "h6segment:", (void *)tg_segment);
    }
    g_target = MSG0(id, MSG0(id, (id)g_target_cls, "alloc"), "init");
    return g_target;
}
static void wire(id v, const char *sel) {
    id t = target();
    if (!t || !v) return;
    MSG(void, v, "setTarget:", t);
    MSG(void, v, "setAction:", sel_registerName(sel));
}

/* conteúdo de imagem (ControlImageContentInfo) → NSImage (autoliberada); erro em *err */
static id image_of(const v6_Content *ci, OSStatus *err) {
    *err = noErr;
    if (!ci || ci->contentType == 0) return 0;                       /* kControlContentTextOnly */
    if (ci->contentType == 132) {                                     /* kControlContentIconRef */
        const char *uti = cx_iconref_uti(ci->ref);
        if (!uti) { *err = paramErr; return 0; }
        id ws = MSG0(id, (id)h6_cls("NSWorkspace"), "sharedWorkspace");
        return ws ? MSG(id, ws, "iconForFileType:", cx_str(uti)) : 0;
    }
    if (ci->contentType == 134) {                                     /* kControlContentCGImageRef */
        if (!ci->ref) { *err = paramErr; return 0; }
        h6_S sz = {(double)CGImageGetWidth(ci->ref), (double)CGImageGetHeight(ci->ref)};
        id img = MSG(id, MSG0(id, (id)h6_cls("NSImage"), "alloc"), "initWithCGImage:size:", ci->ref, sz);
        return img ? objc_autorelease(img) : 0;
    }
    *err = h6_errDataNotSupported;      /* recursos e handles do QuickDraw (ícones 'ICN#', 'cicn', PICT) */
    return 0;
}
static OSStatus set_content(void *c, const v6_Content *ci) {
    OSStatus err;
    id img = image_of(ci, &err);
    if (err) return err;
    if (resp(c, "setImage:")) MSG(void, (id)c, "setImage:", img);
    else return h6_errDataNotSupported;
    v6_Content keep = *ci;
    VSET(c, V6_pxContent, &keep);
    redraw(c);
    return noErr;
}

/* estilo de fonte do Carbon → NSFont, cor e alinhamento do controle */
static double theme_font_size(i16 id_, int *bold) {
    *bold = 0;
    switch (id_) {
    case 1: case 2: if (id_ == 2) *bold = 1; return 11;    /* kThemeSmallSystemFont, ...Emphasized */
    case 3: return 12;                                        /* kThemeViewsFont */
    case 4: *bold = 1; return 13;                             /* kThemeEmphasizedSystemFont */
    case 6: return 10;                                        /* kThemeLabelFont */
    case 7: return 13;                                        /* kThemeSystemFontDetail */
    case 109: return 9;                                       /* kThemeMiniSystemFont */
    default: return 13;                                       /* kThemeSystemFont, kThemeApplicationFont... */
    }
}
static void apply_style(void *c, const v6_FontStyle *st) {
    v6_FontStyle keep = *st;
    VSET(c, V6_pxStyle, &keep);
    if (!is_a(c, "NSControl")) { redraw(c); return; }
    id NSFont = (id)h6_cls("NSFont"), NSColor = (id)h6_cls("NSColor");
    double size = 13;
    int bold = 0;
    if (st->flags & 0x80) size = theme_font_size(st->font, &bold);   /* kControlUseThemeFontIDMask */
    else if (st->flags & 0x01) size = st->font == 1 ? 12 : 13;       /* kControlUseFontMask: 0 sistema, 1 aplicação */
    if ((st->flags & 0x04) && st->size > 0) size = st->size;         /* kControlUseSizeMask */
    if (st->flags & 0x02) bold = (st->style & 1) != 0;               /* kControlUseFaceMask: bold */
    if (!st->flags || (st->flags & (0x01 | 0x02 | 0x04 | 0x80)))
        { id fnt = MSG(id, NSFont, bold ? "boldSystemFontOfSize:" : "systemFontOfSize:", size); MSG(void, (id)c, "setFont:", fnt); }
    if (st->flags & 0x08)                                             /* kControlUseForeColorMask */
        { id col = MSG(id, NSColor, "colorWithRed:green:blue:alpha:", st->fore.red / 65535.0, st->fore.green / 65535.0,
                       st->fore.blue / 65535.0, 1.0);
          MSG(void, (id)c, "setTextColor:", col); }
    else if (!st->flags) MSG(void, (id)c, "setTextColor:", MSG0(id, NSColor, "controlTextColor"));
    if (st->flags & 0x40) {                                           /* kControlUseJustMask */
        i64 a = st->just == 1 ? 2 : st->just == -1 ? 1 : 0;            /* teCenter, teFlushRight, teFlushLeft/Default */
        MSG(void, (id)c, "setAlignment:", a);
    } else if (!st->flags) MSG(void, (id)c, "setAlignment:", (i64)0);
    redraw(c);
}

OSErr CreateRootControl(void *window, void **out) {
    if (out) *out = 0;
    h6_win *wi = h6_wininfo(window);
    if (!wi) return h6_errInvalidWindowRef;
    int existed = wi->root != 0 || compositing(window);
    id cv = root_of(window);
    if (out) *out = cv;
    return existed ? V6_errRootAlreadyExists : (cv ? noErr : h6_errNoRootControl);
}
OSErr GetRootControl(void *window, void **out) {
    if (out) *out = 0;
    h6_win *wi = h6_wininfo(window);
    if (!wi) return h6_errInvalidWindowRef;
    if (!out) return paramErr;
    if (!wi->root && !compositing(window)) return h6_errNoRootControl;
    *out = root_of(window);
    return *out ? noErr : h6_errNoRootControl;
}
void *HIViewGetRoot(void *window) { return content_of(window); }

OSStatus CreatePushButtonControl(void *window, const h6_Rect *bounds, id title, void **out) {
    if (!out) return paramErr;
    id b = MSG(id, MSG0(id, (id)h6_cls("NSButton"), "alloc"), "initWithFrame:", ((h6_R){0, 0, 80, 20}));
    if (!b) return h6_memFullErr;
    MSG(void, b, "setButtonType:", (u64)7);          /* NSButtonTypeMomentaryPushIn */
    MSG(void, b, "setBezelStyle:", (u64)1);          /* NSBezelStyleRounded */
    MSG(void, b, "setTitle:", title ? title : cx_str(""));
    kind_set(b, V6_kPush, V6_fFocus | V6_fActivate | V6_fTracking | V6_fData | V6_fBestRect);
    h6_view *vi = h6_viewinfo(b);
    if (vi) { vi->min = 0; vi->max = 1; vi->title = h6_cfstr(title); }
    wire(b, "h6button:");
    return place(window, b, bounds, out);
}
OSStatus CreateCheckBoxControl(void *window, const h6_Rect *bounds, id title, i32 initial, Boolean autoToggle, void **out) {
    if (!out) return paramErr;
    id b = MSG(id, MSG0(id, (id)h6_cls("NSButton"), "alloc"), "initWithFrame:", ((h6_R){0, 0, 80, 18}));
    if (!b) return h6_memFullErr;
    MSG(void, b, "setButtonType:", (u64)3);          /* NSButtonTypeSwitch */
    MSG(void, b, "setTitle:", title ? title : cx_str(""));
    if (initial == 2 && resp(b, "setAllowsMixedState:")) MSG(void, b, "setAllowsMixedState:", (BOOL)YES);
    kind_set(b, V6_kCheck, V6_fFocus | V6_fActivate | V6_fTracking | V6_fData | V6_fBestRect | (autoToggle ? V6_fAutoToggles : 0));
    h6_view *vi = h6_viewinfo(b);
    if (vi) { vi->min = 0; vi->max = initial == 2 ? 2 : 1; vi->title = h6_cfstr(title); }
    int at_ = autoToggle != 0;
    VSET(b, V6_pxAuto, &at_);
    wire(b, "h6button:");
    OSStatus rc = place(window, b, bounds, out);
    if (rc == noErr) {
        if (vi) vi->value = initial < 0 ? 0 : initial > 2 ? 2 : initial;
        MSG(void, b, "setState:", (i64)(vi && vi->value == 2 ? -1 : vi ? vi->value : 0));
    }
    return rc;
}
OSStatus CreateStaticTextControl(void *window, const h6_Rect *bounds, id text, const v6_FontStyle *style, void **out) {
    if (!out) return paramErr;
    id t = MSG(id, (id)h6_cls("NSTextField"), "labelWithString:", text ? text : cx_str(""));
    if (!t) return h6_memFullErr;
    objc_retain(t);
    MSG(void, t, "setLineBreakMode:", (i64)0);       /* o texto estático do Carbon quebra linhas */
    if (resp(t, "setMaximumNumberOfLines:")) MSG(void, t, "setMaximumNumberOfLines:", (i64)0);
    kind_set(t, V6_kStaticText, V6_fActivate | V6_fData | V6_fBestRect);
    h6_view *vi = h6_viewinfo(t);
    if (vi) { vi->max = 0; vi->text = h6_cfstr(text); }
    OSStatus rc = place(window, t, bounds, out);
    if (rc == noErr && style) apply_style(t, style);
    return rc;
}
OSStatus CreateIconControl(void *window, const h6_Rect *bounds, const v6_Content *content, Boolean dontTrack, void **out) {
    if (!out) return paramErr;
    id iv = MSG(id, MSG0(id, (id)h6_cls("NSImageView"), "alloc"), "initWithFrame:", ((h6_R){0, 0, 32, 32}));
    if (!iv) return h6_memFullErr;
    if (resp(iv, "setImageScaling:")) MSG(void, iv, "setImageScaling:", (u64)3);   /* NSImageScaleProportionallyUpOrDown */
    kind_set(iv, V6_kIcon, V6_fActivate | V6_fData | (dontTrack ? 0 : V6_fTracking));
    h6_view *vi = h6_viewinfo(iv);
    if (vi) vi->max = 0;
    if (content) {
        OSStatus err = set_content(iv, content);
        if (err && err != h6_errDataNotSupported) { objc_release(iv); return err; }
    }
    return place(window, iv, bounds, out);
}
OSStatus HIScrollViewCreate(u32 options, void **out) {
    if (!out) return paramErr;
    *out = 0;
    if (options & ~0x1fu) return paramErr;           /* kHIScrollViewValidOptions */
    id sv = MSG(id, MSG0(id, (id)h6_cls("NSScrollView"), "alloc"), "initWithFrame:", ((h6_R){0, 0, 100, 100}));
    if (!sv) return h6_memFullErr;
    MSG(void, sv, "setHasVerticalScroller:", (BOOL)((options & 1) != 0));
    MSG(void, sv, "setHasHorizontalScroller:", (BOOL)((options & 2) != 0));
    MSG(void, sv, "setAutohidesScrollers:", (BOOL)NO);
    if (resp(sv, "setBorderType:")) MSG(void, sv, "setBorderType:", (u64)0);
    kind_set(sv, V6_kScroll, V6_fEmbedding);
    *out = sv;
    return noErr;
}

/* ================================================================ estado dos controles */
OSErr ActivateControl(void *c) { return set_active(c, 1); }
OSErr DeactivateControl(void *c) { return set_active(c, 0); }
OSErr EnableControl(void *c) { return set_enabled(c, 1); }
OSErr DisableControl(void *c) { return set_enabled(c, 0); }
Boolean IsControlActive(void *c) { return h6_is_view(c) && eff_active(c); }
Boolean IsControlVisible(void *c) { return h6_is_view(c) && eff_visible(c); }
Boolean IsValidControlHandle(void *c) { return c && !h6_is_pure(c) && h6_is_view(c); }
void HideControl(void *c) { set_visible(c, 0, 1); }
void ShowControl(void *c) { set_visible(c, 1, 1); }
OSErr SetControlVisibility(void *c, Boolean vis, Boolean draw) { return set_visible(c, vis, draw); }
OSStatus HIViewSetVisible(void *v, Boolean vis) { return set_visible(v, vis, 1); }
Boolean HIViewIsVisible(void *v) { return h6_is_view(v) && eff_visible(v); }
Boolean HIViewIsLatentlyVisible(void *v) { return h6_is_view(v) && !MSG0(BOOL, (id)v, "isHidden"); }
OSStatus HIViewSetEnabled(void *v, Boolean on) { return set_enabled(v, on); }
Boolean HIViewIsEnabled(void *v, Boolean *latent) {
    if (latent) *latent = h6_is_view(v) && own_enabled(v);
    return h6_is_view(v) && eff_enabled(v);
}
OSStatus HIViewSetActivated(void *v, Boolean on) { return set_active(v, on); }
Boolean HIViewIsActive(void *v, Boolean *latent) {
    if (latent) *latent = h6_is_view(v) && own_active(v);
    return h6_is_view(v) && eff_active(v);
}
void HiliteControl(void *c, v6_part part) { set_hilite(c, part); }
OSStatus HIViewSetHilite(void *v, v6_part part) { if (!h6_is_view(v)) return paramErr; set_hilite(v, part); return noErr; }
u16 GetControlHilite(void *c) { h6_view *vi = h6_viewinfo(c); return vi ? (u16)vi->hilite : 0; }
Boolean IsControlHilited(void *c) { h6_view *vi = h6_viewinfo(c); return vi && vi->hilite != 0 && vi->hilite != V6_kInactivePart; }

i16 GetControlValue(void *c) { i32 v = h6_is_view(c) ? get_value(c) : 0; return (i16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
void SetControlValue(void *c, i16 v) { if (h6_is_view(c)) set_value(c, v); }
i32 HIViewGetValue(void *v) { return h6_is_view(v) ? get_value(v) : 0; }
OSStatus HIViewSetValue(void *v, i32 val) { if (!h6_is_view(v)) return paramErr; set_value(v, val); return noErr; }
i32 HIViewGetMinimum(void *v) { return h6_is_view(v) ? get_min(v) : 0; }
i32 HIViewGetMaximum(void *v) { return h6_is_view(v) ? get_max(v) : 0; }
OSStatus HIViewSetMinimum(void *v, i32 m) { if (!h6_is_view(v)) return paramErr; set_min(v, m); return noErr; }
OSStatus HIViewSetMaximum(void *v, i32 m) { if (!h6_is_view(v)) return paramErr; set_max(v, m); return noErr; }
i32 HIViewGetViewSize(void *v) { h6_view *vi = h6_viewinfo(v); return vi ? vi->viewsize : 0; }
OSStatus HIViewSetViewSize(void *v, i32 size) {
    h6_view *vi = h6_viewinfo(v);
    if (!vi) return paramErr;
    vi->viewsize = size;
    if (is_a(v, "NSScroller") && resp(v, "setKnobProportion:")) {
        i32 range = get_max(v) - get_min(v);
        MSG(void, (id)v, "setKnobProportion:", (double)size / (double)(range + size > 0 ? range + size : 1));
    }
    redraw(v);
    return noErr;
}

/* ================================================================ moldura */
h6_Rect *GetControlBounds(void *c, h6_Rect *out) {
    if (!out) return 0;
    h6_R r = {0, 0, 0, 0};
    if (h6_is_view(c)) r = ctl_rect(c);
    *out = h6_to_qd(r);
    return out;
}
void MoveControl(void *c, i16 h, i16 v) {
    if (!h6_is_view(c) || is_root(c)) return;
    h6_R r = ctl_rect(c);
    r.x = h; r.y = v;
    ctl_set_rect(c, r);
}
void SizeControl(void *c, i16 w, i16 h) {
    if (!h6_is_view(c)) return;
    h6_R r = ctl_rect(c);
    r.w = w < 0 ? 0 : w; r.h = h < 0 ? 0 : h;
    if (is_root(c)) return;
    ctl_set_rect(c, r);
}
OSStatus HIViewGetFrame(void *v, h6_R *out) {
    if (!h6_is_view(v) || !out) return paramErr;
    *out = is_root(v) ? ctl_rect(v) : h6_view_frame(v);
    return noErr;
}
OSStatus HIViewSetFrame(void *v, const h6_R *r) {
    if (!h6_is_view(v) || !r) return paramErr;
    view_set_frame(v, *r);
    return noErr;
}
OSStatus HIViewMoveBy(void *v, double dx, double dy) {
    if (!h6_is_view(v)) return paramErr;
    h6_R f = h6_view_frame(v);
    f.x += dx; f.y += dy;
    view_set_frame(v, f);
    return noErr;
}
static h6_P bounds_origin(void *v) { h6_P o = {0, 0}; VGET(v, V6_pxOrigin, &o); return o; }
OSStatus HIViewGetBounds(void *v, h6_R *out) {
    if (!h6_is_view(v) || !out) return paramErr;
    h6_R b = h6_ns_bounds((id)v);
    h6_P o = bounds_origin(v);
    out->x = o.x; out->y = o.y; out->w = b.w; out->h = b.h;
    return noErr;
}
/* a origem dos limites desloca o conteúdo: as subvistas andam ao contrário */
OSStatus HIViewSetBoundsOrigin(void *v, double x, double y) {
    if (!h6_is_view(v)) return paramErr;
    h6_P o = bounds_origin(v);
    double dx = x - o.x, dy = y - o.y;
    if (dx == 0 && dy == 0) return noErr;
    id s = subs_of(v);
    for (u64 i = 0, n = count_of(s); i < n; i++) {
        id sub = at(s, i);
        h6_R f = h6_view_frame(sub);
        f.x -= dx; f.y -= dy;
        h6_view_set_frame(sub, f);
    }
    h6_P no = {x, y};
    VSET(v, V6_pxOrigin, &no);
    redraw(v);
    return noErr;
}
OSErr GetBestControlRect(void *c, h6_Rect *out, i16 *baseline) {
    if (!h6_is_view(c) || !out) return paramErr;
    h6_R cur = ctl_rect(c);
    cc_event *e = cev(c, V6_GetOptimalBounds);
    if (e) {
        OSStatus rc = csend(c, e, 1);
        h6_Rect opt;
        i16 bl = 0;
        if (rc == noErr && cc_event_get(e, V6_pOptimal, H6_typeQDRectangle, 0, sizeof opt, 0, &opt) == 0) {
            cc_event_get(e, V6_pBaseline, H6_typeSInt16, 0, sizeof bl, 0, &bl);
            cc_event_release(e);
            *out = opt;
            if (baseline) *baseline = bl;
            return noErr;
        }
        cc_event_release(e);
    }
    h6_S sz = {cur.w, cur.h};
    if (!h6_is_hiview(c)) sz = MSG0(h6_S, (id)c, "fittingSize");
    if (sz.w <= 0 || sz.h <= 0) { sz.w = cur.w; sz.h = cur.h; }
    h6_R best = {cur.x, cur.y, sz.w, sz.h};
    *out = h6_to_qd(best);
    if (baseline) {
        /* linha de base a partir de baixo, negativa (y para baixo): meio da caixa de texto mais o descendente
         * aproximado (0,2 do corpo; a fonte do AppKit do mOS não dá -descender) */
        id f = is_a(c, "NSControl") ? MSG0(id, (id)c, "font") : 0;
        double pt = f ? MSG0(double, f, "pointSize") : 13;
        double line = pt * 1.2, desc = pt * 0.2;
        double off = (sz.h - line) / 2 + desc;
        *baseline = (i16)-(off < 0 ? 0 : off + 0.5);
    }
    return noErr;
}
OSStatus HIViewGetOptimalBounds(void *v, h6_R *out, double *baseline) {
    if (!h6_is_view(v)) return paramErr;
    h6_Rect r;
    i16 bl = 0;
    OSErr rc = GetBestControlRect(v, &r, &bl);
    if (rc) return rc;
    h6_R b = h6_from_qd(&r);
    if (out) { out->x = 0; out->y = 0; out->w = b.w; out->h = b.h; }
    if (baseline) *baseline = bl;
    return noErr;
}

/* ================================================================ hierarquia */
/* o conteúdo de um NSScrollView fica numa NSClipView: para o Carbon, a supervista é a própria vista de rolagem */
static id carbon_sup(void *v) {
    id s = sup_of(v);
    if (s && is_a(s, "NSClipView")) { id sv = MSG0(id, s, "superview"); if (is_a(sv, "NSScrollView") && MSG0(id, sv, "documentView") == (id)v) return sv; }
    return s;
}
OSErr GetSuperControl(void *c, void **out) {
    if (out) *out = 0;
    if (!h6_is_view(c) || !out) return paramErr;
    id s = carbon_sup(c);
    if (!s) return h6_errNoRootControl;
    *out = s;
    return noErr;
}
void *HIViewGetSuperview(void *v) { return h6_is_view(v) ? (void *)carbon_sup(v) : 0; }
void *HIViewGetWindow(void *v) { return h6_is_view(v) ? win_of(v) : 0; }
void *GetControlOwner(void *c) { return h6_is_view(c) ? win_of(c) : 0; }
i64 HIViewCountSubviews(void *v) { return h6_is_view(v) ? (i64)count_of(subs_of(v)) : 0; }
OSStatus HIViewGetIndexedSubview(void *v, i64 idx, void **out) {
    if (out) *out = 0;
    if (!h6_is_view(v) || !out) return paramErr;
    id s = subs_of(v);
    i64 n = (i64)count_of(s);
    if (idx < 1 || idx > n) return paramErr;
    *out = at(s, (u64)(n - idx));                        /* 1 = a da frente */
    return noErr;
}
OSErr GetIndexedSubControl(void *c, u16 idx, void **out) { return (OSErr)HIViewGetIndexedSubview(c, idx, out); }
void *HIViewGetFirstSubview(void *v) {
    id s = h6_is_view(v) ? subs_of(v) : 0;
    u64 n = count_of(s);
    return n ? at(s, n - 1) : 0;
}
void *HIViewGetNextView(void *v) {
    id sup = h6_is_view(v) ? MSG0(id, (id)v, "superview") : 0;
    if (!sup || is_root(v)) return 0;
    id s = subs_of(sup);
    for (u64 i = 0, n = count_of(s); i < n; i++)
        if (at(s, i) == (id)v) return i ? at(s, i - 1) : 0;    /* a próxima fica atrás */
    return 0;
}
static void owner_changed(void *v, void *oldw) {
    void *nw = win_of(v);
    if (nw == oldw) return;
    cc_event *e = cev(v, V6_OwnerChanged);
    if (!e) return;
    cc_event_set(e, V6_pOrigWindow, H6_typeWindowRef, sizeof oldw, &oldw);
    cc_event_set(e, V6_pCurWindow, H6_typeWindowRef, sizeof nw, &nw);
    csend(v, e, 1);
    cc_event_release(e);
}
static void forget_focus(void *v, void *w) {
    h6_win *wi = h6_wininfo(w);
    if (!wi || !wi->focus) return;
    for (void *p = wi->focus; p; p = MSG0(id, (id)p, "superview"))
        if (p == v) { h6_view *vi = peek(wi->focus); if (vi) vi->focus_part = 0; wi->focus = 0; return; }
}
OSStatus HIViewAddSubview(void *parent, void *child) {
    if (!h6_is_view(parent) || !h6_is_view(child) || parent == child) return paramErr;
    for (void *p = parent; p; p = MSG0(id, (id)p, "superview")) if (p == child) return paramErr;   /* ciclo */
    /* a referência de quem chama passa para o pai (como no HIToolbox: a janela descarta as vistas); vinda de outro pai,
     * a vista só muda de lugar */
    void *oldw = win_of(child);
    id old = MSG0(id, (id)child, "superview");
    if (old) { objc_retain((id)child); forget_focus(child, oldw); MSG0(void, (id)child, "removeFromSuperview"); }
    if (is_a(parent, "NSScrollView")) MSG(void, (id)parent, "setDocumentView:", (id)child);   /* o conteúdo rolável */
    else MSG(void, (id)parent, "addSubview:", (id)child);
    objc_release((id)child);
    h6_get(child, H6_K_VIEW);                            /* o pai do alvo passa a ser a nova supervista */
    v6_lay l;
    if (VGET(child, V6_pxLayout, &l)) { h6_R pb = h6_ns_bounds((id)MSG0(id, (id)child, "superview")); l.pw = pb.w; l.ph = pb.h; VSET(child, V6_pxLayout, &l); }
    cc_event *e = cev(parent, V6_AddedSub);
    if (e) {
        void *x = child;
        cc_event_set(e, V6_pSubControl, H6_typeControlRef, sizeof x, &x);
        csend(parent, e, 1);
        cc_event_release(e);
    }
    owner_changed(child, oldw);
    sync_enabled(child);
    return noErr;
}
OSStatus HIViewRemoveFromSuperview(void *v) {
    if (!h6_is_view(v)) return paramErr;
    id sup = MSG0(id, (id)v, "superview");
    if (!sup || is_root(v)) return paramErr;
    void *oldw = win_of(v);
    cc_event *e = cev(sup, V6_RemovingSub);
    if (e) {
        void *x = v;
        cc_event_set(e, V6_pSubControl, H6_typeControlRef, sizeof x, &x);
        csend(sup, e, 1);
        cc_event_release(e);
    }
    forget_focus(v, oldw);
    objc_retain((id)v);                                  /* a referência do pai fica com quem chama, como no HIToolbox */
    MSG0(void, (id)v, "removeFromSuperview");
    h6_get(v, H6_K_VIEW);
    owner_changed(v, oldw);
    sync_enabled(v);
    redraw(sup);
    return noErr;
}
OSStatus HIViewSetZOrder(void *v, u32 op, void *other) {
    if (!h6_is_view(v) || (op != 1 && op != 2)) return paramErr;   /* kHIViewZOrderAbove / Below */
    id sup = MSG0(id, (id)v, "superview");
    if (!sup) return paramErr;
    if (other && (other == v || MSG0(id, (id)other, "superview") != sup)) return paramErr;
    objc_retain((id)v);
    void *w = win_of(v);
    id fr = w ? MSG0(id, (id)w, "firstResponder") : 0;
    MSG0(void, (id)v, "removeFromSuperview");
    MSG(void, sup, "addSubview:positioned:relativeTo:", (id)v, (i64)(op == 1 ? 1 : -1), (id)other);
    if (fr == (id)v && w) MSG(BOOL, (id)w, "makeFirstResponder:", (id)v);
    h6_get(v, H6_K_VIEW);
    objc_release((id)v);
    redraw(sup);
    return noErr;
}

/* ================================================================ busca */
static int id_matches(void *v, v6_ID want) {
    h6_rec *r = h6_find(v);
    if (r && (r->id_sig || r->id_num)) return r->id_sig == want.sig && r->id_num == want.num;
    return is_root(v) && want.sig == V6FC('w', 'i', 'n', 'd') && want.num == 1;   /* kHIViewWindowContentID */
}
static void *find_id(void *v, v6_ID want) {
    if (id_matches(v, want)) return v;
    id s = subs_of(v);
    for (u64 i = 0, n = count_of(s); i < n; i++) { void *f = find_id(at(s, i), want); if (f) return f; }
    return 0;
}
OSStatus HIViewFindByID(void *start, v6_ID want, void **out) {
    if (out) *out = 0;
    if (!h6_is_view(start) || !out) return paramErr;
    *out = find_id(start, want);
    return *out ? noErr : h6_errUnknownControl;
}
OSStatus GetControlByID(void *window, const v6_ID *want, void **out) {
    if (out) *out = 0;
    if (!h6_is_window(window)) return h6_errInvalidWindowRef;
    if (!want || !out) return paramErr;
    id cv = content_of(window);
    *out = cv ? find_id(cv, *want) : 0;
    return *out ? noErr : h6_errUnknownControl;
}
/* vista mais funda sob um ponto local do Carbon da vista v (0 se nenhuma subvista) */
static void *hit_sub(void *v, h6_P p) {
    id s = subs_of(v);
    h6_P pa = pt_to_ns(v, p);
    for (u64 n = count_of(s); n > 0; n--) {
        id sub = at(s, n - 1);
        if (MSG0(BOOL, sub, "isHidden")) continue;
        h6_P q = MSG(h6_P, sub, "convertPoint:fromView:", pa, (id)v);
        h6_R b = h6_ns_bounds(sub);
        if (q.x < b.x || q.y < b.y || q.x >= b.x + b.w || q.y >= b.y + b.h) continue;
        void *deep = hit_sub(sub, pt_from_ns(sub, q));
        return deep ? deep : sub;
    }
    return 0;
}
static v6_part part_at(void *c, h6_P local) {
    if (!eff_enabled(c) || !eff_active(c)) return 0;
    cc_event *e = cev(c, V6_HitTest);
    if (e) {
        v6_part part = 0;
        cc_event_set(e, H6_kEventParamMouseLocation, H6_typeHIPoint, sizeof local, &local);
        OSStatus rc = csend(c, e, 1);
        if (rc == noErr) cc_event_get(e, H6_kEventParamControlPart, H6_typeControlPartCode, 0, sizeof part, 0, &part);
        cc_event_release(e);
        if (rc == noErr) return part;
    }
    h6_view *vi = peek(c);
    if (vi && (vi->kkind == V6_kCheck || vi->kkind == V6_kRadio)) return V6_kCheckBoxPart;
    if (is_a(c, "NSButton")) return V6_kButtonPart;
    if (is_a(c, "NSTextField")) return MSG0(BOOL, (id)c, "isEditable") ? V6_kEditTextPart : 0;
    if (is_a(c, "NSImageView")) return V6_kIconPart;
    if (is_a(c, "NSSlider")) return V6_kIndicatorPart;
    if (is_a(c, "NSSegmentedControl")) return (v6_part)(MSG0(i64, (id)c, "selectedSegment") + 1);
    return is_a(c, "NSControl") ? V6_kLabelPart : 0;
}
void *FindControlUnderMouse(h6_Point where, void *window, v6_part *part) {
    if (part) *part = 0;
    id cv = content_of(window);
    if (!cv) return 0;
    h6_P p = {where.h, where.v};
    void *c = hit_sub(cv, p);
    if (!c) return 0;
    if (part) {
        h6_P q = pt_from_ns(c, MSG(h6_P, (id)c, "convertPoint:fromView:", pt_to_ns(cv, p), cv));
        *part = part_at(c, q);
    }
    return c;
}
/* ponto do evento de mouse → coordenadas da janela do AppKit */
OSStatus HIViewGetViewForMouseEvent(void *v, cc_event *ev, void **out) {
    if (out) *out = 0;
    if (!h6_is_view(v) || !ev || !out) return paramErr;
    void *w = win_of(v);
    if (!w) { *out = v; return noErr; }
    h6_R wf = h6_ns_frame((id)w);
    h6_P g, base;
    if (GetEventParameter(ev, V6_pWindowMouse, H6_typeHIPoint, 0, sizeof g, 0, &g) == noErr) {
        base.x = g.x; base.y = wf.h - g.y;                              /* estrutura da janela, y para baixo */
    } else if (GetEventParameter(ev, H6_kEventParamMouseLocation, H6_typeHIPoint, 0, sizeof g, 0, &g) == noErr) {
        base.x = g.x - wf.x; base.y = (h6_screen_h() - g.y) - wf.y;     /* global do Carbon */
    } else { *out = v; return noErr; }
    h6_P local = pt_from_ns(v, MSG(h6_P, (id)v, "convertPoint:fromView:", base, (id)0));
    void *deep = hit_sub(v, local);
    *out = deep ? deep : v;
    return noErr;
}
OSStatus HIViewConvertPoint(h6_P *p, void *src, void *dst) {
    if (!p || (!src && !dst)) return paramErr;
    if (!src) src = content_of(win_of(dst));
    if (!dst) dst = content_of(win_of(src));
    if (!h6_is_view(src) || !h6_is_view(dst)) return paramErr;
    h6_P q = MSG(h6_P, (id)dst, "convertPoint:fromView:", pt_to_ns(src, *p), (id)src);
    *p = pt_from_ns(dst, q);
    return noErr;
}
OSStatus HIViewConvertRect(h6_R *r, void *src, void *dst) {
    if (!r || (!src && !dst)) return paramErr;
    if (!src) src = content_of(win_of(dst));
    if (!dst) dst = content_of(win_of(src));
    if (!h6_is_view(src) || !h6_is_view(dst)) return paramErr;
    *r = rc_from_ns(dst, rect_msg((id)dst, "convertRect:fromView:", rc_to_ns(src, *r), (id)src));
    return noErr;
}

/* ================================================================ ID, tipo, recursos, comando, ação, alvo */
OSStatus SetControlID(void *c, const v6_ID *in) {
    h6_rec *r = rec_of(c);
    if (!r || !in) return paramErr;
    r->id_sig = in->sig; r->id_num = in->num;
    return noErr;
}
OSStatus HIViewSetID(void *v, v6_ID in) { return SetControlID(v, &in); }
OSStatus HIViewGetID(void *v, v6_ID *out) {
    h6_rec *r = rec_of(v);
    if (!r || !out) return paramErr;
    out->sig = r->id_sig; out->num = r->id_num;
    if (!out->sig && !out->num && is_root(v)) { out->sig = V6FC('w', 'i', 'n', 'd'); out->num = 1; }
    return noErr;
}
OSStatus SetControlCommandID(void *c, u32 cmd) { h6_rec *r = rec_of(c); if (!r) return paramErr; r->cmd = cmd; return noErr; }
OSStatus HIViewSetCommandID(void *v, u32 cmd) { return SetControlCommandID(v, cmd); }
OSStatus HIViewGetCommandID(void *v, u32 *out) { h6_rec *r = rec_of(v); if (!r || !out) return paramErr; *out = r->cmd; return noErr; }
void SetControlAction(void *c, void *proc) {
    h6_view *vi = h6_viewinfo(c);
    if (vi) vi->action = proc == (void *)-1 ? 0 : proc;    /* (ControlActionUPP)-1: a ação própria do controle */
}
void *GetControlEventTarget(void *c) { h6_rec *r = rec_of(c); return r ? &r->tgt : 0; }

static v6_Kind kind_of(void *v) {
    v6_Kind k = {V6_appl, V6_kUserPane};
    h6_view *vi = h6_viewinfo(v);
    if (vi && vi->ksig) { k.sig = vi->ksig; k.kind = vi->kkind; return k; }
    if (is_root(v)) k.kind = V6_kRoot;
    else if (is_a(v, "NSSegmentedControl")) k.kind = V6_kSegment;
    else if (is_a(v, "NSButton")) k.kind = V6_kPush;
    else if (is_a(v, "NSTextField")) k.kind = MSG0(BOOL, (id)v, "isEditable") ? V6_kEditText : V6_kStaticText;
    else if (is_a(v, "NSImageView")) k.kind = V6_kImage;
    else if (is_a(v, "NSScrollView")) k.kind = V6_kScroll;
    else if (is_a(v, "NSSlider")) k.kind = V6_kSlider;
    else if (is_a(v, "NSProgressIndicator")) k.kind = V6_kProgress;
    return k;
}
OSStatus GetControlKind(void *c, v6_Kind *out) { if (!h6_is_view(c) || !out) return paramErr; *out = kind_of(c); return noErr; }
OSStatus HIViewGetKind(void *v, v6_Kind *out) { return GetControlKind(v, out); }
OSErr GetControlFeatures(void *c, u32 *out) {
    h6_rec *r = rec_of(c);
    if (!r || !out) return paramErr;
    *out = r->features | (is_root(c) ? V6_fEmbedding : 0);
    return noErr;
}
OSStatus HIViewGetFeatures(void *v, u64 *out) {
    u32 f = 0;
    OSErr rc = GetControlFeatures(v, &f);
    if (rc) return rc;
    if (out) *out = f;
    return noErr;
}
OSStatus HIViewChangeFeatures(void *v, u64 set, u64 clear) {
    h6_rec *r = rec_of(v);
    if (!r) return paramErr;
    r->features = (u32)((r->features | set) & ~clear);
    return noErr;
}

OSStatus SetControlProperty(void *c, u32 creator, u32 tag, u64 size, const void *data) {
    h6_rec *r = rec_of(c);
    if (!r || (size && !data)) return paramErr;
    return h6_prop_set(r, 0, creator, tag, size, data);
}
OSStatus GetControlProperty(void *c, u32 creator, u32 tag, u64 cap, u64 *actual, void *buf) {
    h6_rec *r = rec_of(c);
    if (!r) return paramErr;
    usize got = 0;
    OSStatus rc = buf ? h6_prop_get(r, 0, creator, tag, cap, &got, buf, h6_controlPropertyNotFoundErr)
                      : h6_prop_size(r, 0, creator, tag, &got, h6_controlPropertyNotFoundErr);
    if (actual) *actual = got;
    return rc;
}
OSStatus RemoveControlProperty(void *c, u32 creator, u32 tag) {
    h6_rec *r = rec_of(c);
    if (!r) return paramErr;
    return h6_prop_remove(r, 0, creator, tag, h6_controlPropertyNotFoundErr);
}

/* ================================================================ texto, título e fonte */
OSStatus CopyControlTitleAsCFString(void *c, id *out) {
    if (out) *out = 0;
    if (!h6_is_view(c) || !out) return paramErr;
    h6_view *vi = h6_viewinfo(c);
    id t = 0;
    if (is_a(c, "NSButton") || is_a(c, "NSBox")) t = MSG0(id, (id)c, "title");
    else if (vi && vi->title) t = vi->title;
    *out = h6_cfstr(t ? t : cx_str(""));
    return noErr;
}
OSStatus SetControlTitleWithCFString(void *c, id s) {
    h6_view *vi = h6_viewinfo(c);
    if (!vi) return paramErr;
    id old = vi->title;
    vi->title = h6_cfstr(s);
    if (old) objc_release(old);
    if (is_a(c, "NSButton") || is_a(c, "NSBox")) MSG(void, (id)c, "setTitle:", s ? s : cx_str(""));
    cnotify(c, V6_TitleChanged);
    redraw(c);
    return noErr;
}
/* kEventControlSetData / GetData para as vistas que tratam os dados elas mesmas */
static OSStatus data_event(void *c, u32 kind, v6_part part, u32 tag, i32 *size, void *buf) {
    cc_event *e = cev(c, kind);
    if (!e) return h6_memFullErr;
    cc_event_set(e, H6_kEventParamControlPart, H6_typeControlPartCode, sizeof part, &part);
    cc_event_set(e, V6_pDataTag, V6_tEnum, sizeof tag, &tag);
    cc_event_set(e, V6_pDataBuf, V6_tPtr, sizeof buf, &buf);
    cc_event_set(e, V6_pDataSize, V6_tSInt32, sizeof *size, size);
    OSStatus rc = csend(c, e, 1);
    if (rc == noErr) cc_event_get(e, V6_pDataSize, V6_tSInt32, 0, sizeof *size, 0, size);
    cc_event_release(e);
    return rc == h6_eventNotHandledErr ? h6_errDataNotSupported : rc;
}
OSStatus HIViewSetText(void *v, id s) {
    h6_view *vi = h6_viewinfo(v);
    if (!vi) return paramErr;
    if (h6_is_hiview(v)) {
        i32 sz = (i32)sizeof s;
        if (data_event(v, V6_SetData, 0, V6_tagCFString, &sz, &s) == noErr) return noErr;
    }
    id old = vi->text;
    vi->text = h6_cfstr(s);
    if (old) objc_release(old);
    if (is_a(v, "NSTextField")) MSG(void, (id)v, "setStringValue:", s ? s : cx_str(""));
    else if (is_a(v, "NSButton")) MSG(void, (id)v, "setTitle:", s ? s : cx_str(""));
    redraw(v);
    return noErr;
}
id HIViewCopyText(void *v) {
    h6_view *vi = h6_viewinfo(v);
    if (!vi) return 0;
    if (is_a(v, "NSTextField")) return h6_cfstr(MSG0(id, (id)v, "stringValue"));
    if (is_a(v, "NSButton")) return h6_cfstr(MSG0(id, (id)v, "title"));
    if (h6_is_hiview(v)) {
        id s = 0;
        i32 sz = (i32)sizeof s;
        if (data_event(v, V6_GetData, 0, V6_tagCFString, &sz, &s) == noErr && s) return s;   /* já vem retido */
    }
    return vi->text ? h6_cfstr(vi->text) : 0;
}
OSErr SetControlFontStyle(void *c, const v6_FontStyle *st) {
    if (!h6_is_view(c) || !st) return paramErr;
    apply_style(c, st);
    return noErr;
}
OSStatus HIViewSetTextFont(void *v, v6_part part, id font) {
    (void)part;
    if (!h6_is_view(v)) return paramErr;
    if (!is_a(v, "NSControl")) return h6_errDataNotSupported;
    id NSFont = (id)h6_cls("NSFont"), f = 0;
    if (font) {
        id name = CTFontCopyPostScriptName(font);
        f = MSG(id, NSFont, "fontWithName:size:", name, CTFontGetSize(font));
        if (name) objc_release(name);
    }
    if (!f) f = MSG(id, NSFont, "systemFontOfSize:", 13.0);
    MSG(void, (id)v, "setFont:", f);
    redraw(v);
    return noErr;
}
static v6_txt txt_get(void *v) { v6_txt t = {3, 3, 3, 0}; VGET(v, V6_pxText, &t); return t; }
OSStatus HIViewSetTextHorizontalFlush(void *v, v6_part part, u32 flush) {
    (void)part;
    if (!h6_is_view(v) || flush > 3) return paramErr;
    v6_txt t = txt_get(v);
    t.hflush = flush; t.set |= 1;
    VSET(v, V6_pxText, &t);
    if (is_a(v, "NSControl")) MSG(void, (id)v, "setAlignment:", (i64)(flush == 1 ? 2 : flush == 2 ? 1 : 0));
    redraw(v);
    return noErr;
}
OSStatus HIViewSetTextVerticalFlush(void *v, v6_part part, u32 flush) {
    (void)part;
    if (!h6_is_view(v) || flush > 3) return paramErr;
    v6_txt t = txt_get(v);
    t.vflush = flush; t.set |= 2;
    VSET(v, V6_pxText, &t);
    redraw(v);
    return noErr;
}
OSStatus HIViewSetTextTruncation(void *v, v6_part part, u32 trunc) {
    (void)part;
    if (!h6_is_view(v) || trunc > 3) return paramErr;
    v6_txt t = txt_get(v);
    t.trunc = trunc; t.set |= 4;
    VSET(v, V6_pxText, &t);
    if (is_a(v, "NSTextField"))   /* None → corta; Middle → no meio; End/Default → no fim */
        MSG(void, (id)v, "setLineBreakMode:", (i64)(trunc == 0 ? 2 : trunc == 1 ? 5 : 4));
    redraw(v);
    return noErr;
}
OSStatus HIViewGetThemeTextInfo(void *v, v6_part part, u32 version, v6_TextInfo *out) {
    (void)part;
    if (!h6_is_view(v) || !out || version > 1) return paramErr;
    v6_txt t = txt_get(v);
    id font = is_a(v, "NSControl") ? MSG0(id, (id)v, "font") : 0;
    double pt = font ? MSG0(double, font, "pointSize") : 13;
    usize n = version == 1 ? sizeof *out : (usize)((u8 *)&out->font - (u8 *)out);
    memset(out, 0, n);
    out->version = version;
    out->state = !eff_active(v) ? 0 : !eff_enabled(v) ? 7 : 1;      /* Inactive / Unavailable / Active */
    out->fontID = pt <= 9.5 ? 109 : pt <= 11.5 ? 1 : 0;              /* Mini / SmallSystem / System */
    u32 hf = t.hflush;
    if (!(t.set & 1) && resp(v, "alignment")) {
        i64 a = MSG0(i64, (id)v, "alignment");
        hf = a == 2 ? 1 : a == 1 ? 2 : 0;
    }
    out->hflush = hf;
    out->vflush = t.vflush;
    out->trunc = t.trunc;
    if (is_a(v, "NSTextField") && resp(v, "maximumNumberOfLines")) out->maxlines = (u32)MSG0(i64, (id)v, "maximumNumberOfLines");
    if (version == 1) out->font = font;                               /* não retido, como no HIToolbox */
    return noErr;
}

/* ================================================================ Get/SetControlData */
#define V6_NOT_MINE 1
static void set_default_button(void *c, int cancel, int on) {
    void *w = win_of(c);
    h6_win *wi = h6_wininfo(w);
    void **slot = wi ? (cancel ? &wi->cancel_btn : &wi->default_btn) : 0;
    const char *key = cancel ? "\x1b" : "\r";
    if (on) {
        if (slot && *slot && *slot != c && is_a(*slot, "NSButton")) MSG(void, (id)*slot, "setKeyEquivalent:", cx_str(""));
        MSG(void, (id)c, "setKeyEquivalent:", cx_str(key));
        if (slot) *slot = c;
    } else {
        id k = MSG0(id, (id)c, "keyEquivalent");
        if (k && !strcmp(cx_cstr(k), key)) MSG(void, (id)c, "setKeyEquivalent:", cx_str(""));
        if (slot && *slot == c) *slot = 0;
    }
    redraw(c);
}
static int is_default_button(void *c, int cancel) {
    h6_win *wi = h6_wininfo(win_of(c));
    if (wi && (cancel ? wi->cancel_btn : wi->default_btn) == c) return 1;
    id k = MSG0(id, (id)c, "keyEquivalent");
    return k && !strcmp(cx_cstr(k), cancel ? "\x1b" : "\r");
}
static OSStatus set_data_builtin(void *c, u32 tag, i64 size, const void *data) {
    if (tag == V6_tagFont && is_a(c, "NSControl")) {
        if (size != (i64)sizeof(v6_FontStyle)) return V6_errDataSizeMismatch;
        apply_style(c, data);
        return noErr;
    }
    if (is_a(c, "NSButton")) {
        if (tag == V6_tagDefault || tag == V6_tagCancel) {
            if (size != 1) return V6_errDataSizeMismatch;
            set_default_button(c, tag == V6_tagCancel, *(const u8 *)data != 0);
            return noErr;
        }
        if (tag == V6_tagContent) {
            if (size != (i64)sizeof(v6_Content)) return V6_errDataSizeMismatch;
            return set_content(c, data);
        }
    }
    if (is_a(c, "NSImageView") && tag == V6_tagContent) {
        if (size != (i64)sizeof(v6_Content)) return V6_errDataSizeMismatch;
        return set_content(c, data);
    }
    if (is_a(c, "NSTextField")) {
        if (tag == V6_tagCFString) {
            if (size != (i64)sizeof(id)) return V6_errDataSizeMismatch;
            return HIViewSetText(c, *(id const *)data);
        }
        if (tag == V6_tagText) {                       /* bytes MacRoman, sem terminador */
            u8 tmp[256];
            id s;
            if (size < 255) { tmp[0] = (u8)size; memcpy(tmp + 1, data, (usize)size); s = h6_pstr(tmp); }
            else {
                char *z = malloc((usize)size + 1);
                if (!z) return h6_memFullErr;
                memcpy(z, data, (usize)size); z[size] = 0;
                s = h6_str(z);
                free(z);
            }
            OSStatus rc = HIViewSetText(c, s);
            if (s) objc_release(s);
            return rc;
        }
        if (tag == V6_tagTrunc) {                      /* TruncCode: truncEnd 0, truncMiddle 0x4000, -1 sem corte */
            if (size != 2) return V6_errDataSizeMismatch;
            i16 tc = *(const i16 *)data;
            return HIViewSetTextTruncation(c, 0, tc == -1 ? 0 : tc == 0x4000 ? 1 : 2);
        }
        if (tag == V6_tagMultiline) {
            if (size != 1) return V6_errDataSizeMismatch;
            int on = *(const u8 *)data != 0;
            if (resp(c, "setUsesSingleLineMode:")) MSG(void, (id)c, "setUsesSingleLineMode:", (BOOL)!on);
            MSG(void, (id)c, "setLineBreakMode:", (i64)(on ? 0 : 4));
            redraw(c);
            return noErr;
        }
    }
    return V6_NOT_MINE;
}
OSErr SetControlData(void *c, v6_part part, u32 tag, i64 size, const void *data) {
    if (!h6_is_view(c) || size < 0 || (size && !data)) return paramErr;
    if (!h6_is_hiview(c)) {
        OSStatus rc = set_data_builtin(c, tag, size, data);
        if (rc != V6_NOT_MINE) return (OSErr)rc;
    }
    i32 sz = (i32)size;
    return (OSErr)data_event(c, V6_SetData, part, tag, &sz, (void *)data);
}
/* copia um valor de tamanho fixo para o buffer do chamador */
static OSStatus give(const void *src, i64 need, i64 cap, void *buf, i64 *actual) {
    if (actual) *actual = need;
    if (!buf) return noErr;
    if (cap < need) return V6_errDataSizeMismatch;
    memcpy(buf, src, (usize)need);
    return noErr;
}
static OSStatus get_data_builtin(void *c, u32 tag, i64 cap, void *buf, i64 *actual) {
    if (tag == V6_tagKind) { v6_Kind k = kind_of(c); return give(&k, sizeof k, cap, buf, actual); }
    if (tag == V6_tagFont && is_a(c, "NSControl")) {
        v6_FontStyle st;
        memset(&st, 0, sizeof st);
        VGET(c, V6_pxStyle, &st);
        return give(&st, sizeof st, cap, buf, actual);
    }
    if (tag == V6_tagContent && (is_a(c, "NSButton") || is_a(c, "NSImageView"))) {
        v6_Content ci = {0, 0};
        VGET(c, V6_pxContent, &ci);
        return give(&ci, sizeof ci, cap, buf, actual);
    }
    if (is_a(c, "NSButton") && (tag == V6_tagDefault || tag == V6_tagCancel)) {
        u8 b = (u8)is_default_button(c, tag == V6_tagCancel);
        return give(&b, 1, cap, buf, actual);
    }
    if (is_a(c, "NSTextField")) {
        if (tag == V6_tagCFString) {
            if (actual) *actual = sizeof(id);
            if (!buf) return noErr;
            if (cap < (i64)sizeof(id)) return V6_errDataSizeMismatch;
            *(id *)buf = h6_cfstr(MSG0(id, (id)c, "stringValue"));     /* o chamador libera */
            return noErr;
        }
        if (tag == V6_tagText) {
            u8 p[256];
            h6_to_pstr(MSG0(id, (id)c, "stringValue"), p, sizeof p);
            if (actual) *actual = p[0];
            if (buf) memcpy(buf, p + 1, (usize)(cap < p[0] ? cap : p[0]));
            return noErr;
        }
        if (tag == V6_tagTextHeight) {
            id f = MSG0(id, (id)c, "font");
            double pt = f ? MSG0(double, f, "pointSize") : 13;
            i16 lines = 1;
            if (!resp(c, "usesSingleLineMode") || !MSG0(BOOL, (id)c, "usesSingleLineMode")) {
                h6_S fit = MSG0(h6_S, (id)c, "fittingSize");
                double line = pt * 1.2;
                lines = (i16)(fit.h > line ? fit.h / line + 0.5 : 1);
            }
            i16 h = (i16)(pt * 1.2 * lines + 0.5);
            return give(&h, 2, cap, buf, actual);
        }
        if (tag == V6_tagTrunc) {
            v6_txt t = txt_get(c);
            i16 tc = t.trunc == 0 ? -1 : t.trunc == 1 ? 0x4000 : 0;
            return give(&tc, 2, cap, buf, actual);
        }
        if (tag == V6_tagMultiline) {
            u8 b = !(resp(c, "usesSingleLineMode") && MSG0(BOOL, (id)c, "usesSingleLineMode"));
            return give(&b, 1, cap, buf, actual);
        }
    }
    return V6_NOT_MINE;
}
OSErr GetControlData(void *c, v6_part part, u32 tag, i64 cap, void *buf, i64 *actual) {
    if (actual) *actual = 0;
    if (!h6_is_view(c) || cap < 0) return paramErr;
    if (!h6_is_hiview(c)) {
        OSStatus rc = get_data_builtin(c, tag, cap, buf, actual);
        if (rc != V6_NOT_MINE) return (OSErr)rc;
    }
    i32 sz = (i32)cap;
    OSStatus rc = data_event(c, V6_GetData, part, tag, &sz, buf);
    if (actual && rc == noErr) *actual = sz;
    return (OSErr)rc;
}
OSErr SetBevelButtonContentInfo(void *c, v6_Content *content) {
    if (!is_a(c, "NSButton") || !content) return paramErr;
    return (OSErr)set_content(c, content);
}

/* ================================================================ foco do teclado */
static v6_part default_focus_part(void *v) {
    if (is_a(v, "NSTextField")) return V6_kEditTextPart;
    if (is_a(v, "NSButton")) return V6_kButtonPart;
    if (is_a(v, "NSSlider")) return V6_kIndicatorPart;
    return 1;
}
/* pede à vista a parte 'req' (ou meta-parte); devolve a parte aceita, 0 se recusou */
static v6_part ask_focus(void *v, v6_part req, int everything, int appkit_ok) {
    if (!eff_visible(v) || !eff_enabled(v) || !eff_active(v)) return 0;
    cc_event *e = cev(v, V6_SetFocusPart);
    if (!e) return 0;
    u8 all = (u8)everything;
    cc_event_set(e, H6_kEventParamControlPart, H6_typeControlPartCode, sizeof req, &req);
    cc_event_set(e, V6_pFocusAll, H6_typeBoolean, sizeof all, &all);
    OSStatus rc = csend(v, e, 1);
    v6_part got = 0;
    if (rc == noErr) cc_event_get(e, H6_kEventParamControlPart, H6_typeControlPartCode, 0, sizeof got, 0, &got);
    cc_event_release(e);
    if (rc == noErr) return got;
    if (rc != h6_eventNotHandledErr || h6_is_hiview(v) || !appkit_ok) return 0;
    if (!MSG0(BOOL, (id)v, "acceptsFirstResponder")) return 0;
    return req > 0 ? req : default_focus_part(v);
}
static void drop_focus(h6_win *wi, void *w) {
    void *old = wi->focus;
    if (!old) return;
    h6_view *vi = peek(old);
    wi->focus = 0;
    if (vi) vi->focus_part = 0;
    if (h6_is_view(old) && win_of(old) == w) {
        cc_event *e = cev(old, V6_SetFocusPart);
        if (e) {
            v6_part none = 0;
            cc_event_set(e, H6_kEventParamControlPart, H6_typeControlPartCode, sizeof none, &none);
            csend(old, e, 1);
            cc_event_release(e);
        }
        redraw(old);
    }
}
static OSStatus focus_to(void *w, void *v, v6_part req, int everything) {
    h6_win *wi = h6_wininfo(w);
    if (!wi) return h6_errInvalidWindowRef;
    if (!v || req == 0) {
        drop_focus(wi, w);
        MSG(BOOL, (id)w, "makeFirstResponder:", (id)w);
        return noErr;
    }
    if (!h6_is_view(v) || win_of(v) != w) return paramErr;
    if (wi->focus == v && req < 0) {                       /* próxima parte dentro da mesma vista */
        v6_part got = ask_focus(v, req, everything, 0);   /* vista do AppKit tem uma parte só */
        h6_view *vi = h6_viewinfo(v);
        if (got && vi) { vi->focus_part = got; return noErr; }
        return h6_errControlDoesntSupportFocus;
    }
    v6_part got = ask_focus(v, req, everything, 1);
    if (!got) return h6_errControlDoesntSupportFocus;
    if (wi->focus != v) drop_focus(wi, w);
    wi->focus = v;
    h6_view *vi = h6_viewinfo(v);
    if (vi) vi->focus_part = got;
    MSG(BOOL, (id)w, "makeFirstResponder:", (id)v);
    redraw(v);
    return noErr;
}
static void *focus_of(void *w) {
    h6_win *wi = h6_wininfo(w);
    if (!wi) return 0;
    if (wi->focus && (!h6_is_view(wi->focus) || win_of(wi->focus) != w)) wi->focus = 0;   /* saiu da janela */
    if (!wi->focus) {                                     /* foco dado pelo AppKit (clique, Tab do próprio AppKit) */
        id fr = MSG0(id, (id)w, "firstResponder");
        if (fr && fr != content_of(w) && h6_is_view(fr) && win_of(fr) == w) return fr;
    }
    return wi->focus;
}
OSErr SetKeyboardFocus(void *window, void *c, v6_part part) {
    if (!h6_is_window(window)) return h6_errInvalidWindowRef;
    return (OSErr)focus_to(window, c, part, 0);
}
OSErr ClearKeyboardFocus(void *window) {
    if (!h6_is_window(window)) return h6_errInvalidWindowRef;
    return (OSErr)focus_to(window, 0, 0, 0);
}
OSErr GetKeyboardFocus(void *window, void **out) {
    if (out) *out = 0;
    if (!h6_is_window(window)) return h6_errInvalidWindowRef;
    if (!out) return paramErr;
    *out = focus_of(window);
    return noErr;
}
OSStatus HIViewSetFocus(void *v, v6_part part, u32 options) {
    if (!h6_is_view(v)) return paramErr;
    void *w = win_of(v);
    if (!w) return h6_errInvalidWindowRef;
    return focus_to(w, v, part, (options & 1u) != 0);    /* kHIViewFocusOnAnyControl */
}
OSStatus HIViewGetFocus(void *window, void **view, v6_part *part) {
    if (view) *view = 0;
    if (part) *part = 0;
    if (!h6_is_window(window)) return h6_errInvalidWindowRef;
    void *f = focus_of(window);
    h6_view *vi = f ? peek(f) : 0;
    if (view) *view = f;
    if (part) *part = f ? (vi && vi->focus_part ? vi->focus_part : default_focus_part(f)) : 0;
    return noErr;
}
OSStatus HIViewGetFocusPart(void *v, v6_part *out) {
    if (!h6_is_view(v) || !out) return paramErr;
    void *w = win_of(v);
    h6_view *vi = peek(v);
    *out = w && focus_of(w) == v ? (vi && vi->focus_part ? vi->focus_part : default_focus_part(v)) : 0;
    return noErr;
}
Boolean HIViewSubtreeContainsFocus(void *v) {
    void *w = h6_is_view(v) ? win_of(v) : 0;
    for (void *p = w ? focus_of(w) : 0; p; p = MSG0(id, (id)p, "superview")) if (p == v) return 1;
    return 0;
}
/* vistas da subárvore na ordem de inclusão (pré-ordem) */
typedef struct { void **v; int n, cap; } v6_list;
static void collect(void *v, v6_list *l) {
    id s = subs_of(v);
    for (u64 i = 0, n = count_of(s); i < n; i++) {
        id sub = at(s, i);
        if (MSG0(BOOL, sub, "isHidden")) continue;
        if (l->n == l->cap) {
            int nc = l->cap ? l->cap * 2 : 32;
            void **nv = realloc(l->v, (usize)nc * sizeof *nv);
            if (!nv) return;
            l->v = nv; l->cap = nc;
        }
        l->v[l->n++] = sub;
        collect(sub, l);
    }
}
OSStatus HIViewAdvanceFocus(void *root, u16 mods) {
    if (!h6_is_view(root)) return paramErr;
    void *w = win_of(root);
    if (!w) return h6_errInvalidWindowRef;
    int back = (mods & 0x200) != 0;                       /* shiftKey: para trás */
    v6_part meta = back ? V6_kFocusPrev : V6_kFocusNext;
    void *cur = focus_of(w);
    if (cur && focus_to(w, cur, meta, 0) == noErr) return noErr;   /* ainda dentro da vista atual */
    v6_list l = {0, 0, 0};
    collect(root, &l);
    int start = -1;
    for (int i = 0; i < l.n; i++) if (l.v[i] == cur) start = i;
    OSStatus rc = noErr;
    int done = 0;
    for (int k = 1; k <= l.n && !done; k++) {
        int i = start < 0 ? (back ? l.n - k : k - 1) : (back ? start - k : start + k);
        i = ((i % l.n) + l.n) % l.n;
        if (l.v[i] == cur) continue;
        if (focus_to(w, l.v[i], meta, 0) == noErr) done = 1;
    }
    if (!done && cur) rc = focus_to(w, 0, 0, 0);          /* ninguém aceita: fica sem foco */
    free(l.v);
    return rc;
}

/* ================================================================ desenho */
OSStatus HIViewSetNeedsDisplay(void *v, Boolean on) {
    if (!h6_is_view(v)) return paramErr;
    MSG(void, (id)v, "setNeedsDisplay:", (BOOL)(on != 0));
    return noErr;
}
OSStatus HIViewSetNeedsDisplayInRect(void *v, const h6_R *r, Boolean on) {
    if (!h6_is_view(v) || !r) return paramErr;
    if (on) MSG(void, (id)v, "setNeedsDisplayInRect:", rc_to_ns(v, *r));
    else {                                                /* o AppKit só valida a vista inteira */
        h6_R b = h6_ns_bounds((id)v);
        if (r->x <= 0 && r->y <= 0 && r->x + r->w >= b.w && r->y + r->h >= b.h) MSG(void, (id)v, "setNeedsDisplay:", (BOOL)NO);
    }
    return noErr;
}
OSStatus HIViewSetNeedsDisplayInShape(void *v, id shape, Boolean on) {
    if (!h6_is_view(v) || !shape) return paramErr;
    if (HIShapeIsEmpty(shape)) return noErr;
    h6_R b;
    HIShapeGetBounds(shape, &b);
    return HIViewSetNeedsDisplayInRect(v, &b, on);
}
static void subs_dirty(void *v, h6_R area, int on) {
    id s = subs_of(v);
    for (u64 i = 0, n = count_of(s); i < n; i++) {
        id sub = at(s, i);
        h6_R f = h6_view_frame(sub);
        double x0 = area.x > f.x ? area.x : f.x, y0 = area.y > f.y ? area.y : f.y;
        double x1 = area.x + area.w < f.x + f.w ? area.x + area.w : f.x + f.w;
        double y1 = area.y + area.h < f.y + f.h ? area.y + area.h : f.y + f.h;
        if (x1 <= x0 || y1 <= y0) continue;
        h6_R local = {x0 - f.x, y0 - f.y, x1 - x0, y1 - y0};
        HIViewSetNeedsDisplayInRect(sub, &local, on);
        subs_dirty(sub, local, on);
    }
}
OSStatus HIViewSetSubviewsNeedDisplayInShape(void *v, id shape, Boolean on) {
    if (!h6_is_view(v) || !shape) return paramErr;
    if (HIShapeIsEmpty(shape)) return noErr;
    h6_R b;
    HIShapeGetBounds(shape, &b);
    subs_dirty(v, b, on);
    return noErr;
}
OSStatus HIViewRegionChanged(void *v, v6_part region) {
    if (!h6_is_view(v)) return paramErr;
    redraw(v);
    id sup = MSG0(id, (id)v, "superview");
    if (sup && (region == -3 || region == -4)) redraw(sup);   /* kControlStructureMetaPart / Opaque: muda o entorno */
    return noErr;
}
OSStatus HIViewRender(void *v) {
    if (!h6_is_view(v)) return paramErr;
    if (MSG0(BOOL, (id)v, "needsDisplay")) MSG0(void, (id)v, "display");
    return noErr;
}
OSStatus HIViewScrollRect(void *v, const h6_R *r, double dx, double dy) {
    (void)dx; (void)dy;
    if (!h6_is_view(v)) return paramErr;
    /* o compositor do mOS redesenha a área em vez de copiar pixels: o resultado na tela é o mesmo */
    if (r) MSG(void, (id)v, "setNeedsDisplayInRect:", rc_to_ns(v, *r));
    else redraw(v);
    return noErr;
}
OSStatus HIViewSetDrawingEnabled(void *v, Boolean on) {
    if (!h6_is_view(v)) return paramErr;
    v6_draw d = {0, 1.0};
    VGET(v, V6_pxDraw, &d);
    if (!on && !d.off) { d.alpha = MSG0(double, (id)v, "alphaValue"); d.off = 1; MSG(void, (id)v, "setAlphaValue:", 0.0); }
    else if (on && d.off) { d.off = 0; MSG(void, (id)v, "setAlphaValue:", d.alpha); redraw(v); }
    VSET(v, V6_pxDraw, &d);
    return noErr;
}
Boolean HIViewIsDrawingEnabled(void *v) {
    if (!h6_is_view(v)) return 0;
    v6_draw d = {0, 1.0};
    VGET(v, V6_pxDraw, &d);
    return !d.off;
}
Boolean HIViewIsCompositingEnabled(void *v) {
    if (!h6_is_view(v)) return 0;
    void *w = win_of(v);
    return !w || compositing(w);
}
OSStatus HIViewDrawCGImage(void *ctx, const h6_R *r, void *img) {
    if (!ctx || !r || !img) return paramErr;
    CGContextSaveGState(ctx);                             /* a vista é invertida: desvira a imagem */
    CGContextTranslateCTM(ctx, r->x, r->y + r->h);
    CGContextScaleCTM(ctx, 1, -1);
    CGContextDrawImage(ctx, ((h6_R){0, 0, r->w, r->h}), img);
    CGContextRestoreGState(ctx);
    return noErr;
}
OSStatus HIViewCreateOffscreenImage(void *v, u32 options, h6_R *frame, void **image) {
    (void)options;
    if (image) *image = 0;
    if (!h6_is_view(v) || !image) return paramErr;
    h6_R b = h6_ns_bounds((id)v);
    id rep = ((id (*)(id, SEL, h6_R))objc_msgSend)((id)v, sel_registerName("bitmapImageRepForCachingDisplayInRect:"), b);
    if (!rep) return h6_memFullErr;
    ((void (*)(id, SEL, h6_R, id))objc_msgSend)((id)v, sel_registerName("cacheDisplayInRect:toBitmapImageRep:"), b, rep);
    void *cg = MSG0(void *, rep, "CGImage");
    if (!cg) return h6_memFullErr;
    *image = CGImageRetain(cg);
    if (frame) { h6_R f = h6_view_frame(v); h6_R r = {0, 0, f.w, f.h}; HIViewConvertRect(&r, v, 0); *frame = r; }
    return noErr;
}
static int dirty_walk(void *v, int depth) {
    int n = 0;
    if (MSG0(BOOL, (id)v, "needsDisplay")) {
        h6_R f = h6_view_frame(v);
        cx_fdprintf(2, "HIViewFlashDirtyArea: %*s%s (%d, %d, %d, %d)\n", depth * 2, "", cx_class_name(object_getClass((id)v)),
                    (int)f.x, (int)f.y, (int)f.w, (int)f.h);
        n++;
    }
    id s = subs_of(v);
    for (u64 i = 0, c = count_of(s); i < c; i++) n += dirty_walk(at(s, i), depth + 1);
    return n;
}
/* depuração: mostra (no stderr) as vistas sujas e as redesenha já */
OSStatus HIViewFlashDirtyArea(void *window) {
    id cv = content_of(window);
    if (!cv) return h6_errInvalidWindowRef;
    if (dirty_walk(cv, 0)) MSG0(void, cv, "display");
    return noErr;
}

/* ================================================================ layout (HILayoutInfo) */
static int lay_get(void *v, v6_lay *l) { memset(l, 0, sizeof *l); return VGET(v, V6_pxLayout, l); }
static int layout_active(void *v) {
    v6_lay l;
    for (void *p = v; p; p = MSG0(id, (id)p, "superview")) if (lay_get(p, &l) && l.suspend) return 0;
    return 1;
}
static int side_kind(const v6_Side *s, id sup) { return s->toView && s->toView != (void *)sup ? 0 : s->kind; }
static void bind_axis(int k1, int k2, double d, double *pos, double *len) {
    if (!k1 && !k2) return;
    double d1 = k1 == 2 ? d : 0, d2 = k2 == 2 ? d : 0;
    if (!k1) d1 = d2;
    if (!k2) d2 = d1;
    *pos += d1; *len += d2 - d1;
}
static void ref_of(void *to, id sup, int vertical, double *o, double *len) {
    if (!to || to == (void *)sup || !h6_is_view(to) || MSG0(id, (id)to, "superview") != sup) {
        h6_R b = h6_ns_bounds(sup);
        *o = 0; *len = vertical ? b.h : b.w;
        return;
    }
    h6_R f = h6_view_frame(to);
    *o = vertical ? f.y : f.x; *len = vertical ? f.h : f.w;
}
static void position_axis(const v6_Pos *p, id sup, int vertical, double *x, double w) {
    if (!p->kind) return;
    double o, len;
    ref_of(p->toView, sup, vertical, &o, &len);
    if (p->kind == 1) *x = o + (len - w) / 2 + p->offset;        /* kHILayoutPositionCenter */
    else if (p->kind == 2) *x = o + p->offset;                    /* Min */
    else if (p->kind == 3) *x = o + len - w + p->offset;          /* Max */
}
static void apply_layout(void *v, int bindings) {
    v6_lay l;
    if (!lay_get(v, &l) || !l.has || !layout_active(v)) return;
    id sup = MSG0(id, (id)v, "superview");
    if (!sup) return;
    h6_R pb = h6_ns_bounds(sup);
    h6_R f = h6_view_frame(v), o = f;
    if (bindings && (l.pw > 0 || l.ph > 0)) {
        bind_axis(side_kind(&l.info.binding.left, sup), side_kind(&l.info.binding.right, sup), pb.w - l.pw, &f.x, &f.w);
        bind_axis(side_kind(&l.info.binding.top, sup), side_kind(&l.info.binding.bottom, sup), pb.h - l.ph, &f.y, &f.h);
    }
    double ro, rl;
    if (l.info.sx.kind == 0 && l.info.sx.ratio > 0) { ref_of(l.info.sx.toView, sup, 0, &ro, &rl); f.w = rl * l.info.sx.ratio; }
    if (l.info.sy.kind == 0 && l.info.sy.ratio > 0) { ref_of(l.info.sy.toView, sup, 1, &ro, &rl); f.h = rl * l.info.sy.ratio; }
    position_axis(&l.info.px, sup, 0, &f.x, f.w);
    position_axis(&l.info.py, sup, 1, &f.y, f.h);
    if (f.w < 0) f.w = 0;
    if (f.h < 0) f.h = 0;
    l.pw = pb.w; l.ph = pb.h;
    VSET(v, V6_pxLayout, &l);
    if (f.x != o.x || f.y != o.y || f.w != o.w || f.h != o.h) view_set_frame(v, f);
}
/* a vista 'parent' mudou de tamanho: as subvistas com HILayoutInfo se ajustam (o núcleo/janelas pode chamar quando a
 * contentView muda de tamanho por fora do Carbon) */
void h6_views_relayout(void *parent) {
    if (!h6_is_view(parent) || !layout_active(parent)) return;
    id s = subs_of(parent);
    for (u64 i = 0, n = count_of(s); i < n; i++) apply_layout(at(s, i), 1);
}
OSStatus HIViewSetLayoutInfo(void *v, const v6_Layout *info) {
    if (!h6_is_view(v) || !info || info->version != 0) return paramErr;   /* kHILayoutInfoVersionZero */
    v6_lay l;
    lay_get(v, &l);
    l.info = *info; l.has = 1;
    id sup = MSG0(id, (id)v, "superview");
    if (sup) { h6_R pb = h6_ns_bounds(sup); l.pw = pb.w; l.ph = pb.h; }
    VSET(v, V6_pxLayout, &l);
    return noErr;
}
OSStatus HIViewGetLayoutInfo(void *v, v6_Layout *out) {
    if (!h6_is_view(v) || !out || out->version != 0) return paramErr;
    v6_lay l;
    if (lay_get(v, &l) && l.has) *out = l.info;
    else memset(out, 0, sizeof *out);
    out->version = 0;
    return noErr;
}
OSStatus HIViewSuspendLayout(void *v) {
    if (!h6_is_view(v)) return paramErr;
    v6_lay l;
    lay_get(v, &l);
    l.suspend++;
    VSET(v, V6_pxLayout, &l);
    return noErr;
}
OSStatus HIViewResumeLayout(void *v) {
    if (!h6_is_view(v)) return paramErr;
    v6_lay l;
    lay_get(v, &l);
    if (l.suspend > 0) l.suspend--;
    VSET(v, V6_pxLayout, &l);
    if (!l.suspend) { apply_layout(v, 1); h6_views_relayout(v); }
    return noErr;
}
Boolean HIViewIsLayoutActive(void *v) { return h6_is_view(v) && layout_active(v); }
Boolean HIViewIsLayoutLatentlyActive(void *v) { v6_lay l; return h6_is_view(v) && !(lay_get(v, &l) && l.suspend); }
OSStatus HIViewApplyLayout(void *v) {
    if (!h6_is_view(v)) return paramErr;
    apply_layout(v, 0);                                   /* sem as amarras: só escala e posição */
    return noErr;
}

/* ================================================================ áreas de rastreamento */
typedef struct { void *isa; void *view; u64 tid; id shape; id area; int inside; } v6_area;
static cx_class_t *g_area_cls;
static void area_event(v6_area *a, u32 kind, id ev) {
    cc_event *e = cev(a->view, kind);
    if (!e) return;
    void *ref = a;
    h6_P p = {0, 0};
    if (ev) p = pt_from_ns(a->view, MSG(h6_P, (id)a->view, "convertPoint:fromView:", MSG0(h6_P, ev, "locationInWindow"), (id)0));
    u32 mods = carbon_mods();
    cc_event_set(e, V6_pTrackArea, V6_pTrackArea, sizeof ref, &ref);
    cc_event_set(e, H6_kEventParamMouseLocation, H6_typeHIPoint, sizeof p, &p);
    cc_event_set(e, H6_kEventParamKeyModifiers, H6_typeUInt32, sizeof mods, &mods);
    csend(a->view, e, 0);
    cc_event_release(e);
}
static void ar_entered(id self, SEL c, id ev) {
    (void)c;
    v6_area *a = (v6_area *)self;
    if (!a->view || a->inside) return;
    if (a->shape && ev) {                                 /* a forma é parte da vista: entra só dentro dela */
        h6_P p = pt_from_ns(a->view, MSG(h6_P, (id)a->view, "convertPoint:fromView:", MSG0(h6_P, ev, "locationInWindow"), (id)0));
        if (!HIShapeContainsPoint(a->shape, &p)) return;
    }
    a->inside = 1;
    area_event(a, V6_TrackEntered, ev);
}
static void ar_exited(id self, SEL c, id ev) {
    (void)c;
    v6_area *a = (v6_area *)self;
    if (!a->view || !a->inside) return;
    a->inside = 0;
    area_event(a, V6_TrackExited, ev);
}
static int is_area(void *p) {
    return p && g_area_cls && h6_is_kind_of(p, "_CXHITrackingArea");
}
OSStatus HIViewNewTrackingArea(void *v, id shape, u64 tid, void **out) {
    if (out) *out = 0;
    if (!h6_is_view(v) || !out) return paramErr;
    if (!g_area_cls) {
        g_area_cls = cx_define_class(calloc(1, sizeof(cx_class_t)), calloc(1, sizeof(cx_class_t)), "_CXHITrackingArea",
                                     h6_cls("NSObject"), (u32)(sizeof(v6_area) - sizeof(void *)));
        if (!g_area_cls) return h6_memFullErr;
        cx_add_method(g_area_cls, "mouseEntered:", (void *)ar_entered);
        cx_add_method(g_area_cls, "mouseExited:", (void *)ar_exited);
    }
    id obj = MSG0(id, MSG0(id, (id)g_area_cls, "alloc"), "init");
    if (!obj) return h6_memFullErr;
    v6_area *a = (v6_area *)obj;
    a->view = v; a->tid = tid; a->shape = shape ? objc_retain(shape) : 0; a->inside = 0;
    h6_R r = h6_ns_bounds((id)v);
    if (shape) { h6_R sb; HIShapeGetBounds(shape, &sb); r = rc_to_ns(v, sb); }
    /* NSTrackingMouseEnteredAndExited | ActiveAlways | InVisibleRect */
    a->area = ((id (*)(id, SEL, h6_R, u64, id, id))objc_msgSend)(MSG0(id, (id)h6_cls("NSTrackingArea"), "alloc"),
              sel_registerName("initWithRect:options:owner:userInfo:"), r, (u64)(0x01 | 0x80 | 0x200), obj, (id)0);
    if (a->area) MSG(void, (id)v, "addTrackingArea:", a->area);
    *out = obj;
    return noErr;
}
OSStatus HIViewGetTrackingAreaID(void *ref, u64 *out) {
    if (!is_area(ref) || !out) return paramErr;
    *out = ((v6_area *)ref)->tid;
    return noErr;
}
OSStatus HIViewDisposeTrackingArea(void *ref) {
    if (!is_area(ref)) return paramErr;
    v6_area *a = ref;
    if (a->area && a->view) MSG(void, (id)a->view, "removeTrackingArea:", a->area);
    if (a->area) objc_release(a->area);
    if (a->shape) objc_release(a->shape);
    a->area = 0; a->shape = 0; a->view = 0;
    objc_release((id)ref);
    return noErr;
}

/* ================================================================ cursor e clique simulado */
OSStatus HandleControlSetCursor(void *c, h6_Point local, u16 mods, Boolean *wasSet) {
    if (wasSet) *wasSet = 0;
    if (!h6_is_view(c)) return paramErr;
    cc_event *e = cev(c, V6_SetCursor);
    if (e) {
        h6_P p = {local.h, local.v};
        u32 m = mods;
        cc_event_set(e, H6_kEventParamMouseLocation, H6_typeHIPoint, sizeof p, &p);
        cc_event_set(e, H6_kEventParamKeyModifiers, H6_typeUInt32, sizeof m, &m);
        OSStatus rc = csend(c, e, 1);
        cc_event_release(e);
        if (rc == noErr) { if (wasSet) *wasSet = 1; return noErr; }
    }
    if (is_a(c, "NSTextField") && MSG0(BOOL, (id)c, "isEditable") && eff_enabled(c) && eff_active(c)) {
        id cur = MSG0(id, (id)h6_cls("NSCursor"), "IBeamCursor");
        if (cur) { MSG0(void, cur, "set"); if (wasSet) *wasSet = 1; }
    }
    return noErr;
}
OSStatus HIViewSimulateClick(void *v, v6_part part, u32 mods, v6_part *outPart) {
    if (outPart) *outPart = 0;
    if (!h6_is_view(v)) return paramErr;
    if (!eff_enabled(v) || !eff_active(v)) return noErr;
    h6_view *vi = h6_viewinfo(v);
    h6_rec *r = rec_of(v);
    if (!vi || !r) return paramErr;
    set_hilite(v, part);
    if (MSG0(id, (id)v, "window")) MSG0(void, (id)v, "display");
    set_hilite(v, 0);
    if (outPart) *outPart = part;
    id tgt = is_a(v, "NSControl") ? MSG0(id, (id)v, "target") : 0;
    if (tgt && tgt == g_target) {                         /* controle criado aqui: o mesmo caminho do clique */
        if (is_a(v, "NSButton") && (vi->kkind == V6_kCheck || vi->kkind == V6_kRadio)) {
            i64 s = MSG0(i64, (id)v, "state");
            MSG(void, (id)v, "setState:", (i64)(s == 1 ? 0 : 1));
        }
        MSG(BOOL, (id)v, "sendAction:to:", MSG0(SEL, (id)v, "action"), tgt);
        return noErr;
    }
    if (is_a(v, "NSControl") && !h6_is_hiview(v) && MSG0(SEL, (id)v, "action")) {
        MSG(BOOL, (id)v, "sendAction:to:", MSG0(SEL, (id)v, "action"), tgt);
        return noErr;
    }
    ctl_hit(v, part, mods);                               /* vista do Carbon: kEventControlHit, ação, comando */
    return noErr;
}

/* ================================================================ HIScrollView, caixa de redimensionar */
Boolean HIScrollViewGetScrollBarAutoHide(void *v) { return is_a(v, "NSScrollView") && MSG0(BOOL, (id)v, "autohidesScrollers"); }
OSStatus HIScrollViewSetScrollBarAutoHide(void *v, Boolean on) {
    if (!is_a(v, "NSScrollView")) return paramErr;
    MSG(void, (id)v, "setAutohidesScrollers:", (BOOL)(on != 0));
    redraw(v);
    return noErr;
}
static int is_growbox(void *v) { h6_view *vi = h6_is_view(v) ? h6_viewinfo(v) : 0; return vi && vi->kkind == V6_kGrowBox; }
Boolean HIGrowBoxViewIsTransparent(void *v) {
    int t = 0;
    return is_growbox(v) && VGET(v, V6_pxGrow, &t) && t;
}
OSStatus HIGrowBoxViewSetTransparent(void *v, Boolean on) {
    if (!is_growbox(v)) return paramErr;
    int t = on != 0;
    VSET(v, V6_pxGrow, &t);
    redraw(v);
    id sup = MSG0(id, (id)v, "superview");
    if (sup) redraw(sup);
    return noErr;
}

/* ================================================================ HISegmentedView (NSSegmentedControl) */
static v6_seg *segs_load(void *v, int *n) {
    h6_rec *r = rec_of(v);
    usize sz = 0;
    *n = 0;
    if (!r || h6_prop_size(r, 0, V6_CR, V6_pxSegs, &sz, -1) != noErr || !sz) return 0;
    v6_seg *s = malloc(sz);
    if (!s) return 0;
    if (h6_prop_get(r, 0, V6_CR, V6_pxSegs, sz, &sz, s, -1) != noErr) { free(s); return 0; }
    *n = (int)(sz / sizeof *s);
    return s;
}
static v6_seg seg_info(void *v, int idx1) {
    v6_seg d = {2, 0, 0};                                 /* kHISegmentBehaviorRadio */
    int n;
    v6_seg *s = segs_load(v, &n);
    if (s && idx1 >= 1 && idx1 <= n) d = s[idx1 - 1];
    free(s);
    return d;
}
static void seg_tracking(void *v) {
    int n = seg_count(v), mom = 0, tog = 0;
    for (int i = 1; i <= n; i++) {
        v6_seg g = seg_info(v, i);
        if (g.behavior == 1) mom++;
        else if (g.behavior == 3) tog++;
    }
    /* o AppKit tem um modo para o controle inteiro: Toggles → SelectAny; todos Momentary → Momentary; senão SelectOne */
    i64 mode = tog ? 1 : (n && mom == n) ? 2 : 0;
    MSG(void, (id)v, "setTrackingMode:", mode);
}
static OSStatus seg_store(void *v, int idx1, const v6_seg *g) {
    h6_rec *r = rec_of(v);
    int n, cnt = seg_count(v);
    if (!r) return paramErr;
    v6_seg *s = segs_load(v, &n);
    int need = cnt > n ? cnt : n;
    if (idx1 > need) need = idx1;
    v6_seg *t = realloc(s, (usize)need * sizeof *t);
    if (!t) { free(s); return h6_memFullErr; }
    for (int i = n; i < need; i++) { t[i].behavior = 2; t[i].cmd = 0; t[i].attrs = 0; }
    t[idx1 - 1] = *g;
    OSStatus rc = h6_prop_set(r, 0, V6_CR, V6_pxSegs, (usize)need * sizeof *t, t);
    free(t);
    return rc;
}
static int seg_ok(void *v, u32 idx1) { return is_a(v, "NSSegmentedControl") && idx1 >= 1 && (int)idx1 <= seg_count(v); }
static void seg_wire(void *v) {
    id t = target();
    if (t && MSG0(id, (id)v, "target") != t) wire((id)v, "h6segment:");
}
u32 HISegmentedViewGetSegmentCount(void *v) { return (u32)seg_count(v); }
OSStatus HISegmentedViewSetSegmentCount(void *v, u32 n) {
    if (!is_a(v, "NSSegmentedControl")) return paramErr;
    MSG(void, (id)v, "setSegmentCount:", (i64)n);
    seg_wire(v);
    seg_tracking(v);
    h6_view *vi = h6_viewinfo(v);
    if (vi) vi->max = (i32)n;
    redraw(v);
    return noErr;
}
OSStatus HISegmentedViewSetSegmentBehavior(void *v, u32 idx1, u32 behavior) {
    if (!seg_ok(v, idx1) || behavior < 1 || behavior > 4) return paramErr;
    v6_seg g = seg_info(v, (int)idx1);
    g.behavior = behavior;
    OSStatus rc = seg_store(v, (int)idx1, &g);
    if (rc == noErr) { seg_wire(v); seg_tracking(v); }
    return rc;
}
u32 HISegmentedViewGetSegmentBehavior(void *v, u32 idx1) { return seg_ok(v, idx1) ? seg_info(v, (int)idx1).behavior : 0; }
OSStatus HISegmentedViewSetSegmentCommand(void *v, u32 idx1, u32 cmd) {
    if (!seg_ok(v, idx1)) return paramErr;
    v6_seg g = seg_info(v, (int)idx1);
    g.cmd = cmd;
    OSStatus rc = seg_store(v, (int)idx1, &g);
    if (rc == noErr) seg_wire(v);
    return rc;
}
u32 HISegmentedViewGetSegmentCommand(void *v, u32 idx1) { return seg_ok(v, idx1) ? seg_info(v, (int)idx1).cmd : 0; }
OSStatus HISegmentedViewChangeSegmentAttributes(void *v, u32 idx1, u32 set, u32 clear) {
    if (!seg_ok(v, idx1) || ((set | clear) & ~1u)) return paramErr;   /* só kHISegmentSendCmdToUserFocus existe */
    v6_seg g = seg_info(v, (int)idx1);
    g.attrs = (g.attrs | set) & ~clear;
    return seg_store(v, (int)idx1, &g);
}
OSStatus HISegmentedViewSetSegmentEnabled(void *v, u32 idx1, Boolean on) {
    if (!seg_ok(v, idx1)) return paramErr;
    MSG(void, (id)v, "setEnabled:forSegment:", (BOOL)(on != 0), (i64)(idx1 - 1));
    redraw(v);
    return noErr;
}
Boolean HISegmentedViewIsSegmentEnabled(void *v, u32 idx1) {
    return seg_ok(v, idx1) && MSG(BOOL, (id)v, "isEnabledForSegment:", (i64)(idx1 - 1));
}
OSStatus HISegmentedViewSetSegmentImage(void *v, u32 idx1, const v6_Content *img) {
    if (!seg_ok(v, idx1) || !img) return paramErr;
    OSStatus err;
    id im = image_of(img, &err);
    if (err) return err;
    MSG(void, (id)v, "setImage:forSegment:", im, (i64)(idx1 - 1));
    redraw(v);
    return noErr;
}
OSStatus HISegmentedViewSetSegmentContentWidth(void *v, u32 idx1, Boolean autoWidth, double width) {
    if (!seg_ok(v, idx1) || (!autoWidth && width < 0)) return paramErr;
    MSG(void, (id)v, "setWidth:forSegment:", autoWidth ? 0.0 : width, (i64)(idx1 - 1));   /* 0 = largura automática */
    redraw(v);
    return noErr;
}

/* ================================================================ arrastar (marcas) */
OSStatus SetControlDragTrackingEnabled(void *c, Boolean on) {
    if (!h6_is_view(c)) return paramErr;
    int t = on != 0;
    VSET(c, V6_pxDrag, &t);
    h6_rec *r = rec_of(c);
    if (r) r->features = on ? (r->features | (1u << 12)) : (r->features & ~(1u << 12));   /* kControlSupportsDragAndDrop */
    return noErr;
}
OSStatus IsControlDragTrackingEnabled(void *c, Boolean *out) {
    if (!h6_is_view(c) || !out) return paramErr;
    int t = 0;
    VGET(c, V6_pxDrag, &t);
    *out = (Boolean)t;
    return noErr;
}
OSStatus SetAutomaticControlDragTrackingEnabledForWindow(void *w, Boolean on) {
    if (!h6_is_window(w)) return h6_errInvalidWindowRef;
    int t = on != 0;
    px_set(w, H6_K_WIN, V6_pxAutoDrag, &t, sizeof t);
    return noErr;
}
OSStatus IsAutomaticControlDragTrackingEnabledForWindow(void *w, Boolean *out) {
    if (!h6_is_window(w)) return h6_errInvalidWindowRef;
    if (!out) return paramErr;
    int t = 0;
    px_get(w, H6_K_WIN, V6_pxAutoDrag, &t, sizeof t);
    *out = (Boolean)t;
    return noErr;
}

/* ================================================================ ajuda (MacHelp.h) */
/* texto de um conteúdo de ajuda; 1 = sem texto ('none'), <0 = erro */
static int help_text(const v6_HMContent *hc, id *out) {
    *out = 0;
    switch (hc->contentType) {
    case V6FC('n', 'o', 'n', 'e'): return 1;
    case V6FC('c', 'f', 's', 't'): *out = h6_cfstr(hc->u.cfstr); return 0;
    case V6FC('c', 'f', 's', 'l'): {                      /* chave do Localizable.strings do bundle principal */
        id b = MSG0(id, (id)h6_cls("NSBundle"), "mainBundle");
        id s = b && hc->u.cfstr && resp(b, "localizedStringForKey:value:table:") ? MSG(id, b, "localizedStringForKey:value:table:", hc->u.cfstr, hc->u.cfstr, (id)0) : hc->u.cfstr;
        *out = h6_cfstr(s);
        return 0;
    }
    case V6FC('p', 's', 't', 'r'): *out = h6_pstr(hc->u.pstr); return 0;
    case V6FC('s', 't', 'r', '#'): {                      /* recurso 'STR#': lista de Str255, índice 1 em diante */
        char **h = GetResource(V6FC('S', 'T', 'R', '#'), hc->u.res.resID);
        if (!h || !*h) return -1;
        const u8 *p = (const u8 *)*h, *end = p + GetHandleSize(h);
        if (end - p < 2) return -1;
        int n = (p[0] << 8) | p[1], idx = hc->u.res.index;
        p += 2;
        if (idx < 1 || idx > n) return -1;
        for (int i = 1; i < idx && p < end; i++) p += 1 + p[0];
        if (p >= end || p + 1 + p[0] > end) return -1;
        *out = h6_pstr(p);
        return 0;
    }
    case V6FC('s', 't', 'r', ' '): {                      /* recurso 'STR ': uma Str255 */
        char **h = GetResource(V6FC('S', 'T', 'R', ' '), hc->u.strRes);
        if (!h || !*h || GetHandleSize(h) < 1) return -1;
        *out = h6_pstr((const u8 *)*h);
        return 0;
    }
    case V6FC('t', 'e', 'x', 't'): {                      /* recurso 'TEXT' */
        char **h = GetResource(V6FC('T', 'E', 'X', 'T'), hc->u.textRes);
        long n = h && *h ? GetHandleSize(h) : -1;
        if (n < 0) return -1;
        char *z = malloc((usize)n + 1);
        if (!z) return -1;
        memcpy(z, *h, (usize)n); z[n] = 0;
        for (long i = 0; i < n; i++) if (z[i] == '\r') z[i] = '\n';
        *out = h6_str(z);
        free(z);
        return 0;
    }
    default: return -1;                                   /* TEHandle: não existe no Mac OS X */
    }
}
OSStatus HMSetControlHelpContent(void *c, const v6_HMRec *rec) {
    if (!h6_is_view(c)) return paramErr;
    id s = 0;
    if (rec) {
        int rc = help_text(&rec->content[0], &s);         /* kHMMinimumContentIndex */
        if (rc < 0) return paramErr;
        if (rc == 1 && help_text(&rec->content[1], &s) < 0) return paramErr;
    }
    MSG(void, (id)c, "setToolTip:", s);
    if (s) objc_release(s);
    return noErr;
}
/* a dica é pedida ao instalar (o AppKit do mOS não pergunta a dica na hora de mostrar): kHMSupplyContent com o
 * centro do controle e logo kHMDisposeContent */
OSStatus HMInstallControlContentCallback(void *c, void *upp) {
    if (!h6_is_view(c)) return paramErr;
    void *keep = upp;
    VSET(c, V6_pxHelpCb, &keep);
    if (!upp) { MSG(void, (id)c, "setToolTip:", (id)0); return noErr; }
    v6_HMRec rec;
    memset(&rec, 0, sizeof rec);
    rec.version = 3;                                      /* kMacHelpVersion */
    h6_R f = h6_view_frame(c);
    h6_R z = {0, 0, f.w, f.h};
    HIViewConvertRect(&z, c, 0);
    void *w = win_of(c);
    if (w) {                                              /* raiz → global do Carbon */
        id cv = content_of(w);
        h6_R scr = rect_msg(cv, "convertRect:toView:", rc_to_ns(cv, z), 0);
        h6_R wf = h6_ns_frame((id)w);
        scr.x += wf.x; scr.y += wf.y;
        z = h6_global_from_cocoa(scr);
    }
    rec.absHotRect = h6_to_qd(z);
    h6_Point mid = {(i16)(z.y + z.h / 2), (i16)(z.x + z.w / 2)};
    i16 provided = 1;                                     /* kHMContentNotProvided */
    v6_hmcb cb = (v6_hmcb)upp;
    OSStatus rc = cb(c, mid, 0, &provided, &rec);        /* kHMSupplyContent */
    if (rc == noErr && provided == 0) HMSetControlHelpContent(c, &rec);
    cb(c, mid, 1, &provided, &rec);                       /* kHMDisposeContent */
    return noErr;
}

/* ================================================================ depuração (HIToolboxDebugging.h) */
static void fourcc(u32 v, char out[5]) {
    for (int i = 0; i < 4; i++) { char ch = (char)(v >> (24 - 8 * i)); out[i] = ch >= 32 && ch < 127 ? ch : '?'; }
    out[4] = 0;
}
static void print_one(void *c, int depth) {
    h6_rec *r = rec_of(c);
    v6_Kind k = kind_of(c);
    char ks[5], kk[5], is[5];
    fourcc(k.sig, ks); fourcc(k.kind, kk); fourcc(r ? r->id_sig : 0, is);
    h6_R f = is_root(c) ? ctl_rect(c) : h6_view_frame(c);
    h6_view *vi = h6_viewinfo(c);
    cx_fdprintf(2, "%*sControl %p (%s) kind '%s' '%s' id '%s' %d bounds (%d, %d, %d, %d) value %d min %d max %d hilite %d"
                   " %s %s %s cmd 0x%x\n",
                depth * 4, "", c, cx_class_name(object_getClass((id)c)), ks, kk, is, r ? (int)r->id_num : 0,
                (int)f.x, (int)f.y, (int)(f.x + f.w), (int)(f.y + f.h), (int)get_value(c), (int)get_min(c), (int)get_max(c),
                vi ? (int)vi->hilite : 0, eff_visible(c) ? "visible" : "hidden", eff_enabled(c) ? "enabled" : "disabled",
                eff_active(c) ? "active" : "inactive", r ? (unsigned)r->cmd : 0u);
}
void DebugPrintControl(void *c) {
    if (!h6_is_view(c)) { cx_fdprintf(2, "DebugPrintControl: %p não é um controle\n", c); return; }
    print_one(c, 0);
}
static void print_tree(void *c, int depth) {
    print_one(c, depth);
    id s = subs_of(c);
    for (u64 n = count_of(s); n > 0; n--) print_tree(at(s, n - 1), depth + 1);   /* da frente para trás */
}
void DebugPrintControlHierarchy(void *window) {
    id cv = content_of(window);
    if (!cv) { cx_fdprintf(2, "DebugPrintControlHierarchy: %p não é uma janela\n", window); return; }
    cx_fdprintf(2, "Control hierarchy for window %p\n", window);
    print_tree(cv, 0);
}
