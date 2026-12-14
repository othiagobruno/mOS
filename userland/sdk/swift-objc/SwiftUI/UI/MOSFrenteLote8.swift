// mOS — marcas do Slider (SliderTick, SliderTickContent, SliderTickBuilder, SliderTickContentForEach), ToolbarSpacer,
// Group como ToolbarContent, ContentUnavailableView.search(text:), Button(role:action:) e os valores de ambiente
// symbolColorRenderingMode e sidebarRowSize. O Slider do mOS desenha o trilho sem as marcas: elas ficam guardadas.
public import Foundation
public import OpenSwiftUICore

// MARK: - marcas do Slider

/// Um conjunto de marcas do trilho de um Slider.
@available(macOS 26.0, *)
public protocol SliderTickContent<Value> {
    associatedtype Value: BinaryFloatingPoint
    associatedtype Body: RandomAccessCollection where Self.Body.Element == SliderTick<Self.Value>
    var body: Self.Body { get }
}

/// Uma marca no trilho de um Slider, num valor, com rótulo opcional.
@available(macOS 26.0, *)
public struct SliderTick<V>: SliderTickContent, Identifiable, Comparable where V: BinaryFloatingPoint {
    public typealias Value = V
    public typealias Body = [SliderTick<V>]

    public struct ID: Hashable {
        let valor: V
    }

    let valor: V
    let rotulo: AnyView?

    public init(_ value: V) {
        valor = value
        rotulo = nil
    }
    public init(_ value: V, @ViewBuilder label: () -> some View) {
        valor = value
        rotulo = AnyView(label())
    }

    public var id: SliderTick<V>.ID { ID(valor: valor) }
    public var body: [SliderTick<V>] { [self] }

    public static func == (a: SliderTick<V>, b: SliderTick<V>) -> Bool { a.valor == b.valor }
    public static func < (a: SliderTick<V>, b: SliderTick<V>) -> Bool { a.valor < b.valor }
}

/// Nenhuma marca.
@available(macOS 26.0, *)
struct _MOSSliderSemMarcas<V: BinaryFloatingPoint>: SliderTickContent {
    typealias Value = V
    var body: [SliderTick<V>] { [] }
}

@available(macOS 26.0, *)
@resultBuilder public struct SliderTickBuilder<V> where V: BinaryFloatingPoint {
    public static func buildBlock() -> some SliderTickContent<V> { _MOSSliderSemMarcas<V>() }
    @inlinable public static func buildBlock(_ content: some SliderTickContent<V>) -> some SliderTickContent<V> { content }
    @inlinable public static func buildExpression(_ content: some SliderTickContent<V>) -> some SliderTickContent<V> { content }
    @inlinable public static func buildIf(_ content: some SliderTickContent<V>) -> some SliderTickContent<V> { content }
}

/// Marcas feitas a partir de uma coleção.
@available(macOS 26.0, *)
public struct SliderTickContentForEach<Data, ID, Content>: SliderTickContent
    where Data: RandomAccessCollection, ID: Hashable, Content: SliderTickContent {
    public typealias Value = Content.Value
    public typealias Body = [SliderTick<SliderTickContentForEach<Data, ID, Content>.Value>]

    let dados: Data
    let conteudo: (Data.Element) -> Content

    nonisolated public init<V>(_ data: Data, id: KeyPath<Data.Element, ID>,
                               @SliderTickBuilder<V> content: @escaping (Data.Element) -> Content)
        where V == Data.Element, Data.Element == Content.Value {
        dados = data
        conteudo = content
    }
    nonisolated public init<V>(_ data: Data, @SliderTickBuilder<V> content: @escaping (Data.Element) -> Content)
        where ID == V.ID, V: Identifiable, V == Data.Element, Data.Element == Content.Value {
        dados = data
        conteudo = content
    }
    nonisolated public init<V>(_ data: Range<Int>, @SliderTickBuilder<V> content: @escaping (Range<Int>.Element) -> Content)
        where Data == Range<Int>, V == Content.Value {
        dados = data
        conteudo = content
    }

    public var body: [SliderTick<SliderTickContentForEach<Data, ID, Content>.Value>] {
        dados.flatMap { Array(conteudo($0).body) }
    }
}

