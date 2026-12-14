// mOS — RealityFoundation, onda 9: componentes de renderização e de cena do macOS 15 ao 27 (opacidade, billboard,
// sombras, luz baseada em imagem, portais, camadas de renderização, câmeras, bloom, tone mapping, decalques,
// reverberação, alvo de entrada) e o EnvironmentResource. Assinaturas do .swiftinterface do SDK; os valores padrão
// foram conferidos no RealityKit do macOS. Sem GPU, os componentes guardam o estado que o app define e devolvem o
// mesmo estado; nada é desenhado (o mesmo que o macOS faz num Mac sem GPU compatível com o RealityKit).
import Foundation
import simd
import CoreGraphics

public protocol _ImplicitlyAnimatableBuiltinComponent: Component {}

// MARK: - OpacityComponent, BillboardComponent

public struct OpacityComponent: Component, Equatable {
    public var opacity: Float
    public init(opacity: Float = 1.0) { self.opacity = opacity }
    public static func == (lhs: OpacityComponent, rhs: OpacityComponent) -> Bool { lhs.opacity == rhs.opacity }
    public static func __fromCore(_ coreComponent: __ComponentRef) -> OpacityComponent { _rkLerComponente(coreComponent, OpacityComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: OpacityComponent.self) }
}

extension OpacityComponent: _ImplicitlyAnimatableBuiltinComponent {}

public struct BillboardComponent: Component {
    public init() { blendFactor = 1 }
    public var blendFactor: Float
}

extension BillboardComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> BillboardComponent { _rkLerComponente(coreComponent, BillboardComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: BillboardComponent.self) }
}

extension BillboardComponent: _ImplicitlyAnimatableBuiltinComponent {}

// MARK: - AttachedTransformComponent

public struct AttachedTransformComponent: Component {
    public init(source: GeometricPin? = nil, target: GeometricPin) {
        self.source = source
        self.target = target
    }
    public var target: GeometricPin
    public var source: GeometricPin?
}

extension AttachedTransformComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> AttachedTransformComponent { _rkLerComponente(coreComponent, AttachedTransformComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: AttachedTransformComponent.self) }
}

// MARK: - sombras

public struct GroundingShadowComponent: Component {
    public var castsShadow: Bool
    internal var _rkRecebe: Bool = true
    public init(castsShadow: Bool) { self.castsShadow = castsShadow }
}

extension GroundingShadowComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> GroundingShadowComponent { _rkLerComponente(coreComponent, GroundingShadowComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: GroundingShadowComponent.self) }
}

extension GroundingShadowComponent {
    public var receivesShadow: Bool {
        get { _rkRecebe }
        set { _rkRecebe = newValue }
    }
    public init(castsShadow: Bool, receivesShadow: Bool) {
        self.castsShadow = castsShadow
        _rkRecebe = receivesShadow
    }
}

public struct DynamicLightShadowComponent: Component {
    public var castsShadow: Bool
    public init(castsShadow: Bool) { self.castsShadow = castsShadow }
    public static func __fromCore(_ coreComponent: __ComponentRef) -> DynamicLightShadowComponent { _rkLerComponente(coreComponent, DynamicLightShadowComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: DynamicLightShadowComponent.self) }
}

public struct OcclusionCullingComponent: Component {
    public var isEnabled: Bool
    public init(isEnabled: Bool) { self.isEnabled = isEnabled }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: OcclusionCullingComponent.self) }
    public static func __fromCore(_ coreComponent: __ComponentRef) -> OcclusionCullingComponent { _rkLerComponente(coreComponent, OcclusionCullingComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
}

// MARK: - resolução adaptativa, ordem de desenho, mundo, portais

public struct AdaptiveResolutionComponent: Component {
    public init() {}
    /// pixels por metro que o renderizador escolheu para a entidade; sem renderizador, nenhum (0), como antes do
    /// primeiro quadro no macOS
    public var pixelsPerMeter: Float { 0 }
}

extension AdaptiveResolutionComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> AdaptiveResolutionComponent { _rkLerComponente(coreComponent, AdaptiveResolutionComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: AdaptiveResolutionComponent.self) }
}

public struct ModelSortGroupComponent: Component {
    internal var _rkGrupo: ModelSortGroup
    internal var _rkOrdem: Int32
    public init(group: ModelSortGroup, order: Int32) {
        _rkGrupo = group
        _rkOrdem = order
    }
    public var group: ModelSortGroup {
        get { _rkGrupo }
        set { _rkGrupo = newValue }
    }
    public var order: Int32 {
        get { _rkOrdem }
        set { _rkOrdem = newValue }
    }
}

extension ModelSortGroupComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> ModelSortGroupComponent { _rkLerComponente(coreComponent, ModelSortGroupComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: ModelSortGroupComponent.self) }
}

internal let _rkTravaGrupos = _RKTrava()
nonisolated(unsafe) internal var _rkProximoGrupo: UInt64 = 1

public struct ModelSortGroup: Equatable, Sendable {
    /// cada grupo criado é distinto (o RealityKit compara pela identidade do grupo)
    internal let _rkID: UInt64
    internal let _rkPassagem: ModelSortGroup.DepthPass?
    internal let _rkUI: ModelSortGroup.PlanarUIPlacement?

    internal init(_passagem: ModelSortGroup.DepthPass?, _ui: ModelSortGroup.PlanarUIPlacement?) {
        _rkID = _rkTravaGrupos.com { () -> UInt64 in
            defer { _rkProximoGrupo += 1 }
            return _rkProximoGrupo
        }
        _rkPassagem = _passagem
        _rkUI = _ui
    }

