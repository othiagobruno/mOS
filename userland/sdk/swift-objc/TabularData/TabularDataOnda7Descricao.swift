// mOS — overlay Swift do TabularData: as descrições em texto (tabelas com bordas) das colunas, das fatias, dos
// DataFrames, das linhas e das colunas preenchidas, com as FormattingOptions (largura da linha e da célula, número
// de linhas, tipos, índices e contagens), e os espelhos (customMirror).
// Assinaturas do TabularData.swiftinterface do SDK; o código é do mOS.
import Foundation

// MARK: - formatação das células

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdFormatValue(_ v: Any?, _ o: FormattingOptions) -> String {
    guard let v = v else { return "nil" }
    if let s = v as? String { return s }
    if let i = v as? Int { return IntegerFormatStyle<Int>(locale: o._locale).format(i) }
    if let d = v as? Date { return _tdISO8601(d) }
    if let d = v as? Double { return "\(d)" }
    if let f = v as? Float { return "\(f)" }
    if let b = v as? Bool { return b ? "true" : "false" }
    if let d = v as? Data { return "\(d.count) bytes" }
    return String(describing: v)
}

internal func _tdTruncate(_ s: String, _ width: Int) -> String {
    let one = s.replacingOccurrences(of: "\n", with: "\\n")
    if width <= 0 || one.count <= width { return one }
    if width == 1 { return "…" }
    return String(one.prefix(width - 1)) + "…"
}

internal func _tdPad(_ s: String, _ width: Int, right: Bool) -> String {
    let n = width - s.count
    if n <= 0 { return s }
    let sp = String(repeating: " ", count: n)
    return right ? sp + s : s + sp
}

/// uma coluna da tabela: título, tipo, células e alinhamento
internal struct _TDTableColumn {
    var title: String
    var type: String
    var cells: [String]
    var rightAligned: Bool
}

/// tabela com bordas; `rows` são os rótulos das linhas mostradas (nil = a linha de reticências)
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdRenderTable(_ columns: [_TDTableColumn], rowLabels: [String?], totalRows: Int, totalColumns: Int,
                             options o: FormattingOptions) -> String {
    var cols = columns
    let showIndex = o._includesRowIndices
    let indexWidth = showIndex ? Swift.max(1, rowLabels.map { ($0 ?? "…").count }.max() ?? 1) : 0
    // largura de cada coluna
    func width(_ c: _TDTableColumn) -> Int {
        var w = c.title.count
        if o.includesColumnTypes { w = Swift.max(w, c.type.count) }
        for x in c.cells { w = Swift.max(w, x.count) }
        return Swift.max(w, 1)
    }
    // corta colunas que passam da largura da linha
    var widths: [Int] = []
    var used = showIndex ? indexWidth + 4 : 1
    var kept: [_TDTableColumn] = []
    var omitted = false
    for c in cols {
        let w = width(c)
        if !kept.isEmpty && used + w + 3 > o.maximumLineWidth {
            omitted = true
            break
        }
        kept.append(c)
        widths.append(w)
        used += w + 3
    }
    if omitted || kept.count < totalColumns {
        kept.append(_TDTableColumn(title: "…", type: "", cells: rowLabels.map { _ in "…" }, rightAligned: false))
        widths.append(1)
    }
    cols = kept
    func line(_ l: String, _ m: String, _ r: String, _ h: String) -> String {
        var parts: [String] = []
        if showIndex { parts.append(String(repeating: h, count: indexWidth + 2)) }
        for w in widths { parts.append(String(repeating: h, count: w + 2)) }
        return l + parts.joined(separator: m) + r
    }
    func row(_ index: String, _ values: [String], _ edge: String, right: [Bool]) -> String {
        var parts: [String] = []
        if showIndex { parts.append(" " + _tdPad(index, indexWidth, right: false) + " ") }
        for k in 0..<values.count { parts.append(" " + _tdPad(values[k], widths[k], right: right[k]) + " ") }
        return edge + parts.joined(separator: edge) + edge
    }
    var out: [String] = []
    out.append(line("┏", "┳", "┓", "━"))
    out.append(row("", cols.map { $0.title }, "┃", right: cols.map { _ in false }))
    if o.includesColumnTypes {
        out.append(row("", cols.map { $0.type }, "┃", right: cols.map { _ in false }))
    }
    out.append(line("┡", "╇", "┩", "━"))
    for (r, label) in rowLabels.enumerated() {
        let values = cols.map { r < $0.cells.count ? $0.cells[r] : "" }
        out.append(row(label ?? "…", values, "│", right: cols.map { $0.rightAligned }))
    }
    out.append(line("└", "┴", "┘", "─"))
    var text = out.joined(separator: "\n")
    if o._includesCounts {
        let rs = totalRows == 1 ? "1 row" : "\(totalRows) rows"
        let cs = totalColumns == 1 ? "1 column" : "\(totalColumns) columns"
        text += "\n" + rs + ", " + cs
    }
    return text
}

