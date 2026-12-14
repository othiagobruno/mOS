// mOS — RealityKit, onda 12: acessibilidade das entidades (AccessibilityEvents, as propriedades de Entity sobre o
// AccessibilityComponent e o __EntityAccessibilityWrapper), as variantes com NSColor do HoverEffectComponent e do
// CustomMaterial, TextComponent.edgeInsets, TextureResource(named:in:) assíncrono, ARKitAnchorComponent e o
// DirectionalLightComponent(color:intensity:). Assinaturas do .swiftinterface do SDK (macOS 27.2).
// Fica de fora: Entity.accessibilityCustomContent (o AccessibilityComponent.CustomContent depende do framework
// Accessibility, que o RealityFoundation do mOS não importa) e MeshResource.generateText (sem malha de texto no
// RealityFoundation do mOS).
@_spi(RealityKit) import RealityFoundation
import Foundation
import CoreGraphics
import simd

// MARK: - AccessibilityEvents

@available(macOS 13.0, *)
public enum AccessibilityEvents {
    /// a tecnologia assistiva ativou a entidade
    public struct Activate: Event {
        public var entity: Entity
        public init(entity: Entity) { self.entity = entity }
    }

    public struct Increment: Event {
        public var entity: Entity
        public init(entity: Entity) { self.entity = entity }
    }

    public struct Decrement: Event {
        public var entity: Entity
        public init(entity: Entity) { self.entity = entity }
    }

    /// uma das accessibilityCustomActions foi escolhida; key é o nome da ação
    public struct CustomAction: Event {
        public var key: LocalizedStringResource
        public var entity: Entity
        public init(key: LocalizedStringResource, entity: Entity) {
            self.key = key
            self.entity = entity
        }
    }
}

// MARK: - Entity: acessibilidade

@available(macOS 13.0, *)
extension Entity {
    /// lê do AccessibilityComponent; escrever cria o componente e marca a entidade como elemento de acessibilidade
    internal func _rkMudarAcessibilidade(_ corpo: (inout AccessibilityComponent) -> Void) {
        var c = components[AccessibilityComponent.self] ?? {
            var n = AccessibilityComponent()
            n.isAccessibilityElement = true
            return n
        }()
        corpo(&c)
        components.set(c)
    }

    public var accessibilityLabelKey: LocalizedStringResource? {
        get { components[AccessibilityComponent.self]?.label }
        set { _rkMudarAcessibilidade { $0.label = newValue } }
    }

    public var accessibilityValue: LocalizedStringResource? {
        get { components[AccessibilityComponent.self]?.value }
        set { _rkMudarAcessibilidade { $0.value = newValue } }
    }

    public var accessibilitySystemActions: AccessibilityComponent.SupportedActions {
        get { components[AccessibilityComponent.self]?.systemActions ?? [] }
        set { _rkMudarAcessibilidade { $0.systemActions = newValue } }
    }

    public var accessibilityCustomActions: [LocalizedStringResource] {
        get { components[AccessibilityComponent.self]?.customActions ?? [] }
        set { _rkMudarAcessibilidade { $0.customActions = newValue } }
    }
}

/// o elemento de acessibilidade de uma entidade: o que a árvore de acessibilidade da vista expõe
@objc @available(macOS 10.15.4, *)
public class __EntityAccessibilityWrapper: NSObject {
    internal weak var _rkEntidade: Entity?
    internal weak var _rkPai: __EntityAccessibilityWrapper?

    internal init(_entidade: Entity, pai: __EntityAccessibilityWrapper?) {
        _rkEntidade = _entidade
        _rkPai = pai
        super.init()
    }

    @objc deinit {}
}

@available(macOS 10.15.4, *)
extension Entity {
    /// um envoltório para a entidade e para cada descendente que é elemento de acessibilidade, em ordem de árvore
    public func __accessibilityWrappers(rootEntityWrapper: __EntityAccessibilityWrapper? = nil) -> [__EntityAccessibilityWrapper] {
        var saida: [__EntityAccessibilityWrapper] = []
        func visitar(_ e: Entity, pai: __EntityAccessibilityWrapper?) {
            var proximoPai = pai
            if e.components[AccessibilityComponent.self]?.isAccessibilityElement == true {
                let w = __EntityAccessibilityWrapper(_entidade: e, pai: pai)
                saida.append(w)
                proximoPai = w
            }
            for f in e.children { visitar(f, pai: proximoPai) }
        }
        visitar(self, pai: rootEntityWrapper)
        return saida
    }
}

