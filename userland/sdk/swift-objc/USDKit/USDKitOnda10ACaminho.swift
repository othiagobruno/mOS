// mOS — overlay Swift do USDKit, núcleo (g01): USDLayer.Path, o caminho de namespace do Sdf. O texto segue a sintaxe do
// SdfPath: "/A/B" (prim), "/A{set=v}B" (seleção de variante), "/A.attr" ou "/A.ns:attr" (propriedade),
// "/A.rel[/T]" (alvo), "/A.rel[/T].x" (atributo relacional), "/A.attr.mapper[/T]" e ".expression"; caminhos relativos
// com "." e "..". O caminho fica guardado normalizado e as operações trabalham sobre a lista de elementos.
import Foundation

/// um elemento de caminho
internal enum _USDElem: Hashable {
    case prim(String)
    case pai
    case variante(String, String)
    case prop(String)
    case alvo(String)
    case relAttr(String)
    case mapper(String)
    case mapperArg(String)
    case expressao
}

internal struct _USDCaminhoPartes {
    var absoluto: Bool
    var e: [_USDElem]
}

extension USDLayer.Path {
    // ------------------------------------------------------------ análise e escrita

    internal static func _ehIdent(_ s: Substring, namespaced: Bool) -> Bool {
        guard !s.isEmpty else { return false }
        for parte in (namespaced ? s.split(separator: ":", omittingEmptySubsequences: false) : [s]) {
            guard let p = parte.first, p == "_" || p.isLetter else { return false }
            for c in parte where !(c == "_" || c.isLetter || c.isNumber) { return false }
        }
        return true
    }

    internal static func _analisar(_ texto: String) -> _USDCaminhoPartes? {
        let s = Array(texto)
        if s.isEmpty { return _USDCaminhoPartes(absoluto: false, e: []) }
        var i = 0
        var r = _USDCaminhoPartes(absoluto: false, e: [])
        if s[0] == "/" { r.absoluto = true; i = 1 }
        func ident(_ ns: Bool) -> String? {
            var j = i
            while j < s.count, s[j] == "_" || s[j].isLetter || s[j].isNumber || (ns && s[j] == ":") { j += 1 }
            guard j > i else { return nil }
            let t = String(s[i..<j])
            guard _ehIdent(Substring(t), namespaced: ns) else { return nil }
            i = j
            return t
        }
        func entreColchetes() -> String? {
            guard i < s.count, s[i] == "[" else { return nil }
            var nivel = 0, j = i
            while j < s.count {
                if s[j] == "[" { nivel += 1 } else if s[j] == "]" { nivel -= 1; if nivel == 0 { break } }
                j += 1
            }
            guard j < s.count else { return nil }
            let dentro = String(s[(i + 1)..<j])
            i = j + 1
            guard let n = _normalizar(dentro), !n.isEmpty else { return nil }
            return n
        }
        // ---- parte de prim
        var esperaPrim = true
        if !r.absoluto, s.count == 1, s[0] == "." { return r }
        while i < s.count {
            if esperaPrim {
                if !r.absoluto, i + 1 < s.count, s[i] == ".", s[i + 1] == ".",
                   r.e.allSatisfy({ $0 == .pai }) {
                    r.e.append(.pai); i += 2
                } else if !r.absoluto, r.e.isEmpty, s[i] == "." , i + 1 < s.count, s[i + 1] != "." {
                    break // propriedade da raiz relativa: ".x"
                } else if let n = ident(false) {
                    r.e.append(.prim(n))
                } else if s[i] == "." && !r.e.isEmpty && (r.e.last == .pai) {
                    break
                } else { return nil }
                // seleções de variante logo após a prim
                while i < s.count, s[i] == "{" {
                    guard let fim = s[i...].firstIndex(of: "}") else { return nil }
                    let dentro = String(s[(i + 1)..<fim])
                    guard let eq = dentro.firstIndex(of: "=") else { return nil }
                    let conj = dentro[..<eq].trimmingCharacters(in: .whitespaces)
                    let vari = dentro[dentro.index(after: eq)...].trimmingCharacters(in: .whitespaces)
                    guard _ehIdent(Substring(conj), namespaced: false) else { return nil }
                    guard vari.isEmpty || vari.allSatisfy({ $0 == "_" || $0 == "-" || $0 == "|" || $0.isLetter || $0.isNumber }) else { return nil }
                    r.e.append(.variante(conj, vari))
                    i = fim + 1
                }
                if i >= s.count { break }
                if s[i] == "/" {
                    i += 1
                    guard i < s.count else { return nil }
                    esperaPrim = true
                } else if s[i] == "." {
                    break
                } else if case .variante = r.e.last {
                    esperaPrim = true // "/A{v=x}B"
                } else { return nil }
            }
        }
        // ---- parte de propriedade
        if i < s.count {
            guard s[i] == "." else { return nil }
            i += 1
            guard let p = ident(true) else { return nil }
            r.e.append(.prop(p))
            while i < s.count {
                if s[i] == "[" {
                    guard let t = entreColchetes() else { return nil }
                    if case .mapper = r.e.last { return nil }
                    r.e.append(.alvo(t))
                } else if s[i] == "." {
                    i += 1
                    guard let n = ident(true) else { return nil }
                    if n == "mapper", i < s.count, s[i] == "[" {
                        guard let t = entreColchetes() else { return nil }
                        r.e.append(.mapper(t))
                    } else if n == "expression", i == s.count, case .prop = r.e.last {
                        r.e.append(.expressao)
                    } else if case .alvo = r.e.last {
                        r.e.append(.relAttr(n))
                    } else if case .mapper = r.e.last {
                        r.e.append(.mapperArg(n))
                    } else { return nil }
                } else { return nil }
            }
        }
        return r
    }

