// mOS — Table do SwiftUI.framework (macOS 12+): Table, TableColumn, TableRow, os construtores de colunas e de linhas,
// TableColumnContent/TableRowContent e as conformidades da Apple (ForEach, Group, Section, Optional, _ConditionalContent,
// ModifiedContent, OutlineGroup), DisclosureTableRow, TableColumnForEach, personalização de colunas, estilos e os
// modificadores de tabela. O upstream OpenSwiftUI não tem tabela.
// Assinaturas e forma das declarações copiadas do SwiftUI.swiftinterface (é o que decide o nome mangled). Os requisitos
// do grafo (`_makeContent`, `_makeRows`, `_tableRowCount`...) existem para a ABI; no mOS a tabela é resolvida por dois
// requisitos novos com implementação padrão (`_mosTableColumns`, `_mosTableRows`: não quebram as conformidades
// compiladas contra o SwiftUI da Apple) e desenhada por _MOSTableView (MOSTableRender.swift): cabeçalho clicável que
// muda o sortOrder (a tabela não ordena os dados, como na Apple), linhas com seleção simples ou múltipla, linhas
// alternadas, seções, linhas hierárquicas com triângulo de abrir e fechar e colunas escondidas pela personalização.
// Fora:
// LocalizedStringResource, arrastar e soltar (Transferable, NSItemProvider, UTType) e o redimensionamento de coluna
// com o ponteiro.
public import Foundation
public import OpenSwiftUICore

// MARK: - o que a tabela resolve

/// Uma coluna já resolvida (mOS).
public struct _MOSTableColumnSpec {
    var header: AnyView
    var cell: (Any) -> AnyView
    var minWidth: CGFloat?
    var idealWidth: CGFloat?
    var maxWidth: CGFloat?
    var fixedToHeader = false
    /// o comparador da coluna (do tipo Sort da tabela), ou nil se a coluna não ordena
    var comparator: Any?
    var alignment: TableColumnAlignment = .automatic
    var customizationID: String?
    var defaultVisibility: Visibility = .automatic
    var disabledCustomization: TableColumnCustomizationBehavior = []
}

/// Uma linha já resolvida (mOS): um valor ou um cabeçalho de seção.
public struct _MOSTableRowSpec {
    enum Kind {
        case value(Any, id: AnyHashable)
        case header(AnyView)
    }
    var kind: Kind
    var depth: Int
    /// linha que abre e fecha filhos: estado atual e como trocar
    var disclosure: (expanded: Bool, toggle: () -> Void)?
    var selectable = true
    var decorations: [(AnyView) -> AnyView] = []
}

/// Estado que a tabela passa ao resolver as linhas (mOS): nível e linhas abertas.
public struct _MOSTableRowContext {
    var depth = 0
    var isExpanded: (AnyHashable) -> Bool = { _ in false }
    var setExpanded: (AnyHashable, Bool) -> Void = { _, _ in }

    func nested() -> _MOSTableRowContext {
        var c = self
        c.depth += 1
        return c
    }

    /// Linhas de um nó com filhos: a primeira linha do rótulo ganha o triângulo; os filhos entram se estiver aberto.
    func disclosure(_ label: [_MOSTableRowSpec], id: AnyHashable, binding: Binding<Bool>?,
                    children: (_MOSTableRowContext) -> [_MOSTableRowSpec]) -> [_MOSTableRowSpec] {
        var out = label
        let open = binding?.wrappedValue ?? isExpanded(id)
        if !out.isEmpty {
            let set = setExpanded
            out[0].disclosure = (open, {
                if let binding { binding.wrappedValue.toggle() } else { set(id, !open) }
            })
        }
        if open { out += children(nested()) }
        return out
    }
}

// MARK: - entradas e saídas do grafo (ABI da Apple; vazias no mOS)

@available(macOS 12.0, *)
public struct _TableColumnInputs {}
@available(macOS 12.0, *)
public struct _TableColumnOutputs {}
@available(macOS 12.0, *)
public struct _TableRowInputs {}
@available(macOS 12.0, *)
public struct _TableRowOutputs {}

// MARK: - TableColumnContent

/// Conteúdo de colunas de uma tabela.
@available(macOS 12.0, *)
@preconcurrency @MainActor public protocol TableColumnContent<TableRowValue, TableColumnSortComparator> {
    associatedtype TableRowValue: Identifiable = Self.TableColumnBody.TableRowValue
    associatedtype TableColumnSortComparator: SortComparator = Self.TableColumnBody.TableColumnSortComparator
    associatedtype TableColumnBody: TableColumnContent
    nonisolated var tableColumnBody: Self.TableColumnBody { get }
    nonisolated static func _makeContent(content: _GraphValue<Self>, inputs: _TableColumnInputs) -> _TableColumnOutputs
    @available(macOS 14.4, *)
    nonisolated static func _tableColumnCount(inputs: _TableColumnInputs) -> Int?
    /// mOS: as colunas deste conteúdo, na ordem
    nonisolated func _mosTableColumns() -> [_MOSTableColumnSpec]
}

@available(macOS 12.0, *)
extension TableColumnContent where Self.TableColumnSortComparator == Self.TableColumnBody.TableColumnSortComparator,
    Self.TableRowValue == Self.TableColumnBody.TableRowValue {
    nonisolated public static func _makeContent(content: _GraphValue<Self>, inputs: _TableColumnInputs) -> _TableColumnOutputs {
        _TableColumnOutputs()
    }
}

@available(macOS 14.4, *)
extension TableColumnContent {
    /// Quantas colunas o conteúdo tem, se fixo (nil: depende dos dados).
    nonisolated public static func _tableColumnCount(inputs: _TableColumnInputs) -> Int? { nil }
}

@available(macOS 12.0, *)
extension TableColumnContent {
    nonisolated public func _mosTableColumns() -> [_MOSTableColumnSpec] { tableColumnBody._mosTableColumns() }
}

/// Conteúdo primitivo (corpo Never): a ABI pede o `tableColumnBody`, que nunca é lido.
@available(macOS 12.0, *)
extension TableColumnContent where TableColumnBody == Never {
    nonisolated public var tableColumnBody: Never { fatalError("tableColumnBody de conteúdo primitivo") }
}

@available(macOS 12.0, *)
extension Never: TableColumnContent {
    public typealias TableColumnSortComparator = Never
    public typealias TableColumnBody = Never
    @available(macOS 14.4, *)
    nonisolated public static func _tableColumnCount(inputs: _TableColumnInputs) -> Int? { 0 }
    nonisolated public func _mosTableColumns() -> [_MOSTableColumnSpec] { [] }
}

// MARK: - TableColumn

/// Uma coluna: título, conteúdo de cada célula, largura e (opcional) comparador para ordenar.
@available(macOS 12.0, *)
public struct TableColumn<RowValue, Sort, Content, Label>: TableColumnContent
    where RowValue: Identifiable, Sort: SortComparator, Content: View, Label: View {
    public typealias TableRowValue = RowValue
    public typealias TableColumnSortComparator = Sort
    public typealias TableColumnBody = Never

    var label: Label
    var content: (RowValue) -> Content
    var comparator: Sort?
    var minWidth: CGFloat?
    var idealWidth: CGFloat?
    var maxWidth: CGFloat?
    var fixedToHeader = false

    init(label: Label, comparator: Sort?, content: @escaping (RowValue) -> Content) {
        self.label = label
        self.comparator = comparator
        self.content = content
    }

    public static func _makeContent(content: _GraphValue<TableColumn<RowValue, Sort, Content, Label>>, inputs: _TableColumnInputs) -> _TableColumnOutputs {
        _TableColumnOutputs()
    }
    @available(macOS 14.4, *)
    public static func _tableColumnCount(inputs: _TableColumnInputs) -> Int? { 1 }

    nonisolated public func _mosTableColumns() -> [_MOSTableColumnSpec] {
        let content = self.content
        return [_MOSTableColumnSpec(
            header: AnyView(label),
            cell: { AnyView(content($0 as! RowValue)) },
            minWidth: minWidth, idealWidth: idealWidth, maxWidth: maxWidth, fixedToHeader: fixedToHeader,
            comparator: comparator.map { $0 as Any })]
    }
}

@available(macOS 12.0, *)
extension TableColumn where RowValue == Sort.Compared, Label == Text {
    nonisolated public init(_ titleKey: LocalizedStringKey, sortUsing comparator: Sort, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: comparator, content: content)
    }
    @_disfavoredOverload
    nonisolated public init<S>(_ title: S, sortUsing comparator: Sort, @ViewBuilder content: @escaping (RowValue) -> Content) where S: StringProtocol {
        self.init(label: Text(title), comparator: comparator, content: content)
    }
    @available(macOS 13.5, *)
    nonisolated public init(_ text: Text, sortUsing comparator: Sort, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: comparator, content: content)
    }
}

@available(macOS 12.0, *)
extension TableColumn where Sort == Never, Label == Text {
    nonisolated public init(_ titleKey: LocalizedStringKey, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: nil, content: content)
    }
    @_disfavoredOverload
    nonisolated public init<S>(_ title: S, @ViewBuilder content: @escaping (RowValue) -> Content) where S: StringProtocol {
        self.init(label: Text(title), comparator: nil, content: content)
    }
    @available(macOS 13.5, *)
    nonisolated public init(_ text: Text, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: nil, content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, String>) where Content == Text {
        self.init(label: Text(titleKey), comparator: nil, content: { Text(verbatim: $0[keyPath: value]) })
    }
    @_disfavoredOverload
    nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, String>) where Content == Text, S: StringProtocol {
        self.init(label: Text(title), comparator: nil, content: { Text(verbatim: $0[keyPath: value]) })
    }
    @available(macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, String>) where Content == Text {
        self.init(label: text, comparator: nil, content: { Text(verbatim: $0[keyPath: value]) })
    }
}

// colunas ordenáveis por um valor da linha (KeyPathComparator do Foundation)
@available(macOS 12.0, *)
extension TableColumn where Sort == KeyPathComparator<RowValue>, Label == Text {
    nonisolated public init<V>(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, V>,
                               @ViewBuilder content: @escaping (RowValue) -> Content) where V: Comparable {
        self.init(label: Text(titleKey), comparator: KeyPathComparator(value), content: content)
    }
    @_disfavoredOverload
    nonisolated public init<S, V>(_ title: S, value: KeyPath<RowValue, V>,
                                  @ViewBuilder content: @escaping (RowValue) -> Content) where S: StringProtocol, V: Comparable {
        self.init(label: Text(title), comparator: KeyPathComparator(value), content: content)
    }
    nonisolated public init<V>(_ text: Text, value: KeyPath<RowValue, V>,
                               @ViewBuilder content: @escaping (RowValue) -> Content) where V: Comparable {
        self.init(label: text, comparator: KeyPathComparator(value), content: content)
    }
    nonisolated public init<V, C>(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, V>, comparator: C,
                                  @ViewBuilder content: @escaping (RowValue) -> Content) where V == C.Compared, C: SortComparator {
        self.init(label: Text(titleKey), comparator: KeyPathComparator(value, comparator: comparator), content: content)
    }
    @_disfavoredOverload
    nonisolated public init<S, V, C>(_ title: S, value: KeyPath<RowValue, V>, comparator: C,
                                     @ViewBuilder content: @escaping (RowValue) -> Content)
        where S: StringProtocol, V == C.Compared, C: SortComparator {
        self.init(label: Text(title), comparator: KeyPathComparator(value, comparator: comparator), content: content)
    }
    nonisolated public init<V, C>(_ text: Text, value: KeyPath<RowValue, V>, comparator: C,
                                  @ViewBuilder content: @escaping (RowValue) -> Content) where V == C.Compared, C: SortComparator {
        self.init(label: text, comparator: KeyPathComparator(value, comparator: comparator), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, String>,
                            comparator: String.StandardComparator = .localizedStandard) where Content == Text {
        self.init(label: Text(titleKey), comparator: KeyPathComparator(value, comparator: comparator),
                  content: { Text(verbatim: $0[keyPath: value]) })
    }
    @_disfavoredOverload
    nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, String>,
                               comparator: String.StandardComparator = .localizedStandard) where Content == Text, S: StringProtocol {
        self.init(label: Text(title), comparator: KeyPathComparator(value, comparator: comparator),
                  content: { Text(verbatim: $0[keyPath: value]) })
    }
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, String>,
                            comparator: String.StandardComparator = .localizedStandard) where Content == Text {
        self.init(label: text, comparator: KeyPathComparator(value, comparator: comparator),
                  content: { Text(verbatim: $0[keyPath: value]) })
    }
}

