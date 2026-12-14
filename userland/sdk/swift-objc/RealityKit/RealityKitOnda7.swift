// mOS — overlay RealityKit, onda 7. No SDK da Apple o RealityKit reexporta o RealityFoundation e acrescenta o que
// depende do AppKit: os tipos de cor NSColor das luzes e dos materiais, o MaterialColorParameter, a cor e a
// temporização das partículas com os presets, a fonte NSFont das malhas de texto e o carregamento de texturas por nome.
// Assinaturas copiadas do .swiftinterface do SDK (macOS 27.2). Compilar com -module-name RealityKit,
// -import-underlying-module (include/RealityKit_mos.h) e com o RealityFoundation.swiftmodule visível.
// Ficam de fora: ARView (a vista com o motor de renderização), MultipeerConnectivityService, AccessibilityEvents,
// HoverEffectComponent, TextComponent.edgeInsets, CustomMaterial e MeshResource.generateText, que dependem de tipos que o
// RealityFoundation do mOS ainda não tem (motor, MCSession, AccessibilityComponent, malha de texto).
@_exported import RealityFoundation
@_spi(RealityKit) import RealityFoundation
import Foundation
import Darwin
import CoreGraphics
import simd

// MARK: - conversão NSColor <-> CGColor

internal func _rkCGColor(_ c: NSColor) -> CGColor {
    CGColor(srgbRed: c.redComponent, green: c.greenComponent, blue: c.blueComponent, alpha: c.alphaComponent)
}

internal func _rkNSColor(_ c: CGColor) -> NSColor {
    let v = c.components ?? [c.alpha]
    switch v.count {
    case 0: return NSColor(srgbRed: 0, green: 0, blue: 0, alpha: c.alpha)
    case 1, 2:
        // cinza (e alfa)
        return NSColor(srgbRed: v[0], green: v[0], blue: v[0], alpha: c.alpha)
    default:
        return NSColor(srgbRed: v[0], green: v[1], blue: v[2], alpha: c.alpha)
    }
}

internal func _rkRGBA(_ c: NSColor) -> SIMD4<Float> {
    SIMD4<Float>(Float(c.redComponent), Float(c.greenComponent), Float(c.blueComponent), Float(c.alphaComponent))
}

internal func _rkNSColor(_ v: SIMD4<Float>) -> NSColor {
    NSColor(srgbRed: CGFloat(v.x), green: CGFloat(v.y), blue: CGFloat(v.z), alpha: CGFloat(v.w))
}

// MARK: - Luzes

@available(macOS 10.15, *)
extension DirectionalLightComponent {
    public typealias Color = NSColor

    public var color: DirectionalLightComponent.Color {
        get { _rkNSColor(__color) }
        set { __color = _rkCGColor(newValue) }
    }

    public init(color: DirectionalLightComponent.Color = .white, intensity: Float = 2145.7078, isRealWorldProxy: Bool = false) {
        self.init(__cgColor: _rkCGColor(color), intensity: intensity, isRealWorldProxy: isRealWorldProxy)
    }
}

@available(macOS 10.15, *)
extension PointLightComponent {
    public typealias Color = NSColor

    public var color: PointLightComponent.Color {
        get { _rkNSColor(__color) }
        set { __color = _rkCGColor(newValue) }
    }

    public init(color: PointLightComponent.Color = .white, intensity: Float = 26963.76, attenuationRadius: Float = 10.0) {
        self.init(cgColor: _rkCGColor(color), intensity: intensity, attenuationRadius: attenuationRadius)
    }
}

@available(macOS 15.0, *)
extension PointLightComponent {
    public init(color: PointLightComponent.Color = .white, intensity: Float = 26963.76, attenuationRadius: Float = 10.0, attenuationFalloffExponent: Float = 2.0) {
        self.init(cgColor: _rkCGColor(color), intensity: intensity, attenuationRadius: attenuationRadius)
        self.attenuationFalloffExponent = attenuationFalloffExponent
    }
}

@available(macOS 10.15, *)
extension SpotLightComponent {
    public typealias Color = NSColor

    public var color: SpotLightComponent.Color {
        get { _rkNSColor(__color) }
        set { __color = _rkCGColor(newValue) }
    }

