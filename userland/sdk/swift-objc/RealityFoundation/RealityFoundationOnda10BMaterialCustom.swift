// mOS — RealityFoundation, onda 10 (grupo B): CustomMaterial, o material com shader Metal do app.
// Não há GPU nem compilador de shader na cena em memória: o material guarda as funções (nome + MTLLibrary), os
// parâmetros e o modelo de iluminação. Como no macOS, a criação confere na biblioteca que as funções existem
// (newFunctionWithName: do Metal do mOS) e lança CustomMaterialError quando uma falta.
import Foundation
import CoreGraphics
import Metal

public protocol MaterialFunction {
    var name: String { get set }
    var library: any MTLLibrary { get set }
    var constantValues: MTLFunctionConstantValues { get set }
    var __linkSPI: Bool { get }
}

public enum CustomMaterialError: Error {
    case geometryModifierFunctionNotFound
    case surfaceShaderFunctionNotFound
    case defaultSurfaceShaderForMaterialNotFound
}

extension CustomMaterialError: Equatable {}
extension CustomMaterialError: Hashable {}

public enum CustomShaderStage: Equatable, Hashable, Sendable {
    case geometryModifier
    case surfaceShader
}

internal let _rkRecursoCustom = __MaterialResource(_nome: "CustomMaterial")

/// a função existe na biblioteca? (sem constantes: a especialização só acontece no desenho)
internal func _rkFuncaoExiste(_ nome: String, _ lib: any MTLLibrary) -> Bool {
    lib.newFunction(withName: NSString(string: nome)) != nil
}

public struct CustomMaterial: Material {
    public struct GeometryModifier: MaterialFunction {
        public var name: String
        internal var _biblioteca: any MTLLibrary
        internal var _constantes: MTLFunctionConstantValues = MTLFunctionConstantValues()

        public var library: any MTLLibrary {
            get { _biblioteca }
            set { _biblioteca = newValue }
        }

        public var __linkSPI: Bool { false }

        public init(named name: String, in library: any MTLLibrary) {
            self.name = name
            _biblioteca = library
        }
    }

    public struct SurfaceShader: MaterialFunction {
        public var name: String
        internal var _biblioteca: any MTLLibrary
        internal var _constantes: MTLFunctionConstantValues = MTLFunctionConstantValues()
        /// shader de superfície padrão do tipo de material de origem (init(from:geometryModifier:)): não é procurado
        /// na biblioteca do app
        internal var _padrao: Bool = false

        public var library: any MTLLibrary {
            get { _biblioteca }
            set { _biblioteca = newValue }
        }

        public var __linkSPI: Bool { false }

        public init(named name: String, in library: any MTLLibrary) {
            self.name = name
            _biblioteca = library
        }
    }

    public enum LightingModel: Hashable, Sendable {
        case lit
        case unlit
        case clearcoat
    }

    public var __resource: __MaterialResource
    public var __parameterBlock: __RKMaterialParameterBlock

    public var __requiresUnmanagedVideoComponent: Bool { false }

    internal var _sombreador: CustomMaterial.SurfaceShader
    internal var _modificador: CustomMaterial.GeometryModifier?
    internal var _modelo: CustomMaterial.LightingModel
    internal var _modoMistura: MaterialParameterTypes.BlendMode? = nil
    internal var _corBase = CustomMaterial.BaseColor(_tint: _rkBranco)
    internal var _metalico = CustomMaterial.Metallic(scale: 0)
    internal var _rugosidade = CustomMaterial.Roughness(scale: 1)
    internal var _emissiva = CustomMaterial.EmissiveColor(_cor: _rkPreto)
    internal var _especular = CustomMaterial.Specular(scale: 1)
    internal var _limiarOpacidade: Float? = nil
    internal var _culling: MaterialParameterTypes.FaceCulling = .back
    internal var _mistura: CustomMaterial.Blending = .opaque
    internal var _normal = CustomMaterial.Normal()
    internal var _oclusao = CustomMaterial.AmbientOcclusion()
    internal var _verniz = CustomMaterial.Clearcoat(scale: 0)
    internal var _rugosidadeVerniz = CustomMaterial.ClearcoatRoughness(scale: 0)
    internal var _normalVerniz = CustomMaterial.ClearcoatNormal()
    internal var _transformacaoUV = MaterialParameterTypes.TextureCoordinateTransform()
    internal var _transformacaoUV2 = MaterialParameterTypes.TextureCoordinateTransform()
    internal var _custom = CustomMaterial.Custom()
    internal var _preenchimento: MaterialParameterTypes.TriangleFillMode = .fill
    internal var _escreveProfundidade = true
    internal var _leProfundidade = true

