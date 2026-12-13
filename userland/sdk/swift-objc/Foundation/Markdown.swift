// mOS — overlay Foundation: AttributedString(markdown:) e os tipos de apresentação (PresentationIntent,
// InlinePresentationIntent, MarkdownSourcePosition) que o Foundation do macOS tem e o swift-foundation deixa fora
// (FOUNDATION_FRAMEWORK). Assinaturas e nomes do .swiftinterface do SDK; o analisador é do mOS.
//
// O que o analisador cobre (subconjunto do CommonMark + GFM): títulos ATX e setext, parágrafos, citações, listas
// ordenadas e não ordenadas (aninhadas pela indentação), blocos de código cercados e indentados, linha horizontal,
// tabelas GFM; ênfase, ênfase forte, riscado (~~), código inline, links, imagens, autolinks <...>, escapes com \,
// quebra forçada (dois espaços ou \ no fim da linha), entidades comuns e HTML inline. Como no macOS, os blocos não
// ganham "\n" entre si: a separação fica no atributo presentationIntent. Fora: os atributos estendidos ^[...](...)
// (o texto entra literal), definições de link por referência e as regras finas de delimitadores do CommonMark.

// MARK: - InlinePresentationIntent

extension InlinePresentationIntent: Hashable, Codable {
    public init(from decoder: any Decoder) throws {
        self.init(rawValue: try decoder.singleValueContainer().decode(UInt.self))
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(rawValue)
    }
}

// MARK: - PresentationIntent

public struct PresentationIntent: Hashable, Codable, CustomDebugStringConvertible, Sendable {
    public var components: [IntentType]

    public var count: Int { components.count }

    public var debugDescription: String {
        components.map { $0.debugDescription }.joined(separator: ", ")
    }

    public enum Kind: Hashable, Codable, CustomDebugStringConvertible, Sendable {
        case paragraph
        case header(level: Int)
        case orderedList
        case unorderedList
        case listItem(ordinal: Int)
        case codeBlock(languageHint: String?)
        case blockQuote
        case thematicBreak
        case table(columns: [TableColumn])
        case tableHeaderRow
        case tableRow(rowIndex: Int)
        case tableCell(columnIndex: Int)

        public var debugDescription: String {
            switch self {
            case .paragraph: return "paragraph"
            case .header(let l): return "header \(l)"
            case .orderedList: return "orderedList"
            case .unorderedList: return "unorderedList"
            case .listItem(let o): return "listItem \(o)"
            case .codeBlock(let h): return h.map { "codeBlock '\($0)'" } ?? "codeBlock"
            case .blockQuote: return "blockQuote"
            case .thematicBreak: return "thematicBreak"
            case .table(let c): return "table [\(c.map { "\($0.alignment)" }.joined(separator: ", "))]"
            case .tableHeaderRow: return "tableHeaderRow"
            case .tableRow(let r): return "tableRow \(r)"
            case .tableCell(let c): return "tableCell \(c)"
            }
        }
    }

    public struct TableColumn: Hashable, Codable, Sendable {
        public enum Alignment: Int, Hashable, Codable, Sendable {
            case left
            case center
            case right
        }

        public var alignment: Alignment

        public init(alignment: Alignment) { self.alignment = alignment }
    }

    public struct IntentType: Hashable, Codable, CustomDebugStringConvertible, Sendable {
        public var kind: Kind
        public var identity: Int

        public var debugDescription: String { "\(kind.debugDescription) (id \(identity))" }
    }

    /// o tipo mais interno vem primeiro, seguido dos do pai
    public init(_ kind: Kind, identity: Int, parent: PresentationIntent? = nil) {
        components = [IntentType(kind: kind, identity: identity)] + (parent?.components ?? [])
    }

    public init(types: [IntentType]) { components = types }

    /// identidades distintas
    public var isValid: Bool { Set(components.map { $0.identity }).count == components.count }

    /// quantos níveis de lista e citação envolvem o bloco
    public var indentationLevel: Int {
        components.reduce(0) { n, t in
            switch t.kind {
            case .orderedList, .unorderedList, .blockQuote: return n + 1
            default: return n
            }
        }
    }
}

// MARK: - atributos

extension AttributeScopes.FoundationAttributes {
    public enum InlinePresentationIntentAttribute: CodableAttributedStringKey {
        public typealias Value = InlinePresentationIntent
        public static let name = "NSInlinePresentationIntent"
    }

    public enum PresentationIntentAttribute: CodableAttributedStringKey {
        public typealias Value = PresentationIntent
        public static let name = "NSPresentationIntent"
    }

    public enum MarkdownSourcePositionAttribute: CodableAttributedStringKey {
        public static let name = "NSMarkdownSourcePosition"
        public typealias Value = AttributedString.MarkdownSourcePosition
    }