    internal static func _escrever(_ p: _USDCaminhoPartes) -> String {
        if p.e.isEmpty { return p.absoluto ? "/" : "." }
        var t = p.absoluto ? "/" : ""
        var anterior: _USDElem? = nil
        for el in p.e {
            switch el {
            case .prim(let n):
                if let a = anterior {
                    if case .variante = a {} else { t += "/" }
                }
                t += n
            case .pai:
                if anterior != nil { t += "/" }
                t += ".."
            case .variante(let c, let v): t += "{\(c)=\(v)}"
            case .prop(let n):
                if anterior == .pai { t += "/" }
                t += "." + n
            case .alvo(let a): t += "[\(a)]"
            case .relAttr(let n): t += "." + n
            case .mapper(let a): t += ".mapper[\(a)]"
            case .mapperArg(let n): t += "." + n
            case .expressao: t += ".expression"
            }
            anterior = el
        }
        return t
    }

    /// texto normalizado ou nil se inválido ("" fica vazio)
    internal static func _normalizar(_ s: String) -> String? {
        let t = s.trimmingCharacters(in: .whitespaces)
        if t.isEmpty { return "" }
        guard let p = _analisar(t) else { return nil }
        return _escrever(p)
    }

    internal var _partes: _USDCaminhoPartes {
        _t.isEmpty ? _USDCaminhoPartes(absoluto: false, e: []) : (USDLayer.Path._analisar(_t) ?? _USDCaminhoPartes(absoluto: false, e: []))
    }

    internal init(_partes p: _USDCaminhoPartes) { self.init(_texto: USDLayer.Path._escrever(p)) }

    internal var _vazio: Bool { _t.isEmpty }

    // ------------------------------------------------------------ tipo

    public enum Kind : Sendable {
        case empty
        case absoluteRoot
        case prim
        case property
        case primVariantSelection
        case target
        case mapper
        case mapperArgument
        case expression
    }

    public var kind: USDLayer.Path.Kind {
        if _t.isEmpty { return .empty }
        if _t == "/" { return .absoluteRoot }
        guard let ultimo = _partes.e.last else { return .prim }
        switch ultimo {
        case .prim, .pai: return .prim
        case .variante: return .primVariantSelection
        case .prop, .relAttr: return .property
        case .alvo: return .target
        case .mapper: return .mapper
        case .mapperArg: return .mapperArgument
        case .expressao: return .expression
        }
    }

    internal var _ehPrim: Bool { let k = kind; return k == .prim || k == .primVariantSelection }
    internal var _ehPropriedade: Bool { kind == .property }
}

extension USDLayer.Path {
    public var isAbsolute: Bool { _t.hasPrefix("/") }
    public var isRootPrim: Bool {
        let p = _partes
        guard p.absoluto, p.e.count == 1, case .prim = p.e[0] else { return false }
        return true
    }
    public var isPrimProperty: Bool {
        let p = _partes
        guard case .prop = p.e.last else { return false }
        return p.e.dropLast().allSatisfy { if case .prim = $0 { return true }; if case .variante = $0 { return true }; return $0 == .pai }
    }
    public var isNamespacedProperty: Bool {
        guard case .prop(let n) = _partes.e.last else { return false }
        return n.contains(":")
    }
    public var isRelationalAttribute: Bool {
        if case .relAttr = _partes.e.last { return true }
        return false
    }
}

extension USDLayer.Path {
    public var name: USDToken {
        guard let u = _partes.e.last else { return USDToken(_t == "." ? "." : "") }
        switch u {
        case .prim(let n), .prop(let n), .relAttr(let n), .mapperArg(let n): return USDToken(n)
        case .pai: return USDToken("..")
        case .variante(_, let v): return USDToken(v)
        case .alvo(let a), .mapper(let a): return USDToken(a)
        case .expressao: return USDToken("expression")
        }
    }

