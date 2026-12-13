/*
 * mOS libSystem — Accessibility.framework: os descritores de gráfico (Audio Graphs, macOS 12) que um app entrega pelo
 * accessibilityChartDescriptor para o leitor de tela descrever um gráfico:
 *   AXChartDescriptor, AXDataSeriesDescriptor, AXDataPoint, AXDataPointValue, AXNumericDataAxisDescriptor,
 *   AXCategoricalDataAxisDescriptor.
 * São objetos de valor: guardam o que o app passou (strings copiadas, blocos copiados) e devolvem nos getters, com os
 * padrões do macOS (scaleType linear, contentDirection da esquerda para a direita). -[NSObject
 * accessibilityChartDescriptor] / setAccessibilityChartDescriptor: guardam o descritor por objeto. O servidor AX do mOS
 * ainda não publica o descritor para os clientes (atributo AXChartDescriptor): o que falta está em
 * docs/lacunas/beatriz.md.
 * Registro: cx_ax_chart_init(), chamado por cx_appkit_privado_init.
 */
#include "foundation.h"
#include "sys.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void _Block_release(const void *b);

typedef struct { double x, y, w, h; } R;

#define K(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
K(AXChartDescriptor) K(AXDataSeriesDescriptor) K(AXDataPoint) K(AXDataPointValue) K(AXNumericDataAxisDescriptor)
K(AXCategoricalDataAxisDescriptor)

#define NSLOT 8
typedef struct {
    id o[NSLOT];       /* objetos (retidos) */
    double d[4];       /* números */
    long l[2];         /* enums e BOOL */
    R frame;
    u8 block_mask;     /* quais o[i] são blocos (_Block_release no fim) */
} axc_t;
static u32 g_off[6];
enum { C_CHART, C_SERIES, C_POINT, C_VALUE, C_NUM, C_CAT };
static axc_t *st(id self, int cls) { return self && g_off[cls] ? (axc_t *)((u8 *)self + g_off[cls]) : 0; }

static cx_class_t *kls(const char *n) { return cx_class_named(n); }
static id copy_of(id v) { return v ? MSG0(id, v, "copy") : 0; }   /* +1 */
static void put(axc_t *s, int i, id v, BOOL copy) {
    if (!s) return;
    id n = v ? (copy ? copy_of(v) : objc_retain(v)) : 0;
    id old = s->o[i];
    s->o[i] = n;
    if (old) { if (s->block_mask & (1u << i)) _Block_release(old); else objc_release(old); }
    s->block_mask &= (u8)~(1u << i);
}
static void put_block(axc_t *s, int i, id b) {
    if (!s) return;
    put(s, i, 0, NO);
    if (b) { s->o[i] = (id)_Block_copy(b); s->block_mask |= (u8)(1u << i); }
}
/* string simples a partir da atribuída e vice-versa (os dois getters respondem, como no macOS) */
static id plain_of(id attr) { return attr && MSG(BOOL, attr, "respondsToSelector:", sel_registerName("string")) ? MSG0(id, attr, "string") : attr; }
static id attr_of(id str) {
    if (!str) return 0;
    cx_class_t *k = kls("NSAttributedString");
    if (!k) return 0;
    return objc_autorelease(MSG(id, MSG0(id, (id)k, "alloc"), "initWithString:", str));
}

/* acessor de objeto genérico: o slot vem do seletor por tabela (uma função por slot, para servir de IMP) */
#define GET(cls, i) static id g_##cls##_##i(id self, SEL c) { (void)c; axc_t *s = st(self, cls); return s ? s->o[i] : 0; }
#define SET(cls, i, cp) static void s_##cls##_##i(id self, SEL c, id v) { (void)c; put(st(self, cls), i, v, cp); }
#define SETB(cls, i) static void s_##cls##_##i(id self, SEL c, id v) { (void)c; put_block(st(self, cls), i, v); }

