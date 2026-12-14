// mOS — ABI do SwiftUI, fatia 8: nomes públicos do .swiftinterface do SwiftUI (macOS 26) que o mOS não exportava.
// Assinaturas tiradas do swiftinterface; os corpos são do mOS.

public import Foundation
public import OpenSwiftUICore
@_spi(ForOpenSwiftUIOnly) import OpenSwiftUICore
package import OpenAttributeGraphShims

// MARK: - ScrollEdgeEffectStyle

/// Estilo do efeito de borda da rolagem. O mOS guarda o valor; o desenho da borda é o mesmo nos três.
@available(macOS 26.0, *)
public struct ScrollEdgeEffectStyle: Hashable, Sendable {
    let mosRaw: Int

    public static var automatic: ScrollEdgeEffectStyle { ScrollEdgeEffectStyle(mosRaw: 0) }
    public static var hard: ScrollEdgeEffectStyle { ScrollEdgeEffectStyle(mosRaw: 1) }
    public static var soft: ScrollEdgeEffectStyle { ScrollEdgeEffectStyle(mosRaw: 2) }

    public static func == (a: ScrollEdgeEffectStyle, b: ScrollEdgeEffectStyle) -> Bool { a.mosRaw == b.mosRaw }
    public func hash(into hasher: inout Hasher) { hasher.combine(mosRaw) }
}

// MARK: - SceneRestorationBehavior

/// Se a cena é restaurada ao abrir o app. O mOS não restaura janelas entre execuções: os dois valores existem para
/// a ABI e o `.disabled` é o comportamento efetivo.
@available(macOS 15.0, *)
public struct SceneRestorationBehavior: Sendable {
    let mosRestaura: Bool

    public static var automatic: SceneRestorationBehavior { SceneRestorationBehavior(mosRestaura: true) }
    public static var disabled: SceneRestorationBehavior { SceneRestorationBehavior(mosRestaura: false) }
}

// MARK: - EditActions

/// Ações de edição que uma lista oferece sobre a coleção ligada (apagar, mover).
@available(macOS 13.0, *)
public struct EditActions<Data>: OptionSet, Sendable {
    public let rawValue: Int

    public init(rawValue: Int) {
        self.rawValue = rawValue
    }

    public static var delete: EditActions<Data> { EditActions(rawValue: 1) }
    public static var move: EditActions<Data> { EditActions(rawValue: 2) }
    public static var all: EditActions<Data> { EditActions(rawValue: 3) }

    public typealias ArrayLiteralElement = EditActions<Data>
    public typealias Element = EditActions<Data>
    public typealias RawValue = Int
}

@available(macOS 13.0, *)
extension EditActions where Data: RangeReplaceableCollection {
    public static var delete: EditActions<Data> { EditActions(rawValue: 1) }
    public static var all: EditActions<Data> { EditActions(rawValue: 1) }
}

@available(macOS 13.0, *)
extension EditActions where Data: MutableCollection {
    public static var move: EditActions<Data> { EditActions(rawValue: 2) }
    public static var all: EditActions<Data> { EditActions(rawValue: 2) }
}

@available(macOS 13.0, *)
extension EditActions where Data: MutableCollection, Data: RangeReplaceableCollection {
    public static var all: EditActions<Data> { EditActions(rawValue: 3) }
}

// MARK: - IsSelectionEnabledTraitKey

/// Traço que o código inline do `.selectionDisabled(_:)` escreve: se a linha pode ser selecionada.
@usableFromInline
internal struct IsSelectionEnabledTraitKey: _ViewTraitKey {
    @usableFromInline
    internal static var defaultValue: Bool { true }

    @usableFromInline
    internal typealias Value = Bool
}

// MARK: - DefaultButtonLabel / DefaultTabLabel

/// Rótulo padrão de um botão criado só com título. Sem init público na Apple: só a metadata e o `body` saem na ABI.
@available(macOS 12.0, *)
public struct DefaultButtonLabel: View {
    var mosTitulo: Text?

    init(mosTitulo: Text?) {
        self.mosTitulo = mosTitulo
    }

    public var body: some View {
        mosTitulo
    }
}

/// Rótulo padrão de uma aba (`Tab(_:image:value:content:)` e família): título com ícone.
@available(macOS 15.0, *)
public struct DefaultTabLabel: View {
    var mosTitulo: Text?
    var mosIcone: Image?

    init(mosTitulo: Text?, mosIcone: Image?) {
        self.mosTitulo = mosTitulo
        self.mosIcone = mosIcone
    }