    internal init(_sombreador: CustomMaterial.SurfaceShader, _modificador: CustomMaterial.GeometryModifier?,
                  _modelo: CustomMaterial.LightingModel) {
        __resource = _rkRecursoCustom
        __parameterBlock = __RKMaterialParameterBlock()
        self._sombreador = _sombreador
        self._modificador = _modificador
        self._modelo = _modelo
    }

    internal static func _rkValidar(_ s: CustomMaterial.SurfaceShader, _ g: CustomMaterial.GeometryModifier?) throws {
        if !s._padrao && !_rkFuncaoExiste(s.name, s._biblioteca) { throw CustomMaterialError.surfaceShaderFunctionNotFound }
        if let g, !_rkFuncaoExiste(g.name, g._biblioteca) { throw CustomMaterialError.geometryModifierFunctionNotFound }
    }

    public init(surfaceShader: CustomMaterial.SurfaceShader, geometryModifier: CustomMaterial.GeometryModifier? = nil,
                lightingModel: CustomMaterial.LightingModel) throws {
        try CustomMaterial._rkValidar(surfaceShader, geometryModifier)
        self.init(_sombreador: surfaceShader, _modificador: geometryModifier, _modelo: lightingModel)
    }

    public init(from material: any Material, surfaceShader: CustomMaterial.SurfaceShader,
                geometryModifier: CustomMaterial.GeometryModifier? = nil) throws {
        try CustomMaterial._rkValidar(surfaceShader, geometryModifier)
        guard let m = CustomMaterial._rkDe(material, sombreador: surfaceShader, modificador: geometryModifier) else {
            throw CustomMaterialError.defaultSurfaceShaderForMaterialNotFound
        }
        self = m
    }

    public init(from material: any Material, geometryModifier: CustomMaterial.GeometryModifier) throws {
        try CustomMaterial._rkValidar(CustomMaterial.SurfaceShader(named: "", in: geometryModifier.library), geometryModifier)
        // o shader de superfície é o padrão do tipo de origem; sem um, o macOS recusa o material
        let nome: String
        switch material {
        case is PhysicallyBasedMaterial, is SimpleMaterial: nome = "realitykit::default_lit_surface"
        case is UnlitMaterial: nome = "realitykit::default_unlit_surface"
        default: throw CustomMaterialError.defaultSurfaceShaderForMaterialNotFound
        }
        var s = CustomMaterial.SurfaceShader(named: nome, in: geometryModifier.library)
        s._padrao = true
        guard let m = CustomMaterial._rkDe(material, sombreador: s, modificador: geometryModifier) else {
            throw CustomMaterialError.defaultSurfaceShaderForMaterialNotFound
        }
        self = m
    }

