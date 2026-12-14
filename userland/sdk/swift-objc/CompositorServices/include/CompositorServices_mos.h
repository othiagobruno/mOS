/*
 * mOS — a parte C/ObjC do CompositorServices que o overlay Swift (../CompositorServicesOnda14*.swift) usa: as funções
 * cp_* do libSystem (userland/libsystem/compositor_onda14.c), declaradas como no SDK da Apple para que os nomes mangled
 * batam: as classes CP_OBJECT_cp_layer_renderer* (So27CP_OBJECT_cp_layer_rendererC), as structs de referência
 * cp_drawable_t, cp_frame_t, cp_frame_timing_t, cp_view_t, cp_tracking_area_t, cp_texture_topology_t (So13cp_drawable_tV...),
 * os tipos estendidos cp_tracking_area_identifier, cp_tracking_area_render_value e cp_render_quality_t, e os enums
 * cp_axis_direction_convention, cp_drawable_target e cp_layer_renderer_layout.
 * O Metal do mOS (sdk/include/Metal/Metal.h) não declara MTLRasterizationRateMap: o protocolo vai aqui, só com o que o
 * overlay usa. A âncora do dispositivo (ar_device_anchor_t, do ARKit em C, que o mOS não tem) passa por
 * mos_cp_drawable_get/set_anchor_box.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#import <Metal/Metal.h>
#include <simd/simd.h>

#define CPMOS_WRAPPER __attribute__((swift_wrapper(struct)))
#define CPMOS_STRUCT_REF(obj, nome) \
    typedef struct obj##_t { struct obj *_Nullable opaque_pointer CF_REFINED_FOR_SWIFT; } CF_SWIFT_NAME(nome) obj##_t
#define CPMOS_OBJECT(obj, swiftdef) \
    swiftdef __attribute__((objc_subclassing_restricted)) \
    @interface CP_OBJECT_##obj : NSObject \
    - (instancetype)init __attribute__((unavailable)); \
    + (instancetype)new __attribute__((unavailable)); \
    @end \
    typedef CP_OBJECT_##obj *obj##_t CF_REFINED_FOR_SWIFT

NS_ASSUME_NONNULL_BEGIN

@protocol MTLRasterizationRateMap <NSObject>
@property (readonly) id<MTLDevice> device;
@property (nullable, readonly) NSString *label;
@property (readonly) NSUInteger layerCount;
@end

/* ---------------------------------------------------------------- tipos */
typedef uint64_t cp_layer_frame_index_t CF_SWIFT_NAME(LayerFrameIndex);
typedef uint64_t cp_compositor_frame_index_t CF_SWIFT_NAME(CompositorFrameIndex);
typedef struct cp_time { uint64_t cp_mach_abs_time; } CF_REFINED_FOR_SWIFT cp_time_t CF_REFINED_FOR_SWIFT;
CFTimeInterval cp_time_to_cf_time_interval(cp_time_t time) CF_REFINED_FOR_SWIFT;
void cp_time_wait_until(cp_time_t time) CF_REFINED_FOR_SWIFT;

typedef CF_ENUM(uint8_t, cp_axis_direction_convention) {
    cp_axis_direction_convention_right_up_back CF_SWIFT_NAME(rightUpBack) = 0,
    cp_axis_direction_convention_right_up_forward CF_SWIFT_NAME(rightUpForward),
    cp_axis_direction_convention_right_down_back CF_SWIFT_NAME(rightDownBack),
    cp_axis_direction_convention_right_down_forward CF_SWIFT_NAME(rightDownForward),
} CF_SWIFT_NAME(AxisDirectionConvention);

CPMOS_OBJECT(cp_layer_renderer, CF_SWIFT_NAME(LayerRenderer));
CPMOS_OBJECT(cp_layer_renderer_capabilities, CF_REFINED_FOR_SWIFT);
CPMOS_OBJECT(cp_layer_renderer_configuration, CF_REFINED_FOR_SWIFT);
CPMOS_OBJECT(cp_layer_renderer_properties, CF_REFINED_FOR_SWIFT);

typedef float cp_render_quality_t CPMOS_WRAPPER CF_SWIFT_NAME(CP_OBJECT_cp_layer_renderer.RenderQuality);