    public init(depthPass: ModelSortGroup.DepthPass? = nil) { self.init(_passagem: depthPass, _ui: nil) }

    public static func == (lhs: ModelSortGroup, rhs: ModelSortGroup) -> Bool { lhs._rkID == rhs._rkID }
    public static func != (lhs: ModelSortGroup, rhs: ModelSortGroup) -> Bool { lhs._rkID != rhs._rkID }

    public var depthPass: ModelSortGroup.DepthPass? { _rkPassagem }

    public enum DepthPass: Sendable {
        case prePass
        case postPass
    }

    public var planarUIPlacement: ModelSortGroup.PlanarUIPlacement? { _rkUI }

    public enum PlanarUIPlacement: Sendable {
        case inlineUI
        case alwaysInFront
        case alwaysBehind
    }

    public static let planarUIInline: ModelSortGroup = ModelSortGroup(_passagem: nil, _ui: .inlineUI)
    public static let planarUIAlwaysInFront: ModelSortGroup = ModelSortGroup(_passagem: nil, _ui: .alwaysInFront)
    public static let planarUIAlwaysBehind: ModelSortGroup = ModelSortGroup(_passagem: nil, _ui: .alwaysBehind)
}

public struct WorldComponent: Component {
    public init() {}
}

extension WorldComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> WorldComponent { _rkLerComponente(coreComponent, WorldComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: WorldComponent.self) }
}

public struct PortalCrossingComponent: Component {
    public init() {}
}

extension PortalCrossingComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> PortalCrossingComponent { _rkLerComponente(coreComponent, PortalCrossingComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: PortalCrossingComponent.self) }
}

public struct PortalComponent: Component {
    internal weak var _rkAlvo: Entity?
    internal var _rkPlanoLegado: PortalComponent.ClippingPlane?
    internal var _rkRecorte: PortalComponent.ClippingMode = .disabled
    internal var _rkTravessia: PortalComponent.CrossingMode = .disabled
    internal var _rkDistanciaLuz: Float = 0

    public var targetEntity: Entity? {
        get { _rkAlvo }
        set { _rkAlvo = newValue }
    }

    public struct ClippingPlane {
        public var position: SIMD3<Float>
        public var normal: SIMD3<Float>
        public init(position: SIMD3<Float>, normal: SIMD3<Float>) {
            self.position = position
            self.normal = normal
        }
    }

    public var clippingPlane: PortalComponent.ClippingPlane? {
        get { _rkPlanoLegado }
        set(newPlane) {
            _rkPlanoLegado = newPlane
            if let p = newPlane { _rkRecorte = .plane(Plane(position: p.position, normal: p.normal)) } else { _rkRecorte = .disabled }
        }
    }

    public init(target: Entity, clippingPlane: PortalComponent.ClippingPlane? = nil) {
        _rkAlvo = target
        self.clippingPlane = clippingPlane
    }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> PortalComponent { _rkLerComponente(coreComponent, PortalComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: PortalComponent.self) }
}

extension PortalComponent {
    public struct Volume: Equatable {
        public var position: SIMD3<Float>
        public var extents: SIMD3<Float>
        public init(position: SIMD3<Float> = .zero, extents: SIMD3<Float>) {
            self.position = position
            self.extents = extents
        }
        public static func == (a: PortalComponent.Volume, b: PortalComponent.Volume) -> Bool { a.position == b.position && a.extents == b.extents }
    }
}

extension PortalComponent {
    public struct Plane: Equatable {
        public var position: SIMD3<Float>
        public var normal: SIMD3<Float>
        public init(position: SIMD3<Float>, normal: SIMD3<Float>) {
            self.position = position
            self.normal = normal
        }
        public static func == (a: PortalComponent.Plane, b: PortalComponent.Plane) -> Bool { a.position == b.position && a.normal == b.normal }
    }

    public enum ClippingMode: Equatable {
        case disabled
        case plane(PortalComponent.Plane)
        case volume(PortalComponent.Volume)
        public static func == (a: PortalComponent.ClippingMode, b: PortalComponent.ClippingMode) -> Bool {
            switch (a, b) {
            case (.disabled, .disabled): return true
            case let (.plane(x), .plane(y)): return x == y
            case let (.volume(x), .volume(y)): return x == y
            default: return false
            }
        }
    }

    public var clippingMode: PortalComponent.ClippingMode {
        get { _rkRecorte }
        set {
            _rkRecorte = newValue
            if case let .plane(p) = newValue { _rkPlanoLegado = ClippingPlane(position: p.position, normal: p.normal) } else { _rkPlanoLegado = nil }
        }
    }

    public enum CrossingMode: Equatable {
        case disabled
        case plane(PortalComponent.Plane)
        case volume(PortalComponent.Volume)
        public static func == (a: PortalComponent.CrossingMode, b: PortalComponent.CrossingMode) -> Bool {
            switch (a, b) {
            case (.disabled, .disabled): return true
            case let (.plane(x), .plane(y)): return x == y
            case let (.volume(x), .volume(y)): return x == y
            default: return false
            }
        }
    }

    public var crossingMode: PortalComponent.CrossingMode {
        get { _rkTravessia }
        set { _rkTravessia = newValue }
    }
}

extension PortalComponent {
    public init(target: Entity, clippingMode: PortalComponent.ClippingMode, crossingMode: PortalComponent.CrossingMode) {
        _rkAlvo = target
        self.clippingMode = clippingMode
        _rkTravessia = crossingMode
    }