    public var depth: Int { _partes.e.count }

    public var target: USDLayer.Path? {
        for el in _partes.e.reversed() {
            if case .alvo(let a) = el { return USDLayer.Path(_texto: a) }
            if case .mapper(let a) = el { return USDLayer.Path(_texto: a) }
        }
        return nil
    }

    public var variantSelection: (set: String, variant: String)? {
        for el in _partes.e.reversed() {
            if case .variante(let c, let v) = el { return (c, v) }
            if case .prim = el { return nil }
        }
        return nil
    }
}

extension USDLayer.Path {
    public var parent: USDLayer.Path? {
        if _t.isEmpty || _t == "/" { return nil }
        var p = _partes
        if !p.absoluto, p.e.isEmpty || p.e.last == .pai {
            p.e.append(.pai)
            return USDLayer.Path(_partes: p)
        }
        p.e.removeLast()
        return USDLayer.Path(_partes: p)
    }

    public var primPath: USDLayer.Path {
        if _t.isEmpty { return .empty }
        var p = _partes
        while let u = p.e.last {
            if case .prim = u { break }
            if u == .pai { break }
            p.e.removeLast()
        }
        return USDLayer.Path(_partes: p)
    }

    public var ancestors: [USDLayer.Path] {
        var r: [USDLayer.Path] = []
        var p = _partes
        while !p.e.isEmpty, p.e.last != .pai {
            r.append(USDLayer.Path(_partes: p))
            p.e.removeLast()
        }
        return r
    }
}

extension USDLayer.Path {
    public func appending(path newSuffix: USDLayer.Path) -> USDLayer.Path {
        if newSuffix._t.isEmpty || _t.isEmpty { return .empty }
        if newSuffix.isAbsolute { return newSuffix }
        var p = _partes
        for el in newSuffix._partes.e {
            if el == .pai {
                if let u = p.e.last, u != .pai { p.e.removeLast() }
                else if p.absoluto { return .empty }
                else { p.e.append(.pai) }
            } else { p.e.append(el) }
        }
        return USDLayer.Path(_partes: p)
    }

    private func _com(_ el: _USDElem, exigePrim: Bool) -> USDLayer.Path {
        if _t.isEmpty { return .empty }
        if exigePrim && !_ehPrim && !(_t == "/" ) { return .empty }
        var p = _partes
        p.e.append(el)
        let texto = USDLayer.Path._escrever(p)
        return USDLayer.Path._analisar(texto) == nil ? .empty : USDLayer.Path(_texto: texto)
    }

    public func appending(child name: USDToken) -> USDLayer.Path {
        guard USDLayer.Path._ehIdent(Substring(name.string), namespaced: false) else { return .empty }
        return _com(.prim(name.string), exigePrim: true)
    }
    public func appending(property name: USDToken) -> USDLayer.Path {
        guard _t != "/", USDLayer.Path._ehIdent(Substring(name.string), namespaced: true) else { return .empty }
        return _com(.prop(name.string), exigePrim: true)
    }
    public func appending(variantSet: USDToken, variant: USDToken) -> USDLayer.Path {
        guard _t != "/", kind == .prim || kind == .primVariantSelection else { return .empty }
        return _com(.variante(variantSet.string, variant.string), exigePrim: true)
    }
    public func appending(target name: USDLayer.Path) -> USDLayer.Path {
        guard kind == .property, !name._t.isEmpty else { return .empty }
        return _com(.alvo(name._t), exigePrim: false)
    }
    public func appending(relationalAttribute name: USDToken) -> USDLayer.Path {
        guard kind == .target else { return .empty }
        return _com(.relAttr(name.string), exigePrim: false)
    }
}

extension USDLayer.Path {
    public func replacing(name newName: USDToken) -> USDLayer.Path {
        var p = _partes
        guard let u = p.e.last else { return .empty }
        switch u {
        case .prim: p.e[p.e.count - 1] = .prim(newName.string)
        case .prop: p.e[p.e.count - 1] = .prop(newName.string)
        case .relAttr: p.e[p.e.count - 1] = .relAttr(newName.string)
        case .mapperArg: p.e[p.e.count - 1] = .mapperArg(newName.string)
        default: return .empty
        }
        return USDLayer.Path(validating: USDLayer.Path._escrever(p)) ?? .empty
    }

