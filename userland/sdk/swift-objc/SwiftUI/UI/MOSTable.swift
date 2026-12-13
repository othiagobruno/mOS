// mOS — Table do macOS com as assinaturas e os protocolos da Apple (TableColumnContent, TableRowContent,
// TupleTableColumnContent, TableColumn, TableForEachContent, TableRow, TableStyle). O upstream OpenSwiftUI não tem
// Table. O do mOS não monta o grafo de colunas da Apple (_makeContent/_makeRows devolvem saídas vazias): o corpo da
// Table coleta as colunas e as linhas em tempo de execução (as colunas de uma tupla saem por Mirror, como nos itens
// de barra de ferramentas) e desenha um cabeçalho e uma linha por valor, com seleção simples ou múltipla e a ordem
// de classificação do cabeçalho.
//
// Fora (stubs honestos): KeyPathComparator (o Foundation do mOS não tem), personalização de colunas, linhas com
// filhos (OutlineGroup) e arrastar linhas; a largura da coluna não se ajusta com o mouse.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import OpenSwiftUICore
public import Foundation
public import CoreGraphics

// MARK: - entradas e saídas (vazias: o mOS não monta o grafo de tabela da Apple)

@available(macOS 12.0, *)
public struct _TableColumnInputs {}

@available(macOS 12.0, *)
public struct _TableColumnOutputs { init() {} }

@available(macOS 12.0, *)
public struct _TableRowInputs {}

@available(macOS 12.0, *)
public struct _TableRowOutputs { init() {} }

// MARK: - TableColumnContent

@available(macOS 12.0, *)
public protocol TableColumnContent<TableRowValue, TableColumnSortComparator> {
    associatedtype TableRowValue: Identifiable = Self.TableColumnBody.TableRowValue
    associatedtype TableColumnSortComparator: SortComparator = Self.TableColumnBody.TableColumnSortComparator
    associatedtype TableColumnBody: TableColumnContent
    var tableColumnBody: Self.TableColumnBody { get }
    static func _makeContent(content: _GraphValue<Self>, inputs: _TableColumnInputs) -> _TableColumnOutputs
    static func _tableColumnCount(inputs: _TableColumnInputs) -> Int?
}

@available(macOS 12.0, *)
extension TableColumnContent where Self.TableColumnSortComparator == Self.TableColumnBody.TableColumnSortComparator,
    Self.TableRowValue == Self.TableColumnBody.TableRowValue {
    public static func _makeContent(content: _GraphValue<Self>, inputs: _TableColumnInputs) -> _TableColumnOutputs {
        _TableColumnOutputs()
    }
}

@available(macOS 12.0, *)
extension TableColumnContent {
    public static func _tableColumnCount(inputs: _TableColumnInputs) -> Int? { nil }
}

@available(macOS 12.0, *)
extension Never: TableColumnContent {
    public typealias TableRowValue = Never
    public typealias TableColumnSortComparator = Never
    public typealias TableColumnBody = Never
    public var tableColumnBody: Never { fatalError() }
    public static func _makeContent(content: _GraphValue<Never>, inputs: _TableColumnInputs) -> _TableColumnOutputs {
        _TableColumnOutputs()
    }
}

// MARK: - colunas coletadas

/// Uma coluna já pronta para desenhar.
struct _MOSTableColumn {
    var label: AnyView
    var cell: (Any) -> AnyView
    var width: CGFloat?
    var minWidth: CGFloat?
    var idealWidth: CGFloat?
    var maxWidth: CGFloat?
    var alignment: TableColumnAlignment = .automatic
    /// o comparador da coluna (do tipo Sort), se ela classifica
    var comparator: Any?
}

/// Os tipos de coluna do mOS dizem as próprias colunas; os do app caem no tableColumnBody.
protocol _MOSTableColumnSource {
    func _mosCollect(into columns: inout [_MOSTableColumn])
}

func _mosCollectColumns<C: TableColumnContent>(_ content: C, into columns: inout [_MOSTableColumn]) {
    if let source = content as? _MOSTableColumnSource {
        source._mosCollect(into: &columns)
        return
    }
    if C.TableColumnBody.self == Never.self { return }
    _mosCollectColumns(content.tableColumnBody, into: &columns)
}

private func _mosCollectAnyColumns(_ content: any TableColumnContent, into columns: inout [_MOSTableColumn]) {
    _mosCollectColumns(content, into: &columns)
}

// MARK: - TableColumnAlignment

@available(macOS 14.0, *)
public struct TableColumnAlignment: Hashable, Sendable {
    enum Kind: Hashable { case automatic, leading, center, trailing, numeric }
    var kind: Kind
    public static var automatic: TableColumnAlignment { .init(kind: .automatic) }
    public static var leading: TableColumnAlignment { .init(kind: .leading) }
    public static var center: TableColumnAlignment { .init(kind: .center) }
    public static var trailing: TableColumnAlignment { .init(kind: .trailing) }
    public static var numeric: TableColumnAlignment { .init(kind: .trailing) }
    public static func numeric(_ numberingSystem: Locale.NumberingSystem) -> TableColumnAlignment { .init(kind: .trailing) }

    var horizontal: HorizontalAlignment {
        switch kind {
        case .center: return .center
        case .trailing, .numeric: return .trailing
        default: return .leading
        }
    }
}

struct _MOSAlignedColumns<Base: TableColumnContent>: TableColumnContent, _MOSTableColumnSource {
    typealias TableRowValue = Base.TableRowValue
    typealias TableColumnSortComparator = Base.TableColumnSortComparator
    typealias TableColumnBody = Never
    var base: Base
    var alignment: TableColumnAlignment
    var tableColumnBody: Never { fatalError() }
    static func _makeContent(content: _GraphValue<Self>, inputs: _TableColumnInputs) -> _TableColumnOutputs { .init() }