    public struct Options: OptionSet {
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public let rawValue: UInt
        public static let clipContents: PortalComponent.Options = Options(rawValue: 1 << 0)
        public static let allowCrossing: PortalComponent.Options = Options(rawValue: 1 << 1)
        public typealias ArrayLiteralElement = PortalComponent.Options
        public typealias Element = PortalComponent.Options
        public typealias RawValue = UInt
    }

    public init(target: Entity, plane: PortalComponent.Plane, options: PortalComponent.Options) {
        self.init(target: target,
                  clippingMode: options.contains(.clipContents) ? .plane(plane) : .disabled,
                  crossingMode: options.contains(.allowCrossing) ? .plane(plane) : .disabled)
    }

    public var lightingBlendDistance: Float {
        get { _rkDistanciaLuz }
        set { _rkDistanciaLuz = Swift.max(0, newValue) }
    }
}

extension PortalComponent {
    public struct SurfaceStyle: Equatable, Hashable, Sendable {
        public var width: Float
        public var height: Float
        public init(width: Float, height: Float) {
            self.width = width
            self.height = height
        }
    }

    public struct BoundaryStyle: Equatable, Hashable, Sendable {
        internal enum _Forma: Hashable, Sendable {
            case planoInfinito
            case caixa(Float)
        }
        internal let _forma: _Forma
        public static func infinitePlane() -> PortalComponent.BoundaryStyle { BoundaryStyle(_forma: .planoInfinito) }
        public static func enclosingBox(depth: Float) -> PortalComponent.BoundaryStyle { BoundaryStyle(_forma: .caixa(depth)) }
    }

    public enum BoundaryMode: Equatable, Hashable, Sendable {
        case none
        case clippingOnly
        case crossingOnly
        case clippingAndCrossing
    }

    public struct Portal {
        public let portalEntity: Entity
        public let worldEntity: Entity
    }

    /// monta um portal: a entidade do portal ganha um plano (largura × altura, no plano XY, normal +Z) com o
    /// PortalMaterial e o PortalComponent apontando para o mundo; o mundo ganha o WorldComponent
    public static func configure(world: Entity, portalEntity: Entity, surfaceStyle: PortalComponent.SurfaceStyle, boundaryStyle: PortalComponent.BoundaryStyle = .infinitePlane(), boundaryMode: PortalComponent.BoundaryMode = .none) {
        MainActor.assumeIsolated {
            world.components.set(WorldComponent())
            let malha = MeshResource.generatePlane(width: surfaceStyle.width, height: surfaceStyle.height)
            portalEntity.components.set(ModelComponent(mesh: malha, materials: [PortalMaterial()]))
            let plano = Plane(position: .zero, normal: SIMD3<Float>(0, 0, 1))
            let limite: PortalComponent.ClippingMode
            let travessia: PortalComponent.CrossingMode
            switch boundaryStyle._forma {
            case .planoInfinito:
                limite = .plane(plano)
                travessia = .plane(plano)
            case let .caixa(profundidade):
                let v = Volume(position: SIMD3<Float>(0, 0, -profundidade / 2), extents: SIMD3<Float>(surfaceStyle.width, surfaceStyle.height, profundidade))
                limite = .volume(v)
                travessia = .volume(v)
            }
            let recorta = boundaryMode == .clippingOnly || boundaryMode == .clippingAndCrossing
            let atravessa = boundaryMode == .crossingOnly || boundaryMode == .clippingAndCrossing
            portalEntity.components.set(PortalComponent(target: world, clippingMode: recorta ? limite : .disabled, crossingMode: atravessa ? travessia : .disabled))
        }
    }

    public static func makePortal(surfaceStyle: PortalComponent.SurfaceStyle, boundaryStyle: PortalComponent.BoundaryStyle = .infinitePlane(), boundaryMode: PortalComponent.BoundaryMode = .none) -> PortalComponent.Portal {
        MainActor.assumeIsolated {
            let mundo = Entity()
            let portal = Entity()
            configure(world: mundo, portalEntity: portal, surfaceStyle: surfaceStyle, boundaryStyle: boundaryStyle, boundaryMode: boundaryMode)
            return Portal(portalEntity: portal, worldEntity: mundo)
        }
    }
}

internal let _rkRecursoPortal = __MaterialResource(_nome: "PortalMaterial")

public struct PortalMaterial: Material, Sendable {
    public var __resource: __MaterialResource
    public var __parameterBlock: __RKMaterialParameterBlock
    internal var _rkPreenchimento: MaterialParameterTypes.TriangleFillMode = .fill
    internal var _rkCulling: MaterialParameterTypes.FaceCulling = .back

    public init() {
        __resource = _rkRecursoPortal
        __parameterBlock = __RKMaterialParameterBlock()
    }

    public typealias TriangleFillMode = MaterialParameterTypes.TriangleFillMode

    public var triangleFillMode: PortalMaterial.TriangleFillMode {
        get { _rkPreenchimento }
        set { _rkPreenchimento = newValue }
    }
}

extension PortalMaterial {
    public typealias FaceCulling = MaterialParameterTypes.FaceCulling
    public var faceCulling: PortalMaterial.FaceCulling {
        get { _rkCulling }
        set { _rkCulling = newValue }
    }
}

// MARK: - luz baseada em imagem