    public func replacing(target newTarget: USDLayer.Path) -> USDLayer.Path {
        var p = _partes
        guard let i = p.e.lastIndex(where: { if case .alvo = $0 { return true }; if case .mapper = $0 { return true }; return false }) else { return .empty }
        if case .alvo = p.e[i] { p.e[i] = .alvo(newTarget._t) } else { p.e[i] = .mapper(newTarget._t) }
        return USDLayer.Path(_partes: p)
    }

    public func strippingAllVariantSelections() -> USDLayer.Path {
        if _t.isEmpty { return self }
        var p = _partes
        p.e = p.e.compactMap { el -> _USDElem? in
            switch el {
            case .variante: return nil
            case .alvo(let a): return .alvo(USDLayer.Path(_texto: a).strippingAllVariantSelections()._t)
            case .mapper(let a): return .mapper(USDLayer.Path(_texto: a).strippingAllVariantSelections()._t)
            default: return el
            }
        }
        return USDLayer.Path(_partes: p)
    }

    public func absolute(at anchor: USDLayer.Path) -> USDLayer.Path {
        if isAbsolute || _t.isEmpty { return self }
        guard anchor.isAbsolute else { return .empty }
        return anchor.appending(path: self)
    }

    public func relative(to anchor: USDLayer.Path) -> USDLayer.Path {
        guard isAbsolute, anchor.isAbsolute else { return self }
        let a = _partes.e, b = anchor._partes.e
        var k = 0
        while k < a.count, k < b.count, a[k] == b[k] { k += 1 }
        var r = _USDCaminhoPartes(absoluto: false, e: Array(repeating: .pai, count: b.count - k))
        r.e += a[k...]
        return USDLayer.Path(_partes: r)
    }

    public func hasPrefix(_ prefix: USDLayer.Path) -> Bool {
        if _t.isEmpty || prefix._t.isEmpty { return false }
        let a = _partes, b = prefix._partes
        guard a.absoluto == b.absoluto, b.e.count <= a.e.count else { return false }
        return Array(a.e[..<b.e.count]) == b.e
    }

    public func commonPrefix(with other: USDLayer.Path) -> USDLayer.Path {
        if _t.isEmpty || other._t.isEmpty { return .empty }
        let a = _partes, b = other._partes
        guard a.absoluto == b.absoluto else { return .empty }
        var k = 0
        while k < a.e.count, k < b.e.count, a.e[k] == b.e[k] { k += 1 }
        return USDLayer.Path(_partes: _USDCaminhoPartes(absoluto: a.absoluto, e: Array(a.e[..<k])))
    }
}

extension USDLayer.Path : ExpressibleByStringLiteral {
    public init(stringLiteral: String) { self.init(stringLiteral) }
    public typealias ExtendedGraphemeClusterLiteralType = String
    public typealias StringLiteralType = String
    public typealias UnicodeScalarLiteralType = String
}

extension USDLayer.Path : ExpressibleByStringInterpolation {
    public typealias StringInterpolation = DefaultStringInterpolation
}

extension USDLayer.Path : Equatable {
    public static func == (lhs: USDLayer.Path, rhs: USDLayer.Path) -> Bool { lhs._t == rhs._t }
}

extension USDLayer.Path : Comparable {
    /// ordem do SdfPath: elemento a elemento, prefixo antes do caminho mais longo
    public static func < (lhs: USDLayer.Path, rhs: USDLayer.Path) -> Bool {
        let a = lhs._partes, b = rhs._partes
        if a.absoluto != b.absoluto { return a.absoluto }
        for (x, y) in zip(a.e, b.e) where x != y {
            return USDLayer.Path._escrever(_USDCaminhoPartes(absoluto: false, e: [x])) < USDLayer.Path._escrever(_USDCaminhoPartes(absoluto: false, e: [y]))
        }
        return a.e.count < b.e.count
    }
}

extension USDLayer.Path : Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(_t) }
}

extension USDLayer.Path : CustomStringConvertible {
    public var description: String { _t }
}

extension USDLayer.Path : _USDNomeTipo {
    static var _mosNomeTipo: String { "SdfPath" }
}

extension USDLayer.Path : USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is USDLayer.Path }
    public static func _get(_ value: USDValue) -> USDLayer.Path { value._mosCaixa as? USDLayer.Path ?? .empty }
    public func _set() -> USDValue { USDValue(_mosCaixa: self) }
    public static func _makeArray() -> USDArray<USDLayer.Path> { USDArray(_mosElementos: []) }
    public func _appendTo(_ array: inout USDArray<USDLayer.Path>) { array._mosElementos.append(self) }
    public static func _getElement(from array: USDArray<USDLayer.Path>, at index: Int) -> USDLayer.Path { array._mosElementos[index] }
    public static func _arrayCount(_ array: USDArray<USDLayer.Path>) -> Int { array._mosElementos.count }
}