    public init(color: SpotLightComponent.Color = .white, intensity: Float = 6740.94, innerAngleInDegrees: Float = 45.0, outerAngleInDegrees: Float = 60.0, attenuationRadius: Float = 10.0) {
        self.init(__cgColor: _rkCGColor(color), intensity: intensity, innerAngleInDegrees: innerAngleInDegrees, outerAngleInDegrees: outerAngleInDegrees, attenuationRadius: attenuationRadius)
    }
}

@available(macOS 15.0, *)
extension SpotLightComponent {
    public init(color: SpotLightComponent.Color = .white, intensity: Float = 6740.94, innerAngleInDegrees: Float = 45.0, outerAngleInDegrees: Float = 60.0, attenuationRadius: Float = 10.0, attenuationFalloffExponent: Float = 2.0) {
        self.init(__cgColor: _rkCGColor(color), intensity: intensity, innerAngleInDegrees: innerAngleInDegrees, outerAngleInDegrees: outerAngleInDegrees, attenuationRadius: attenuationRadius)
        self.attenuationFalloffExponent = attenuationFalloffExponent
    }
}

// MARK: - Materiais

@available(macOS 10.15, *)
extension Material {
    public typealias Color = NSColor
}

@available(macOS 10.15, *)
public enum MaterialColorParameter: _ExpressibleByColorLiteral, Hashable {
    case color(NSColor)
    case texture(TextureResource)

    public init(_colorLiteralRed red: Float, green: Float, blue: Float, alpha: Float) {
        self = .color(NSColor(srgbRed: CGFloat(red), green: CGFloat(green), blue: CGFloat(blue), alpha: CGFloat(alpha)))
    }

    public static func == (lhs: MaterialColorParameter, rhs: MaterialColorParameter) -> Bool {
        switch (lhs, rhs) {
        case let (.color(a), .color(b)): return _rkRGBA(a) == _rkRGBA(b)
        case let (.texture(a), .texture(b)): return a === b
        default: return false
        }
    }

    public func hash(into hasher: inout Hasher) {
        switch self {
        case .color(let c):
            hasher.combine(0)
            hasher.combine(_rkRGBA(c))
        case .texture(let t):
            hasher.combine(1)
            hasher.combine(ObjectIdentifier(t))
        }
    }

    internal init(_ p: __MaterialColorParameter) {
        switch p {
        case .color(let c): self = .color(_rkNSColor(c))
        case .texture(let t): self = .texture(t)
        }
    }

    internal var _nucleo: __MaterialColorParameter {
        switch self {
        case .color(let c): return .color(_rkCGColor(c))
        case .texture(let t): return .texture(t)
        }
    }
}

@available(macOS 10.15, *)
extension SimpleMaterial {
    @available(macOS, deprecated: 12.0, renamed: "color")
    public var tintColor: NSColor {
        get { _rkNSColor(__tintColor) }
        set { __tintColor = _rkCGColor(newValue) }
    }

    @available(macOS, deprecated: 12.0, renamed: "color")
    public var baseColor: MaterialColorParameter {
        get { MaterialColorParameter(__baseColor) }
        set { __baseColor = newValue._nucleo }
    }

    public init(color: SimpleMaterial.Color, roughness: MaterialScalarParameter = 0.0, isMetallic: Bool) {
        self.init()
        __tintColor = _rkCGColor(color)
        self.roughness = roughness
        self.metallic = MaterialScalarParameter(floatLiteral: isMetallic ? 1.0 : 0.0)
    }
}

@available(macOS 10.15, *)
extension UnlitMaterial {
    @available(macOS, deprecated: 12.0, renamed: "color")
    public var tintColor: NSColor {
        get { _rkNSColor(__tintColor) }
        set { __tintColor = _rkCGColor(newValue) }
    }

    @available(macOS, deprecated: 12.0, renamed: "color")
    public var baseColor: MaterialColorParameter {
        get { MaterialColorParameter(__baseColor) }
        set { __baseColor = newValue._nucleo }
    }

    public init(color: NSColor) {
        self.init()
        __tintColor = _rkCGColor(color)
    }
}

@available(macOS 15.0, *)
extension UnlitMaterial {
    public init(color: NSColor, applyPostProcessToneMap: Bool) {
        self.init(applyPostProcessToneMap: applyPostProcessToneMap)
        __tintColor = _rkCGColor(color)
    }
}

