// mOS — overlay Swift do TabularData: os protocolos públicos, os enums, os erros, as opções de leitura/escrita, o
// ColumnID, os resumos (CategoricalSummary, NumericSummary, AnyCategoricalSummary), o ShapedData e os auxiliares
// internos que o resto do módulo usa (navegação por faixas de índices, valores dinâmicos, comparação e hash de Any).
// Assinaturas do TabularData.swiftinterface do SDK; o código é do mOS.
import Foundation
import Combine

// MARK: - protocolos

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public protocol ColumnProtocol<Element>: BidirectionalCollection {
    var name: String { get set }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public protocol OptionalColumnProtocol<WrappedElement>: ColumnProtocol {
    associatedtype WrappedElement where Self.Element == Self.WrappedElement?
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public protocol AnyColumnProtocol {
    var name: String { get set }
    var count: Int { get }
    var wrappedElementType: any Any.Type { get }
    subscript(position: Int) -> Any? { get }
    subscript(range: Range<Int>) -> AnyColumnSlice { get }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public protocol AnyColumnPrototype {
    var name: String { get set }
    func makeColumn(capacity: Int) -> AnyColumn
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public protocol DataFrameProtocol {
    associatedtype ColumnType: AnyColumnProtocol
    var base: DataFrame { get }
    var rows: DataFrame.Rows { get set }
    var columns: [Self.ColumnType] { get }
    var shape: (rows: Int, columns: Int) { get }
    subscript(range: Range<Int>) -> DataFrame.Slice { get set }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public protocol GroupSummaries: CustomStringConvertible {
    subscript(keys: Any?...) -> DataFrame? { get }
    var description: String { get }
    func description(options: FormattingOptions) -> String
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public protocol RowGroupingProtocol: CustomStringConvertible {
    var count: Int { get }
    func ungrouped() -> DataFrame
    func counts(order: Order?) -> DataFrame
    func aggregated<Element, Result>(on columnNames: [String], naming: (String) -> String,
                                     transform: (DiscontiguousColumnSlice<Element>) throws -> Result?) rethrows -> DataFrame
    @available(macOS 12.3, iOS 15.4, tvOS 15.4, watchOS 8.5, *)
    func filter(_ isIncluded: (DataFrame.Slice) throws -> Bool) rethrows -> Self
    func mapGroups(_ transform: (DataFrame.Slice) throws -> DataFrame) rethrows -> Self
    func randomSplit(by proportion: Double, seed: Int?) -> (Self, Self)
    func summary() -> any GroupSummaries
    func summary(of columnNames: [String]) -> any GroupSummaries
    subscript(keys: Any?...) -> DataFrame.Slice? { get }
}

// MARK: - enums simples

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public enum JSONType: Sendable {
    case integer
    case boolean
    case double
    case date
    case string
    case array
    case object
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public enum CSVType: Sendable {
    case integer
    case boolean
    case float
    case double
    case date
    case string
    case data
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public enum Order: Sendable {
    case ascending
    case descending

    /// true quando lhs vem antes de rhs nesta ordem
    public func areOrdered<T>(_ lhs: T, _ rhs: T) -> Bool where T: Comparable {
        switch self {
        case .ascending: return lhs < rhs
        case .descending: return lhs > rhs
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public enum JoinKind: Sendable {
    case inner
    case left
    case right
    case full
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension JSONType: Equatable {}
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension JSONType: Hashable {}
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Order: Equatable {}
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Order: Hashable {}
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension CSVType: Equatable {}
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension CSVType: Hashable {}
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension JoinKind: Equatable {}
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension JoinKind: Hashable {}

// MARK: - ColumnID

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct ColumnID<T>: Sendable {
    public var name: String

    @available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
    public var type: any Any.Type { T.self }

    public init(_ name: String, _ type: T.Type) {
        self.name = name
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ColumnID: CustomStringConvertible {
    public var description: String { "\(name) <\(_tdTypeName(T.self))>" }
}

// MARK: - erros

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public enum CSVReadingError: Error {
    case badEncoding(row: Int, column: Int, cellContents: Data)
    case unsupportedEncoding(String)
    case misplacedQuote(row: Int, column: Int)
    case wrongNumberOfColumns(row: Int, columns: Int, expected: Int)
    case failedToParse(row: Int, column: Int, type: CSVType, cellContents: Data)
    case missingColumn(columnName: String)
    @available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
    case outOfBounds(requested: Int, actual: Int)
    @available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
    case unsupportedColumnType(columnIndex: Int, columnName: String, type: String)

    /// a linha do erro (-1 quando o erro não é de uma linha)
    public var row: Int {
        switch self {
        case .badEncoding(let r, _, _): return r
        case .misplacedQuote(let r, _): return r
        case .wrongNumberOfColumns(let r, _, _): return r
        case .failedToParse(let r, _, _, _): return r
        default: return -1
        }
    }

    public var column: Int? {
        switch self {
        case .badEncoding(_, let c, _): return c
        case .misplacedQuote(_, let c): return c
        case .failedToParse(_, let c, _, _): return c
        case .unsupportedColumnType(let c, _, _): return c
        default: return nil
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension CSVReadingError: CustomStringConvertible {
    public var description: String {
        switch self {
        case .badEncoding(let r, let c, _):
            return "Bad encoding in row \(r), column \(c)."
        case .unsupportedEncoding(let e):
            return "Unsupported encoding: \(e)."
        case .misplacedQuote(let r, let c):
            return "Misplaced quote in row \(r), column \(c)."
        case .wrongNumberOfColumns(let r, let n, let e):
            return "Row \(r) has \(n) columns, expected \(e)."
        case .failedToParse(let r, let c, let t, let d):
            return "Failed to parse \"\(String(decoding: d, as: UTF8.self))\" as \(t) in row \(r), column \(c)."
        case .missingColumn(let n):
            return "Missing column \"\(n)\"."
        case .outOfBounds(let req, let act):
            return "Requested row \(req) is out of bounds; the file has \(act) rows."
        case .unsupportedColumnType(let i, let n, let t):
            return "Unsupported type \(t) for column \"\(n)\" at index \(i)."
        }
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension CSVReadingError: LocalizedError {
    public var errorDescription: String? { description }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public enum CSVWritingError: Error {
    case badEncoding(row: Int, column: String, Data)

    public var row: Int {
        switch self {
        case .badEncoding(let r, _, _): return r
        }
    }

    public var column: String? {
        switch self {
        case .badEncoding(_, let c, _): return c
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension CSVWritingError: CustomStringConvertible {
    public var description: String {
        switch self {
        case .badEncoding(let r, let c, _): return "Bad encoding in row \(r), column \"\(c)\"."
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public enum JSONReadingError: Error {
    case unsupportedStructure
    case wrongType(row: Int, column: String, expectedType: JSONType, value: any Sendable)
    case incompatibleValues(column: String)
    case failedToParse(row: Int, column: String, type: JSONType, contents: String)
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension JSONReadingError: CustomStringConvertible {
    public var description: String {
        switch self {
        case .unsupportedStructure:
            return "Unsupported JSON structure: expected an array of objects or an object of arrays."
        case .wrongType(let r, let c, let t, let v):
            return "Value \(v) in row \(r), column \"\(c)\" is not of type \(t)."
        case .incompatibleValues(let c):
            return "Column \"\(c)\" has incompatible values."
        case .failedToParse(let r, let c, let t, let s):
            return "Failed to parse \"\(s)\" as \(t) in row \(r), column \"\(c)\"."
        }
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension JSONReadingError: LocalizedError {
    public var errorDescription: String? { description }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public enum SFrameReadingError: Error {
    case missingArchive
    case badArchive(String)
    case unsupportedArchive(String)
    case unsupportedType(Int)
    case unsupportedLayout(String)
    case badEncoding(String)
    case missingColumn(String)
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension SFrameReadingError: CustomStringConvertible {
    public var description: String {
        switch self {
        case .missingArchive: return "The directory doesn't contain an SFrame archive (dir_archive.ini)."
        case .badArchive(let s): return "Bad SFrame archive: \(s)."
        case .unsupportedArchive(let s): return "Unsupported SFrame archive: \(s)."
        case .unsupportedType(let t): return "Unsupported SFrame column type \(t)."
        case .unsupportedLayout(let s): return "Unsupported SFrame layout: \(s)."
        case .badEncoding(let s): return "Bad SFrame encoding: \(s)."
        case .missingColumn(let s): return "Missing column \"\(s)\"."
        }
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension SFrameReadingError: LocalizedError {
    public var errorDescription: String? { description }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct ColumnDecodingError: Error, LocalizedError, CustomDebugStringConvertible {
    public var columnName: String
    public var rowIndex: Int
    public var decodingError: DecodingError

    public init(columnName: String, rowIndex: Int, decodingError: DecodingError) {
        self.columnName = columnName
        self.rowIndex = rowIndex
        self.decodingError = decodingError
    }

    public var debugDescription: String {
        "Failed to decode the element in row \(rowIndex) of column \"\(columnName)\": \(decodingError)"
    }

    public var errorDescription: String? { debugDescription }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct ColumnEncodingError: Error, LocalizedError, CustomDebugStringConvertible {
    public var columnName: String
    public var rowIndex: Int
    public var encodingError: EncodingError

    public init(columnName: String, rowIndex: Int, encodingError: EncodingError) {
        self.columnName = columnName
        self.rowIndex = rowIndex
        self.encodingError = encodingError
    }

    public var debugDescription: String {
        "Failed to encode the element in row \(rowIndex) of column \"\(columnName)\": \(encodingError)"
    }

    public var errorDescription: String? { debugDescription }
}

// MARK: - opções

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct CSVReadingOptions {
    public var hasHeaderRow: Bool
    public var nilEncodings: Set<String>
    public var trueEncodings: Set<String>
    public var falseEncodings: Set<String>
    public var floatingPointType: CSVType
    public var dateParsers: [(String) -> Date?]
    public var ignoresEmptyLines: Bool
    public var usesQuoting: Bool
    public var usesEscaping: Bool
    internal var _delimiter: Character
    internal var _escapeCharacter: Character

    public var delimiter: Character { _delimiter }
    public var escapeCharacter: Character { _escapeCharacter }

    public init(hasHeaderRow: Bool = true,
                nilEncodings: Set<String> = ["", "#N/A", "#N/A N/A", "#NA", "N/A", "NA", "NULL", "n/a", "nil", "null"],
                trueEncodings: Set<String> = ["1", "True", "TRUE", "true"],
                falseEncodings: Set<String> = ["0", "False", "FALSE", "false"],
                floatingPointType: CSVType = .double, ignoresEmptyLines: Bool = true, usesQuoting: Bool = true,
                usesEscaping: Bool = false, delimiter: Character = Character(","),
                escapeCharacter: Character = Character("\\")) {
        self.hasHeaderRow = hasHeaderRow
        self.nilEncodings = nilEncodings
        self.trueEncodings = trueEncodings
        self.falseEncodings = falseEncodings
        self.floatingPointType = floatingPointType
        self.dateParsers = []
        self.ignoresEmptyLines = ignoresEmptyLines
        self.usesQuoting = usesQuoting
        self.usesEscaping = usesEscaping
        self._delimiter = delimiter
        self._escapeCharacter = escapeCharacter
    }

    public mutating func addDateParseStrategy<T>(_ strategy: T)
        where T: ParseStrategy, T.ParseInput == String, T.ParseOutput == Date {
        dateParsers.append({ try? strategy.parse($0) })
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct CSVWritingOptions {
    public var includesHeader: Bool
    @available(*, deprecated, message: "Use dateFormatter instead.")
    public var dateFormat: String?
    internal var _dateFormatter: ((Date) -> String)?

    @available(macOS 12.3, iOS 15.4, tvOS 15.4, watchOS 8.5, *)
    public var dateFormatter: (Date) -> String {
        get { _dateFormatter ?? _tdISO8601 }
        set { _dateFormatter = newValue }
    }

    public var nilEncoding: String
    public var trueEncoding: String
    public var falseEncoding: String
    public var newline: String
    public var delimiter: Character

    @_alwaysEmitIntoClient public init() {
        self.init(includesHeader: true, dateFormat: nil, nilEncoding: "", trueEncoding: "true",
                  falseEncoding: "false", newline: "\n", delimiter: ",")
    }

    @available(*, deprecated, message: "Use dateFormatter instead or dateFormat.")
    public init(includesHeader: Bool = true, dateFormat: String?, nilEncoding: String = "", trueEncoding: String = "true",
                falseEncoding: String = "false", newline: String = "\n", delimiter: Character = ",") {
        self.includesHeader = includesHeader
        self.dateFormat = dateFormat
        self._dateFormatter = nil
        self.nilEncoding = nilEncoding
        self.trueEncoding = trueEncoding
        self.falseEncoding = falseEncoding
        self.newline = newline
        self.delimiter = delimiter
    }

    @_alwaysEmitIntoClient public init(includesHeader: Bool = true, nilEncoding: String = "", trueEncoding: String = "true",
                                       falseEncoding: String = "false", newline: String = "\n",
                                       delimiter: Character = ",") {
        self.init()
        self.includesHeader = includesHeader
        self.nilEncoding = nilEncoding
        self.trueEncoding = trueEncoding
        self.falseEncoding = falseEncoding
        self.delimiter = delimiter
    }

    /// o formatador efetivo: o dateFormatter, senão o dateFormat obsoleto (padrões yyyy, MM, dd, HH, mm, ss, SSS,
    /// em UTC), senão ISO 8601
    internal func _formatDate(_ d: Date) -> String {
        if let f = _dateFormatter { return f(d) }
        if let p = dateFormat { return _tdFormatDate(d, pattern: p) }
        return _tdISO8601(d)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct JSONReadingOptions {
    public var dateParsers: [(String) -> Date?]

    public init() {
        dateParsers = []
    }

    public mutating func addDateParseStrategy<T>(_ strategy: T)
        where T: ParseStrategy, T.ParseInput == String, T.ParseOutput == Date {
        dateParsers.append({ try? strategy.parse($0) })
    }
}

@available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
public struct JSONWritingOptions {
    public var sortKeys: Bool
    public var prettyPrint: Bool
    public var dateFormatter: (Date) -> String

    public init() {
        sortKeys = false
        prettyPrint = false
        dateFormatter = _tdISO8601
    }
}

/// Opções de descrição (description(options:)). O floatingPointFormatStyle e o dateFormatStyle do SDK ficam de fora:
/// os tipos FloatingPointFormatStyle e Date.FormatStyle são do FoundationInternationalization, que o Foundation do mOS
/// não tem; os números de ponto flutuante saem na forma mais curta do Swift e as datas em ISO 8601.
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct FormattingOptions: Sendable {
    public var maximumLineWidth: Int
    public var maximumCellWidth: Int
    public var maximumRowCount: Int
    public var includesColumnTypes: Bool
    @available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
    public var includesRowIndices: Bool {
        get { _includesRowIndices }
        set { _includesRowIndices = newValue }
    }
    @available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
    public var includesRowAndColumnCounts: Bool {
        get { _includesCounts }
        set { _includesCounts = newValue }
    }
    internal var _includesRowIndices: Bool = true
    internal var _includesCounts: Bool = true
    internal var _locale: Locale

    @available(macOS 12.3, iOS 15.4, tvOS 15.4, watchOS 8.5, *)
    public var integerFormatStyle: IntegerFormatStyle<Int> {
        get { IntegerFormatStyle<Int>(locale: _locale) }
        set { _locale = newValue.locale }
    }

    @available(macOS 12.3, iOS 15.4, tvOS 15.4, watchOS 8.5, *)
    public var locale: Locale {
        get { _locale }
        set { _locale = newValue }
    }

    public init() {
        maximumLineWidth = 80
        maximumCellWidth = 15
        maximumRowCount = 20
        includesColumnTypes = true
        _locale = Locale.current
    }

    @available(macOS 12.3, iOS 15.4, tvOS 15.4, watchOS 8.5, *)
    public init(locale: Locale) {
        self.init()
        _locale = locale
    }

    public init(maximumLineWidth: Int, maximumCellWidth: Int = 50, maximumRowCount: Int = 20,
                includesColumnTypes: Bool = true) {
        self.init()
        self.maximumLineWidth = maximumLineWidth
        self.maximumCellWidth = maximumCellWidth
        self.maximumRowCount = maximumRowCount
        self.includesColumnTypes = includesColumnTypes
    }
}

// MARK: - SummaryColumnIDs

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public enum SummaryColumnIDs: Sendable {
    public static let columnName = ColumnID("Column Name", String.self)
    public static let mean = ColumnID("mean", Double.self)
    public static let standardDeviation = ColumnID("std", Double.self)
    public static let minimum = ColumnID("min", Double.self)
    public static let maximum = ColumnID("max", Double.self)
    public static let median = ColumnID("median", Double.self)
    public static let firstQuartile = ColumnID("Q1", Double.self)
    public static let thirdQuartile = ColumnID("Q3", Double.self)
    public static let mode = ColumnID("mode", [Any].self)
    public static let uniqueCount = ColumnID("unique", Int.self)
    public static let noneCount = ColumnID("none", Int.self)
    public static let someCount = ColumnID("some", Int.self)
}

// MARK: - resumos

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct CategoricalSummary<Element>: Hashable, CustomDebugStringConvertible where Element: Hashable {
    public var someCount: Int
    public var noneCount: Int
    public var totalCount: Int { someCount + noneCount }
    public var uniqueCount: Int
    public var mode: [Element]

    public init() {
        someCount = 0
        noneCount = 0
        uniqueCount = 0
        mode = []
    }

    public init(someCount: Int, noneCount: Int, uniqueCount: Int, mode: [Element]) {
        self.someCount = someCount
        self.noneCount = noneCount
        self.uniqueCount = uniqueCount
        self.mode = mode
    }

    public var debugDescription: String {
        "CategoricalSummary(someCount: \(someCount), noneCount: \(noneCount), uniqueCount: \(uniqueCount), mode: \(mode))"
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension CategoricalSummary: Sendable where Element: Sendable {}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct NumericSummary<Element>: Hashable, CustomDebugStringConvertible where Element: BinaryFloatingPoint {
    public var someCount: Int
    public var noneCount: Int
    public var totalCount: Int { someCount + noneCount }
    public var median: Element
    public var firstQuartile: Element
    public var thirdQuartile: Element
    public var mean: Element
    public var standardDeviation: Element
    public var min: Element
    public var max: Element

    public init() {
        someCount = 0
        noneCount = 0
        median = .nan
        firstQuartile = .nan
        thirdQuartile = .nan
        mean = .nan
        standardDeviation = .nan
        min = .nan
        max = .nan
    }

    public init(someCount: Int, noneCount: Int, mean: Element, standardDeviation: Element, min: Element, max: Element,
                median: Element, firstQuartile: Element, thirdQuartile: Element) {
        self.someCount = someCount
        self.noneCount = noneCount
        self.mean = mean
        self.standardDeviation = standardDeviation
        self.min = min
        self.max = max
        self.median = median
        self.firstQuartile = firstQuartile
        self.thirdQuartile = thirdQuartile
    }

    public var debugDescription: String {
        "NumericSummary(someCount: \(someCount), noneCount: \(noneCount), mean: \(mean), " +
            "standardDeviation: \(standardDeviation), min: \(min), max: \(max), median: \(median), " +
            "firstQuartile: \(firstQuartile), thirdQuartile: \(thirdQuartile))"
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension NumericSummary: Sendable where Element: Sendable {}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct AnyCategoricalSummary: Equatable {
    public var someCount: Int
    public var noneCount: Int
    public var totalCount: Int { someCount + noneCount }
    public var uniqueCount: Int
    public var mode: [Any]
    public var modeType: any Any.Type

    public init<T>(_ summary: CategoricalSummary<T>) where T: Hashable {
        someCount = summary.someCount
        noneCount = summary.noneCount
        uniqueCount = summary.uniqueCount
        mode = summary.mode.map { $0 as Any }
        modeType = T.self
    }

    public init(_ summary: CategoricalSummary<AnyHashable>) {
        someCount = summary.someCount
        noneCount = summary.noneCount
        uniqueCount = summary.uniqueCount
        mode = summary.mode.map { $0.base }
        modeType = summary.mode.first.map { type(of: $0.base) } ?? AnyHashable.self
    }

    internal init(someCount: Int, noneCount: Int, uniqueCount: Int, mode: [Any], modeType: any Any.Type) {
        self.someCount = someCount
        self.noneCount = noneCount
        self.uniqueCount = uniqueCount
        self.mode = mode
        self.modeType = modeType
    }

    public static func == (lhs: AnyCategoricalSummary, rhs: AnyCategoricalSummary) -> Bool {
        guard lhs.someCount == rhs.someCount, lhs.noneCount == rhs.noneCount, lhs.uniqueCount == rhs.uniqueCount,
              lhs.modeType == rhs.modeType, lhs.mode.count == rhs.mode.count else { return false }
        for i in 0..<lhs.mode.count where !_tdEqual(lhs.mode[i], rhs.mode[i]) { return false }
        return true
    }
}

// MARK: - ShapedData

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public struct ShapedData<Element> {
    public let shape: [Int]
    public let strides: [Int]
    public let contents: [Element]

    public init(shape: [Int], strides: [Int], contents: [Element]) {
        precondition(shape.count == strides.count, "ShapedData: shape e strides com tamanhos diferentes")
        self.shape = shape
        self.strides = strides
        self.contents = contents
    }

    /// elemento nos índices (um por dimensão): deslocamento = soma de índice × stride
    public subscript(indices: Int...) -> Element {
        precondition(indices.count == shape.count, "ShapedData: número de índices diferente do número de dimensões")
        var off = 0
        for k in 0..<indices.count {
            precondition(indices[k] >= 0 && indices[k] < shape[k], "ShapedData: índice fora da dimensão")
            off += indices[k] * strides[k]
        }
        return contents[off]
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ShapedData: Equatable where Element: Equatable {}
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ShapedData: Hashable where Element: Hashable {}
@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ShapedData: Sendable where Element: Sendable {}

// MARK: - auxiliares internos

/// nome curto de um tipo para descrições ("Int", "String", "Optional<Int>"...)
internal func _tdTypeName(_ t: any Any.Type) -> String {
    String(describing: t)
}

/// ISO 8601 em UTC, a codificação padrão de datas na escrita
internal func _tdISO8601(_ d: Date) -> String {
    Date.ISO8601FormatStyle().format(d)
}

/// lê ISO 8601 (com ou sem frações de segundo; só a data também)
internal func _tdParseISO8601(_ s: String) -> Date? {
    if let d = try? Date.ISO8601FormatStyle().parse(s) { return d }
    if let d = try? Date.ISO8601FormatStyle(includingFractionalSeconds: true).parse(s) { return d }
    // só a data (aaaa-mm-dd), meia-noite em UTC
    let u = Array(s.utf8)
    if u.count == 10 && u[4] == 0x2D && u[7] == 0x2D,
       let y = Int(String(decoding: u[0..<4], as: UTF8.self)),
       let m = Int(String(decoding: u[5..<7], as: UTF8.self)),
       let d = Int(String(decoding: u[8..<10], as: UTF8.self)),
       (1...12).contains(m), (1...31).contains(d) {
        var cal = Calendar(identifier: .gregorian)
        cal.timeZone = TimeZone(secondsFromGMT: 0)!
        return cal.date(from: DateComponents(year: y, month: m, day: d))
    }
    return nil
}

/// formata com um padrão no estilo do DateFormatter (yyyy MM dd HH mm ss SSS), em UTC (o dateFormat obsoleto)
internal func _tdFormatDate(_ d: Date, pattern: String) -> String {
    var cal = Calendar(identifier: .gregorian)
    cal.timeZone = TimeZone(secondsFromGMT: 0)!
    let c = cal.dateComponents([.year, .month, .day, .hour, .minute, .second, .nanosecond], from: d)
    func pad(_ v: Int, _ n: Int) -> String {
        let s = String(v)
        return s.count >= n ? s : String(repeating: "0", count: n - s.count) + s
    }
    var out = ""
    let chars = Array(pattern)
    var i = 0
    while i < chars.count {
        let ch = chars[i]
        var n = 1
        while i + n < chars.count && chars[i + n] == ch { n += 1 }
        switch ch {
        case "y": out += n == 2 ? pad((c.year ?? 0) % 100, 2) : pad(c.year ?? 0, n)
        case "M": out += pad(c.month ?? 0, n)
        case "d": out += pad(c.day ?? 0, n)
        case "H": out += pad(c.hour ?? 0, n)
        case "m": out += pad(c.minute ?? 0, n)
        case "s": out += pad(c.second ?? 0, n)
        case "S":
            let frac = (c.nanosecond ?? 0) / 1_000_000
            out += String(pad(frac, 3).prefix(n))
        default: out += String(repeating: String(ch), count: n)
        }
        i += n
    }
    return out
}

/// número como Double, para os tipos numéricos do Swift (nil para o resto)
internal func _tdDoubleFromInt<I: BinaryInteger>(_ v: I) -> Double { Double(v) }
internal func _tdDoubleFromFloat<F: BinaryFloatingPoint>(_ v: F) -> Double { Double(v) }
internal func _tdDouble(_ v: Any) -> Double? {
    if let d = v as? Double { return d }
    if let i = v as? Int { return Double(i) }
    if let f = v as? Float { return Double(f) }
    if let i = v as? any BinaryInteger { return _tdDoubleFromInt(i) }
    if let f = v as? any BinaryFloatingPoint { return _tdDoubleFromFloat(f) }
    return nil
}

/// o tipo é numérico (inteiro ou ponto flutuante)?
internal func _tdIsNumericType(_ t: any Any.Type) -> Bool {
    t is any BinaryInteger.Type || t is any BinaryFloatingPoint.Type
}

/// valor como AnyHashable: o próprio, se é Hashable; senão a descrição (para agrupar e comparar Any)
internal func _tdHashable(_ v: Any) -> AnyHashable {
    if let h = v as? AnyHashable { return h }
    return AnyHashable(String(reflecting: v))
}

internal func _tdHashableOpt(_ v: Any?) -> AnyHashable? {
    guard let v = v else { return nil }
    return _tdHashable(v)
}

/// igualdade de dois Any (pelo Hashable quando há; senão pela descrição)
internal func _tdEqual(_ a: Any?, _ b: Any?) -> Bool {
    switch (a, b) {
    case (nil, nil): return true
    case (nil, _), (_, nil): return false
    case let (x?, y?): return _tdHashable(x) == _tdHashable(y)
    }
}

internal func _tdLessOpened<C: Comparable>(_ a: C, _ b: Any) -> Bool? {
    guard let cb = b as? C else { return nil }
    return a < cb
}

/// a < b para dois Any do mesmo tipo Comparable (nil quando não dá para comparar)
internal func _tdLess(_ a: Any, _ b: Any) -> Bool? {
    guard let ca = a as? any Comparable else { return nil }
    return _tdLessOpened(ca, b)
}

/// ordem de dois Optional<Any> numa ordenação: nil vem antes de qualquer valor na ordem crescente
internal func _tdOrdered(_ a: Any?, _ b: Any?, _ order: Order) -> Bool {
    switch (a, b) {
    case (nil, nil): return false
    case (nil, _): return order == .ascending
    case (_, nil): return order == .descending
    case let (x?, y?):
        if order == .ascending { return _tdLess(x, y) ?? (String(describing: x) < String(describing: y)) }
        return _tdLess(y, x) ?? (String(describing: y) < String(describing: x))
    }
}

/// faixas normalizadas: sem faixas vazias, em ordem e sem sobreposição (as que encostam viram uma só)
internal func _tdNormalize(_ ranges: [Range<Int>]) -> [Range<Int>] {
    let r = ranges.filter { !$0.isEmpty }.sorted { $0.lowerBound < $1.lowerBound }
    var out: [Range<Int>] = []
    out.reserveCapacity(r.count)
    for x in r {
        if let last = out.last, x.lowerBound <= last.upperBound {
            out[out.count - 1] = last.lowerBound..<Swift.max(last.upperBound, x.upperBound)
        } else {
            out.append(x)
        }
    }
    return out
}

/// faixas a partir de índices crescentes (agrupa os consecutivos)
internal func _tdRanges(fromSorted indices: [Int]) -> [Range<Int>] {
    var out: [Range<Int>] = []
    var i = 0
    while i < indices.count {
        let start = indices[i]
        var end = start + 1
        i += 1
        while i < indices.count && indices[i] == end {
            end += 1
            i += 1
        }
        out.append(start..<end)
    }
    return out
}

/// interseção das faixas com uma faixa
internal func _tdClamp(_ ranges: [Range<Int>], to bounds: Range<Int>) -> [Range<Int>] {
    var out: [Range<Int>] = []
    for r in ranges {
        let lo = Swift.max(r.lowerBound, bounds.lowerBound)
        let hi = Swift.min(r.upperBound, bounds.upperBound)
        if lo < hi { out.append(lo..<hi) }
    }
    return out
}

internal func _tdCount(_ ranges: [Range<Int>]) -> Int {
    var n = 0
    for r in ranges { n += r.count }
    return n
}

/// a faixa que contém o índice (busca binária; nil fora das faixas)
internal func _tdRangeIndex(_ ranges: [Range<Int>], containing i: Int) -> Int? {
    var lo = 0
    var hi = ranges.count - 1
    while lo <= hi {
        let mid = (lo + hi) / 2
        let r = ranges[mid]
        if i < r.lowerBound { hi = mid - 1 } else if i >= r.upperBound { lo = mid + 1 } else { return mid }
    }
    return nil
}

internal func _tdStart(_ ranges: [Range<Int>]) -> Int { ranges.first?.lowerBound ?? 0 }
internal func _tdEnd(_ ranges: [Range<Int>]) -> Int { ranges.last?.upperBound ?? 0 }

internal func _tdIndex(after i: Int, in ranges: [Range<Int>]) -> Int {
    guard let k = _tdRangeIndex(ranges, containing: i) else {
        preconditionFailure("TabularData: índice \(i) fora da fatia")
    }
    if i + 1 < ranges[k].upperBound { return i + 1 }
    if k + 1 < ranges.count { return ranges[k + 1].lowerBound }
    return ranges[k].upperBound
}

internal func _tdIndex(before i: Int, in ranges: [Range<Int>]) -> Int {
    precondition(!ranges.isEmpty, "TabularData: fatia vazia")
    if i == _tdEnd(ranges) { return i - 1 }
    guard let k = _tdRangeIndex(ranges, containing: i) else {
        preconditionFailure("TabularData: índice \(i) fora da fatia")
    }
    if i > ranges[k].lowerBound { return i - 1 }
    precondition(k > 0, "TabularData: não há índice antes do início")
    return ranges[k - 1].upperBound - 1
}

/// todos os índices das faixas, em ordem
internal func _tdIndices(_ ranges: [Range<Int>]) -> [Int] {
    var out: [Int] = []
    out.reserveCapacity(_tdCount(ranges))
    for r in ranges { out.append(contentsOf: r) }
    return out
}

/// o índice da base que fica na posição `k` (0, 1, 2...) das faixas
internal func _tdBaseIndex(_ ranges: [Range<Int>], offset k: Int) -> Int {
    var rest = k
    for r in ranges {
        if rest < r.count { return r.lowerBound + rest }
        rest -= r.count
    }
    preconditionFailure("TabularData: posição \(k) fora da fatia")
}

/// a posição (0, 1, 2...) de um índice da base dentro das faixas
internal func _tdOffset(_ ranges: [Range<Int>], of i: Int) -> Int {
    var acc = 0
    for r in ranges {
        if i < r.lowerBound { break }
        if i < r.upperBound { return acc + (i - r.lowerBound) }
        acc += r.count
    }
    return acc
}

/// gerador determinístico (SplitMix64) para as divisões com semente
internal struct _TDSeededGenerator: RandomNumberGenerator {
    var state: UInt64
    init(seed: Int) { state = UInt64(bitPattern: Int64(seed)) &+ 0x9E37_79B9_7F4A_7C15 }
    mutating func next() -> UInt64 {
        state &+= 0x9E37_79B9_7F4A_7C15
        var z = state
        z = (z ^ (z >> 30)) &* 0xBF58_476D_1CE4_E5B9
        z = (z ^ (z >> 27)) &* 0x94D0_49BB_1331_11EB
        return z ^ (z >> 31)
    }
}

/// quantil por interpolação linear entre as amostras ordenadas
internal func _tdQuantile<F: BinaryFloatingPoint>(_ sorted: [F], _ q: F) -> F {
    if sorted.isEmpty { return .nan }
    if sorted.count == 1 { return sorted[0] }
    let pos = q * F(sorted.count - 1)
    let lo = Int(pos.rounded(.down))
    let hi = Swift.min(lo + 1, sorted.count - 1)
    let frac = pos - F(lo)
    return sorted[lo] + (sorted[hi] - sorted[lo]) * frac
}

/// resumo numérico de uma sequência de Optional
internal func _tdNumericSummary<F: BinaryFloatingPoint>(_ values: [F?]) -> NumericSummary<F> {
    var xs: [F] = []
    var none = 0
    for v in values {
        if let v = v { xs.append(v) } else { none += 1 }
    }
    if xs.isEmpty {
        var s = NumericSummary<F>()
        s.noneCount = none
        return s
    }
    xs.sort()
    var sum: F = 0
    for x in xs { sum += x }
    let mean = sum / F(xs.count)
    var sq: F = 0
    for x in xs { sq += (x - mean) * (x - mean) }
    let sd: F = xs.count > 1 ? (sq / F(xs.count - 1)).squareRoot() : .nan
    return NumericSummary(someCount: xs.count, noneCount: none, mean: mean, standardDeviation: sd, min: xs[0],
                          max: xs[xs.count - 1], median: _tdQuantile(xs, 0.5), firstQuartile: _tdQuantile(xs, 0.25),
                          thirdQuartile: _tdQuantile(xs, 0.75))
}

/// resumo categórico: contagens, quantos valores distintos e as modas (na ordem da primeira ocorrência)
internal func _tdCategoricalSummary<T: Hashable, S: Sequence>(_ values: S) -> CategoricalSummary<T>
    where S.Element == T? {
    var counts: [T: Int] = [:]
    var order: [T] = []
    var none = 0
    var some = 0
    for v in values {
        guard let v = v else {
            none += 1
            continue
        }
        some += 1
        if let c = counts[v] { counts[v] = c + 1 } else {
            counts[v] = 1
            order.append(v)
        }
    }
    let top = counts.values.max() ?? 0
    let mode = top == 0 ? [] : order.filter { counts[$0] == top }
    return CategoricalSummary(someCount: some, noneCount: none, uniqueCount: order.count, mode: mode)
}

/// média e desvio padrão (com graus de liberdade) de valores Double
internal func _tdMeanStd(_ xs: [Double], ddof: Int) -> (mean: Double?, std: Double?) {
    if xs.isEmpty { return (nil, nil) }
    var s = 0.0
    for x in xs { s += x }
    let m = s / Double(xs.count)
    let n = xs.count - ddof
    if n <= 0 { return (m, nil) }
    var q = 0.0
    for x in xs { q += (x - m) * (x - m) }
    return (m, (q / Double(n)).squareRoot())
}

internal func _tdMeanStdF<F: FloatingPoint>(_ xs: [F], ddof: Int) -> (mean: F?, std: F?) {
    if xs.isEmpty { return (nil, nil) }
    var s: F = 0
    for x in xs { s += x }
    let m = s / F(xs.count)
    let n = xs.count - ddof
    if n <= 0 { return (m, nil) }
    var q: F = 0
    for x in xs { q += (x - m) * (x - m) }
    return (m, (q / F(n)).squareRoot())
}