public struct ImageBasedLightComponent: Component, Equatable {
    public enum Source {
        case none
        case single(EnvironmentResource)
        case blend(EnvironmentResource, EnvironmentResource, Float)
    }
    public var source: ImageBasedLightComponent.Source
    public var inheritsRotation: Bool
    public var intensityExponent: Float
    public init(source: ImageBasedLightComponent.Source, intensityExponent: Float = 0) {
        self.source = source
        self.intensityExponent = intensityExponent
        inheritsRotation = false
    }
    public static func == (lhs: ImageBasedLightComponent, rhs: ImageBasedLightComponent) -> Bool {
        guard lhs.inheritsRotation == rhs.inheritsRotation, lhs.intensityExponent == rhs.intensityExponent else { return false }
        switch (lhs.source, rhs.source) {
        case (.none, .none): return true
        case let (.single(a), .single(b)): return a === b
        case let (.blend(a0, a1, t), .blend(b0, b1, u)): return a0 === b0 && a1 === b1 && t == u
        default: return false
        }
    }
}

extension ImageBasedLightComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> ImageBasedLightComponent { _rkLerComponente(coreComponent, ImageBasedLightComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: ImageBasedLightComponent.self) }
}

public struct ImageBasedLightReceiverComponent: Component, Equatable {
    public var imageBasedLight: Entity
    public init(imageBasedLight: Entity) { self.imageBasedLight = imageBasedLight }
    public static func == (a: ImageBasedLightReceiverComponent, b: ImageBasedLightReceiverComponent) -> Bool { a.imageBasedLight === b.imageBasedLight }
}

extension ImageBasedLightReceiverComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> ImageBasedLightReceiverComponent { _rkLerComponente(coreComponent, ImageBasedLightReceiverComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: ImageBasedLightReceiverComponent.self) }
}

public struct EnvironmentLightingConfigurationComponent: Component, Equatable {
    public var environmentLightingWeight: Float
    public init(environmentLightingWeight: Float = 1.0) { self.environmentLightingWeight = environmentLightingWeight }
    public static func == (lhs: EnvironmentLightingConfigurationComponent, rhs: EnvironmentLightingConfigurationComponent) -> Bool {
        lhs.environmentLightingWeight == rhs.environmentLightingWeight
    }
    public static func __fromCore(_ coreComponent: __ComponentRef) -> EnvironmentLightingConfigurationComponent { _rkLerComponente(coreComponent, EnvironmentLightingConfigurationComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: EnvironmentLightingConfigurationComponent.self) }
}

// MARK: - EnvironmentResource

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class EnvironmentResource: Resource {
    /// extensão dos ambientes compilados (o valor do RealityKit do macOS)
    @MainActor @preconcurrency public static let __compiledExtension: String = "realityenv"

    internal let _rkNome: String?
    internal let _rkCeu: TextureResource
    internal let _rkEspecular: TextureResource?
    internal let _rkDifusa: TextureResource?

    nonisolated internal init(_nome: String?, _ceu: TextureResource, _especular: TextureResource? = nil, _difusa: TextureResource? = nil) {
        _rkNome = _nome
        _rkCeu = _ceu
        _rkEspecular = _especular
        _rkDifusa = _difusa
    }

    public var __coreAsset: __AssetRef { __AssetRef(_nucleo: self) }

    /// procura "<nome>.realityenv" (ou "<nome>.skybox") no bundle; achar o arquivo não basta, porque o ambiente
    /// compilado só é lido pelo motor de renderização, que este sistema não tem
    internal static func _rkCarregar(nome: String, bundle: Bundle?) throws -> EnvironmentResource {
        let b = bundle ?? Bundle.main
        func procurar(_ ext: String?) -> URL? {
            b.url(forResource: nome as NSString, withExtension: ext.map { $0 as NSString }).map { $0 as URL }
        }
        guard let url = procurar(__compiledExtension) ?? procurar("skybox") ?? procurar(nil) else {
            throw _RKErro("EnvironmentResource: o recurso '\(nome)' não foi encontrado no bundle")
        }
        return try __load(contentsOf: url, withName: nome)
    }

    @available(*, noasync, message: "Synchronous loading APIs block the main actor and should not be used in async contexts.  Use init(...) async instead")
    @MainActor @preconcurrency public static func load(named name: String, in bundle: Bundle? = nil) throws -> EnvironmentResource {
        try _rkCarregar(nome: name, bundle: bundle)
    }

    @available(macOS, introduced: 10.15, deprecated: 15.0, renamed: "init(named:in:)")
    @MainActor @preconcurrency public static func loadAsync(named name: String, in bundle: Bundle? = nil) -> LoadRequest<EnvironmentResource> {
        LoadRequest(_resultado: Result { try _rkCarregar(nome: name, bundle: bundle) })
    }

    @MainActor @preconcurrency public static func __load(contentsOf url: URL, withName resourceName: String? = nil) throws -> EnvironmentResource {
        _ = try Data(contentsOf: url)
        throw _RKErro("EnvironmentResource: não há motor de renderização para ler o ambiente compilado '\(url.lastPathComponent)'")
    }

    @available(*, deprecated, renamed: "__fromAsset()")
    @MainActor @preconcurrency public static func __fromAssets(_ coreIBLAsset: __AssetRef?, _ coreSkyboxAsset: __AssetRef?) -> EnvironmentResource {
        if let e = coreIBLAsset?._nucleo as? EnvironmentResource { return e }
        if let e = coreSkyboxAsset?._nucleo as? EnvironmentResource { return e }
        let ceu = (coreSkyboxAsset?._nucleo as? TextureResource) ?? (coreIBLAsset?._nucleo as? TextureResource)
            ?? TextureResource(_nome: nil, _imagens: [], _opcoes: TextureResource.CreateOptions(semantic: .hdrColor))
        return EnvironmentResource(_nome: nil, _ceu: ceu)
    }

    @MainActor @preconcurrency public static func __exportCompiledResource(contentsOf inURL: URL, to outURL: URL) throws {
        _ = try Data(contentsOf: inURL)
        throw _RKErro("EnvironmentResource: compilar ambientes exige o motor de renderização do RealityKit")
    }
}