typedef CF_ENUM(uint32_t, cp_layer_renderer_layout) {
    cp_layer_renderer_layout_dedicated = 0,
    cp_layer_renderer_layout_shared = 1,
    cp_layer_renderer_layout_layered = 2,
} CF_SWIFT_NAME(CP_OBJECT_cp_layer_renderer.Layout);

typedef CF_ENUM(uint32_t, cp_layer_renderer_state) {
    cp_layer_renderer_state_paused = 1,
    cp_layer_renderer_state_running,
    cp_layer_renderer_state_invalidated
} CF_SWIFT_NAME(CP_OBJECT_cp_layer_renderer.State);

CPMOS_STRUCT_REF(cp_frame, CP_OBJECT_cp_layer_renderer.Frame);
CPMOS_STRUCT_REF(cp_frame_timing, cp_frame_t.Timing);
CPMOS_STRUCT_REF(cp_drawable, CP_OBJECT_cp_layer_renderer.Drawable);
typedef struct cp_drawable_array *cp_drawable_array_t;
CPMOS_STRUCT_REF(cp_view_texture_map, cp_view_t.TextureMap);
CPMOS_STRUCT_REF(cp_view, cp_drawable_t.View);
CPMOS_STRUCT_REF(cp_texture_topology, TextureTopology);
CPMOS_STRUCT_REF(cp_tracking_area, cp_drawable_t.TrackingArea);
typedef struct cp_hover_effect *cp_hover_effect_t;

typedef CF_ENUM(uint32_t, cp_drawable_state) {
    cp_drawable_state_available = 0,
    cp_drawable_state_rendering,
    cp_drawable_state_presenting
} CF_SWIFT_NAME(cp_drawable_t.State);

typedef CF_ENUM(uint32_t, cp_drawable_target) {
    cp_drawable_target_built_in CF_SWIFT_NAME(builtIn) = 0,
    cp_drawable_target_capture,
} CF_SWIFT_NAME(cp_drawable_t.Target);

typedef uint16_t cp_tracking_area_render_value CPMOS_WRAPPER CF_SWIFT_NAME(cp_tracking_area_t.RenderValue);
static const cp_tracking_area_render_value cp_tracking_area_render_value_invalid CF_REFINED_FOR_SWIFT = 0;
typedef uint64_t cp_tracking_area_identifier CPMOS_WRAPPER CF_SWIFT_NAME(cp_tracking_area_t.Identifier);
static const cp_tracking_area_identifier cp_tracking_area_identifier_invalid CF_REFINED_FOR_SWIFT = 0;

/* ---------------------------------------------------------------- erros */
extern CFStringRef const cp_layer_renderer_configuration_error_domain CF_REFINED_FOR_SWIFT;

