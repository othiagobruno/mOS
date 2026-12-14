// mOS: lote 27 do SwiftUI. Os conteúdos de tupla e opcional dos rotores e das marcas do Slider, os traços internos
// que as funções @inlinable do SDK usam, o estilo de janela simples, os tamanhos de apresentação de página e de
// formulário, o contexto de posição da janela, o carga tipada da NSUserActivity e as ações de uma seção.
public import Foundation
public import OpenSwiftUICore

// MARK: - rotores: tupla e opcional

@available(macOS 12.0, *)
@usableFromInline
@frozen @MainActor @preconcurrency
internal struct AccessibilityTupleRotorContent<T>: AccessibilityRotorContent {
    @usableFromInline internal var value: T
    @inlinable internal init(_ value: T) { self.value = value }
    @usableFromInline internal var body: Never { return Swift.fatalError() }
    @usableFromInline
    nonisolated internal static func _entryCount(inputs: _AccessibilityRotorEntryInputs) -> Int? { 0 }
    @usableFromInline
    nonisolated internal static func _makeEntries(content: _GraphValue<AccessibilityTupleRotorContent<T>>,
                                                  inputs: _AccessibilityRotorEntryInputs) -> _AccessibilityRotorEntryOutputs {
        _AccessibilityRotorEntryOutputs()
    }
}

@available(macOS 12.0, *)
@usableFromInline
@frozen @MainActor @preconcurrency
internal struct AccessibilityOptionalRotorContent<Content> where Content: AccessibilityRotorContent {
    @usableFromInline internal var content: Content?
    @inlinable internal init(_ content: Content?) { self.content = content }
    @usableFromInline internal var body: Never { return Swift.fatalError() }
    @usableFromInline
    nonisolated internal static func _makeEntries(content: _GraphValue<AccessibilityOptionalRotorContent<Content>>,
                                                  inputs: _AccessibilityRotorEntryInputs) -> _AccessibilityRotorEntryOutputs {
        _AccessibilityRotorEntryOutputs()
    }
}

@available(macOS 12.0, *)
extension AccessibilityOptionalRotorContent: AccessibilityRotorContent {}

@available(macOS 12.0, *)
extension AccessibilityRotorContentBuilder {
    @inlinable @_disfavoredOverload
    public static func buildBlock<each Content>(_ content: repeat each Content) -> some AccessibilityRotorContent
    where repeat each Content: AccessibilityRotorContent {
        AccessibilityTupleRotorContent((repeat each content))
    }
}

// MARK: - marcas do Slider em tupla

@available(macOS 26.0, *)
@frozen
public struct TupleSliderTickContent<V, T>: SliderTickContent where V: BinaryFloatingPoint {
    public typealias Value = V
    public typealias TicksCollection = [SliderTick<V>]
    public var value: T
    @usableFromInline internal init(_ value: T) { self.value = value }

    /// As marcas de cada elemento da tupla, na ordem.
    public var body: [SliderTick<V>] {
        Mirror(reflecting: value).children.flatMap { filho -> [SliderTick<V>] in
            guard let c = filho.value as? any SliderTickContent else { return [] }
            return _mosMarcas(c)
        }
    }
}

private func _mosMarcas<V: BinaryFloatingPoint>(_ c: any SliderTickContent) -> [SliderTick<V>] {
    func abre<C: SliderTickContent>(_ c: C) -> [SliderTick<V>] { c.body.compactMap { $0 as? SliderTick<V> } }
    return abre(c)
}

@available(macOS 26.0, *)
extension SliderTickBuilder {
    public static func buildBlock<C0, C1>(_ c0: C0, _ c1: C1) -> some SliderTickContent<V>
    where V == C0.Value, C0: SliderTickContent, C1: SliderTickContent, C0.Value == C1.Value {
        TupleSliderTickContent<V, (C0, C1)>((c0, c1))
    }
    public static func buildBlock<C0, C1, C2>(_ c0: C0, _ c1: C1, _ c2: C2) -> some SliderTickContent<V>
    where V == C0.Value, C0: SliderTickContent, C1: SliderTickContent, C2: SliderTickContent,
          C0.Value == C1.Value, C1.Value == C2.Value {
        TupleSliderTickContent<V, (C0, C1, C2)>((c0, c1, c2))
    }
    public static func buildBlock<C0, C1, C2, C3>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3) -> some SliderTickContent<V>
    where V == C0.Value, C0: SliderTickContent, C1: SliderTickContent, C2: SliderTickContent, C3: SliderTickContent,
          C0.Value == C1.Value, C1.Value == C2.Value, C2.Value == C3.Value {
        TupleSliderTickContent<V, (C0, C1, C2, C3)>((c0, c1, c2, c3))
    }
    public static func buildBlock<C0, C1, C2, C3, C4>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4) -> some SliderTickContent<V>
    where V == C0.Value, C0: SliderTickContent, C1: SliderTickContent, C2: SliderTickContent, C3: SliderTickContent,
          C4: SliderTickContent, C0.Value == C1.Value, C1.Value == C2.Value, C2.Value == C3.Value, C3.Value == C4.Value {
        TupleSliderTickContent<V, (C0, C1, C2, C3, C4)>((c0, c1, c2, c3, c4))
    }
}