@available(macOS 12.0, *)
extension TableColumn {
    /// Largura fixa (nil: a coluna se ajusta).
    nonisolated public func width(_ width: CGFloat? = nil) -> TableColumn<RowValue, Sort, Content, Label> {
        var c = self
        c.minWidth = width
        c.idealWidth = width
        c.maxWidth = width
        return c
    }
    /// Limites de largura.
    nonisolated public func width(min: CGFloat? = nil, ideal: CGFloat? = nil, max: CGFloat? = nil) -> TableColumn<RowValue, Sort, Content, Label> {
        var c = self
        c.minWidth = min
        c.idealWidth = ideal
        c.maxWidth = max
        return c
    }
    @available(*, deprecated, message: "Please pass one or more parameters to modify a column's width.")
    @_alwaysEmitIntoClient
    nonisolated public func width() -> TableColumn<RowValue, Sort, Content, Label> { self }
}

// MARK: - modificadores de coluna

/// Coluna com um ajuste na especificação (alinhamento, identificador, visibilidade...).
@available(macOS 12.0, *)
struct _MOSTableColumnTransform<Base>: TableColumnContent where Base: TableColumnContent {
    typealias TableRowValue = Base.TableRowValue
    typealias TableColumnSortComparator = Base.TableColumnSortComparator
    typealias TableColumnBody = Never
    var base: Base
    var transform: (inout _MOSTableColumnSpec) -> Void

    static func _makeContent(content: _GraphValue<Self>, inputs: _TableColumnInputs) -> _TableColumnOutputs { _TableColumnOutputs() }
    nonisolated func _mosTableColumns() -> [_MOSTableColumnSpec] {
        base._mosTableColumns().map { var s = $0; transform(&s); return s }
    }
}

@available(macOS 14.0, *)
extension TableColumnContent {
    /// Visibilidade da coluna quando a personalização não diz nada.
    @MainActor @preconcurrency public func defaultVisibility(_ visibility: Visibility) -> some TableColumnContent<Self.TableRowValue, Self.TableColumnSortComparator> {
        _MOSTableColumnTransform(base: self) { $0.defaultVisibility = visibility }
    }
    /// Identificador da coluna na TableColumnCustomization.
    @MainActor @preconcurrency public func customizationID(_ id: String) -> some TableColumnContent<Self.TableRowValue, Self.TableColumnSortComparator> {
        _MOSTableColumnTransform(base: self) { $0.customizationID = id }
    }
    /// O que o usuário não pode personalizar nesta coluna.
    @MainActor @preconcurrency public func disabledCustomizationBehavior(_ behavior: TableColumnCustomizationBehavior) -> some TableColumnContent<Self.TableRowValue, Self.TableColumnSortComparator> {
        _MOSTableColumnTransform(base: self) { $0.disabledCustomization = behavior }
    }
    /// Alinhamento do conteúdo e do título da coluna.
    @MainActor @preconcurrency public func alignment(_ alignment: TableColumnAlignment) -> some TableColumnContent<Self.TableRowValue, Self.TableColumnSortComparator> {
        _MOSTableColumnTransform(base: self) { $0.alignment = alignment }
    }
}

// MARK: - TableColumnAlignment

/// Alinhamento de uma coluna.
@available(macOS 14.0, *)
public struct TableColumnAlignment: Hashable, Sendable {
    enum Kind: Hashable, Sendable { case automatic, leading, center, trailing, numeric }
    let kind: Kind
    let numberingSystem: Locale.NumberingSystem?

    public static var automatic: TableColumnAlignment { .init(kind: .automatic, numberingSystem: nil) }
    public static var leading: TableColumnAlignment { .init(kind: .leading, numberingSystem: nil) }
    public static var center: TableColumnAlignment { .init(kind: .center, numberingSystem: nil) }
    public static var trailing: TableColumnAlignment { .init(kind: .trailing, numberingSystem: nil) }
    /// Números: à direita nos sistemas de escrita da esquerda para a direita.
    public static var numeric: TableColumnAlignment { .init(kind: .numeric, numberingSystem: nil) }
    public static func numeric(_ numberingSystem: Locale.NumberingSystem) -> TableColumnAlignment {
        .init(kind: .numeric, numberingSystem: numberingSystem)
    }

    /// alinhamento horizontal equivalente (mOS)
    var horizontal: HorizontalAlignment {
        switch kind {
        case .automatic, .leading: .leading
        case .center: .center
        case .trailing, .numeric: .trailing
        }
    }
}

// MARK: - TableColumnBuilder

/// Construtor das colunas de uma tabela.
@available(macOS 12.0, *)
@resultBuilder
public struct TableColumnBuilder<RowValue, Sort> where RowValue: Identifiable, Sort: SortComparator {
    @_alwaysEmitIntoClient
    public static func buildExpression<Content, Label>(_ column: TableColumn<RowValue, Sort, Content, Label>) -> TableColumn<RowValue, Sort, Content, Label>
        where Content: View, Label: View { column }
    @_alwaysEmitIntoClient @_disfavoredOverload
    public static func buildExpression<Content, Label>(_ column: TableColumn<RowValue, Never, Content, Label>) -> TableColumn<RowValue, Never, Content, Label>
        where Content: View, Label: View { column }
    @_alwaysEmitIntoClient
    public static func buildExpression<Column>(_ column: Column) -> Column
        where RowValue == Column.TableRowValue, Sort == Column.TableColumnSortComparator, Column: TableColumnContent { column }
    @_alwaysEmitIntoClient @_disfavoredOverload
    public static func buildExpression<Column>(_ column: Column) -> Column
        where RowValue == Column.TableRowValue, Column: TableColumnContent, Column.TableColumnSortComparator == Never { column }
    @_alwaysEmitIntoClient
    public static func buildBlock<Column>(_ column: Column) -> Column
        where RowValue == Column.TableRowValue, Sort == Column.TableColumnSortComparator, Column: TableColumnContent { column }
    @_alwaysEmitIntoClient @_disfavoredOverload
    public static func buildBlock<Column>(_ column: Column) -> Column
        where RowValue == Column.TableRowValue, Column: TableColumnContent, Column.TableColumnSortComparator == Never { column }
    /// mOS: várias colunas (a Apple tem uma sobrecarga por aridade, todas inline no app)
    @_alwaysEmitIntoClient
    public static func buildBlock<each C>(_ c: repeat each C) -> TupleTableColumnContent<RowValue, Sort, (repeat each C)>
        where repeat each C: TableColumnContent {
        TupleTableColumnContent((repeat each c), valueType: RowValue.self, sortType: Sort.self)
    }
}

@available(macOS 14.4, *)
extension TableColumnBuilder {
    @_alwaysEmitIntoClient
    public static func buildIf<C>(_ content: C?) -> C? where RowValue == C.TableRowValue, Sort == C.TableColumnSortComparator, C: TableColumnContent { content }
    @_alwaysEmitIntoClient @_disfavoredOverload
    public static func buildIf<C>(_ content: C?) -> C? where RowValue == C.TableRowValue, C: TableColumnContent, C.TableColumnSortComparator == Never { content }
    @_alwaysEmitIntoClient
    public static func buildEither<T, F>(first: T) -> _ConditionalContent<T, F>
        where RowValue == T.TableRowValue, Sort == T.TableColumnSortComparator, T: TableColumnContent, F: TableColumnContent,
        T.TableColumnSortComparator == F.TableColumnSortComparator, T.TableRowValue == F.TableRowValue {
        _ConditionalContent<T, F>(storage: .trueContent(first))
    }
    @_alwaysEmitIntoClient
    public static func buildEither<T, F>(second: F) -> _ConditionalContent<T, F>
        where RowValue == T.TableRowValue, Sort == T.TableColumnSortComparator, T: TableColumnContent, F: TableColumnContent,
        T.TableColumnSortComparator == F.TableColumnSortComparator, T.TableRowValue == F.TableRowValue {
        _ConditionalContent<T, F>(storage: .falseContent(second))
    }
}

/// Várias colunas lado a lado (o que o construtor monta).
@available(macOS 12.0, *)
@frozen
public struct TupleTableColumnContent<RowValue, Sort, T>: TableColumnContent where RowValue: Identifiable, Sort: SortComparator {
    public typealias TableRowValue = RowValue
    public typealias TableColumnSortComparator = Sort
    public typealias TableColumnBody = Never
    public var value: T

    @inlinable
    nonisolated internal init(_ value: T, valueType: RowValue.Type, sortType: Sort.Type) {
        self.value = value
    }

    public static func _makeContent(content: _GraphValue<TupleTableColumnContent<RowValue, Sort, T>>, inputs: _TableColumnInputs) -> _TableColumnOutputs {
        _TableColumnOutputs()
    }
    @available(macOS 14.4, *)
    public static func _tableColumnCount(inputs: _TableColumnInputs) -> Int? { nil }

    nonisolated public func _mosTableColumns() -> [_MOSTableColumnSpec] {
        if let single = value as? any TableColumnContent { return single._mosTableColumns() }
        return Mirror(reflecting: value).children.flatMap { ($0.value as? any TableColumnContent)?._mosTableColumns() ?? [] }
    }
}

@available(macOS 12.0, *)
extension Group: TableColumnContent where Content: TableColumnContent {
    public typealias TableRowValue = Content.TableRowValue
    public typealias TableColumnSortComparator = Content.TableColumnSortComparator
    public typealias TableColumnBody = Never
    @_disfavoredOverload @inlinable
    nonisolated public init<R, C>(@TableColumnBuilder<R, C> content: () -> Content) where R == Content.TableRowValue, C == Content.TableColumnSortComparator {
        self = _mosGroup(content())
    }
    nonisolated public static func _makeContent(content: _GraphValue<Group<Content>>, inputs: _TableColumnInputs) -> _TableColumnOutputs {
        _TableColumnOutputs()
    }
    nonisolated public func _mosTableColumns() -> [_MOSTableColumnSpec] { _mosGroupContent(self)._mosTableColumns() }
}

@available(macOS 14.4, *)
extension _ConditionalContent: TableColumnContent where TrueContent: TableColumnContent, FalseContent: TableColumnContent {
    public typealias TableRowValue = TrueContent.TableRowValue
    public typealias TableColumnSortComparator = TrueContent.TableColumnSortComparator
    public typealias TableColumnBody = Never
    nonisolated public static func _makeContent(content: _GraphValue<_ConditionalContent<TrueContent, FalseContent>>, inputs: _TableColumnInputs) -> _TableColumnOutputs {
        _TableColumnOutputs()
    }
    nonisolated public static func _tableColumnCount(inputs: _TableColumnInputs) -> Int? { nil }
    @usableFromInline
    internal init(storage: _ConditionalContent<TrueContent, FalseContent>.Storage) {
        self.init(_storage: storage)
    }
    nonisolated public func _mosTableColumns() -> [_MOSTableColumnSpec] {
        switch storage {
        case let .trueContent(c): c._mosTableColumns()
        case let .falseContent(c): c._mosTableColumns()
        }
    }
}

