// mOS — overlay Swift do CompositorServices (onda 14): a API do .swiftinterface do SDK sobre as funções cp_* do
// libSystem (userland/libsystem/compositor_onda14.c). Capabilities, Configuration e Properties são structs que guardam
// o objeto CP_OBJECT_* e fazem a ponte com ele, como no macOS; o relógio do compositor, os tempos do frame, as
// projeções e as áreas de rastreamento leem o estado do renderer. No Mac o renderer só existe com um Vision Pro
// pareado; o mOS não tem esse dispositivo, então o renderer fica invalidado e queryNextFrame() devolve nil.
@_exported import CompositorServices
import Foundation
import Metal
import simd
import ARKit

// ---------------------------------------------------------------- erros de configuração

public enum LayerRendererConfigurationError: Int, LocalizedError {
    case missingConfiguration = -20
    case unsupportedColorFormat = -4
    case unsupportedColorUsage = -5
    case unsupportedDepthFormat = -7
    case unsupportedDepthUsage = -8
    case variableRasterizationRateIsNotSupported = -16
    case temporalAntiAliasingNotSupported = -17
    case notEnoughFramesRequested = -10
    case tooManyFramesRequested = -11
    case unsupportedForwardDepthRange = -101
    case layoutNotSupported = -6
    case unsupportedNearPlaneDistance = -104
    case unsupportedTrackingAreasFormat = -21
    case unsupportedTrackingAreasUsage = -22
    case unsupportedDrawableRenderContextStencilFormat = -23
    case unsupportedRenderQuality = -18

    public var description: String {
        switch self {
        case .missingConfiguration: return "missingConfiguration"
        case .unsupportedColorFormat: return "unsupportedColorFormat"
        case .unsupportedColorUsage: return "unsupportedColorUsage"
        case .unsupportedDepthFormat: return "unsupportedDepthFormat"
        case .unsupportedDepthUsage: return "unsupportedDepthUsage"
        case .variableRasterizationRateIsNotSupported: return "variableRasterizationRateIsNotSupported"
        case .temporalAntiAliasingNotSupported: return "temporalAntiAliasingNotSupported"
        case .notEnoughFramesRequested: return "notEnoughFramesRequested"
        case .tooManyFramesRequested: return "tooManyFramesRequested"
        case .unsupportedForwardDepthRange: return "unsupportedForwardDepthRange"
        case .layoutNotSupported: return "layoutNotSupported"
        case .unsupportedNearPlaneDistance: return "unsupportedNearPlaneDistance"
        case .unsupportedTrackingAreasFormat: return "unsupportedTrackingAreasFormat"
        case .unsupportedTrackingAreasUsage: return "unsupportedTrackingAreasUsage"
        case .unsupportedDrawableRenderContextStencilFormat: return "unsupportedDrawableRenderContextStencilFormat"
        case .unsupportedRenderQuality: return "unsupportedRenderQuality"
        }
    }
}

// ---------------------------------------------------------------- capacidades

extension LayerRenderer {
    public struct Capabilities {
        internal let _objeto: __CP_OBJECT_cp_layer_renderer_capabilities
        internal init(_objeto: __CP_OBJECT_cp_layer_renderer_capabilities) { self._objeto = _objeto }
    }
}

extension LayerRenderer.Capabilities {
    public struct SupportedColorFormatsOptions: OptionSet {
        public let rawValue: UInt32
        public init(rawValue: UInt32) { self.rawValue = rawValue }
        public static let progressiveImmersionEnabled = SupportedColorFormatsOptions(rawValue: 1 << 0)
    }
    public struct SupportedLayoutsOptions: OptionSet {
        public let rawValue: UInt32
        public init(rawValue: UInt32) { self.rawValue = rawValue }
        public static let foveationEnabled = SupportedLayoutsOptions(rawValue: 1 << 0)
        public static let progressiveImmersionEnabled = SupportedLayoutsOptions(rawValue: 1 << 1)
    }

    public func supportedColorFormats(options: SupportedColorFormatsOptions) -> [MTLPixelFormat] {
        let o = __cp_supported_color_formats_options(rawValue: options.rawValue)
        let n = __cp_layer_renderer_capabilities_supported_color_formats_count_with_options(_objeto, o)
        return (0..<n).map { __cp_layer_renderer_capabilities_supported_color_format_with_options(_objeto, o, $0) }
    }
    @available(macOS, unavailable)
    public var supportedColorFormats: [MTLPixelFormat] { supportedColorFormats(options: []) }
    public var supportedDepthFormats: [MTLPixelFormat] {
        let n = __cp_layer_renderer_capabilities_supported_depth_formats_count(_objeto)
        return (0..<n).map { __cp_layer_renderer_capabilities_supported_depth_format(_objeto, $0) }
    }
    public var supportedTrackingAreasFormats: [MTLPixelFormat] {
        let n = __cp_layer_renderer_capabilities_supported_tracking_areas_formats_count(_objeto)
        return (0..<n).map { __cp_layer_renderer_capabilities_supported_tracking_areas_format(_objeto, $0) }
    }
    public func supportedLayouts(options: SupportedLayoutsOptions) -> [LayerRenderer.Layout] {
        let o = __cp_supported_layouts_options(rawValue: options.rawValue)
        let n = __cp_layer_renderer_capabilities_supported_layouts_count(_objeto, o)
        return (0..<n).map { __cp_layer_renderer_capabilities_supported_layout(_objeto, o, $0) }
    }
    public var supportsFoveation: Bool { __cp_layer_renderer_capabilities_supports_foveation(_objeto) }
    public var supportedMinimumNearPlaneDistance: Float {
        __cp_layer_renderer_capabilities_supported_minimum_near_plane_distance(_objeto)
    }
    public var drawableRenderContextSupportedStencilFormats: [MTLPixelFormat] {
        let n = __cp_layer_renderer_capabilities_drawable_render_context_supported_stencil_formats_count(_objeto)
        return (0..<n).map { __cp_layer_renderer_capabilities_drawable_render_context_supported_stencil_format(_objeto, $0) }
    }
    public var defaultRenderQuality: LayerRenderer.RenderQuality {
        __cp_layer_renderer_capabilities_get_default_render_quality(_objeto)
    }
}