    func _mosCollect(into columns: inout [_MOSTableColumn]) {
        var mine: [_MOSTableColumn] = []
        _mosCollectColumns(base, into: &mine)
        for i in mine.indices { mine[i].alignment = alignment }
        columns += mine
    }
}

@available(macOS 14.0, *)
extension TableColumnContent {
    /// O alinhamento das células e do título das colunas.
    public func alignment(_ alignment: TableColumnAlignment) -> some TableColumnContent<TableRowValue, TableColumnSortComparator> {
        _MOSAlignedColumns(base: self, alignment: alignment)
    }
}

// MARK: - TableColumn

@available(macOS 12.0, *)
public struct TableColumn<RowValue, Sort, Content, Label>: TableColumnContent
    where RowValue: Identifiable, Sort: SortComparator, Content: View, Label: View {
    public typealias TableRowValue = RowValue
    public typealias TableColumnSortComparator = Sort
    public typealias TableColumnBody = Never

    var label: Label
    var content: (RowValue) -> Content
    var comparator: Sort?
    var width: CGFloat?
    var minWidth: CGFloat?
    var idealWidth: CGFloat?
    var maxWidth: CGFloat?

    init(label: Label, comparator: Sort?, content: @escaping (RowValue) -> Content) {
        self.label = label
        self.comparator = comparator
        self.content = content
    }

    public var tableColumnBody: Never { fatalError() }

    public static func _makeContent(content: _GraphValue<Self>, inputs: _TableColumnInputs) -> _TableColumnOutputs {
        _TableColumnOutputs()
    }

    public static func _tableColumnCount(inputs: _TableColumnInputs) -> Int? { 1 }
}

extension TableColumn: _MOSTableColumnSource {
    func _mosCollect(into columns: inout [_MOSTableColumn]) {
        let content = self.content
        columns.append(_MOSTableColumn(
            label: AnyView(label),
            cell: { row in AnyView(content(row as! RowValue)) },
            width: width, minWidth: minWidth, idealWidth: idealWidth, maxWidth: maxWidth,
            comparator: comparator))
    }
}

@available(macOS 12.0, *)
extension TableColumn where RowValue == Sort.Compared, Label == Text {
    public init(_ titleKey: LocalizedStringKey, sortUsing comparator: Sort, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: comparator, content: content)
    }

    @_disfavoredOverload
    public init<S>(_ title: S, sortUsing comparator: Sort, @ViewBuilder content: @escaping (RowValue) -> Content)
        where S: StringProtocol {
        self.init(label: Text(title), comparator: comparator, content: content)
    }

    public init(_ text: Text, sortUsing comparator: Sort, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: comparator, content: content)
    }
}

@available(macOS 12.0, *)
extension TableColumn where Sort == Never, Label == Text {
    public init(_ titleKey: LocalizedStringKey, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: nil, content: content)
    }

    @_disfavoredOverload
    public init<S>(_ title: S, @ViewBuilder content: @escaping (RowValue) -> Content) where S: StringProtocol {
        self.init(label: Text(title), comparator: nil, content: content)
    }

    public init(_ text: Text, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: nil, content: content)
    }

    public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, String>) where Content == Text {
        self.init(label: Text(titleKey), comparator: nil, content: { Text(verbatim: $0[keyPath: value]) })
    }

    @_disfavoredOverload
    public init<S>(_ title: S, value: KeyPath<RowValue, String>) where Content == Text, S: StringProtocol {
        self.init(label: Text(title), comparator: nil, content: { Text(verbatim: $0[keyPath: value]) })
    }

    public init(_ text: Text, value: KeyPath<RowValue, String>) where Content == Text {
        self.init(label: text, comparator: nil, content: { Text(verbatim: $0[keyPath: value]) })
    }
}

@available(macOS 12.0, *)
extension TableColumn {
    /// A largura fixa da coluna.
    public func width(_ width: CGFloat? = nil) -> TableColumn<RowValue, Sort, Content, Label> {
        var c = self
        c.width = width
        return c
    }

    /// Os limites da largura da coluna (o mOS usa a ideal, ou a mínima, como largura).
    public func width(min: CGFloat? = nil, ideal: CGFloat? = nil, max: CGFloat? = nil) -> TableColumn<RowValue, Sort, Content, Label> {
        var c = self
        c.minWidth = min
        c.idealWidth = ideal
        c.maxWidth = max
        return c
    }
}

// MARK: - TupleTableColumnContent e o builder

@available(macOS 12.0, *)
@frozen
public struct TupleTableColumnContent<RowValue, Sort, T>: TableColumnContent
    where RowValue: Identifiable, Sort: SortComparator {
    public typealias TableRowValue = RowValue
    public typealias TableColumnSortComparator = Sort
    public typealias TableColumnBody = Never

    public var value: T

    @inlinable
    init(_ value: T, valueType: RowValue.Type, sortType: Sort.Type) {
        self.value = value
    }

    public var tableColumnBody: Never { fatalError() }

    public static func _makeContent(content: _GraphValue<Self>, inputs: _TableColumnInputs) -> _TableColumnOutputs {
        _TableColumnOutputs()
    }

    public static func _tableColumnCount(inputs: _TableColumnInputs) -> Int? { nil }
}

extension TupleTableColumnContent: _MOSTableColumnSource {
    func _mosCollect(into columns: inout [_MOSTableColumn]) {
        for child in Mirror(reflecting: value).children {
            if let c = child.value as? any TableColumnContent { _mosCollectAnyColumns(c, into: &columns) }
        }
    }
}