@available(macOS 14.4, *)
extension Optional: TableColumnContent where Wrapped: TableColumnContent {
    public typealias TableRowValue = Wrapped.TableRowValue
    public typealias TableColumnSortComparator = Wrapped.TableColumnSortComparator
    public typealias TableColumnBody = Never
    nonisolated public static func _makeContent(content: _GraphValue<Optional<Wrapped>>, inputs: _TableColumnInputs) -> _TableColumnOutputs {
        _TableColumnOutputs()
    }
    nonisolated public static func _tableColumnCount(inputs: _TableColumnInputs) -> Int? { nil }
    nonisolated public func _mosTableColumns() -> [_MOSTableColumnSpec] { self?._mosTableColumns() ?? [] }
}

/// Colunas geradas a partir de uma coleção.
@available(macOS 14.4, *)
public struct TableColumnForEach<Data, ID, RowValue, Sort, Content>: TableColumnContent
    where Data: RandomAccessCollection, ID: Hashable, RowValue == Content.TableRowValue, Sort == Content.TableColumnSortComparator,
    Content: TableColumnContent {
    public typealias TableRowValue = RowValue
    public typealias TableColumnSortComparator = Sort
    public typealias TableColumnBody = Never
    public var data: Data
    public var content: (Data.Element) -> Content

    nonisolated public init(_ data: Data,
                            @TableColumnBuilder<TableColumnForEach<Data, ID, RowValue, Sort, Content>.TableRowValue, TableColumnForEach<Data, ID, RowValue, Sort, Content>.TableColumnSortComparator>
                            content: @escaping (Data.Element) -> Content) where ID == Data.Element.ID, Data.Element: Identifiable {
        self.data = data
        self.content = content
    }
    nonisolated public init(_ data: Data, id: KeyPath<Data.Element, ID>,
                            @TableColumnBuilder<TableColumnForEach<Data, ID, RowValue, Sort, Content>.TableRowValue, TableColumnForEach<Data, ID, RowValue, Sort, Content>.TableColumnSortComparator>
                            content: @escaping (Data.Element) -> Content) {
        self.data = data
        self.content = content
    }
    nonisolated public init(_ data: Range<Int>,
                            @TableColumnBuilder<TableColumnForEach<Range<Int>, Int, RowValue, Sort, Content>.TableRowValue, TableColumnForEach<Range<Int>, Int, RowValue, Sort, Content>.TableColumnSortComparator>
                            content: @escaping (Int) -> Content) where Data == Range<Int>, ID == Int {
        self.data = data
        self.content = content
    }
    public static func _makeContent(content: _GraphValue<TableColumnForEach<Data, ID, RowValue, Sort, Content>>, inputs: _TableColumnInputs) -> _TableColumnOutputs {
        _TableColumnOutputs()
    }
    nonisolated public func _mosTableColumns() -> [_MOSTableColumnSpec] { data.flatMap { content($0)._mosTableColumns() } }
}

// MARK: - disponibilidade limitada (`if #available` no construtor de colunas)

@available(macOS 14.5, *)
@usableFromInline
internal class LimitedAvailabilityTableColumnContentStorageBase<TableRowValue, TableColumnSortComparator>
    where TableRowValue: Identifiable, TableColumnSortComparator: SortComparator {
    let columns: () -> [_MOSTableColumnSpec]
    init(columns: @escaping () -> [_MOSTableColumnSpec]) { self.columns = columns }
    @usableFromInline deinit {}
}

@available(macOS 14.5, *)
@usableFromInline
@frozen
internal struct LimitedAvailabilityTableColumnContent<TableRowValue, TableColumnSortComparator>: TableColumnContent
    where TableRowValue: Identifiable, TableColumnSortComparator: SortComparator {
    @usableFromInline typealias TableColumnBody = Never
    internal let storage: LimitedAvailabilityTableColumnContentStorageBase<TableRowValue, TableColumnSortComparator>

    @usableFromInline
    nonisolated internal init(erasing: some TableColumnContent<TableRowValue, TableColumnSortComparator>) {
        storage = .init(columns: { erasing._mosTableColumns() })
    }
    @usableFromInline
    static func _makeContent(content: _GraphValue<LimitedAvailabilityTableColumnContent<TableRowValue, TableColumnSortComparator>>, inputs: _TableColumnInputs) -> _TableColumnOutputs {
        _TableColumnOutputs()
    }
    @usableFromInline
    nonisolated func _mosTableColumns() -> [_MOSTableColumnSpec] { storage.columns() }
}

@available(macOS 14.5, *)
extension TableColumnBuilder {
    @_alwaysEmitIntoClient
    public static func buildLimitedAvailability(_ content: any TableColumnContent<RowValue, Sort>) -> some TableColumnContent<RowValue, Sort> {
        LimitedAvailabilityTableColumnContent<_, _>(erasing: content)
    }
}

// MARK: - TableRowContent

/// Conteúdo de linhas de uma tabela.
@available(macOS 12.0, *)
@preconcurrency @MainActor public protocol TableRowContent<TableRowValue> {
    associatedtype TableRowValue: Identifiable = Self.TableRowBody.TableRowValue
    associatedtype TableRowBody: TableRowContent
    @MainActor @preconcurrency var tableRowBody: Self.TableRowBody { get }
    nonisolated static func _makeRows(content: _GraphValue<Self>, inputs: _TableRowInputs) -> _TableRowOutputs
    nonisolated static func _tableRowCount(inputs: _TableRowInputs) -> Int?
    @available(macOS 14.0, *)
    nonisolated static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool
    /// mOS: as linhas deste conteúdo, na ordem
    func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec]
}

@available(macOS 12.0, *)
extension TableRowContent {
    nonisolated public static func _makeRows(content: _GraphValue<Self>, inputs: _TableRowInputs) -> _TableRowOutputs { _TableRowOutputs() }
    nonisolated public static func _tableRowCount(inputs: _TableRowInputs) -> Int? { nil }
    @available(macOS 14.0, *)
    nonisolated public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { false }
    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] { tableRowBody._mosTableRows(context) }
}

/// Conteúdo primitivo (corpo Never): a ABI pede o `tableRowBody`, que nunca é lido.
@available(macOS 12.0, *)
extension TableRowContent where TableRowBody == Never {
    public var tableRowBody: Never { fatalError("tableRowBody de conteúdo primitivo") }
}

@available(macOS 12.0, *)
extension Never {
    public typealias TableRowValue = Never
}

@available(macOS 12.0, *)
extension Never: TableRowContent {
    public typealias TableRowBody = Never
    nonisolated public static func _tableRowCount(inputs: _TableRowInputs) -> Int? { 0 }
    @available(macOS 14.0, *)
    nonisolated public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { false }
    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] { [] }
}

/// Uma linha com um valor.
@available(macOS 12.0, *)
public struct TableRow<Value>: TableRowContent where Value: Identifiable {
    public typealias TableRowValue = Value
    public typealias TableRowBody = Never
    var value: Value

    nonisolated public init(_ value: Value) { self.value = value }

    public static func _tableRowCount(inputs: _TableRowInputs) -> Int? { 1 }
    public static func _makeRows(content: _GraphValue<TableRow<Value>>, inputs: _TableRowInputs) -> _TableRowOutputs { _TableRowOutputs() }
    @available(macOS 14.0, *)
    public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { false }

    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] {
        [_MOSTableRowSpec(kind: .value(value, id: AnyHashable(value.id)), depth: context.depth)]
    }
}

/// Nenhuma linha.
@available(macOS 13.0, *)
public struct EmptyTableRowContent<Value>: TableRowContent where Value: Identifiable {
    public typealias TableRowValue = Value
    public typealias TableRowBody = Never
    init() {}
    public static func _makeRows(content: _GraphValue<EmptyTableRowContent<Value>>, inputs: _TableRowInputs) -> _TableRowOutputs { _TableRowOutputs() }
    public static func _tableRowCount(inputs: _TableRowInputs) -> Int? { 0 }
    @available(macOS 14.0, *)
    public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { false }
    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] { [] }
}

/// Linha de cabeçalho de uma seção (uma view que ocupa a largura da tabela).
@available(macOS 13.0, *)
public struct TableHeaderRowContent<Value, Content>: TableRowContent where Value: Identifiable, Content: View {
    public typealias TableRowValue = Value
    var content: Content

    init(content: Content) { self.content = content }

    /// O cabeçalho não tem linhas de valor; quem desenha é o `_mosTableRows`.
    nonisolated public var tableRowBody: some TableRowContent { EmptyTableRowContent<Value>() }
    @available(macOS 14.0, *)
    public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { false }

    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] {
        [_MOSTableRowSpec(kind: .header(AnyView(content)), depth: context.depth, selectable: false)]
    }
}

/// Várias linhas (o que o construtor monta).
@available(macOS 12.0, *)
@frozen
public struct TupleTableRowContent<Value, T>: TableRowContent where Value: Identifiable {
    public typealias TableRowValue = Value
    public typealias TableRowBody = Never
    public var value: T

    @inlinable
    nonisolated internal init(_ value: T, ofType: TupleTableRowContent<Value, T>.TableRowValue.Type) { self.value = value }

    public static func _makeRows(content: _GraphValue<TupleTableRowContent<Value, T>>, inputs: _TableRowInputs) -> _TableRowOutputs { _TableRowOutputs() }
    public static func _tableRowCount(inputs: _TableRowInputs) -> Int? { nil }
    @available(macOS 14.0, *)
    public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { false }

    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] {
        if let single = value as? any TableRowContent { return single._mosTableRows(context) }
        return Mirror(reflecting: value).children.flatMap { ($0.value as? any TableRowContent)?._mosTableRows(context) ?? [] }
    }
}

/// Construtor das linhas de uma tabela.
@available(macOS 12.0, *)
@resultBuilder
public struct TableRowBuilder<Value> where Value: Identifiable {
    @_alwaysEmitIntoClient
    public static func buildExpression<Content>(_ content: Content) -> Content where Value == Content.TableRowValue, Content: TableRowContent { content }
    @_alwaysEmitIntoClient
    public static func buildBlock<C>(_ content: C) -> C where Value == C.TableRowValue, C: TableRowContent { content }
    /// mOS: várias linhas (a Apple tem uma sobrecarga por aridade, todas inline no app)
    @_alwaysEmitIntoClient
    public static func buildBlock<each C>(_ c: repeat each C) -> TupleTableRowContent<Value, (repeat each C)> where repeat each C: TableRowContent {
        TupleTableRowContent((repeat each c), ofType: Value.self)
    }
}

@available(macOS 13.0, *)
extension TableRowBuilder {
    @_alwaysEmitIntoClient
    public static func buildIf<C>(_ content: C?) -> C? where Value == C.TableRowValue, C: TableRowContent { content }
    @_alwaysEmitIntoClient
    public static func buildEither<T, F>(first: T) -> _ConditionalContent<T, F>
        where Value == T.TableRowValue, T: TableRowContent, F: TableRowContent, T.TableRowValue == F.TableRowValue {
        _ConditionalContent<T, F>(storage: .trueContent(first))
    }
    @_alwaysEmitIntoClient
    public static func buildEither<T, F>(second: F) -> _ConditionalContent<T, F>
        where Value == T.TableRowValue, T: TableRowContent, F: TableRowContent, T.TableRowValue == F.TableRowValue {
        _ConditionalContent<T, F>(storage: .falseContent(second))
    }
}

