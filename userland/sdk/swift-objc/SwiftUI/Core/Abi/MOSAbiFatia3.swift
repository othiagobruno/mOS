// ABI do SwiftUICore (fatia 3): nomes que os .tbd do MacOSX.sdk exportam e o core do mOS não tinha.
// As assinaturas saem do swiftinterface do SDK; os corpos são do mOS.
public import Foundation

// MARK: - ButtonSizing

/// Como um botão ocupa o espaço oferecido: automático, esticado ou do tamanho do conteúdo.
@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
public struct ButtonSizing: Hashable, Sendable {
    internal var _tipo: UInt8
    internal init(_tipo: UInt8) { self._tipo = _tipo }

    public static var automatic: ButtonSizing { ButtonSizing(_tipo: 0) }
    public static var flexible: ButtonSizing { ButtonSizing(_tipo: 1) }
    public static var fitted: ButtonSizing { ButtonSizing(_tipo: 2) }

    public static func == (a: ButtonSizing, b: ButtonSizing) -> Bool { a._tipo == b._tipo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_tipo) }
}

// MARK: - Shader.Argument

@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
extension Shader {
    /// Um argumento passado à função do shader. O mOS guarda o valor; quem desenha é o renderizador.
    public struct Argument: Equatable, Sendable {
        internal enum _Valor: Equatable, Sendable {
            case floats([Float])
            case floatArray([Float])
            case boundingRect
            case color(Color)
            case colorArray([Color])
            case image(Image)
            case data(Data)
        }
        internal var _valor: _Valor
        internal init(_valor: _Valor) { self._valor = _valor }

        @usableFromInline
        internal static func _float(_ x: Float) -> Shader.Argument {
            Argument(_valor: .floats([x]))
        }
        @usableFromInline
        internal static func _float2(_ x: Float, _ y: Float) -> Shader.Argument {
            Argument(_valor: .floats([x, y]))
        }
        @usableFromInline
        internal static func _float3(_ x: Float, _ y: Float, _ z: Float) -> Shader.Argument {
            Argument(_valor: .floats([x, y, z]))
        }
        @usableFromInline
        internal static func _float4(_ x: Float, _ y: Float, _ z: Float, _ w: Float) -> Shader.Argument {
            Argument(_valor: .floats([x, y, z, w]))
        }

        @_alwaysEmitIntoClient
        public static func float<T>(_ x: T) -> Shader.Argument where T: BinaryFloatingPoint {
            _float(Float(x))
        }
        @_alwaysEmitIntoClient
        public static func float2<T>(_ x: T, _ y: T) -> Shader.Argument where T: BinaryFloatingPoint {
            _float2(Float(x), Float(y))
        }
        @_alwaysEmitIntoClient
        public static func float3<T>(_ x: T, _ y: T, _ z: T) -> Shader.Argument where T: BinaryFloatingPoint {
            _float3(Float(x), Float(y), Float(z))
        }
        @_alwaysEmitIntoClient
        public static func float4<T>(_ x: T, _ y: T, _ z: T, _ w: T) -> Shader.Argument where T: BinaryFloatingPoint {
            _float4(Float(x), Float(y), Float(z), Float(w))
        }
        @_alwaysEmitIntoClient
        public static func float2(_ point: CGPoint) -> Shader.Argument {
            _float2(Float(point.x), Float(point.y))
        }
        @_alwaysEmitIntoClient
        public static func float2(_ size: CGSize) -> Shader.Argument {
            _float2(Float(size.width), Float(size.height))
        }
        @_alwaysEmitIntoClient
        public static func float2(_ vector: CGVector) -> Shader.Argument {
            _float2(Float(vector.dx), Float(vector.dy))
        }

        public static func floatArray(_ array: [Float]) -> Shader.Argument {
            Argument(_valor: .floatArray(array))
        }
        public static var boundingRect: Shader.Argument {
            Argument(_valor: .boundingRect)
        }
        public static func color(_ color: Color) -> Shader.Argument {
            Argument(_valor: .color(color))
        }
        public static func colorArray(_ array: [Color]) -> Shader.Argument {
            Argument(_valor: .colorArray(array))
        }
        public static func image(_ image: Image) -> Shader.Argument {
            Argument(_valor: .image(image))
        }
        public static func data(_ data: Data) -> Shader.Argument {
            Argument(_valor: .data(data))
        }
        public static func == (a: Shader.Argument, b: Shader.Argument) -> Bool {
            a._valor == b._valor
        }
    }
}

// MARK: - _ShapeSubtraction

/// A forma da esquerda menos a da direita (o que `Shape.subtracting(_:eoFill:)` devolve).
@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
@frozen public struct _ShapeSubtraction<T, U>: Shape where T: Shape, U: Shape {
    @usableFromInline
    internal var lhs: T
    @usableFromInline
    internal var rhs: U
    @usableFromInline
    internal var eoFill: Bool

    @usableFromInline
    internal init(_ lhs: T, _ rhs: U, eoFill: Bool) {
        (self.lhs, self.rhs, self.eoFill) = (lhs, rhs, eoFill)
    }

    nonisolated public func path(in r: CGRect) -> Path {
        lhs.path(in: r).subtracting(rhs.path(in: r), eoFill: eoFill)
    }

    nonisolated public func sizeThatFits(_ p: ProposedViewSize) -> CGSize {
        lhs.sizeThatFits(p)
    }

    public typealias AnimatableData = AnimatablePair<T.AnimatableData, U.AnimatableData>

    nonisolated public var animatableData: _ShapeSubtraction<T, U>.AnimatableData {
        get { AnimatablePair(lhs.animatableData, rhs.animatableData) }
        set {
            lhs.animatableData = newValue.first
            rhs.animatableData = newValue.second
        }
    }

    public typealias Body = _ShapeView<_ShapeSubtraction<T, U>, ForegroundStyle>
}