    public var body: some View {
        HStack(spacing: 4) {
            mosIcone
            mosTitulo
        }
    }
}

// MARK: - LimitedAvailabilityToolbarContent

/// Caixa com o conteúdo de toolbar apagado. O `buildLimitedAvailability` inline do SDK monta
/// `LimitedAvailabilityToolbarContent(erasing:)`, que guarda o conteúdo aqui.
@usableFromInline
internal class LimitedAvailabilityToolbarContentStorageBase {
    var mosItens: [_MOSToolbarItem] { [] }

    @usableFromInline
    deinit {}
}

private final class _MOSLimitedToolbarStorage<C: ToolbarContent>: LimitedAvailabilityToolbarContentStorageBase {
    let conteudo: C

    init(_ conteudo: C) {
        self.conteudo = conteudo
    }

    override var mosItens: [_MOSToolbarItem] { conteudo._mosToolbarItems }
}

@usableFromInline
@frozen
internal struct LimitedAvailabilityToolbarContent: ToolbarContent, CustomizableToolbarContent {
    public typealias Body = Never

    public var body: Never {
        return preconditionFailure("LimitedAvailabilityToolbarContent não tem body")
    }

    internal let storage: LimitedAvailabilityToolbarContentStorageBase

    @usableFromInline
    internal init(erasing content: some ToolbarContent) {
        storage = _MOSLimitedToolbarStorage(content)
    }

    public static func _makeToolbar(content: _GraphValue<LimitedAvailabilityToolbarContent>, inputs: _ToolbarInputs) -> _ToolbarOutputs {
        _ToolbarOutputs()
    }

    public var _mosToolbarItems: [_MOSToolbarItem] { storage.mosItens }
}

// MARK: - SequenceGesture

/// Um gesto seguido de outro: o segundo só conta depois que o primeiro termina. No mOS o segundo gesto recebe os
/// eventos desde o começo; a fase combinada só passa a refletir o segundo depois que o primeiro terminou.
@available(macOS 10.15, *)
@frozen
public struct SequenceGesture<First, Second>: PrimitiveGesture, Gesture where First: Gesture, Second: Gesture {
    @frozen
    public enum Value {
        case first(First.Value)
        case second(First.Value, Second.Value?)
    }

    public var first: First
    public var second: Second

    @inlinable
    public init(_ first: First, _ second: Second) {
        (self.first, self.second) = (first, second)
    }

    public static func _makeGesture(gesture: _GraphValue<SequenceGesture<First, Second>>, inputs: _GestureInputs) -> _GestureOutputs<SequenceGesture<First, Second>.Value> {
        let o1 = First._makeGesture(gesture: gesture[offset: { .of(&$0.first) }], inputs: inputs)
        let o2 = Second._makeGesture(gesture: gesture[offset: { .of(&$0.second) }], inputs: inputs)
        let fase = Attribute(_MOSSequencePhase<First, Second>(phase1: o1.phase, phase2: o2.phase))
        return _GestureOutputs(phase: fase)
    }

    public typealias Body = Never
}

private struct _MOSSequencePhase<First, Second>: Rule where First: Gesture, Second: Gesture {
    @Attribute var phase1: GesturePhase<First.Value>
    @Attribute var phase2: GesturePhase<Second.Value>

    typealias Value = GesturePhase<SequenceGesture<First, Second>.Value>

    var value: Value {
        switch phase1 {
        case .failed:
            return .failed
        case let .possible(v):
            return .possible(v.map { .first($0) })
        case let .active(v):
            return .active(.first(v))
        case let .ended(v1):
            switch phase2 {
            case let .possible(v2): return .active(.second(v1, v2))
            case let .active(v2): return .active(.second(v1, v2))
            case let .ended(v2): return .ended(.second(v1, v2))
            case .failed: return .ended(.second(v1, nil))
            }
        }
    }
}

@available(macOS 10.15, *)
extension SequenceGesture.Value: Sendable where First.Value: Sendable, Second.Value: Sendable {}

@available(macOS 10.15, *)
extension SequenceGesture.Value: Equatable where First.Value: Equatable, Second.Value: Equatable {
    public static func == (a: SequenceGesture<First, Second>.Value, b: SequenceGesture<First, Second>.Value) -> Bool {
        switch (a, b) {
        case let (.first(x), .first(y)): return x == y
        case let (.second(x1, x2), .second(y1, y2)): return x1 == y1 && x2 == y2
        default: return false
        }
    }
}