// MARK: - traços internos usados por funções @inlinable do SDK

@available(macOS 15.0, *)
@usableFromInline
internal struct ShouldExpandAllTraitKey: _ViewTraitKey {
    @inlinable internal static var defaultValue: Binding<ExpansionState>? { nil }
    @usableFromInline internal typealias Value = Binding<ExpansionState>?
}

@available(macOS 13.0, *)
@usableFromInline
internal struct ListItemReuseIdentifierTrait: _ViewTraitKey {
    @inlinable internal static var defaultValue: String { "ListCell" }
    @usableFromInline internal typealias Value = String
}

@available(macOS 11.0, *)
@usableFromInline
internal struct ItemProviderTraitKey: _ViewTraitKey {
    @usableFromInline internal typealias Value = Optional<() -> NSItemProvider?>
    @inlinable internal static var defaultValue: ItemProviderTraitKey.Value { nil }
}

@available(macOS 12.0, *)
@usableFromInline
internal struct ContainerBackgroundTraitKey: _ViewTraitKey {
    @inlinable internal static var defaultValue: AnyView? { nil }
    @usableFromInline internal typealias Value = AnyView?
}

@available(macOS 14.0, *)
@usableFromInline
internal struct ClipsListRowBackgroundTraitKey: _ViewTraitKey {
    @inlinable internal static var defaultValue: Bool { false }
    @usableFromInline internal typealias Value = Bool
}

// MARK: - janela simples

/// Uma janela sem barra de título nem moldura. No mOS, a janela fica com a barra comum.
@available(macOS 15.0, *)
public struct PlainWindowStyle: WindowStyle {
    public init() {}
    public typealias _Body = Never
}

@available(macOS 15.0, *)
extension WindowStyle where Self == PlainWindowStyle {
    public static var plain: PlainWindowStyle { .init() }
}

// MARK: - tamanhos de apresentação

/// O tamanho de uma folha que mostra uma página (cerca de 8,5 × 11 polegadas de proporção).
@available(macOS 15.0, *)
public struct PagePresentationSizing: PresentationSizing, Sendable {
    public func proposedSize(for root: PresentationSizingRoot, context: PresentationSizingContext) -> ProposedViewSize {
        ProposedViewSize(width: 612, height: 792)
    }
}

/// O tamanho de uma folha de formulário: largura fixa, altura do conteúdo.
@available(macOS 15.0, *)
public struct FormPresentationSizing: PresentationSizing, Sendable {
    public func proposedSize(for root: PresentationSizingRoot, context: PresentationSizingContext) -> ProposedViewSize {
        ProposedViewSize(width: 520, height: nil)
    }
}

@available(macOS 15.0, *)
extension PresentationSizing where Self == FormPresentationSizing {
    public static var form: FormPresentationSizing { .init() }
}

@available(macOS 15.0, *)
extension PresentationSizing where Self == PagePresentationSizing {
    public static var page: PagePresentationSizing { .init() }
}

// MARK: - contexto de posição da janela

/// O que o app sabe ao decidir onde pôr uma janela: a tela padrão.
@available(macOS 15.0, *)
public struct WindowPlacementContext {
    public internal(set) var defaultDisplay: DisplayProxy
}

// MARK: - carga tipada da NSUserActivity

extension NSUserActivity {
    public enum TypedPayloadError: Error {
        case invalidContent
        case encodingError
    }

    private static let _mosChaveCarga = "com.apple.SwiftUI.typedPayload"

    /// Lê a carga gravada por `setTypedPayload(_:)` (JSON dentro do userInfo).
    public func typedPayload<T>(_ type: T.Type) throws -> T where T: Codable {
        guard let dados = userInfo?[NSUserActivity._mosChaveCarga] as? Data else { throw TypedPayloadError.invalidContent }
        do { return try JSONDecoder().decode(T.self, from: dados) } catch { throw TypedPayloadError.invalidContent }
    }

    public func setTypedPayload<T>(_ payload: T) throws where T: Codable {
        let dados: Data
        do { dados = try JSONEncoder().encode(payload) } catch { throw TypedPayloadError.encodingError }
        var info = userInfo ?? [:]
        info[NSUserActivity._mosChaveCarga] = dados
        userInfo = info
    }
}

// MARK: - estilo de lista universal

@available(macOS 13.0, *)
public struct __UniversalListStyle: ListStyle {
    public init() {}
    public var _mosInfo: _MOSListStyleInfo { .init() }
}