@available(macOS 15.0, *)
extension MaterialParameters.Value {
    public var colorValue: NSColor? {
        if case .color(let c) = self { return _rkNSColor(c) }
        return nil
    }

    public static func color(_ color: NSColor) -> MaterialParameters.Value {
        .color(_rkCGColor(color))
    }
}

@available(macOS 12.0, *)
extension PhysicallyBasedMaterial.BaseColor {
    public init(tint: NSColor = .white, texture: MaterialParameters.Texture? = nil) {
        self.init(__tint: _rkCGColor(tint), texture: texture)
    }

    public var tint: NSColor {
        get { _rkNSColor(__tint) }
        set { __tint = _rkCGColor(newValue) }
    }
}

@available(macOS 12.0, *)
extension PhysicallyBasedMaterial.EmissiveColor {
    public init(color: NSColor = .black, texture: MaterialParameters.Texture? = nil) {
        self.init(__color: _rkCGColor(color), texture: texture)
    }

    public var color: NSColor {
        get { _rkNSColor(__color) }
        set { __color = _rkCGColor(newValue) }
    }
}

@available(macOS 12.0, *)
extension PhysicallyBasedMaterial.SheenColor {
    public init(tint: NSColor = .white, texture: MaterialParameters.Texture? = nil) {
        self.init(__tint: _rkCGColor(tint), texture: texture)
    }

    public var tint: NSColor {
        get { _rkNSColor(__tint) }
        set { __tint = _rkCGColor(newValue) }
    }
}

// MARK: - Malhas de texto e texturas

@available(macOS 10.15, *)
extension MeshResource {
    public typealias Font = NSFont
}

/// acha um recurso de imagem no pacote: o nome pode trazer a extensão ou não
internal func _rkURLDaImagem(_ nome: String, _ pacote: Bundle?) throws -> URL {
    let b = pacote ?? Bundle.main
    guard let rp = b.resourcePath, let c = rp.utf8String else {
        throw _RKErroKit("TextureResource: o pacote não tem pasta de recursos")
    }
    let base = String(cString: c)
    for ext in ["", ".png", ".jpg", ".jpeg", ".heic", ".exr", ".hdr", ".ktx", ".tiff"] {
        let caminho = base + "/" + nome + ext
        if access(caminho, F_OK) == 0 { return URL(fileURLWithPath: caminho) }
    }
    throw _RKErroKit("TextureResource: recurso '\(nome)' não encontrado no pacote")
}

internal struct _RKErroKit: LocalizedError {
    internal let mensagem: String
    internal init(_ mensagem: String) { self.mensagem = mensagem }
    internal var errorDescription: String? { mensagem }
}

@available(macOS 10.15, *)
extension TextureResource {
    @available(*, noasync, message: "Synchronous loading APIs block the main actor and should not be used in async contexts.  Use init(...) async instead")
    @MainActor public static func load(named name: String, in bundle: Bundle? = nil) throws -> TextureResource {
        try load(contentsOf: try _rkURLDaImagem(name, bundle), withName: name)
    }

    @available(macOS, introduced: 10.15, deprecated: 15.0, renamed: "init(named:in:)")
    @MainActor public static func loadAsync(named name: String, in bundle: Bundle? = nil) -> LoadRequest<TextureResource> {
        LoadRequest(__result: Result { try load(contentsOf: try _rkURLDaImagem(name, bundle), withName: name) })
    }
}

@available(macOS 12.0, *)
extension TextureResource {
    @available(*, noasync, message: "Synchronous loading APIs block the main actor and should not be used in async contexts.  Use init(...) async instead")
    @MainActor public static func load(named name: String, in bundle: Bundle? = nil, options: TextureResource.CreateOptions) throws -> TextureResource {
        try load(contentsOf: try _rkURLDaImagem(name, bundle), withName: name, options: options)
    }

    @available(macOS, introduced: 12.0, deprecated: 15.0, renamed: "init(named:in:options:)")
    @MainActor public static func loadAsync(named name: String, in bundle: Bundle? = nil, options: TextureResource.CreateOptions) -> LoadRequest<TextureResource> {
        LoadRequest(__result: Result { try load(contentsOf: try _rkURLDaImagem(name, bundle), withName: name, options: options) })
    }
}

// MARK: - Partículas: cor

@available(macOS 15.0, *)
extension ParticleEmitterComponent.ParticleEmitter {
    public typealias Color = NSColor

