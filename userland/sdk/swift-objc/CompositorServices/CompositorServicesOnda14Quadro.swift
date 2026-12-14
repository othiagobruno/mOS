// mOS — overlay Swift do CompositorServices (onda 14): relógio do compositor, frame, tempos do frame, drawable e
// áreas de rastreamento, sobre as funções cp_* do libSystem (userland/libsystem/compositor_onda14.c).
import Foundation
import Metal
import simd
import ARKit

// ---------------------------------------------------------------- relógio do compositor

extension LayerRenderer {
    /// o relógio da linha do tempo do compositor (tempo absoluto do Mach); sem sessão aberta ele fica parado em 0,
    /// como no macOS sem dispositivo pareado
    public struct Clock {
        public init() {}
        public struct Instant: Codable {
            internal var absoluteDuration: Duration
            internal init(absoluteDuration: Duration) { self.absoluteDuration = absoluteDuration }
            internal init(_ t: __cp_time_t) { self.absoluteDuration = .nanoseconds(Int64(clamping: t.cp_mach_abs_time)) }
            public static let epoch = Instant(absoluteDuration: .zero)
            private enum CodingKeys: String, CodingKey { case absoluteDuration }
            public func encode(to encoder: any Encoder) throws {
                var c = encoder.container(keyedBy: CodingKeys.self)
                try c.encode(absoluteDuration, forKey: .absoluteDuration)
            }
            public init(from decoder: any Decoder) throws {
                let c = try decoder.container(keyedBy: CodingKeys.self)
                absoluteDuration = try c.decode(Duration.self, forKey: .absoluteDuration)
            }
            /// o instante em ticks do Mach (timebase 1/1 no mOS); antes da época vale 0
            internal var _ticks: UInt64 {
                let (s, a) = absoluteDuration.components
                if s < 0 { return 0 }
                return UInt64(s) &* 1_000_000_000 &+ UInt64(a / 1_000_000_000)
            }
        }
    }
}

extension LayerRenderer.Clock: Clock {
    public var now: Instant { Instant(absoluteDuration: .nanoseconds(Int64(clamping: __mos_cp_compositor_now()))) }
    public var minimumResolution: Duration { .nanoseconds(Int64(clamping: __mos_cp_compositor_resolution())) }
    /// dorme até o tempo absoluto do Mach do instante (que já passou quando a linha do tempo está parada)
    public func sleep(until deadline: Instant, tolerance: Duration?) async throws {
        let alvo = deadline._ticks
        while true {
            try Task.checkCancellation()
            let agora = __mos_cp_mach_now()
            if agora >= alvo { return }
            try await Task.sleep(nanoseconds: min(alvo - agora, 50_000_000))
        }
    }
    @available(*, noasync)
    public func wait(until deadline: Instant, tolerance: Duration? = nil) {
        __cp_time_wait_until(__cp_time_t(cp_mach_abs_time: deadline._ticks))
    }
}

extension LayerRenderer.Clock.Instant: InstantProtocol {
    public func advanced(by duration: Duration) -> LayerRenderer.Clock.Instant {
        LayerRenderer.Clock.Instant(absoluteDuration: absoluteDuration + duration)
    }
    public func duration(to other: LayerRenderer.Clock.Instant) -> Duration { other.absoluteDuration - absoluteDuration }
    public static func < (lhs: LayerRenderer.Clock.Instant, rhs: LayerRenderer.Clock.Instant) -> Bool { lhs.absoluteDuration < rhs.absoluteDuration }
    public static func <= (lhs: LayerRenderer.Clock.Instant, rhs: LayerRenderer.Clock.Instant) -> Bool { lhs.absoluteDuration <= rhs.absoluteDuration }
    public static func >= (lhs: LayerRenderer.Clock.Instant, rhs: LayerRenderer.Clock.Instant) -> Bool { lhs.absoluteDuration >= rhs.absoluteDuration }
    public static func > (lhs: LayerRenderer.Clock.Instant, rhs: LayerRenderer.Clock.Instant) -> Bool { lhs.absoluteDuration > rhs.absoluteDuration }
    public static func == (a: LayerRenderer.Clock.Instant, b: LayerRenderer.Clock.Instant) -> Bool { a.absoluteDuration == b.absoluteDuration }
    public func hash(into hasher: inout Hasher) { hasher.combine(absoluteDuration) }
}

// ---------------------------------------------------------------- frame