extension LayerRenderer.Capabilities: _ObjectiveCBridgeable {
    public typealias _ObjectiveCType = __CP_OBJECT_cp_layer_renderer_capabilities
    public func _bridgeToObjectiveC() -> _ObjectiveCType { _objeto }
    public static func _forceBridgeFromObjectiveC(_ source: _ObjectiveCType, result: inout LayerRenderer.Capabilities?) {
        result = LayerRenderer.Capabilities(_objeto: source)
    }
    public static func _conditionallyBridgeFromObjectiveC(_ source: _ObjectiveCType, result: inout LayerRenderer.Capabilities?) -> Bool {
        result = LayerRenderer.Capabilities(_objeto: source)
        return true
    }
    public static func _unconditionallyBridgeFromObjectiveC(_ source: _ObjectiveCType?) -> LayerRenderer.Capabilities {
        LayerRenderer.Capabilities(_objeto: source ?? __mos_cp_layer_renderer_capabilities_create())
    }
}

// ---------------------------------------------------------------- configuração

extension LayerRenderer {
    public struct Configuration {
        internal let _objeto: __CP_OBJECT_cp_layer_renderer_configuration
        internal init(_objeto: __CP_OBJECT_cp_layer_renderer_configuration) { self._objeto = _objeto }
    }
}

extension LayerRenderer.Configuration {
    public var colorFormat: MTLPixelFormat {
        get { __cp_layer_renderer_configuration_get_color_format(_objeto) }
        set { __cp_layer_renderer_configuration_set_color_format(_objeto, newValue) }
    }
    public var colorUsage: MTLTextureUsage {
        get { __cp_layer_renderer_configuration_get_color_usage(_objeto) }
        set { __cp_layer_renderer_configuration_set_color_usage(_objeto, newValue) }
    }
    public var depthFormat: MTLPixelFormat {
        get { __cp_layer_renderer_configuration_get_depth_format(_objeto) }
        set { __cp_layer_renderer_configuration_set_depth_format(_objeto, newValue) }
    }
    public var depthUsage: MTLTextureUsage {
        get { __cp_layer_renderer_configuration_get_depth_usage(_objeto) }
        set { __cp_layer_renderer_configuration_set_depth_usage(_objeto, newValue) }
    }
    public var trackingAreasFormat: MTLPixelFormat {
        get { __cp_layer_renderer_configuration_get_tracking_areas_format(_objeto) }
        set { __cp_layer_renderer_configuration_set_tracking_areas_format(_objeto, newValue) }
    }
    public var trackingAreasUsage: MTLTextureUsage {
        get { __cp_layer_renderer_configuration_get_tracking_areas_usage(_objeto) }
        set { __cp_layer_renderer_configuration_set_tracking_areas_usage(_objeto, newValue) }
    }
    public var isFoveationEnabled: Bool {
        get { __cp_layer_renderer_configuration_get_foveation_enabled(_objeto) }
        set { __cp_layer_renderer_configuration_set_foveation_enabled(_objeto, newValue) }
    }
    public var generateFlippedRasterizationRateMaps: Bool {
        get { __cp_layer_renderer_configuration_get_generate_flipped_rasterization_rate_maps(_objeto) }
        set { __cp_layer_renderer_configuration_set_generate_flipped_rasterization_rate_maps(_objeto, newValue) }
    }
    public var layout: LayerRenderer.Layout {
        get { __cp_layer_renderer_configuration_get_layout(_objeto) }
        set { __cp_layer_renderer_configuration_set_layout(_objeto, newValue) }
    }
    /// faixa de profundidade em reverse-Z: x = plano distante, y = plano próximo, em metros
    public var defaultDepthRange: SIMD2<Float> {
        get { __cp_layer_renderer_configuration_get_default_depth_range(_objeto) }
        set { __cp_layer_renderer_configuration_set_default_depth_range(_objeto, newValue) }
    }
    public var maxRenderQuality: LayerRenderer.RenderQuality {
        get { __cp_layer_renderer_configuration_get_max_render_quality(_objeto) }
        set { __cp_layer_renderer_configuration_set_max_render_quality(_objeto, newValue) }
    }
    public var drawableRenderContextStencilFormat: MTLPixelFormat {
        get { __cp_layer_renderer_configuration_get_drawable_render_context_stencil_format(_objeto) }
        set { __cp_layer_renderer_configuration_set_drawable_render_context_stencil_format(_objeto, newValue) }
    }
    public var drawableRenderContextRasterSampleCount: Int {
        get { Int(__cp_layer_renderer_configuration_get_drawable_render_context_raster_sample_count(_objeto)) }
        set { __cp_layer_renderer_configuration_set_drawable_render_context_raster_sample_count(_objeto, Int32(clamping: newValue)) }
    }
    public var supportsMTL4: Bool {
        get { __cp_layer_renderer_configuration_get_supports_mtl4(_objeto) }
        set { __cp_layer_renderer_configuration_set_supports_mtl4(_objeto, newValue) }
    }
}