    // no macOS são `let` do escopo; aqui o escopo vem do swift-foundation, então entram como propriedades calculadas
    // (o nome do getter e o descritor da propriedade são os mesmos): servem às key paths \.inlinePresentationIntent
    public var inlinePresentationIntent: InlinePresentationIntentAttribute { fatalError("só para key paths") }
    public var presentationIntent: PresentationIntentAttribute { fatalError("só para key paths") }
    public var markdownSourcePosition: MarkdownSourcePositionAttribute { fatalError("só para key paths") }
}

extension AttributeScopes.FoundationAttributes.InlinePresentationIntentAttribute: Sendable {}
extension AttributeScopes.FoundationAttributes.PresentationIntentAttribute: Sendable {}
extension AttributeScopes.FoundationAttributes.MarkdownSourcePositionAttribute: Sendable {}

// MARK: - opções e posição

extension AttributedString {
    public struct MarkdownParsingOptions: Sendable {
        public enum FailurePolicy: Int, Sendable {
            case throwError
            case returnPartiallyParsedIfPossible
        }

        public enum InterpretedSyntax: Int, Sendable {
            case full
            case inlineOnly
            case inlineOnlyPreservingWhitespace
        }

        public var allowsExtendedAttributes: Bool
        public var interpretedSyntax: InterpretedSyntax
        public var failurePolicy: FailurePolicy
        public var languageCode: String?
        public var appliesSourcePositionAttributes: Bool

        public init(allowsExtendedAttributes: Bool = false, interpretedSyntax: InterpretedSyntax = .full,
                    failurePolicy: FailurePolicy = .throwError, languageCode: String? = nil) {
            self.init(allowsExtendedAttributes: allowsExtendedAttributes, interpretedSyntax: interpretedSyntax,
                      failurePolicy: failurePolicy, languageCode: languageCode, appliesSourcePositionAttributes: false)
        }

        public init(allowsExtendedAttributes: Bool = false, interpretedSyntax: InterpretedSyntax = .full,
                    failurePolicy: FailurePolicy = .throwError, languageCode: String? = nil,
                    appliesSourcePositionAttributes: Bool = false) {
            self.allowsExtendedAttributes = allowsExtendedAttributes
            self.interpretedSyntax = interpretedSyntax
            self.failurePolicy = failurePolicy
            self.languageCode = languageCode
            self.appliesSourcePositionAttributes = appliesSourcePositionAttributes
        }
    }

    public struct MarkdownSourcePosition: Hashable, Codable, Sendable {
        public let startLine: Int
        public let startColumn: Int
        public let endLine: Int
        public let endColumn: Int

        public init(startLine: Int, startColumn: Int, endLine: Int, endColumn: Int) {
            self.startLine = startLine; self.startColumn = startColumn
            self.endLine = endLine; self.endColumn = endColumn
        }
    }

    public init(markdown: String, options: MarkdownParsingOptions = .init(), baseURL: URL? = nil) throws {
        var p = _MOSMarkdown(options: options, baseURL: baseURL)
        self = p.parse(markdown)
    }

    public init<S: AttributeScope>(markdown: String, including scope: KeyPath<AttributeScopes, S.Type>,
                                   options: MarkdownParsingOptions = .init(), baseURL: URL? = nil) throws {
        try self.init(markdown: markdown, options: options, baseURL: baseURL)
    }

    public init<S: AttributeScope>(markdown: String, including scope: S.Type, options: MarkdownParsingOptions = .init(),
                                   baseURL: URL? = nil) throws {
        try self.init(markdown: markdown, options: options, baseURL: baseURL)
    }

    public init(markdown: Data, options: MarkdownParsingOptions = .init(), baseURL: URL? = nil) throws {
        guard let s = String(data: markdown, encoding: .utf8) else { throw CocoaError(.fileReadInapplicableStringEncoding) }
        try self.init(markdown: s, options: options, baseURL: baseURL)
    }

    public init<S: AttributeScope>(markdown: Data, including scope: KeyPath<AttributeScopes, S.Type>,
                                   options: MarkdownParsingOptions = .init(), baseURL: URL? = nil) throws {
        try self.init(markdown: markdown, options: options, baseURL: baseURL)
    }

    public init<S: AttributeScope>(markdown: Data, including scope: S.Type, options: MarkdownParsingOptions = .init(),
                                   baseURL: URL? = nil) throws {
        try self.init(markdown: markdown, options: options, baseURL: baseURL)
    }

    public init(contentsOf url: URL, options: MarkdownParsingOptions = .init(), baseURL: URL? = nil) throws {
        try self.init(markdown: try Data(contentsOf: url), options: options, baseURL: baseURL ?? url)
    }