    public enum ParticleColor: Equatable {
        public enum ColorValue: Equatable {
            case single(ParticleEmitterComponent.ParticleEmitter.Color)
            case random(a: ParticleEmitterComponent.ParticleEmitter.Color, b: ParticleEmitterComponent.ParticleEmitter.Color)

            public static func == (a: ParticleEmitterComponent.ParticleEmitter.ParticleColor.ColorValue, b: ParticleEmitterComponent.ParticleEmitter.ParticleColor.ColorValue) -> Bool {
                switch (a, b) {
                case let (.single(x), .single(y)): return _rkRGBA(x) == _rkRGBA(y)
                case let (.random(x1, x2), .random(y1, y2)): return _rkRGBA(x1) == _rkRGBA(y1) && _rkRGBA(x2) == _rkRGBA(y2)
                default: return false
                }
            }

            internal var _aleatoria: Bool {
                if case .random = self { return true }
                return false
            }

            internal var _par: (SIMD4<Float>, SIMD4<Float>) {
                switch self {
                case .single(let c): return (_rkRGBA(c), _rkRGBA(c))
                case .random(let a, let b): return (_rkRGBA(a), _rkRGBA(b))
                }
            }

            internal init(_aleatoria: Bool, _ a: SIMD4<Float>, _ b: SIMD4<Float>) {
                self = _aleatoria ? .random(a: _rkNSColor(a), b: _rkNSColor(b)) : .single(_rkNSColor(a))
            }
        }

        case constant(ParticleEmitterComponent.ParticleEmitter.ParticleColor.ColorValue)
        case evolving(start: ParticleEmitterComponent.ParticleEmitter.ParticleColor.ColorValue, end: ParticleEmitterComponent.ParticleEmitter.ParticleColor.ColorValue)

        public static func == (a: ParticleEmitterComponent.ParticleEmitter.ParticleColor, b: ParticleEmitterComponent.ParticleEmitter.ParticleColor) -> Bool {
            switch (a, b) {
            case let (.constant(x), .constant(y)): return x == y
            case let (.evolving(x1, x2), .evolving(y1, y2)): return x1 == y1 && x2 == y2
            default: return false
            }
        }
    }

    public var color: ParticleEmitterComponent.ParticleEmitter.ParticleColor {
        get {
            let g = __cor
            let c = g.cores.count >= 4 ? g.cores : Array(repeating: SIMD4<Float>(1, 1, 1, 1), count: 4)
            let inicio = ParticleColor.ColorValue(_aleatoria: g.inicioAleatorio, c[0], c[1])
            guard g.evolui else { return .constant(inicio) }
            return .evolving(start: inicio, end: ParticleColor.ColorValue(_aleatoria: g.fimAleatorio, c[2], c[3]))
        }
        set {
            switch newValue {
            case .constant(let v):
                let (a, b) = v._par
                __cor = __RKCorParticula(evolui: false, inicioAleatorio: v._aleatoria, fimAleatorio: v._aleatoria, cores: [a, b, a, b])
            case .evolving(let s, let e):
                let (a, b) = s._par
                let (c, d) = e._par
                __cor = __RKCorParticula(evolui: true, inicioAleatorio: s._aleatoria, fimAleatorio: e._aleatoria, cores: [a, b, c, d])
            }
        }
    }
}

// MARK: - Partículas: temporização

@available(macOS 15.0, *)
extension ParticleEmitterComponent {
    public enum Timing: Equatable, Codable {
        case once(warmUp: TimeInterval? = nil, emit: ParticleEmitterComponent.Timing.VariableDuration)
        case repeating(warmUp: TimeInterval? = nil, emit: ParticleEmitterComponent.Timing.VariableDuration, idle: ParticleEmitterComponent.Timing.VariableDuration? = nil)

        public struct VariableDuration: Equatable, Codable {
            public let duration: TimeInterval
            public let variation: TimeInterval?

            public init(duration: TimeInterval, variation: TimeInterval? = nil) {
                self.duration = Swift.max(0, duration)
                self.variation = variation
            }
        }
    }