@available(macOS 12.0, *)
@resultBuilder
public struct TableColumnBuilder<RowValue, Sort> where RowValue: Identifiable, Sort: SortComparator {
    @_alwaysEmitIntoClient
    public static func buildExpression<Content, Label>(_ column: TableColumn<RowValue, Sort, Content, Label>)
        -> TableColumn<RowValue, Sort, Content, Label> where Content: View, Label: View { column }

    @_alwaysEmitIntoClient @_disfavoredOverload
    public static func buildExpression<Content, Label>(_ column: TableColumn<RowValue, Never, Content, Label>)
        -> TableColumn<RowValue, Never, Content, Label> where Content: View, Label: View { column }

    @_alwaysEmitIntoClient
    public static func buildExpression<Column>(_ column: Column) -> Column
        where RowValue == Column.TableRowValue, Sort == Column.TableColumnSortComparator, Column: TableColumnContent { column }

    @_alwaysEmitIntoClient
    public static func buildBlock<Column>(_ column: Column) -> Column
        where RowValue == Column.TableRowValue, Sort == Column.TableColumnSortComparator, Column: TableColumnContent { column }

    @_alwaysEmitIntoClient @_disfavoredOverload
    public static func buildBlock<Column>(_ column: Column) -> Column
        where RowValue == Column.TableRowValue, Column: TableColumnContent, Column.TableColumnSortComparator == Never { column }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1>(_ c0: C0, _ c1: C1) -> TupleTableColumnContent<RowValue, Sort, (C0, C1)>
        where C0: TableColumnContent, RowValue == C0.TableRowValue, Sort == C0.TableColumnSortComparator, C1: TableColumnContent, RowValue == C1.TableRowValue, Sort == C1.TableColumnSortComparator {
        TupleTableColumnContent((c0, c1), valueType: RowValue.self, sortType: Sort.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2>(_ c0: C0, _ c1: C1, _ c2: C2) -> TupleTableColumnContent<RowValue, Sort, (C0, C1, C2)>
        where C0: TableColumnContent, RowValue == C0.TableRowValue, Sort == C0.TableColumnSortComparator, C1: TableColumnContent, RowValue == C1.TableRowValue, Sort == C1.TableColumnSortComparator, C2: TableColumnContent, RowValue == C2.TableRowValue, Sort == C2.TableColumnSortComparator {
        TupleTableColumnContent((c0, c1, c2), valueType: RowValue.self, sortType: Sort.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3) -> TupleTableColumnContent<RowValue, Sort, (C0, C1, C2, C3)>
        where C0: TableColumnContent, RowValue == C0.TableRowValue, Sort == C0.TableColumnSortComparator, C1: TableColumnContent, RowValue == C1.TableRowValue, Sort == C1.TableColumnSortComparator, C2: TableColumnContent, RowValue == C2.TableRowValue, Sort == C2.TableColumnSortComparator, C3: TableColumnContent, RowValue == C3.TableRowValue, Sort == C3.TableColumnSortComparator {
        TupleTableColumnContent((c0, c1, c2, c3), valueType: RowValue.self, sortType: Sort.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4) -> TupleTableColumnContent<RowValue, Sort, (C0, C1, C2, C3, C4)>
        where C0: TableColumnContent, RowValue == C0.TableRowValue, Sort == C0.TableColumnSortComparator, C1: TableColumnContent, RowValue == C1.TableRowValue, Sort == C1.TableColumnSortComparator, C2: TableColumnContent, RowValue == C2.TableRowValue, Sort == C2.TableColumnSortComparator, C3: TableColumnContent, RowValue == C3.TableRowValue, Sort == C3.TableColumnSortComparator, C4: TableColumnContent, RowValue == C4.TableRowValue, Sort == C4.TableColumnSortComparator {
        TupleTableColumnContent((c0, c1, c2, c3, c4), valueType: RowValue.self, sortType: Sort.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4, C5>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5) -> TupleTableColumnContent<RowValue, Sort, (C0, C1, C2, C3, C4, C5)>
        where C0: TableColumnContent, RowValue == C0.TableRowValue, Sort == C0.TableColumnSortComparator, C1: TableColumnContent, RowValue == C1.TableRowValue, Sort == C1.TableColumnSortComparator, C2: TableColumnContent, RowValue == C2.TableRowValue, Sort == C2.TableColumnSortComparator, C3: TableColumnContent, RowValue == C3.TableRowValue, Sort == C3.TableColumnSortComparator, C4: TableColumnContent, RowValue == C4.TableRowValue, Sort == C4.TableColumnSortComparator, C5: TableColumnContent, RowValue == C5.TableRowValue, Sort == C5.TableColumnSortComparator {
        TupleTableColumnContent((c0, c1, c2, c3, c4, c5), valueType: RowValue.self, sortType: Sort.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4, C5, C6>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5, _ c6: C6) -> TupleTableColumnContent<RowValue, Sort, (C0, C1, C2, C3, C4, C5, C6)>
        where C0: TableColumnContent, RowValue == C0.TableRowValue, Sort == C0.TableColumnSortComparator, C1: TableColumnContent, RowValue == C1.TableRowValue, Sort == C1.TableColumnSortComparator, C2: TableColumnContent, RowValue == C2.TableRowValue, Sort == C2.TableColumnSortComparator, C3: TableColumnContent, RowValue == C3.TableRowValue, Sort == C3.TableColumnSortComparator, C4: TableColumnContent, RowValue == C4.TableRowValue, Sort == C4.TableColumnSortComparator, C5: TableColumnContent, RowValue == C5.TableRowValue, Sort == C5.TableColumnSortComparator, C6: TableColumnContent, RowValue == C6.TableRowValue, Sort == C6.TableColumnSortComparator {
        TupleTableColumnContent((c0, c1, c2, c3, c4, c5, c6), valueType: RowValue.self, sortType: Sort.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4, C5, C6, C7>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5, _ c6: C6, _ c7: C7) -> TupleTableColumnContent<RowValue, Sort, (C0, C1, C2, C3, C4, C5, C6, C7)>
        where C0: TableColumnContent, RowValue == C0.TableRowValue, Sort == C0.TableColumnSortComparator, C1: TableColumnContent, RowValue == C1.TableRowValue, Sort == C1.TableColumnSortComparator, C2: TableColumnContent, RowValue == C2.TableRowValue, Sort == C2.TableColumnSortComparator, C3: TableColumnContent, RowValue == C3.TableRowValue, Sort == C3.TableColumnSortComparator, C4: TableColumnContent, RowValue == C4.TableRowValue, Sort == C4.TableColumnSortComparator, C5: TableColumnContent, RowValue == C5.TableRowValue, Sort == C5.TableColumnSortComparator, C6: TableColumnContent, RowValue == C6.TableRowValue, Sort == C6.TableColumnSortComparator, C7: TableColumnContent, RowValue == C7.TableRowValue, Sort == C7.TableColumnSortComparator {
        TupleTableColumnContent((c0, c1, c2, c3, c4, c5, c6, c7), valueType: RowValue.self, sortType: Sort.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4, C5, C6, C7, C8>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5, _ c6: C6, _ c7: C7, _ c8: C8) -> TupleTableColumnContent<RowValue, Sort, (C0, C1, C2, C3, C4, C5, C6, C7, C8)>
        where C0: TableColumnContent, RowValue == C0.TableRowValue, Sort == C0.TableColumnSortComparator, C1: TableColumnContent, RowValue == C1.TableRowValue, Sort == C1.TableColumnSortComparator, C2: TableColumnContent, RowValue == C2.TableRowValue, Sort == C2.TableColumnSortComparator, C3: TableColumnContent, RowValue == C3.TableRowValue, Sort == C3.TableColumnSortComparator, C4: TableColumnContent, RowValue == C4.TableRowValue, Sort == C4.TableColumnSortComparator, C5: TableColumnContent, RowValue == C5.TableRowValue, Sort == C5.TableColumnSortComparator, C6: TableColumnContent, RowValue == C6.TableRowValue, Sort == C6.TableColumnSortComparator, C7: TableColumnContent, RowValue == C7.TableRowValue, Sort == C7.TableColumnSortComparator, C8: TableColumnContent, RowValue == C8.TableRowValue, Sort == C8.TableColumnSortComparator {
        TupleTableColumnContent((c0, c1, c2, c3, c4, c5, c6, c7, c8), valueType: RowValue.self, sortType: Sort.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4, C5, C6, C7, C8, C9>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5, _ c6: C6, _ c7: C7, _ c8: C8, _ c9: C9) -> TupleTableColumnContent<RowValue, Sort, (C0, C1, C2, C3, C4, C5, C6, C7, C8, C9)>
        where C0: TableColumnContent, RowValue == C0.TableRowValue, Sort == C0.TableColumnSortComparator, C1: TableColumnContent, RowValue == C1.TableRowValue, Sort == C1.TableColumnSortComparator, C2: TableColumnContent, RowValue == C2.TableRowValue, Sort == C2.TableColumnSortComparator, C3: TableColumnContent, RowValue == C3.TableRowValue, Sort == C3.TableColumnSortComparator, C4: TableColumnContent, RowValue == C4.TableRowValue, Sort == C4.TableColumnSortComparator, C5: TableColumnContent, RowValue == C5.TableRowValue, Sort == C5.TableColumnSortComparator, C6: TableColumnContent, RowValue == C6.TableRowValue, Sort == C6.TableColumnSortComparator, C7: TableColumnContent, RowValue == C7.TableRowValue, Sort == C7.TableColumnSortComparator, C8: TableColumnContent, RowValue == C8.TableRowValue, Sort == C8.TableColumnSortComparator, C9: TableColumnContent, RowValue == C9.TableRowValue, Sort == C9.TableColumnSortComparator {
        TupleTableColumnContent((c0, c1, c2, c3, c4, c5, c6, c7, c8, c9), valueType: RowValue.self, sortType: Sort.self)
    }
}

// MARK: - TableRowContent

@available(macOS 12.0, *)
public protocol TableRowContent<TableRowValue> {
    associatedtype TableRowValue: Identifiable = Self.TableRowBody.TableRowValue
    associatedtype TableRowBody: TableRowContent
    var tableRowBody: Self.TableRowBody { get }
    static func _makeRows(content: _GraphValue<Self>, inputs: _TableRowInputs) -> _TableRowOutputs
    static func _tableRowCount(inputs: _TableRowInputs) -> Int?
    @available(macOS 14.0, *)
    static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool
}

@available(macOS 12.0, *)
extension TableRowContent {
    public static func _makeRows(content: _GraphValue<Self>, inputs: _TableRowInputs) -> _TableRowOutputs {
        _TableRowOutputs()
    }

    public static func _tableRowCount(inputs: _TableRowInputs) -> Int? { nil }

    @available(macOS 14.0, *)
    public static func _containsOutlineSymbol(inputs: _TableRowInputs) -> Bool { false }
}

@available(macOS 12.0, *)
extension Never: TableRowContent {
    public typealias TableRowBody = Never
    public var tableRowBody: Never { fatalError() }
}

/// Os tipos de linha do mOS dizem os próprios valores; os do app caem no tableRowBody.
protocol _MOSTableRowSource {
    func _mosCollect(into rows: inout [Any])
}

func _mosCollectRows<R: TableRowContent>(_ content: R, into rows: inout [Any]) {
    if let source = content as? _MOSTableRowSource {
        source._mosCollect(into: &rows)
        return
    }
    if R.TableRowBody.self == Never.self { return }
    _mosCollectRows(content.tableRowBody, into: &rows)
}

private func _mosCollectAnyRows(_ content: any TableRowContent, into rows: inout [Any]) {
    _mosCollectRows(content, into: &rows)
}

/// Uma linha de uma Table.
@available(macOS 12.0, *)
public struct TableRow<Value>: TableRowContent where Value: Identifiable {
    public typealias TableRowValue = Value
    public typealias TableRowBody = Never
    var value: Value

    public init(_ value: Value) { self.value = value }

    public var tableRowBody: Never { fatalError() }
}

extension TableRow: _MOSTableRowSource {
    func _mosCollect(into rows: inout [Any]) { rows.append(value) }
}

/// As linhas de uma coleção (o que `Table(_ data:...)` monta).
@available(macOS 12.0, *)
public struct TableForEachContent<Data>: TableRowContent
    where Data: RandomAccessCollection, Data.Element: Identifiable {
    public typealias TableRowValue = Data.Element
    var data: Data

    public var tableRowBody: some TableRowContent { _MOSTableRows<Data.Element>(values: Array(data)) }
}

extension TableForEachContent: _MOSTableRowSource {
    func _mosCollect(into rows: inout [Any]) { rows += data.map { $0 as Any } }
}

struct _MOSTableRows<Value: Identifiable>: TableRowContent, _MOSTableRowSource {
    typealias TableRowValue = Value
    typealias TableRowBody = Never
    var values: [Value]
    var tableRowBody: Never { fatalError() }
    func _mosCollect(into rows: inout [Any]) { rows += values.map { $0 as Any } }
}

@available(macOS 12.0, *)
extension ForEach: TableRowContent where Content: TableRowContent {
    public typealias TableRowValue = Content.TableRowValue
    public typealias TableRowBody = Never
    public var tableRowBody: Never { fatalError() }
}

extension ForEach: _MOSTableRowSource where Content: TableRowContent {
    func _mosCollect(into rows: inout [Any]) {
        for element in data { _mosCollectRows(content(element), into: &rows) }
    }
}

/// Linhas que vêm de uma coleção (o ForEach de linhas).
@available(macOS 12.0, *)
public protocol DynamicTableRowContent: TableRowContent {
    associatedtype Data: Collection
    var data: Self.Data { get }
}

@available(macOS 12.0, *)
extension ForEach: DynamicTableRowContent where Content: TableRowContent {}

extension ForEach {
    /// O ForEach por key path sem exigir Content: View (o que o init embutido de linhas e cia. chama).
    @usableFromInline
    static func create(_ data: Data, id: KeyPath<Data.Element, ID>,
                       content: @escaping (Data.Element) -> Content) -> ForEach<Data, ID, Content> {
        ForEach(data, idGenerator: .keyPath(id), content: content)
    }
}

@available(macOS 12.0, *)
extension ForEach where Content: TableRowContent {
    public init<V>(_ data: Data, id: KeyPath<Data.Element, ID>, @TableRowBuilder<V> content: @escaping (Data.Element) -> Content)
        where V == Content.TableRowValue {
        self.init(data, idGenerator: .keyPath(id), content: content)
    }
}

@available(macOS 12.0, *)
extension Optional: TableRowContent where Wrapped: TableRowContent {
    public typealias TableRowValue = Wrapped.TableRowValue
    public typealias TableRowBody = Never
    public var tableRowBody: Never { fatalError() }
}

extension Optional: _MOSTableRowSource where Wrapped: TableRowContent {
    func _mosCollect(into rows: inout [Any]) {
        if let wrapped = self { _mosCollectRows(wrapped, into: &rows) }
    }
}

/// Várias linhas de um TableRowBuilder.
@available(macOS 12.0, *)
@frozen
public struct TupleTableRowContent<Value, T>: TableRowContent where Value: Identifiable {
    public typealias TableRowValue = Value
    public typealias TableRowBody = Never
    public var value: T

    @inlinable
    init(_ value: T, valueType: Value.Type) { self.value = value }

    public var tableRowBody: Never { fatalError() }
}

extension TupleTableRowContent: _MOSTableRowSource {
    func _mosCollect(into rows: inout [Any]) {
        for child in Mirror(reflecting: value).children {
            if let r = child.value as? any TableRowContent { _mosCollectAnyRows(r, into: &rows) }
        }
    }
}

@available(macOS 12.0, *)
@resultBuilder
public struct TableRowBuilder<Value> where Value: Identifiable {
    @_alwaysEmitIntoClient
    public static func buildExpression(_ value: Value) -> TableRow<Value> { TableRow(value) }

    @_alwaysEmitIntoClient
    public static func buildExpression<Content>(_ content: Content) -> Content
        where Content: TableRowContent, Value == Content.TableRowValue { content }

    @_alwaysEmitIntoClient
    public static func buildBlock<C>(_ content: C) -> C where C: TableRowContent, Value == C.TableRowValue { content }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1>(_ c0: C0, _ c1: C1) -> TupleTableRowContent<Value, (C0, C1)> where C0: TableRowContent, Value == C0.TableRowValue, C1: TableRowContent, Value == C1.TableRowValue {
        TupleTableRowContent((c0, c1), valueType: Value.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2>(_ c0: C0, _ c1: C1, _ c2: C2) -> TupleTableRowContent<Value, (C0, C1, C2)> where C0: TableRowContent, Value == C0.TableRowValue, C1: TableRowContent, Value == C1.TableRowValue, C2: TableRowContent, Value == C2.TableRowValue {
        TupleTableRowContent((c0, c1, c2), valueType: Value.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3) -> TupleTableRowContent<Value, (C0, C1, C2, C3)> where C0: TableRowContent, Value == C0.TableRowValue, C1: TableRowContent, Value == C1.TableRowValue, C2: TableRowContent, Value == C2.TableRowValue, C3: TableRowContent, Value == C3.TableRowValue {
        TupleTableRowContent((c0, c1, c2, c3), valueType: Value.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4) -> TupleTableRowContent<Value, (C0, C1, C2, C3, C4)> where C0: TableRowContent, Value == C0.TableRowValue, C1: TableRowContent, Value == C1.TableRowValue, C2: TableRowContent, Value == C2.TableRowValue, C3: TableRowContent, Value == C3.TableRowValue, C4: TableRowContent, Value == C4.TableRowValue {
        TupleTableRowContent((c0, c1, c2, c3, c4), valueType: Value.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4, C5>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5) -> TupleTableRowContent<Value, (C0, C1, C2, C3, C4, C5)> where C0: TableRowContent, Value == C0.TableRowValue, C1: TableRowContent, Value == C1.TableRowValue, C2: TableRowContent, Value == C2.TableRowValue, C3: TableRowContent, Value == C3.TableRowValue, C4: TableRowContent, Value == C4.TableRowValue, C5: TableRowContent, Value == C5.TableRowValue {
        TupleTableRowContent((c0, c1, c2, c3, c4, c5), valueType: Value.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4, C5, C6>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5, _ c6: C6) -> TupleTableRowContent<Value, (C0, C1, C2, C3, C4, C5, C6)> where C0: TableRowContent, Value == C0.TableRowValue, C1: TableRowContent, Value == C1.TableRowValue, C2: TableRowContent, Value == C2.TableRowValue, C3: TableRowContent, Value == C3.TableRowValue, C4: TableRowContent, Value == C4.TableRowValue, C5: TableRowContent, Value == C5.TableRowValue, C6: TableRowContent, Value == C6.TableRowValue {
        TupleTableRowContent((c0, c1, c2, c3, c4, c5, c6), valueType: Value.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4, C5, C6, C7>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5, _ c6: C6, _ c7: C7) -> TupleTableRowContent<Value, (C0, C1, C2, C3, C4, C5, C6, C7)> where C0: TableRowContent, Value == C0.TableRowValue, C1: TableRowContent, Value == C1.TableRowValue, C2: TableRowContent, Value == C2.TableRowValue, C3: TableRowContent, Value == C3.TableRowValue, C4: TableRowContent, Value == C4.TableRowValue, C5: TableRowContent, Value == C5.TableRowValue, C6: TableRowContent, Value == C6.TableRowValue, C7: TableRowContent, Value == C7.TableRowValue {
        TupleTableRowContent((c0, c1, c2, c3, c4, c5, c6, c7), valueType: Value.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4, C5, C6, C7, C8>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5, _ c6: C6, _ c7: C7, _ c8: C8) -> TupleTableRowContent<Value, (C0, C1, C2, C3, C4, C5, C6, C7, C8)> where C0: TableRowContent, Value == C0.TableRowValue, C1: TableRowContent, Value == C1.TableRowValue, C2: TableRowContent, Value == C2.TableRowValue, C3: TableRowContent, Value == C3.TableRowValue, C4: TableRowContent, Value == C4.TableRowValue, C5: TableRowContent, Value == C5.TableRowValue, C6: TableRowContent, Value == C6.TableRowValue, C7: TableRowContent, Value == C7.TableRowValue, C8: TableRowContent, Value == C8.TableRowValue {
        TupleTableRowContent((c0, c1, c2, c3, c4, c5, c6, c7, c8), valueType: Value.self)
    }

    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4, C5, C6, C7, C8, C9>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5, _ c6: C6, _ c7: C7, _ c8: C8, _ c9: C9) -> TupleTableRowContent<Value, (C0, C1, C2, C3, C4, C5, C6, C7, C8, C9)> where C0: TableRowContent, Value == C0.TableRowValue, C1: TableRowContent, Value == C1.TableRowValue, C2: TableRowContent, Value == C2.TableRowValue, C3: TableRowContent, Value == C3.TableRowValue, C4: TableRowContent, Value == C4.TableRowValue, C5: TableRowContent, Value == C5.TableRowValue, C6: TableRowContent, Value == C6.TableRowValue, C7: TableRowContent, Value == C7.TableRowValue, C8: TableRowContent, Value == C8.TableRowValue, C9: TableRowContent, Value == C9.TableRowValue {
        TupleTableRowContent((c0, c1, c2, c3, c4, c5, c6, c7, c8, c9), valueType: Value.self)
    }
}

// MARK: - estilos

/// A configuração que um estilo de tabela recebe.
@available(macOS 12.0, *)
public struct TableStyleConfiguration {
    init() {}
}

@available(macOS 12.0, *)
public protocol TableStyle {
    associatedtype Body: View
    @ViewBuilder func makeBody(configuration: Self.Configuration) -> Self.Body
    typealias Configuration = TableStyleConfiguration
}

@available(macOS 12.0, *)
public struct AutomaticTableStyle: TableStyle {
    public init() {}
    public func makeBody(configuration: Configuration) -> some View { EmptyView() }
}

@available(macOS 12.0, *)
public struct InsetTableStyle: TableStyle {
    var alternates = true
    public init() {}
    public init(alternatesRowBackgrounds: Bool) { alternates = alternatesRowBackgrounds }
    public func makeBody(configuration: Configuration) -> some View { EmptyView() }
}

@available(macOS 12.0, *)
public struct BorderedTableStyle: TableStyle {
    var alternates = true
    public init() {}
    public init(alternatesRowBackgrounds: Bool) { alternates = alternatesRowBackgrounds }
    public func makeBody(configuration: Configuration) -> some View { EmptyView() }
}

@available(macOS 12.0, *)
extension TableStyle where Self == AutomaticTableStyle {
    public static var automatic: AutomaticTableStyle { AutomaticTableStyle() }
}

@available(macOS 12.0, *)
extension TableStyle where Self == InsetTableStyle {
    public static var inset: InsetTableStyle { InsetTableStyle() }
    public static func inset(alternatesRowBackgrounds: Bool) -> InsetTableStyle {
        InsetTableStyle(alternatesRowBackgrounds: alternatesRowBackgrounds)
    }
}

@available(macOS 12.0, *)
extension TableStyle where Self == BorderedTableStyle {
    public static var bordered: BorderedTableStyle { BorderedTableStyle() }
    public static func bordered(alternatesRowBackgrounds: Bool) -> BorderedTableStyle {
        BorderedTableStyle(alternatesRowBackgrounds: alternatesRowBackgrounds)
    }
}

private struct MOSTableAlternatesKey: EnvironmentKey { static var defaultValue: Bool { true } }
private struct MOSTableBorderedKey: EnvironmentKey { static var defaultValue: Bool { false } }

extension EnvironmentValues {
    var _mosTableAlternates: Bool {
        get { self[MOSTableAlternatesKey.self] }
        set { self[MOSTableAlternatesKey.self] = newValue }
    }
    var _mosTableBordered: Bool {
        get { self[MOSTableBorderedKey.self] }
        set { self[MOSTableBorderedKey.self] = newValue }
    }
}

@available(macOS 12.0, *)
extension View {
    /// O estilo das Table de dentro: no mOS só a alternância do fundo das linhas e a borda mudam.
    public func tableStyle<S>(_ style: S) -> some View where S: TableStyle {
        let alternates = (style as? InsetTableStyle)?.alternates ?? (style as? BorderedTableStyle)?.alternates ?? true
        return environment(\._mosTableAlternates, alternates)
            .environment(\._mosTableBordered, style is BorderedTableStyle)
    }
}

// MARK: - Table

enum _MOSTableSelection<Value: Identifiable> {
    case none
    case single(Binding<Value.ID?>)
    case multiple(Binding<Set<Value.ID>>)
}

@available(macOS 12.0, *)
public struct Table<Value, Rows, Columns>: View
    where Value == Rows.TableRowValue, Rows: TableRowContent, Columns: TableColumnContent,
    Rows.TableRowValue == Columns.TableRowValue {

    var rows: Rows
    var columns: Columns
    var selection: _MOSTableSelection<Value>
    /// a ordem de classificação (Binding<[Sort]>) e quem a troca quando o cabeçalho é clicado
    var sortTap: ((Any) -> Void)?

    init(rows: Rows, columns: Columns, selection: _MOSTableSelection<Value>, sortTap: ((Any) -> Void)?) {
        self.rows = rows
        self.columns = columns
        self.selection = selection
        self.sortTap = sortTap
    }

    public var body: some View {
        var cols: [_MOSTableColumn] = []
        _mosCollectColumns(columns, into: &cols)
        var values: [Any] = []
        _mosCollectRows(rows, into: &values)
        let items = values.compactMap { $0 as? Value }
        return _MOSTableBody(columns: cols, rows: items, selection: selection, sortTap: sortTap)
    }
}

private func mosSortTap<Sort: SortComparator>(_ order: Binding<[Sort]>) -> (Any) -> Void {
    { tapped in
        guard var c = tapped as? Sort else { return }
        var list = order.wrappedValue
        if let first = list.first {
            var flipped = first
            flipped.order = first.order == .forward ? .reverse : .forward
            var same = c
            same.order = first.order
            if same == first {
                list[0] = flipped
                order.wrappedValue = list
                return
            }
        }
        c.order = .forward
        list.removeAll { var x = $0; x.order = c.order; return x == c }
        list.insert(c, at: 0)
        order.wrappedValue = list
    }
}

@available(macOS 12.0, *)
extension Table {
    public init(@TableColumnBuilder<Value, Never> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(rows: rows(), columns: columns(), selection: .none, sortTap: nil)
    }

    public init(selection: Binding<Value.ID?>, @TableColumnBuilder<Value, Never> columns: () -> Columns,
                @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(rows: rows(), columns: columns(), selection: .single(selection), sortTap: nil)
    }

    public init(selection: Binding<Set<Value.ID>>, @TableColumnBuilder<Value, Never> columns: () -> Columns,
                @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(rows: rows(), columns: columns(), selection: .multiple(selection), sortTap: nil)
    }

    public init(of valueType: Value.Type, @TableColumnBuilder<Value, Never> columns: () -> Columns,
                @TableRowBuilder<Value> rows: () -> Rows) {
        self.init(columns: columns, rows: rows)
    }

    public init<Sort>(sortOrder: Binding<[Sort]>, @TableColumnBuilder<Value, Sort> columns: () -> Columns,
                      @TableRowBuilder<Value> rows: () -> Rows)
        where Sort: SortComparator, Columns.TableRowValue == Sort.Compared {
        self.init(rows: rows(), columns: columns(), selection: .none, sortTap: mosSortTap(sortOrder))
    }

    public init<Sort>(selection: Binding<Value.ID?>, sortOrder: Binding<[Sort]>,
                      @TableColumnBuilder<Value, Sort> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows)
        where Sort: SortComparator, Columns.TableRowValue == Sort.Compared {
        self.init(rows: rows(), columns: columns(), selection: .single(selection), sortTap: mosSortTap(sortOrder))
    }

    public init<Sort>(selection: Binding<Set<Value.ID>>, sortOrder: Binding<[Sort]>,
                      @TableColumnBuilder<Value, Sort> columns: () -> Columns, @TableRowBuilder<Value> rows: () -> Rows)
        where Sort: SortComparator, Columns.TableRowValue == Sort.Compared {
        self.init(rows: rows(), columns: columns(), selection: .multiple(selection), sortTap: mosSortTap(sortOrder))
    }
}

@available(macOS 12.0, *)
extension Table {
    public init<Data>(_ data: Data, @TableColumnBuilder<Value, Never> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Columns.TableRowValue == Data.Element {
        self.init(rows: TableForEachContent(data: data), columns: columns(), selection: .none, sortTap: nil)
    }

    public init<Data>(_ data: Data, selection: Binding<Value.ID?>, @TableColumnBuilder<Value, Never> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Columns.TableRowValue == Data.Element {
        self.init(rows: TableForEachContent(data: data), columns: columns(), selection: .single(selection), sortTap: nil)
    }

    public init<Data>(_ data: Data, selection: Binding<Set<Value.ID>>, @TableColumnBuilder<Value, Never> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Columns.TableRowValue == Data.Element {
        self.init(rows: TableForEachContent(data: data), columns: columns(), selection: .multiple(selection), sortTap: nil)
    }

    public init<Data, Sort>(_ data: Data, sortOrder: Binding<[Sort]>, @TableColumnBuilder<Value, Sort> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Sort: SortComparator,
        Columns.TableRowValue == Data.Element, Data.Element == Sort.Compared {
        self.init(rows: TableForEachContent(data: data), columns: columns(), selection: .none, sortTap: mosSortTap(sortOrder))
    }

    public init<Data, Sort>(_ data: Data, selection: Binding<Value.ID?>, sortOrder: Binding<[Sort]>,
                            @TableColumnBuilder<Value, Sort> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Sort: SortComparator,
        Columns.TableRowValue == Data.Element, Data.Element == Sort.Compared {
        self.init(rows: TableForEachContent(data: data), columns: columns(), selection: .single(selection),
                  sortTap: mosSortTap(sortOrder))
    }

    public init<Data, Sort>(_ data: Data, selection: Binding<Set<Value.ID>>, sortOrder: Binding<[Sort]>,
                            @TableColumnBuilder<Value, Sort> columns: () -> Columns)
        where Rows == TableForEachContent<Data>, Data: RandomAccessCollection, Sort: SortComparator,
        Columns.TableRowValue == Data.Element, Data.Element == Sort.Compared {
        self.init(rows: TableForEachContent(data: data), columns: columns(), selection: .multiple(selection),
                  sortTap: mosSortTap(sortOrder))
    }
}

// MARK: - desenho

private struct _MOSTableBody<Value: Identifiable>: View {
    var columns: [_MOSTableColumn]
    var rows: [Value]
    var selection: _MOSTableSelection<Value>
    var sortTap: ((Any) -> Void)?
    @Environment(\._mosTableAlternates) private var alternates
    @Environment(\._mosTableBordered) private var bordered


    private func isSelected(_ id: Value.ID) -> Bool {
        switch selection {
        case .none: return false
        case let .single(b): return b.wrappedValue == id
        case let .multiple(b): return b.wrappedValue.contains(id)
        }
    }

    private func select(_ id: Value.ID) {
        switch selection {
        case .none: break
        case let .single(b): b.wrappedValue = id
        case let .multiple(b): b.wrappedValue = [id]
        }
    }

    private func cell(_ column: _MOSTableColumn, _ view: AnyView) -> some View {
        let align = Alignment(horizontal: column.alignment.horizontal, vertical: .center)
        return Group {
            if let w = column.width ?? column.idealWidth ?? column.minWidth {
                view.frame(width: w, alignment: align)
            } else {
                view.frame(maxWidth: .infinity, alignment: align)
            }
        }
        .lineLimit(1)
        .padding(.horizontal, 6)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            HStack(spacing: 0) {
                ForEach(0..<columns.count, id: \.self) { i in
                    cell(columns[i], AnyView(columns[i].label.font(.headline)))
                        .contentShape(Rectangle())
                        .onTapGesture {
                            if let c = columns[i].comparator { sortTap?(c) }
                        }
                }
            }
            .padding(.vertical, 4)
            Divider()
            ScrollView {
                VStack(alignment: .leading, spacing: 0) {
                    ForEach(0..<rows.count, id: \.self) { r in
                        let id = rows[r].id
                        HStack(spacing: 0) {
                            ForEach(0..<columns.count, id: \.self) { i in
                                cell(columns[i], columns[i].cell(rows[r]))
                            }
                        }
                        .padding(.vertical, 3)
                        .background(isSelected(id) ? Color.accentColor.opacity(0.35)
                                    : (alternates && r % 2 == 1 ? Color.gray.opacity(0.08) : Color.clear))
                        .contentShape(Rectangle())
                        .onTapGesture { select(id) }
                    }
                }
            }
        }
        .overlay(bordered ? AnyView(Rectangle().stroke(Color.gray.opacity(0.4), lineWidth: 1)) : AnyView(EmptyView()))
    }
}
#endif
