/* mOS libSystem — CompositorServices (onda 14): a API C do CompositorServices.framework (cp_*), que o overlay Swift
 * (userland/sdk/swift-objc/CompositorServices) usa. Configuração, capacidades e propriedades do layer renderer são
 * objetos de verdade (classes CP_OBJECT_* no runtime ObjC do libSystem) com o estado e a validação do macOS; frames,
 * drawables, vistas e áreas de rastreamento são estruturas do renderer, com as matrizes de projeção e de frustum
 * calculadas a partir das tangentes e da faixa de profundidade (reverse-Z).
 * No Mac, o layer renderer só existe durante uma sessão de renderização remota num Vision Pro pareado. O mOS não tem
 * esse dispositivo: o renderer nasce invalidado, cp_layer_renderer_query_next_frame devolve NULL e o relógio do
 * compositor fica parado em 0 (o mesmo que o CompositorServices do macOS mostra sem sessão). */
#include "objc.h"
#include "foundation.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>

typedef double CFTimeInterval;
u64 mach_absolute_time(void);
int usleep(unsigned us);
id objc_retain(id o);
void objc_release(id o);
id CFErrorCreate(void *alloc, id domain, long code, id info);

typedef float cpf2 __attribute__((ext_vector_type(2)));
typedef float cpf4 __attribute__((ext_vector_type(4)));
typedef struct { cpf4 columns[4]; } cpm4;
typedef struct cp_time { u64 cp_mach_abs_time; } cp_time_t;

/* MTLPixelFormat / MTLTextureUsage / MTLTextureType (valores do Metal) */
#define PF_INVALID 0
#define PF_R8UINT 13
#define PF_R16UINT 23
#define PF_BGRA8_SRGB 81
#define PF_RGBA16F 115
#define PF_DEPTH32F 252
#define PF_STENCIL8 253
#define PF_DEPTH32F_S8 260
#define TU_SHADERREAD 1u
#define TU_RENDERTARGET 4u
#define TT_2D 2u
#define TT_2DARRAY 3u

enum { LAYOUT_DEDICATED = 0, LAYOUT_SHARED = 1, LAYOUT_LAYERED = 2 };
enum { LR_PAUSED = 1, LR_RUNNING, LR_INVALIDATED };
enum { DR_AVAILABLE = 0, DR_RENDERING, DR_PRESENTING };

/* códigos de cp_layer_renderer_configuration_error_code (cp_error.h) */
#define CPE_MISSING_CONFIGURATION -20
#define CPE_COLOR_FORMAT -4
#define CPE_COLOR_USAGE -5
#define CPE_DEPTH_FORMAT -7
#define CPE_DEPTH_USAGE -8
#define CPE_VRR -16
#define CPE_FORWARD_DEPTH -101
#define CPE_LAYOUT -6
#define CPE_NEAR_PLANE -104
#define CPE_TRACKING_FORMAT -21
#define CPE_TRACKING_USAGE -22
#define CPE_STENCIL_FORMAT -23

id cp_layer_renderer_configuration_error_domain;

cx_class_t CPLR_c __asm__("OBJC_CLASS_$_CP_OBJECT_cp_layer_renderer"), CPLR_m __asm__("OBJC_METACLASS_$_CP_OBJECT_cp_layer_renderer");
cx_class_t CPCFG_c __asm__("OBJC_CLASS_$_CP_OBJECT_cp_layer_renderer_configuration"),
           CPCFG_m __asm__("OBJC_METACLASS_$_CP_OBJECT_cp_layer_renderer_configuration");
cx_class_t CPCAP_c __asm__("OBJC_CLASS_$_CP_OBJECT_cp_layer_renderer_capabilities"),
           CPCAP_m __asm__("OBJC_METACLASS_$_CP_OBJECT_cp_layer_renderer_capabilities");
cx_class_t CPPROP_c __asm__("OBJC_CLASS_$_CP_OBJECT_cp_layer_renderer_properties"),
           CPPROP_m __asm__("OBJC_METACLASS_$_CP_OBJECT_cp_layer_renderer_properties");

