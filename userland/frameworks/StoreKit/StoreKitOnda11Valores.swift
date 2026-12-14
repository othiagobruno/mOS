// mOS — StoreKit 2, onda 11: o valor JSON por trás dos tipos (BackingValue) com o resto da API @usableFromInline do
// StoreKit.swiftinterface (Codable, subscripts com set, conversões para os tipos do Foundation) e o NSDecimal dos
// preços. Os nomes e as assinaturas são os da Apple, para os nomes mangled ($s8StoreKit…) saírem iguais; o código é
// do mOS.
//
// Preço: no macOS o Decimal do Foundation é o NSDecimal do C (So9NSDecimala). O Foundation Swift do mOS tem um
// Decimal Swift próprio, então os membros de preço do StoreKit usam o NSDecimal do C declarado em
// include/StoreKit_mos.h (mesmo layout de 20 bytes do NSDecimal.h): o nome e o ABI batem com os do macOS. As contas
// aqui são só as que o StoreKit precisa (ler o número do JSON e dividir os milésimos do JWS por 1000).

import Foundation

// ---------------------------------------------------------------- NSDecimal (preços)
extension NSDecimal {
    /// zero normalizado (comprimento 0)
    static var _skZero: NSDecimal {
        NSDecimal(_exponent: 0, _length: 0, _isNegative: 0, _isCompact: 1, _reserved: 0, _mantissa: (0, 0, 0, 0, 0, 0, 0, 0))
    }

    /// mantissa inteira (até 64 bits), expoente decimal e sinal → NSDecimal compacto (sem zeros à direita)
    static func _sk(mantissa m0: UInt64, expoente e0: Int, negativo: Bool) -> NSDecimal {
        var m = m0
        var e = e0
        if m == 0 { return _skZero }
        while m % 10 == 0 && e < 127 { m /= 10; e += 1 }
        while e < -128 && m > 0 { m /= 10; e += 1 }
        if m == 0 { return _skZero }
        let w0 = UInt16(truncatingIfNeeded: m), w1 = UInt16(truncatingIfNeeded: m >> 16)
        let w2 = UInt16(truncatingIfNeeded: m >> 32), w3 = UInt16(truncatingIfNeeded: m >> 48)
        let n: UInt32 = w3 != 0 ? 4 : w2 != 0 ? 3 : w1 != 0 ? 2 : 1
        return NSDecimal(_exponent: Int32(max(-128, min(127, e))), _length: n, _isNegative: negativo ? 1 : 0,
                         _isCompact: 1, _reserved: 0, _mantissa: (w0, w1, w2, w3, 0, 0, 0, 0))
    }

    /// texto decimal do JSON: "-12.345", "0.99", "1e3"
    init?(_skTexto texto: String) {
        var u = Substring(texto.trimmingCharacters(in: .whitespaces))
        var neg = false
        if u.hasPrefix("-") { neg = true; u = u.dropFirst() } else if u.hasPrefix("+") { u = u.dropFirst() }
        var m: UInt64 = 0
        var e = 0
        var digitos = 0
        var ponto = false
        var resto = Substring("")
        for (i, c) in zip(u.indices, u) {
            if c == "." {
                if ponto { return nil }
                ponto = true
                continue
            }
            if c == "e" || c == "E" { resto = u[u.index(after: i)...]; break }
            guard let d = c.wholeNumberValue, c.isASCII else { return nil }
            digitos += 1
            // além de 19 algarismos o UInt64 não cabe: o algarismo cai e o expoente sobe (antes do ponto)
            if m <= (UInt64.max - 9) / 10 {
                m = m * 10 + UInt64(d)
                if ponto { e -= 1 }
            } else if !ponto {
                e += 1
            }
        }
        if digitos == 0 { return nil }
        if !resto.isEmpty {
            guard let x = Int(resto) else { return nil }
            e += x
        }
        self = NSDecimal._sk(mantissa: m, expoente: e, negativo: neg)
    }

    /// o valor dividido por 10^n (os milésimos do payload JWS)
    func _skDividido(porPotenciaDe10 n: Int) -> NSDecimal {
        if _length == 0 { return self }
        var r = self
        r._exponent = Int32(max(-128, Int(_exponent) - n))
        return r
    }

