// mOS — lote 17 do SwiftUI: Color.ResolvedHDR (macOS 26), com as assinaturas e o layout @frozen do
// x86_64-apple-macos.swiftinterface do SwiftUICore (base: Color.Resolved, depois _headroom: Float, NaN = sem
// headroom). O mOS não tem tela HDR: a cor desenha pela base, e o headroom fica guardado para quem o ler.
public import Foundation

@available(macOS 26.0, *)
extension Color {
    @frozen public struct ResolvedHDR: Hashable, Sendable {
        @usableFromInline var base: Color.Resolved
        @usableFromInline var _headroom: Float

        public init(_ color: Color.Resolved, headroom: Float? = nil) {
            base = color
            _headroom = headroom ?? .nan
        }
        public var linearRed: Float { get { base.linearRed } set { base.linearRed = newValue } }
        public var linearGreen: Float { get { base.linearGreen } set { base.linearGreen = newValue } }
        public var linearBlue: Float { get { base.linearBlue } set { base.linearBlue = newValue } }
        public var red: Float { get { base.red } set { base.red = newValue } }
        public var green: Float { get { base.green } set { base.green = newValue } }
        public var blue: Float { get { base.blue } set { base.blue = newValue } }
        public var opacity: Float { get { base.opacity } set { base.opacity = newValue } }
        public var headroom: Float? {
            get { _headroom == _headroom ? _headroom : nil }
            set { _headroom = newValue ?? .nan }
        }
        public static func == (lhs: ResolvedHDR, rhs: ResolvedHDR) -> Bool {
            lhs.base == rhs.base && (lhs._headroom == rhs._headroom || (lhs._headroom.isNaN && rhs._headroom.isNaN))
        }
        public func hash(into hasher: inout Hasher) {
            hasher.combine(base)
            hasher.combine(_headroom.isNaN ? Float.infinity : _headroom)
        }
    }

    public init(_ resolved: Color.ResolvedHDR) { self.init(resolved.base) }

    public init<T>(_ color: T) where T: Hashable, T: ShapeStyle, T.Resolved == Color.ResolvedHDR {
        self.init(_MOSCorHDR(base: color))
    }

    public func resolveHDR(in environment: EnvironmentValues) -> Color.ResolvedHDR {
        ResolvedHDR(resolve(in: environment))
    }
}

/// Um estilo que resolve para ResolvedHDR, visto como estilo que resolve para Color.Resolved (a base).
private struct _MOSCorHDR<P>: ShapeStyle, Hashable where P: Hashable, P: ShapeStyle, P.Resolved == Color.ResolvedHDR {
    let base: P
    func resolve(in environment: EnvironmentValues) -> Color.Resolved { base.resolve(in: environment).base }
}

@available(macOS 26.0, *)
extension Color.ResolvedHDR: ShapeStyle {
    public static func _apply(to type: inout _ShapeStyle_ShapeType) { Color.Resolved._apply(to: &type) }
    public func _apply(to shape: inout _ShapeStyle_Shape) { base._apply(to: &shape) }
    public typealias Resolved = Never
}

@available(macOS 26.0, *)
extension Color.ResolvedHDR: Animatable {
    public typealias AnimatableData = Color.ResolvedHDR._Animatable
    public var animatableData: AnimatableData {
        get { _Animatable(r: linearRed, g: linearGreen, b: linearBlue, a: opacity, h: headroom ?? 1) }
        set {
            linearRed = newValue.r; linearGreen = newValue.g; linearBlue = newValue.b; opacity = newValue.a
            if headroom != nil { headroom = newValue.h }
        }
    }

    /// Os quatro componentes lineares, a opacidade e o headroom, interpolados um a um.
    public struct _Animatable: VectorArithmetic, Sendable {
        var r: Float, g: Float, b: Float, a: Float, h: Float
        public static var zero: _Animatable { _Animatable(r: 0, g: 0, b: 0, a: 0, h: 0) }
        public static func += (lhs: inout _Animatable, rhs: _Animatable) { lhs = lhs + rhs }
        public static func -= (lhs: inout _Animatable, rhs: _Animatable) { lhs = lhs - rhs }
        public static func + (lhs: _Animatable, rhs: _Animatable) -> _Animatable {
            _Animatable(r: lhs.r + rhs.r, g: lhs.g + rhs.g, b: lhs.b + rhs.b, a: lhs.a + rhs.a, h: lhs.h + rhs.h)
        }
        public static func - (lhs: _Animatable, rhs: _Animatable) -> _Animatable {
            _Animatable(r: lhs.r - rhs.r, g: lhs.g - rhs.g, b: lhs.b - rhs.b, a: lhs.a - rhs.a, h: lhs.h - rhs.h)
        }
        public mutating func scale(by rhs: Double) {
            let f = Float(rhs)
            r *= f; g *= f; b *= f; a *= f; h *= f
        }
        public var magnitudeSquared: Double { Double(r * r + g * g + b * b + a * a + h * h) }
        public static func == (a: _Animatable, b: _Animatable) -> Bool {
            a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a && a.h == b.h
        }
    }
}

@available(macOS 26.0, *)
extension Color.ResolvedHDR: CustomStringConvertible {
    public var description: String {
        guard let h = headroom else { return base.description }
        return "\(base.description) headroom \(h)"
    }
}

@available(macOS 26.0, *)
extension Color.ResolvedHDR: Codable {
    private enum Chave: String, CodingKey { case base, headroom }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: Chave.self)
        try c.encode(base, forKey: .base)
        try c.encodeIfPresent(headroom, forKey: .headroom)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: Chave.self)
        self.init(try c.decode(Color.Resolved.self, forKey: .base), headroom: try c.decodeIfPresent(Float.self, forKey: .headroom))
    }
}