@available(macOS 13.0, *)
extension _ConditionalContent: TableRowContent where TrueContent: TableRowContent, FalseContent: TableRowContent {
    public typealias TableRowValue = TrueContent.TableRowValue
    public typealias TableRowBody = Never
    nonisolated public static func _makeRows(content: _GraphValue<_ConditionalContent<TrueContent, FalseContent>>, inputs: _TableRowInputs) -> _TableRowOutputs {
        _TableRowOutputs()
    }
    nonisolated public static func _tableRowCount(inputs: _TableRowInputs) -> Int? { nil }
    @available(macOS 14.0, *)
    nonisolated public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { false }
    @usableFromInline
    internal init(storage: _ConditionalContent<TrueContent, FalseContent>.Storage) {
        self.init(_storage: storage)
    }
    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] {
        switch storage {
        case let .trueContent(c): c._mosTableRows(context)
        case let .falseContent(c): c._mosTableRows(context)
        }
    }
}

@available(macOS 13.0, *)
extension Optional: TableRowContent where Wrapped: TableRowContent {
    public typealias TableRowValue = Wrapped.TableRowValue
    public typealias TableRowBody = Never
    nonisolated public static func _makeRows(content: _GraphValue<Optional<Wrapped>>, inputs: _TableRowInputs) -> _TableRowOutputs { _TableRowOutputs() }
    nonisolated public static func _tableRowCount(inputs: _TableRowInputs) -> Int? { nil }
    @available(macOS 14.0, *)
    nonisolated public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { false }
    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] { self?._mosTableRows(context) ?? [] }
}

@available(macOS 12.0, *)
extension Group: TableRowContent where Content: TableRowContent {
    public typealias TableRowValue = Content.TableRowValue
    public typealias TableRowBody = Never
    @_disfavoredOverload @inlinable
    nonisolated public init<R>(@TableRowBuilder<R> content: () -> Content) where R == Content.TableRowValue {
        self = _mosGroup(content())
    }
    nonisolated public static func _makeRows(content: _GraphValue<Group<Content>>, inputs: _TableRowInputs) -> _TableRowOutputs { _TableRowOutputs() }
    nonisolated public static func _tableRowCount(inputs: _TableRowInputs) -> Int? { nil }
    @available(macOS 14.0, *)
    nonisolated public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { false }
    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] { _mosGroupContent(self)._mosTableRows(context) }
}

// MARK: - ForEach de linhas

/// Linhas que vêm de uma coleção.
@available(macOS 12.0, *)
public protocol DynamicTableRowContent: TableRowContent {
    associatedtype Data: Collection
    var data: Self.Data { get }
}

@available(macOS 12.0, *)
extension ForEach: TableRowContent where Content: TableRowContent {
    public typealias TableRowValue = Content.TableRowValue
    public typealias TableRowBody = Never
    nonisolated public static func _makeRows(content: _GraphValue<ForEach<Data, ID, Content>>, inputs: _TableRowInputs) -> _TableRowOutputs { _TableRowOutputs() }
    @available(macOS 14.0, *)
    nonisolated public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { false }

    @_disfavoredOverload @_alwaysEmitIntoClient
    nonisolated public init<V>(_ data: Data, @TableRowBuilder<V> content: @escaping (Data.Element) -> Content)
        where ID == Data.Element.ID, V == Content.TableRowValue, Data.Element: Identifiable {
        self.init(data, id: \Data.Element.id, content: content)
    }
    @_disfavoredOverload
    nonisolated public init<V>(_ data: Data, id: KeyPath<Data.Element, ID>, @TableRowBuilder<V> content: @escaping (Data.Element) -> Content)
        where V == Content.TableRowValue {
        self = _mosTableForEach(data, id: id, content: content)
    }
    @_alwaysEmitIntoClient @_disfavoredOverload
    nonisolated public init(_ data: Data) where ID == Data.Element.ID, Content == TableRow<Data.Element>, Data.Element: Identifiable {
        self.init(data, id: \Data.Element.id) { TableRow($0) }
    }
    @_disfavoredOverload
    nonisolated public init<V>(_ data: Range<Int>, @TableRowBuilder<V> content: @escaping (Int) -> Content)
        where Data == Range<Int>, ID == Int, V == Content.TableRowValue {
        self = _mosTableForEach(data, id: \Int.self, content: content)
    }

    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] {
        data.flatMap { content($0)._mosTableRows(context) }
    }
}

@available(macOS 12.0, *)
extension ForEach where Content: TableRowContent {
    @available(*, unavailable, message: "This symbol only exists for ABI compatibility and should never be used directly.")
    @usableFromInline
    internal init(_ data: Data, @TableRowBuilder<Data.Element> content: @escaping (Data.Element) -> Content)
        where ID == Data.Element.ID, Data.Element == Content.TableRowValue {
        self = _mosTableForEach(data, id: \Data.Element.id, content: content)
    }
}

@available(macOS 12.0, *)
extension ForEach: DynamicTableRowContent where Content: TableRowContent {}

/// As linhas de uma coleção de valores identificáveis (o que `Table(dados) { colunas }` usa).
@available(macOS 12.0, *)
public struct TableForEachContent<Data>: TableRowContent where Data: RandomAccessCollection, Data.Element: Identifiable {
    public typealias TableRowValue = Data.Element
    var data: Data

    init(_ data: Data) { self.data = data }

    nonisolated public var tableRowBody: some TableRowContent {
        _mosTableForEach(data, id: \Data.Element.id) { TableRow($0) }
    }
}

/// As linhas de uma coleção hierárquica (o que `Table(dados, children:) { colunas }` usa).
@available(macOS 14.0, *)
public struct TableOutlineGroupContent<Data>: TableRowContent where Data: RandomAccessCollection, Data.Element: Identifiable {
    public typealias TableRowValue = Data.Element
    var data: Data
    var children: KeyPath<Data.Element, Data?>

    nonisolated public var tableRowBody: some TableRowContent {
        OutlineGroup(data, children: children)
    }
}

// MARK: - seções

@available(macOS 13.0, *)
extension Section: TableRowContent where Parent: TableRowContent, Content: TableRowContent, Footer: TableRowContent {
    public typealias TableRowValue = Content.TableRowValue
    public typealias TableRowBody = Never
    nonisolated public static func _makeRows(content: _GraphValue<Section<Parent, Content, Footer>>, inputs: _TableRowInputs) -> _TableRowOutputs {
        _TableRowOutputs()
    }
    nonisolated public static func _tableRowCount(inputs: _TableRowInputs) -> Int? { nil }
    @available(macOS 14.0, *)
    nonisolated public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { false }

    nonisolated public init<V, H>(@TableRowBuilder<V> content: () -> Content, @ViewBuilder header: () -> H)
        where Parent == TableHeaderRowContent<V, H>, Footer == EmptyTableRowContent<V>, V == Content.TableRowValue, H: View {
        self.init(header: TableHeaderRowContent(content: header()), content: content(), footer: EmptyTableRowContent())
    }
    nonisolated public init<V>(_ titleKey: LocalizedStringKey, @TableRowBuilder<V> content: () -> Content)
        where Parent == TableHeaderRowContent<V, Text>, Footer == EmptyTableRowContent<V>, V == Content.TableRowValue {
        self.init(header: TableHeaderRowContent(content: Text(titleKey)), content: content(), footer: EmptyTableRowContent())
    }
    @_disfavoredOverload
    nonisolated public init<V, S>(_ title: S, @TableRowBuilder<V> content: () -> Content)
        where Parent == TableHeaderRowContent<V, Text>, Footer == EmptyTableRowContent<V>, V == Content.TableRowValue, S: StringProtocol {
        self.init(header: TableHeaderRowContent(content: Text(title)), content: content(), footer: EmptyTableRowContent())
    }
    @_disfavoredOverload
    nonisolated public init<V>(@TableRowBuilder<V> content: () -> Content)
        where Parent == EmptyTableRowContent<V>, Footer == EmptyTableRowContent<V>, V == Content.TableRowValue {
        self.init(header: EmptyTableRowContent(), content: content(), footer: EmptyTableRowContent())
    }

    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] {
        let head = header._mosTableRows(context)
        let open = isExpanded?.wrappedValue ?? true
        var out = head
        if let isExpanded, !out.isEmpty {
            out[0].disclosure = (open, { isExpanded.wrappedValue.toggle() })
        }
        if open { out += content._mosTableRows(context) }
        return out + footer._mosTableRows(context)
    }
}

@available(macOS 14.0, *)
extension Section where Parent: TableRowContent, Content: TableRowContent {
    nonisolated public init<V, H>(isExpanded: Binding<Bool>, @TableRowBuilder<V> content: () -> Content, @ViewBuilder header: () -> H)
        where Parent == TableHeaderRowContent<V, H>, Footer == EmptyTableRowContent<V>, V == Content.TableRowValue, H: View {
        self.init(header: TableHeaderRowContent(content: header()), content: content(), footer: EmptyTableRowContent())
        self.isExpanded = isExpanded
    }
    nonisolated public init<V>(_ titleKey: LocalizedStringKey, isExpanded: Binding<Bool>, @TableRowBuilder<V> content: () -> Content)
        where Parent == TableHeaderRowContent<V, Text>, Footer == EmptyTableRowContent<V>, V == Content.TableRowValue {
        self.init(header: TableHeaderRowContent(content: Text(titleKey)), content: content(), footer: EmptyTableRowContent())
        self.isExpanded = isExpanded
    }
    @_disfavoredOverload
    nonisolated public init<V, S>(_ title: S, isExpanded: Binding<Bool>, @TableRowBuilder<V> content: () -> Content)
        where Parent == TableHeaderRowContent<V, Text>, Footer == EmptyTableRowContent<V>, V == Content.TableRowValue, S: StringProtocol {
        self.init(header: TableHeaderRowContent(content: Text(title)), content: content(), footer: EmptyTableRowContent())
        self.isExpanded = isExpanded
    }
}

// MARK: - linhas hierárquicas

/// Uma linha que abre e fecha as linhas filhas.
@available(macOS 14.0, *)
public struct DisclosureTableRow<Label, Content>: TableRowContent
    where Label: TableRowContent, Content: TableRowContent, Label.TableRowValue == Content.TableRowValue {
    public typealias TableRowValue = Label.TableRowValue
    var label: Label
    var content: () -> Content
    var isExpanded: Binding<Bool>?
    var id: AnyHashable

    nonisolated public init<Value>(_ value: Value, isExpanded: Binding<Bool>? = nil, @TableRowBuilder<Value> content: @escaping () -> Content)
        where Label == TableRow<Value>, Value == Content.TableRowValue {
        label = TableRow(value)
        self.content = content
        self.isExpanded = isExpanded
        id = AnyHashable(value.id)
    }

    /// As linhas são montadas pelo `_mosTableRows` (o rótulo e, se aberto, os filhos).
    nonisolated public var tableRowBody: some TableRowContent { label }
    @available(macOS 14.0, *)
    public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { true }

    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] {
        let content = self.content
        return context.disclosure(label._mosTableRows(context), id: id, binding: isExpanded) { content()._mosTableRows($0) }
    }
}

// MARK: - modificadores de linha

