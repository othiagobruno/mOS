// mOS — módulo Swift CoreText do SwiftUI.framework na variante com interop ObjC. Toda a API vem do cabeçalho
// include/MOSCoreTextC.h (nomes da Apple) e é implementada pelo CoreText do libSystem; aqui ficam só as conversões
// Swift <-> CF que o código do OpenSwiftUIMOS/Replace usa (_mosCF, _mosDict...), agora pelo bridging do Foundation,
// e as conformâncias que o Swift da Apple dá aos tipos do CoreText. Substitui o CoreText.swift da variante nativa
// (userland/sdk/openswiftui/swift/CoreText), que trazia métricas aproximadas e objetos CF no formato Swift.
@_exported import Foundation
@_exported import _MOSCoreTextC

public typealias CTFontLegibilityWeightRaw = CFIndex

// MARK: - conversões Swift <-> CF

public protocol _MOSCFConvertible { var _mosCFValue: CFTypeRef { get } }
public protocol _MOSCFKey { var _mosCFKey: CFString { get } }

extension CFString: _MOSCFKey { public var _mosCFKey: CFString { self } }
extension String: _MOSCFKey, _MOSCFConvertible {
    public var _mosCFKey: CFString { self as NSString as CFString }
    public var _mosCFValue: CFTypeRef { self as NSString as CFString }
}
extension Int: _MOSCFConvertible { public var _mosCFValue: CFTypeRef { NSNumber(value: self) } }
extension Int32: _MOSCFConvertible { public var _mosCFValue: CFTypeRef { NSNumber(value: self) } }
extension UInt32: _MOSCFConvertible { public var _mosCFValue: CFTypeRef { NSNumber(value: self) } }
extension Double: _MOSCFConvertible { public var _mosCFValue: CFTypeRef { NSNumber(value: self) } }
extension Float: _MOSCFConvertible { public var _mosCFValue: CFTypeRef { NSNumber(value: self) } }
extension CGFloat: _MOSCFConvertible { public var _mosCFValue: CFTypeRef { NSNumber(value: Double(self)) } }
extension Bool: _MOSCFConvertible { public var _mosCFValue: CFTypeRef { self ? kCFBooleanTrue : kCFBooleanFalse } }
extension CTFontLegibilityWeight: _MOSCFConvertible { public var _mosCFValue: CFTypeRef { NSNumber(value: rawValue) } }
extension Array: _MOSCFConvertible {
    public var _mosCFValue: CFTypeRef { (compactMap { _mosToCF($0) } as [AnyObject]) as NSArray }
}
extension Dictionary: _MOSCFConvertible where Key: _MOSCFKey {
    public var _mosCFValue: CFTypeRef { _mosCF }
    public var _mosCF: CFDictionary {
        let d = NSMutableDictionary()
        for (k, v) in self { if let cv = _mosToCF(v) { d.setObject(cv, forKey: k._mosCFKey as NSString) } }
        return d as CFDictionary
    }
}
public protocol _MOSOptional { var _mosWrapped: Any? { get } }
extension Optional: _MOSOptional { public var _mosWrapped: Any? { self.map { $0 as Any } } }