/* ---------------------------------------------------------------- capacidades */
typedef CF_OPTIONS(uint32_t, cp_supported_color_formats_options) {
    cp_supported_color_formats_options_none = 0,
    cp_supported_color_formats_options_progressive_immersion_enabled = 1 << 0,
} CF_REFINED_FOR_SWIFT;
typedef CF_OPTIONS(uint32_t, cp_supported_layouts_options) {
    cp_supported_layouts_options_none = 0,
    cp_supported_layouts_options_foveation_enabled = 1 << 0,
    cp_supported_layouts_options_progressive_immersion_enabled = 1 << 1,
} CF_REFINED_FOR_SWIFT;
bool cp_layer_renderer_capabilities_supports_foveation(cp_layer_renderer_capabilities_t c) CF_REFINED_FOR_SWIFT;
size_t cp_layer_renderer_capabilities_supported_color_formats_count_with_options(cp_layer_renderer_capabilities_t c, cp_supported_color_formats_options o) CF_REFINED_FOR_SWIFT;
MTLPixelFormat cp_layer_renderer_capabilities_supported_color_format_with_options(cp_layer_renderer_capabilities_t c, cp_supported_color_formats_options o, size_t i) CF_REFINED_FOR_SWIFT;
size_t cp_layer_renderer_capabilities_supported_depth_formats_count(cp_layer_renderer_capabilities_t c) CF_REFINED_FOR_SWIFT;
MTLPixelFormat cp_layer_renderer_capabilities_supported_depth_format(cp_layer_renderer_capabilities_t c, size_t i) CF_REFINED_FOR_SWIFT;
size_t cp_layer_renderer_capabilities_supported_tracking_areas_formats_count(cp_layer_renderer_capabilities_t c) CF_REFINED_FOR_SWIFT;
MTLPixelFormat cp_layer_renderer_capabilities_supported_tracking_areas_format(cp_layer_renderer_capabilities_t c, size_t i) CF_REFINED_FOR_SWIFT;
size_t cp_layer_renderer_capabilities_supported_layouts_count(cp_layer_renderer_capabilities_t c, cp_supported_layouts_options o) CF_REFINED_FOR_SWIFT;
cp_layer_renderer_layout cp_layer_renderer_capabilities_supported_layout(cp_layer_renderer_capabilities_t c, cp_supported_layouts_options o, size_t i) CF_REFINED_FOR_SWIFT;
float cp_layer_renderer_capabilities_supported_minimum_near_plane_distance(cp_layer_renderer_capabilities_t c) CF_REFINED_FOR_SWIFT;
size_t cp_layer_renderer_capabilities_drawable_render_context_supported_stencil_formats_count(cp_layer_renderer_capabilities_t c) CF_REFINED_FOR_SWIFT;
MTLPixelFormat cp_layer_renderer_capabilities_drawable_render_context_supported_stencil_format(cp_layer_renderer_capabilities_t c, size_t i) CF_REFINED_FOR_SWIFT;
cp_render_quality_t cp_layer_renderer_capabilities_get_default_render_quality(cp_layer_renderer_capabilities_t c) CF_REFINED_FOR_SWIFT;