/// Modificador de linhas de tabela.
@available(macOS 12.0, *)
@preconcurrency @MainActor public protocol _TableRowContentModifier {
    associatedtype Body: _TableRowContentModifier
    @MainActor @preconcurrency var body: Self.Body { get }
    nonisolated static func _makeRows(modifier: _GraphValue<Self>, inputs: _TableRowInputs, body: @escaping (_Graph, _TableRowInputs) -> _TableRowOutputs) -> _TableRowOutputs
    nonisolated static func _tableRowCount(inputs: _TableRowInputs, body: @escaping (_TableRowInputs) -> Int?) -> Int?
    /// mOS: aplica o modificador às linhas já resolvidas
    func _mosModifyRows(_ rows: [_MOSTableRowSpec]) -> [_MOSTableRowSpec]
}

@available(macOS 12.0, *)
extension _TableRowContentModifier {
    nonisolated public static func _makeRows(modifier: _GraphValue<Self>, inputs: _TableRowInputs, body: @escaping (_Graph, _TableRowInputs) -> _TableRowOutputs) -> _TableRowOutputs {
        _TableRowOutputs()
    }
    nonisolated public static func _tableRowCount(inputs: _TableRowInputs, body: @escaping (_TableRowInputs) -> Int?) -> Int? {
        body(inputs)
    }
    public func _mosModifyRows(_ rows: [_MOSTableRowSpec]) -> [_MOSTableRowSpec] { body._mosModifyRows(rows) }
}

@available(macOS 12.0, *)
extension _TableRowContentModifier where Body == Never {
    public var body: Never { fatalError("body de modificador primitivo") }
}

@available(macOS 12.0, *)
extension Never: _TableRowContentModifier {
    public func _mosModifyRows(_ rows: [_MOSTableRowSpec]) -> [_MOSTableRowSpec] { rows }
}

@available(macOS 12.0, *)
extension ModifiedContent: TableRowContent where Content: TableRowContent, Modifier: _TableRowContentModifier {
    public typealias TableRowValue = Content.TableRowValue
    public typealias TableRowBody = Never
    nonisolated public static func _makeRows(content: _GraphValue<ModifiedContent<Content, Modifier>>, inputs: _TableRowInputs) -> _TableRowOutputs {
        _TableRowOutputs()
    }
    nonisolated public static func _tableRowCount(inputs: _TableRowInputs) -> Int? {
        Modifier._tableRowCount(inputs: inputs) { Content._tableRowCount(inputs: $0) }
    }
    @available(macOS 14.0, *)
    nonisolated public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { Content._containsOutlineSymbol(inputs: inputs) }
    @MainActor @preconcurrency public var tableRowBody: Never { fatalError("tableRowBody de conteúdo primitivo") }

    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] {
        modifier._mosModifyRows(content._mosTableRows(context))
    }
}

@available(macOS 12.0, *)
extension ModifiedContent: DynamicTableRowContent where Content: DynamicTableRowContent, Modifier: _TableRowContentModifier {
    public var data: Content.Data { content.data }
}

/// Decora cada linha de valor (mOS).
struct _MOSRowDecorationModifier: _TableRowContentModifier {
    typealias Body = Never
    var decorate: (inout _MOSTableRowSpec) -> Void
    func _mosModifyRows(_ rows: [_MOSTableRowSpec]) -> [_MOSTableRowSpec] {
        rows.map { r in
            guard case .value = r.kind else { return r }
            var r = r
            decorate(&r)
            return r
        }
    }
}

/// Menu de contexto das linhas.
@available(macOS 13.0, *)
@MainActor @preconcurrency public struct _ContextMenuTableRowModifier<MenuItems>: _TableRowContentModifier where MenuItems: View {
    var menuItems: MenuItems
    @MainActor @preconcurrency public var body: some _TableRowContentModifier {
        let items = menuItems
        return _MOSRowDecorationModifier { $0.decorations.append(_mosTableContextMenu(items)) }
    }
}

/// Menu de contexto das linhas com prévia (no macOS a prévia não aparece).
@available(macOS 13.0, *)
@MainActor @preconcurrency public struct _ContextMenuPreviewTableRowModifier<MenuItems, Preview>: _TableRowContentModifier
    where MenuItems: View, Preview: View {
    var menuItems: MenuItems
    var preview: Preview
    @MainActor @preconcurrency public var body: some _TableRowContentModifier {
        let items = menuItems
        return _MOSRowDecorationModifier { $0.decorations.append(_mosTableContextMenu(items)) }
    }
}

/// Ação quando o ponteiro entra ou sai de uma linha.
@available(macOS 13.0, *)
@MainActor @preconcurrency public struct _HoverTableRowModifier: _TableRowContentModifier {
    var action: (Bool) -> Void
    @MainActor @preconcurrency public var body: some _TableRowContentModifier {
        let action = self.action
        return _MOSRowDecorationModifier { $0.decorations.append(_mosTableHover(action)) }
    }
}

@available(macOS 13.0, *)
extension TableRowContent {
    @MainActor @preconcurrency
    public func contextMenu<M>(@ViewBuilder menuItems: () -> M) -> ModifiedContent<Self, _ContextMenuTableRowModifier<M>> where M: View {
        ModifiedContent(content: self, modifier: _ContextMenuTableRowModifier(menuItems: menuItems()))
    }
    @MainActor @preconcurrency
    public func contextMenu<M, P>(@ViewBuilder menuItems: () -> M, @ViewBuilder preview: () -> P)
        -> ModifiedContent<Self, _ContextMenuPreviewTableRowModifier<M, P>> where M: View, P: View {
        ModifiedContent(content: self, modifier: _ContextMenuPreviewTableRowModifier(menuItems: menuItems(), preview: preview()))
    }
}

@available(macOS 14.0, *)
extension TableRowContent {
    /// Ação quando o ponteiro entra (true) ou sai (false) de uma linha.
    @MainActor @preconcurrency
    public func onHover(perform action: @escaping (Bool) -> Void) -> some TableRowContent<Self.TableRowValue> {
        ModifiedContent(content: self, modifier: _HoverTableRowModifier(action: action))
    }
    /// Linhas que não podem ser selecionadas.
    @MainActor @preconcurrency
    public func selectionDisabled(_ isDisabled: Bool = true) -> some TableRowContent<Self.TableRowValue> {
        ModifiedContent(content: self, modifier: _MOSRowDecorationModifier { if isDisabled { $0.selectable = false } })
    }
}

// MARK: - OutlineGroup

/// Dados hierárquicos: cada elemento com filhos vira um grupo que abre e fecha.
@available(macOS 11.0, *)
public struct OutlineGroup<Data, ID, Parent, Leaf, Subgroup> where Data: RandomAccessCollection, ID: Hashable {
    enum Root {
        case single(Data.Element)
        case collection(Data)
    }
    var root: Root
    var idOf: (Data.Element) -> ID
    var childrenOf: (Data.Element) -> Data?
    var leaf: (Data.Element) -> Leaf

    var elements: [Data.Element] {
        switch root {
        case let .single(e): [e]
        case let .collection(d): Array(d)
        }
    }
}

/// Os filhos de um subgrupo de OutlineGroup.
@available(macOS 11.0, *)
public struct OutlineSubgroupChildren: View {
    var base: AnyView
    public var body: some View { base }
}

@available(macOS 11.0, *)
extension OutlineGroup where ID == Data.Element.ID, Parent: View, Parent == Leaf, Subgroup == DisclosureGroup<Parent, OutlineSubgroupChildren>,
    Data.Element: Identifiable {
    public init<DataElement>(_ root: DataElement, children: KeyPath<DataElement, Data?>, @ViewBuilder content: @escaping (DataElement) -> Leaf)
        where ID == DataElement.ID, DataElement: Identifiable, DataElement == Data.Element {
        self.init(root: .single(root), idOf: { $0.id }, childrenOf: { $0[keyPath: children] }, leaf: content)
    }
    public init<DataElement>(_ data: Data, children: KeyPath<DataElement, Data?>, @ViewBuilder content: @escaping (DataElement) -> Leaf)
        where ID == DataElement.ID, DataElement: Identifiable, DataElement == Data.Element {
        self.init(root: .collection(data), idOf: { $0.id }, childrenOf: { $0[keyPath: children] }, leaf: content)
    }
}

@available(macOS 11.0, *)
extension OutlineGroup where Parent: View, Parent == Leaf, Subgroup == DisclosureGroup<Parent, OutlineSubgroupChildren> {
    public init<DataElement>(_ root: DataElement, id: KeyPath<DataElement, ID>, children: KeyPath<DataElement, Data?>,
                             @ViewBuilder content: @escaping (DataElement) -> Leaf) where DataElement == Data.Element {
        self.init(root: .single(root), idOf: { $0[keyPath: id] }, childrenOf: { $0[keyPath: children] }, leaf: content)
    }
    public init<DataElement>(_ data: Data, id: KeyPath<DataElement, ID>, children: KeyPath<DataElement, Data?>,
                             @ViewBuilder content: @escaping (DataElement) -> Leaf) where DataElement == Data.Element {
        self.init(root: .collection(data), idOf: { $0[keyPath: id] }, childrenOf: { $0[keyPath: children] }, leaf: content)
    }
}

/// Os filhos de um elemento ligado por Binding, como Binding da coleção (nil se não tem filhos).
func _mosOutlineChildren<C, E>(_ element: Binding<E>, _ children: WritableKeyPath<E, C?>) -> Binding<C>?
    where C: MutableCollection, C: RandomAccessCollection, E == C.Element {
    guard let current = element.wrappedValue[keyPath: children] else { return nil }
    return Binding<C>(get: { element.wrappedValue[keyPath: children] ?? current },
                      set: { element.wrappedValue[keyPath: children] = $0 })
}

@available(macOS 12.0, *)
extension OutlineGroup where ID == Data.Element.ID, Parent: View, Parent == Leaf, Subgroup == DisclosureGroup<Parent, OutlineSubgroupChildren>,
    Data.Element: Identifiable {
    public init<C, E>(_ root: Binding<E>, children: WritableKeyPath<E, C?>, @ViewBuilder content: @escaping (Binding<E>) -> Leaf)
        where Data == Binding<C>, ID == E.ID, C: MutableCollection, C: RandomAccessCollection, E: Identifiable, E == C.Element {
        self.init(root: .single(root), idOf: { $0.wrappedValue.id }, childrenOf: { _mosOutlineChildren($0, children) }, leaf: content)
    }
    public init<C, E>(_ data: Binding<C>, children: WritableKeyPath<E, C?>, @ViewBuilder content: @escaping (Binding<E>) -> Leaf)
        where Data == Binding<C>, ID == E.ID, C: MutableCollection, C: RandomAccessCollection, E: Identifiable, E == C.Element {
        self.init(root: .collection(data), idOf: { $0.wrappedValue.id }, childrenOf: { _mosOutlineChildren($0, children) }, leaf: content)
    }
}

@available(macOS 12.0, *)
extension OutlineGroup where Parent: View, Parent == Leaf, Subgroup == DisclosureGroup<Parent, OutlineSubgroupChildren> {
    public init<C, E>(_ root: Binding<E>, id: KeyPath<E, ID>, children: WritableKeyPath<E, C?>, @ViewBuilder content: @escaping (Binding<E>) -> Leaf)
        where Data == Binding<C>, C: MutableCollection, C: RandomAccessCollection, E == C.Element {
        self.init(root: .single(root), idOf: { $0.wrappedValue[keyPath: id] }, childrenOf: { _mosOutlineChildren($0, children) }, leaf: content)
    }
    public init<C, E>(_ data: Binding<C>, id: KeyPath<E, ID>, children: WritableKeyPath<E, C?>, @ViewBuilder content: @escaping (Binding<E>) -> Leaf)
        where Data == Binding<C>, C: MutableCollection, C: RandomAccessCollection, E == C.Element {
        self.init(root: .collection(data), idOf: { $0.wrappedValue[keyPath: id] }, childrenOf: { _mosOutlineChildren($0, children) }, leaf: content)
    }
}