@available(macOS 26.0, *)
extension Slider {
    nonisolated public init<V>(value: Binding<V>, in bounds: ClosedRange<V> = 0 ... 1, neutralValue: V? = nil,
                               enabledBounds: ClosedRange<V>? = nil, @ViewBuilder label: () -> Label,
                               @ViewBuilder currentValueLabel: () -> some View = { EmptyView() },
                               @ViewBuilder minimumValueLabel: () -> ValueLabel = { EmptyView() },
                               @ViewBuilder maximumValueLabel: () -> ValueLabel = { EmptyView() },
                               @SliderTickBuilder<V> ticks: () -> some SliderTickContent<V>,
                               onEditingChanged: @escaping (Bool) -> Void = { _ in }) where V.Stride: BinaryFloatingPoint {
        self.init(value: value, in: bounds, label: label, minimumValueLabel: minimumValueLabel,
                  maximumValueLabel: maximumValueLabel, onEditingChanged: onEditingChanged)
    }
}

// MARK: - barra de ferramentas

/// Um espaço na barra de ferramentas: flexível (empurra os itens) ou fixo.
@available(macOS 26.0, *)
public struct ToolbarSpacer: ToolbarContent, CustomizableToolbarContent {
    let tamanho: SpacerSizing
    let colocacao: ToolbarItemPlacement

    nonisolated public init(_ sizing: SpacerSizing = .flexible, placement: ToolbarItemPlacement = .automatic) {
        tamanho = sizing
        colocacao = placement
    }

    public var body: Never { return fatalError() }
    public var _mosToolbarItems: [_MOSToolbarItem] {
        let espaco = tamanho.flexivel ? AnyView(Spacer()) : AnyView(Spacer().frame(width: 8))
        return [_MOSToolbarItem(placement: colocacao, view: espaco)]
    }
}

@available(macOS 11.0, *)
extension Group: ToolbarContent where Content: ToolbarContent {
    @_disfavoredOverload
    public init(@ToolbarContentBuilder content: () -> Content) {
        self = Group._make(content: content())
    }
    public var body: Never { return fatalError() }
    public var _mosToolbarItems: [_MOSToolbarItem] { content._mosToolbarItems }
}

// MARK: - estado vazio da busca

@available(macOS 14.0, *)
extension ContentUnavailableView
    where Label == SearchUnavailableContent.Label, Description == SearchUnavailableContent.Description,
          Actions == SearchUnavailableContent.Actions {
    public static func search(text: String) -> ContentUnavailableView<Label, Description, Actions> {
        ContentUnavailableView(label: { SearchUnavailableContent.Label() },
                               description: { SearchUnavailableContent.Description() },
                               actions: { SearchUnavailableContent.Actions() })
    }
}

// MARK: - botão só com o papel

@available(macOS 26.0, *)
extension Button where Label == DefaultButtonLabel {
    @preconcurrency nonisolated public init(role: ButtonRole, action: @escaping @MainActor () -> Void) {
        let titulo: String
        if role == .cancel {
            titulo = "Cancelar"
        } else if role == .destructive {
            titulo = "Apagar"
        } else if role == .close {
            titulo = "Fechar"
        } else {
            titulo = "OK"
        }
        self.init(action: { MainActor.assumeIsolated { action() } }) { DefaultButtonLabel(mosTitulo: Text(verbatim: titulo)) }
        self.role = role
    }
}

// MARK: - ambiente

private struct _MOSSymbolColorRenderingModeKey: EnvironmentKey {
    static var defaultValue: SymbolColorRenderingMode? { nil }
}

private struct _MOSSidebarRowSizeKey: EnvironmentKey {
    static var defaultValue: SidebarRowSize { .medium }
}

extension EnvironmentValues {
    @available(macOS 26.0, *)
    public var symbolColorRenderingMode: SymbolColorRenderingMode? {
        get { self[_MOSSymbolColorRenderingModeKey.self] }
        set { self[_MOSSymbolColorRenderingModeKey.self] = newValue }
    }
    @available(macOS 14.0, *)
    public var sidebarRowSize: SidebarRowSize {
        get { self[_MOSSidebarRowSizeKey.self] }
        set { self[_MOSSidebarRowSizeKey.self] = newValue }
    }
}
