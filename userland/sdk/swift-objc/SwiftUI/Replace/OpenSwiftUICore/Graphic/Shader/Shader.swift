//
//  Shader.swift
//  OpenSwiftUICore
//
//  mOS: substitui o Shader do upstream (que só tinha Options e ResolvedShader) pela API pública da Apple: Shader com
//  função e argumentos, Shader.Argument, Shader.UsageType, ShaderLibrary, ShaderFunction, a conformidade a
//  ShapeStyle e os efeitos colorEffect/distortionEffect/layerEffect.
//
//  O mOS não executa shaders Metal na UI: a biblioteca guarda de onde veio e o nome das funções, `compile(as:)` não
//  tem o que compilar e os três efeitos desenham a view como ela é. Os nomes com o RBShader/RBShaderLibrary do
//  RenderBox da Apple (classes ObjC) ficam de fora.

package import Foundation
package import MOSFoundationExtras
package import OpenCoreGraphicsShims

// MARK: - ShaderLibrary

/// Uma biblioteca de shaders Metal: a padrão do app, a de um bundle, ou uma lida de dados ou de uma URL.
@dynamicMemberLookup
public struct ShaderLibrary: Equatable, @unchecked Sendable {
    enum Origem: Equatable {
        case padrao
        case sistema
        case bundle(Bundle)
        case dados(Data)
        case url(URL)
    }
    let origem: Origem

    init(origem: Origem) { self.origem = origem }

    /// A biblioteca padrão do bundle principal (default.metallib).
    public static let `default` = ShaderLibrary(origem: .padrao)
    /// A biblioteca do sistema.
    public static var system: ShaderLibrary { ShaderLibrary(origem: .sistema) }
    /// A biblioteca padrão de um bundle.
    public static func bundle(_ bundle: Bundle) -> ShaderLibrary { ShaderLibrary(origem: .bundle(bundle)) }
    /// Uma biblioteca lida de dados (um .metallib).
    public init(data: Data) { origem = .dados(data) }
    /// Uma biblioteca lida de um arquivo .metallib.
    public init(url: URL) { origem = .url(url) }

    /// A função `name` da biblioteca padrão.
    public static subscript(dynamicMember name: String) -> ShaderFunction {
        ShaderFunction(library: .default, name: name)
    }
    /// A função `name` desta biblioteca.
    public subscript(dynamicMember name: String) -> ShaderFunction {
        ShaderFunction(library: self, name: name)
    }

    public static func == (lhs: ShaderLibrary, rhs: ShaderLibrary) -> Bool { lhs.origem == rhs.origem }
}

// MARK: - ShaderFunction

/// Uma função de uma biblioteca de shaders; chamá-la com argumentos dá um Shader.
@dynamicCallable
public struct ShaderFunction: Equatable, Sendable {
    public var library: ShaderLibrary
    public var name: String

    public init(library: ShaderLibrary, name: String) {
        self.library = library
        self.name = name
    }

    public func dynamicallyCall(withArguments args: [Shader.Argument]) -> Shader {
        Shader(function: self, arguments: args)
    }

    public static func == (a: ShaderFunction, b: ShaderFunction) -> Bool { a.library == b.library && a.name == b.name }
}

// MARK: - Shader

/// Uma função de shader com os argumentos ligados.
public struct Shader: Equatable, Sendable {

    // MARK: - Shader.Argument

    /// Um argumento de shader.
    public struct Argument: Equatable, @unchecked Sendable {
        enum Valor: Equatable {
            case float([Float])
            case floatArray([Float])
            case boundingRect
            case color(Color)
            case colorArray([Color])
            case image(Image)
            case data(Data)
        }
        let valor: Valor

        @usableFromInline
        static func _float(_ x: Float) -> Argument { Argument(valor: .float([x])) }
        @usableFromInline
        static func _float2(_ x: Float, _ y: Float) -> Argument { Argument(valor: .float([x, y])) }
        @usableFromInline
        static func _float3(_ x: Float, _ y: Float, _ z: Float) -> Argument { Argument(valor: .float([x, y, z])) }
        @usableFromInline
        static func _float4(_ x: Float, _ y: Float, _ z: Float, _ w: Float) -> Argument { Argument(valor: .float([x, y, z, w])) }

        @_alwaysEmitIntoClient
        public static func float<T>(_ x: T) -> Argument where T: BinaryFloatingPoint { _float(Float(x)) }
        @_alwaysEmitIntoClient
        public static func float2<T>(_ x: T, _ y: T) -> Argument where T: BinaryFloatingPoint { _float2(Float(x), Float(y)) }
        @_alwaysEmitIntoClient
        public static func float3<T>(_ x: T, _ y: T, _ z: T) -> Argument where T: BinaryFloatingPoint {
            _float3(Float(x), Float(y), Float(z))
        }
        @_alwaysEmitIntoClient
        public static func float4<T>(_ x: T, _ y: T, _ z: T, _ w: T) -> Argument where T: BinaryFloatingPoint {
            _float4(Float(x), Float(y), Float(z), Float(w))
        }
        @_alwaysEmitIntoClient
        public static func float2(_ point: CGPoint) -> Argument { _float2(Float(point.x), Float(point.y)) }
        @_alwaysEmitIntoClient
        public static func float2(_ size: CGSize) -> Argument { _float2(Float(size.width), Float(size.height)) }
        @_alwaysEmitIntoClient
        public static func float2(_ vector: CGVector) -> Argument { _float2(Float(vector.dx), Float(vector.dy)) }

