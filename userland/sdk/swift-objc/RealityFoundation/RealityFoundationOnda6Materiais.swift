// mOS — RealityFoundation: materiais e texturas. Os materiais (SimpleMaterial, UnlitMaterial, OcclusionMaterial,
// PhysicallyBasedMaterial) são valores com todos os campos do SDK; o bloco de parâmetros guarda os parâmetros
// nomeados. TextureResource guarda as imagens CGImage com semântica, dimensões e níveis de mipmap calculados.
// Sem GPU compatível nada é compilado em shader nem enviado ao vídeo (como o macOS sem Metal: o material existe e
// é configurável, só não é desenhado). Ler arquivos de imagem/material exige decodificadores que o mOS não expõe
// aqui: esses caminhos lançam erro. Assinaturas do .swiftinterface do SDK.
import Foundation
import Darwin
import simd
import CoreGraphics

// MARK: - Material

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public protocol Material {
    var __resource: __MaterialResource { get }
    var __parameterBlock: __RKMaterialParameterBlock { get set }
}

@available(macOS 12.0, *)
extension Material {
    public typealias Parameters = MaterialParameters
}

@available(macOS 10.15, *)
extension Material {
    public var name: String? {
        let n = __resource.name
        return n.isEmpty ? nil : n
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public class __MaterialResource: @unchecked Sendable {
    internal let _rkNome: String

    internal init(_nome: String) { _rkNome = _nome }

    public var __coreAsset: __AssetRef { __AssetRef(_nucleo: self) }

    public var name: String { _rkNome }

    @available(macOS, deprecated: 15.0, message: "Loading JSON based material assets is no longer supported. Please use our public material APIs instead.")
    public static func __load(named name: String, in bundle: Bundle? = nil) throws -> any Material {
        // como no macOS 15+: material em JSON não é mais carregado
        throw _RKErro("__MaterialResource: o material '\(name)' em JSON não é mais suportado; use as APIs públicas de material")
    }
}

@available(macOS 13.0, *)
extension __MaterialResource: Resource {}

internal let _rkRecursoSimples = __MaterialResource(_nome: "SimpleMaterial")
internal let _rkRecursoSemLuz = __MaterialResource(_nome: "UnlitMaterial")
internal let _rkRecursoOclusao = __MaterialResource(_nome: "OcclusionMaterial")
internal let _rkRecursoPBR = __MaterialResource(_nome: "PhysicallyBasedMaterial")

// MARK: - parâmetros

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public enum MaterialScalarParameter: ExpressibleByFloatLiteral, ExpressibleByIntegerLiteral, Hashable {
    case float(Float)
    case texture(TextureResource)

    public init(floatLiteral value: Float) { self = .float(value) }

    public init(integerLiteral value: Int) { self = .float(Float(value)) }

    public static func == (lhs: MaterialScalarParameter, rhs: MaterialScalarParameter) -> Bool {
        switch (lhs, rhs) {
        case let (.float(a), .float(b)): return a == b
        case let (.texture(a), .texture(b)): return a === b
        default: return false
        }
    }

    public func hash(into hasher: inout Hasher) {
        switch self {
        case .float(let f): hasher.combine(0); hasher.combine(f)
        case .texture(let t): hasher.combine(1); hasher.combine(ObjectIdentifier(t))
        }
    }

    public typealias FloatLiteralType = Float
    public typealias IntegerLiteralType = Int
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public enum __MaterialColorParameter: _ExpressibleByColorLiteral, Hashable {
    case color(CGColor)
    case texture(TextureResource)

    public init(_colorLiteralRed red: Float, green: Float, blue: Float, alpha: Float) {
        self = .color(_rkCor(CGFloat(red), CGFloat(green), CGFloat(blue), CGFloat(alpha)))
    }

    public static func == (lhs: __MaterialColorParameter, rhs: __MaterialColorParameter) -> Bool {
        switch (lhs, rhs) {
        case let (.color(a), .color(b)): return _rkCoresIguais(a, b)
        case let (.texture(a), .texture(b)): return a === b
        default: return false
        }
    }

    public func hash(into hasher: inout Hasher) {
        switch self {
        case .color(let c): hasher.combine(0); _rkHashCor(c, into: &hasher)
        case .texture(let t): hasher.combine(1); hasher.combine(ObjectIdentifier(t))
        }
    }
}

internal func _rkMatriz2Igual(_ a: simd_float2x2, _ b: simd_float2x2) -> Bool {
    a.columns.0 == b.columns.0 && a.columns.1 == b.columns.1
}

internal func _rkMatriz3Igual(_ a: simd_float3x3, _ b: simd_float3x3) -> Bool {
    a.columns.0 == b.columns.0 && a.columns.1 == b.columns.1 && a.columns.2 == b.columns.2
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct __RKMaterialParameterBlock: @unchecked Sendable {
    public enum Parameter: ExpressibleByNilLiteral, ExpressibleByFloatLiteral, ExpressibleByIntegerLiteral {
        case texture(TextureResource)
        @available(macOS 12.0, *)
        case textureAndSampler(MaterialParameters.Texture)
        case float(Float)
        case float2(SIMD2<Float>)
        case float3(SIMD3<Float>)
        case float4(SIMD4<Float>)
        @available(macOS 13.0, *)
        case color(CGColor)
        case float2x2(simd_float2x2)
        case float3x3(simd_float3x3)
        case float4x4(simd_float4x4)
        case bool(Bool)
        case int(Int32)
        case `default`

        /// nil volta o parâmetro ao valor padrão do material
        public init(nilLiteral: ()) { self = .default }

        public init(floatLiteral value: Float) { self = .float(value) }

        public init(integerLiteral value: Int) { self = .int(Int32(truncatingIfNeeded: value)) }

        public typealias FloatLiteralType = Float
        public typealias IntegerLiteralType = Int
    }

    @available(*, deprecated, message: "Pass mappings in __RKMaterialParameterBlock are no longer supported. Please use CustomMaterial instead.")
    public enum TransparentPass: String, CaseIterable {
        case Transparent, TransparentAR, TransparentDynamicLighting, TransparentARDynamicLighting
    }

    @available(*, deprecated, message: "Pass mappings in __RKMaterialParameterBlock are no longer supported. Please use CustomMaterial instead.")
    public enum OpaquePass: String, CaseIterable {
        case Opaque, OpaqueAR, OpaqueDynamicLighting, OpaqueARDynamicLighting, Shadow
    }

    internal var _parametros: [String: __RKMaterialParameterBlock.Parameter] = [:]
    internal var _mapeamentoTransparente: Bool = false
    internal var _tecnicas: [String: String] = [:]
    internal var _tecnicasHash: [String: Int] = [:]

    @available(*, deprecated, message: "Pass mappings in __RKMaterialParameterBlock are no longer supported. Please use CustomMaterial instead.")
    public mutating func setTransparentPassTechniqueMappingEnabled(_ enabled: Bool) {
        // o mapeamento de passes fica só registrado: não há passes de renderização sem GPU
        _mapeamentoTransparente = enabled
    }

    public mutating func clear(parameter name: String) { _parametros.removeValue(forKey: name) }

    public mutating func reset() { _parametros.removeAll() }

    public func numberOfTexturesWithNonZeroUVIndex() -> Int {
        var n = 0
        for (_, p) in _parametros {
            if case .textureAndSampler(let t) = p, t.uvIndex != 0 { n += 1 }
        }
        return n
    }

    public mutating func set(parameter name: String, value: __RKMaterialParameterBlock.Parameter) {
        _parametros[name] = value
    }

    public func get(parameter name: String) -> __RKMaterialParameterBlock.Parameter? { _parametros[name] }

    public init() {}

    public init(transparentPassTechniqueMappping mapping: [(__RKMaterialParameterBlock.TransparentPass, String)]) {
        for (passe, tecnica) in mapping { _tecnicas[passe.rawValue] = tecnica }
        _mapeamentoTransparente = !mapping.isEmpty
    }

    public init(hashedTransparentPassTechniqueMapping mapping: [(__RKMaterialParameterBlock.TransparentPass, Int)]) {
        for (passe, tecnica) in mapping { _tecnicasHash[passe.rawValue] = tecnica }
        _mapeamentoTransparente = !mapping.isEmpty
    }
}

@available(macOS 10.15, *)
extension __RKMaterialParameterBlock.Parameter: Equatable {
    public static func == (a: __RKMaterialParameterBlock.Parameter, b: __RKMaterialParameterBlock.Parameter) -> Bool {
        switch (a, b) {
        case let (.texture(x), .texture(y)): return x === y
        case let (.textureAndSampler(x), .textureAndSampler(y)): return x == y
        case let (.float(x), .float(y)): return x == y
        case let (.float2(x), .float2(y)): return x == y
        case let (.float3(x), .float3(y)): return x == y
        case let (.float4(x), .float4(y)): return x == y
        case let (.color(x), .color(y)): return _rkCoresIguais(x, y)
        case let (.float2x2(x), .float2x2(y)): return _rkMatriz2Igual(x, y)
        case let (.float3x3(x), .float3x3(y)): return _rkMatriz3Igual(x, y)
        case let (.float4x4(x), .float4x4(y)): return _rkMatrizesIguais(x, y)
        case let (.bool(x), .bool(y)): return x == y
        case let (.int(x), .int(y)): return x == y
        case (.default, .default): return true
        default: return false
        }
    }
}

@available(macOS 10.15, *)
extension __RKMaterialParameterBlock {
    @available(*, deprecated, message: "The parameters dictionary is deprecated. Please use our public material APIs directly, or __RKMaterialParameterBlock.get and __RKMaterialParameterBlock.set instead.")
    public var parameters: [String: __RKMaterialParameterBlock.Parameter] {
        get { _parametros }
        set { _parametros = newValue }
        _modify { yield &_parametros }
    }
}

@available(macOS 12.0, *)
public struct MaterialParameters {
    public struct Texture {
        public var resource: TextureResource
        public var uvIndex: Int

        public init(_ resource: TextureResource) {
            self.resource = resource
            self.uvIndex = 0
        }
    }

    public struct Handle {
        internal let _nome: String
        internal init(_nome: String) { self._nome = _nome }
    }

    public enum Value {
        case texture(MaterialParameters.Texture)
        case textureResource(TextureResource)
        case float(Float)
        case simd2Float(SIMD2<Float>)
        case simd3Float(SIMD3<Float>)
        case simd4Float(SIMD4<Float>)
        case color(CGColor)
        case float2x2(simd_float2x2)
        case float3x3(simd_float3x3)
        case float4x4(simd_float4x4)
        case bool(Bool)
        case int(Int32)
    }
}

@available(macOS 15.0, *)
extension MaterialParameters.Value: Equatable {
    public static func == (a: MaterialParameters.Value, b: MaterialParameters.Value) -> Bool {
        switch (a, b) {
        case let (.texture(x), .texture(y)): return x == y
        case let (.textureResource(x), .textureResource(y)): return x === y
        case let (.float(x), .float(y)): return x == y
        case let (.simd2Float(x), .simd2Float(y)): return x == y
        case let (.simd3Float(x), .simd3Float(y)): return x == y
        case let (.simd4Float(x), .simd4Float(y)): return x == y
        case let (.color(x), .color(y)): return _rkCoresIguais(x, y)
        case let (.float2x2(x), .float2x2(y)): return _rkMatriz2Igual(x, y)
        case let (.float3x3(x), .float3x3(y)): return _rkMatriz3Igual(x, y)
        case let (.float4x4(x), .float4x4(y)): return _rkMatrizesIguais(x, y)
        case let (.bool(x), .bool(y)): return x == y
        case let (.int(x), .int(y)): return x == y
        default: return false
        }
    }
}

@available(macOS 12.0, *)
extension MaterialParameters.Texture: Equatable {
    public static func == (lhs: MaterialParameters.Texture, rhs: MaterialParameters.Texture) -> Bool {
        lhs.resource === rhs.resource && lhs.uvIndex == rhs.uvIndex
    }
}

@available(macOS 12.0, *)
extension MaterialParameters.Handle: Hashable, Equatable {
    public static func == (lhs: MaterialParameters.Handle, rhs: MaterialParameters.Handle) -> Bool { lhs._nome == rhs._nome }
    public func hash(into hasher: inout Hasher) { hasher.combine(_nome) }
}

@available(macOS 12.0, *)
public struct MaterialParameterTypes {
    public enum FaceCulling {
        case none
        case front
        case back
    }

    public struct TextureCoordinateTransform {
        public var offset: SIMD2<Float>
        public var scale: SIMD2<Float>
        public var rotation: Float

        public init(offset: SIMD2<Float> = .init(), scale: SIMD2<Float> = .init(1, 1), rotation: Float = 0.0) {
            self.offset = offset
            self.scale = scale
            self.rotation = rotation
        }
    }

    public enum TriangleFillMode {
        case fill
        case lines
    }
}

@available(macOS 15.0, *)
extension MaterialParameterTypes {
    public enum BlendMode: Equatable, Hashable, Sendable {
        case alpha
        case add
    }
}

// MARK: - TextureResource

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class TextureResource: Resource {
    public enum Semantic: Codable {
        case raw
        case scalar
        case color
        case hdrColor
        case normal
    }

    public enum MipmapsMode: Codable {
        case none
        case allocateAll
        case allocateAndGenerateAll
    }

    public struct CreateOptions: Codable, Sendable {
        public var semantic: TextureResource.Semantic?
        public var mipmapsMode: TextureResource.MipmapsMode
        public var compression: TextureResource.Compression

        public init(semantic: TextureResource.Semantic?, mipmapsMode: TextureResource.MipmapsMode = .allocateAndGenerateAll) {
            self.semantic = semantic
            self.mipmapsMode = mipmapsMode
            self.compression = .default
        }

        public init(semantic: TextureResource.Semantic?, compression: TextureResource.Compression, mipmapsMode: TextureResource.MipmapsMode = .allocateAndGenerateAll) {
            self.semantic = semantic
            self.mipmapsMode = mipmapsMode
            self.compression = compression
        }
    }

    internal var _rkNome: String?
    internal var _rkSemantica: TextureResource.Semantic?
    internal var _rkImagens: [CGImage]
    internal var _rkLargura: Int
    internal var _rkAltura: Int
    internal var _rkProfundidade: Int
    internal var _rkCamadas: Int
    internal var _rkMip: TextureResource.MipmapsMode

    nonisolated internal init(_nome: String?, _imagens: [CGImage], _opcoes: TextureResource.CreateOptions, _profundidade: Int = 1, _camadas: Int = 1) {
        _rkNome = _nome
        _rkSemantica = _opcoes.semantic
        _rkImagens = _imagens
        _rkLargura = _imagens.first?.width ?? 0
        _rkAltura = _imagens.first?.height ?? 0
        _rkProfundidade = _profundidade
        _rkCamadas = _camadas
        _rkMip = _opcoes.mipmapsMode
    }

    public var __coreAsset: __AssetRef { __AssetRef(_nucleo: self) }

    public var semantic: TextureResource.Semantic? { _rkSemantica }

    public var width: Int { _rkLargura }

    public var height: Int { _rkAltura }

    public var depth: Int { _rkProfundidade }

    /// cadeia completa de mipmaps (até 1×1) quando o modo aloca níveis
    public var mipmapLevelCount: Int {
        if _rkMip == .none { return 1 }
        var maior = Swift.max(_rkLargura, Swift.max(_rkAltura, _rkProfundidade))
        var niveis = 1
        while maior > 1 {
            maior >>= 1
            niveis += 1
        }
        return niveis
    }

    public var arrayLength: Int { _rkCamadas }

    public static func load(contentsOf url: URL, withName resourceName: String? = nil) throws -> TextureResource {
        try load(contentsOf: url, withName: resourceName, options: CreateOptions(semantic: nil))
    }

    public static func load(contentsOf url: URL, withName resourceName: String? = nil, options: TextureResource.CreateOptions) throws -> TextureResource {
        // o arquivo precisa existir e ser legível; decodificar PNG/JPEG/EXR/KTX exige o ImageIO, que este módulo não tem
        _ = try Data(contentsOf: url)
        throw _RKErro("TextureResource: não há decodificador de imagem para '\(url.lastPathComponent)'; crie a textura com init(image:withName:options:) a partir de um CGImage")
    }

    @available(macOS, introduced: 12.0, deprecated: 15.0, renamed: "init(image:withName:options:)")
    public static func generate(from cgImage: CGImage, withName resourceName: String? = nil, options: TextureResource.CreateOptions) throws -> TextureResource {
        try _rkValidarImagens([cgImage])
        return TextureResource(_nome: resourceName, _imagens: [cgImage], _opcoes: options)
    }

    public func replace(withImage cgImage: CGImage, options: TextureResource.CreateOptions) throws {
        try _rkValidarImagens([cgImage])
        _rkImagens = [cgImage]
        _rkLargura = cgImage.width
        _rkAltura = cgImage.height
        _rkProfundidade = 1
        _rkCamadas = 1
        _rkSemantica = options.semantic
        _rkMip = options.mipmapsMode
    }

    @available(*, deprecated, message: "Use generate(from: CGImage, ...), and for color images specify `CreateOptions.Semantic = .color`")
    public static func __texture(from cgImage: CGImage, label: String? = nil) -> TextureResource {
        TextureResource(_nome: label, _imagens: [cgImage], _opcoes: CreateOptions(semantic: nil))
    }
}

/// todas as fatias precisam ter tamanho não nulo e igual
internal func _rkValidarImagens(_ imagens: [CGImage]) throws {
    guard let primeira = imagens.first else { throw _RKErro("TextureResource: nenhuma imagem") }
    for img in imagens {
        if img.width <= 0 || img.height <= 0 {
            throw _RKErro("TextureResource: imagem de tamanho nulo")
        }
        if img.width != primeira.width || img.height != primeira.height {
            throw _RKErro("TextureResource: as fatias precisam ter o mesmo tamanho")
        }
    }
}

@available(macOS 12.0, *)
extension TextureResource.Semantic: Sendable {}

@available(macOS 12.0, *)
extension TextureResource.MipmapsMode: Sendable {}

@available(macOS 15.0, *)
extension TextureResource {
    public convenience init(contentsOf url: URL, withName resourceName: String? = nil) async throws {
        _ = try Data(contentsOf: url)
        throw _RKErro("TextureResource: não há decodificador de imagem para '\(url.lastPathComponent)'")
    }

    public convenience init(contentsOf url: URL, withName resourceName: String? = nil, options: TextureResource.CreateOptions) async throws {
        _ = try Data(contentsOf: url)
        throw _RKErro("TextureResource: não há decodificador de imagem para '\(url.lastPathComponent)'")
    }
}

@available(macOS 10.15, *)
extension TextureResource: Equatable {
    nonisolated public static func == (lhs: TextureResource, rhs: TextureResource) -> Bool { lhs === rhs }
}

@available(macOS 15.0, *)
extension TextureResource {
    public func replace(using cgImage: CGImage, options: TextureResource.CreateOptions) async throws {
        try replace(withImage: cgImage, options: options)
    }
}

@available(macOS 15.0, *)
extension TextureResource {
    public static func texture2DArray(slices: [CGImage], named resourceName: String? = nil, options: TextureResource.CreateOptions) throws -> TextureResource {
        try _rkValidarImagens(slices)
        return TextureResource(_nome: resourceName, _imagens: slices, _opcoes: options, _camadas: slices.count)
    }

    public static func texture2DArray(slices: [CGImage], named resourceName: String? = nil, options: TextureResource.CreateOptions) async throws -> TextureResource {
        try _rkValidarImagens(slices)
        return TextureResource(_nome: resourceName, _imagens: slices, _opcoes: options, _camadas: slices.count)
    }

    /// seis faces na ordem +X, -X, +Y, -Y, +Z, -Z
    public static func cube(slices: [CGImage], named resourceName: String? = nil, options: TextureResource.CreateOptions) throws -> TextureResource {
        guard slices.count == 6 else { throw _RKErro("TextureResource.cube: são necessárias 6 faces, vieram \(slices.count)") }
        try _rkValidarImagens(slices)
        return TextureResource(_nome: resourceName, _imagens: slices, _opcoes: options)
    }

    public static func cube(slices: [CGImage], named resourceName: String? = nil, options: TextureResource.CreateOptions) async throws -> TextureResource {
        guard slices.count == 6 else { throw _RKErro("TextureResource.cube: são necessárias 6 faces, vieram \(slices.count)") }
        try _rkValidarImagens(slices)
        return TextureResource(_nome: resourceName, _imagens: slices, _opcoes: options)
    }

    public static func texture3D(slices: [CGImage], named resourceName: String? = nil, options: TextureResource.CreateOptions) throws -> TextureResource {
        try _rkValidarImagens(slices)
        return TextureResource(_nome: resourceName, _imagens: slices, _opcoes: options, _profundidade: slices.count)
    }

    public static func texture3D(slices: [CGImage], named resourceName: String? = nil, options: TextureResource.CreateOptions) async throws -> TextureResource {
        try _rkValidarImagens(slices)
        return TextureResource(_nome: resourceName, _imagens: slices, _opcoes: options, _profundidade: slices.count)
    }
}

@available(macOS 12.0, *)
extension TextureResource {
    public struct Compression: Hashable, Sendable, Codable {
        internal enum _Modo: Hashable, Sendable, Codable {
            case nenhuma
            case padrao
            case astc(TextureResource.Compression.ASTCBlockSize, TextureResource.Compression.ASTCQuality)
        }

        internal let _modo: _Modo

        internal init(_modo: _Modo) { self._modo = _modo }

        public static var none: TextureResource.Compression { Compression(_modo: .nenhuma) }

        public static var `default`: TextureResource.Compression { Compression(_modo: .padrao) }

        public enum ASTCBlockSize: Hashable, Sendable, Codable {
            case block4x4
            case block5x4
            case block5x5
            case block6x5
            case block6x6
            case block8x5
            case block8x6
            case block8x8
            case block10x5
            case block10x6
            case block10x8
            case block10x10
            case block12x10
            case block12x12
        }

        public enum ASTCQuality: Hashable, Sendable, Codable {
            case fast
            case normal
            case high
            case exhaustive
        }

        public static func astc(blockSize: TextureResource.Compression.ASTCBlockSize, quality: TextureResource.Compression.ASTCQuality = .fast) -> TextureResource.Compression {
            Compression(_modo: .astc(blockSize, quality))
        }
    }
}

@available(macOS 15.0, *)
extension TextureResource {
    public convenience init(image cgImage: CGImage, withName resourceName: String? = nil, options: TextureResource.CreateOptions) throws {
        try _rkValidarImagens([cgImage])
        self.init(_nome: resourceName, _imagens: [cgImage], _opcoes: options)
    }

    public convenience init(image cgImage: CGImage, withName resourceName: String? = nil, options: TextureResource.CreateOptions) async throws {
        try _rkValidarImagens([cgImage])
        self.init(_nome: resourceName, _imagens: [cgImage], _opcoes: options)
    }
}

// MARK: - PhysicallyBasedMaterial: tipos aninhados

@available(macOS 12.0, *)
extension PhysicallyBasedMaterial {
    public typealias Texture = MaterialParameters.Texture
    public typealias FaceCulling = MaterialParameterTypes.FaceCulling
    public typealias TextureCoordinateTransform = MaterialParameterTypes.TextureCoordinateTransform
    public typealias TriangleFillMode = MaterialParameterTypes.TriangleFillMode

    public struct BaseColor {
        public static let __tintKey: String = "baseColorTint"
        public var __tint: CGColor
        public static let __textureKey: String = "baseColor"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .color

        internal init(_tint: CGColor, texture: PhysicallyBasedMaterial.Texture? = nil) {
            __tint = _tint
            self.texture = texture
        }
    }

    public struct Metallic: ExpressibleByFloatLiteral {
        public static let __scaleKey: String = "metallicScale"
        public var scale: Float
        public static let __textureKey: String = "metallic"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .scalar

        public init(scale: Float = 1.0, texture: PhysicallyBasedMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public typealias FloatLiteralType = Float
    }

    public struct Roughness: ExpressibleByFloatLiteral {
        public static let __scaleKey: String = "roughnessScale"
        public var scale: Float
        public static let __textureKey: String = "roughness"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .scalar

        public init(scale: Float = 1.0, texture: PhysicallyBasedMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public typealias FloatLiteralType = Float
    }

    public struct EmissiveColor {
        public static let __colorKey: String = "emissiveColor"
        public var __color: CGColor
        public static let __textureKey: String = "emissive"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .color

        internal init(_cor: CGColor, texture: PhysicallyBasedMaterial.Texture? = nil) {
            __color = _cor
            self.texture = texture
        }
    }

    public struct Specular: ExpressibleByFloatLiteral {
        public static let __scaleKey: String = "specularScale"
        public var scale: Float
        public static let __textureKey: String = "specular"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .scalar

        public init(scale: Float = 1.0, texture: PhysicallyBasedMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public typealias FloatLiteralType = Float
    }

    public enum Blending: Hashable {
        case opaque
        case transparent(opacity: PhysicallyBasedMaterial.Opacity)
    }

    public struct Opacity: ExpressibleByFloatLiteral, Hashable {
        public static let __scaleKey: String = "opacityScale"
        public var scale: Float
        public static let __textureKey: String = "opacity"
        public var texture: PhysicallyBasedMaterial.Texture?

        public static var textureSemantic: TextureResource.Semantic { .scalar }

        public init(scale: Float = 1.0, texture: PhysicallyBasedMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public static func == (lhs: PhysicallyBasedMaterial.Opacity, rhs: PhysicallyBasedMaterial.Opacity) -> Bool {
            lhs.scale == rhs.scale && lhs.texture == rhs.texture
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(scale)
            if let t = texture {
                hasher.combine(ObjectIdentifier(t.resource))
                hasher.combine(t.uvIndex)
            }
        }

        public typealias FloatLiteralType = Float
    }

    public struct Clearcoat: ExpressibleByFloatLiteral {
        public static let __scaleKey: String = "clearcoatScale"
        public var scale: Float
        public static let __textureKey: String = "clearcoat"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .scalar

        public init(scale: Float = 1.0, texture: PhysicallyBasedMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public typealias FloatLiteralType = Float
    }

    public struct ClearcoatRoughness: ExpressibleByFloatLiteral {
        public static let __scaleKey: String = "clearcoatRoughnessScale"
        public var scale: Float
        public static let __textureKey: String = "clearcoatRoughness"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .scalar

        public init(scale: Float = 1.0, texture: PhysicallyBasedMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public typealias FloatLiteralType = Float
    }

    public struct Normal {
        public static let __textureKey: String = "normal"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .normal

        public init(texture: PhysicallyBasedMaterial.Texture? = nil) { self.texture = texture }
    }

    public struct AmbientOcclusion {
        public static let __textureKey: String = "ambientOcclusion"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .scalar

        public init(texture: PhysicallyBasedMaterial.Texture? = nil) { self.texture = texture }
    }

    public struct AnisotropyLevel: ExpressibleByFloatLiteral {
        public static let __scaleKey: String = "anisotropyLevelScale"
        public var scale: Float
        public static let __textureKey: String = "anisotropyLevel"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .scalar

        public init(scale: Float = 1.0, texture: PhysicallyBasedMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public typealias FloatLiteralType = Float
    }

    public struct AnisotropyAngle: ExpressibleByFloatLiteral {
        public static let __scaleKey: String = "anisotropyAngleScale"
        public var scale: Float
        public static let __textureKey: String = "anisotropyAngle"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .scalar

        public init(scale: Float = 1.0, texture: PhysicallyBasedMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public typealias FloatLiteralType = Float
    }

    public struct SheenColor {
        public static let __tintKey: String = "sheenColorTint"
        public var __tint: CGColor
        public static let __textureKey: String = "sheenColor"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .color

        internal init(_tint: CGColor, texture: PhysicallyBasedMaterial.Texture? = nil) {
            __tint = _tint
            self.texture = texture
        }
    }
}

@available(macOS 15.0, *)
extension PhysicallyBasedMaterial {
    public struct ClearcoatNormal {
        public static let __textureKey: String = "clearcoatNormal"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .normal

        public init(texture: PhysicallyBasedMaterial.Texture? = nil) { self.texture = texture }
    }
}

/// programa de material: sem compilador de shader, guarda a descrição que o material usa
@available(macOS 15.0, *)
extension PhysicallyBasedMaterial {
    final public class Program: Equatable, Hashable, Sendable {
        final public let descriptor: PhysicallyBasedMaterial.Program.Descriptor

        public struct Descriptor: Equatable, Hashable, Sendable {
            public var blendMode: MaterialParameterTypes.BlendMode?
            public init() { blendMode = nil }
        }

        public init(descriptor: PhysicallyBasedMaterial.Program.Descriptor) async { self.descriptor = descriptor }

        internal init(_descritor: PhysicallyBasedMaterial.Program.Descriptor) { self.descriptor = _descritor }

        public static func == (lhs: PhysicallyBasedMaterial.Program, rhs: PhysicallyBasedMaterial.Program) -> Bool {
            lhs.descriptor == rhs.descriptor
        }

        final public func hash(into hasher: inout Hasher) { hasher.combine(descriptor) }
    }
}

@available(macOS 15.0, *)
extension UnlitMaterial {
    final public class Program: Equatable, Hashable, Sendable {
        final public let descriptor: UnlitMaterial.Program.Descriptor

        public struct Descriptor: Equatable, Hashable, Sendable {
            public var applyPostProcessToneMap: Bool
            public var blendMode: MaterialParameterTypes.BlendMode?
            public init() {
                applyPostProcessToneMap = true
                blendMode = nil
            }
        }

        public static func == (lhs: UnlitMaterial.Program, rhs: UnlitMaterial.Program) -> Bool { lhs.descriptor == rhs.descriptor }

        final public func hash(into hasher: inout Hasher) { hasher.combine(descriptor) }

        public init(descriptor: UnlitMaterial.Program.Descriptor) async { self.descriptor = descriptor }

        internal init(_descritor: UnlitMaterial.Program.Descriptor) { self.descriptor = _descritor }
    }
}

internal let _rkBranco: CGColor = _rkCor(1, 1, 1, 1)
internal let _rkPreto: CGColor = _rkCor(0, 0, 0, 1)

// MARK: - SimpleMaterial

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct SimpleMaterial: Material {
    internal var _cor: PhysicallyBasedMaterial.BaseColor = PhysicallyBasedMaterial.BaseColor(_tint: _rkBranco)
    internal var _rugosidade: MaterialScalarParameter = .float(0)
    internal var _metalico: MaterialScalarParameter = .float(0)
    internal var _emissivo: __MaterialColorParameter = .color(_rkPreto)
    internal var _transparencia: Bool = false
    internal var _preenchimento: MaterialParameterTypes.TriangleFillMode = .fill
    internal var _escreveProfundidade: Bool = true
    internal var _leProfundidade: Bool = true
    internal var _culling: MaterialParameterTypes.FaceCulling = .back

    public var __resource: __MaterialResource { _rkRecursoSimples }

    public var __parameterBlock: __RKMaterialParameterBlock = __RKMaterialParameterBlock()

    @available(macOS 12.0, *)
    public var color: SimpleMaterial.BaseColor {
        get { _cor }
        set {
            _cor = newValue
            _transparencia = newValue.__tint.alpha < 1
        }
    }

    @available(macOS, deprecated: 12.0, renamed: "color")
    public var __tintColor: CGColor {
        get { _cor.__tint }
        set {
            _cor.__tint = newValue
            _transparencia = newValue.alpha < 1
        }
    }

    @available(macOS, deprecated: 12.0, renamed: "color")
    public var __baseColor: __MaterialColorParameter {
        get {
            if let t = _cor.texture { return .texture(t.resource) }
            return .color(_cor.__tint)
        }
        set {
            switch newValue {
            case .color(let c):
                _cor = PhysicallyBasedMaterial.BaseColor(_tint: c)
            case .texture(let t):
                _cor = PhysicallyBasedMaterial.BaseColor(_tint: _rkBranco, texture: MaterialParameters.Texture(t))
            }
        }
    }

    public var roughness: MaterialScalarParameter {
        get { _rugosidade }
        set { _rugosidade = newValue }
    }

    public var metallic: MaterialScalarParameter {
        get { _metalico }
        set { _metalico = newValue }
    }

    public var __emissive: __MaterialColorParameter {
        get { _emissivo }
        set { _emissivo = newValue }
    }

    public var __usesTransparency: Bool {
        get { _transparencia }
        set { _transparencia = newValue }
    }

    public init() {}

    public typealias TriangleFillMode = MaterialParameterTypes.TriangleFillMode

    public var triangleFillMode: SimpleMaterial.TriangleFillMode {
        get { _preenchimento }
        set { _preenchimento = newValue }
    }
}

@available(macOS 15.0, *)
extension SimpleMaterial {
    public var writesDepth: Bool {
        get { _escreveProfundidade }
        set { _escreveProfundidade = newValue }
    }

    public var readsDepth: Bool {
        get { _leProfundidade }
        set { _leProfundidade = newValue }
    }
}

@available(macOS 15.0, *)
extension SimpleMaterial {
    public typealias FaceCulling = MaterialParameterTypes.FaceCulling

    public var faceCulling: SimpleMaterial.FaceCulling {
        get { _culling }
        set { _culling = newValue }
    }
}

@available(macOS 12.0, *)
extension SimpleMaterial {
    public typealias BaseColor = PhysicallyBasedMaterial.BaseColor
    public typealias Texture = PhysicallyBasedMaterial.Texture
}

// MARK: - OcclusionMaterial

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct OcclusionMaterial: Material, @unchecked Sendable {
    public let __resource: __MaterialResource
    public var __parameterBlock: __RKMaterialParameterBlock
    public let receivesDynamicLighting: Bool
    internal var _leProfundidade: Bool = true
    internal var _culling: MaterialParameterTypes.FaceCulling = .back

    public init(receivesDynamicLighting: Bool = false) {
        __resource = _rkRecursoOclusao
        __parameterBlock = __RKMaterialParameterBlock()
        self.receivesDynamicLighting = receivesDynamicLighting
    }
}

@available(macOS 15.0, *)
extension OcclusionMaterial {
    public var readsDepth: Bool {
        get { _leProfundidade }
        set { _leProfundidade = newValue }
    }
}

@available(macOS 15.0, *)
extension OcclusionMaterial {
    public typealias FaceCulling = MaterialParameterTypes.FaceCulling

    public var faceCulling: OcclusionMaterial.FaceCulling {
        get { _culling }
        set { _culling = newValue }
    }
}

// MARK: - UnlitMaterial

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct UnlitMaterial: Material {
    internal var _cor: PhysicallyBasedMaterial.BaseColor = PhysicallyBasedMaterial.BaseColor(_tint: _rkBranco)
    internal var _transparencia: Bool = false
    internal var _limiarOpacidade: Float? = nil
    internal var _mistura: PhysicallyBasedMaterial.Blending = .opaque
    internal var _preenchimento: MaterialParameterTypes.TriangleFillMode = .fill
    internal var _mapaTons: Bool = true
    internal var _escreveProfundidade: Bool = true
    internal var _leProfundidade: Bool = true
    internal var _culling: MaterialParameterTypes.FaceCulling = .back
    internal var _transformacaoUV: MaterialParameterTypes.TextureCoordinateTransform = .init()
    internal var _transformacaoUV2: MaterialParameterTypes.TextureCoordinateTransform = .init()
    internal var _programa: AnyObject? = nil

    public var __resource: __MaterialResource { _rkRecursoSemLuz }

    public var __parameterBlock: __RKMaterialParameterBlock = __RKMaterialParameterBlock()

    @available(macOS 12.0, *)
    public var color: UnlitMaterial.BaseColor {
        get { _cor }
        set { _cor = newValue }
    }

    @available(macOS, deprecated: 12.0, renamed: "color")
    public var __tintColor: CGColor {
        get { _cor.__tint }
        set {
            _cor.__tint = newValue
            _transparencia = newValue.alpha < 1
        }
    }

    @available(macOS, deprecated: 12.0, renamed: "color")
    public var __baseColor: __MaterialColorParameter {
        get {
            if let t = _cor.texture { return .texture(t.resource) }
            return .color(_cor.__tint)
        }
        set {
            switch newValue {
            case .color(let c):
                _cor = PhysicallyBasedMaterial.BaseColor(_tint: c)
            case .texture(let t):
                _cor = PhysicallyBasedMaterial.BaseColor(_tint: _rkBranco, texture: MaterialParameters.Texture(t))
            }
        }
    }

    public var __usesTransparency: Bool {
        get { _transparencia }
        set { _transparencia = newValue }
    }

    public init() {}

    @available(macOS 12.0, *)
    public var opacityThreshold: Float? {
        get { _limiarOpacidade }
        set { _limiarOpacidade = newValue }
    }

    @available(macOS 12.0, *)
    public var blending: UnlitMaterial.Blending {
        get { _mistura }
        set {
            _mistura = newValue
            if case .transparent = newValue { _transparencia = true } else { _transparencia = false }
        }
    }
}

@available(macOS 10.15, *)
extension UnlitMaterial {
    public typealias TriangleFillMode = MaterialParameterTypes.TriangleFillMode

    public var triangleFillMode: UnlitMaterial.TriangleFillMode {
        get { _preenchimento }
        set { _preenchimento = newValue }
    }

    public init(applyPostProcessToneMap: Bool) {
        self.init()
        _mapaTons = applyPostProcessToneMap
    }
}

@available(macOS 15.0, *)
extension UnlitMaterial {
    public var writesDepth: Bool {
        get { _escreveProfundidade }
        set { _escreveProfundidade = newValue }
    }

    public var readsDepth: Bool {
        get { _leProfundidade }
        set { _leProfundidade = newValue }
    }
}

@available(macOS 15.0, *)
extension UnlitMaterial {
    public var program: UnlitMaterial.Program {
        get {
            if let p = _programa as? UnlitMaterial.Program { return p }
            var d = UnlitMaterial.Program.Descriptor()
            d.applyPostProcessToneMap = _mapaTons
            if case .transparent = _mistura { d.blendMode = .alpha }
            return UnlitMaterial.Program(_descritor: d)
        }
        set {
            _programa = newValue
            _mapaTons = newValue.descriptor.applyPostProcessToneMap
        }
    }

    public init(program: UnlitMaterial.Program) {
        self.init()
        _programa = program
        _mapaTons = program.descriptor.applyPostProcessToneMap
    }
}

@available(macOS 15.0, *)
extension UnlitMaterial {
    public init(texture: TextureResource) {
        self.init()
        _cor = PhysicallyBasedMaterial.BaseColor(_tint: _rkBranco, texture: MaterialParameters.Texture(texture))
    }
}

@available(macOS 15.0, *)
extension UnlitMaterial {
    public typealias FaceCulling = MaterialParameterTypes.FaceCulling

    public var faceCulling: UnlitMaterial.FaceCulling {
        get { _culling }
        set { _culling = newValue }
    }
}

@available(macOS 15.0, *)
extension UnlitMaterial {
    public typealias TextureCoordinateTransform = MaterialParameterTypes.TextureCoordinateTransform

    public var textureCoordinateTransform: UnlitMaterial.TextureCoordinateTransform {
        get { _transformacaoUV }
        set { _transformacaoUV = newValue }
    }

    public var secondaryTextureCoordinateTransform: UnlitMaterial.TextureCoordinateTransform {
        get { _transformacaoUV2 }
        set { _transformacaoUV2 = newValue }
    }
}

@available(macOS 12.0, *)
extension UnlitMaterial {
    public typealias BaseColor = PhysicallyBasedMaterial.BaseColor
    public typealias Texture = PhysicallyBasedMaterial.Texture
    public typealias Blending = PhysicallyBasedMaterial.Blending
}

// MARK: - PhysicallyBasedMaterial

@available(macOS 12.0, *)
public struct PhysicallyBasedMaterial: Material {
    public var __resource: __MaterialResource
    public var __parameterBlock: __RKMaterialParameterBlock

    internal var _corBase: PhysicallyBasedMaterial.BaseColor = PhysicallyBasedMaterial.BaseColor(_tint: _rkBranco)
    internal var _metalico: PhysicallyBasedMaterial.Metallic = .init(scale: 0)
    internal var _rugosidade: PhysicallyBasedMaterial.Roughness = .init(scale: 1)
    internal var _emissiva: PhysicallyBasedMaterial.EmissiveColor = PhysicallyBasedMaterial.EmissiveColor(_cor: _rkPreto)
    internal var _intensidadeEmissiva: Float = 1
    internal var _especular: PhysicallyBasedMaterial.Specular = .init(scale: 1)
    internal var _verniz: PhysicallyBasedMaterial.Clearcoat = .init(scale: 0)
    internal var _rugosidadeVerniz: PhysicallyBasedMaterial.ClearcoatRoughness = .init(scale: 0)
    internal var _limiarOpacidade: Float? = nil
    internal var _culling: MaterialParameterTypes.FaceCulling = .back
    internal var _mistura: PhysicallyBasedMaterial.Blending = .opaque
    internal var _normal: PhysicallyBasedMaterial.Normal = .init()
    internal var _oclusao: PhysicallyBasedMaterial.AmbientOcclusion = .init()
    internal var _nivelAnisotropia: PhysicallyBasedMaterial.AnisotropyLevel = .init(scale: 0)
    internal var _anguloAnisotropia: PhysicallyBasedMaterial.AnisotropyAngle = .init(scale: 0)
    internal var _brilho: PhysicallyBasedMaterial.SheenColor? = nil
    internal var _transformacaoUV: MaterialParameterTypes.TextureCoordinateTransform = .init()
    internal var _transformacaoUV2: MaterialParameterTypes.TextureCoordinateTransform = .init()
    internal var _preenchimento: MaterialParameterTypes.TriangleFillMode = .fill
    internal var _escreveProfundidade: Bool = true
    internal var _leProfundidade: Bool = true
    internal var _normalVerniz: AnyObject? = nil
    internal var _programa: AnyObject? = nil

    public init() {
        __resource = _rkRecursoPBR
        __parameterBlock = __RKMaterialParameterBlock()
    }

    public var baseColor: PhysicallyBasedMaterial.BaseColor {
        get { _corBase }
        set { _corBase = newValue }
    }

    public var metallic: PhysicallyBasedMaterial.Metallic {
        get { _metalico }
        set { _metalico = newValue }
    }

    public var roughness: PhysicallyBasedMaterial.Roughness {
        get { _rugosidade }
        set { _rugosidade = newValue }
    }

    public var emissiveColor: PhysicallyBasedMaterial.EmissiveColor {
        get { _emissiva }
        set { _emissiva = newValue }
    }

    public var emissiveIntensity: Float {
        get { _intensidadeEmissiva }
        set { _intensidadeEmissiva = newValue }
    }

    public var specular: PhysicallyBasedMaterial.Specular {
        get { _especular }
        set { _especular = newValue }
    }

    public var clearcoat: PhysicallyBasedMaterial.Clearcoat {
        get { _verniz }
        set { _verniz = newValue }
    }

    public var clearcoatRoughness: PhysicallyBasedMaterial.ClearcoatRoughness {
        get { _rugosidadeVerniz }
        set { _rugosidadeVerniz = newValue }
    }

    public var opacityThreshold: Float? {
        get { _limiarOpacidade }
        set { _limiarOpacidade = newValue }
    }

    public var faceCulling: PhysicallyBasedMaterial.FaceCulling {
        get { _culling }
        set { _culling = newValue }
    }

    public var blending: PhysicallyBasedMaterial.Blending {
        get { _mistura }
        set { _mistura = newValue }
    }

    public var normal: PhysicallyBasedMaterial.Normal {
        get { _normal }
        set { _normal = newValue }
    }

    public var ambientOcclusion: PhysicallyBasedMaterial.AmbientOcclusion {
        get { _oclusao }
        set { _oclusao = newValue }
    }

    public var anisotropyLevel: PhysicallyBasedMaterial.AnisotropyLevel {
        get { _nivelAnisotropia }
        set { _nivelAnisotropia = newValue }
    }

    public var anisotropyAngle: PhysicallyBasedMaterial.AnisotropyAngle {
        get { _anguloAnisotropia }
        set { _anguloAnisotropia = newValue }
    }

    public var sheen: PhysicallyBasedMaterial.SheenColor? {
        get { _brilho }
        set { _brilho = newValue }
    }

    public var textureCoordinateTransform: PhysicallyBasedMaterial.TextureCoordinateTransform {
        get { _transformacaoUV }
        set { _transformacaoUV = newValue }
    }

    public var secondaryTextureCoordinateTransform: PhysicallyBasedMaterial.TextureCoordinateTransform {
        get { _transformacaoUV2 }
        set { _transformacaoUV2 = newValue }
    }

    public var triangleFillMode: PhysicallyBasedMaterial.TriangleFillMode {
        get { _preenchimento }
        set { _preenchimento = newValue }
    }
}

@available(macOS 15.0, *)
extension PhysicallyBasedMaterial {
    public var writesDepth: Bool {
        get { _escreveProfundidade }
        set { _escreveProfundidade = newValue }
    }

    public var readsDepth: Bool {
        get { _leProfundidade }
        set { _leProfundidade = newValue }
    }
}

@available(macOS 15.0, *)
extension PhysicallyBasedMaterial {
    public var program: PhysicallyBasedMaterial.Program {
        get {
            if let p = _programa as? PhysicallyBasedMaterial.Program { return p }
            var d = PhysicallyBasedMaterial.Program.Descriptor()
            if case .transparent = _mistura { d.blendMode = .alpha }
            return PhysicallyBasedMaterial.Program(_descritor: d)
        }
        set { _programa = newValue }
    }

    public init(program: PhysicallyBasedMaterial.Program) {
        self.init()
        _programa = program
    }
}

/// caixa para guardar o ClearcoatNormal (macOS 15) num campo do struct de macOS 12
internal final class _RKCaixaNormalVerniz {
    internal var textura: MaterialParameters.Texture?
    internal init(_ t: MaterialParameters.Texture?) { textura = t }
}

@available(macOS 15.0, *)
extension PhysicallyBasedMaterial {
    public var clearcoatNormal: PhysicallyBasedMaterial.ClearcoatNormal {
        get { PhysicallyBasedMaterial.ClearcoatNormal(texture: (_normalVerniz as? _RKCaixaNormalVerniz)?.textura) }
        set { _normalVerniz = _RKCaixaNormalVerniz(newValue.texture) }
    }
}