extension EnvironmentResource {
    @MainActor @preconcurrency convenience public init(named name: String, in bundle: Bundle? = nil) async throws {
        let e = try EnvironmentResource._rkCarregar(nome: name, bundle: bundle)
        self.init(_nome: e._rkNome, _ceu: e._rkCeu, _especular: e._rkEspecular, _difusa: e._rkDifusa)
    }

    @MainActor @preconcurrency public var skybox: TextureResource { _rkCeu }
}

extension EnvironmentResource {
    internal static func _rkValidarCubo(_ t: TextureResource) throws -> TextureResource {
        guard t.width > 0, t.width == t.height else {
            throw _RKErro("EnvironmentResource: a textura de cubo precisa de faces quadradas e não vazias")
        }
        return t
    }

    /// a imagem equirretangular tem proporção 2:1
    internal static func _rkCeuEquirretangular(_ cgImage: CGImage, _ nome: String?) throws -> TextureResource {
        guard cgImage.width > 0, cgImage.height > 0, cgImage.width == 2 * cgImage.height else {
            throw _RKErro("EnvironmentResource: a imagem equirretangular precisa ter proporção 2:1")
        }
        return TextureResource(_nome: nome, _imagens: [cgImage], _opcoes: TextureResource.CreateOptions(semantic: .hdrColor))
    }

    @MainActor @preconcurrency convenience public init(cube cubeTexture: TextureResource, options: EnvironmentResource.CreateOptions) throws {
        self.init(_nome: nil, _ceu: try EnvironmentResource._rkValidarCubo(cubeTexture))
    }

    @MainActor @preconcurrency convenience public init(equirectangular cgImage: CGImage, withName resourceName: String? = nil) throws {
        self.init(_nome: resourceName, _ceu: try EnvironmentResource._rkCeuEquirretangular(cgImage, resourceName))
    }

    @MainActor @preconcurrency convenience public init(equirectangular cgImage: CGImage, withName resourceName: String? = nil) async throws {
        self.init(_nome: resourceName, _ceu: try EnvironmentResource._rkCeuEquirretangular(cgImage, resourceName))
    }

    @MainActor @preconcurrency convenience public init(cube cubeTexture: TextureResource, options: EnvironmentResource.CreateOptions) async throws {
        self.init(_nome: nil, _ceu: try EnvironmentResource._rkValidarCubo(cubeTexture))
    }
}

extension EnvironmentResource {
    public typealias Compression = TextureResource.Compression

    public struct CreateOptions: Hashable, Sendable {
        public enum SamplingQuality: Hashable, Sendable {
            case fast
            case normal
            case high
            case veryHigh
        }
        public var compression: EnvironmentResource.Compression
        public var samplingQuality: EnvironmentResource.CreateOptions.SamplingQuality
        public var specularCubeDimension: Int?
        public init(samplingQuality: EnvironmentResource.CreateOptions.SamplingQuality = .fast, specularCubeDimension: Int? = nil, compression: EnvironmentResource.Compression = .default) {
            self.samplingQuality = samplingQuality
            self.specularCubeDimension = specularCubeDimension
            self.compression = compression
        }
        public static func == (a: EnvironmentResource.CreateOptions, b: EnvironmentResource.CreateOptions) -> Bool {
            a.samplingQuality == b.samplingQuality && a.specularCubeDimension == b.specularCubeDimension && a.compression == b.compression
        }
        public func hash(into hasher: inout Hasher) {
            hasher.combine(samplingQuality)
            hasher.combine(specularCubeDimension)
        }
    }
}

extension EnvironmentResource {
    @MainActor @preconcurrency convenience public init(named name: String, in bundle: Bundle? = nil, skyboxMode: EnvironmentResource.SkyboxMode) async throws {
        let e = try EnvironmentResource._rkCarregar(nome: name, bundle: bundle)
        self.init(_nome: e._rkNome, _ceu: e._rkCeu, _especular: e._rkEspecular, _difusa: e._rkDifusa)
    }

    @MainActor convenience public init(equirectangular cgImage: CGImage, options: EnvironmentResource.CreateOptions) throws {
        self.init(_nome: nil, _ceu: try EnvironmentResource._rkCeuEquirretangular(cgImage, nil))
    }

    @MainActor convenience public init(equirectangular cgImage: CGImage, options: EnvironmentResource.CreateOptions) async throws {
        self.init(_nome: nil, _ceu: try EnvironmentResource._rkCeuEquirretangular(cgImage, nil))
    }

    @MainActor convenience public init(skybox skyboxTexture: TextureResource?, specular specularTexture: TextureResource, diffuse diffuseTexture: TextureResource) throws {
        self.init(_nome: nil, _ceu: skyboxTexture ?? specularTexture, _especular: specularTexture, _difusa: diffuseTexture)
    }
}

extension EnvironmentResource {
    public struct SkyboxMode: Hashable, Sendable {
        internal let _rkMantem: Bool
        public static var preserve: EnvironmentResource.SkyboxMode { SkyboxMode(_rkMantem: true) }
        public static var discard: EnvironmentResource.SkyboxMode { SkyboxMode(_rkMantem: false) }
    }
}

// MARK: - camadas de renderização

