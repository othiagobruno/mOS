// mOS — desenho da Table (MOSTable.swift): linha de títulos, linhas em pilha preguiçosa dentro de um ScrollView,
// seleção, ordenação pelo cabeçalho, seções, níveis de hierarquia e linhas alternadas, no visual do macOS.
// Aqui ficam também os auxiliares que usam o que só o pacote OpenSwiftUI vê (o init de ForEach por gerador de id,
// Group._make, o codec do AppStorage).
public import Foundation
public import OpenSwiftUICore

// MARK: - auxiliares

/// ForEach com id por caminho de chave e conteúdo qualquer (o init público pede Content: View).
func _mosTableForEach<Data, ID, Content>(_ data: Data, id: KeyPath<Data.Element, ID>, content: @escaping (Data.Element) -> Content)
    -> ForEach<Data, ID, Content> where Data: RandomAccessCollection, ID: Hashable {
    ForEach(data, idGenerator: .keyPath(id), content: content)
}

/// Group com conteúdo qualquer (o init de Group é do pacote).
@usableFromInline
func _mosGroup<C>(_ content: C) -> Group<C> { Group._make(content: content) }

/// O conteúdo de um Group (o campo é do pacote).
func _mosGroupContent<C>(_ group: Group<C>) -> C { group.content }

/// Decoração de menu de contexto de uma linha.
func _mosTableContextMenu<M: View>(_ items: M) -> (AnyView) -> AnyView {
    { AnyView($0.contextMenu { items }) }
}

/// Decoração de hover de uma linha.
func _mosTableHover(_ action: @escaping (Bool) -> Void) -> (AnyView) -> AnyView {
    { AnyView($0.onHover(perform: action)) }
}

/// Codec de AppStorage para um valor Codable, guardado como JSON (Data).
func _mosTableCustomizationCodec<V: Codable>() -> _MOSDefaultsCodec<V> {
    _mosCodec({ ($0 as? NSData).flatMap { try? JSONDecoder().decode(V.self, from: $0 as Data) } },
              { (try? JSONEncoder().encode($0)).map { $0 as NSData } })
}

// MARK: - a tabela

struct _MOSTableView<Rows, Columns>: View where Rows: TableRowContent, Columns: TableColumnContent {
    var columns: Columns
    var rows: Rows
    var selection: _MOSTableSelection
    var sort: _MOSTableSort?
    var customize: (([_MOSTableColumnSpec]) -> [_MOSTableColumnSpec])?

    @State private var expanded: Set<AnyHashable> = []
    @Environment(\._mosTableStyle) private var style
    @Environment(\._mosTableHeaders) private var headers
    @Environment(\._mosTableAlternates) private var alternates

    static var indent: CGFloat { 16 }

    func resolvedColumns() -> [_MOSTableColumnSpec] {
        let all = columns._mosTableColumns()
        return customize?(all) ?? all
    }

    func resolvedRows() -> [_MOSTableRowSpec] {
        let open = $expanded
        var ctx = _MOSTableRowContext()
        ctx.isExpanded = { open.wrappedValue.contains($0) }
        ctx.setExpanded = { id, isOpen in
            if isOpen { open.wrappedValue.insert(id) } else { open.wrappedValue.remove(id) }
        }
        return rows._mosTableRows(ctx)
    }

    var body: some View {
        let cols = resolvedColumns()
        let list = resolvedRows()
        let grid = style?.drawsGrid ?? false
        let alternate = (alternates ?? .automatic) != .disabled
        let table = VStack(alignment: .leading, spacing: 0) {
            if headers != .hidden {
                _MOSTableHeaderRow(columns: cols, sort: sort, grid: grid)
                Divider()
            }
            ScrollView(.vertical) {
                LazyVStack(alignment: .leading, spacing: 0) {
                    ForEach(list.indices, id: \.self) { i in
                        _MOSTableRowView(row: list[i], index: i, columns: cols, selection: selection,
                                         grid: grid, alternate: alternate)
                    }
                }
            }
        }
        let configuration = TableStyleConfiguration(content: AnyView(table))
        if let style {
            style.makeBody(configuration)
        } else {
            AutomaticTableStyle().makeBody(configuration: configuration)
        }
    }
}