    public init<S: AttributeScope>(contentsOf url: URL, including scope: KeyPath<AttributeScopes, S.Type>,
                                   options: MarkdownParsingOptions = .init(), baseURL: URL? = nil) throws {
        try self.init(contentsOf: url, options: options, baseURL: baseURL)
    }

    public init<S: AttributeScope>(contentsOf url: URL, including scope: S.Type, options: MarkdownParsingOptions = .init(),
                                   baseURL: URL? = nil) throws {
        try self.init(contentsOf: url, options: options, baseURL: baseURL)
    }
}

// MARK: - analisador

internal struct _MOSMarkdown {
    typealias FA = AttributeScopes.FoundationAttributes
    let options: AttributedString.MarkdownParsingOptions
    let baseURL: URL?
    var nextIdentity = 1
    var out = AttributedString()

    init(options: AttributedString.MarkdownParsingOptions, baseURL: URL?) {
        self.options = options; self.baseURL = baseURL
    }

    mutating func parse(_ text: String) -> AttributedString {
        let norm = text.replacingOccurrences(of: "\r\n", with: "\n").replacingOccurrences(of: "\r", with: "\n")
        switch options.interpretedSyntax {
        case .full:
            let lines = norm.split(separator: "\n", omittingEmptySubsequences: false).map(String.init)
            blocks(lines, parent: nil, firstLine: 1)
        case .inlineOnly:
            emitInline(norm, intent: nil, preserve: false, pos: nil, literalNewlines: true)
        case .inlineOnlyPreservingWhitespace:
            emitInline(norm, intent: nil, preserve: true, pos: nil)
        }
        return out
    }

    mutating func intent(_ k: PresentationIntent.Kind, _ parent: PresentationIntent?) -> PresentationIntent {
        defer { nextIdentity += 1 }
        return PresentationIntent(k, identity: nextIdentity, parent: parent)
    }

    // MARK: blocos

    static func indent(_ s: String) -> (Int, Substring) {
        var n = 0
        var i = s.startIndex
        while i < s.endIndex {
            if s[i] == " " { n += 1 } else if s[i] == "\t" { n += 4 - n % 4 } else { break }
            i = s.index(after: i)
        }
        return (n, s[i...])
    }

    /// tira até `n` colunas de indentação
    static func dedent(_ s: String, _ n: Int) -> String {
        var col = 0
        var i = s.startIndex
        while i < s.endIndex, col < n {
            if s[i] == " " { col += 1 } else if s[i] == "\t" { col += 4 - col % 4 } else { break }
            i = s.index(after: i)
        }
        return String(s[i...])
    }

    static func isBlank(_ s: String) -> Bool { s.allSatisfy { $0 == " " || $0 == "\t" } }

    static func isThematic(_ rest: Substring) -> Bool {
        let cs = rest.filter { $0 != " " && $0 != "\t" }
        guard cs.count >= 3, let c = cs.first, "-*_".contains(c) else { return false }
        return cs.allSatisfy { $0 == c }
    }

    static func atx(_ rest: Substring) -> (Int, String)? {
        let hashes = rest.prefix { $0 == "#" }.count
        guard (1...6).contains(hashes) else { return nil }
        let after = rest.dropFirst(hashes)
        guard after.isEmpty || after.first == " " || after.first == "\t" else { return nil }
        let t = after.trimmingCharacters(in: .whitespaces)
        // "## título ##": tira a sequência final de # precedida de espaço
        let before = t.reversed().drop { $0 == "#" }
        if before.count < t.count, before.isEmpty || before.first == " " {
            return (hashes, String(before.reversed()).trimmingCharacters(in: .whitespaces))
        }
        return (hashes, t)
    }

    static func fence(_ rest: Substring) -> (Character, Int, String)? {
        guard let c = rest.first, c == "`" || c == "~" else { return nil }
        let n = rest.prefix { $0 == c }.count
        guard n >= 3 else { return nil }
        let info = rest.dropFirst(n).trimmingCharacters(in: .whitespaces)
        if c == "`" && info.contains("`") { return nil }
        return (c, n, info)
    }

    /// marcador de lista: (ordenada, número, largura do marcador com o espaço, caractere)
    static func listMarker(_ rest: Substring) -> (ordered: Bool, number: Int, width: Int, mark: Character)? {
        guard let c = rest.first else { return nil }
        if "-*+".contains(c) {
            let after = rest.dropFirst()
            if after.isEmpty { return (false, 0, 1, c) }
            guard after.first == " " || after.first == "\t" else { return nil }
            let sp = min(after.prefix { $0 == " " }.count, 4)
            return (false, 0, 1 + max(sp, 1), c)
        }
        let digits = rest.prefix { $0.isASCII && $0.isNumber }
        guard (1...9).contains(digits.count) else { return nil }
        let after = rest.dropFirst(digits.count)
        guard let d = after.first, d == "." || d == ")" else { return nil }
        let after2 = after.dropFirst()
        if !after2.isEmpty && after2.first != " " && after2.first != "\t" { return nil }
        let sp = after2.isEmpty ? 1 : min(after2.prefix { $0 == " " }.count, 4)
        return (true, Int(digits) ?? 1, digits.count + 1 + max(sp, 1), d)
    }