/// as linhas que cabem: todas, ou o começo e o fim com uma linha de reticências no meio
internal func _tdShownRows(_ indices: [Int], max: Int) -> [Int?] {
    if indices.count <= max { return indices.map { Optional($0) } }
    let head = Swift.max(0, (max + 1) / 2)
    let tail = Swift.max(0, max - head)
    var out: [Int?] = indices.prefix(head).map { Optional($0) }
    out.append(nil)
    out.append(contentsOf: indices.suffix(tail).map { Optional($0) })
    return out
}

/// descrição de colunas (apagadas de tipo) nas linhas dadas da base
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdDescribe(_ columns: [AnyColumn], rows: [Int], options o: FormattingOptions) -> String {
    let shown = _tdShownRows(rows, max: o.maximumRowCount)
    var tcols: [_TDTableColumn] = []
    for c in columns {
        var cells: [String] = []
        for r in shown {
            if let r = r { cells.append(_tdTruncate(_tdFormatValue(c[r], o), o.maximumCellWidth)) } else { cells.append("…") }
        }
        tcols.append(_TDTableColumn(title: _tdTruncate(c.name, o.maximumCellWidth),
                                    type: _tdTruncate("<" + _tdTypeName(c.wrappedElementType) + ">", o.maximumCellWidth),
                                    cells: cells, rightAligned: _tdIsNumericType(c.wrappedElementType)))
    }
    return _tdRenderTable(tcols, rowLabels: shown.map { $0.map { String($0) } }, totalRows: rows.count,
                          totalColumns: columns.count, options: o)
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdDescribeValues(name: String, type: any Any.Type, values: [Any?], labels: [Int], options o: FormattingOptions) -> String {
    let positions = Array(0..<values.count)
    let shown = _tdShownRows(positions, max: o.maximumRowCount)
    var cells: [String] = []
    for p in shown {
        if let p = p { cells.append(_tdTruncate(_tdFormatValue(values[p], o), o.maximumCellWidth)) } else { cells.append("…") }
    }
    let col = _TDTableColumn(title: _tdTruncate(name, o.maximumCellWidth),
                             type: _tdTruncate("<" + _tdTypeName(type) + ">", o.maximumCellWidth),
                             cells: cells, rightAligned: _tdIsNumericType(type))
    return _tdRenderTable([col], rowLabels: shown.map { $0.map { String(labels[$0]) } }, totalRows: values.count,
                          totalColumns: 1, options: o)
}

/// os elementos e os índices de uma coleção de colunas
internal func _tdElements<C: Collection>(_ c: C) -> (values: [Any?], labels: [Int]) where C.Index == Int {
    var vals: [Any?] = []
    var labels: [Int] = []
    var i = c.startIndex
    while i != c.endIndex {
        let v: Any? = c[i]
        vals.append(_tdFlatten(v))
        labels.append(i)
        i = c.index(after: i)
    }
    return (vals, labels)
}

/// tira um Optional de dentro de um Any? (um elemento T? guardado como Any)
internal func _tdFlatten(_ v: Any?) -> Any? {
    guard let v = v else { return nil }
    let m = Mirror(reflecting: v)
    if m.displayStyle == .optional {
        if let first = m.children.first { return _tdFlatten(first.value) }
        return nil
    }
    return v
}

// MARK: - colunas

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension OptionalColumnProtocol {
    public func description(options: FormattingOptions) -> String {
        var vals: [Any?] = []
        var labels: [Int] = []
        var k = 0
        var i = startIndex
        while i != endIndex {
            vals.append(self[i].map { $0 as Any })
            labels.append(k)
            k += 1
            i = index(after: i)
        }
        return _tdDescribeValues(name: name, type: WrappedElement.self, values: vals, labels: labels, options: options)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Column: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { description(options: FormattingOptions()) }
    public var debugDescription: String { description }
    public var customMirror: Mirror {
        Mirror(self, children: [Mirror.Child(label: "name", value: name)] + map { Mirror.Child(label: nil, value: $0 as Any) },
               displayStyle: .collection)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnSlice: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { description(options: FormattingOptions()) }
    public var debugDescription: String { description }
    public var customMirror: Mirror {
        Mirror(self, children: [Mirror.Child(label: "name", value: name)] + map { Mirror.Child(label: nil, value: $0 as Any) },
               displayStyle: .collection)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DiscontiguousColumnSlice: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { description(options: FormattingOptions()) }
    public var debugDescription: String { description }
    public var customMirror: Mirror {
        Mirror(self, children: [Mirror.Child(label: "name", value: name)] + map { Mirror.Child(label: nil, value: $0 as Any) },
               displayStyle: .collection)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension FilledColumn: CustomStringConvertible {
    public var description: String { description(options: FormattingOptions()) }
    public var debugDescription: String { description }
    public func description(options: FormattingOptions) -> String {
        let vals = _values
        return _tdDescribeValues(name: name, type: Base.WrappedElement.self, values: vals.map { $0 as Any },
                                 labels: Array(0..<vals.count), options: options)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension AnyColumn: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String {
        _tdDescribe([self], rows: Array(0..<count), options: FormattingOptions())
    }
    public var debugDescription: String { description }
    public var customMirror: Mirror {
        var ch: [Mirror.Child] = [Mirror.Child(label: "name", value: name)]
        for i in 0..<count { ch.append(Mirror.Child(label: nil, value: self[i] as Any)) }
        return Mirror(self, children: ch, displayStyle: .collection)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension AnyColumnSlice: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String {
        let e = _tdElements(self)
        return _tdDescribeValues(name: name, type: wrappedElementType, values: e.values, labels: e.labels,
                                 options: FormattingOptions())
    }
    public var debugDescription: String { description }
    public var customMirror: Mirror {
        var ch: [Mirror.Child] = [Mirror.Child(label: "name", value: name)]
        for v in self { ch.append(Mirror.Child(label: nil, value: v as Any)) }
        return Mirror(self, children: ch, displayStyle: .collection)
    }
}

// MARK: - DataFrame, Slice e Row

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrameProtocol {
    public func description(options: FormattingOptions) -> String {
        _tdDescribe(base._columns, rows: _tdRowIndices, options: options)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { description(options: FormattingOptions()) }
    public var debugDescription: String { description }
    public var customMirror: Mirror {
        Mirror(self, children: _columns.map { Mirror.Child(label: $0.name, value: $0 as Any) }, displayStyle: .struct)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame.Slice: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { description(options: FormattingOptions()) }
    public var debugDescription: String { description }
    public var customMirror: Mirror {
        Mirror(self, children: columns.map { Mirror.Child(label: $0.name, value: $0 as Any) }, displayStyle: .struct)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame.Row: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { description(options: FormattingOptions()) }

    public func description(options: FormattingOptions) -> String {
        _tdDescribe(_base._columns, rows: [index], options: options)
    }

    public var debugDescription: String { description }

    public var customMirror: Mirror {
        var ch: [Mirror.Child] = []
        for i in 0..<count { ch.append(Mirror.Child(label: _base._columns[i].name, value: self[i] as Any)) }
        return Mirror(self, children: ch, displayStyle: .struct)
    }
}