/// Moldura de uma célula: largura fixa, limites ou elástica, com o alinhamento da coluna.
struct _MOSTableCellFrame: ViewModifier {
    var column: _MOSTableColumnSpec

    func body(content: Content) -> some View {
        let align = Alignment(horizontal: column.alignment.horizontal, vertical: .center)
        if let w = column.minWidth, column.maxWidth == w {
            content.padding(.horizontal, 6).frame(width: w, alignment: align)
        } else {
            content.padding(.horizontal, 6)
                .frame(minWidth: column.minWidth ?? 0, idealWidth: column.idealWidth, maxWidth: column.maxWidth ?? .infinity,
                       alignment: align)
        }
    }
}

/// Separador vertical das tabelas com grade.
struct _MOSTableGridLine: View {
    var body: some View { Rectangle().fill(Color.gray.opacity(0.3)).frame(width: 1) }
}

struct _MOSTableHeaderRow: View {
    var columns: [_MOSTableColumnSpec]
    var sort: _MOSTableSort?
    var grid: Bool

    var body: some View {
        HStack(spacing: 0) {
            ForEach(columns.indices, id: \.self) { i in
                let c = columns[i]
                if grid && i > 0 { _MOSTableGridLine() }
                header(c)
            }
        }
        .padding(.vertical, 4)
        .background(Color.gray.opacity(0.06))
    }

    @ViewBuilder
    func header(_ c: _MOSTableColumnSpec) -> some View {
        let order = c.comparator.flatMap { comp in sort?.order(comp) }
        let cell = HStack(spacing: 3) {
            c.header.font(.system(size: 11, weight: .semibold))
            if let order { Text(order == .forward ? "▲" : "▼").font(.system(size: 8)) }
        }
        .modifier(_MOSTableCellFrame(column: c))
        if let comp = c.comparator, let sort {
            cell.contentShape(Rectangle()).onTapGesture { sort.tap(comp) }
        } else {
            cell
        }
    }
}

struct _MOSTableRowView: View {
    var row: _MOSTableRowSpec
    var index: Int
    var columns: [_MOSTableColumnSpec]
    var selection: _MOSTableSelection
    var grid: Bool
    var alternate: Bool

    var body: some View {
        switch row.kind {
        case let .header(view):
            HStack(spacing: 4) {
                disclosure
                view.font(.system(size: 11, weight: .bold))
            }
            .padding(.leading, 6 + CGFloat(row.depth) * _MOSTableView<Never, Never>.indent)
            .padding(.vertical, 4)
            .frame(maxWidth: .infinity, alignment: .leading)
        case let .value(value, id):
            let selected = row.selectable && selection.isSelected(id)
            let line = HStack(spacing: 0) {
                ForEach(columns.indices, id: \.self) { i in
                    if grid && i > 0 { _MOSTableGridLine() }
                    cell(columns[i], value: value, first: i == 0)
                }
            }
            .padding(.vertical, 3)
            .background(selected ? Color.accentColor.opacity(0.85)
                        : (alternate && index % 2 == 1 ? Color.gray.opacity(0.08) : Color.clear))
            .contentShape(Rectangle())
            .onTapGesture { if row.selectable { selection.select(id) } }
            row.decorations.reduce(AnyView(line)) { view, decorate in decorate(view) }
        }
    }

    /// Triângulo de abrir e fechar (ou o espaço dele, para alinhar com os irmãos que têm).
    @ViewBuilder
    var disclosure: some View {
        if let d = row.disclosure {
            Text(d.expanded ? "▾" : "▸").frame(width: 12).contentShape(Rectangle()).onTapGesture { d.toggle() }
        } else if row.depth > 0 {
            Color.clear.frame(width: 12, height: 1)
        }
    }

    @ViewBuilder
    func cell(_ c: _MOSTableColumnSpec, value: Any, first: Bool) -> some View {
        if first {
            HStack(spacing: 4) {
                disclosure
                c.cell(value)
            }
            .padding(.leading, CGFloat(row.depth) * _MOSTableView<Never, Never>.indent)
            .modifier(_MOSTableCellFrame(column: c))
        } else {
            c.cell(value).modifier(_MOSTableCellFrame(column: c))
        }
    }
}