    static func tableCells(_ line: String) -> [String] {
        var t = line.trimmingCharacters(in: .whitespaces)
        if t.hasPrefix("|") { t.removeFirst() }
        if t.hasSuffix("|") && !t.hasSuffix("\\|") { t.removeLast() }
        var cells: [String] = []
        var cur = ""
        var esc = false
        for ch in t {
            if esc { cur.append(ch == "|" ? "|" : "\\"); if ch != "|" { cur.append(ch) }; esc = false; continue }
            if ch == "\\" { esc = true; continue }
            if ch == "|" { cells.append(cur.trimmingCharacters(in: .whitespaces)); cur = ""; continue }
            cur.append(ch)
        }
        if esc { cur.append("\\") }
        cells.append(cur.trimmingCharacters(in: .whitespaces))
        return cells
    }

    static func delimiterRow(_ line: String) -> [PresentationIntent.TableColumn]? {
        guard line.contains("-") else { return nil }
        let cells = tableCells(line)
        var cols: [PresentationIntent.TableColumn] = []
        for c in cells {
            guard !c.isEmpty, c.allSatisfy({ $0 == "-" || $0 == ":" }), c.contains("-") else { return nil }
            let l = c.hasPrefix(":"), r = c.hasSuffix(":")
            cols.append(.init(alignment: l && r ? .center : (r ? .right : .left)))
        }
        return cols
    }

    /// uma linha que começa outro bloco (interrompe o parágrafo)
    static func interrupts(_ line: String) -> Bool {
        let (ind, rest) = indent(line)
        if ind >= 4 { return false }
        if atx(rest) != nil || fence(rest) != nil || rest.hasPrefix(">") || isThematic(rest) { return true }
        if let m = listMarker(rest) {
            let content = rest.dropFirst(min(m.width, rest.count))
            return !content.trimmingCharacters(in: .whitespaces).isEmpty && (!m.ordered || m.number == 1)
        }
        return false
    }

    func position(_ first: Int, _ last: Int, _ lastLine: String) -> AttributedString.MarkdownSourcePosition? {
        guard options.appliesSourcePositionAttributes else { return nil }
        return .init(startLine: first, startColumn: 1, endLine: last, endColumn: max(lastLine.utf8.count, 1))
    }

