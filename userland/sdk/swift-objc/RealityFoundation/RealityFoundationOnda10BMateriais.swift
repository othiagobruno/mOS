// mOS — RealityFoundation, onda 10 (grupo B): subsuperfície, normal curvada e oclusão especular do material físico
// (macOS 27). Os valores ficam no bloco de parâmetros do material (__parameterBlock), nas mesmas chaves do RealityKit
// do macOS (lidas do framework do Mac); os padrões também: peso 0, raio 1, cor 0,8 e escala de raio branca.
import Foundation
import CoreGraphics

extension PhysicallyBasedMaterial {
    public struct SubsurfaceWeight: ExpressibleByFloatLiteral {
        public static let scaleKey: String = "subsurfaceWeight"
        public var scale: Float
        public static let textureKey: String = "textureSubsurfaceWeight"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .scalar

        public init(scale: Float = 1.0, texture: PhysicallyBasedMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public typealias FloatLiteralType = Float
    }

    public struct SubsurfaceColor {
        public static let colorKey: String = "subsurfaceColor"
        public var color: CGColor
        public static let textureKey: String = "textureSubsurfaceColor"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .color

        public init(color: CGColor = .init(red: 1.0, green: 1.0, blue: 1.0, alpha: 1.0), texture: PhysicallyBasedMaterial.Texture? = nil) {
            self.color = color
            self.texture = texture
        }
    }

    public struct SubsurfaceRadius: ExpressibleByFloatLiteral {
        public static let scaleKey: String = "subsurfaceRadius"
        public var scale: Float
        public static let textureKey: String = "textureSubsurfaceRadius"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .scalar

        public init(scale: Float = 1.0, texture: PhysicallyBasedMaterial.Texture? = nil) {
            self.scale = scale
            self.texture = texture
        }

        public init(floatLiteral value: Float) { self.init(scale: value) }

        public typealias FloatLiteralType = Float
    }

    public struct SubsurfaceRadiusScale {
        public static let colorKey: String = "subsurfaceRadiusScale"
        public var color: CGColor
        public static let textureKey: String = "textureSubsurfaceRadiusScale"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .color

        public init(color: CGColor = .init(red: 1.0, green: 1.0, blue: 1.0, alpha: 1.0), texture: PhysicallyBasedMaterial.Texture? = nil) {
            self.color = color
            self.texture = texture
        }
    }

    public struct SubsurfaceScatterAnisotropy: ExpressibleByFloatLiteral {
        public static let scaleKey: String = "subsurfaceScatterAnisotropy"
        public var scale: Float
        public static let textureKey: String = "textureSubsurfaceScatterAnisotropy"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .scalar

        /// como no macOS, a anisotropia criada só com a textura começa em 0 (espalhamento isotrópico)
        public init(texture: PhysicallyBasedMaterial.Texture? = nil) {
            scale = 0
            self.texture = texture
        }

        public init(floatLiteral value: Float) {
            scale = value
            texture = nil
        }

        public typealias FloatLiteralType = Float
    }

    public struct BentNormal {
        public static let textureKey: String = "textureBentNormal"
        public var texture: PhysicallyBasedMaterial.Texture?
        public static let textureSemantic: TextureResource.Semantic = .normal

        public init(texture: PhysicallyBasedMaterial.Texture? = nil) { self.texture = texture }
    }
}

// MARK: - leitura e escrita no bloco de parâmetros

extension __RKMaterialParameterBlock {
    internal func _rkFloat(_ chave: String, _ padrao: Float) -> Float {
        if case .float(let v)? = _parametros[chave] { return v }
        return padrao
    }

    internal func _rkCor(_ chave: String, _ padrao: CGColor) -> CGColor {
        if case .color(let c)? = _parametros[chave] { return c }
        return padrao
    }

    internal func _rkTextura(_ chave: String) -> MaterialParameters.Texture? {
        switch _parametros[chave] {
        case .textureAndSampler(let t)?: return t
        case .texture(let r)?: return MaterialParameters.Texture(r)
        default: return nil
        }
    }

    internal mutating func _rkGravarTextura(_ chave: String, _ t: MaterialParameters.Texture?) {
        if let t { _parametros[chave] = .textureAndSampler(t) } else { _parametros.removeValue(forKey: chave) }
    }
}

internal let _rkCinzaSubsuperficie: CGColor = _rkCor(0.8, 0.8, 0.8, 1)

extension PhysicallyBasedMaterial {
    public var subsurfaceWeight: PhysicallyBasedMaterial.SubsurfaceWeight {
        get {
            typealias S = PhysicallyBasedMaterial.SubsurfaceWeight
            return S(scale: __parameterBlock._rkFloat(S.scaleKey, 0), texture: __parameterBlock._rkTextura(S.textureKey))
        }
        set {
            typealias S = PhysicallyBasedMaterial.SubsurfaceWeight
            __parameterBlock._parametros[S.scaleKey] = .float(newValue.scale)
            __parameterBlock._rkGravarTextura(S.textureKey, newValue.texture)
        }
    }

    public var subsurfaceColor: PhysicallyBasedMaterial.SubsurfaceColor {
        get {
            typealias S = PhysicallyBasedMaterial.SubsurfaceColor
            return S(color: __parameterBlock._rkCor(S.colorKey, _rkCinzaSubsuperficie), texture: __parameterBlock._rkTextura(S.textureKey))
        }
        set {
            typealias S = PhysicallyBasedMaterial.SubsurfaceColor
            __parameterBlock._parametros[S.colorKey] = .color(newValue.color)
            __parameterBlock._rkGravarTextura(S.textureKey, newValue.texture)
        }
    }