static void dealloc_with(id self, SEL c, int cls) {
    axc_t *s = st(self, cls);
    for (int i = 0; s && i < NSLOT; i++) put(s, i, 0, NO);
    IMP sup = cx_lookup(kls("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(self, c);
}

/* ================================================================ AXDataPointValue: número ou categoria */
/* o[0] categoria; d[0] número; l[0] 1 se é número */
static id v_init_number(id self, SEL c, double n) { (void)c; axc_t *s = st(self, C_VALUE); if (s) { s->d[0] = n; s->l[0] = 1; } return self; }
static id v_init_cat(id self, SEL c, id cat) { (void)c; axc_t *s = st(self, C_VALUE); if (s) { put(s, 0, cat, YES); s->l[0] = 0; } return self; }
static id v_with_number(id cls, SEL c, double n) { (void)c; return objc_autorelease(v_init_number(MSG0(id, cls, "alloc"), 0, n)); }
static id v_with_cat(id cls, SEL c, id cat) { (void)c; return objc_autorelease(v_init_cat(MSG0(id, cls, "alloc"), 0, cat)); }
static double v_number(id self, SEL c) { (void)c; axc_t *s = st(self, C_VALUE); return s ? s->d[0] : 0; }
static void v_set_number(id self, SEL c, double n) { (void)c; axc_t *s = st(self, C_VALUE); if (s) { s->d[0] = n; s->l[0] = 1; } }
GET(C_VALUE, 0) SET(C_VALUE, 0, YES)
static void v_dealloc(id self, SEL c) { dealloc_with(self, c, C_VALUE); }
static id v_copy(id self, SEL c, void *z) {
    (void)c; (void)z;
    axc_t *s = st(self, C_VALUE);
    id o = MSG0(id, (id)object_getClass(self), "alloc");
    return s && s->l[0] ? v_init_number(o, 0, s->d[0]) : v_init_cat(o, 0, s ? s->o[0] : 0);
}

/* ================================================================ AXDataPoint */
/* o[0] xValue, o[1] yValue, o[2] additionalValues, o[3] label, o[4] attributedLabel */
static id p_init_full(id self, SEL c, id x, id y, id extra, id label) {
    (void)c;
    axc_t *s = st(self, C_POINT);
    if (!s) return self;
    put(s, 0, x, YES); put(s, 1, y, YES); put(s, 2, extra, YES); put(s, 3, label, YES);
    return self;
}
static id p_init_xy(id self, SEL c, id x, id y) { return p_init_full(self, c, x, y, 0, 0); }
static id p_init_xy_extra(id self, SEL c, id x, id y, id extra) { return p_init_full(self, c, x, y, extra, 0); }
GET(C_POINT, 0) SET(C_POINT, 0, YES) GET(C_POINT, 1) SET(C_POINT, 1, YES) GET(C_POINT, 2) SET(C_POINT, 2, YES)
static id p_label(id self, SEL c) { (void)c; axc_t *s = st(self, C_POINT); return !s ? 0 : s->o[3] ? s->o[3] : plain_of(s->o[4]); }
static void p_set_label(id self, SEL c, id v) { (void)c; axc_t *s = st(self, C_POINT); put(s, 3, v, YES); put(s, 4, 0, NO); }
static id p_alabel(id self, SEL c) { (void)c; axc_t *s = st(self, C_POINT); return !s ? 0 : s->o[4] ? s->o[4] : attr_of(s->o[3]); }
static void p_set_alabel(id self, SEL c, id v) { (void)c; axc_t *s = st(self, C_POINT); put(s, 4, v, YES); put(s, 3, 0, NO); }
static void p_dealloc(id self, SEL c) { dealloc_with(self, c, C_POINT); }

/* ================================================================ AXDataSeriesDescriptor */
/* o[0] name, o[1] attributedName, o[2] dataPoints; l[0] isContinuous */
static id s_init(id self, SEL c, id name, BOOL cont, id points) {
    (void)c;
    axc_t *s = st(self, C_SERIES);
    if (s) { put(s, 0, name, YES); put(s, 2, points, YES); s->l[0] = cont; }
    return self;
}
static id s_init_attr(id self, SEL c, id name, BOOL cont, id points) {
    (void)c;
    axc_t *s = st(self, C_SERIES);
    if (s) { put(s, 1, name, YES); put(s, 2, points, YES); s->l[0] = cont; }
    return self;
}
static id s_name(id self, SEL c) { (void)c; axc_t *s = st(self, C_SERIES); return !s ? 0 : s->o[0] ? s->o[0] : plain_of(s->o[1]); }
static void s_set_name(id self, SEL c, id v) { (void)c; axc_t *s = st(self, C_SERIES); put(s, 0, v, YES); put(s, 1, 0, NO); }
static id s_aname(id self, SEL c) { (void)c; axc_t *s = st(self, C_SERIES); return !s ? 0 : s->o[1] ? s->o[1] : attr_of(s->o[0]); }
static void s_set_aname(id self, SEL c, id v) { (void)c; axc_t *s = st(self, C_SERIES); put(s, 1, v, YES); put(s, 0, 0, NO); }
static BOOL s_cont(id self, SEL c) { (void)c; axc_t *s = st(self, C_SERIES); return s && s->l[0]; }
static void s_set_cont(id self, SEL c, BOOL v) { (void)c; axc_t *s = st(self, C_SERIES); if (s) s->l[0] = v; }
GET(C_SERIES, 2) SET(C_SERIES, 2, YES)
static void s_dealloc(id self, SEL c) { dealloc_with(self, c, C_SERIES); }

/* ================================================================ AXNumericDataAxisDescriptor */
/* o[0] title, o[1] attributedTitle, o[2] gridlinePositions, o[3] valueDescriptionProvider (bloco);
 * d[0] lowerBound, d[1] upperBound; l[0] scaleType (0 linear, 1 ln, 2 log10) */
static id n_init(id self, SEL c, id title, double lo, double hi, id grid, id provider) {
    (void)c;
    axc_t *s = st(self, C_NUM);
    if (s) { put(s, 0, title, YES); s->d[0] = lo; s->d[1] = hi; put(s, 2, grid, YES); put_block(s, 3, provider); }
    return self;
}
static id n_init_attr(id self, SEL c, id title, double lo, double hi, id grid, id provider) {
    id r = n_init(self, c, 0, lo, hi, grid, provider);
    put(st(self, C_NUM), 1, title, YES);
    return r;
}
static id n_title(id self, SEL c) { (void)c; axc_t *s = st(self, C_NUM); return !s ? 0 : s->o[0] ? s->o[0] : plain_of(s->o[1]); }
static void n_set_title(id self, SEL c, id v) { (void)c; axc_t *s = st(self, C_NUM); put(s, 0, v, YES); put(s, 1, 0, NO); }
static id n_atitle(id self, SEL c) { (void)c; axc_t *s = st(self, C_NUM); return !s ? 0 : s->o[1] ? s->o[1] : attr_of(s->o[0]); }
static void n_set_atitle(id self, SEL c, id v) { (void)c; axc_t *s = st(self, C_NUM); put(s, 1, v, YES); put(s, 0, 0, NO); }
static double n_lo(id self, SEL c) { (void)c; axc_t *s = st(self, C_NUM); return s ? s->d[0] : 0; }
static void n_set_lo(id self, SEL c, double v) { (void)c; axc_t *s = st(self, C_NUM); if (s) s->d[0] = v; }
static double n_hi(id self, SEL c) { (void)c; axc_t *s = st(self, C_NUM); return s ? s->d[1] : 0; }
static void n_set_hi(id self, SEL c, double v) { (void)c; axc_t *s = st(self, C_NUM); if (s) s->d[1] = v; }
static long n_scale(id self, SEL c) { (void)c; axc_t *s = st(self, C_NUM); return s ? s->l[0] : 0; }
static void n_set_scale(id self, SEL c, long v) { (void)c; axc_t *s = st(self, C_NUM); if (s) s->l[0] = v; }
GET(C_NUM, 2) SET(C_NUM, 2, YES) GET(C_NUM, 3) SETB(C_NUM, 3)
static void n_dealloc(id self, SEL c) { dealloc_with(self, c, C_NUM); }

/* ================================================================ AXCategoricalDataAxisDescriptor */
/* o[0] title, o[1] attributedTitle, o[2] categoryOrder */
static id k_init(id self, SEL c, id title, id order) { (void)c; axc_t *s = st(self, C_CAT); if (s) { put(s, 0, title, YES); put(s, 2, order, YES); } return self; }
static id k_init_attr(id self, SEL c, id title, id order) { (void)c; axc_t *s = st(self, C_CAT); if (s) { put(s, 1, title, YES); put(s, 2, order, YES); } return self; }
static id k_title(id self, SEL c) { (void)c; axc_t *s = st(self, C_CAT); return !s ? 0 : s->o[0] ? s->o[0] : plain_of(s->o[1]); }
static void k_set_title(id self, SEL c, id v) { (void)c; axc_t *s = st(self, C_CAT); put(s, 0, v, YES); put(s, 1, 0, NO); }
static id k_atitle(id self, SEL c) { (void)c; axc_t *s = st(self, C_CAT); return !s ? 0 : s->o[1] ? s->o[1] : attr_of(s->o[0]); }
static void k_set_atitle(id self, SEL c, id v) { (void)c; axc_t *s = st(self, C_CAT); put(s, 1, v, YES); put(s, 0, 0, NO); }
GET(C_CAT, 2) SET(C_CAT, 2, YES)
static void k_dealloc(id self, SEL c) { dealloc_with(self, c, C_CAT); }

/* ================================================================ AXChartDescriptor */
/* o[0] title, o[1] attributedTitle, o[2] summary, o[3] xAxis, o[4] yAxis, o[5] additionalAxes, o[6] series;
 * l[0] contentDirection (0 = AXChartContentDirectionLeftToRight); frame = contentFrame */
static id c_init_core(id self, id title, id atitle, id summary, id x, id y, id extra, id series) {
    axc_t *s = st(self, C_CHART);
    if (!s) return self;
    put(s, 0, title, YES); put(s, 1, atitle, YES); put(s, 2, summary, YES);
    put(s, 3, x, YES); put(s, 4, y, YES); put(s, 5, extra, YES); put(s, 6, series, YES);
    return self;
}
static id c_init(id self, SEL c, id title, id summary, id x, id y, id extra, id series) { (void)c; return c_init_core(self, title, 0, summary, x, y, extra, series); }
static id c_init_attr(id self, SEL c, id title, id summary, id x, id y, id extra, id series) { (void)c; return c_init_core(self, 0, title, summary, x, y, extra, series); }
/* as variantes sem additionalAxes */
static id c_init5(id self, SEL c, id title, id summary, id x, id y, id series) { (void)c; return c_init_core(self, title, 0, summary, x, y, 0, series); }
static id c_init5_attr(id self, SEL c, id title, id summary, id x, id y, id series) { (void)c; return c_init_core(self, 0, title, summary, x, y, 0, series); }
static id c_title(id self, SEL c) { (void)c; axc_t *s = st(self, C_CHART); return !s ? 0 : s->o[0] ? s->o[0] : plain_of(s->o[1]); }
static void c_set_title(id self, SEL c, id v) { (void)c; axc_t *s = st(self, C_CHART); put(s, 0, v, YES); put(s, 1, 0, NO); }
static id c_atitle(id self, SEL c) { (void)c; axc_t *s = st(self, C_CHART); return !s ? 0 : s->o[1] ? s->o[1] : attr_of(s->o[0]); }
static void c_set_atitle(id self, SEL c, id v) { (void)c; axc_t *s = st(self, C_CHART); put(s, 1, v, YES); put(s, 0, 0, NO); }
GET(C_CHART, 2) SET(C_CHART, 2, YES) GET(C_CHART, 3) SET(C_CHART, 3, YES) GET(C_CHART, 4) SET(C_CHART, 4, YES)
GET(C_CHART, 5) SET(C_CHART, 5, YES) GET(C_CHART, 6) SET(C_CHART, 6, YES)
static long c_dir(id self, SEL c) { (void)c; axc_t *s = st(self, C_CHART); return s ? s->l[0] : 0; }
static void c_set_dir(id self, SEL c, long v) { (void)c; axc_t *s = st(self, C_CHART); if (s) s->l[0] = v; }
static R c_frame(id self, SEL c) { (void)c; axc_t *s = st(self, C_CHART); return s ? s->frame : (R){0, 0, 0, 0}; }
static void c_set_frame(id self, SEL c, R f) { (void)c; axc_t *s = st(self, C_CHART); if (s) s->frame = f; }
static void c_dealloc(id self, SEL c) { dealloc_with(self, c, C_CHART); }

/* ================================================================ NSObject (NSAccessibility): o descritor do objeto */
/* associado ao objeto (retido; o runtime solta junto com o dono) */
void objc_setAssociatedObject(id obj, const void *key, id value, u64 policy);
id objc_getAssociatedObject(id obj, const void *key);
static const char k_chart = 0;
static id o_chart(id self, SEL c) { (void)c; return objc_getAssociatedObject(self, &k_chart); }
static void o_set_chart(id self, SEL c, id v) { (void)c; objc_setAssociatedObject(self, &k_chart, v, 1 /* OBJC_ASSOCIATION_RETAIN_NONATOMIC */); }

/* ================================================================ registro */
static cx_class_t *def(cx_class_t *c, cx_class_t *m, const char *name, int idx) {
    if (kls(name)) return 0;
    cx_class_t *o = kls("NSObject");
    g_off[idx] = cx_instance_size(o);
    return cx_define_class(c, m, name, o, (u32)sizeof(axc_t));
}
#define ADD(k, s, f) cx_add_method(k, s, (void *)(f))
#define CADD(k, s, f) cx_add_cmethod(k, s, (void *)(f))
void cx_ax_chart_init(void) {
    cx_class_t *k;
    if ((k = def(&AXDataPointValue_c, &AXDataPointValue_m, "AXDataPointValue", C_VALUE))) {
        CADD(k, "valueWithNumber:", v_with_number); CADD(k, "valueWithCategory:", v_with_cat);
        ADD(k, "initWithNumber:", v_init_number); ADD(k, "initWithCategory:", v_init_cat);
        ADD(k, "number", v_number); ADD(k, "setNumber:", v_set_number);
        ADD(k, "category", g_C_VALUE_0); ADD(k, "setCategory:", s_C_VALUE_0);
        ADD(k, "copyWithZone:", v_copy); ADD(k, "dealloc", v_dealloc);
    }
    if ((k = def(&AXDataPoint_c, &AXDataPoint_m, "AXDataPoint", C_POINT))) {
        ADD(k, "initWithX:y:", p_init_xy); ADD(k, "initWithX:y:additionalValues:", p_init_xy_extra);
        ADD(k, "initWithX:y:additionalValues:label:", p_init_full);
        ADD(k, "xValue", g_C_POINT_0); ADD(k, "setXValue:", s_C_POINT_0);
        ADD(k, "yValue", g_C_POINT_1); ADD(k, "setYValue:", s_C_POINT_1);
        ADD(k, "additionalValues", g_C_POINT_2); ADD(k, "setAdditionalValues:", s_C_POINT_2);
        ADD(k, "label", p_label); ADD(k, "setLabel:", p_set_label);
        ADD(k, "attributedLabel", p_alabel); ADD(k, "setAttributedLabel:", p_set_alabel);
        ADD(k, "dealloc", p_dealloc);
    }
    if ((k = def(&AXDataSeriesDescriptor_c, &AXDataSeriesDescriptor_m, "AXDataSeriesDescriptor", C_SERIES))) {
        ADD(k, "initWithName:isContinuous:dataPoints:", s_init);
        ADD(k, "initWithAttributedName:isContinuous:dataPoints:", s_init_attr);
        ADD(k, "name", s_name); ADD(k, "setName:", s_set_name);
        ADD(k, "attributedName", s_aname); ADD(k, "setAttributedName:", s_set_aname);
        ADD(k, "isContinuous", s_cont); ADD(k, "setIsContinuous:", s_set_cont); ADD(k, "setContinuous:", s_set_cont);
        ADD(k, "dataPoints", g_C_SERIES_2); ADD(k, "setDataPoints:", s_C_SERIES_2);
        ADD(k, "dealloc", s_dealloc);
    }
    if ((k = def(&AXNumericDataAxisDescriptor_c, &AXNumericDataAxisDescriptor_m, "AXNumericDataAxisDescriptor", C_NUM))) {
        ADD(k, "initWithTitle:lowerBound:upperBound:gridlinePositions:valueDescriptionProvider:", n_init);
        ADD(k, "initWithAttributedTitle:lowerBound:upperBound:gridlinePositions:valueDescriptionProvider:", n_init_attr);
        ADD(k, "title", n_title); ADD(k, "setTitle:", n_set_title);
        ADD(k, "attributedTitle", n_atitle); ADD(k, "setAttributedTitle:", n_set_atitle);
        ADD(k, "lowerBound", n_lo); ADD(k, "setLowerBound:", n_set_lo);
        ADD(k, "upperBound", n_hi); ADD(k, "setUpperBound:", n_set_hi);
        ADD(k, "scaleType", n_scale); ADD(k, "setScaleType:", n_set_scale);
        ADD(k, "gridlinePositions", g_C_NUM_2); ADD(k, "setGridlinePositions:", s_C_NUM_2);
        ADD(k, "valueDescriptionProvider", g_C_NUM_3); ADD(k, "setValueDescriptionProvider:", s_C_NUM_3);
        ADD(k, "dealloc", n_dealloc);
    }
    if ((k = def(&AXCategoricalDataAxisDescriptor_c, &AXCategoricalDataAxisDescriptor_m, "AXCategoricalDataAxisDescriptor", C_CAT))) {
        ADD(k, "initWithTitle:categoryOrder:", k_init); ADD(k, "initWithAttributedTitle:categoryOrder:", k_init_attr);
        ADD(k, "title", k_title); ADD(k, "setTitle:", k_set_title);
        ADD(k, "attributedTitle", k_atitle); ADD(k, "setAttributedTitle:", k_set_atitle);
        ADD(k, "categoryOrder", g_C_CAT_2); ADD(k, "setCategoryOrder:", s_C_CAT_2);
        ADD(k, "dealloc", k_dealloc);
    }
    if ((k = def(&AXChartDescriptor_c, &AXChartDescriptor_m, "AXChartDescriptor", C_CHART))) {
        ADD(k, "initWithTitle:summary:xAxisDescriptor:yAxisDescriptor:additionalAxes:series:", c_init);
        ADD(k, "initWithAttributedTitle:summary:xAxisDescriptor:yAxisDescriptor:additionalAxes:series:", c_init_attr);
        ADD(k, "initWithTitle:summary:xAxisDescriptor:yAxisDescriptor:series:", c_init5);
        ADD(k, "initWithAttributedTitle:summary:xAxisDescriptor:yAxisDescriptor:series:", c_init5_attr);
        ADD(k, "title", c_title); ADD(k, "setTitle:", c_set_title);
        ADD(k, "attributedTitle", c_atitle); ADD(k, "setAttributedTitle:", c_set_atitle);
        ADD(k, "summary", g_C_CHART_2); ADD(k, "setSummary:", s_C_CHART_2);
        ADD(k, "xAxis", g_C_CHART_3); ADD(k, "setXAxis:", s_C_CHART_3);
        ADD(k, "yAxis", g_C_CHART_4); ADD(k, "setYAxis:", s_C_CHART_4);
        ADD(k, "additionalAxes", g_C_CHART_5); ADD(k, "setAdditionalAxes:", s_C_CHART_5);
        ADD(k, "series", g_C_CHART_6); ADD(k, "setSeries:", s_C_CHART_6);
        ADD(k, "contentDirection", c_dir); ADD(k, "setContentDirection:", c_set_dir);
        ADD(k, "contentFrame", c_frame); ADD(k, "setContentFrame:", c_set_frame);
        ADD(k, "dealloc", c_dealloc);
    }
    cx_class_t *o = kls("NSObject");
    if (o && !cx_responds(o, sel_registerName("accessibilityChartDescriptor"))) {
        ADD(o, "accessibilityChartDescriptor", o_chart);
        ADD(o, "setAccessibilityChartDescriptor:", o_set_chart);
    }
}