    /// copia os parâmetros de um material conhecido (PBR, simples, sem luz ou outro CustomMaterial)
    internal static func _rkDe(_ material: any Material, sombreador: CustomMaterial.SurfaceShader,
                               modificador: CustomMaterial.GeometryModifier?) -> CustomMaterial? {
        if let p = material as? PhysicallyBasedMaterial {
            var c = CustomMaterial(_sombreador: sombreador, _modificador: modificador,
                                   _modelo: p._verniz.scale > 0 ? .clearcoat : .lit)
            c._corBase = .init(p._corBase)
            c._metalico = .init(p._metalico)
            c._rugosidade = .init(p._rugosidade)
            c._emissiva = .init(p._emissiva)
            c._especular = .init(p._especular)
            c._limiarOpacidade = p._limiarOpacidade
            c._culling = p._culling
            c._mistura = .init(blending: p._mistura)
            c._normal = .init(p._normal)
            c._oclusao = .init(p._oclusao)
            c._verniz = .init(p._verniz)
            c._rugosidadeVerniz = .init(p._rugosidadeVerniz)
            c._transformacaoUV = p._transformacaoUV
            c._transformacaoUV2 = p._transformacaoUV2
            c._preenchimento = p._preenchimento
            c._escreveProfundidade = p._escreveProfundidade
            c._leProfundidade = p._leProfundidade
            c.__parameterBlock = p.__parameterBlock
            return c
        }
        if let s = material as? SimpleMaterial {
            var c = CustomMaterial(_sombreador: sombreador, _modificador: modificador, _modelo: .lit)
            c._corBase = .init(s._cor)
            switch s._metalico {
            case .float(let v): c._metalico = .init(scale: v)
            case .texture(let t): c._metalico = .init(scale: 1, texture: .init(t))
            }
            switch s._rugosidade {
            case .float(let v): c._rugosidade = .init(scale: v)
            case .texture(let t): c._rugosidade = .init(scale: 1, texture: .init(t))
            }
            if s._transparencia {
                let alfa = Float(s._cor.__tint.alpha)
                c._mistura = .transparent(opacity: .init(scale: alfa))
            }
            c._culling = s._culling
            c._preenchimento = s._preenchimento
            c._escreveProfundidade = s._escreveProfundidade
            c._leProfundidade = s._leProfundidade
            c.__parameterBlock = s.__parameterBlock
            return c
        }
        if let u = material as? UnlitMaterial {
            var c = CustomMaterial(_sombreador: sombreador, _modificador: modificador, _modelo: .unlit)
            c._corBase = .init(u._cor)
            c._limiarOpacidade = u._limiarOpacidade
            c._mistura = .init(blending: u._mistura)
            c._culling = u._culling
            c._transformacaoUV = u._transformacaoUV
            c._transformacaoUV2 = u._transformacaoUV2
            c._preenchimento = u._preenchimento
            c._escreveProfundidade = u._escreveProfundidade
            c._leProfundidade = u._leProfundidade
            c.__parameterBlock = u.__parameterBlock
            return c
        }
        if var c = material as? CustomMaterial {
            c._sombreador = sombreador
            c._modificador = modificador
            return c
        }
        return nil
    }

    public struct Custom {
        public var value: SIMD4<Float>
        public static let __valueKey: String = "userParameter"
        public static let __textureKey: String = "textureCustom"
        public var texture: CustomMaterial.Texture?

        public init(value: SIMD4<Float> = .init(repeating: 0), texture: CustomMaterial.Texture? = nil) {
            self.value = value
            self.texture = texture
        }
    }

    public var lightingModel: CustomMaterial.LightingModel { _modelo }

    public var baseColor: CustomMaterial.BaseColor {
        get { _corBase }
        set { _corBase = newValue }
    }

    public var metallic: CustomMaterial.Metallic {
        get { _metalico }
        set { _metalico = newValue }
    }

    public var roughness: CustomMaterial.Roughness {
        get { _rugosidade }
        set { _rugosidade = newValue }
    }

    public var emissiveColor: CustomMaterial.EmissiveColor {
        get { _emissiva }
        set { _emissiva = newValue }
    }

    public var specular: CustomMaterial.Specular {
        get { _especular }
        set { _especular = newValue }
    }

    public var opacityThreshold: Float? {
        get { _limiarOpacidade }
        set { _limiarOpacidade = newValue }
    }

    public var faceCulling: CustomMaterial.FaceCulling {
        get { _culling }
        set { _culling = newValue }
    }

    public var blending: CustomMaterial.Blending {
        get { _mistura }
        set { _mistura = newValue }
    }