public struct RenderLayer: Sendable {
    internal let _rkNome: String
    public static var defaultLayer: RenderLayer { RenderLayer(_nome: "default") }
    internal init(_nome: String) { _rkNome = _nome }
    public init(_ rawValue: StaticString) { _rkNome = rawValue.description }
    /// nome vazio não é camada
    public init?(rawValue: String) {
        guard !rawValue.isEmpty else { return nil }
        _rkNome = rawValue
    }
}

extension RenderLayer: CustomStringConvertible {
    public var description: String { _rkNome }
}

extension RenderLayer: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(_rkNome) }
}

extension RenderLayer: Equatable {
    public static func == (lhs: RenderLayer, rhs: RenderLayer) -> Bool { lhs._rkNome == rhs._rkNome }
}

extension RenderLayer {
    public struct Set: Sendable {
        internal var _rkCamadas: Swift.Set<RenderLayer>
        public init() { _rkCamadas = [] }
        public init<S>(_ sequence: S) where S: Sequence, S.Element == RenderLayer { _rkCamadas = Swift.Set(sequence) }
        public var isEmpty: Bool { _rkCamadas.isEmpty }
        public var count: Int { _rkCamadas.count }
        public func contains(_ layer: RenderLayer) -> Bool { _rkCamadas.contains(layer) }
        @discardableResult
        public mutating func insert(_ layer: RenderLayer) -> (inserted: Bool, memberAfterInsert: RenderLayer) { _rkCamadas.insert(layer) }
        @discardableResult
        public mutating func remove(_ layer: RenderLayer) -> RenderLayer? { _rkCamadas.remove(layer) }
    }
}

public struct RenderLayerComponent: Component {
    public var layers: RenderLayer.Set
    public init(layers: RenderLayer.Set) { self.layers = layers }
    public init(_ layers: RenderLayer...) { self.layers = RenderLayer.Set(layers) }
    public init(layer: RenderLayer) { layers = RenderLayer.Set([layer]) }
    public static func __fromCore(_ coreComponent: __ComponentRef) -> RenderLayerComponent { _rkLerComponente(coreComponent, RenderLayerComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: RenderLayerComponent.self) }
    public static let defaultLayer: RenderLayerComponent = RenderLayerComponent(layer: .defaultLayer)
}

// MARK: - decalque PBR

public struct PhysicallyBasedDecalComponent: Component {
    public init(baseColor: PhysicallyBasedMaterial.BaseColor) {
        self.init()
        self.baseColor = baseColor
    }
    public init() {
        receiverEntities = []
        sortOrder = 0
        layers = RenderLayer.Set([.defaultLayer])
        bounds = SIMD3<Float>(1, 1, 1)
    }
    public var baseColor: PhysicallyBasedMaterial.BaseColor?
    public var normal: PhysicallyBasedMaterial.Normal?
    public var roughness: PhysicallyBasedMaterial.Roughness?
    public var metallic: PhysicallyBasedMaterial.Metallic?
    public var specular: PhysicallyBasedMaterial.Specular?
    public var emissive: PhysicallyBasedMaterial.EmissiveColor?
    public var opacity: PhysicallyBasedMaterial.Opacity?
    public var receiverEntities: Set<Entity>
    public var sortOrder: Int32
    public var layers: RenderLayer.Set
    public var bounds: SIMD3<Float>
    public static func __fromCore(_ coreComponent: __ComponentRef) -> PhysicallyBasedDecalComponent { _rkLerComponente(coreComponent, PhysicallyBasedDecalComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: PhysicallyBasedDecalComponent.self) }
}

extension PhysicallyBasedDecalComponent: _ImplicitlyAnimatableBuiltinComponent {}

// MARK: - entrada

public struct InputTargetComponent: Component, Equatable {
    public var isEnabled: Bool
    public var allowedInputTypes: InputTargetComponent.InputType

    public struct InputType: OptionSet {
        public static let direct: InputTargetComponent.InputType = InputType(rawValue: 1 << 0)
        public static let indirect: InputTargetComponent.InputType = InputType(rawValue: 1 << 1)
        public static let all: InputTargetComponent.InputType = InputType(rawValue: (1 << 0) | (1 << 1))
        public init(rawValue: UInt32) { self.rawValue = rawValue }
        public let rawValue: UInt32
        public typealias ArrayLiteralElement = InputTargetComponent.InputType
        public typealias Element = InputTargetComponent.InputType
        public typealias RawValue = UInt32
    }

    public init(allowedInputTypes: InputTargetComponent.InputType = .all) {
        isEnabled = true
        self.allowedInputTypes = allowedInputTypes
    }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> InputTargetComponent { _rkLerComponente(coreComponent, InputTargetComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: InputTargetComponent.self) }
    public static func == (a: InputTargetComponent, b: InputTargetComponent) -> Bool {
        a.isEnabled == b.isEnabled && a.allowedInputTypes == b.allowedInputTypes
    }
}

// MARK: - pós-processamento

public struct ToneMappingComponent: Component {
    public var exposure: Float
    public var toeStrength: Float
    public var toeLength: Float
    public var shoulderStrength: Float
    public var shoulderLength: Float
    public var shoulderAngle: Float
    public init(exposure: Float = 0.0, toeStrength: Float = 0.25, toeLength: Float = 0.37, shoulderStrength: Float = 1.0, shoulderLength: Float = 0.7, shoulderAngle: Float = 1.0) {
        self.exposure = exposure
        self.toeStrength = toeStrength
        self.toeLength = toeLength
        self.shoulderStrength = shoulderStrength
        self.shoulderLength = shoulderLength
        self.shoulderAngle = shoulderAngle
    }
}