/* ---------------------------------------------------------------- configuração */
MTLPixelFormat cp_layer_renderer_configuration_get_color_format(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_color_format(cp_layer_renderer_configuration_t c, MTLPixelFormat v) CF_REFINED_FOR_SWIFT;
MTLTextureUsage cp_layer_renderer_configuration_get_color_usage(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_color_usage(cp_layer_renderer_configuration_t c, MTLTextureUsage v) CF_REFINED_FOR_SWIFT;
MTLPixelFormat cp_layer_renderer_configuration_get_depth_format(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_depth_format(cp_layer_renderer_configuration_t c, MTLPixelFormat v) CF_REFINED_FOR_SWIFT;
MTLTextureUsage cp_layer_renderer_configuration_get_depth_usage(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_depth_usage(cp_layer_renderer_configuration_t c, MTLTextureUsage v) CF_REFINED_FOR_SWIFT;
MTLPixelFormat cp_layer_renderer_configuration_get_tracking_areas_format(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_tracking_areas_format(cp_layer_renderer_configuration_t c, MTLPixelFormat v) CF_REFINED_FOR_SWIFT;
MTLTextureUsage cp_layer_renderer_configuration_get_tracking_areas_usage(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_tracking_areas_usage(cp_layer_renderer_configuration_t c, MTLTextureUsage v) CF_REFINED_FOR_SWIFT;
bool cp_layer_renderer_configuration_get_foveation_enabled(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_foveation_enabled(cp_layer_renderer_configuration_t c, bool v) CF_REFINED_FOR_SWIFT;
bool cp_layer_renderer_configuration_get_generate_flipped_rasterization_rate_maps(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_generate_flipped_rasterization_rate_maps(cp_layer_renderer_configuration_t c, bool v) CF_REFINED_FOR_SWIFT;
cp_layer_renderer_layout cp_layer_renderer_configuration_get_layout(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_layout(cp_layer_renderer_configuration_t c, cp_layer_renderer_layout v) CF_REFINED_FOR_SWIFT;
simd_float2 cp_layer_renderer_configuration_get_default_depth_range(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_default_depth_range(cp_layer_renderer_configuration_t c, simd_float2 v) CF_REFINED_FOR_SWIFT;
MTLPixelFormat cp_layer_renderer_configuration_get_drawable_render_context_stencil_format(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_drawable_render_context_stencil_format(cp_layer_renderer_configuration_t c, MTLPixelFormat v) CF_REFINED_FOR_SWIFT;
int cp_layer_renderer_configuration_get_drawable_render_context_raster_sample_count(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_drawable_render_context_raster_sample_count(cp_layer_renderer_configuration_t c, int v) CF_REFINED_FOR_SWIFT;
cp_render_quality_t cp_layer_renderer_configuration_get_max_render_quality(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_max_render_quality(cp_layer_renderer_configuration_t c, cp_render_quality_t v) CF_REFINED_FOR_SWIFT;
bool cp_layer_renderer_configuration_get_supports_mtl4(cp_layer_renderer_configuration_t c) CF_REFINED_FOR_SWIFT;
void cp_layer_renderer_configuration_set_supports_mtl4(cp_layer_renderer_configuration_t c, bool v) CF_REFINED_FOR_SWIFT;

/* ---------------------------------------------------------------- propriedades */
uint64_t cp_texture_topology_get_array_length(cp_texture_topology_t t) CF_SWIFT_NAME(getter:cp_texture_topology_t.arrayLength(self:));
MTLTextureType cp_texture_topology_get_texture_type(cp_texture_topology_t t) CF_SWIFT_NAME(getter:cp_texture_topology_t.textureType(self:));
cp_layer_renderer_properties_t _Nullable cp_layer_renderer_properties_create_using_configuration(cp_layer_renderer_configuration_t c,
    NSError *_Nullable *_Nullable error) CF_REFINED_FOR_SWIFT __attribute__((ns_returns_retained)) __attribute__((swift_error(none)));
size_t cp_layer_renderer_properties_get_texture_topology_count(cp_layer_renderer_properties_t p) CF_REFINED_FOR_SWIFT;
cp_texture_topology_t cp_layer_renderer_properties_get_texture_topology(cp_layer_renderer_properties_t p, size_t i) CF_REFINED_FOR_SWIFT;
size_t cp_layer_renderer_properties_get_view_count(cp_layer_renderer_properties_t p) CF_REFINED_FOR_SWIFT;
cp_tracking_area_render_value cp_layer_renderer_properties_get_tracking_areas_max_value(cp_layer_renderer_properties_t p) CF_REFINED_FOR_SWIFT;

/* ---------------------------------------------------------------- layer renderer */
cp_layer_renderer_configuration_t cp_layer_renderer_get_configuration(cp_layer_renderer_t l) CF_REFINED_FOR_SWIFT;
cp_layer_renderer_properties_t cp_layer_renderer_get_properties(cp_layer_renderer_t l) CF_REFINED_FOR_SWIFT;
id<MTLDevice> _Nullable cp_layer_renderer_get_device(cp_layer_renderer_t l) CF_SWIFT_NAME(getter:CP_OBJECT_cp_layer_renderer.device(self:));
cp_layer_renderer_state cp_layer_renderer_get_state(cp_layer_renderer_t l) CF_SWIFT_NAME(getter:CP_OBJECT_cp_layer_renderer.state(self:));
void cp_layer_renderer_wait_until_running(cp_layer_renderer_t l) CF_SWIFT_NAME(CP_OBJECT_cp_layer_renderer.waitUntilRunning(self:));
cp_frame_t cp_layer_renderer_query_next_frame(cp_layer_renderer_t l) CF_REFINED_FOR_SWIFT;
int cp_layer_renderer_get_minimum_frame_repeat_count(cp_layer_renderer_t l) CF_SWIFT_NAME(getter:CP_OBJECT_cp_layer_renderer.minimumFrameRepeatCount(self:));
void cp_layer_renderer_set_minimum_frame_repeat_count(cp_layer_renderer_t l, int n) CF_SWIFT_NAME(setter:CP_OBJECT_cp_layer_renderer.minimumFrameRepeatCount(self:frame_repeat_count:));
cp_render_quality_t cp_layer_renderer_get_render_quality(cp_layer_renderer_t l) CF_SWIFT_NAME(getter:CP_OBJECT_cp_layer_renderer.renderQuality(self:));
void cp_layer_renderer_set_render_quality(cp_layer_renderer_t l, cp_render_quality_t q) CF_SWIFT_NAME(setter:CP_OBJECT_cp_layer_renderer.renderQuality(self:renderQuality:));

/* ---------------------------------------------------------------- frame e tempo do frame */
cp_layer_frame_index_t cp_frame_get_frame_index(cp_frame_t f) CF_SWIFT_NAME(getter:cp_frame_t.frameIndex(self:));
cp_frame_timing_t cp_frame_predict_timing(cp_frame_t f) CF_REFINED_FOR_SWIFT;
cp_drawable_t cp_frame_query_drawable(cp_frame_t f) CF_REFINED_FOR_SWIFT;
cp_drawable_array_t cp_frame_query_drawables(cp_frame_t f) CF_REFINED_FOR_SWIFT;
void cp_frame_start_update(cp_frame_t f) CF_SWIFT_NAME(cp_frame_t.startUpdate(self:));
void cp_frame_end_update(cp_frame_t f) CF_SWIFT_NAME(cp_frame_t.endUpdate(self:));
void cp_frame_start_submission(cp_frame_t f) CF_SWIFT_NAME(cp_frame_t.startSubmission(self:));
void cp_frame_end_submission(cp_frame_t f) CF_SWIFT_NAME(cp_frame_t.endSubmission(self:));
simd_float4x4 cp_frame_monocular_frustum_matrix_for_drawable_target(cp_frame_t f, cp_drawable_target t, cp_axis_direction_convention c,
    size_t vi, simd_float4 mais, simd_float2 faixa) CF_REFINED_FOR_SWIFT;
simd_float4x4 cp_frame_binocular_frustum_matrix_for_drawable_target(cp_frame_t f, cp_drawable_target t, cp_axis_direction_convention c,
    simd_float4 mais, simd_float2 faixa) CF_REFINED_FOR_SWIFT;
size_t cp_frame_get_drawable_target_view_count(cp_frame_t f, cp_drawable_target t) CF_SWIFT_NAME(cp_frame_t.drawableTargetViewCount(self:target:));
simd_float4x4 cp_frame_monocular_frustum_matrix(cp_frame_t f, cp_axis_direction_convention c, size_t vi, simd_float4 mais, simd_float2 faixa) CF_REFINED_FOR_SWIFT;
simd_float4x4 cp_frame_binocular_frustum_matrix(cp_frame_t f, cp_axis_direction_convention c, simd_float4 mais, simd_float2 faixa) CF_REFINED_FOR_SWIFT;
cp_time_t cp_frame_timing_get_optimal_input_time(cp_frame_timing_t t) CF_REFINED_FOR_SWIFT;
cp_time_t cp_frame_timing_get_rendering_deadline(cp_frame_timing_t t) CF_REFINED_FOR_SWIFT;
cp_time_t cp_frame_timing_get_presentation_time(cp_frame_timing_t t) CF_REFINED_FOR_SWIFT;
cp_time_t cp_frame_timing_get_trackable_anchor_time(cp_frame_timing_t t) CF_REFINED_FOR_SWIFT;

/* ---------------------------------------------------------------- drawable, vistas e áreas de rastreamento */
size_t cp_drawable_get_texture_count(cp_drawable_t d) CF_REFINED_FOR_SWIFT;
size_t cp_drawable_get_tracking_areas_texture_count(cp_drawable_t d) CF_REFINED_FOR_SWIFT;
id<MTLTexture> cp_drawable_get_depth_texture(cp_drawable_t d, size_t i) CF_REFINED_FOR_SWIFT;
id<MTLTexture> cp_drawable_get_color_texture(cp_drawable_t d, size_t i) CF_REFINED_FOR_SWIFT;
id<MTLTexture> cp_drawable_get_tracking_areas_texture(cp_drawable_t d, size_t i) CF_REFINED_FOR_SWIFT;
cp_tracking_area_t cp_drawable_add_tracking_area(cp_drawable_t d, cp_tracking_area_identifier ident) CF_REFINED_FOR_SWIFT;
size_t cp_drawable_get_rasterization_rate_map_count(cp_drawable_t d) CF_REFINED_FOR_SWIFT;
id<MTLRasterizationRateMap> cp_drawable_get_rasterization_rate_map(cp_drawable_t d, size_t i) CF_REFINED_FOR_SWIFT;
id<MTLRasterizationRateMap> cp_drawable_get_flipped_rasterization_rate_map(cp_drawable_t d, size_t i) CF_REFINED_FOR_SWIFT;
size_t cp_drawable_get_view_count(cp_drawable_t d) CF_REFINED_FOR_SWIFT;
cp_view_t cp_drawable_get_view(cp_drawable_t d, size_t i) CF_REFINED_FOR_SWIFT;
simd_float2 cp_drawable_get_depth_range(cp_drawable_t d) CF_SWIFT_NAME(getter:cp_drawable_t.depthRange(self:));
void cp_drawable_set_depth_range(cp_drawable_t d, simd_float2 r) CF_SWIFT_NAME(setter:cp_drawable_t.depthRange(self:depthRange:));
cp_drawable_state cp_drawable_get_state(cp_drawable_t d) CF_SWIFT_NAME(getter:cp_drawable_t.state(self:));
cp_drawable_target cp_drawable_get_target(cp_drawable_t d) CF_SWIFT_NAME(getter:cp_drawable_t.target(self:));
cp_compositor_frame_index_t cp_drawable_get_presentation_frame_index(cp_drawable_t d) CF_SWIFT_NAME(getter:cp_drawable_t.presentationFrameIndex(self:));
cp_frame_timing_t cp_drawable_get_frame_timing(cp_drawable_t d) CF_SWIFT_NAME(getter:cp_drawable_t.frameTiming(self:));
simd_float4x4 cp_drawable_compute_projection(cp_drawable_t d, cp_axis_direction_convention c, size_t vi) CF_REFINED_FOR_SWIFT;
bool cp_drawable_is_content_capture_protected(cp_drawable_t d) CF_SWIFT_NAME(getter:cp_drawable_t.isContentCaptureProtected(self:));
cp_drawable_t cp_drawable_array_get_drawable(cp_drawable_array_t a, size_t i) CF_REFINED_FOR_SWIFT;
size_t cp_drawable_array_get_count(cp_drawable_array_t a) CF_REFINED_FOR_SWIFT;
void *_Nullable mos_cp_drawable_get_anchor_box(cp_drawable_t d) CF_REFINED_FOR_SWIFT;
void mos_cp_drawable_set_anchor_box(cp_drawable_t d, void *_Nullable caixa, void (*_Nullable solta)(void *_Nonnull)) CF_REFINED_FOR_SWIFT;

size_t cp_view_texture_map_get_texture_index(cp_view_texture_map_t m) CF_SWIFT_NAME(getter:cp_view_texture_map_t.textureIndex(self:));
size_t cp_view_texture_map_get_slice_index(cp_view_texture_map_t m) CF_SWIFT_NAME(getter:cp_view_texture_map_t.sliceIndex(self:));
cp_view_texture_map_t cp_view_get_view_texture_map(cp_view_t v) CF_SWIFT_NAME(getter:cp_view_t.textureMap(self:));
simd_float4x4 cp_view_get_transform(cp_view_t v) CF_SWIFT_NAME(getter:cp_view_t.transform(self:));

cp_tracking_area_render_value cp_tracking_area_get_render_value(cp_tracking_area_t t) CF_SWIFT_NAME(getter:cp_tracking_area_t.renderValue(self:));
cp_tracking_area_identifier cp_tracking_area_get_identifier(cp_tracking_area_t t) CF_SWIFT_NAME(getter:cp_tracking_area_t.identifier(self:));
cp_hover_effect_t cp_tracking_area_add_automatic_hover_effect(cp_tracking_area_t t) CF_REFINED_FOR_SWIFT;

/* ---------------------------------------------------------------- relógio do compositor (mOS) */
uint64_t mos_cp_compositor_now(void) CF_REFINED_FOR_SWIFT;
uint64_t mos_cp_compositor_resolution(void) CF_REFINED_FOR_SWIFT;
uint64_t mos_cp_mach_now(void) CF_REFINED_FOR_SWIFT;
/* objetos novos com os valores padrão (para a ponte Swift quando o ObjC passa nil) */
cp_layer_renderer_capabilities_t mos_cp_layer_renderer_capabilities_create(void) CF_REFINED_FOR_SWIFT __attribute__((ns_returns_retained));
cp_layer_renderer_configuration_t mos_cp_layer_renderer_configuration_create(void) CF_REFINED_FOR_SWIFT __attribute__((ns_returns_retained));

NS_ASSUME_NONNULL_END