    mutating func blocks(_ lines: [String], parent: PresentationIntent?, firstLine: Int) {
        var i = 0
        while i < lines.count {
            let line = lines[i]
            if _MOSMarkdown.isBlank(line) { i += 1; continue }
            let (ind, rest) = _MOSMarkdown.indent(line)
            let lineNo = firstLine + i

            // bloco de código indentado
            if ind >= 4 {
                var body: [String] = []
                var j = i
                while j < lines.count, _MOSMarkdown.isBlank(lines[j]) || _MOSMarkdown.indent(lines[j]).0 >= 4 {
                    body.append(_MOSMarkdown.dedent(lines[j], 4)); j += 1
                }
                while let l = body.last, _MOSMarkdown.isBlank(l) { body.removeLast(); j -= 1 }
                let it = intent(.codeBlock(languageHint: nil), parent)
                emitRaw(body.joined(separator: "\n") + "\n", it, position(lineNo, firstLine + j - 1, lines[j - 1]))
                i = j
                continue
            }

            // bloco cercado
            if let fz = _MOSMarkdown.fence(rest) {
                let (c, n, info) = fz
                var body: [String] = []
                var j = i + 1
                while j < lines.count {
                    let (ci, cr) = _MOSMarkdown.indent(lines[j])
                    if ci < 4, cr.prefix(while: { $0 == c }).count >= n,
                       cr.drop(while: { $0 == c }).allSatisfy({ $0 == " " || $0 == "\t" }) { break }
                    body.append(_MOSMarkdown.dedent(lines[j], ind)); j += 1
                }
                let lang = info.split(separator: " ").first.map(String.init)
                let it = intent(.codeBlock(languageHint: lang?.isEmpty == false ? lang : nil), parent)
                let text = body.isEmpty ? "" : body.joined(separator: "\n") + "\n"
                let endLine = min(j, lines.count - 1)
                emitRaw(text, it, position(lineNo, firstLine + endLine, lines[endLine]))
                i = j + 1
                continue
            }

            if let hz = _MOSMarkdown.atx(rest) {
                let (level, title) = hz
                let it = intent(.header(level: level), parent)
                emitInline(title, intent: it, preserve: false, pos: position(lineNo, lineNo, line))
                i += 1
                continue
            }

            if _MOSMarkdown.isThematic(rest) {
                // o macOS põe um U+2E3B (travessão triplo) com o intent da linha
                emitRaw("\u{2E3B}", intent(.thematicBreak, parent), position(lineNo, lineNo, line))
                i += 1
                continue
            }

            // citação
            if rest.hasPrefix(">") {
                var inner: [String] = []
                var j = i
                while j < lines.count {
                    let (qi, qr) = _MOSMarkdown.indent(lines[j])
                    if qi < 4, qr.hasPrefix(">") {
                        var s = qr.dropFirst()
                        if s.first == " " { s = s.dropFirst() }
                        inner.append(String(s))
                    } else if !_MOSMarkdown.isBlank(lines[j]), let prev = inner.last, !_MOSMarkdown.isBlank(prev),
                              !_MOSMarkdown.interrupts(lines[j]) {
                        inner.append(lines[j])   // continuação preguiçosa
                    } else { break }
                    j += 1
                }
                let it = intent(.blockQuote, parent)
                blocks(inner, parent: it, firstLine: lineNo)
                i = j
                continue
            }

            // lista
            if let m0 = _MOSMarkdown.listMarker(rest) {
                let list = intent(m0.ordered ? .orderedList : .unorderedList, parent)
                var j = i
                var k = 0
                while j < lines.count {
                    let (li, lr) = _MOSMarkdown.indent(lines[j])
                    guard li < 4 || li < ind + 4, let m = _MOSMarkdown.listMarker(lr), m.ordered == m0.ordered,
                          m.mark == m0.mark else { break }
                    let contentIndent = li + m.width
                    var item: [String] = [String(lr.dropFirst(min(m.width, lr.count)))]
                    var e = j + 1
                    while e < lines.count {
                        let l = lines[e]
                        if _MOSMarkdown.isBlank(l) {
                            // um branco só continua o item se a linha seguinte estiver indentada
                            var f = e
                            while f < lines.count, _MOSMarkdown.isBlank(lines[f]) { f += 1 }
                            if f < lines.count, _MOSMarkdown.indent(lines[f]).0 >= contentIndent {
                                while e < f { item.append(""); e += 1 }
                                continue
                            }
                            break
                        }
                        let (ei, _) = _MOSMarkdown.indent(l)
                        if ei >= contentIndent { item.append(_MOSMarkdown.dedent(l, contentIndent)); e += 1; continue }
                        if let last = item.last, !_MOSMarkdown.isBlank(last), !_MOSMarkdown.interrupts(l),
                           _MOSMarkdown.listMarker(_MOSMarkdown.indent(l).1) == nil {
                            item.append(l); e += 1; continue   // continuação preguiçosa do parágrafo
                        }
                        break
                    }
                    k += 1
                    let ordinal = m0.ordered ? m0.number + k - 1 : k
                    let it = intent(.listItem(ordinal: ordinal), list)
                    blocks(item, parent: it, firstLine: firstLine + j)
                    j = e
                    // brancos entre itens da mesma lista
                    var f = j
                    while f < lines.count, _MOSMarkdown.isBlank(lines[f]) { f += 1 }
                    if f < lines.count, let n = _MOSMarkdown.listMarker(_MOSMarkdown.indent(lines[f]).1),
                       n.ordered == m0.ordered, n.mark == m0.mark, _MOSMarkdown.indent(lines[f]).0 < 4 { j = f }
                }
                i = j
                continue
            }

            // tabela GFM: cabeçalho + linha de delimitadores
            if line.contains("|"), i + 1 < lines.count, let cols = _MOSMarkdown.delimiterRow(lines[i + 1]),
               _MOSMarkdown.tableCells(line).count == cols.count {
                let table = intent(.table(columns: cols), parent)
                let header = intent(.tableHeaderRow, table)
                for (c, text) in _MOSMarkdown.tableCells(line).enumerated() {
                    let cell = intent(.tableCell(columnIndex: c), header)
                    emitInline(text, intent: cell, preserve: false, pos: position(lineNo, lineNo, line))
                }
                var j = i + 2
                var row = 1
                while j < lines.count, !_MOSMarkdown.isBlank(lines[j]), lines[j].contains("|") {
                    let r = intent(.tableRow(rowIndex: row), table)
                    var cells = _MOSMarkdown.tableCells(lines[j])
                    while cells.count < cols.count { cells.append("") }
                    for c in 0..<cols.count {
                        let cell = intent(.tableCell(columnIndex: c), r)
                        emitInline(cells[c], intent: cell, preserve: false,
                                   pos: position(firstLine + j, firstLine + j, lines[j]))
                    }
                    row += 1
                    j += 1
                }
                i = j
                continue
            }

            // parágrafo (e título setext)
            var para: [String] = [String(rest)]
            var j = i + 1
            var setext = 0
            while j < lines.count, !_MOSMarkdown.isBlank(lines[j]) {
                let (pi, pr) = _MOSMarkdown.indent(lines[j])
                if pi < 4 {
                    let t = pr.trimmingCharacters(in: .whitespaces)
                    if !t.isEmpty, t.allSatisfy({ $0 == "=" }) { setext = 1; j += 1; break }
                    if !t.isEmpty, t.allSatisfy({ $0 == "-" }) { setext = 2; j += 1; break }
                }
                if _MOSMarkdown.interrupts(lines[j]) { break }
                para.append(String(pr)); j += 1
            }
            let it = intent(setext > 0 ? .header(level: setext) : .paragraph, parent)
            let text = para.joined(separator: "\n")
            emitInline(setext > 0 ? text.trimmingCharacters(in: .whitespaces) : text, intent: it, preserve: false,
                       pos: position(lineNo, firstLine + j - 1, lines[j - 1]))
            i = j
        }
    }