    public var subsurfaceRadius: PhysicallyBasedMaterial.SubsurfaceRadius {
        get {
            typealias S = PhysicallyBasedMaterial.SubsurfaceRadius
            return S(scale: __parameterBlock._rkFloat(S.scaleKey, 1), texture: __parameterBlock._rkTextura(S.textureKey))
        }
        set {
            typealias S = PhysicallyBasedMaterial.SubsurfaceRadius
            __parameterBlock._parametros[S.scaleKey] = .float(newValue.scale)
            __parameterBlock._rkGravarTextura(S.textureKey, newValue.texture)
        }
    }

    public var subsurfaceRadiusScale: PhysicallyBasedMaterial.SubsurfaceRadiusScale {
        get {
            typealias S = PhysicallyBasedMaterial.SubsurfaceRadiusScale
            return S(color: __parameterBlock._rkCor(S.colorKey, _rkBranco), texture: __parameterBlock._rkTextura(S.textureKey))
        }
        set {
            typealias S = PhysicallyBasedMaterial.SubsurfaceRadiusScale
            __parameterBlock._parametros[S.colorKey] = .color(newValue.color)
            __parameterBlock._rkGravarTextura(S.textureKey, newValue.texture)
        }
    }

    public var subsurfaceScatterAnisotropy: PhysicallyBasedMaterial.SubsurfaceScatterAnisotropy {
        get {
            typealias S = PhysicallyBasedMaterial.SubsurfaceScatterAnisotropy
            var s = S(texture: __parameterBlock._rkTextura(S.textureKey))
            s.scale = __parameterBlock._rkFloat(S.scaleKey, 0)
            return s
        }
        set {
            typealias S = PhysicallyBasedMaterial.SubsurfaceScatterAnisotropy
            __parameterBlock._parametros[S.scaleKey] = .float(newValue.scale)
            __parameterBlock._rkGravarTextura(S.textureKey, newValue.texture)
        }
    }

    public var bentNormal: PhysicallyBasedMaterial.BentNormal {
        get { PhysicallyBasedMaterial.BentNormal(texture: __parameterBlock._rkTextura(PhysicallyBasedMaterial.BentNormal.textureKey)) }
        set { __parameterBlock._rkGravarTextura(PhysicallyBasedMaterial.BentNormal.textureKey, newValue.texture) }
    }

    public var enableSpecularOcclusion: Bool {
        get {
            if case .bool(let b)? = __parameterBlock._parametros["enableSpecularOcclusion"] { return b }
            return false
        }
        set { __parameterBlock._parametros["enableSpecularOcclusion"] = .bool(newValue) }
    }
}

// MARK: - modelos de iluminação (macOS 27): só a descrição, com os padrões do macOS (hammon + ggx, multiespalhamento
// ligado, tonemapping ligado no unlit); quem desenha (o renderizador) lê daqui

public struct LitLightingModel: Equatable, Hashable, Sendable {
    public enum DiffuseModel: Equatable, Hashable, Sendable {
        case hammon
        case lambertian
        case orenNayar
    }

    public enum SpecularModel: Equatable, Hashable, Sendable {
        case ggx
        case blinnPhong
        case sheen
        case anisotropicGGX
    }

    public var diffuseModel: LitLightingModel.DiffuseModel
    public var specularModel: LitLightingModel.SpecularModel
    public var isSubsurfaceScatteringEnabled: Bool
    public var isMultiscatteringEnabled: Bool
    public var isBentNormalEnabled: Bool
    public var isClearcoatEnabled: Bool

    public init() {
        diffuseModel = .hammon
        specularModel = .ggx
        isSubsurfaceScatteringEnabled = false
        isMultiscatteringEnabled = true
        isBentNormalEnabled = false
        isClearcoatEnabled = false
    }
}

public struct HairLightingModel: Equatable, Hashable, Sendable {
    public init() {}
}

public struct UnlitLightingModel: Equatable, Hashable, Sendable {
    public var isTonemappingEnabled: Bool

    public init() { isTonemappingEnabled = true }
}

public enum LightingModel: Equatable, Hashable, Sendable {
    case lit(_: LitLightingModel)
    case hair(_: HairLightingModel)
    case unlit(_: UnlitLightingModel)

    public static func lit(diffuseModel: LitLightingModel.DiffuseModel = .hammon,
                           specularModel: LitLightingModel.SpecularModel = .ggx,
                           isSubsurfaceScatteringEnabled: Bool = false, isMultiscatteringEnabled: Bool = true,
                           isBentNormalEnabled: Bool = false, isClearcoatEnabled: Bool = false) -> LightingModel {
        var m = LitLightingModel()
        m.diffuseModel = diffuseModel
        m.specularModel = specularModel
        m.isSubsurfaceScatteringEnabled = isSubsurfaceScatteringEnabled
        m.isMultiscatteringEnabled = isMultiscatteringEnabled
        m.isBentNormalEnabled = isBentNormalEnabled
        m.isClearcoatEnabled = isClearcoatEnabled
        return .lit(m)
    }

    public static func hair() -> LightingModel { .hair(HairLightingModel()) }

    public static func unlit(isTonemappingEnabled: Bool = true) -> LightingModel {
        var m = UnlitLightingModel()
        m.isTonemappingEnabled = isTonemappingEnabled
        return .unlit(m)
    }
}