@available(macOS 11.0, *)
extension OutlineGroup: View where Parent: View, Leaf: View, Subgroup: View {
    @MainActor @preconcurrency public var body: some View {
        _MOSOutlineLevel(elements: elements, idOf: idOf, childrenOf: childrenOf, leaf: leaf)
    }
}

/// Um nível de OutlineGroup como views: folha ou DisclosureGroup com os filhos no nível seguinte.
struct _MOSOutlineLevel<Data, ID, Leaf>: View where Data: RandomAccessCollection, ID: Hashable, Leaf: View {
    var elements: [Data.Element]
    var idOf: (Data.Element) -> ID
    var childrenOf: (Data.Element) -> Data?
    var leaf: (Data.Element) -> Leaf

    /// cada elemento com o seu id, para o ForEach (e a seleção da List) usar o id do dado
    struct Node: Identifiable {
        var id: ID
        var element: Data.Element
    }

    var body: some View {
        ForEach(elements.map { Node(id: idOf($0), element: $0) }) { node in
            let e = node.element
            if let kids = childrenOf(e) {
                let level = _MOSOutlineLevel(elements: Array(kids), idOf: idOf, childrenOf: childrenOf, leaf: leaf)
                DisclosureGroup(content: { OutlineSubgroupChildren(base: AnyView(level)) }, label: { leaf(e) })
            } else {
                leaf(e)
            }
        }
    }
}

@available(macOS 14.0, *)
extension OutlineGroup where ID == Data.Element.ID, Parent: TableRowContent, Parent == Leaf, Leaf == Subgroup, Data.Element == Parent.TableRowValue {
    public init<DataElement>(_ root: DataElement, children: KeyPath<DataElement, Data?>)
        where ID == DataElement.ID, Parent == TableRow<DataElement>, Leaf == TableRow<DataElement>, Subgroup == TableRow<DataElement>,
        DataElement: Identifiable, DataElement == Data.Element {
        self.init(root: .single(root), idOf: { $0.id }, childrenOf: { $0[keyPath: children] }, leaf: { TableRow($0) })
    }
    public init<DataElement>(_ data: Data, children: KeyPath<DataElement, Data?>)
        where ID == DataElement.ID, Parent == TableRow<DataElement>, Leaf == TableRow<DataElement>, Subgroup == TableRow<DataElement>,
        DataElement: Identifiable, DataElement == Data.Element {
        self.init(root: .collection(data), idOf: { $0.id }, childrenOf: { $0[keyPath: children] }, leaf: { TableRow($0) })
    }
    public init<DataElement>(_ root: DataElement, children: KeyPath<DataElement, Data?>, @TableRowBuilder<DataElement> content: @escaping (DataElement) -> Leaf)
        where ID == DataElement.ID, DataElement == Data.Element {
        self.init(root: .single(root), idOf: { $0.id }, childrenOf: { $0[keyPath: children] }, leaf: content)
    }
    public init<DataElement>(_ root: DataElement, id: KeyPath<DataElement, ID>, children: KeyPath<DataElement, Data?>,
                             @TableRowBuilder<DataElement> content: @escaping (DataElement) -> Leaf) where ID == DataElement.ID, DataElement == Data.Element {
        self.init(root: .single(root), idOf: { $0[keyPath: id] }, childrenOf: { $0[keyPath: children] }, leaf: content)
    }
    public init<DataElement>(_ data: Data, children: KeyPath<DataElement, Data?>, @TableRowBuilder<DataElement> content: @escaping (DataElement) -> Leaf)
        where ID == DataElement.ID, DataElement == Data.Element {
        self.init(root: .collection(data), idOf: { $0.id }, childrenOf: { $0[keyPath: children] }, leaf: content)
    }
    public init<DataElement>(_ data: Data, id: KeyPath<DataElement, ID>, children: KeyPath<DataElement, Data?>,
                             @TableRowBuilder<DataElement> content: @escaping (DataElement) -> Leaf) where ID == DataElement.ID, DataElement == Data.Element {
        self.init(root: .collection(data), idOf: { $0[keyPath: id] }, childrenOf: { $0[keyPath: children] }, leaf: content)
    }
}

@available(macOS 14.0, *)
extension OutlineGroup: TableRowContent where ID == Data.Element.ID, Parent: TableRowContent, Parent == Leaf, Leaf == Subgroup,
    Data.Element == Parent.TableRowValue {
    public typealias TableRowValue = Leaf.TableRowValue

    /// As linhas são montadas pelo `_mosTableRows` (precisa do estado de abertura da tabela).
    @MainActor @preconcurrency public var tableRowBody: some TableRowContent { EmptyTableRowContent<Leaf.TableRowValue>() }
    @available(macOS 14.0, *)
    nonisolated public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { true }

    public func _mosTableRows(_ context: _MOSTableRowContext) -> [_MOSTableRowSpec] {
        rows(elements, context)
    }

    func rows(_ list: [Data.Element], _ context: _MOSTableRowContext) -> [_MOSTableRowSpec] {
        list.flatMap { e -> [_MOSTableRowSpec] in
            let own = leaf(e)._mosTableRows(context)
            guard let kids = childrenOf(e) else { return own }
            return context.disclosure(own, id: AnyHashable(idOf(e)), binding: nil) { rows(Array(kids), $0) }
        }
    }
}

// MARK: - personalização de colunas

/// O que o usuário pode personalizar numa coluna.
@available(macOS 14.0, *)
public struct TableColumnCustomizationBehavior: SetAlgebra, Sendable {
    public typealias Element = TableColumnCustomizationBehavior
    var raw: Int

    init(raw: Int) { self.raw = raw }
    public init() { raw = 0 }

    public static var all: TableColumnCustomizationBehavior { .init(raw: 7) }
    public static let reorder = TableColumnCustomizationBehavior(raw: 1)
    public static let resize = TableColumnCustomizationBehavior(raw: 2)
    public static let visibility = TableColumnCustomizationBehavior(raw: 4)

    public func contains(_ member: TableColumnCustomizationBehavior.Element) -> Bool { raw & member.raw == member.raw }
    public func union(_ other: TableColumnCustomizationBehavior) -> TableColumnCustomizationBehavior { .init(raw: raw | other.raw) }
    public func intersection(_ other: TableColumnCustomizationBehavior) -> TableColumnCustomizationBehavior { .init(raw: raw & other.raw) }
    public func symmetricDifference(_ other: TableColumnCustomizationBehavior) -> TableColumnCustomizationBehavior { .init(raw: raw ^ other.raw) }
    @discardableResult
    public mutating func insert(_ newMember: TableColumnCustomizationBehavior.Element) -> (inserted: Bool, memberAfterInsert: TableColumnCustomizationBehavior.Element) {
        let had = contains(newMember)
        raw |= newMember.raw
        return (!had, had ? newMember.intersection(self) : newMember)
    }
    @discardableResult
    public mutating func remove(_ member: TableColumnCustomizationBehavior.Element) -> TableColumnCustomizationBehavior.Element? {
        let was = intersection(member)
        raw &= ~member.raw
        return was.raw == 0 ? nil : was
    }
    @discardableResult
    public mutating func update(with newMember: TableColumnCustomizationBehavior.Element) -> TableColumnCustomizationBehavior.Element? {
        let was = intersection(newMember)
        raw |= newMember.raw
        return was.raw == 0 ? nil : was
    }
    public mutating func formUnion(_ other: TableColumnCustomizationBehavior) { raw |= other.raw }
    public mutating func formIntersection(_ other: TableColumnCustomizationBehavior) { raw &= other.raw }
    public mutating func formSymmetricDifference(_ other: TableColumnCustomizationBehavior) { raw ^= other.raw }
    public static func == (a: TableColumnCustomizationBehavior, b: TableColumnCustomizationBehavior) -> Bool { a.raw == b.raw }
}

/// Visibilidade e ordem das colunas que o usuário escolheu, por `customizationID`. Codable para guardar em AppStorage.
@available(macOS 14.0, *)
public struct TableColumnCustomization<RowValue>: Equatable, Sendable, Codable where RowValue: Identifiable {
    var visibility: [String: Visibility] = [:]
    var order: [String] = []

    public init() {}

    public subscript(visibility id: String) -> Visibility {
        get { visibility[id] ?? .automatic }
        set { visibility[id] = newValue == .automatic ? nil : newValue }
    }

    /// Volta à ordem das colunas declarada no código.
    public mutating func resetOrder() { order = [] }

    public static func == (a: TableColumnCustomization<RowValue>, b: TableColumnCustomization<RowValue>) -> Bool {
        a.visibility == b.visibility && a.order == b.order
    }

    enum CodingKeys: String, CodingKey { case visibility, order }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(visibility.mapValues { $0 == .visible ? "visible" : "hidden" }, forKey: .visibility)
        try c.encode(order, forKey: .order)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let v = try c.decodeIfPresent([String: String].self, forKey: .visibility) ?? [:]
        visibility = v.compactMapValues { $0 == "visible" ? .visible : $0 == "hidden" ? .hidden : nil }
        order = try c.decodeIfPresent([String].self, forKey: .order) ?? []
    }

    /// Aplica às colunas: tira as escondidas e põe na ordem guardada (mOS).
    func apply(_ columns: [_MOSTableColumnSpec]) -> [_MOSTableColumnSpec] {
        var cols = columns.filter { c in
            let v = c.customizationID.flatMap { visibility[$0] } ?? c.defaultVisibility
            return v != .hidden
        }
        if !order.isEmpty {
            cols.sort { a, b in
                let ia = a.customizationID.flatMap { order.firstIndex(of: $0) } ?? Int.max
                let ib = b.customizationID.flatMap { order.firstIndex(of: $0) } ?? Int.max
                return ia < ib
            }
        }
        return cols
    }
}

@available(macOS 14.0, *)
extension AppStorage {
    /// Guarda a personalização como JSON no UserDefaults.
    public init<RowValue>(wrappedValue: Value = TableColumnCustomization<RowValue>(), _ key: String, store: UserDefaults? = nil)
        where Value == TableColumnCustomization<RowValue>, RowValue: Identifiable {
        self.init(key: key, store: store, defaultValue: wrappedValue, codec: _mosTableCustomizationCodec())
    }
}

// MARK: - estado da tabela (seleção e ordenação)

/// Seleção de uma tabela, apagada do tipo do ID (mOS).
struct _MOSTableSelection {
    var isSelected: (AnyHashable) -> Bool = { _ in false }
    var select: (AnyHashable) -> Void = { _ in }

    static var none: _MOSTableSelection { .init() }

    static func single<ID: Hashable>(_ b: Binding<ID?>) -> _MOSTableSelection {
        .init(isSelected: { b.wrappedValue.map(AnyHashable.init) == $0 },
              select: { if let id = $0.base as? ID { b.wrappedValue = id } })
    }

    /// clique troca a seleção pela linha clicada (sem Command/Shift no mOS)
    static func multiple<ID: Hashable>(_ b: Binding<Set<ID>>) -> _MOSTableSelection {
        .init(isSelected: { id in (id.base as? ID).map { b.wrappedValue.contains($0) } ?? false },
              select: { if let id = $0.base as? ID { b.wrappedValue = [id] } })
    }
}

/// Ordenação de uma tabela: o sortOrder ligado e o que fazer no clique do cabeçalho (mOS).
struct _MOSTableSort {
    /// ordem atual da coluna (nil: a coluna não é a primeira do sortOrder)
    var order: (Any) -> SortOrder?
    var tap: (Any) -> Void

