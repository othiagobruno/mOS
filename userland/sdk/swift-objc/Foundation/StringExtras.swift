// mOS — overlay Foundation: o resto da API de NSString sobre StringProtocol/String que o NSStringAPI.swift do macOS tem
// e o swift-foundation não (busca "localized standard", linhas e parágrafos, codificações, substring, os comparadores
// String.Comparator/StandardComparator). Assinaturas do .swiftinterface do SDK; o corpo é do mOS, sobre a própria String
// (StringAPI.swift) e o _lineBounds/_paragraphBounds do FoundationEssentials.

// MARK: - StringProtocol

extension StringProtocol {
    /// como o Finder: sem diferenciar maiúsculas nem acentos
    public func localizedStandardContains<T: StringProtocol>(_ string: T) -> Bool {
        localizedStandardRange(of: string) != nil
    }

    public func localizedStandardRange<T: StringProtocol>(of string: T) -> Range<Index>? {
        _mosFind(String(string), [.caseInsensitive, .diacriticInsensitive], nil)
    }

    public func getLineStart(_ start: UnsafeMutablePointer<Index>, end: UnsafeMutablePointer<Index>,
                             contentsEnd: UnsafeMutablePointer<Index>, for range: some RangeExpression<Index>) {
        let r = _lineBounds(around: range)
        start.pointee = r.start; end.pointee = r.end; contentsEnd.pointee = r.contentsEnd
    }

    public func getParagraphStart(_ start: UnsafeMutablePointer<Index>, end: UnsafeMutablePointer<Index>,
                                  contentsEnd: UnsafeMutablePointer<Index>, for range: some RangeExpression<Index>) {
        let r = _paragraphBounds(around: range)
        start.pointee = r.start; end.pointee = r.end; contentsEnd.pointee = r.contentsEnd
    }

    /// cada linha sem o terminador (\n, \r, \r\n, U+2028, U+2029, U+0085), como o enumerateLinesUsingBlock:
    public func enumerateLines(invoking body: @escaping (_ line: String, _ stop: inout Bool) -> Void) {
        var i = startIndex
        var stop = false
        while i < endIndex && !stop {
            let r = _lineBounds(around: i..<i)
            body(String(self[r.start..<r.contentsEnd]), &stop)
            if r.end <= i { break }
            i = r.end
        }
    }

    /// NFKD
    public var decomposedStringWithCompatibilityMapping: String {
        _mosString(_mosNSString(String(self)).decomposedStringWithCompatibilityMapping)
    }

    public func canBeConverted(to encoding: String.Encoding) -> Bool {
        if encoding == .utf8 || encoding == .unicode || encoding == .utf16 || encoding == .utf16BigEndian
            || encoding == .utf16LittleEndian || encoding == .utf32 || encoding == .utf32BigEndian
            || encoding == .utf32LittleEndian { return true }
        return String(self).data(using: encoding, allowLossyConversion: false) != nil
    }

    public var fastestEncoding: String.Encoding { .unicode }

    public var smallestEncoding: String.Encoding {
        if utf8.allSatisfy({ $0 < 0x80 }) { return .ascii }
        return canBeConverted(to: .isoLatin1) ? .isoLatin1 : .unicode
    }

    /// o pior caso, como o maximumLengthOfBytesUsingEncoding:
    public func maximumLengthOfBytes(using encoding: String.Encoding) -> Int {
        let n = utf16.count
        switch encoding {
        case .utf8: return n * 3
        case .unicode, .utf16, .utf16BigEndian, .utf16LittleEndian: return n * 2
        case .utf32, .utf32BigEndian, .utf32LittleEndian: return n * 4
        default: return n
        }
    }

    public func getCString(_ buffer: inout [CChar], maxLength: Int, encoding: String.Encoding) -> Bool {
        guard let c = cString(using: encoding), c.count <= maxLength, c.count <= buffer.count else { return false }
        for k in 0..<c.count { buffer[k] = c[k] }
        return true
    }

    public func substring(from index: Index) -> String { String(self[index...]) }
    public func substring(to index: Index) -> String { String(self[..<index]) }
    public func substring(with aRange: Range<Index>) -> String { String(self[aRange]) }
}

// MARK: - String

extension String {
    public static var availableStringEncodings: [Encoding] {
        [.ascii, .nextstep, .japaneseEUC, .utf8, .isoLatin1, .symbol, .nonLossyASCII, .shiftJIS, .isoLatin2, .unicode,
         .windowsCP1251, .windowsCP1252, .windowsCP1253, .windowsCP1254, .windowsCP1250, .iso2022JP, .macOSRoman,
         .utf16BigEndian, .utf16LittleEndian, .utf32, .utf32BigEndian, .utf32LittleEndian]
    }

    public static var defaultCStringEncoding: Encoding { .utf8 }

    /// o nome da codificação como o NSString o mostra
    public static func localizedName(of encoding: Encoding) -> String {
        switch encoding {
        case .ascii: return "Western (ASCII)"
        case .nextstep: return "Western (NextStep)"
        case .japaneseEUC: return "Japanese (EUC)"
        case .utf8: return "Unicode (UTF-8)"
        case .isoLatin1: return "Western (ISO Latin 1)"
        case .symbol: return "Symbol (Mac OS)"
        case .nonLossyASCII: return "Non-lossy ASCII"
        case .shiftJIS: return "Japanese (Windows, DOS)"
        case .isoLatin2: return "Central European (ISO Latin 2)"
        case .unicode: return "Unicode (UTF-16)"
        case .windowsCP1251: return "Cyrillic (Windows)"
        case .windowsCP1252: return "Western (Windows Latin 1)"
        case .windowsCP1253: return "Greek (Windows)"
        case .windowsCP1254: return "Turkish (Windows Latin 5)"
        case .windowsCP1250: return "Central European (Windows Latin 2)"
        case .iso2022JP: return "Japanese (ISO 2022-JP)"
        case .macOSRoman: return "Western (Mac OS Roman)"
        case .utf16BigEndian: return "Unicode (UTF-16BE)"
        case .utf16LittleEndian: return "Unicode (UTF-16LE)"
        case .utf32: return "Unicode (UTF-32)"
        case .utf32BigEndian: return "Unicode (UTF-32BE)"
        case .utf32LittleEndian: return "Unicode (UTF-32LE)"
        default: return ""
        }
    }

    public init?(utf8String bytes: UnsafePointer<CChar>) {
        guard let s = String(validatingCString: bytes) else { return nil }
        self = s
    }

    /// copia os bytes (a String do Swift não aponta para memória de fora) e, com freeWhenDone, solta o buffer
    public init?(bytesNoCopy bytes: UnsafeMutableRawPointer, length: Int, encoding: Encoding, freeWhenDone flag: Bool) {
        let buf = UnsafeRawBufferPointer(start: bytes, count: length)
        let s = String(bytes: buf, encoding: encoding)
        if flag { free(bytes) }
        guard let s else { return nil }
        self = s
    }
}

// MARK: - comparadores (SortComparator): String.StandardComparator e String.Comparator ficam em Sorting.swift