    /// texto decimal (para o JSON e os testes)
    var _skTexto: String {
        if _length == 0 { return "0" }
        let m = UInt64(_mantissa.0) | UInt64(_mantissa.1) << 16 | UInt64(_mantissa.2) << 32 | UInt64(_mantissa.3) << 48
        var s = String(m)
        let e = Int(_exponent)
        if e > 0 {
            s += String(repeating: "0", count: e)
        } else if e < 0 {
            let k = -e
            if s.count <= k { s = String(repeating: "0", count: k - s.count + 1) + s }
            s.insert(".", at: s.index(s.endIndex, offsetBy: -k))
        }
        return (_isNegative != 0 ? "-" : "") + s
    }

    @usableFromInline
    init?(_ value: BackingValue) {
        switch value {
        case .bigInt(let i):
            self = NSDecimal._sk(mantissa: i.magnitude, expoente: 0, negativo: i < 0)
        case .number(let d):
            guard d.isFinite, let v = NSDecimal(_skTexto: "\(d)") else { return nil }
            self = v
        case .string(let s):
            guard let v = NSDecimal(_skTexto: s) else { return nil }
            self = v
        default:
            return nil
        }
    }
}

// ---------------------------------------------------------------- BackingValue: o resto da API do SDK
/// valor do Foundation que não tem forma JSON
struct _SKValorNaoJSON: Error {}

extension BackingValue {
    public subscript(index: Int) -> BackingValue {
        get {
            if case .array(let a) = self, index >= 0, index < a.count { return a[index] }
            return .nil
        }
        set {
            guard case .array(var a) = self, index >= 0 else { return }
            while a.count <= index { a.append(.nil) }
            a[index] = newValue
            self = .array(a)
        }
    }

    /// um valor de JSONSerialization/plist (NSDictionary, NSArray, NSString, NSNumber, NSNull) ou os tipos Swift
    @usableFromInline
    init(foundation: Any) throws {
        switch foundation {
        case is NSNull: self = .nil
        case let b as Bool: self = .bool(b)
        case let i as Int: self = .bigInt(Int64(i))
        case let i as Int64: self = .bigInt(i)
        case let u as UInt64: self = u <= UInt64(Int64.max) ? .bigInt(Int64(u)) : .number(Double(u))
        case let d as Double: self = .number(d)
        case let f as Float: self = .number(Double(f))
        case let s as String: self = .string(s)
        case let a as [Any]: self = .array(try a.map { try BackingValue(foundation: $0) })
        case let d as [String: Any]:
            var o: [String: BackingValue] = [:]
            for (k, v) in d { o[k] = try BackingValue(foundation: v) }
            self = .dictionary(o)
        case let v as BackingValue: self = v
        default:
            throw _SKValorNaoJSON()
        }
    }

    @usableFromInline
    init<T>(_ value: T) where T: BinaryInteger {
        if let i = Int64(exactly: value) { self = .bigInt(i) } else { self = .number(Double(value)) }
    }

    /// o valor nos tipos do Foundation, como o JSONSerialization devolveria
    @usableFromInline
    var foundation: Any {
        switch self {
        case .nil: return NSNull()
        case .bool(let b): return b
        case .number(let d): return d
        case .bigInt(let i): return i
        case .string(let s): return s
        case .array(let a): return a.map { $0.foundation }
        case .dictionary(let d): return d.mapValues { $0.foundation }
        }
    }

    /// o tipo Swift do valor guardado
    @usableFromInline
    var type: any Any.Type {
        switch self {
        case .nil: return Optional<Any>.self
        case .bool: return Bool.self
        case .number: return Double.self
        case .bigInt: return Int64.self
        case .string: return String.self
        case .array: return [BackingValue].self
        case .dictionary: return [String: BackingValue].self
        }
    }

    @usableFromInline
    init?(_ value: BackingValue) {
        if case .nil = value { return nil }
        self = value
    }
}

extension BackingValue: CustomStringConvertible {
    public var description: String { jsonText }
}

extension BackingValue: CustomDebugStringConvertible {
    public var debugDescription: String { jsonText }
}

extension BackingValue: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        if c.decodeNil() { self = .nil; return }
        if let b = try? c.decode(Bool.self) { self = .bool(b); return }
        if let i = try? c.decode(Int64.self) { self = .bigInt(i); return }
        if let d = try? c.decode(Double.self) { self = .number(d); return }
        if let s = try? c.decode(String.self) { self = .string(s); return }
        if let a = try? c.decode([BackingValue].self) { self = .array(a); return }
        self = .dictionary(try c.decode([String: BackingValue].self))
    }
}