    static func binding<Sort: SortComparator>(_ b: Binding<[Sort]>) -> _MOSTableSort {
        func same(_ a: Sort, _ c: Sort) -> Bool {
            var x = a, y = c
            x.order = .forward
            y.order = .forward
            return x == y
        }
        return .init(
            order: { c in
                guard let c = c as? Sort, let first = b.wrappedValue.first, same(first, c) else { return nil }
                return first.order
            },
            tap: { c in
                guard var c = c as? Sort else { return }
                var list = b.wrappedValue
                if let first = list.first, same(first, c) {
                    var f = first
                    f.order = first.order == .forward ? .reverse : .forward
                    list[0] = f
                } else {
                    list.removeAll { same($0, c) }
                    c.order = .forward
                    list.insert(c, at: 0)
                }
                b.wrappedValue = list
            })
    }
}

// MARK: - Table

/// Linhas e colunas de dados, com seleção e ordenação.
@available(macOS 12.0, *)
public struct Table<Value, Rows, Columns>: View
    where Value == Rows.TableRowValue, Rows: TableRowContent, Columns: TableColumnContent, Rows.TableRowValue == Columns.TableRowValue {
    var columns: Columns
    var rows: Rows
    var selection: _MOSTableSelection
    var sort: _MOSTableSort?
    var customization: Binding<TableColumnCustomization<Value>>?

    init(_mosColumns columns: Columns, rows: Rows, selection: _MOSTableSelection = .none, sort: _MOSTableSort? = nil,
         customization: Binding<TableColumnCustomization<Value>>? = nil) {
        self.columns = columns
        self.rows = rows
        self.selection = selection
        self.sort = sort
        self.customization = customization
    }

    public var body: some View {
        _MOSTableView(columns: columns, rows: rows, selection: selection, sort: sort,
                      customize: customization.map { c in { c.wrappedValue.apply($0) } })
    }
}

@available(macOS 12.0, *)
extension Table {
    @usableFromInline
    nonisolated internal init(@TableColumnBuilder<Value, Never> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(_mosColumns: columns(), rows: rows())
    }
    @usableFromInline
    nonisolated internal init(selection: Binding<Value.ID?>, @TableColumnBuilder<Value, Never> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(_mosColumns: columns(), rows: rows(), selection: .single(selection))
    }
    @usableFromInline
    nonisolated internal init(selection: Binding<Set<Value.ID>>, @TableColumnBuilder<Value, Never> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(_mosColumns: columns(), rows: rows(), selection: .multiple(selection))
    }
}

@available(macOS 12.0, *)
extension Table {
    @_alwaysEmitIntoClient
    nonisolated public init(of valueType: Value.Type, @TableColumnBuilder<Value, Never> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(columns: columns, rows: rows)
    }
    @_alwaysEmitIntoClient
    nonisolated public init(of valueType: Value.Type, selection: Binding<Value.ID?>, @TableColumnBuilder<Value, Never> columns: () -> Columns,
                            @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(selection: selection, columns: columns, rows: rows)
    }
    @_alwaysEmitIntoClient
    nonisolated public init(of valueType: Value.Type, selection: Binding<Set<Value.ID>>, @TableColumnBuilder<Value, Never> columns: () -> Columns,
                            @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(selection: selection, columns: columns, rows: rows)
    }
    nonisolated public init<Sort>(sortOrder: Binding<[Sort]>, @TableColumnBuilder<Value, Sort> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows)
        where Sort: SortComparator, Columns.TableRowValue == Sort.Compared {
        self.init(_mosColumns: columns(), rows: rows(), sort: .binding(sortOrder))
    }
    @_alwaysEmitIntoClient
    nonisolated public init<Sort>(of valueType: Value.Type, sortOrder: Binding<[Sort]>, @TableColumnBuilder<Value, Sort> columns: () -> Columns,
                                  @TableRowBuilder<Value> rows: () -> Rows) where Sort: SortComparator, Columns.TableRowValue == Sort.Compared {
        self.init(sortOrder: sortOrder, columns: columns, rows: rows)
    }
    nonisolated public init<Sort>(selection: Binding<Value.ID?>, sortOrder: Binding<[Sort]>, @TableColumnBuilder<Value, Sort> columns: () -> Columns,
                                  @TableRowBuilder<Value> rows: () -> Rows) where Sort: SortComparator, Columns.TableRowValue == Sort.Compared {
        self.init(_mosColumns: columns(), rows: rows(), selection: .single(selection), sort: .binding(sortOrder))
    }
    @_alwaysEmitIntoClient
    nonisolated public init<Sort>(of valueType: Value.Type, selection: Binding<Value.ID?>, sortOrder: Binding<[Sort]>,
                                  @TableColumnBuilder<Value, Sort> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows)
        where Sort: SortComparator, Columns.TableRowValue == Sort.Compared {
        self.init(selection: selection, sortOrder: sortOrder, columns: columns, rows: rows)
    }
    nonisolated public init<Sort>(selection: Binding<Set<Value.ID>>, sortOrder: Binding<[Sort]>, @TableColumnBuilder<Value, Sort> columns: () -> Columns,
                                  @TableRowBuilder<Value> rows: () -> Rows) where Sort: SortComparator, Columns.TableRowValue == Sort.Compared {
        self.init(_mosColumns: columns(), rows: rows(), selection: .multiple(selection), sort: .binding(sortOrder))
    }
    @_alwaysEmitIntoClient
    nonisolated public init<Sort>(of valueType: Value.Type, selection: Binding<Set<Value.ID>>, sortOrder: Binding<[Sort]>,
                                  @TableColumnBuilder<Value, Sort> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows)
        where Sort: SortComparator, Columns.TableRowValue == Sort.Compared {
        self.init(selection: selection, sortOrder: sortOrder, columns: columns, rows: rows)
    }
}