// MARK: - HoverEffectComponent com NSColor

@available(macOS 15.0, *)
extension HoverEffectComponent.SpotlightHoverEffectStyle {
    public var color: NSColor {
        get { _rkNSColor(_color) }
        set { _color = _rkCGColor(newValue) }
    }

    public init(color: NSColor? = nil, strength: Float = 1.0, opacityFunction: HoverEffectComponent.OpacityFunction) {
        let cg: CGColor? = color.map { _rkCGColor($0) }
        self.init(color: cg, strength: strength, opacityFunction: opacityFunction)
    }

    public init(color: NSColor? = nil, strength: Float = 1.0) {
        let cg: CGColor? = color.map { _rkCGColor($0) }
        self.init(color: cg, strength: strength, opacityFunction: .full)
    }
}

@available(macOS 15.0, *)
extension HoverEffectComponent.HighlightHoverEffectStyle {
    public var color: NSColor {
        get { _rkNSColor(_color) }
        set { _color = _rkCGColor(newValue) }
    }

    public init(color: NSColor? = nil, strength: Float = 1.0, opacityFunction: HoverEffectComponent.OpacityFunction) {
        let cg: CGColor? = color.map { _rkCGColor($0) }
        self.init(color: cg, strength: strength, opacityFunction: opacityFunction)
    }

    public init(color: NSColor? = nil, strength: Float = 1.0) {
        let cg: CGColor? = color.map { _rkCGColor($0) }
        self.init(color: cg, strength: strength, opacityFunction: .full)
    }
}

// MARK: - CustomMaterial com NSColor

@available(macOS 12.0, *)
extension CustomMaterial.BaseColor {
    public init(tint: NSColor = .white, texture: CustomMaterial.Texture? = nil) {
        self.init(PhysicallyBasedMaterial.BaseColor(__tint: _rkCGColor(tint), texture: nil))
        self.texture = texture
    }

    public var tint: NSColor {
        get { _rkNSColor(__tint) }
        set { __tint = _rkCGColor(newValue) }
    }
}

@available(macOS 12.0, *)
extension CustomMaterial.EmissiveColor {
    public init(color: NSColor = .black, texture: CustomMaterial.Texture? = nil) {
        self.init(PhysicallyBasedMaterial.EmissiveColor(__color: _rkCGColor(color), texture: nil))
        self.texture = texture
    }

    public var color: NSColor {
        get { _rkNSColor(__color) }
        set { __color = _rkCGColor(newValue) }
    }
}

// MARK: - TextComponent.edgeInsets

@available(macOS 15.0, *)
extension TextComponent {
    public typealias EdgeInsets = NSEdgeInsets

    /// margens entre a borda do componente e o texto
    public var edgeInsets: TextComponent.EdgeInsets {
        get {
            let m = __margens
            return NSEdgeInsets(top: CGFloat(m.x), left: CGFloat(m.y), bottom: CGFloat(m.z), right: CGFloat(m.w))
        }
        set {
            __margens = SIMD4<Double>(Double(newValue.top), Double(newValue.left), Double(newValue.bottom), Double(newValue.right))
        }
    }
}

// MARK: - TextureResource(named:in:)

@available(macOS 15.0, *)
extension TextureResource {
    /// a imagem do pacote (Resources do bundle, com ou sem extensão) carregada pelo init(contentsOf:withName:)
    @MainActor @preconcurrency public convenience init(named name: String, in bundle: Bundle? = nil) async throws {
        let url = try _rkURLDaImagem(name, bundle)
        try await self.init(contentsOf: url, withName: name)
    }

    @MainActor @preconcurrency public convenience init(named name: String, in bundle: Bundle? = nil, options: TextureResource.CreateOptions) async throws {
        let url = try _rkURLDaImagem(name, bundle)
        try await self.init(contentsOf: url, withName: name, options: options)
    }
}

// MARK: - ARKitAnchorComponent

/// a âncora do ARKit que originou a entidade; no Mac não há sessão AR e nenhuma entidade o recebe do sistema
@available(macOS 10.15, *)
public struct ARKitAnchorComponent: TransientComponent {}

// MARK: - DirectionalLightComponent(color:intensity:)

@available(macOS 10.15, *)
extension DirectionalLightComponent {
    public init(color: DirectionalLightComponent.Color = .white, intensity: Float = 2145.7078) {
        self.init(__cgColor: _rkCGColor(color), intensity: intensity, isRealWorldProxy: false)
    }
}