// MARK: - NavigationPath: forma Codable

/// Nome do tipo usado na representação codificável: o nome mangled do Swift, que `_typeByName` resolve de volta.
private func _mosNavTypeName(_ v: Any) -> String {
    _mangledTypeName(type(of: v)) ?? String(reflecting: type(of: v))
}

private func _mosNavEncode<T: Encodable>(_ v: T) -> String? {
    guard let d = try? JSONEncoder().encode(v) else { return nil }
    return String(data: d, encoding: .utf8)
}

private func _mosNavDecode<T: Decodable & Hashable>(_ t: T.Type, _ json: String) -> AnyHashable? {
    guard let d = json.data(using: .utf8), let v = try? JSONDecoder().decode(T.self, from: d) else { return nil }
    return AnyHashable(v)
}

@available(macOS 13.0, *)
extension NavigationPath {
    /// Representação serializável do caminho. Como na Apple, é uma lista plana de pares (nome do tipo, JSON do
    /// valor), do último elemento para o primeiro.
    public struct CodableRepresentation: Codable {
        var mosItens: [(tipo: String, json: String)]

        init(mosItens: [(tipo: String, json: String)]) {
            self.mosItens = mosItens
        }

        public init(from decoder: any Decoder) throws {
            var c = try decoder.unkeyedContainer()
            var itens: [(tipo: String, json: String)] = []
            while !c.isAtEnd {
                let t = try c.decode(String.self)
                let j = try c.decode(String.self)
                itens.append((t, j))
            }
            mosItens = itens
        }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.unkeyedContainer()
            for i in mosItens {
                try c.encode(i.tipo)
                try c.encode(i.json)
            }
        }
    }

    /// A forma codificável do caminho, ou nil se algum elemento não for Codable.
    public var codable: NavigationPath.CodableRepresentation? {
        var itens: [(tipo: String, json: String)] = []
        for e in elements.reversed() {
            guard let enc = e.base as? any Encodable, let j = _mosNavEncode(enc) else { return nil }
            itens.append((_mosNavTypeName(e.base), j))
        }
        return CodableRepresentation(mosItens: itens)
    }

    public init<S>(_ elements: S) where S: Sequence, S.Element: Decodable, S.Element: Encodable, S.Element: Hashable {
        self.init()
        self.elements = elements.map { AnyHashable($0) }
    }

    /// Recria o caminho a partir da forma codificável. Elementos cujo tipo não existe mais no processo são pulados.
    public init(_ codable: NavigationPath.CodableRepresentation) {
        self.init()
        var vals: [AnyHashable] = []
        for i in codable.mosItens.reversed() {
            guard let t = _typeByName(i.tipo) as? any (Decodable & Hashable).Type,
                  let v = _mosNavDecode(t, i.json) else { continue }
            vals.append(v)
        }
        self.elements = vals
    }

    public mutating func append<V>(_ value: V) where V: Decodable, V: Encodable, V: Hashable {
        elements.append(AnyHashable(value))
    }
}

@available(macOS 13.0, *)
extension NavigationPath.CodableRepresentation: Equatable {
    public static func == (lhs: NavigationPath.CodableRepresentation, rhs: NavigationPath.CodableRepresentation) -> Bool {
        lhs.mosItens.count == rhs.mosItens.count
            && zip(lhs.mosItens, rhs.mosItens).allSatisfy { $0.tipo == $1.tipo && $0.json == $1.json }
    }
}

// MARK: - _PagingViewConfig

@available(macOS 10.15, *)
public struct _PagingViewConfig: Equatable {
    public enum Direction {
        case vertical
        case horizontal
    }

    public var direction: _PagingViewConfig.Direction
    public var size: CGFloat?
    public var margin: CGFloat
    public var spacing: CGFloat
    public var constrainedDeceleration: Bool

    public init(direction: _PagingViewConfig.Direction = .horizontal, size: CGFloat? = nil, margin: CGFloat = 0,
                spacing: CGFloat = 0, constrainedDeceleration: Bool = true) {
        self.direction = direction
        self.size = size
        self.margin = margin
        self.spacing = spacing
        self.constrainedDeceleration = constrainedDeceleration
    }

    public static func == (a: _PagingViewConfig, b: _PagingViewConfig) -> Bool {
        a.direction == b.direction && a.size == b.size && a.margin == b.margin && a.spacing == b.spacing
            && a.constrainedDeceleration == b.constrainedDeceleration
    }
}