    public var normal: CustomMaterial.Normal {
        get { _normal }
        set { _normal = newValue }
    }

    public var ambientOcclusion: CustomMaterial.AmbientOcclusion {
        get { _oclusao }
        set { _oclusao = newValue }
    }

    public var clearcoat: CustomMaterial.Clearcoat {
        get { _verniz }
        set { _verniz = newValue }
    }

    public var clearcoatRoughness: CustomMaterial.ClearcoatRoughness {
        get { _rugosidadeVerniz }
        set { _rugosidadeVerniz = newValue }
    }

    public var textureCoordinateTransform: CustomMaterial.TextureCoordinateTransform {
        get { _transformacaoUV }
        set { _transformacaoUV = newValue }
    }

    public var secondaryTextureCoordinateTransform: CustomMaterial.TextureCoordinateTransform {
        get { _transformacaoUV2 }
        set { _transformacaoUV2 = newValue }
    }

    public var custom: CustomMaterial.Custom {
        get { _custom }
        set { _custom = newValue }
    }

    public var triangleFillMode: CustomMaterial.TriangleFillMode {
        get { _preenchimento }
        set { _preenchimento = newValue }
    }
}

extension CustomMaterial {
    public var writesDepth: Bool {
        get { _escreveProfundidade }
        set { _escreveProfundidade = newValue }
    }

    public var readsDepth: Bool {
        get { _leProfundidade }
        set { _leProfundidade = newValue }
    }
}

extension CustomMaterial {
    public var clearcoatNormal: CustomMaterial.ClearcoatNormal {
        get { _normalVerniz }
        set { _normalVerniz = newValue }
    }
}

// MARK: - funções: igualdade pelo nome, pela biblioteca (identidade) e pelas constantes (identidade)

extension CustomMaterial.GeometryModifier: Equatable, Hashable, @unchecked Sendable {
    public static func == (lhs: CustomMaterial.GeometryModifier, rhs: CustomMaterial.GeometryModifier) -> Bool {
        lhs.name == rhs.name && lhs._biblioteca === rhs._biblioteca && lhs._constantes === rhs._constantes
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(name)
        hasher.combine(ObjectIdentifier(_biblioteca))
    }
}

extension CustomMaterial.SurfaceShader: Equatable, Hashable, @unchecked Sendable {
    public static func == (lhs: CustomMaterial.SurfaceShader, rhs: CustomMaterial.SurfaceShader) -> Bool {
        lhs.name == rhs.name && lhs._biblioteca === rhs._biblioteca && lhs._constantes === rhs._constantes
            && lhs._padrao == rhs._padrao
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(name)
        hasher.combine(ObjectIdentifier(_biblioteca))
    }
}

extension CustomMaterial.GeometryModifier {
    public var constantValues: MTLFunctionConstantValues {
        get { _constantes }
        set { _constantes = newValue }
    }

    public init(named name: String, in library: any MTLLibrary, constantValues: MTLFunctionConstantValues) {
        self.init(named: name, in: library)
        _constantes = constantValues
    }
}

extension CustomMaterial.SurfaceShader {
    public var constantValues: MTLFunctionConstantValues {
        get { _constantes }
        set { _constantes = newValue }
    }

    public init(named name: String, in library: any MTLLibrary, constantValues: MTLFunctionConstantValues) {
        self.init(named: name, in: library)
        _constantes = constantValues
    }
}

// MARK: - programa

extension CustomMaterial {
    final public class Program: Equatable, Hashable, Sendable {
        final public let surfaceShader: CustomMaterial.SurfaceShader
        final public let geometryModifier: CustomMaterial.GeometryModifier?
        final public let descriptor: CustomMaterial.Program.Descriptor

        public struct Descriptor: Equatable, Hashable, Sendable {
            public var lightingModel: CustomMaterial.LightingModel
            public var blendMode: MaterialParameterTypes.BlendMode?

            public init() {
                lightingModel = .lit
                blendMode = nil
            }
        }