    // MARK: saída

    func container(_ inline: InlinePresentationIntent, _ link: URL?, _ image: URL?, _ intent: PresentationIntent?,
                   _ pos: AttributedString.MarkdownSourcePosition?) -> AttributeContainer {
        var c = AttributeContainer()
        if !inline.isEmpty { c[FA.InlinePresentationIntentAttribute.self] = inline }
        if let link { c[FA.LinkAttribute.self] = link }
        if let image { c[FA.ImageURLAttribute.self] = image }
        if let intent { c[FA.PresentationIntentAttribute.self] = intent }
        if let pos { c[FA.MarkdownSourcePositionAttribute.self] = pos }
        if let lang = options.languageCode { c[FA.LanguageIdentifierAttribute.self] = lang }
        return c
    }

    mutating func emitRaw(_ text: String, _ intent: PresentationIntent, _ pos: AttributedString.MarkdownSourcePosition?) {
        if text.isEmpty { return }
        out.append(AttributedString(text, attributes: container([], nil, nil, intent, pos)))
    }

    mutating func emitInline(_ text: String, intent: PresentationIntent?, preserve: Bool,
                             pos: AttributedString.MarkdownSourcePosition?, literalNewlines: Bool = false) {
        var segs: [_MOSInline.Segment] = []
        _MOSInline(chars: Array(text), preserve: preserve, literalNewlines: literalNewlines, baseURL: baseURL)
            .run(&segs, [], nil, nil)
        for s in segs where !s.text.isEmpty {
            out.append(AttributedString(s.text, attributes: container(s.inline, s.link, s.image, intent, pos)))
        }
    }
}

// MARK: - inline

internal struct _MOSInline {
    struct Segment {
        var text: String
        var inline: InlinePresentationIntent
        var link: URL?
        var image: URL?
    }

    let chars: [Character]
    let preserve: Bool
    /// inlineOnly: o fim de linha fica como "\n", sem intent (como no macOS)
    let literalNewlines: Bool
    let baseURL: URL?

    static let punct: Set<Character> = Set("!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~")

    func url(_ s: String) -> URL? {
        let t = s.trimmingCharacters(in: .whitespaces)
        if t.isEmpty { return nil }
        return URL(string: t, relativeTo: baseURL)
    }

    func run(_ segs: inout [Segment], _ inline: InlinePresentationIntent, _ link: URL?, _ image: URL?) {
        parse(0, chars.count, &segs, inline, link, image)
    }

    func put(_ segs: inout [Segment], _ s: String, _ inline: InlinePresentationIntent, _ link: URL?, _ image: URL?) {
        if let last = segs.last, last.inline == inline, last.link == link, last.image == image {
            segs[segs.count - 1].text += s
        } else {
            segs.append(Segment(text: s, inline: inline, link: link, image: image))
        }
    }

    /// índice do `]` que fecha o `[` em `open`, pulando escapes e código
    func closeBracket(_ open: Int, _ end: Int) -> Int? {
        var depth = 0
        var i = open
        while i < end {
            let c = chars[i]
            if c == "\\" { i += 2; continue }
            if c == "`" {
                let n = run(of: "`", i, end)
                if let close = findRun("`", n, i + n, end) { i = close + n; continue }
            }
            if c == "[" { depth += 1 }
            if c == "]" { depth -= 1; if depth == 0 { return i } }
            i += 1
        }
        return nil
    }

    func run(of c: Character, _ i: Int, _ end: Int) -> Int {
        var n = 0
        while i + n < end, chars[i + n] == c { n += 1 }
        return n
    }