        public static func floatArray(_ array: [Float]) -> Argument { Argument(valor: .floatArray(array)) }
        /// O retângulo do que está sendo desenhado, em coordenadas do usuário.
        public static var boundingRect: Argument { Argument(valor: .boundingRect) }
        public static func color(_ color: Color) -> Argument { Argument(valor: .color(color)) }
        public static func colorArray(_ array: [Color]) -> Argument { Argument(valor: .colorArray(array)) }
        public static func image(_ image: Image) -> Argument { Argument(valor: .image(image)) }
        public static func data(_ data: Data) -> Argument { Argument(valor: .data(data)) }

        public static func == (a: Argument, b: Argument) -> Bool { a.valor == b.valor }
    }

    // MARK: - Shader.Options

    package struct Options: OptionSet {
        package let rawValue: UInt32

        package init(rawValue: UInt32) {
            self.rawValue = rawValue
        }

        package static let dithersColor: Options = .init(rawValue: 1 << 0)

        package static let colorFilter: Options = .init(rawValue: 1 << 1)

        package static let distortionFilter: Options = .init(rawValue: 1 << 2)

        package static let alphaOnlyLayer: Options = .init(rawValue: 1 << 3)
    }

    // MARK: - Shader.ResolvedShader

    package struct ResolvedShader: Equatable {
        package var rbShader: ORBShader?

        package var maxSampleOffset: CGSize

        package var options: Options

        package init(
            rbShader: ORBShader? = nil,
            maxSampleOffset: CGSize,
            options: Shader.Options
        ) {
            self.rbShader = rbShader
            self.maxSampleOffset = maxSampleOffset
            self.options = options
        }
    }

    // MARK: - campos

    public var function: ShaderFunction
    public var arguments: [Argument]
    package var options: Options = []

    /// Se o resultado de cor recebe pontilhado (dithering) para esconder faixas.
    public var dithersColor: Bool {
        get { options.contains(.dithersColor) }
        set { if newValue { options.insert(.dithersColor) } else { options.remove(.dithersColor) } }
    }

    /// Se a camada do layerEffect guarda só o alfa.
    public var alphaOnlyLayer: Bool {
        get { options.contains(.alphaOnlyLayer) }
        set { if newValue { options.insert(.alphaOnlyLayer) } else { options.remove(.alphaOnlyLayer) } }
    }

    public init(function: ShaderFunction, arguments: [Argument]) {
        self.function = function
        self.arguments = arguments
    }

    public static func == (a: Shader, b: Shader) -> Bool {
        a.function == b.function && a.arguments == b.arguments && a.options == b.options
    }
}

// MARK: - Shader.UsageType e compile

extension Shader {
    /// Para que uso o shader é compilado.
    public struct UsageType: Hashable, Sendable {
        let codigo: Int
        public static let shapeStyle = UsageType(codigo: 0)
        public static let colorEffect = UsageType(codigo: 1)
        public static let distortionEffect = UsageType(codigo: 2)
        public static let layerEffect = UsageType(codigo: 3)
    }

    /// Prepara o shader para um uso antes do primeiro desenho. O mOS não compila shaders Metal na UI, então não há
    /// trabalho a fazer e a chamada volta sem erro.
    public func compile(as type: UsageType) async throws {}
}

// MARK: - Shader como estilo de forma

extension Shader: ShapeStyle {
    public typealias Resolved = Never
}

// MARK: - Shader.ResolvedShader + ProtobufMessage [TBA]

extension Shader.ResolvedShader: ProtobufMessage {
    package func encode(to encoder: inout ProtobufEncoder) throws {
        if rbShader != nil {
            // TODO: Encode the RenderBox shader through its archive delegate.
            _openSwiftUIUnimplementedFailure()
        }
        try encoder.messageField(2, maxSampleOffset, defaultValue: .zero)
        encoder.uintField(3, UInt(options.rawValue))
    }

    package init(from decoder: inout ProtobufDecoder) throws {
        self.init(maxSampleOffset: .zero, options: [])
        while let field = try decoder.nextField() {
            switch field.tag {
            case 1:
                // TODO: Decode the RenderBox shader through its archive delegate.
                _openSwiftUIUnimplementedFailure()
            case 2: maxSampleOffset = try decoder.messageField(field)
            case 3: options = .init(rawValue: try decoder.uint32Field(field))
            default: try decoder.skipField(field)
            }
        }
    }
}

// FIXME: RB
package class ORBShader: NSObject {}

// MARK: - efeitos de shader

extension View {
    /// Aplica o shader à cor de cada pixel. O mOS não executa o shader: a view sai como é.
    nonisolated public func colorEffect(_ shader: Shader, isEnabled: Bool = true) -> some View { self }
    /// Desloca cada pixel pelo shader. O mOS não executa o shader: a view sai como é.
    nonisolated public func distortionEffect(_ shader: Shader, maxSampleOffset: CGSize, isEnabled: Bool = true) -> some View { self }
    /// Calcula cada pixel a partir da camada pelo shader. O mOS não executa o shader: a view sai como é.
    nonisolated public func layerEffect(_ shader: Shader, maxSampleOffset: CGSize, isEnabled: Bool = true) -> some View { self }
}