    public var timing: ParticleEmitterComponent.Timing {
        get {
            let t = __temporizacao
            let emit = Timing.VariableDuration(duration: t.emissao, variation: t.emissaoVariacao)
            guard t.repete else { return .once(warmUp: t.aquecimento, emit: emit) }
            let idle = t.ocioso.map { Timing.VariableDuration(duration: $0, variation: t.ociosoVariacao) }
            return .repeating(warmUp: t.aquecimento, emit: emit, idle: idle)
        }
        set {
            switch newValue {
            case let .once(w, e):
                __temporizacao = __RKTemporizacao(repete: false, aquecimento: w, emissao: e.duration, emissaoVariacao: e.variation, ocioso: nil, ociosoVariacao: nil)
            case let .repeating(w, e, i):
                __temporizacao = __RKTemporizacao(repete: true, aquecimento: w, emissao: e.duration, emissaoVariacao: e.variation, ocioso: i?.duration, ociosoVariacao: i?.variation)
            }
        }
    }
}

// MARK: - Partículas: presets

@available(macOS 15.0, *)
extension ParticleEmitterComponent {
    public struct Presets {}
}

/// monta um preset a partir do componente padrão
internal func _rkPreset(_ ajuste: (inout ParticleEmitterComponent) -> Void) -> ParticleEmitterComponent {
    var c = ParticleEmitterComponent()
    ajuste(&c)
    return c
}

internal func _rkCorRGB(_ r: CGFloat, _ g: CGFloat, _ b: CGFloat, _ a: CGFloat = 1) -> NSColor {
    NSColor(srgbRed: r, green: g, blue: b, alpha: a)
}

@available(macOS 15.0, *)
extension ParticleEmitterComponent.Presets {
    /// fogos: rajadas que sobem e se abrem em faíscas coloridas
    public static var fireworks: ParticleEmitterComponent {
        _rkPreset { c in
            c.emitterShape = .point
            c.birthLocation = .surface
            c.birthDirection = .local
            c.emissionDirection = SIMD3<Float>(0, 1, 0)
            c.speed = 1.4
            c.speedVariation = 0.1
            c.timing = .repeating(warmUp: nil, emit: .init(duration: 1), idle: .init(duration: 1))
            c.spawnOccasion = .onDeath
            c.spawnVelocityFactor = 1
            c.spawnSpreadFactor = .pi
            c.mainEmitter.birthRate = 2
            c.mainEmitter.lifeSpan = 1
            c.mainEmitter.size = 0.02
            c.mainEmitter.acceleration = SIMD3<Float>(0, -0.3, 0)
            c.mainEmitter.blendMode = .additive
            c.mainEmitter.color = .constant(.single(_rkCorRGB(1, 0.9, 0.6)))
            var faisca = ParticleEmitterComponent.ParticleEmitter()
            faisca.birthRate = 2000
            faisca.lifeSpan = 1.2
            faisca.lifeSpanVariation = 0.3
            faisca.size = 0.01
            faisca.acceleration = SIMD3<Float>(0, -0.8, 0)
            faisca.dampingFactor = 1.5
            faisca.blendMode = .additive
            faisca.opacityCurve = .linearFadeOut
            faisca.color = .evolving(start: .random(a: _rkCorRGB(1, 0.3, 0.2), b: _rkCorRGB(0.3, 0.6, 1)), end: .single(_rkCorRGB(1, 0.8, 0.4, 0)))
            c.spawnedEmitter = faisca
        }
    }

    /// impacto: uma rajada curta de fragmentos a partir de um ponto
    public static var impact: ParticleEmitterComponent {
        _rkPreset { c in
            c.emitterShape = .sphere
            c.emitterShapeSize = SIMD3<Float>(repeating: 0.05)
            c.birthDirection = .normal
            c.speed = 0.8
            c.speedVariation = 0.3
            c.timing = .once(warmUp: nil, emit: .init(duration: 0.1))
            c.burstCount = 120
            c.mainEmitter.birthRate = 1200
            c.mainEmitter.lifeSpan = 0.6
            c.mainEmitter.lifeSpanVariation = 0.2
            c.mainEmitter.size = 0.015
            c.mainEmitter.dampingFactor = 3
            c.mainEmitter.acceleration = SIMD3<Float>(0, -1, 0)
            c.mainEmitter.opacityCurve = .quickFadeInOut
            c.mainEmitter.color = .evolving(start: .single(_rkCorRGB(1, 0.95, 0.8)), end: .single(_rkCorRGB(0.5, 0.45, 0.4, 0)))
        }
    }