        public init(surfaceShader: CustomMaterial.SurfaceShader, geometryModifier: CustomMaterial.GeometryModifier? = nil,
                    descriptor: CustomMaterial.Program.Descriptor) async throws {
            try CustomMaterial._rkValidar(surfaceShader, geometryModifier)
            self.surfaceShader = surfaceShader
            self.geometryModifier = geometryModifier
            self.descriptor = descriptor
        }

        internal init(_s: CustomMaterial.SurfaceShader, _g: CustomMaterial.GeometryModifier?, _d: CustomMaterial.Program.Descriptor) {
            surfaceShader = _s
            geometryModifier = _g
            descriptor = _d
        }

        public static func == (lhs: CustomMaterial.Program, rhs: CustomMaterial.Program) -> Bool {
            lhs.surfaceShader == rhs.surfaceShader && lhs.geometryModifier == rhs.geometryModifier
                && lhs.descriptor == rhs.descriptor
        }

        final public func hash(into hasher: inout Hasher) {
            hasher.combine(surfaceShader)
            hasher.combine(geometryModifier)
            hasher.combine(descriptor)
        }
    }

    public init(program: CustomMaterial.Program) {
        self.init(_sombreador: program.surfaceShader, _modificador: program.geometryModifier,
                  _modelo: program.descriptor.lightingModel)
        _modoMistura = program.descriptor.blendMode
    }

    public var program: CustomMaterial.Program {
        get {
            var d = CustomMaterial.Program.Descriptor()
            d.lightingModel = _modelo
            d.blendMode = _modoMistura
            return CustomMaterial.Program(_s: _sombreador, _g: _modificador, _d: d)
        }
        set {
            _sombreador = newValue.surfaceShader
            _modificador = newValue.geometryModifier
            _modelo = newValue.descriptor.lightingModel
            _modoMistura = newValue.descriptor.blendMode
        }
    }
}

// MARK: - parâmetros

internal func _rkMesmaTextura(_ a: CustomMaterial.Texture?, _ b: CustomMaterial.Texture?) -> Bool {
    switch (a, b) {
    case (nil, nil): return true
    case let (x?, y?): return x.resource === y.resource
    default: return false
    }
}

extension CustomMaterial {
    public typealias Texture = CustomMaterial.CustomMaterialTexture
    public typealias FaceCulling = MaterialParameterTypes.FaceCulling
    public typealias TextureCoordinateTransform = MaterialParameterTypes.TextureCoordinateTransform
    public typealias TriangleFillMode = MaterialParameterTypes.TriangleFillMode

    public struct CustomMaterialTexture {
        public var resource: TextureResource

        // o swizzle (MTLTextureSwizzleChannels) fica de fora: o Metal do SDK do mOS não declara o tipo
        public init(_ resource: TextureResource) { self.resource = resource }

        public init(_ texture: MaterialParameters.Texture) { self.init(texture.resource) }
    }

    public struct BaseColor {
        public static let __tintKey: String = "baseColorTint"
        public var __tint: CGColor
        public static let __textureKey: String = "textureBaseColor"
        public var texture: CustomMaterial.Texture?

        internal init(_tint: CGColor, texture: CustomMaterial.Texture? = nil) {
            __tint = _tint
            self.texture = texture
        }

        public init(_ value: PhysicallyBasedMaterial.BaseColor) {
            __tint = value.__tint
            texture = value.texture.map { CustomMaterial.Texture($0) }
        }
    }

    public struct Metallic: ExpressibleByFloatLiteral {
        public static let __scaleKey: String = "metallicScale"
        public var scale: Float
        public static let __textureKey: String = "textureMetallic"
        public var texture: CustomMaterial.Texture?

        public init(scale: Float = 1.0, texture: CustomMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public init(_ value: PhysicallyBasedMaterial.Metallic) {
            self.init(scale: value.scale, texture: value.texture.map { CustomMaterial.Texture($0) })
        }

        public typealias FloatLiteralType = Float
    }