extension LayerRenderer.Configuration: _ObjectiveCBridgeable {
    public typealias _ObjectiveCType = __CP_OBJECT_cp_layer_renderer_configuration
    public func _bridgeToObjectiveC() -> _ObjectiveCType { _objeto }
    public static func _forceBridgeFromObjectiveC(_ source: _ObjectiveCType, result: inout LayerRenderer.Configuration?) {
        result = LayerRenderer.Configuration(_objeto: source)
    }
    public static func _conditionallyBridgeFromObjectiveC(_ source: _ObjectiveCType, result: inout LayerRenderer.Configuration?) -> Bool {
        result = LayerRenderer.Configuration(_objeto: source)
        return true
    }
    public static func _unconditionallyBridgeFromObjectiveC(_ source: _ObjectiveCType?) -> LayerRenderer.Configuration {
        LayerRenderer.Configuration(_objeto: source ?? __mos_cp_layer_renderer_configuration_create())
    }
}

// ---------------------------------------------------------------- propriedades

extension LayerRenderer {
    public struct Properties {
        internal let _objeto: __CP_OBJECT_cp_layer_renderer_properties
        internal init(_objeto: __CP_OBJECT_cp_layer_renderer_properties) { self._objeto = _objeto }
    }
}

extension LayerRenderer.Properties {
    /// as propriedades que um renderer com esta configuração teria; a configuração inválida lança o erro do macOS
    public init(configuration: LayerRenderer.Configuration) throws {
        var erro: NSError?
        guard let p = __cp_layer_renderer_properties_create_using_configuration(configuration._objeto, &erro) else {
            if let e = erro, let c = LayerRendererConfigurationError(rawValue: e.code) { throw c }
            throw erro ?? (LayerRendererConfigurationError.missingConfiguration as NSError)
        }
        self.init(_objeto: p)
    }
    public var textureTopologies: [TextureTopology] {
        let n = __cp_layer_renderer_properties_get_texture_topology_count(_objeto)
        return (0..<n).map { __cp_layer_renderer_properties_get_texture_topology(_objeto, $0) }
    }
    public var viewCount: Int { __cp_layer_renderer_properties_get_view_count(_objeto) }
    public var trackingAreasMaxValue: LayerRenderer.Drawable.TrackingArea.RenderValue {
        __cp_layer_renderer_properties_get_tracking_areas_max_value(_objeto)
    }
}

extension LayerRenderer.Properties: _ObjectiveCBridgeable {
    public typealias _ObjectiveCType = __CP_OBJECT_cp_layer_renderer_properties
    public func _bridgeToObjectiveC() -> _ObjectiveCType { _objeto }
    public static func _forceBridgeFromObjectiveC(_ source: _ObjectiveCType, result: inout LayerRenderer.Properties?) {
        result = LayerRenderer.Properties(_objeto: source)
    }
    public static func _conditionallyBridgeFromObjectiveC(_ source: _ObjectiveCType, result: inout LayerRenderer.Properties?) -> Bool {
        result = LayerRenderer.Properties(_objeto: source)
        return true
    }
    public static func _unconditionallyBridgeFromObjectiveC(_ source: _ObjectiveCType?) -> LayerRenderer.Properties {
        if let s = source { return LayerRenderer.Properties(_objeto: s) }
        // sem objeto: as propriedades da configuração padrão (que é sempre válida)
        return try! LayerRenderer.Properties(configuration: LayerRenderer.Configuration(_objeto: __mos_cp_layer_renderer_configuration_create()))
    }
}

// ---------------------------------------------------------------- renderer

extension LayerRenderer {
    public var properties: LayerRenderer.Properties { Properties(_objeto: __cp_layer_renderer_get_properties(self)) }
    public var configuration: LayerRenderer.Configuration { Configuration(_objeto: __cp_layer_renderer_get_configuration(self)) }
    /// o próximo frame, ou nil quando o renderer não está rodando (no mOS, sem dispositivo, sempre)
    public func queryNextFrame() -> LayerRenderer.Frame? {
        let f = __cp_layer_renderer_query_next_frame(self)
        return f.__opaque_pointer == nil ? nil : f
    }
}