    /// magia: brilho suave que sobe em espiral
    public static var magic: ParticleEmitterComponent {
        _rkPreset { c in
            c.emitterShape = .cylinder
            c.emitterShapeSize = SIMD3<Float>(0.2, 0.05, 0.2)
            c.birthLocation = .volume
            c.speed = 0.1
            c.speedVariation = 0.05
            c.mainEmitter.birthRate = 300
            c.mainEmitter.lifeSpan = 2
            c.mainEmitter.lifeSpanVariation = 0.5
            c.mainEmitter.size = 0.01
            c.mainEmitter.sizeVariation = 0.005
            c.mainEmitter.vortexStrength = 1
            c.mainEmitter.vortexDirection = SIMD3<Float>(0, 1, 0)
            c.mainEmitter.noiseStrength = 0.1
            c.mainEmitter.blendMode = .additive
            c.mainEmitter.opacityCurve = .gradualFadeInOut
            c.mainEmitter.color = .evolving(start: .random(a: _rkCorRGB(0.6, 0.4, 1), b: _rkCorRGB(0.3, 0.8, 1)), end: .single(_rkCorRGB(1, 1, 1, 0)))
        }
    }

    /// chuva: gotas finas e esticadas que caem de um plano
    public static var rain: ParticleEmitterComponent {
        _rkPreset { c in
            c.emitterShape = .plane
            c.emitterShapeSize = SIMD3<Float>(2, 0, 2)
            c.birthDirection = .world
            c.emissionDirection = SIMD3<Float>(0, -1, 0)
            c.speed = 4
            c.speedVariation = 0.5
            c.mainEmitter.birthRate = 2000
            c.mainEmitter.lifeSpan = 1
            c.mainEmitter.size = 0.003
            c.mainEmitter.stretchFactor = 8
            c.mainEmitter.billboardMode = .billboardYAligned
            c.mainEmitter.acceleration = SIMD3<Float>(0, -9.8, 0)
            c.mainEmitter.opacityCurve = .constant
            c.mainEmitter.color = .constant(.single(_rkCorRGB(0.7, 0.8, 0.95, 0.6)))
        }
    }

    /// neve: flocos que caem devagar, levados por ruído
    public static var snow: ParticleEmitterComponent {
        _rkPreset { c in
            c.emitterShape = .plane
            c.emitterShapeSize = SIMD3<Float>(2, 0, 2)
            c.birthDirection = .world
            c.emissionDirection = SIMD3<Float>(0, -1, 0)
            c.speed = 0.2
            c.speedVariation = 0.1
            c.mainEmitter.birthRate = 400
            c.mainEmitter.lifeSpan = 5
            c.mainEmitter.lifeSpanVariation = 1
            c.mainEmitter.size = 0.01
            c.mainEmitter.sizeVariation = 0.005
            c.mainEmitter.acceleration = SIMD3<Float>(0, -0.1, 0)
            c.mainEmitter.noiseStrength = 0.2
            c.mainEmitter.noiseScale = 1
            c.mainEmitter.angularSpeed = 0.5
            c.mainEmitter.angularSpeedVariation = 0.5
            c.mainEmitter.opacityCurve = .gradualFadeInOut
            c.mainEmitter.color = .constant(.single(_rkCorRGB(1, 1, 1, 0.9)))
        }
    }

    /// faíscas: centelhas rápidas que caem com a gravidade
    public static var sparks: ParticleEmitterComponent {
        _rkPreset { c in
            c.emitterShape = .point
            c.birthDirection = .local
            c.emissionDirection = SIMD3<Float>(0, 1, 0)
            c.speed = 1.2
            c.speedVariation = 0.4
            c.mainEmitter.birthRate = 400
            c.mainEmitter.spreadingAngle = .pi / 4
            c.mainEmitter.lifeSpan = 0.8
            c.mainEmitter.lifeSpanVariation = 0.3
            c.mainEmitter.size = 0.004
            c.mainEmitter.stretchFactor = 3
            c.mainEmitter.acceleration = SIMD3<Float>(0, -4, 0)
            c.mainEmitter.blendMode = .additive
            c.mainEmitter.opacityCurve = .linearFadeOut
            c.mainEmitter.color = .evolving(start: .single(_rkCorRGB(1, 0.9, 0.5)), end: .single(_rkCorRGB(1, 0.3, 0.05, 0)))
        }
    }
}