// MARK: - WindowLevel

/// Nível da janela (normal, flutuante, atrás das outras). O mOS guarda o valor para o window server.
@available(macOS 15.0, *)
public struct WindowLevel: Sendable, Hashable {
    let mosRaw: Int

    public static var automatic: WindowLevel { WindowLevel(mosRaw: 0) }
    public static var desktop: WindowLevel { WindowLevel(mosRaw: -1) }
    public static var floating: WindowLevel { WindowLevel(mosRaw: 3) }
    public static var normal: WindowLevel { WindowLevel(mosRaw: 1) }

    public static func == (a: WindowLevel, b: WindowLevel) -> Bool { a.mosRaw == b.mosRaw }
    public func hash(into hasher: inout Hasher) { hasher.combine(mosRaw) }
}

// MARK: - TabBarMinimizeBehavior

/// Quando a barra de abas encolhe durante a rolagem. No macOS a barra de abas não encolhe: o valor só é guardado.
@available(macOS 26.0, *)
public struct TabBarMinimizeBehavior: Hashable, Sendable {
    let mosRaw: Int

    public static var automatic: TabBarMinimizeBehavior { TabBarMinimizeBehavior(mosRaw: 0) }
    public static var onScrollDown: TabBarMinimizeBehavior { TabBarMinimizeBehavior(mosRaw: 1) }
    public static var onScrollUp: TabBarMinimizeBehavior { TabBarMinimizeBehavior(mosRaw: 2) }
    public static var never: TabBarMinimizeBehavior { TabBarMinimizeBehavior(mosRaw: 3) }

    public static func == (a: TabBarMinimizeBehavior, b: TabBarMinimizeBehavior) -> Bool { a.mosRaw == b.mosRaw }
    public func hash(into hasher: inout Hasher) { hasher.combine(mosRaw) }
}

// MARK: - _OverlayLayout

/// Raiz de layout que sobrepõe os filhos: o filho `contentIndex` (ou, sem índice, o maior) dá o tamanho e os outros
/// ficam centrados por cima dele, com a mesma proposta.
@available(macOS 10.15, *)
public struct _OverlayLayout: _VariadicView.UnaryViewRoot, Animatable {
    var mosContentIndex: Int?

    public init(contentIndex: Int? = nil) {
        mosContentIndex = contentIndex
    }

    public static func _makeView(root: _GraphValue<_OverlayLayout>, inputs: _ViewInputs,
                                 body: (_Graph, _ViewInputs) -> _ViewListOutputs) -> _ViewOutputs {
        CoreGlue.shared.makeLayoutView(root: root, inputs: inputs, body: body)
    }

    public typealias AnimatableData = EmptyAnimatableData
    public typealias Body = Never
}

@available(macOS 13.0, *)
extension _OverlayLayout: Layout {
    public static var layoutProperties: LayoutProperties {
        var p = LayoutProperties()
        p.stackOrientation = nil
        return p
    }

    public static var implicitRoot: _OverlayLayout { _OverlayLayout() }

    public func sizeThatFits(proposal: ProposedViewSize, subviews: _OverlayLayout.Subviews, cache: inout Void) -> CGSize {
        if let i = mosContentIndex, i >= 0, i < subviews.count {
            return subviews[i].sizeThatFits(proposal)
        }
        var w: CGFloat = 0, h: CGFloat = 0
        for s in subviews {
            let t = s.sizeThatFits(proposal)
            w = max(w, t.width)
            h = max(h, t.height)
        }
        return CGSize(width: w, height: h)
    }

    public func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: _OverlayLayout.Subviews, cache: inout Void) {
        for s in subviews {
            s.place(at: CGPoint(x: bounds.midX, y: bounds.midY), anchor: .center, proposal: ProposedViewSize(bounds.size))
        }
    }
}

// MARK: - TextInputFormattingControlPlacement

/// Onde aparecem os controles de formatação de um editor de texto rico.
@available(macOS 26.0, *)
public struct TextInputFormattingControlPlacement: Sendable {
    public struct Set: OptionSet, Sendable {
        public let rawValue: UInt

        public init(rawValue: UInt) {
            self.rawValue = rawValue
        }

