// mOS — overlay Swift do TabularData: leitura e escrita de CSV (aspas, escape, delimitador, cabeçalho, codificações
// de nil e de booleanos, inferência de tipos, faixa de linhas, colunas escolhidas por nome ou por ColumnID com
// pacote de parâmetros) e a leitura de diretórios SFrame (só o reconhecimento do arquivo; ver o comentário).
// Assinaturas do TabularData.swiftinterface do SDK; o código é do mOS.
import Foundation

// MARK: - leitor de registros

internal struct _TDCSVRecord {
    var fields: [String]
    var quoted: [Bool]
    var line: Int
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdCSVRecords(_ text: String, _ o: CSVReadingOptions) throws -> [_TDCSVRecord] {
    let delim = o.delimiter.unicodeScalars.first ?? ","
    let esc = o.escapeCharacter.unicodeScalars.first ?? "\\"
    let quote: Unicode.Scalar = "\""
    let s = Array(text.unicodeScalars)
    var out: [_TDCSVRecord] = []
    var fields: [String] = []
    var quoted: [Bool] = []
    var cur = String.UnicodeScalarView()
    var inQuotes = false
    var wasQuoted = false
    var afterQuote = false
    var line = 0
    var i = 0
    func endField() {
        fields.append(String(cur))
        quoted.append(wasQuoted)
        cur = String.UnicodeScalarView()
        wasQuoted = false
        afterQuote = false
    }
    func endRecord() {
        endField()
        out.append(_TDCSVRecord(fields: fields, quoted: quoted, line: line))
        fields = []
        quoted = []
        line += 1
    }
    while i < s.count {
        let c = s[i]
        if inQuotes {
            if o.usesEscaping && c == esc && i + 1 < s.count {
                cur.append(s[i + 1])
                i += 2
                continue
            }
            if c == quote {
                if i + 1 < s.count && s[i + 1] == quote {
                    cur.append(quote)
                    i += 2
                    continue
                }
                inQuotes = false
                afterQuote = true
                i += 1
                continue
            }
            cur.append(c)
            i += 1
            continue
        }
        if c == delim {
            endField()
            i += 1
            continue
        }
        if c == "\n" || c == "\r" {
            if c == "\r" && i + 1 < s.count && s[i + 1] == "\n" { i += 1 }
            endRecord()
            i += 1
            continue
        }
        if afterQuote {
            throw CSVReadingError.misplacedQuote(row: line, column: fields.count)
        }
        if o.usesEscaping && c == esc && i + 1 < s.count {
            cur.append(s[i + 1])
            i += 2
            continue
        }
        if c == quote && o.usesQuoting {
            if !cur.isEmpty { throw CSVReadingError.misplacedQuote(row: line, column: fields.count) }
            inQuotes = true
            wasQuoted = true
            i += 1
            continue
        }
        cur.append(c)
        i += 1
    }
    if inQuotes { throw CSVReadingError.misplacedQuote(row: line, column: fields.count) }
    if !cur.isEmpty || !fields.isEmpty || wasQuoted { endRecord() }
    return out
}

// MARK: - tipos das células

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdParseDate(_ s: String, _ parsers: [(String) -> Date?]) -> Date? {
    for p in parsers {
        if let d = p(s) { return d }
    }
    return _tdParseISO8601(s)
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdCSVCanParse(_ s: String, _ t: CSVType, _ o: CSVReadingOptions) -> Bool {
    switch t {
    case .integer: return Int(s) != nil
    case .boolean: return o.trueEncodings.contains(s) || o.falseEncodings.contains(s)
    case .float: return Float(s) != nil
    case .double: return Double(s) != nil
    case .date: return _tdParseDate(s, o.dateParsers) != nil
    case .string, .data: return true
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdCSVInfer(_ cells: [String?], _ o: CSVReadingOptions) -> CSVType {
    let present = cells.compactMap { $0 }
    if present.isEmpty { return .string }
    let fp: CSVType = o.floatingPointType == .float ? .float : .double
    for t in [CSVType.integer, .boolean, fp, .date] where present.allSatisfy({ _tdCSVCanParse($0, t, o) }) {
        return t
    }
    return .string
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdCSVColumn(_ name: String, _ index: Int, _ cells: [String?], _ rows: [Int], _ t: CSVType,
                           _ o: CSVReadingOptions) throws -> AnyColumn {
    func fail(_ k: Int, _ s: String) -> CSVReadingError {
        .failedToParse(row: rows[k], column: index, type: t, cellContents: Data(s.utf8))
    }
    switch t {
    case .integer:
        var c = Column<Int>(name: name, capacity: cells.count)
        for (k, s) in cells.enumerated() {
            guard let s = s else { c.append(nil as Int?); continue }
            guard let v = Int(s) else { throw fail(k, s) }
            c.append(v)
        }
        return c.eraseToAnyColumn()
    case .boolean:
        var c = Column<Bool>(name: name, capacity: cells.count)
        for (k, s) in cells.enumerated() {
            guard let s = s else { c.append(nil as Bool?); continue }
            if o.trueEncodings.contains(s) { c.append(true) } else if o.falseEncodings.contains(s) { c.append(false) } else { throw fail(k, s) }
        }
        return c.eraseToAnyColumn()
    case .float:
        var c = Column<Float>(name: name, capacity: cells.count)
        for (k, s) in cells.enumerated() {
            guard let s = s else { c.append(nil as Float?); continue }
            guard let v = Float(s) else { throw fail(k, s) }
            c.append(v)
        }
        return c.eraseToAnyColumn()
    case .double:
        var c = Column<Double>(name: name, capacity: cells.count)
        for (k, s) in cells.enumerated() {
            guard let s = s else { c.append(nil as Double?); continue }
            guard let v = Double(s) else { throw fail(k, s) }
            c.append(v)
        }
        return c.eraseToAnyColumn()
    case .date:
        var c = Column<Date>(name: name, capacity: cells.count)
        for (k, s) in cells.enumerated() {
            guard let s = s else { c.append(nil as Date?); continue }
            guard let v = _tdParseDate(s, o.dateParsers) else { throw fail(k, s) }
            c.append(v)
        }
        return c.eraseToAnyColumn()
    case .string:
        return Column<String>(name: name, contents: cells).eraseToAnyColumn()
    case .data:
        return Column<Data>(name: name, contents: cells.map { $0.map { Data($0.utf8) } }).eraseToAnyColumn()
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdReadCSV(_ data: Data, columns: [String]?, rows: Range<Int>?, types: [String: CSVType],
                         options o: CSVReadingOptions) throws -> DataFrame {
    var bytes = data
    if bytes.starts(with: [0xEF, 0xBB, 0xBF]) { bytes = bytes.dropFirst(3) }
    guard let text = String(data: bytes, encoding: .utf8) else {
        throw CSVReadingError.unsupportedEncoding("the data isn't valid UTF-8")
    }
    var recs = try _tdCSVRecords(text, o)
    if o.ignoresEmptyLines {
        recs = recs.filter { !($0.fields.count == 1 && $0.fields[0].isEmpty && !$0.quoted[0]) }
    }
    var names: [String]
    if o.hasHeaderRow {
        guard !recs.isEmpty else { return DataFrame() }
        names = recs.removeFirst().fields
    } else {
        let n = recs.first?.fields.count ?? 0
        names = (0..<n).map { "Column \($0)" }
    }
    for r in recs where r.fields.count != names.count {
        throw CSVReadingError.wrongNumberOfColumns(row: r.line, columns: r.fields.count, expected: names.count)
    }
    if let rr = rows {
        if rr.upperBound > recs.count { throw CSVReadingError.outOfBounds(requested: rr.upperBound, actual: recs.count) }
        recs = Array(recs[rr])
    }
    var wanted: [Int] = []
    if let cs = columns {
        for n in cs {
            guard let i = names.firstIndex(of: n) else { throw CSVReadingError.missingColumn(columnName: n) }
            wanted.append(i)
        }
    } else {
        wanted = Array(0..<names.count)
    }
    for n in types.keys where !names.contains(n) { throw CSVReadingError.missingColumn(columnName: n) }
    let lines = recs.map { $0.line }
    var out = DataFrame()
    for j in wanted {
        var cells: [String?] = []
        cells.reserveCapacity(recs.count)
        for r in recs {
            let s = r.fields[j]
            cells.append(!r.quoted[j] && o.nilEncodings.contains(s) ? nil : s)
        }
        let t = types[names[j]] ?? _tdCSVInfer(cells, o)
        out.append(column: try _tdCSVColumn(names[j], j, cells, lines, t, o))
    }
    return out
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdCSVTypeFor(_ t: any Any.Type) -> CSVType? {
    if t == Int.self { return .integer }
    if t == Bool.self { return .boolean }
    if t == Float.self { return .float }
    if t == Double.self { return .double }
    if t == Date.self { return .date }
    if t == String.self { return .string }
    if t == Data.self { return .data }
    return nil
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    public init(contentsOfCSVFile url: URL, columns: [String]? = nil, rows: Range<Int>? = nil, types: [String: CSVType] = [:],
                options: CSVReadingOptions = .init()) throws {
        let data = try Data(contentsOf: url)
        self = try _tdReadCSV(data, columns: columns, rows: rows, types: types, options: options)
    }

    public init(csvData data: Data, columns: [String]? = nil, rows: Range<Int>? = nil, types: [String: CSVType] = [:],
                options: CSVReadingOptions = .init()) throws {
        self = try _tdReadCSV(data, columns: columns, rows: rows, types: types, options: options)
    }

    @available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
    public init<each T>(contentsOfCSVFile url: URL, columns: repeat ColumnID<each T>, rows: Range<Int>? = nil,
                        options: CSVReadingOptions = .init()) throws {
        let data = try Data(contentsOf: url)
        try self.init(csvData: data, columns: repeat each columns, rows: rows, options: options)
    }

    @available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
    public init<each T>(csvData data: Data, columns: repeat ColumnID<each T>, rows: Range<Int>? = nil,
                        options: CSVReadingOptions = .init()) throws {
        var specs: [(String, any Any.Type)] = []
        repeat specs.append(((each columns).name, (each T).self))
        var types: [String: CSVType] = [:]
        for (k, s) in specs.enumerated() {
            guard let t = _tdCSVTypeFor(s.1) else {
                throw CSVReadingError.unsupportedColumnType(columnIndex: k, columnName: s.0, type: String(describing: s.1))
            }
            types[s.0] = t
        }
        self = try _tdReadCSV(data, columns: specs.map { $0.0 }, rows: rows, types: types, options: options)
    }
}

// MARK: - escrita

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdCSVQuote(_ s: String, _ delim: Character) -> String {
    if s.contains(delim) || s.contains("\"") || s.contains("\n") || s.contains("\r") {
        return "\"" + s.replacingOccurrences(of: "\"", with: "\"\"") + "\""
    }
    return s
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrameProtocol {
    public func writeCSV(to url: URL, options: CSVWritingOptions = .init()) throws {
        try csvRepresentation(options: options).write(to: url)
    }

    public func csvRepresentation(options: CSVWritingOptions = .init()) throws -> Data {
        let b = base
        let d = options.delimiter
        var out = ""
        if options.includesHeader {
            out += b._columns.map { _tdCSVQuote($0.name, d) }.joined(separator: String(d)) + options.newline
        }
        for i in _tdRowIndices {
            var cells: [String] = []
            for c in b._columns {
                let s: String
                switch _tdFlatten(c[i]) {
                case nil: s = options.nilEncoding
                case let v as Bool: s = v ? options.trueEncoding : options.falseEncoding
                case let v as Date: s = options._formatDate(v)
                case let v as String: s = v
                case let v as Data:
                    guard let t = String(data: v, encoding: .utf8) else {
                        throw CSVWritingError.badEncoding(row: i, column: c.name, v)
                    }
                    s = t
                case let v?: s = "\(v)"
                }
                cells.append(_tdCSVQuote(s, d))
            }
            out += cells.joined(separator: String(d)) + options.newline
        }
        return Data(out.utf8)
    }
}

// MARK: - SFrame

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    /// O mOS reconhece o diretório SFrame (o dir_archive.ini) mas não decodifica os segmentos binários: sem o
    /// arquivo o erro é missingArchive, como no macOS; com ele, unsupportedArchive.
    public init(contentsOfSFrameDirectory url: URL, columns: [String]? = nil, rows: Range<Int>? = nil) throws {
        let ini = url.appendingPathComponent("dir_archive.ini")
        guard FileManager.default.fileExists(atPath: ini.path) else { throw SFrameReadingError.missingArchive }
        guard let text = try? String(contentsOf: ini, encoding: .utf8), text.contains("[archive]") else {
            throw SFrameReadingError.badArchive("dir_archive.ini without an [archive] section")
        }
        throw SFrameReadingError.unsupportedArchive("SFrame segment decoding isn't available")
    }
}