    /// próxima sequência de exatamente `n` caracteres `c`
    func findRun(_ c: Character, _ n: Int, _ from: Int, _ end: Int) -> Int? {
        var i = from
        while i < end {
            if chars[i] == c {
                let k = run(of: c, i, end)
                if k == n { return i }
                i += k
            } else { i += 1 }
        }
        return nil
    }

    /// destino e título de um link: "(url "título")" a partir de `open` (o "("); devolve (url, fim depois do ")")
    func linkTarget(_ open: Int, _ end: Int) -> (String, Int)? {
        guard open < end, chars[open] == "(" else { return nil }
        var i = open + 1
        while i < end, chars[i] == " " { i += 1 }
        var dest = ""
        if i < end, chars[i] == "<" {
            i += 1
            while i < end, chars[i] != ">" { dest.append(chars[i]); i += 1 }
            guard i < end else { return nil }
            i += 1
        } else {
            var depth = 0
            while i < end {
                let c = chars[i]
                if c == "\\", i + 1 < end { dest.append(chars[i + 1]); i += 2; continue }
                if c == "(" { depth += 1 }
                if c == ")" { if depth == 0 { break }; depth -= 1 }
                if c == " " { break }
                dest.append(c); i += 1
            }
        }
        while i < end, chars[i] == " " { i += 1 }
        if i < end, chars[i] == "\"" || chars[i] == "'" || chars[i] == "(" {
            let closeQ: Character = chars[i] == "(" ? ")" : chars[i]
            i += 1
            while i < end, chars[i] != closeQ { i += 1 }
            i += 1
            while i < end, chars[i] == " " { i += 1 }
        }
        guard i < end, chars[i] == ")" else { return nil }
        return (dest, i + 1)
    }

    static let entities: [String: String] = ["amp": "&", "lt": "<", "gt": ">", "quot": "\"", "apos": "'", "nbsp": "\u{A0}",
                                             "copy": "©", "reg": "®", "mdash": "—", "ndash": "–", "hellip": "…"]