public func _mosToCF(_ v: Any) -> CFTypeRef? {
    if let c = v as? _MOSCFConvertible { return c._mosCFValue }
    if let o = v as? _MOSOptional { return o._mosWrapped.flatMap { _mosToCF($0) } }
    if type(of: v) is AnyClass { return v as AnyObject }
    return nil
}
public func _mosCFNumber(_ v: Int) -> CFNumber { NSNumber(value: v) as CFNumber }
public func _mosCFNumber(_ v: Double) -> CFNumber { NSNumber(value: v) as CFNumber }
public func _mosCFNumber(_ v: CGFloat) -> CFNumber { NSNumber(value: Double(v)) as CFNumber }
public func _mosCFString(_ s: String) -> CFString { s as NSString as CFString }
public func _mosString(_ s: CFString) -> String { s as NSString as String }
public func _mosSwiftDict(_ d: CFDictionary) -> [CFString: Any] {
    var out: [CFString: Any] = [:]
    let nd = d as NSDictionary
    for k in nd.allKeys {
        guard let ks = k as? NSString, let v = nd.object(forKey: ks) else { continue }
        out[ks as CFString] = v
    }
    return out
}
extension CFDictionary {
    public var _mosDict: [CFString: Any]? { _mosSwiftDict(self) }
    public var _mosStringDict: [String: Any]? {
        var out: [String: Any] = [:]
        for (k, v) in _mosSwiftDict(self) { out[_mosString(k)] = v }
        return out
    }
}
extension Optional where Wrapped == AnyObject {
    public var _mosDict: [CFString: Any]? {
        guard let o = self, CFGetTypeID(o) == CFDictionaryGetTypeID() else { return nil }
        return _mosSwiftDict(unsafeBitCast(o, to: CFDictionary.self))
    }
    public var _mosStringDict: [String: Any]? {
        guard let o = self, CFGetTypeID(o) == CFDictionaryGetTypeID() else { return nil }
        return unsafeBitCast(o, to: CFDictionary.self)._mosStringDict
    }
}

// MARK: - conformâncias que o Swift da Apple dá aos tipos do CoreText

extension CTCompositionLanguage: Codable {}

// MARK: - AttributedString.LineHeight (macOS 26)

/// A altura de linha de um texto, com os casos do CoreText da Apple: variável (a da fonte), normal, apertada, solta,
/// múltiplo da altura, acréscimo ao entrelinha e altura exata em pontos.
@available(macOS 26.0, *)
extension AttributedString {
    public struct LineHeight: Codable, Hashable, Sendable {
        enum Tipo: Codable, Hashable, Sendable {
            case variable, normal, tight, loose
            case multiple(CGFloat)
            case leading(CGFloat)
            case exact(CGFloat)
        }
        let tipo: Tipo

        public static var variable: LineHeight { LineHeight(tipo: .variable) }
        public static var normal: LineHeight { LineHeight(tipo: .normal) }
        public static var tight: LineHeight { LineHeight(tipo: .tight) }
        public static var loose: LineHeight { LineHeight(tipo: .loose) }
        public static func multiple(factor: CGFloat) -> LineHeight { LineHeight(tipo: .multiple(factor)) }
        public static func leading(increase: CGFloat) -> LineHeight { LineHeight(tipo: .leading(increase)) }
        public static func exact(points: CGFloat) -> LineHeight { LineHeight(tipo: .exact(points)) }

        public static func == (a: LineHeight, b: LineHeight) -> Bool { a.tipo == b.tipo }
        public func hash(into hasher: inout Hasher) { hasher.combine(tipo) }
        public func encode(to encoder: any Encoder) throws { try tipo.encode(to: encoder) }
        public init(from decoder: any Decoder) throws { tipo = try Tipo(from: decoder) }
        init(tipo: Tipo) { self.tipo = tipo }

        /// O layout aplica o fator à altura natural de cada linha, depois de medir as fontes.
        public var _mosMetricas: (fator: CGFloat, exata: CGFloat, entrelinhas: CGFloat) {
            switch tipo {
            case .variable, .normal: return (1, 0, 0)
            case .tight: return (0.92, 0, 0)
            case .loose: return (1.17, 0, 0)
            case .multiple(let f): return (f, 0, 0)
            case .leading(let a): return (1, 0, a)
            case .exact(let p): return (1, p, 0)
            }
        }

        /// O espaço a mais entre as linhas, em pontos, para uma fonte do tamanho dado; nil quando é o da fonte.
        public func _mosEspacoExtra(tamanhoDaFonte t: CGFloat) -> CGFloat? {
            let natural = t * 1.2
            switch tipo {
            case .variable, .normal: return nil
            case .tight: return -t * 0.1
            case .loose: return t * 0.2
            case .multiple(let f): return natural * (f - 1)
            case .leading(let a): return a
            case .exact(let p): return p - natural
            }
        }
    }
}