/* ---------------------------------------------------------------- tempo */
CFTimeInterval cp_time_to_cf_time_interval(cp_time_t time) { return (double)time.cp_mach_abs_time / 1e9; }   /* timebase 1/1 (ns) */
void cp_time_wait_until(cp_time_t time) {
    for (;;) {
        u64 agora = mach_absolute_time();
        if (agora >= time.cp_mach_abs_time) return;
        u64 falta = (time.cp_mach_abs_time - agora) / 1000u;
        usleep(falta > 100000u ? 100000u : (falta ? (unsigned)falta : 1u));
    }
}
static int cp_sessoes;   /* renderers em execução: o relógio do compositor só anda com uma sessão aberta */
u64 mos_cp_compositor_now(void) { return cp_sessoes > 0 ? mach_absolute_time() : 0; }
u64 mos_cp_compositor_resolution(void) { return cp_sessoes > 0 ? 1 : 0; }
u64 mos_cp_mach_now(void) { return mach_absolute_time(); }

/* ---------------------------------------------------------------- capacidades */
typedef struct { cx_class_t *isa; int foveation; float near_min; float quality; } cpcap_t;
static const u64 cap_cores[] = { PF_BGRA8_SRGB, PF_RGBA16F };
static const u64 cap_cores_imersao[] = { PF_RGBA16F };
static const u64 cap_prof[] = { PF_DEPTH32F, PF_DEPTH32F_S8 };
static const u64 cap_rastreio[] = { PF_R8UINT, PF_R16UINT };
static const u64 cap_estencil[] = { PF_STENCIL8, PF_DEPTH32F_S8 };
#define NE(a) (sizeof(a) / sizeof((a)[0]))

bool cp_layer_renderer_capabilities_supports_foveation(id c) { return c && ((cpcap_t *)c)->foveation; }
size_t cp_layer_renderer_capabilities_supported_color_formats_count_with_options(id c, u32 opt) {
    (void)c; return (opt & 1u) ? NE(cap_cores_imersao) : NE(cap_cores);
}
u64 cp_layer_renderer_capabilities_supported_color_format_with_options(id c, u32 opt, size_t i) {
    if (i >= cp_layer_renderer_capabilities_supported_color_formats_count_with_options(c, opt)) return PF_INVALID;
    return (opt & 1u) ? cap_cores_imersao[i] : cap_cores[i];
}
size_t cp_layer_renderer_capabilities_supported_depth_formats_count(id c) { (void)c; return NE(cap_prof); }
u64 cp_layer_renderer_capabilities_supported_depth_format(id c, size_t i) { (void)c; return i < NE(cap_prof) ? cap_prof[i] : PF_INVALID; }
size_t cp_layer_renderer_capabilities_supported_tracking_areas_formats_count(id c) { (void)c; return NE(cap_rastreio); }
u64 cp_layer_renderer_capabilities_supported_tracking_areas_format(id c, size_t i) { (void)c; return i < NE(cap_rastreio) ? cap_rastreio[i] : PF_INVALID; }
size_t cp_layer_renderer_capabilities_drawable_render_context_supported_stencil_formats_count(id c) { (void)c; return NE(cap_estencil); }
u64 cp_layer_renderer_capabilities_drawable_render_context_supported_stencil_format(id c, size_t i) {
    (void)c; return i < NE(cap_estencil) ? cap_estencil[i] : PF_INVALID;
}
/* layouts: sem foveação, dedicado/compartilhado/em camadas; com foveação (ou imersão progressiva) só em camadas, e
 * nenhum quando o dispositivo não faz foveação */
static int layouts_de(id c, u32 opt, u32 *out) {
    int n = 0;
    if ((opt & 1u) && !cp_layer_renderer_capabilities_supports_foveation(c)) return 0;
    if (!(opt & 3u)) { out[n++] = LAYOUT_DEDICATED; out[n++] = LAYOUT_SHARED; }
    out[n++] = LAYOUT_LAYERED;
    return n;
}
size_t cp_layer_renderer_capabilities_supported_layouts_count(id c, u32 opt) { u32 l[3]; return (size_t)layouts_de(c, opt, l); }
u32 cp_layer_renderer_capabilities_supported_layout(id c, u32 opt, size_t i) {
    u32 l[3]; int n = layouts_de(c, opt, l);
    return i < (size_t)n ? l[i] : LAYOUT_DEDICATED;
}
float cp_layer_renderer_capabilities_supported_minimum_near_plane_distance(id c) { return c ? ((cpcap_t *)c)->near_min : 0.1f; }
float cp_layer_renderer_capabilities_get_default_render_quality(id c) { return c ? ((cpcap_t *)c)->quality : 0.f; }

/* as capacidades do dispositivo de saída que o mOS descreve (o que um renderizador remoto de dois olhos aceita) */
id mos_cp_layer_renderer_capabilities_create(void) {
    cpcap_t *c = (cpcap_t *)cx_alloc_instance(&CPCAP_c);
    if (!c) return nil;
    c->foveation = 0; c->near_min = 0.1f; c->quality = 0.f;
    return (id)c;
}