extension LayerRenderer.Frame {
    /// a previsão de tempo do frame; nil depois que o drawable foi pedido
    public func predictTiming() -> LayerRenderer.Frame.Timing? {
        let t = __cp_frame_predict_timing(self)
        return t.__opaque_pointer == nil ? nil : t
    }
    @available(macOS, unavailable)
    public func queryDrawable() -> LayerRenderer.Drawable? {
        let d = __cp_frame_query_drawable(self)
        return d.__opaque_pointer == nil ? nil : d
    }
    public func queryDrawables() -> [LayerRenderer.Drawable] {
        let a = __cp_frame_query_drawables(self)
        return (0..<__cp_drawable_array_get_count(a)).map { __cp_drawable_array_get_drawable(a, $0) }
    }
    public func monocularFrustumMatrixForDrawableTarget(drawableTarget: LayerRenderer.Drawable.Target,
                                                        convention: AxisDirectionConvention = .rightUpBack, viewIndex: Int,
                                                        increaseTangents: SIMD4<Float>, depthRange: SIMD2<Float>) -> matrix_float4x4 {
        __cp_frame_monocular_frustum_matrix_for_drawable_target(self, drawableTarget, convention, viewIndex, increaseTangents, depthRange)
    }
    public func binocularFrustumMatrixForDrawableTarget(drawableTarget: LayerRenderer.Drawable.Target,
                                                        convention: AxisDirectionConvention = .rightUpBack,
                                                        increaseTangents: SIMD4<Float>, depthRange: SIMD2<Float>) -> matrix_float4x4 {
        __cp_frame_binocular_frustum_matrix_for_drawable_target(self, drawableTarget, convention, increaseTangents, depthRange)
    }
    public func monocularFrustumMatrix(convention: AxisDirectionConvention = .rightUpBack, viewIndex: Int,
                                       increaseTangents: SIMD4<Float>, depthRange: SIMD2<Float>) -> matrix_float4x4 {
        __cp_frame_monocular_frustum_matrix(self, convention, viewIndex, increaseTangents, depthRange)
    }
    public func binocularFrustumMatrix(convention: AxisDirectionConvention = .rightUpBack,
                                       increaseTangents: SIMD4<Float>, depthRange: SIMD2<Float>) -> matrix_float4x4 {
        __cp_frame_binocular_frustum_matrix(self, convention, increaseTangents, depthRange)
    }
}

extension LayerRenderer.Frame.Timing {
    public var optimalInputTime: LayerRenderer.Clock.Instant { .init(__cp_frame_timing_get_optimal_input_time(self)) }
    public var renderingDeadline: LayerRenderer.Clock.Instant { .init(__cp_frame_timing_get_rendering_deadline(self)) }
    public var presentationTime: LayerRenderer.Clock.Instant { .init(__cp_frame_timing_get_presentation_time(self)) }
    public var trackableAnchorTime: LayerRenderer.Clock.Instant { .init(__cp_frame_timing_get_trackable_anchor_time(self)) }
}

// ---------------------------------------------------------------- drawable

/// a caixa que leva o DeviceAnchor (struct Swift) para o drawable do libSystem
private final class _CPCaixaAncora {
    let ancora: DeviceAnchor
    init(_ a: DeviceAnchor) { ancora = a }
}

extension LayerRenderer.Drawable {
    public var colorTextures: [any MTLTexture] {
        (0..<__cp_drawable_get_texture_count(self)).map { __cp_drawable_get_color_texture(self, $0) }
    }
    public var depthTextures: [any MTLTexture] {
        (0..<__cp_drawable_get_texture_count(self)).map { __cp_drawable_get_depth_texture(self, $0) }
    }
    public var trackingAreasTextures: [any MTLTexture] {
        (0..<__cp_drawable_get_tracking_areas_texture_count(self)).map { __cp_drawable_get_tracking_areas_texture(self, $0) }
    }
    public var rasterizationRateMaps: [any MTLRasterizationRateMap] {
        (0..<__cp_drawable_get_rasterization_rate_map_count(self)).map { __cp_drawable_get_rasterization_rate_map(self, $0) }
    }
    public var flippedRasterizationRateMaps: [any MTLRasterizationRateMap] {
        (0..<__cp_drawable_get_rasterization_rate_map_count(self)).map { __cp_drawable_get_flipped_rasterization_rate_map(self, $0) }
    }
    public var views: [LayerRenderer.Drawable.View] {
        (0..<__cp_drawable_get_view_count(self)).map { __cp_drawable_get_view(self, $0) }
    }
    /// a pose do dispositivo usada para apresentar este drawable
    public var deviceAnchor: DeviceAnchor? {
        get {
            guard let p = __mos_cp_drawable_get_anchor_box(self) else { return nil }
            return Unmanaged<_CPCaixaAncora>.fromOpaque(p).takeUnretainedValue().ancora
        }
        nonmutating set {
            guard let a = newValue else { __mos_cp_drawable_set_anchor_box(self, nil, nil); return }
            let p = Unmanaged.passRetained(_CPCaixaAncora(a)).toOpaque()
            __mos_cp_drawable_set_anchor_box(self, p) { Unmanaged<AnyObject>.fromOpaque($0).release() }
        }
    }
    /// a projeção em perspectiva (reverse-Z) da vista, com a faixa de profundidade do drawable
    public func computeProjection(convention: AxisDirectionConvention = .rightUpBack, viewIndex: Int) -> matrix_float4x4 {
        __cp_drawable_compute_projection(self, convention, viewIndex)
    }
}

// ---------------------------------------------------------------- áreas de rastreamento

extension LayerRenderer.Drawable.TrackingArea {
    public struct HoverEffect {
        internal init() {}
        public static let automatic = HoverEffect()
    }
    /// o efeito de foco automático do sistema sobre a área (o único efeito que o CompositorServices oferece)
    public func addHoverEffect(_ effect: LayerRenderer.Drawable.TrackingArea.HoverEffect) {
        _ = __cp_tracking_area_add_automatic_hover_effect(self)
    }
}

// (propriedade computada: numa extensão de tipo importado, só ela emite o descritor de propriedade do SDK)
extension LayerRenderer.Drawable.TrackingArea.RenderValue {
    public static var invalid: LayerRenderer.Drawable.TrackingArea.RenderValue { .init(rawValue: 0) }
}

extension LayerRenderer.Drawable.TrackingArea.Identifier {
    public static var invalid: LayerRenderer.Drawable.TrackingArea.Identifier { .init(rawValue: 0) }
}