extension ToneMappingComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> ToneMappingComponent { _rkLerComponente(coreComponent, ToneMappingComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: ToneMappingComponent.self) }
}

extension ToneMappingComponent: _ImplicitlyAnimatableBuiltinComponent {}

public struct BloomComponent: Component {
    public struct BloomScope: Sendable, Equatable {
        internal let _rkHierarquico: Bool
        public static let hierarchical: BloomComponent.BloomScope = BloomScope(_rkHierarquico: true)
        public static let unbounded: BloomComponent.BloomScope = BloomScope(_rkHierarquico: false)
        public static func == (a: BloomComponent.BloomScope, b: BloomComponent.BloomScope) -> Bool { a._rkHierarquico == b._rkHierarquico }
    }
    public init() { scope = .unbounded }
    public init(scope: BloomComponent.BloomScope = .unbounded) { self.scope = scope }
    public var scope: BloomComponent.BloomScope
}

extension BloomComponent {
    @preconcurrency @MainActor public static func __fromCore(_ coreComponent: __ComponentRef) -> BloomComponent { _rkLerComponente(coreComponent, BloomComponent.self) }
    @preconcurrency @MainActor public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: BloomComponent.self) }
}

public struct BloomOptionsComponent: Component {
    public init() {
        strength = 0.25
        threshold = 1
        blurRadius = 6
    }
    public var strength: Float
    public var threshold: Float
    public var blurRadius: Float
}

extension BloomOptionsComponent {
    @preconcurrency @MainActor public static func __fromCore(_ coreComponent: __ComponentRef) -> BloomOptionsComponent { _rkLerComponente(coreComponent, BloomOptionsComponent.self) }
    @preconcurrency @MainActor public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: BloomOptionsComponent.self) }
}

extension BloomOptionsComponent: _ImplicitlyAnimatableBuiltinComponent {}

// MARK: - câmeras

public struct OrthographicCameraComponent: Component, Equatable {
    public var near: Float
    public var far: Float
    public var scale: Float
    public var scaleDirection: CameraFieldOfViewOrientation
    public init() {
        near = 0.01
        far = 1000
        scale = 1
        scaleDirection = .vertical
    }
    public static func __fromCore(_ coreComponent: __ComponentRef) -> OrthographicCameraComponent { _rkLerComponente(coreComponent, OrthographicCameraComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: OrthographicCameraComponent.self) }
    public static func == (a: OrthographicCameraComponent, b: OrthographicCameraComponent) -> Bool {
        a.near == b.near && a.far == b.far && a.scale == b.scale && a.scaleDirection == b.scaleDirection
    }
}

public struct ProjectiveTransformCameraComponent: Component, Equatable {
    public var transform: float4x4
    public init(projectionMatrix: float4x4) { transform = projectionMatrix }
    public static func __fromCore(_ coreComponent: __ComponentRef) -> ProjectiveTransformCameraComponent { _rkLerComponente(coreComponent, ProjectiveTransformCameraComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: ProjectiveTransformCameraComponent.self) }
    public static func == (a: ProjectiveTransformCameraComponent, b: ProjectiveTransformCameraComponent) -> Bool { a.transform == b.transform }
}

// MARK: - reverberação

public struct Reverb: Hashable, Sendable {
    internal enum _Tipo: Hashable, Sendable {
        case anecoico
        case predefinido(Reverb.Preset)
        case simulado(_RKReverbSimulada)
    }
    internal let _rkTipo: _Tipo
    public static let anechoic: Reverb = Reverb(_rkTipo: .anecoico)
    public static func preset(_ preset: Reverb.Preset) -> Reverb { Reverb(_rkTipo: .predefinido(preset)) }
}

extension Reverb {
    public struct Preset: Hashable, Sendable {
        internal let _rkNome: String
        public static let outside: Reverb.Preset = Preset(_rkNome: "outside")
        public static let concertHall: Reverb.Preset = Preset(_rkNome: "concertHall")
        public static let veryLargeRoom: Reverb.Preset = Preset(_rkNome: "veryLargeRoom")
        public static let largeRoom: Reverb.Preset = Preset(_rkNome: "largeRoom")
        public static let largeRoomTreated: Reverb.Preset = Preset(_rkNome: "largeRoomTreated")
        public static let mediumRoomDry: Reverb.Preset = Preset(_rkNome: "mediumRoomDry")
        public static let mediumRoomTreated: Reverb.Preset = Preset(_rkNome: "mediumRoomTreated")
        public static let smallRoomBright: Reverb.Preset = Preset(_rkNome: "smallRoomBright")
        public static let smallRoom: Reverb.Preset = Preset(_rkNome: "smallRoom")
        public static let verySmallRoomBright: Reverb.Preset = Preset(_rkNome: "verySmallRoomBright")
    }
}

public struct ReverbComponent: Component, Hashable, Sendable {
    public var reverb: Reverb
    public init(reverb: Reverb) { self.reverb = reverb }
}

extension ReverbComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> ReverbComponent { _rkLerComponente(coreComponent, ReverbComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: ReverbComponent.self) }
}

// MARK: - HoverEffectComponent

public struct HoverEffectComponent: Component {
    public struct HoverEffect {
        internal enum _Tipo {
            case holofote(HoverEffectComponent.SpotlightHoverEffectStyle)
            case destaque(HoverEffectComponent.HighlightHoverEffectStyle)
            case shader(HoverEffectComponent.ShaderHoverEffectInputs)
        }
        internal var _rkTipo: _Tipo
        internal var _rkGrupo: HoverEffectComponent.GroupID?