extension BackingValue: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        switch self {
        case .nil: try c.encodeNil()
        case .bool(let b): try c.encode(b)
        case .number(let d): try c.encode(d)
        case .bigInt(let i): try c.encode(i)
        case .string(let s): try c.encode(s)
        case .array(let a): try c.encode(a)
        case .dictionary(let d): try c.encode(d)
        }
    }
}

// ---------------------------------------------------------------- conversões do payload (as transform: do SDK)
extension BinaryInteger {
    @usableFromInline
    init?(_ value: BackingValue) {
        switch value {
        case .bigInt(let i): guard let v = Self(exactly: i) else { return nil }; self = v
        case .number(let d): guard let v = Self(exactly: d.rounded(.towardZero)) else { return nil }; self = v
        case .string(let s):
            if let i = Int64(s), let v = Self(exactly: i) { self = v } else if let u = UInt64(s), let v = Self(exactly: u) { self = v } else { return nil }
        case .bool(let b): self = b ? 1 : 0
        default: return nil
        }
    }
}

extension BinaryFloatingPoint {
    @usableFromInline
    init?(_ value: BackingValue) {
        switch value {
        case .number(let d): self = Self(d)
        case .bigInt(let i): self = Self(i)
        case .string(let s): guard let d = Double(s) else { return nil }; self = Self(d)
        default: return nil
        }
    }
}

extension Date {
    /// datas do payload JWS: milissegundos desde 1970
    @usableFromInline
    init?(_ value: BackingValue) {
        guard let ms = value.double else { return nil }
        self = Date(timeIntervalSince1970: ms / 1000)
    }
}

extension Data {
    /// bytes em base64 (deviceVerification)
    @usableFromInline
    init?(_ value: BackingValue) {
        guard case .string(let s) = value, let d = Data(base64Encoded: s) else { return nil }
        self = d
    }
}

extension Bool {
    @usableFromInline
    init?(_ value: BackingValue) {
        guard let b = value.bool else { return nil }
        self = b
    }
}

extension UUID {
    @usableFromInline
    init?(_ value: BackingValue) {
        guard case .string(let s) = value, let u = UUID(uuidString: s) else { return nil }
        self = u
    }
}

extension Array where Element == BackingValue {
    @usableFromInline
    init?(_ value: BackingValue) {
        guard case .array(let a) = value else { return nil }
        self = a
    }
}

extension Dictionary where Key == String, Value == BackingValue {
    @usableFromInline
    init?(_ value: BackingValue) {
        guard case .dictionary(let d) = value else { return nil }
        self = d
    }
}

extension AppStore.Environment {
    @usableFromInline
    init?(_ value: BackingValue) {
        guard case .string(let s) = value else { return nil }
        self.init(rawValue: s)
    }
}

extension Transaction.Reason {
    @usableFromInline
    init?(_ value: BackingValue) {
        guard case .string(let s) = value else { return nil }
        self.init(rawValue: s)
    }
}

extension Transaction.Offer.PaymentMode {
    @usableFromInline
    init?(_ value: BackingValue) {
        guard case .string(let s) = value else { return nil }
        self.init(rawValue: s)
    }
}

extension Locale.Currency {
    /// código ISO 4217 do payload ("BRL", "USD")
    @usableFromInline
    init?(_ value: BackingValue) {
        guard case .string(let s) = value, !s.isEmpty else { return nil }
        self.init(s)
    }
}

extension Product.SubscriptionPeriod {
    /// período ISO 8601 do payload ("P1M", "P2W")
    @usableFromInline
    init?(_ value: BackingValue) {
        guard case .string(let s) = value else { return nil }
        self.init(iso: s)
    }
}

// ---------------------------------------------------------------- forma transferível por XPC
extension BackingValue {
    /// o valor em objetos do Foundation (NSNull, NSNumber, NSString, NSArray, NSDictionary), a forma que vai numa
    /// mensagem XPC
    @usableFromInline
    var xpcAllowed: NSObject? {
        switch self {
        case .nil: return NSNull()
        case .bool(let b): return NSNumber(value: b)
        case .number(let d): return NSNumber(value: d)
        case .bigInt(let i): return NSNumber(value: i)
        case .string(let s): return NSString(string: s)
        case .array(let a): return NSArray(array: a.map { $0.xpcAllowed ?? NSNull() })
        case .dictionary(let d):
            let r = NSMutableDictionary()
            for (k, v) in d { r.setObject(v.xpcAllowed ?? NSNull(), forKey: NSString(string: k)) }
            return r
        }
    }
}
