// mOS — ABI da fatia 4 (módulo do core): tipos e membros do SwiftUICore da Apple que o mOS não exportava. Os nomes e
// as assinaturas seguem o SwiftUICore.swiftinterface do MacOSX.sdk; os corpos são do mOS. Membros de tipos do core
// moram aqui porque, declarados no módulo de UI, ganhariam contexto de extensão no nome mangled.
package import OpenAttributeGraphShims
public import Foundation
// -- corpo --

// MARK: - interseção de formas

/// A interseção de duas formas. O mOS não tem operação booleana de caminhos, então o caminho é o da primeira forma
/// recortado pelo retângulo que as duas têm em comum: exato para retângulos e uma aproximação para o resto.
@available(macOS 14.0, *)
@frozen public struct _ShapeIntersection<T, U>: Shape where T: Shape, U: Shape {
    @usableFromInline internal var lhs: T
    @usableFromInline internal var rhs: U
    @usableFromInline internal var eoFill: Bool

    @inlinable internal init(_ lhs: T, _ rhs: U, eoFill: Bool) {
        (self.lhs, self.rhs, self.eoFill) = (lhs, rhs, eoFill)
    }

    nonisolated public func path(in r: CGRect) -> Path {
        let a = lhs.path(in: r)
        let b = rhs.path(in: r)
        let comum = a.boundingRect.intersection(b.boundingRect)
        if comum.isNull || comum.isEmpty { return Path() }
        if b.boundingRect.contains(a.boundingRect) && b == Path(b.boundingRect) { return a }
        if a.boundingRect.contains(b.boundingRect) && a == Path(a.boundingRect) { return b }
        return a.intersection(Path(comum), eoFill: eoFill)
    }

    nonisolated public func sizeThatFits(_ p: ProposedViewSize) -> CGSize {
        let a = lhs.sizeThatFits(p)
        let b = rhs.sizeThatFits(p)
        return CGSize(width: min(a.width, b.width), height: min(a.height, b.height))
    }

    public typealias AnimatableData = AnimatablePair<T.AnimatableData, U.AnimatableData>

    nonisolated public var animatableData: AnimatableData {
        get { AnimatablePair(lhs.animatableData, rhs.animatableData) }
        set {
            lhs.animatableData = newValue.first
            rhs.animatableData = newValue.second
        }
    }
}

// MARK: - grupos de efeito de hover

/// Um grupo de efeitos de hover que ativam juntos (visionOS/iPadOS). No Mac o ponteiro não ativa grupos: o tipo guarda
/// a identidade e o comportamento para o app comparar e repassar.
@available(macOS 15.0, *)
public struct HoverEffectGroup: Equatable, Sendable {
    /// como um efeito participa do grupo
    public struct Behavior: Equatable, Sendable {
        let valor: UInt8
        public static var activatesGroup: Behavior { Behavior(valor: 0) }
        public static var followsGroup: Behavior { Behavior(valor: 1) }
        public static var ignoresGroup: Behavior { Behavior(valor: 2) }
        public static var preservesGroup: Behavior { Behavior(valor: 3) }
        public static func == (a: Behavior, b: Behavior) -> Bool { a.valor == b.valor }
    }

    let nome: String?
    let espaco: Namespace.ID?
    let comportamento: Behavior

    public init(_ namespace: Namespace.ID, behavior: Behavior = .activatesGroup) {
        nome = nil
        espaco = namespace
        comportamento = behavior
    }

    public init(id: String?, in namespace: Namespace.ID, behavior: Behavior = .activatesGroup) {
        nome = id
        espaco = namespace
        comportamento = behavior
    }

    init(nome: String?, espaco: Namespace.ID?, comportamento: Behavior) {
        self.nome = nome
        self.espaco = espaco
        self.comportamento = comportamento
    }

    /// o mesmo grupo com outro comportamento
    public func behavior(_ behavior: Behavior) -> HoverEffectGroup {
        HoverEffectGroup(nome: nome, espaco: espaco, comportamento: behavior)
    }

    public static func == (a: HoverEffectGroup, b: HoverEffectGroup) -> Bool {
        a.nome == b.nome && a.espaco == b.espaco && a.comportamento == b.comportamento
    }

    /// o grupo dos controles de sistema que ficam sobre o conteúdo
    public static var systemOverlays: HoverEffectGroup {
        HoverEffectGroup(nome: "com.apple.SwiftUI.systemOverlays", espaco: nil, comportamento: .activatesGroup)
    }
}

// MARK: - ambiente

/// Se os efeitos de hover da view estão ligados (o mOS desenha o hover dos controles do sistema por conta própria).
private struct _MOSHoverEffectEnabledKey: EnvironmentKey {
    static let defaultValue = true
}

@available(macOS 15.0, *)
extension EnvironmentValues {
    public var isHoverEffectEnabled: Bool {
        get { self[_MOSHoverEffectEnabledKey.self] }
        set { self[_MOSHoverEffectEnabledKey.self] = newValue }
    }
}

// MARK: - acessibilidade de Text

// O texto do mOS não tem árvore de acessibilidade: o título e o tipo de conteúdo não mudam o desenho.
@available(macOS 11.0, *)
extension Text {
    nonisolated public func accessibilityTextContentType(_ value: AccessibilityTextContentType) -> Text { self }
    nonisolated public func accessibilityHeading(_ level: AccessibilityHeadingLevel) -> Text { self }
}

// MARK: - ação ao mudar o valor de um binding

/// Chama `action` com o valor novo sempre que o valor do binding muda (o `onChange(of:)` sobre um Binding). O grafo é
/// o do _ValueActionModifier, alimentado pelo valor atual do binding.
@available(macOS 11.0, *)
@frozen public struct _BindingActionModifier<Value>: ViewModifier where Value: Equatable {
    public var binding: Binding<Value>
    public var action: (Value) -> Void

    @inlinable nonisolated public init(binding: Binding<Value>, action: @escaping (Value) -> Void) {
        (self.binding, self.action) = (binding, action)
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_BindingActionModifier<Value>>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        let valor = Attribute(_MOSBindingComoValor<Value>(modificador: modifier.value))
        return _ValueActionModifier<Value>._makeView(modifier: _GraphValue(valor), inputs: inputs, body: body)
    }

    nonisolated public static func _makeViewList(
        modifier: _GraphValue<_BindingActionModifier<Value>>,
        inputs: _ViewListInputs,
        body: @escaping (_Graph, _ViewListInputs) -> _ViewListOutputs
    ) -> _ViewListOutputs {
        let valor = Attribute(_MOSBindingComoValor<Value>(modificador: modifier.value))
        return _ValueActionModifier<Value>._makeViewList(modifier: _GraphValue(valor), inputs: inputs, body: body)
    }

    public typealias Body = Never
}

@available(macOS 11.0, *)
extension _BindingActionModifier: PrimitiveViewModifier {}

private struct _MOSBindingComoValor<Value>: Rule, AsyncAttribute where Value: Equatable {
    @Attribute var modificador: _BindingActionModifier<Value>
    var value: _ValueActionModifier<Value> {
        let m = modificador
        return _ValueActionModifier(value: m.binding.wrappedValue, action: m.action)
    }
}