    public struct Roughness: ExpressibleByFloatLiteral {
        public static let __scaleKey: String = "roughnessScale"
        public var scale: Float
        public static let __textureKey: String = "textureRoughness"
        public var texture: CustomMaterial.Texture?

        public init(scale: Float = 1.0, texture: CustomMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public init(_ value: PhysicallyBasedMaterial.Roughness) {
            self.init(scale: value.scale, texture: value.texture.map { CustomMaterial.Texture($0) })
        }

        public typealias FloatLiteralType = Float
    }

    public struct EmissiveColor {
        public static let __colorKey: String = "emissiveColor"
        public var __color: CGColor
        public static let __textureKey: String = "textureEmissive"
        public var texture: CustomMaterial.Texture?

        internal init(_cor: CGColor, texture: CustomMaterial.Texture? = nil) {
            __color = _cor
            self.texture = texture
        }

        public init(_ value: PhysicallyBasedMaterial.EmissiveColor) {
            __color = value.__color
            texture = value.texture.map { CustomMaterial.Texture($0) }
        }
    }

    public struct Specular: ExpressibleByFloatLiteral {
        public static let __scaleKey: String = "specularScale"
        public var scale: Float
        public static let __textureKey: String = "textureSpecular"
        public var texture: CustomMaterial.Texture?

        public init(scale: Float = 1.0, texture: CustomMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public init(_ value: PhysicallyBasedMaterial.Specular) {
            self.init(scale: value.scale, texture: value.texture.map { CustomMaterial.Texture($0) })
        }

        public typealias FloatLiteralType = Float
    }

    public enum Blending: Hashable {
        case opaque
        case transparent(opacity: CustomMaterial.Opacity)

        public init(blending value: PhysicallyBasedMaterial.Blending) {
            switch value {
            case .opaque: self = .opaque
            case .transparent(let o): self = .transparent(opacity: CustomMaterial.Opacity(o))
            }
        }
    }

    public struct Opacity: ExpressibleByFloatLiteral, Hashable {
        public static let __scaleKey: String = "opacityScale"
        public var scale: Float
        public static let __textureKey: String = "textureOpacity"
        public var texture: CustomMaterial.Texture?

        public init(scale: Float = 1.0, texture: CustomMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public init(_ value: PhysicallyBasedMaterial.Opacity) {
            self.init(scale: value.scale, texture: value.texture.map { CustomMaterial.Texture($0) })
        }

        public static func == (lhs: CustomMaterial.Opacity, rhs: CustomMaterial.Opacity) -> Bool {
            lhs.scale == rhs.scale && _rkMesmaTextura(lhs.texture, rhs.texture)
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(scale)
            if let t = texture { hasher.combine(ObjectIdentifier(t.resource)) }
        }

        public typealias FloatLiteralType = Float
    }

    public struct Clearcoat: ExpressibleByFloatLiteral {
        public static let __scaleKey: String = "clearcoatScale"
        public var scale: Float
        public static let __textureKey: String = "textureClearcoat"
        public var texture: CustomMaterial.Texture?

        public init(scale: Float = 1.0, texture: CustomMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public init(_ value: PhysicallyBasedMaterial.Clearcoat) {
            self.init(scale: value.scale, texture: value.texture.map { CustomMaterial.Texture($0) })
        }

        public typealias FloatLiteralType = Float
    }

    public struct ClearcoatRoughness: ExpressibleByFloatLiteral {
        public static let __scaleKey: String = "clearcoatRoughnessScale"
        public var scale: Float
        public static let __textureKey: String = "textureClearcoatRoughness"
        public var texture: CustomMaterial.Texture?

        public init(scale: Float = 1.0, texture: CustomMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public init(_ value: PhysicallyBasedMaterial.ClearcoatRoughness) {
            self.init(scale: value.scale, texture: value.texture.map { CustomMaterial.Texture($0) })
        }

        public typealias FloatLiteralType = Float
    }

    public struct Normal {
        public static let __textureKey: String = "textureNormal"
        public var texture: CustomMaterial.Texture?