    /// `lock`: dentro do texto de um link ou imagem o macOS não aplica ênfase/código: fica o intent de fora
    func parse(_ start: Int, _ end: Int, _ segs: inout [Segment], _ inline: InlinePresentationIntent, _ link: URL?,
               _ image: URL?, lock: InlinePresentationIntent? = nil) {
        let inline = lock ?? inline
        var i = start
        var text = ""
        func flush(_ segs: inout [Segment]) {
            if !text.isEmpty { put(&segs, text, inline, link, image); text = "" }
        }
        while i < end {
            let c = chars[i]

            if preserve, c != "\\" && c != "`" && c != "*" && c != "_" && c != "~" && c != "[" && c != "!" && c != "<"
                && c != "&" {
                text.append(c); i += 1; continue
            }

            switch c {
            case "\\":
                if i + 1 < end, _MOSInline.punct.contains(chars[i + 1]) { text.append(chars[i + 1]); i += 2; continue }
                if i + 1 < end, chars[i + 1] == "\n", !preserve {
                    flush(&segs); put(&segs, "\n", inline.union(.lineBreak), link, image); i += 2; continue
                }
                text.append(c); i += 1

            case "\n" where literalNewlines:
                text.append(c); i += 1

            case "\n":
                // quebra forçada: dois espaços antes do fim da linha
                let hard = text.hasSuffix("  ")
                while text.hasSuffix(" ") { text.removeLast() }
                flush(&segs)
                if hard { put(&segs, "\n", inline.union(.lineBreak), link, image) }
                else { put(&segs, " ", inline.union(.softBreak), link, image) }
                i += 1
                while i < end, chars[i] == " " { i += 1 }

            case "`":
                let n = run(of: "`", i, end)
                if let close = findRun("`", n, i + n, end) {
                    var code = String(chars[(i + n)..<close]).replacingOccurrences(of: "\n", with: " ")
                    if code.count >= 2, code.first == " ", code.last == " ", code.contains(where: { $0 != " " }) {
                        code = String(code.dropFirst().dropLast())
                    }
                    flush(&segs); put(&segs, code, lock ?? inline.union(.code), link, image)
                    i = close + n
                } else {
                    text += String(repeating: "`", count: n); i += n
                }

            case "!" where i + 1 < end && chars[i + 1] == "[":
                if let close = closeBracket(i + 1, end), let lt = linkTarget(close + 1, end) {
                    flush(&segs)
                    parse(i + 2, close, &segs, inline, link, url(lt.0), lock: lock ?? inline)
                    i = lt.1
                } else { text.append(c); i += 1 }

            case "[":
                if let close = closeBracket(i, end), let lt = linkTarget(close + 1, end) {
                    flush(&segs)
                    parse(i + 1, close, &segs, inline, url(lt.0) ?? link, image, lock: lock ?? inline)
                    i = lt.1
                } else { text.append(c); i += 1 }

            case "<":
                // autolink <scheme:...> / <e-mail>, ou HTML inline
                if let close = (i + 1..<end).first(where: { chars[$0] == ">" || chars[$0] == "<" || chars[$0] == "\n" }),
                   chars[close] == ">" {
                    let inner = String(chars[(i + 1)..<close])
                    if !inner.contains(" "), let colon = inner.firstIndex(of: ":"), colon > inner.startIndex,
                       inner[..<colon].allSatisfy({ $0.isLetter || $0.isNumber || "+.-".contains($0) }) {
                        flush(&segs); put(&segs, inner, inline, URL(string: inner) ?? link, image); i = close + 1; continue
                    }
                    if !inner.contains(" "), inner.contains("@"), inner.contains(".") {
                        flush(&segs); put(&segs, inner, inline, URL(string: "mailto:" + inner) ?? link, image)
                        i = close + 1; continue
                    }
                    if let f = inner.first, f.isLetter || f == "/" || f == "!" {
                        flush(&segs); put(&segs, "<" + inner + ">", inline.union(.inlineHTML), link, image)
                        i = close + 1; continue
                    }
                }
                text.append(c); i += 1

            case "&":
                if let semi = (i + 1..<min(end, i + 12)).first(where: { chars[$0] == ";" }) {
                    let name = String(chars[(i + 1)..<semi])
                    if let v = _MOSInline.entities[name] { text += v; i = semi + 1; continue }
                    if name.hasPrefix("#") {
                        let num = name.dropFirst()
                        let v = num.hasPrefix("x") || num.hasPrefix("X") ? UInt32(num.dropFirst(), radix: 16) : UInt32(num)
                        if let v, let u = Unicode.Scalar(v) { text.unicodeScalars.append(u); i = semi + 1; continue }
                    }
                }
                text.append(c); i += 1

            case "*", "_", "~":
                let n = run(of: c, i, end)
                if c == "~" && n != 2 { text += String(repeating: "~", count: n); i += n; continue }
                // "_" dentro de palavra não abre ênfase
                let prevAlnum = i > start && (chars[i - 1].isLetter || chars[i - 1].isNumber)
                let nextChar: Character? = i + n < end ? chars[i + n] : nil
                let opens = nextChar.map { !$0.isWhitespace } ?? false
                if !opens || (c == "_" && prevAlnum) {
                    text += String(repeating: String(c), count: n); i += n; continue
                }
                let want = c == "~" ? 2 : min(n, 3)
                if let close = closeEmphasis(c, want, i + want, end) {
                    flush(&segs)
                    var intent = inline
                    if c == "~" { intent.formUnion(.strikethrough) }
                    else if want == 1 { intent.formUnion(.emphasized) }
                    else if want == 2 { intent.formUnion(.stronglyEmphasized) }
                    else { intent.formUnion([.emphasized, .stronglyEmphasized]) }
                    // a sobra do lado de fora (ex.: "****") vira texto
                    if n > want { text += String(repeating: String(c), count: n - want); flush(&segs) }
                    parse(i + n, close, &segs, intent, link, image, lock: lock)
                    i = close + want
                } else if want > 1, let close = closeEmphasis(c, 1, i + 1, end), c != "~" {
                    flush(&segs)
                    text += String(repeating: String(c), count: n - 1); flush(&segs)
                    parse(i + n, close, &segs, inline.union(.emphasized), link, image, lock: lock)
                    i = close + 1
                } else {
                    text += String(repeating: String(c), count: n); i += n
                }

            default:
                text.append(c); i += 1
            }
        }
        flush(&segs)
    }

    /// o fechamento de uma ênfase de `n` caracteres `c`: precedido de não-espaço; pula código e links
    func closeEmphasis(_ c: Character, _ n: Int, _ from: Int, _ end: Int) -> Int? {
        var i = from
        while i < end {
            let ch = chars[i]
            if ch == "\\" { i += 2; continue }
            if ch == "`" {
                let k = run(of: "`", i, end)
                if let close = findRun("`", k, i + k, end) { i = close + k; continue }
                i += k; continue
            }
            if ch == "[", let close = closeBracket(i, end) { i = close + 1; continue }
            if ch == c {
                let k = run(of: c, i, end)
                let prevSpace = i == 0 || chars[i - 1].isWhitespace
                let nextAlnum = i + k < end && (chars[i + k].isLetter || chars[i + k].isNumber)
                // fecha com a mesma quantidade, ou "***" fechando um "*"/"**" interno de fora
                if !prevSpace && (k == n || (k == 3 && n < 3)) && !(c == "_" && nextAlnum) && i > from {
                    return i + (k - n)
                }
                i += k; continue
            }
            i += 1
        }
        return nil
    }
}