        public static func spotlight(_ style: HoverEffectComponent.SpotlightHoverEffectStyle) -> HoverEffectComponent.HoverEffect { HoverEffect(_rkTipo: .holofote(style), _rkGrupo: nil) }
        public static func highlight(_ style: HoverEffectComponent.HighlightHoverEffectStyle) -> HoverEffectComponent.HoverEffect { HoverEffect(_rkTipo: .destaque(style), _rkGrupo: nil) }
        public static func shader(_ inputs: HoverEffectComponent.ShaderHoverEffectInputs) -> HoverEffectComponent.HoverEffect { HoverEffect(_rkTipo: .shader(inputs), _rkGrupo: nil) }

        public var groupID: HoverEffectComponent.GroupID? {
            get { _rkGrupo }
            set { _rkGrupo = newValue }
        }

        public static func spotlight(_ style: HoverEffectComponent.SpotlightHoverEffectStyle, groupID: HoverEffectComponent.GroupID) -> HoverEffectComponent.HoverEffect { HoverEffect(_rkTipo: .holofote(style), _rkGrupo: groupID) }
        public static func highlight(_ style: HoverEffectComponent.HighlightHoverEffectStyle, groupID: HoverEffectComponent.GroupID) -> HoverEffectComponent.HoverEffect { HoverEffect(_rkTipo: .destaque(style), _rkGrupo: groupID) }
        public static func shader(_ inputs: HoverEffectComponent.ShaderHoverEffectInputs, groupID: HoverEffectComponent.GroupID) -> HoverEffectComponent.HoverEffect { HoverEffect(_rkTipo: .shader(inputs), _rkGrupo: groupID) }
    }

    internal var _rkEfeito: HoverEffectComponent.HoverEffect

    public var hoverEffect: HoverEffectComponent.HoverEffect {
        get { _rkEfeito }
        set { _rkEfeito = newValue }
    }

    public enum OpacityFunction: Hashable, Sendable {
        case full
        case mask
        case blend
    }

    public struct SpotlightHoverEffectStyle: Equatable {
        public static let `default`: HoverEffectComponent.SpotlightHoverEffectStyle = SpotlightHoverEffectStyle(color: nil, strength: 1, opacityFunction: .full)
        @_spi(RealityKit) public var _color: CGColor
        public var strength: Float
        public var opacityFunction: HoverEffectComponent.OpacityFunction
        /// a cor nula é o branco do sistema (o mesmo padrão do RealityKit)
        @_spi(RealityKit) public init(color: CGColor?, strength: Float, opacityFunction: HoverEffectComponent.OpacityFunction) {
            _color = color ?? _rkCor(1, 1, 1, 1)
            self.strength = strength
            self.opacityFunction = opacityFunction
        }
        public static func == (a: HoverEffectComponent.SpotlightHoverEffectStyle, b: HoverEffectComponent.SpotlightHoverEffectStyle) -> Bool {
            _rkCoresIguais(a._color, b._color) && a.strength == b.strength && a.opacityFunction == b.opacityFunction
        }
    }

    public struct HighlightHoverEffectStyle: Equatable {
        public static let `default`: HoverEffectComponent.HighlightHoverEffectStyle = HighlightHoverEffectStyle(color: nil, strength: 1, opacityFunction: .full)
        @_spi(RealityKit) public var _color: CGColor
        public var strength: Float
        public var opacityFunction: HoverEffectComponent.OpacityFunction
        @_spi(RealityKit) public init(color: CGColor?, strength: Float, opacityFunction: HoverEffectComponent.OpacityFunction) {
            _color = color ?? _rkCor(1, 1, 1, 1)
            self.strength = strength
            self.opacityFunction = opacityFunction
        }
        public static func == (a: HoverEffectComponent.HighlightHoverEffectStyle, b: HoverEffectComponent.HighlightHoverEffectStyle) -> Bool {
            _rkCoresIguais(a._color, b._color) && a.strength == b.strength && a.opacityFunction == b.opacityFunction
        }
    }

    public struct ShaderHoverEffectInputs: Equatable {
        public static let `default`: HoverEffectComponent.ShaderHoverEffectInputs = ShaderHoverEffectInputs(fadeInDuration: 0.2, fadeOutDuration: 0.1)
        internal var _rkEntrada: TimeInterval
        internal var _rkSaida: TimeInterval
        public var fadeInDuration: TimeInterval {
            get { _rkEntrada }
            set { _rkEntrada = Swift.max(0, newValue) }
        }
        public var fadeOutDuration: TimeInterval {
            get { _rkSaida }
            set { _rkSaida = Swift.max(0, newValue) }
        }
        public init(fadeInDuration: TimeInterval, fadeOutDuration: TimeInterval) {
            _rkEntrada = Swift.max(0, fadeInDuration)
            _rkSaida = Swift.max(0, fadeOutDuration)
        }
        public static func == (a: HoverEffectComponent.ShaderHoverEffectInputs, b: HoverEffectComponent.ShaderHoverEffectInputs) -> Bool {
            a._rkEntrada == b._rkEntrada && a._rkSaida == b._rkSaida
        }
    }

    public init() { _rkEfeito = .spotlight(.default) }
    public init(_ hoverEffect: HoverEffectComponent.HoverEffect) { _rkEfeito = hoverEffect }
}

extension HoverEffectComponent {
    public struct GroupID: Hashable, Sendable {
        internal let _rkID: UUID
        public init() { _rkID = UUID() }
    }
}

extension HoverEffectComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> HoverEffectComponent { _rkLerComponente(coreComponent, HoverEffectComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: HoverEffectComponent.self) }
}