        public init(texture: CustomMaterial.Texture? = nil) { self.texture = texture }

        public init(_ value: PhysicallyBasedMaterial.Normal) { texture = value.texture.map { CustomMaterial.Texture($0) } }
    }

    public struct AmbientOcclusion {
        public static let __textureKey: String = "textureAmbientOcclusion"
        public var texture: CustomMaterial.Texture?

        public init(texture: CustomMaterial.Texture? = nil) { self.texture = texture }

        public init(_ value: PhysicallyBasedMaterial.AmbientOcclusion) {
            texture = value.texture.map { CustomMaterial.Texture($0) }
        }
    }
}

extension CustomMaterial {
    public struct ClearcoatNormal {
        public static let __textureKey: String = "textureClearcoatNormal"
        public var texture: CustomMaterial.Texture?

        public init(texture: CustomMaterial.Texture? = nil) { self.texture = texture }

        public init(_ value: PhysicallyBasedMaterial.ClearcoatNormal) {
            texture = value.texture.map { CustomMaterial.Texture($0) }
        }
    }
}

// MARK: - o caminho inverso: os parâmetros do material físico a partir dos do CustomMaterial

internal func _rkTexturaPBR(_ t: CustomMaterial.Texture?) -> PhysicallyBasedMaterial.Texture? {
    t.map { PhysicallyBasedMaterial.Texture($0.resource) }
}

extension PhysicallyBasedMaterial.BaseColor {
    public init(_ value: CustomMaterial.BaseColor) { self.init(_tint: value.__tint, texture: _rkTexturaPBR(value.texture)) }
}

extension PhysicallyBasedMaterial.Metallic {
    public init(_ value: CustomMaterial.Metallic) { self.init(scale: value.scale, texture: _rkTexturaPBR(value.texture)) }
}

extension PhysicallyBasedMaterial.Roughness {
    public init(_ value: CustomMaterial.Roughness) { self.init(scale: value.scale, texture: _rkTexturaPBR(value.texture)) }
}

extension PhysicallyBasedMaterial.EmissiveColor {
    public init(_ value: CustomMaterial.EmissiveColor) { self.init(_cor: value.__color, texture: _rkTexturaPBR(value.texture)) }
}

extension PhysicallyBasedMaterial.Specular {
    public init(_ value: CustomMaterial.Specular) { self.init(scale: value.scale, texture: _rkTexturaPBR(value.texture)) }
}

extension PhysicallyBasedMaterial.Opacity {
    public init(_ value: CustomMaterial.Opacity) { self.init(scale: value.scale, texture: _rkTexturaPBR(value.texture)) }
}

extension PhysicallyBasedMaterial.Blending {
    public init(blending value: CustomMaterial.Blending) {
        switch value {
        case .opaque: self = .opaque
        case .transparent(let o): self = .transparent(opacity: PhysicallyBasedMaterial.Opacity(o))
        }
    }
}

extension PhysicallyBasedMaterial.Clearcoat {
    public init(_ value: CustomMaterial.Clearcoat) { self.init(scale: value.scale, texture: _rkTexturaPBR(value.texture)) }
}

extension PhysicallyBasedMaterial.ClearcoatRoughness {
    public init(_ value: CustomMaterial.ClearcoatRoughness) {
        self.init(scale: value.scale, texture: _rkTexturaPBR(value.texture))
    }
}

extension PhysicallyBasedMaterial.Normal {
    public init(_ value: CustomMaterial.Normal) { self.init(texture: _rkTexturaPBR(value.texture)) }
}

extension PhysicallyBasedMaterial.AmbientOcclusion {
    public init(_ value: CustomMaterial.AmbientOcclusion) { self.init(texture: _rkTexturaPBR(value.texture)) }
}

extension PhysicallyBasedMaterial.ClearcoatNormal {
    public init(_ value: CustomMaterial.ClearcoatNormal) { self.init(texture: _rkTexturaPBR(value.texture)) }
}