@available(macOS 12.0, *)
extension Table {
    nonisolated public init<Data>(_ data: Data, @TableColumnBuilder<Value, Never> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Columns.TableRowValue == Data.Element {
        self.init(_mosColumns: columns(), rows: TableForEachContent(data))
    }
    nonisolated public init<Data>(_ data: Data, selection: Binding<Value.ID?>, @TableColumnBuilder<Value, Never> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Columns.TableRowValue == Data.Element {
        self.init(_mosColumns: columns(), rows: TableForEachContent(data), selection: .single(selection))
    }
    nonisolated public init<Data>(_ data: Data, selection: Binding<Set<Value.ID>>, @TableColumnBuilder<Value, Never> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Columns.TableRowValue == Data.Element {
        self.init(_mosColumns: columns(), rows: TableForEachContent(data), selection: .multiple(selection))
    }
    nonisolated public init<Data, Sort>(_ data: Data, sortOrder: Binding<[Sort]>, @TableColumnBuilder<Value, Sort> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Sort: SortComparator, Columns.TableRowValue == Data.Element,
        Data.Element == Sort.Compared {
        self.init(_mosColumns: columns(), rows: TableForEachContent(data), sort: .binding(sortOrder))
    }
    nonisolated public init<Data, Sort>(_ data: Data, selection: Binding<Value.ID?>, sortOrder: Binding<[Sort]>, @TableColumnBuilder<Value, Sort> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Sort: SortComparator, Columns.TableRowValue == Data.Element,
        Data.Element == Sort.Compared {
        self.init(_mosColumns: columns(), rows: TableForEachContent(data), selection: .single(selection), sort: .binding(sortOrder))
    }
    nonisolated public init<Data, Sort>(_ data: Data, selection: Binding<Set<Value.ID>>, sortOrder: Binding<[Sort]>,
                                        @TableColumnBuilder<Value, Sort> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Sort: SortComparator, Columns.TableRowValue == Data.Element,
        Data.Element == Sort.Compared {
        self.init(_mosColumns: columns(), rows: TableForEachContent(data), selection: .multiple(selection), sort: .binding(sortOrder))
    }
}

@available(macOS 14.0, *)
extension Table {
    nonisolated public init(of valueType: Value.Type, columnCustomization: Binding<TableColumnCustomization<Value>>,
                            @TableColumnBuilder<Value, Never> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(_mosColumns: columns(), rows: rows(), customization: columnCustomization)
    }
    nonisolated public init(of valueType: Value.Type, selection: Binding<Value.ID?>, columnCustomization: Binding<TableColumnCustomization<Value>>,
                            @TableColumnBuilder<Value, Never> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(_mosColumns: columns(), rows: rows(), selection: .single(selection), customization: columnCustomization)
    }
    nonisolated public init(of valueType: Value.Type, selection: Binding<Set<Value.ID>>, columnCustomization: Binding<TableColumnCustomization<Value>>,
                            @TableColumnBuilder<Value, Never> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(_mosColumns: columns(), rows: rows(), selection: .multiple(selection), customization: columnCustomization)
    }
    nonisolated public init<Sort>(of valueType: Value.Type = Value.self, sortOrder: Binding<[Sort]>, columnCustomization: Binding<TableColumnCustomization<Value>>,
                                  @TableColumnBuilder<Value, Sort> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows)
        where Sort: SortComparator, Columns.TableRowValue == Sort.Compared {
        self.init(_mosColumns: columns(), rows: rows(), sort: .binding(sortOrder), customization: columnCustomization)
    }
    nonisolated public init<Sort>(of valueType: Value.Type = Value.self, selection: Binding<Value.ID?>, sortOrder: Binding<[Sort]>,
                                  columnCustomization: Binding<TableColumnCustomization<Value>>,
                                  @TableColumnBuilder<Value, Sort> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows)
        where Sort: SortComparator, Columns.TableRowValue == Sort.Compared {
        self.init(_mosColumns: columns(), rows: rows(), selection: .single(selection), sort: .binding(sortOrder), customization: columnCustomization)
    }
    nonisolated public init<Sort>(of valueType: Value.Type = Value.self, selection: Binding<Set<Value.ID>>, sortOrder: Binding<[Sort]>,
                                  columnCustomization: Binding<TableColumnCustomization<Value>>,
                                  @TableColumnBuilder<Value, Sort> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows)
        where Sort: SortComparator, Columns.TableRowValue == Sort.Compared {
        self.init(_mosColumns: columns(), rows: rows(), selection: .multiple(selection), sort: .binding(sortOrder), customization: columnCustomization)
    }
    nonisolated public init<Data>(_ data: Data, columnCustomization: Binding<TableColumnCustomization<Value>>,
                                  @TableColumnBuilder<Value, Never> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Columns.TableRowValue == Data.Element {
        self.init(_mosColumns: columns(), rows: TableForEachContent(data), customization: columnCustomization)
    }
    nonisolated public init<Data>(_ data: Data, selection: Binding<Value.ID?>, columnCustomization: Binding<TableColumnCustomization<Value>>,
                                  @TableColumnBuilder<Value, Never> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Columns.TableRowValue == Data.Element {
        self.init(_mosColumns: columns(), rows: TableForEachContent(data), selection: .single(selection), customization: columnCustomization)
    }
    nonisolated public init<Data>(_ data: Data, selection: Binding<Set<Value.ID>>, columnCustomization: Binding<TableColumnCustomization<Value>>,
                                  @TableColumnBuilder<Value, Never> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Columns.TableRowValue == Data.Element {
        self.init(_mosColumns: columns(), rows: TableForEachContent(data), selection: .multiple(selection), customization: columnCustomization)
    }
    nonisolated public init<Data, Sort>(_ data: Data, sortOrder: Binding<[Sort]>, columnCustomization: Binding<TableColumnCustomization<Value>>,
                                        @TableColumnBuilder<Value, Sort> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Sort: SortComparator, Columns.TableRowValue == Data.Element,
        Data.Element == Sort.Compared {
        self.init(_mosColumns: columns(), rows: TableForEachContent(data), sort: .binding(sortOrder), customization: columnCustomization)
    }
    nonisolated public init<Data, Sort>(_ data: Data, selection: Binding<Value.ID?>, sortOrder: Binding<[Sort]>,
                                        columnCustomization: Binding<TableColumnCustomization<Value>>, @TableColumnBuilder<Value, Sort> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Sort: SortComparator, Columns.TableRowValue == Data.Element,
        Data.Element == Sort.Compared {
        self.init(_mosColumns: columns(), rows: TableForEachContent(data), selection: .single(selection), sort: .binding(sortOrder),
                  customization: columnCustomization)
    }
    nonisolated public init<Data, Sort>(_ data: Data, selection: Binding<Set<Value.ID>>, sortOrder: Binding<[Sort]>,
                                        columnCustomization: Binding<TableColumnCustomization<Value>>, @TableColumnBuilder<Value, Sort> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Sort: SortComparator, Columns.TableRowValue == Data.Element,
        Data.Element == Sort.Compared {
        self.init(_mosColumns: columns(), rows: TableForEachContent(data), selection: .multiple(selection), sort: .binding(sortOrder),
                  customization: columnCustomization)
    }
}

@available(macOS 14.0, *)
extension Table {
    nonisolated public init<Data>(_ data: Data, children: KeyPath<Value, Data?>, columnCustomization: Binding<TableColumnCustomization<Value>>? = nil,
                                  @TableColumnBuilder<Value, Never> columns: () -> Columns)
        where Rows == TableOutlineGroupContent<Data>, Data: RandomAccessCollection, Columns.TableRowValue == Data.Element {
        self.init(_mosColumns: columns(), rows: TableOutlineGroupContent(data: data, children: children), customization: columnCustomization)
    }
    nonisolated public init<Data>(_ data: Data, children: KeyPath<Data.Element, Data?>, selection: Binding<Value.ID?>,
                                  columnCustomization: Binding<TableColumnCustomization<Value>>? = nil, @TableColumnBuilder<Value, Never> columns: () -> Columns)
        where Rows == TableOutlineGroupContent<Data>, Data: RandomAccessCollection, Columns.TableRowValue == Data.Element {
        self.init(_mosColumns: columns(), rows: TableOutlineGroupContent(data: data, children: children), selection: .single(selection),
                  customization: columnCustomization)
    }
    nonisolated public init<Data>(_ data: Data, children: KeyPath<Data.Element, Data?>, selection: Binding<Set<Value.ID>>,
                                  columnCustomization: Binding<TableColumnCustomization<Value>>? = nil, @TableColumnBuilder<Value, Never> columns: () -> Columns)
        where Rows == TableOutlineGroupContent<Data>, Data: RandomAccessCollection, Columns.TableRowValue == Data.Element {
        self.init(_mosColumns: columns(), rows: TableOutlineGroupContent(data: data, children: children), selection: .multiple(selection),
                  customization: columnCustomization)
    }
    nonisolated public init<Data, Sort>(_ data: Data, children: KeyPath<Data.Element, Data?>, sortOrder: Binding<[Sort]>,
                                        columnCustomization: Binding<TableColumnCustomization<Value>>? = nil, @TableColumnBuilder<Value, Sort> columns: () -> Columns)
        where Rows == TableOutlineGroupContent<Data>, Data: RandomAccessCollection, Sort: SortComparator, Columns.TableRowValue == Data.Element,
        Data.Element == Sort.Compared {
        self.init(_mosColumns: columns(), rows: TableOutlineGroupContent(data: data, children: children), sort: .binding(sortOrder),
                  customization: columnCustomization)
    }
    nonisolated public init<Data, Sort>(_ data: Data, children: KeyPath<Data.Element, Data?>, selection: Binding<Value.ID?>, sortOrder: Binding<[Sort]>,
                                        columnCustomization: Binding<TableColumnCustomization<Value>>? = nil, @TableColumnBuilder<Value, Sort> columns: () -> Columns)
        where Rows == TableOutlineGroupContent<Data>, Data: RandomAccessCollection, Sort: SortComparator, Columns.TableRowValue == Data.Element,
        Data.Element == Sort.Compared {
        self.init(_mosColumns: columns(), rows: TableOutlineGroupContent(data: data, children: children), selection: .single(selection),
                  sort: .binding(sortOrder), customization: columnCustomization)
    }
    nonisolated public init<Data, Sort>(_ data: Data, children: KeyPath<Data.Element, Data?>, selection: Binding<Set<Value.ID>>, sortOrder: Binding<[Sort]>,
                                        columnCustomization: Binding<TableColumnCustomization<Value>>? = nil, @TableColumnBuilder<Value, Sort> columns: () -> Columns)
        where Rows == TableOutlineGroupContent<Data>, Data: RandomAccessCollection, Sort: SortComparator, Columns.TableRowValue == Data.Element,
        Data.Element == Sort.Compared {
        self.init(_mosColumns: columns(), rows: TableOutlineGroupContent(data: data, children: children), selection: .multiple(selection),
                  sort: .binding(sortOrder), customization: columnCustomization)
    }
}

// MARK: - estilos

/// Aparência de uma tabela.
@available(macOS 12.0, *)
@preconcurrency @MainActor public protocol TableStyle {
    associatedtype Body: View
    @ViewBuilder @MainActor @preconcurrency func makeBody(configuration: Self.Configuration) -> Self.Body
    typealias Configuration = TableStyleConfiguration
    /// mOS: linhas de grade entre as células
    static var _mosDrawsGrid: Bool { get }
}

@available(macOS 12.0, *)
extension TableStyle {
    public static var _mosDrawsGrid: Bool { false }
}

/// O que um TableStyle recebe: a tabela já montada.
@available(macOS 12.0, *)
public struct TableStyleConfiguration {
    var content: AnyView
}

@available(macOS 12.0, *)
extension TableStyleConfiguration {
    /// a tabela montada (mOS: os estilos da Apple não expõem as partes)
    var table: some View { content }
}

/// Estilo padrão do macOS: o inset.
@available(macOS 12.0, *)
public struct AutomaticTableStyle: TableStyle {
    @usableFromInline
    nonisolated internal init() {}
    nonisolated public func makeBody(configuration: AutomaticTableStyle.Configuration) -> some View {
        configuration.table
    }
}

@available(macOS 12.0, *)
extension TableStyle where Self == AutomaticTableStyle {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static var automatic: AutomaticTableStyle { .init() }
}

/// Tabela sem moldura, com margem lateral.
@available(macOS 12.0, *)
public struct InsetTableStyle: TableStyle {
    var alternates: Bool?
    nonisolated public init() {}
    @available(macOS, introduced: 12.0, deprecated: 100000.0, message: "Use the `.inset` style with the `.alternatingRowBackgrounds()` view modifier")
    nonisolated public init(alternatesRowBackgrounds: Bool) { alternates = alternatesRowBackgrounds }
    nonisolated public func makeBody(configuration: InsetTableStyle.Configuration) -> some View {
        configuration.table
            .padding(.horizontal, 8)
            .environment(\._mosTableAlternates, alternates.map { $0 ? .enabled : .disabled })
    }
}

@available(macOS 12.0, *)
extension TableStyle where Self == InsetTableStyle {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static var inset: InsetTableStyle { .init() }
    @available(macOS, introduced: 12.0, deprecated: 100000.0, message: "Use the `.inset` style with the `.alternatingRowBackgrounds()` view modifier")
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static func inset(alternatesRowBackgrounds: Bool) -> InsetTableStyle { .init(alternatesRowBackgrounds: alternatesRowBackgrounds) }
}

/// Tabela com moldura e linhas de grade.
@available(macOS 12.0, *)
public struct BorderedTableStyle: TableStyle {
    var alternates: Bool?
    nonisolated public init() {}
    @available(macOS, introduced: 12.0, deprecated: 100000.0, message: "Use the `.bordered` style with the `.alternatingRowBackgrounds()` view modifier")
    nonisolated public init(alternatesRowBackgrounds: Bool) { alternates = alternatesRowBackgrounds }
    nonisolated public func makeBody(configuration: BorderedTableStyle.Configuration) -> some View {
        configuration.table
            .overlay(Rectangle().stroke(Color.gray.opacity(0.45), lineWidth: 1))
            .environment(\._mosTableAlternates, alternates.map { $0 ? .enabled : .disabled })
    }
    public static var _mosDrawsGrid: Bool { true }
}

@available(macOS 12.0, *)
extension TableStyle where Self == BorderedTableStyle {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static var bordered: BorderedTableStyle { .init() }
    @available(macOS, introduced: 12.0, deprecated: 100000.0, message: "Use the `.bordered` style with the `.alternatingRowBackgrounds()` view modifier")
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static func bordered(alternatesRowBackgrounds: Bool) -> BorderedTableStyle { .init(alternatesRowBackgrounds: alternatesRowBackgrounds) }
}

/// Se as linhas alternam a cor de fundo.
@available(macOS 14.0, *)
public struct AlternatingRowBackgroundBehavior: Hashable, Sendable {
    let raw: Int
    public static let automatic = AlternatingRowBackgroundBehavior(raw: 0)
    public static let enabled = AlternatingRowBackgroundBehavior(raw: 1)
    public static let disabled = AlternatingRowBackgroundBehavior(raw: 2)
}

/// Estilo de tabela no ambiente, apagado do tipo (mOS).
struct _MOSAnyTableStyle {
    var makeBody: (TableStyleConfiguration) -> AnyView
    var drawsGrid: Bool
}

private struct _MOSTableStyleKey: EnvironmentKey {
    static var defaultValue: _MOSAnyTableStyle? { nil }
}
private struct _MOSTableHeadersKey: EnvironmentKey {
    static var defaultValue: Visibility { .automatic }
}
private struct _MOSTableAlternatesKey: EnvironmentKey {
    static var defaultValue: AlternatingRowBackgroundBehavior? { nil }
}

extension EnvironmentValues {
    var _mosTableStyle: _MOSAnyTableStyle? {
        get { self[_MOSTableStyleKey.self] }
        set { self[_MOSTableStyleKey.self] = newValue }
    }
    var _mosTableHeaders: Visibility {
        get { self[_MOSTableHeadersKey.self] }
        set { self[_MOSTableHeadersKey.self] = newValue }
    }
    var _mosTableAlternates: AlternatingRowBackgroundBehavior? {
        get { self[_MOSTableAlternatesKey.self] }
        set { self[_MOSTableAlternatesKey.self] = newValue }
    }
}

@available(macOS 12.0, *)
extension View {
    /// Estilo das tabelas desta hierarquia.
    nonisolated public func tableStyle<S>(_ style: S) -> some View where S: TableStyle {
        environment(\._mosTableStyle, _MOSAnyTableStyle(makeBody: { AnyView(style.makeBody(configuration: $0)) }, drawsGrid: S._mosDrawsGrid))
    }
}

@available(macOS 14.0, *)
extension View {
    /// Mostra ou esconde a linha de títulos das colunas.
    nonisolated public func tableColumnHeaders(_ visibility: Visibility) -> some View {
        environment(\._mosTableHeaders, visibility)
    }
    /// Linhas com fundo alternado.
    nonisolated public func alternatingRowBackgrounds(_ behavior: AlternatingRowBackgroundBehavior = .enabled) -> some View {
        environment(\._mosTableAlternates, behavior)
    }
}