static int tem(const u64 *v, size_t n, u64 x) { for (size_t i = 0; i < n; i++) if (v[i] == x) return 1; return 0; }

/* ---------------------------------------------------------------- configuração */
typedef struct {
    cx_class_t *isa;
    u64 color_format, color_usage, depth_format, depth_usage, track_format, track_usage, stencil_format;
    int foveation, flipped, mtl4, samples;
    u32 layout;
    cpf2 depth_range;
    float max_quality;
} cpcfg_t;
#define CFG(o) ((cpcfg_t *)(o))

id mos_cp_layer_renderer_configuration_create(void) {
    cpcfg_t *c = (cpcfg_t *)cx_alloc_instance(&CPCFG_c);
    if (!c) return nil;
    c->color_format = PF_BGRA8_SRGB; c->color_usage = TU_RENDERTARGET;
    c->depth_format = PF_DEPTH32F; c->depth_usage = TU_RENDERTARGET;
    c->track_format = PF_INVALID; c->track_usage = TU_RENDERTARGET; c->stencil_format = PF_INVALID;
    c->foveation = 0; c->flipped = 0; c->mtl4 = 0; c->samples = 1; c->layout = LAYOUT_DEDICATED;
    c->depth_range = (cpf2){ INFINITY, 0.1f };   /* reverse-Z: x = plano distante, y = plano próximo */
    c->max_quality = 0.f;
    return (id)c;
}
static id cfg_copia(id o) {
    id n = mos_cp_layer_renderer_configuration_create();
    if (n && o) { cx_class_t *isa = CFG(n)->isa; *CFG(n) = *CFG(o); CFG(n)->isa = isa; }
    return n;
}
u64 cp_layer_renderer_configuration_get_color_format(id c) { return CFG(c)->color_format; }
void cp_layer_renderer_configuration_set_color_format(id c, u64 v) { CFG(c)->color_format = v; }
u64 cp_layer_renderer_configuration_get_color_usage(id c) { return CFG(c)->color_usage; }
void cp_layer_renderer_configuration_set_color_usage(id c, u64 v) { CFG(c)->color_usage = v; }
u64 cp_layer_renderer_configuration_get_depth_format(id c) { return CFG(c)->depth_format; }
void cp_layer_renderer_configuration_set_depth_format(id c, u64 v) { CFG(c)->depth_format = v; }
u64 cp_layer_renderer_configuration_get_depth_usage(id c) { return CFG(c)->depth_usage; }
void cp_layer_renderer_configuration_set_depth_usage(id c, u64 v) { CFG(c)->depth_usage = v; }
u64 cp_layer_renderer_configuration_get_tracking_areas_format(id c) { return CFG(c)->track_format; }
void cp_layer_renderer_configuration_set_tracking_areas_format(id c, u64 v) { CFG(c)->track_format = v; }
u64 cp_layer_renderer_configuration_get_tracking_areas_usage(id c) { return CFG(c)->track_usage; }
void cp_layer_renderer_configuration_set_tracking_areas_usage(id c, u64 v) { CFG(c)->track_usage = v; }
bool cp_layer_renderer_configuration_get_foveation_enabled(id c) { return CFG(c)->foveation; }
void cp_layer_renderer_configuration_set_foveation_enabled(id c, bool v) { CFG(c)->foveation = v; }
bool cp_layer_renderer_configuration_get_generate_flipped_rasterization_rate_maps(id c) { return CFG(c)->flipped; }
void cp_layer_renderer_configuration_set_generate_flipped_rasterization_rate_maps(id c, bool v) { CFG(c)->flipped = v; }
u32 cp_layer_renderer_configuration_get_layout(id c) { return CFG(c)->layout; }
void cp_layer_renderer_configuration_set_layout(id c, u32 v) { CFG(c)->layout = v; }
cpf2 cp_layer_renderer_configuration_get_default_depth_range(id c) { return CFG(c)->depth_range; }
void cp_layer_renderer_configuration_set_default_depth_range(id c, cpf2 v) { CFG(c)->depth_range = v; }
u64 cp_layer_renderer_configuration_get_drawable_render_context_stencil_format(id c) { return CFG(c)->stencil_format; }
void cp_layer_renderer_configuration_set_drawable_render_context_stencil_format(id c, u64 v) { CFG(c)->stencil_format = v; }
int cp_layer_renderer_configuration_get_drawable_render_context_raster_sample_count(id c) { return CFG(c)->samples; }
void cp_layer_renderer_configuration_set_drawable_render_context_raster_sample_count(id c, int v) { CFG(c)->samples = v; }
float cp_layer_renderer_configuration_get_max_render_quality(id c) { return CFG(c)->max_quality; }
void cp_layer_renderer_configuration_set_max_render_quality(id c, float v) { CFG(c)->max_quality = v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
bool cp_layer_renderer_configuration_get_supports_mtl4(id c) { return CFG(c)->mtl4; }
void cp_layer_renderer_configuration_set_supports_mtl4(id c, bool v) { CFG(c)->mtl4 = v; }

/* ---------------------------------------------------------------- propriedades */
typedef struct cp_texture_topology { u64 array_length; u64 texture_type; } cp_texture_topology_s;
typedef struct { cx_class_t *isa; cp_texture_topology_s topo[2]; int ntopo; int views; u16 track_max; } cpprop_t;
#define PROP(o) ((cpprop_t *)(o))

static id cap_padrao;
static id cap_do_sistema(void) { if (!cap_padrao) cap_padrao = mos_cp_layer_renderer_capabilities_create(); return cap_padrao; }

static long valida(id cf, id cap) {
    cpcfg_t *c = CFG(cf);
    u32 opt = c->foveation ? 1u : 0u;
    size_t n = cp_layer_renderer_capabilities_supported_color_formats_count_with_options(cap, 0), i;
    int ok = 0;
    for (i = 0; i < n; i++) if (cp_layer_renderer_capabilities_supported_color_format_with_options(cap, 0, i) == c->color_format) ok = 1;
    if (!ok) return CPE_COLOR_FORMAT;
    if (!(c->color_usage & (TU_RENDERTARGET | TU_SHADERREAD))) return CPE_COLOR_USAGE;
    if (!tem(cap_prof, NE(cap_prof), c->depth_format)) return CPE_DEPTH_FORMAT;
    if (!(c->depth_usage & (TU_RENDERTARGET | TU_SHADERREAD))) return CPE_DEPTH_USAGE;
    if (c->track_format != PF_INVALID) {
        if (!tem(cap_rastreio, NE(cap_rastreio), c->track_format)) return CPE_TRACKING_FORMAT;
        if (!(c->track_usage & (TU_RENDERTARGET | TU_SHADERREAD))) return CPE_TRACKING_USAGE;
    }
    if (c->stencil_format != PF_INVALID && !tem(cap_estencil, NE(cap_estencil), c->stencil_format)) return CPE_STENCIL_FORMAT;
    if (c->foveation && !cp_layer_renderer_capabilities_supports_foveation(cap)) return CPE_VRR;
    ok = 0; n = cp_layer_renderer_capabilities_supported_layouts_count(cap, opt);
    for (i = 0; i < n; i++) if (cp_layer_renderer_capabilities_supported_layout(cap, opt, i) == c->layout) ok = 1;
    if (!ok) return CPE_LAYOUT;
    if (!(c->depth_range.x > c->depth_range.y)) return CPE_FORWARD_DEPTH;
    if (c->depth_range.y < cp_layer_renderer_capabilities_supported_minimum_near_plane_distance(cap)) return CPE_NEAR_PLANE;
    return 0;
}

id cp_layer_renderer_properties_create_using_configuration(id cf, id *error) {
    long e = cf ? valida(cf, cap_do_sistema()) : CPE_MISSING_CONFIGURATION;
    if (e) { if (error) *error = CFErrorCreate(0, cp_layer_renderer_configuration_error_domain, e, 0); return nil; }
    cpprop_t *p = (cpprop_t *)cx_alloc_instance(&CPPROP_c);
    if (!p) return nil;
    p->views = 2;   /* um par estéreo */
    switch (CFG(cf)->layout) {
    case LAYOUT_SHARED: p->ntopo = 1; p->topo[0] = (cp_texture_topology_s){ 1, TT_2D }; break;
    case LAYOUT_LAYERED: p->ntopo = 1; p->topo[0] = (cp_texture_topology_s){ 2, TT_2DARRAY }; break;
    default: p->ntopo = 2; p->topo[0] = p->topo[1] = (cp_texture_topology_s){ 1, TT_2D }; break;
    }
    p->track_max = CFG(cf)->track_format == PF_R8UINT ? 255 : (CFG(cf)->track_format == PF_R16UINT ? 65535 : 0);
    return (id)p;
}
size_t cp_layer_renderer_properties_get_texture_topology_count(id p) { return (size_t)PROP(p)->ntopo; }
cp_texture_topology_s *cp_layer_renderer_properties_get_texture_topology(id p, size_t i) {
    return i < (size_t)PROP(p)->ntopo ? &PROP(p)->topo[i] : 0;
}
size_t cp_layer_renderer_properties_get_view_count(id p) { return (size_t)PROP(p)->views; }
u16 cp_layer_renderer_properties_get_tracking_areas_max_value(id p) { return PROP(p)->track_max; }
u64 cp_texture_topology_get_array_length(cp_texture_topology_s *t) { return t ? t->array_length : 0; }
u64 cp_texture_topology_get_texture_type(cp_texture_topology_s *t) { return t ? t->texture_type : TT_2D; }

/* ---------------------------------------------------------------- vistas, áreas de rastreamento, drawables, frames */
typedef struct cp_view_texture_map { size_t tex, slice; double vp[6]; } cp_view_texture_map_s;
typedef struct cp_view { cpm4 transform; cpf4 tangents; cp_view_texture_map_s map; } cp_view_s;
typedef struct cp_hover_effect { int automatico; } cp_hover_effect_s;
typedef struct cp_tracking_area { u64 ident; u16 valor; cp_hover_effect_s hover; } cp_tracking_area_s;
typedef struct cp_frame_timing { u64 entrada, prazo, apresentacao, ancora; } cp_frame_timing_s;
#define CP_MAX_AREAS 64
struct cp_frame;
typedef struct cp_drawable {
    struct cp_frame *frame;
    u32 state, target;
    cpf2 depth_range;
    cp_view_s views[2];
    int nviews;
    cp_tracking_area_s areas[CP_MAX_AREAS];
    int nareas;
    u16 track_max;
    void *ancora; void (*solta_ancora)(void *);
} cp_drawable_s;
typedef struct cp_frame { u64 index; cp_frame_timing_s timing; cp_drawable_s dr; int consultado; int fase; } cp_frame_s;
/* fases do frame: 0 nada, 1 atualizando, 2 atualizado, 3 submetendo, 4 submetido */
typedef struct cp_drawable_array { cp_drawable_s *itens[1]; size_t n; } cp_drawable_array_s;

size_t cp_view_texture_map_get_texture_index(cp_view_texture_map_s *m) { return m->tex; }
size_t cp_view_texture_map_get_slice_index(cp_view_texture_map_s *m) { return m->slice; }
cp_view_texture_map_s *cp_view_get_view_texture_map(cp_view_s *v) { return &v->map; }
cpm4 cp_view_get_transform(cp_view_s *v) { return v->transform; }

u16 cp_tracking_area_get_render_value(cp_tracking_area_s *t) { return t->valor; }
u64 cp_tracking_area_get_identifier(cp_tracking_area_s *t) { return t->ident; }
cp_hover_effect_s *cp_tracking_area_add_automatic_hover_effect(cp_tracking_area_s *t) { t->hover.automatico = 1; return &t->hover; }

u64 cp_frame_timing_get_optimal_input_time(cp_frame_timing_s *t) { return t->entrada; }
u64 cp_frame_timing_get_rendering_deadline(cp_frame_timing_s *t) { return t->prazo; }
u64 cp_frame_timing_get_presentation_time(cp_frame_timing_s *t) { return t->apresentacao; }
u64 cp_frame_timing_get_trackable_anchor_time(cp_frame_timing_s *t) { return t->ancora; }

size_t cp_drawable_get_texture_count(cp_drawable_s *d) { (void)d; return 0; }   /* sem MTLDevice de saída: nenhuma textura */
size_t cp_drawable_get_tracking_areas_texture_count(cp_drawable_s *d) { (void)d; return 0; }
size_t cp_drawable_get_rasterization_rate_map_count(cp_drawable_s *d) { (void)d; return 0; }
id cp_drawable_get_color_texture(cp_drawable_s *d, size_t i) { (void)d; (void)i; return nil; }
id cp_drawable_get_depth_texture(cp_drawable_s *d, size_t i) { (void)d; (void)i; return nil; }
id cp_drawable_get_tracking_areas_texture(cp_drawable_s *d, size_t i) { (void)d; (void)i; return nil; }
id cp_drawable_get_rasterization_rate_map(cp_drawable_s *d, size_t i) { (void)d; (void)i; return nil; }
id cp_drawable_get_flipped_rasterization_rate_map(cp_drawable_s *d, size_t i) { (void)d; (void)i; return nil; }
size_t cp_drawable_get_view_count(cp_drawable_s *d) { return (size_t)d->nviews; }
cp_view_s *cp_drawable_get_view(cp_drawable_s *d, size_t i) { return &d->views[i < (size_t)d->nviews ? i : 0]; }
cpf2 cp_drawable_get_depth_range(cp_drawable_s *d) { return d->depth_range; }
void cp_drawable_set_depth_range(cp_drawable_s *d, cpf2 r) { d->depth_range = r; }
u32 cp_drawable_get_state(cp_drawable_s *d) { return d->state; }
u32 cp_drawable_get_target(cp_drawable_s *d) { return d->target; }
u64 cp_drawable_get_presentation_frame_index(cp_drawable_s *d) { return d->frame ? d->frame->index : 0; }
cp_frame_timing_s *cp_drawable_get_frame_timing(cp_drawable_s *d) { return &d->frame->timing; }
bool cp_drawable_is_content_capture_protected(cp_drawable_s *d) { (void)d; return false; }
cp_tracking_area_s *cp_drawable_add_tracking_area(cp_drawable_s *d, u64 ident) {
    if (!ident || d->nareas >= CP_MAX_AREAS || (u32)d->nareas + 1u > (u32)d->track_max) return 0;
    for (int i = 0; i < d->nareas; i++) if (d->areas[i].ident == ident) return &d->areas[i];
    cp_tracking_area_s *t = &d->areas[d->nareas++];
    t->ident = ident; t->valor = (u16)d->nareas; t->hover.automatico = 0;
    return t;
}
/* a âncora do dispositivo do drawable: o overlay Swift guarda o DeviceAnchor numa caixa e passa quem a solta */
void *mos_cp_drawable_get_anchor_box(cp_drawable_s *d) { return d->ancora; }
void mos_cp_drawable_set_anchor_box(cp_drawable_s *d, void *caixa, void (*solta)(void *)) {
    if (d->ancora && d->solta_ancora) d->solta_ancora(d->ancora);
    d->ancora = caixa; d->solta_ancora = solta;
}

/* matrizes: projeção em perspectiva reverse-Z (z = 1 no plano próximo, 0 no distante), a partir das tangentes
 * (esquerda, direita, cima, baixo) e da faixa (x = distante, y = próximo); a convenção espelha Y e/ou Z */
static cpm4 projecao(cpf4 tg, cpf2 faixa, u32 conv) {
    float l = -tg.x, r = tg.y, t = tg.z, b = -tg.w, f = faixa.x, n = faixa.y;
    cpm4 m; memset(&m, 0, sizeof m);
    m.columns[0].x = 2.f / (r - l);
    m.columns[1].y = 2.f / (t - b);
    m.columns[2].x = (r + l) / (r - l);
    m.columns[2].y = (t + b) / (t - b);
    m.columns[2].w = -1.f;
    if (__builtin_isinf(f)) { m.columns[2].z = 0.f; m.columns[3].z = n; }
    else { m.columns[2].z = n / (f - n); m.columns[3].z = f * n / (f - n); }
    if (conv == 2 || conv == 3) for (int i = 0; i < 4; i++) m.columns[i].y = -m.columns[i].y;   /* +Y para baixo */
    if (conv == 1 || conv == 3) m.columns[2] = -m.columns[2];                                   /* +Z para a frente */
    return m;
}
static cpm4 mul(cpm4 a, cpm4 b) {
    cpm4 r;
    for (int j = 0; j < 4; j++)
        r.columns[j] = a.columns[0] * b.columns[j].x + a.columns[1] * b.columns[j].y + a.columns[2] * b.columns[j].z + a.columns[3] * b.columns[j].w;
    return r;
}
static cpm4 inversa_rigida(cpm4 m) {   /* transformada de vista rígida: R^T e -R^T t */
    cpm4 r; memset(&r, 0, sizeof r);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.columns[i][j] = m.columns[j][i];
    cpf4 t = m.columns[3];
    for (int i = 0; i < 3; i++) r.columns[3][i] = -(r.columns[0][i] * t.x + r.columns[1][i] * t.y + r.columns[2][i] * t.z);
    r.columns[3].w = 1.f;
    return r;
}
cpm4 cp_drawable_compute_projection(cp_drawable_s *d, u32 conv, size_t vi) {
    return projecao(cp_drawable_get_view(d, vi)->tangents, d->depth_range, conv);
}

size_t cp_frame_get_drawable_target_view_count(cp_frame_s *f, u32 target) { return target == 0 ? (size_t)f->dr.nviews : 0; }
cpm4 cp_frame_monocular_frustum_matrix_for_drawable_target(cp_frame_s *f, u32 target, u32 conv, size_t vi, cpf4 mais, cpf2 faixa) {
    (void)target;
    cp_view_s *v = cp_drawable_get_view(&f->dr, vi);
    return mul(projecao(v->tangents + mais, faixa, conv), inversa_rigida(v->transform));
}
cpm4 cp_frame_binocular_frustum_matrix_for_drawable_target(cp_frame_s *f, u32 target, u32 conv, cpf4 mais, cpf2 faixa) {
    (void)target;
    /* frustum único a partir do centro dos olhos que contém os dois: cada tangente é a maior das vistas, somada ao
     * deslocamento lateral da vista dividido pelo plano próximo */
    cpf4 tg = { 0, 0, 0, 0 };
    float n = faixa.y > 0.f ? faixa.y : 0.1f;
    for (int i = 0; i < f->dr.nviews; i++) {
        cp_view_s *v = &f->dr.views[i];
        float dx = v->transform.columns[3].x / n, dy = v->transform.columns[3].y / n;
        cpf4 t = { v->tangents.x - dx, v->tangents.y + dx, v->tangents.z + dy, v->tangents.w - dy };
        tg.x = t.x > tg.x ? t.x : tg.x; tg.y = t.y > tg.y ? t.y : tg.y; tg.z = t.z > tg.z ? t.z : tg.z; tg.w = t.w > tg.w ? t.w : tg.w;
    }
    return projecao(tg + mais, faixa, conv);
}
cpm4 cp_frame_monocular_frustum_matrix(cp_frame_s *f, u32 conv, size_t vi, cpf4 mais, cpf2 faixa) {
    return cp_frame_monocular_frustum_matrix_for_drawable_target(f, 0, conv, vi, mais, faixa);
}
cpm4 cp_frame_binocular_frustum_matrix(cp_frame_s *f, u32 conv, cpf4 mais, cpf2 faixa) {
    return cp_frame_binocular_frustum_matrix_for_drawable_target(f, 0, conv, mais, faixa);
}
u64 cp_frame_get_frame_index(cp_frame_s *f) { return f->index; }
cp_frame_timing_s *cp_frame_predict_timing(cp_frame_s *f) { return f->consultado ? 0 : &f->timing; }   /* só antes de pedir o drawable */
cp_drawable_s *cp_frame_query_drawable(cp_frame_s *f) {
    if (f->consultado) return 0;
    f->consultado = 1; f->dr.state = DR_RENDERING;
    return &f->dr;
}
static cp_drawable_array_s arr_vazio, arr_um;
cp_drawable_array_s *cp_frame_query_drawables(cp_frame_s *f) {
    cp_drawable_s *d = cp_frame_query_drawable(f);
    if (!d) return &arr_vazio;
    arr_um.itens[0] = d; arr_um.n = 1;
    return &arr_um;
}
size_t cp_drawable_array_get_count(cp_drawable_array_s *a) { return a->n; }
cp_drawable_s *cp_drawable_array_get_drawable(cp_drawable_array_s *a, size_t i) { return i < a->n ? a->itens[i] : 0; }
void cp_frame_start_update(cp_frame_s *f) { if (f->fase == 0) f->fase = 1; }
void cp_frame_end_update(cp_frame_s *f) { if (f->fase == 1) f->fase = 2; }
void cp_frame_start_submission(cp_frame_s *f) { if (f->fase < 3) f->fase = 3; }
void cp_frame_end_submission(cp_frame_s *f) { if (f->fase == 3) { f->fase = 4; if (f->consultado) f->dr.state = DR_PRESENTING; } }

/* ---------------------------------------------------------------- layer renderer */
typedef struct {
    cx_class_t *isa;
    id config, props;
    u32 state;
    int repeat;
    float quality;
    u64 proximo;
    cp_frame_s frame;
} cplr_t;
#define LR(o) ((cplr_t *)(o))

/* o renderer de uma camada com a configuração dada; sem dispositivo de saída ele já nasce invalidado */
id mos_cp_layer_renderer_create(id cf) {
    cplr_t *l = (cplr_t *)cx_alloc_instance(&CPLR_c);
    if (!l) return nil;
    l->config = cfg_copia(cf);
    l->props = cp_layer_renderer_properties_create_using_configuration(l->config, 0);
    l->state = LR_INVALIDATED;
    l->repeat = 0; l->quality = 0.f; l->proximo = 0;
    return (id)l;
}
id cp_layer_renderer_get_configuration(id l) { return LR(l)->config; }
id cp_layer_renderer_get_properties(id l) { return LR(l)->props; }
id cp_layer_renderer_get_device(id l) { (void)l; return nil; }
u32 cp_layer_renderer_get_state(id l) { return LR(l)->state; }
void cp_layer_renderer_wait_until_running(id l) { while (LR(l)->state == LR_PAUSED) usleep(10000); }
int cp_layer_renderer_get_minimum_frame_repeat_count(id l) { return LR(l)->repeat; }
void cp_layer_renderer_set_minimum_frame_repeat_count(id l, int n) { LR(l)->repeat = n < 0 ? 0 : n; }
float cp_layer_renderer_get_render_quality(id l) { return LR(l)->quality; }
void cp_layer_renderer_set_render_quality(id l, float q) {
    float m = LR(l)->config ? CFG(LR(l)->config)->max_quality : 0.f;
    LR(l)->quality = q < 0.f ? 0.f : (q > m ? m : q);
}
cp_frame_s *cp_layer_renderer_query_next_frame(id o) {
    cplr_t *l = LR(o);
    if (l->state != LR_RUNNING || !l->props) return 0;
    cp_frame_s *f = &l->frame;
    u64 per = 1000000000ull / 90u * (u64)(l->repeat + 1), agora = mach_absolute_time();
    memset(f, 0, sizeof *f);
    f->index = l->proximo++;
    f->timing.entrada = agora; f->timing.prazo = agora + per; f->timing.apresentacao = agora + 2 * per; f->timing.ancora = f->timing.apresentacao;
    cp_drawable_s *d = &f->dr;
    d->frame = f; d->state = DR_AVAILABLE; d->target = 0;
    d->depth_range = CFG(l->config)->depth_range; d->track_max = PROP(l->props)->track_max;
    d->nviews = PROP(l->props)->views;
    for (int i = 0; i < d->nviews; i++) {
        cp_view_s *v = &d->views[i];
        memset(&v->transform, 0, sizeof v->transform);
        v->transform.columns[0].x = v->transform.columns[1].y = v->transform.columns[2].z = v->transform.columns[3].w = 1.f;
        v->transform.columns[3].x = i ? 0.032f : -0.032f;   /* metade da distância entre os olhos */
        v->tangents = (cpf4){ 1.f, 1.f, 1.f, 1.f };
        v->map.tex = CFG(l->config)->layout == LAYOUT_DEDICATED ? (size_t)i : 0;
        v->map.slice = CFG(l->config)->layout == LAYOUT_LAYERED ? (size_t)i : 0;
    }
    return f;
}

static void lr_dealloc(id s, SEL c) {
    cplr_t *l = LR(s);
    if (l->frame.dr.ancora && l->frame.dr.solta_ancora) l->frame.dr.solta_ancora(l->frame.dr.ancora);
    if (l->config) objc_release(l->config);
    if (l->props) objc_release(l->props);
    if (l->state == LR_RUNNING && cp_sessoes > 0) cp_sessoes--;
    IMP d = cx_lookup(cx_class_named("NSObject"), c);
    if (d) ((void (*)(id, SEL))d)(s, c);
}

static void K(cx_class_t *k, cx_class_t *m, const char *name, cx_class_t *super, u32 size) { if (!cx_class_named(name)) cx_define_class(k, m, name, super, size); }
void cx_compositor_onda14_init(void) {
    cx_class_t *obj = cx_class_named("NSObject");
    cp_layer_renderer_configuration_error_domain = cx_str("com.apple.compositor.layer_configuration");
    K(&CPCAP_c, &CPCAP_m, "CP_OBJECT_cp_layer_renderer_capabilities", obj, (u32)(sizeof(cpcap_t) - 8));
    K(&CPCFG_c, &CPCFG_m, "CP_OBJECT_cp_layer_renderer_configuration", obj, (u32)(sizeof(cpcfg_t) - 8));
    K(&CPPROP_c, &CPPROP_m, "CP_OBJECT_cp_layer_renderer_properties", obj, (u32)(sizeof(cpprop_t) - 8));
    K(&CPLR_c, &CPLR_m, "CP_OBJECT_cp_layer_renderer", obj, (u32)(sizeof(cplr_t) - 8));
    cx_add_method(&CPLR_c, "dealloc", (void *)lr_dealloc);
}