        public static var accessoryBar: TextInputFormattingControlPlacement.Set { Set(rawValue: 1 << 0) }
        public static var contextMenu: TextInputFormattingControlPlacement.Set { Set(rawValue: 1 << 1) }
        public static var inputAssistant: TextInputFormattingControlPlacement.Set { Set(rawValue: 1 << 2) }
        public static var fontPanel: TextInputFormattingControlPlacement.Set { Set(rawValue: 1 << 3) }
        public static var all: TextInputFormattingControlPlacement.Set { Set(rawValue: 0xF) }
        /// No macOS o padrão é o menu de contexto e o painel de fontes.
        public static var `default`: TextInputFormattingControlPlacement.Set { [.contextMenu, .fontPanel] }

        public typealias ArrayLiteralElement = TextInputFormattingControlPlacement.Set
        public typealias Element = TextInputFormattingControlPlacement.Set
        public typealias RawValue = UInt
    }
}

// MARK: - WorldTrackingLimitation / TextInputDictationActivation (visionOS; no mac só os valores)

@available(macOS 26.0, *)
public struct WorldTrackingLimitation: Equatable, Hashable, Sendable {
    let mosRaw: Int

    public static var translation: WorldTrackingLimitation { WorldTrackingLimitation(mosRaw: 1) }
    public static var orientation: WorldTrackingLimitation { WorldTrackingLimitation(mosRaw: 2) }

    public static func == (a: WorldTrackingLimitation, b: WorldTrackingLimitation) -> Bool { a.mosRaw == b.mosRaw }
    public func hash(into hasher: inout Hasher) { hasher.combine(mosRaw) }
}

@available(macOS 14.0, *)
public struct TextInputDictationActivation: Equatable, Sendable {
    let mosRaw: Int

    public static var onSelect: TextInputDictationActivation { TextInputDictationActivation(mosRaw: 0) }
    public static var onLook: TextInputDictationActivation { TextInputDictationActivation(mosRaw: 1) }

    public static func == (a: TextInputDictationActivation, b: TextInputDictationActivation) -> Bool { a.mosRaw == b.mosRaw }
}

// MARK: - AppStorage com Date

@available(macOS 15.0, *)
extension AppStorage {
    /// Data guardada como NSDate nos defaults, como a Apple.
    public init(wrappedValue: Value, _ key: String, store: UserDefaults? = nil) where Value == Date {
        self.init(key: key, store: store, defaultValue: wrappedValue,
                  codec: _mosCodec({ ($0 as? NSDate).map { $0 as Date } }, { $0 as NSDate }))
    }
}

@available(macOS 15.0, *)
extension AppStorage where Value: ExpressibleByNilLiteral {
    public init(_ key: String, store: UserDefaults? = nil) where Value == Date? {
        self.init(key: key, store: store, defaultValue: nil,
                  codec: _mosCodec({ ($0 as? NSDate).map { $0 as Date } }, { $0.map { $0 as NSDate } }))
    }
}

// MARK: - ForEach como conteúdo de toolbar

@available(macOS 13.0, *)
extension ForEach: ToolbarContent where Content: ToolbarContent {
    public static func _makeToolbar(content: _GraphValue<ForEach<Data, ID, Content>>, inputs: _ToolbarInputs) -> _ToolbarOutputs {
        _ToolbarOutputs()
    }

    public typealias Body = Never

    public var body: Never {
        return preconditionFailure("ForEach não tem body de toolbar")
    }

    /// Um item de toolbar por elemento da coleção, na ordem dela.
    public var _mosToolbarItems: [_MOSToolbarItem] {
        data.flatMap { content($0)._mosToolbarItems }
    }
}

@available(macOS 13.0, *)
extension ForEach: CustomizableToolbarContent where Content: CustomizableToolbarContent {}

// MARK: - ToolbarItem: showsByDefault e os requisitos da ABI

@available(macOS 11.0, *)
extension ToolbarItem {
    public static func _makeToolbar(content: _GraphValue<ToolbarItem<ID, Content>>, inputs: _ToolbarInputs) -> _ToolbarOutputs {
        _ToolbarOutputs()
    }

    public static func _makeContent(content: _GraphValue<ToolbarItem<ID, Content>>, inputs: _GraphInputs, resolved: inout _ToolbarItemList) {}
}

@available(macOS 13.0, *)
extension ToolbarItem where ID == String {
    /// Item personalizável. O mOS não tem a folha de personalização do toolbar: o item aparece sempre, mesmo com
    /// `showsByDefault: false` (na Apple ele começaria escondido, à espera do usuário).
    public init(id: String, placement: ToolbarItemPlacement = .automatic, showsByDefault: Bool, @ViewBuilder content: () -> Content) {
        self.init(id: id, placement: placement, content: content)
    }
}
