// mOS — overlay Swift do USDKit, núcleo (g01): leitura e escrita do formato texto do USD (.usda), implementação
// própria (sem código do OpenUSD). Cobre o cabeçalho "#usda 1.0", os metadados da camada (defaultPrim, subLayers com
// offset/scale, tempos, upAxis, customLayerData), def/over/class com tipo, metadados de prim (kind, active,
// references/payload/inherits/specializes com prepend/append/delete, variants e variantSets, customData, apiSchemas),
// atributos com custom/uniform, valores escalares, tuplas, matrizes, quatérnios e arrays, .timeSamples e .connect,
// rel com alvos, reorder e variantSet "x" = { "v" { ... } }. Também o zip sem compressão do pacote .usdz.
import Foundation

// ---------------------------------------------------------------- análise léxica

internal enum _USDALex: Equatable {
    case ident(String)
    case numero(String)
    case texto(String)
    case asset(String)
    case caminho(String)
    case sinal(Character)
    case fim
}

internal struct _USDALexer {
    let s: [Character]
    var i = 0
    var linha = 1

    init(_ texto: String) { s = Array(texto) }

    mutating func pularEspacos() {
        while i < s.count {
            let c = s[i]
            if c == "\n" { linha += 1; i += 1 }
            else if c.isWhitespace { i += 1 }
            else if c == "#" { while i < s.count, s[i] != "\n" { i += 1 } }
            else { break }
        }
    }

    mutating func proximo() throws -> _USDALex {
        pularEspacos()
        guard i < s.count else { return .fim }
        let c = s[i]
        if c == "\"" || c == "'" {
            let triplo = i + 2 < s.count && s[i + 1] == c && s[i + 2] == c
            i += triplo ? 3 : 1
            var r = ""
            while true {
                guard i < s.count else { throw _USDErro("usda: texto sem fim na linha \(linha)") }
                let x = s[i]
                if triplo {
                    if x == c, i + 2 < s.count, s[i + 1] == c, s[i + 2] == c { i += 3; break }
                } else if x == c { i += 1; break }
                if x == "\n" { linha += 1 }
                if x == "\\", i + 1 < s.count {
                    let e = s[i + 1]
                    switch e {
                    case "n": r.append("\n")
                    case "t": r.append("\t")
                    case "r": r.append("\r")
                    case "0": r.append("\0")
                    default: r.append(e)
                    }
                    i += 2
                    continue
                }
                r.append(x); i += 1
            }
            return .texto(r)
        }
        if c == "@" {
            let triplo = i + 2 < s.count && s[i + 1] == "@" && s[i + 2] == "@"
            i += triplo ? 3 : 1
            var r = ""
            while i < s.count {
                if triplo { if s[i] == "@", i + 2 < s.count, s[i + 1] == "@", s[i + 2] == "@" { i += 3; return .asset(r) } }
                else if s[i] == "@" { i += 1; return .asset(r) }
                r.append(s[i]); i += 1
            }
            throw _USDErro("usda: asset sem fim na linha \(linha)")
        }
        if c == "<" {
            i += 1
            var r = ""
            while i < s.count, s[i] != ">" { r.append(s[i]); i += 1 }
            guard i < s.count else { throw _USDErro("usda: caminho sem fim na linha \(linha)") }
            i += 1
            return .caminho(r)
        }
        if c.isNumber || ((c == "-" || c == "+" || c == ".") && i + 1 < s.count && (s[i + 1].isNumber || s[i + 1] == ".")) {
            var r = String(c); i += 1
            while i < s.count, s[i].isNumber || s[i] == "." || s[i] == "e" || s[i] == "E"
                    || ((s[i] == "-" || s[i] == "+") && (s[i - 1] == "e" || s[i - 1] == "E")) {
                r.append(s[i]); i += 1
            }
            return .numero(r)
        }
        if c == "_" || c.isLetter || (c == "-" && i + 1 < s.count && s[i + 1].isLetter) {
            var r = String(c); i += 1
            while i < s.count, s[i] == "_" || s[i].isLetter || s[i].isNumber || s[i] == ":" {
                // "0: x" não chega aqui; "a:b" é nome com namespace
                r.append(s[i]); i += 1
            }
            return .ident(r)
        }
        i += 1
        return .sinal(c)
    }
}

/// valor bruto antes de saber o tipo
internal indirect enum _USDABruto {
    case numero(String)
    case texto(String)
    case ident(String)
    case asset(String)
    case caminho(String)
    case tupla([_USDABruto])
    case lista([_USDABruto])
    case dic([(tipo: String, chave: String, valor: _USDABruto)])
    case amostras([(Double, _USDABruto)])
    /// referência/payload/sub-camada: asset, caminho e (offset = ; scale = ) ou outros pares
    case ref(String?, String?, [(String, _USDABruto)])
    case nenhum

    var double: Double? {
        switch self {
        case .numero(let n): return Double(n)
        case .ident(let n):
            switch n.lowercased() {
            case "inf": return .infinity
            case "-inf": return -.infinity
            case "nan": return .nan
            case "true": return 1
            case "false": return 0
            default: return nil
            }
        default: return nil
        }
    }
    var textoOuIdent: String? {
        switch self {
        case .texto(let t), .ident(let t): return t
        default: return nil
        }
    }
    var itens: [_USDABruto] {
        switch self {
        case .lista(let l), .tupla(let l): return l
        case .nenhum: return []
        default: return [self]
        }
    }
}

internal struct _USDAParser {
    var lex: _USDALexer
    var atual: _USDALex = .fim

    init(_ texto: String) throws {
        var t = texto
        if t.hasPrefix("#usda") || t.hasPrefix("#sdf") {
            if let fim = t.firstIndex(of: "\n") { t = String(t[fim...]) } else { t = "" }
        } else if !t.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
            throw _USDErro("usda: falta o cabeçalho #usda 1.0")
        }
        lex = _USDALexer(t)
        atual = try lex.proximo()
    }

    mutating func avancar() throws { atual = try lex.proximo() }

    func erro(_ m: String) -> _USDErro { _USDErro("usda, linha \(lex.linha): \(m)") }

    mutating func esperar(_ c: Character) throws {
        guard atual == .sinal(c) else { throw erro("esperava '\(c)'") }
        try avancar()
    }

    mutating func eh(_ c: Character) -> Bool { atual == .sinal(c) }

    mutating func ident() throws -> String {
        guard case .ident(let n) = atual else { throw erro("esperava um nome") }
        try avancar()
        return n
    }

    mutating func nomeOuTexto() throws -> String {
        switch atual {
        case .ident(let n), .texto(let n): try avancar(); return n
        default: throw erro("esperava um nome")
        }
    }

    /// valor genérico
    mutating func valor() throws -> _USDABruto {
        switch atual {
        case .numero(let n): try avancar(); return .numero(n)
        case .texto(let t): try avancar(); return .texto(t)
        case .ident(let n):
            try avancar()
            return n == "None" ? .nenhum : .ident(n)
        case .asset(let a):
            try avancar()
            var cam: String? = nil
            if case .caminho(let p) = atual { cam = p; try avancar() }
            return .ref(a, cam, try paresDeRef())
        case .caminho(let p):
            try avancar()
            let pares = try paresDeRef()
            return pares.isEmpty ? .caminho(p) : .ref(nil, p, pares)
        case .sinal("["):
            try avancar()
            var l: [_USDABruto] = []
            while !eh("]") {
                l.append(try valor())
                if eh(",") { try avancar() } else { break }
            }
            try esperar("]")
            return .lista(l)
        case .sinal("("):
            try avancar()
            var l: [_USDABruto] = []
            while !eh(")") {
                l.append(try valor())
                if eh(",") { try avancar() } else { break }
            }
            try esperar(")")
            return .tupla(l)
        case .sinal("{"):
            try avancar()
            if eh("}") { try avancar(); return .dic([]) }
            if case .numero = atual {
                var a: [(Double, _USDABruto)] = []
                while !eh("}") {
                    guard let t = try valor().double else { throw erro("tempo inválido") }
                    try esperar(":")
                    a.append((t, try valor()))
                    if eh(",") { try avancar() }
                }
                try esperar("}")
                return .amostras(a)
            }
            // dicionário de caminhos (relocates = { <origem>: <destino> }): vira lista de tuplas de caminhos
            if case .caminho = atual {
                var pares: [_USDABruto] = []
                while !eh("}") {
                    let o = try valor()
                    try esperar(":")
                    pares.append(.tupla([o, try valor()]))
                    if eh(",") { try avancar() }
                }
                try esperar("}")
                return .lista(pares)
            }
            var d: [(tipo: String, chave: String, valor: _USDABruto)] = []
            while !eh("}") {
                var tipo = try ident()
                if eh("[") { try avancar(); try esperar("]"); tipo += "[]" }
                let chave = try nomeOuTexto()
                try esperar("=")
                d.append((tipo, chave, try valor()))
                if eh(",") || eh(";") { try avancar() }
            }
            try esperar("}")
            return .dic(d)
        default:
            throw erro("valor inesperado")
        }
    }

    /// "(offset = 1; scale = 2)" depois de um asset/caminho
    mutating func paresDeRef() throws -> [(String, _USDABruto)] {
        guard eh("(") else { return [] }
        // só é bloco de pares se vier "nome =" logo depois
        let salvo = (lex, atual)
        try avancar()
        if eh(")") { try avancar(); return [] }
        guard case .ident = atual else { (lex, atual) = salvo; return [] }
        let salvo2 = (lex, atual)
        try avancar()
        guard eh("=") else { (lex, atual) = salvo; return [] }
        (lex, atual) = salvo2
        var r: [(String, _USDABruto)] = []
        while !eh(")") {
            let k = try ident()
            try esperar("=")
            r.append((k, try valor()))
            if eh(";") || eh(",") { try avancar() }
        }
        try esperar(")")
        return r
    }
}

// ---------------------------------------------------------------- conversão bruto → USDValue

internal enum _USDAConv {
    static func lista<T: USDValueProtocol>(_ b: _USDABruto, _ f: (_USDABruto) -> T?) -> USDValue? {
        var r: [T] = []
        for x in b.itens { guard let v = f(x) else { return nil }; r.append(v) }
        return USDValue(_mosCaixa: USDArray(_mosElementos: r))
    }
    static func nums(_ b: _USDABruto, _ n: Int) -> [Double]? {
        let l = b.itens.compactMap(\.double)
        return l.count == n ? l : nil
    }
    static func matriz(_ b: _USDABruto, _ n: Int) -> [Double]? {
        let linhas = b.itens
        guard linhas.count == n else { return nil }
        var r: [Double] = []
        for l in linhas { guard let x = nums(l, n) else { return nil }; r += x }
        return r
    }
    static func f(_ d: Double) -> Float { Float(d) }

    static func escalar(_ tipo: String, _ b: _USDABruto) -> USDValue? {
        func n() -> Double? { b.double }
        switch tipo {
        case "bool": return n().map { USDValue($0 != 0) }
        case "int": return n().map { USDValue(Int32(truncatingIfNeeded: Int64($0))) }
        case "int64": return n().map { USDValue(Int64($0)) }
        case "uint": return n().map { USDValue(UInt32(truncatingIfNeeded: Int64($0))) }
        case "uint64": return n().map { USDValue(UInt64(max(0, $0))) }
        case "uchar": return n().map { USDValue(UInt8(truncatingIfNeeded: Int64($0))) }
        case "half":
            #if arch(arm64)
            return n().map { USDValue(Float16($0)) }
            #else
            return n().map { USDValue(Float($0)) }
            #endif
        case "float": return n().map { USDValue(Float($0)) }
        case "double": return n().map { USDValue($0) }
        case "timecode": return n().map { USDValue(USDLayer.TimeCode($0)) }
        case "string": return b.textoOuIdent.map { USDValue($0) }
        case "token": return b.textoOuIdent.map { USDValue(USDToken($0)) }
        case "asset":
            if case .ref(let a?, _, _) = b { return USDValue(USDLayer.AssetPath(a)) }
            if case .asset(let a) = b { return USDValue(USDLayer.AssetPath(a)) }
            return nil
        case "pathExpression": return b.textoOuIdent.map { USDValue(USDLayer.PathExpression($0)) }
        case "matrix2d": return matriz(b, 2).map { m in USDValue(USDValue.Matrix2d(m[0], m[1], m[2], m[3])) }
        case "matrix3d": return matriz(b, 3).map { m in USDValue(USDValue.Matrix3d(m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8])) }
        case "matrix4d", "frame4d":
            return matriz(b, 4).map { m in USDValue(USDValue.Matrix4d(m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8], m[9], m[10], m[11], m[12], m[13], m[14], m[15])) }
        case "quatf", "quath": return nums(b, 4).map { q in USDValue(USDValue.Quatf(real: f(q[0]), imaginary: USDValue.Vec3f(f(q[1]), f(q[2]), f(q[3])))) }
        case "quatd": return nums(b, 4).map { q in USDValue(USDValue.Quatd(real: q[0], imaginary: USDValue.Vec3d(q[1], q[2], q[3]))) }
        case "int2": return nums(b, 2).map { v in USDValue(USDValue.Vec2i(Int32(v[0]), Int32(v[1]))) }
        case "int3": return nums(b, 3).map { v in USDValue(USDValue.Vec3i(Int32(v[0]), Int32(v[1]), Int32(v[2]))) }
        case "int4": return nums(b, 4).map { v in USDValue(USDValue.Vec4i(Int32(v[0]), Int32(v[1]), Int32(v[2]), Int32(v[3]))) }
        default: break
        }
        // vetores de float/double/half, com ou sem papel (point3f, color3d, texCoord2f...)
        guard let ultimo = tipo.last, let dim = tipo.dropLast().last.flatMap({ Int(String($0)) }) else { return nil }
        let base = String(tipo.dropLast(2))
        let papeis = ["float", "double", "half", "point", "vector", "normal", "color", "texCoord"]
        let papel: Bool
        if base == "float" || base == "double" || base == "half" { papel = false }
        else if papeis.contains(base) || base == "frame" { papel = true } else { return nil }
        let precisao: Character = papel ? ultimo : (base == "float" ? "f" : base == "double" ? "d" : "h")
        if !papel, !(ultimo.isNumber) { return nil }
        let d = papel ? dim : Int(String(ultimo)) ?? 0
        guard let v = nums(b, d) else { return nil }
        switch (d, precisao) {
        case (2, "d"): return USDValue(USDValue.Vec2d(v[0], v[1]))
        case (3, "d"): return USDValue(USDValue.Vec3d(v[0], v[1], v[2]))
        case (4, "d"): return USDValue(USDValue.Vec4d(v[0], v[1], v[2], v[3]))
        case (2, _): return USDValue(USDValue.Vec2f(f(v[0]), f(v[1])))
        case (3, _): return USDValue(USDValue.Vec3f(f(v[0]), f(v[1]), f(v[2])))
        case (4, _): return USDValue(USDValue.Vec4f(f(v[0]), f(v[1]), f(v[2]), f(v[3])))
        default: return nil
        }
    }

    /// valor de um tipo Sdf ("float3", "token[]", ...)
    static func valor(_ tipo: String, _ b: _USDABruto) -> USDValue? {
        if case .nenhum = b { return nil }
        guard tipo.hasSuffix("[]") else { return escalar(tipo, b) }
        let t = String(tipo.dropLast(2))
        guard case .lista(let itens) = b else { return nil }
        let um = itens.map { escalar(t, $0) }
        guard !um.contains(where: { $0 == nil }) else { return nil }
        let vals = um.map { $0! }
        // reempacota como USDArray do tipo do elemento
        func arr<T: USDValueProtocol>(_: T.Type) -> USDValue {
            USDValue(_mosCaixa: USDArray<T>(_mosElementos: vals.compactMap { $0.value(as: T.self) }))
        }
        guard let primeiro = escalar(t, itens.first ?? .numero("0")) ?? vals.first else { return nil }
        let c = primeiro._mosCaixa
        switch c {
        case is Bool: return arr(Bool.self)
        case is Int32: return arr(Int32.self)
        case is Int64: return arr(Int64.self)
        case is UInt32: return arr(UInt32.self)
        case is UInt64: return arr(UInt64.self)
        case is UInt8: return arr(UInt8.self)
        case is Float: return arr(Float.self)
        case is Double: return arr(Double.self)
        case is String: return arr(String.self)
        case is USDToken: return arr(USDToken.self)
        case is USDLayer.AssetPath: return arr(USDLayer.AssetPath.self)
        case is USDLayer.TimeCode: return arr(USDLayer.TimeCode.self)
        case is USDValue.Matrix2d: return arr(USDValue.Matrix2d.self)
        case is USDValue.Matrix3d: return arr(USDValue.Matrix3d.self)
        case is USDValue.Matrix4d: return arr(USDValue.Matrix4d.self)
        case is USDValue.Quatf: return arr(USDValue.Quatf.self)
        case is USDValue.Quatd: return arr(USDValue.Quatd.self)
        case is USDValue.Vec2i: return arr(USDValue.Vec2i.self)
        case is USDValue.Vec3i: return arr(USDValue.Vec3i.self)
        case is USDValue.Vec4i: return arr(USDValue.Vec4i.self)
        case is USDValue.Vec2f: return arr(USDValue.Vec2f.self)
        case is USDValue.Vec3f: return arr(USDValue.Vec3f.self)
        case is USDValue.Vec4f: return arr(USDValue.Vec4f.self)
        case is USDValue.Vec2d: return arr(USDValue.Vec2d.self)
        case is USDValue.Vec3d: return arr(USDValue.Vec3d.self)
        case is USDValue.Vec4d: return arr(USDValue.Vec4d.self)
        default:
            #if arch(arm64)
            if c is Float16 { return arr(Float16.self) }
            #endif
            if t == "pathExpression" { return arr(USDLayer.PathExpression.self) }
            return nil
        }
    }

    /// valor sem tipo declarado (metadado desconhecido): número vira double, texto vira string
    static func inferir(_ b: _USDABruto) -> USDValue? {
        switch b {
        case .numero(let n): return Double(n).map { USDValue($0) }
        case .texto(let t): return USDValue(t)
        case .ident(let t):
            if t == "true" { return USDValue(true) }
            if t == "false" { return USDValue(false) }
            return USDValue(USDToken(t))
        case .asset(let a): return USDValue(USDLayer.AssetPath(a))
        case .ref(let a?, nil, _): return USDValue(USDLayer.AssetPath(a))
        case .caminho(let p): return USDValue(USDLayer.Path(p))
        case .dic: return dicionario(b).valor
        case .lista(let l):
            if l.allSatisfy({ if case .numero = $0 { return true }; return false }) { return valor("double[]", b) }
            if l.allSatisfy({ if case .texto = $0 { return true }; return false }) { return valor("string[]", b) }
            return nil
        case .tupla(let l): return valor("double\(l.count)", b)
        default: return nil
        }
    }

    static func dicionario(_ b: _USDABruto) -> _USDDicionario {
        var d = _USDDicionario()
        guard case .dic(let itens) = b else { return d }
        for (tipo, chave, v) in itens {
            if tipo == "dictionary" { d.itens[chave] = dicionario(v).valor }
            else if let x = valor(tipo, v) ?? inferir(v) { d.itens[chave] = x }
        }
        return d
    }

    static func deslocamento(_ pares: [(String, _USDABruto)]) -> USDLayer.TimeOffset {
        var o = USDLayer.TimeOffset()
        for (k, v) in pares {
            if k == "offset", let x = v.double { o.offset = x }
            if k == "scale", let x = v.double { o.scale = x }
        }
        return o
    }

    static func referencia(_ b: _USDABruto) -> USDPrim.Reference? {
        switch b {
        case .ref(let a, let p, let pares):
            var r = USDPrim.Reference(assetPath: a, primPath: p.map { USDLayer.Path($0) }, layerOffset: deslocamento(pares))
            for (k, v) in pares where k == "customData" { r.customData = dicionario(v).itens }
            return r
        case .caminho(let p): return USDPrim.Reference(primPath: USDLayer.Path(p))
        case .asset(let a): return USDPrim.Reference(assetPath: a)
        default: return nil
        }
    }

    static func payload(_ b: _USDABruto) -> USDPrim.Payload? {
        referencia(b).map { USDPrim.Payload(assetPath: $0.assetPath, primPath: $0.primPath, layerOffset: $0.layerOffset) }
    }
}

// ---------------------------------------------------------------- leitura

internal enum _USDA {
    /// operação de lista na frente de um metadado/propriedade
    static let opsLista: Set<String> = ["prepend", "append", "delete", "add", "reorder"]

    static func ler(_ texto: String, em c: _USDCamadaDados) throws {
        var p = try _USDAParser(texto)
        c.specs = [USDLayer.Path._raizAbsoluta: _USDSpecDados(tipo: .pseudoRoot)]
        if p.eh("(") { try metadados(&p, c, .absoluteRoot, ehCamada: true) }
        while p.atual != .fim {
            try prim(&p, c, dono: .absoluteRoot)
        }
    }

    static func aplicarLista<E: USDLayer._ListOperationElement & Equatable>(_ c: _USDCamadaDados, _ alvo: USDLayer.Path, _ campo: USDToken,
                                                                               _ op: String?, _ itens: [E]) {
        var l = _usdListaOp(c.specs[alvo]?.campos[campo], E.self) ?? _USDListaOp()
        switch op {
        case nil: l = .explicita(itens)
        case "prepend": l.explicito = false; l.prepended = itens
        case "append", "add": l.explicito = false; l.appended = itens
        case "delete": l.explicito = false; l.deleted = itens
        default: return // reorder: só ordem, ignorado
        }
        c.specs[alvo]!.definir(campo, _usdValorListaOp(l))
    }

    /// bloco "( ... )" de metadados de camada, prim, propriedade ou variante
    static func metadados(_ p: inout _USDAParser, _ c: _USDCamadaDados, _ alvo: USDLayer.Path, ehCamada: Bool = false,
                          tipoAtributo: String? = nil) throws {
        try p.esperar("(")
        while !p.eh(")") {
            if case .texto(let doc) = p.atual {
                try p.avancar()
                c.specs[alvo]!.definir(_USDCampo.documentation, USDValue(doc))
                if p.eh(";") { try p.avancar() }
                continue
            }
            var op: String? = nil
            var chave = try p.ident()
            if opsLista.contains(chave), case .ident = p.atual { op = chave; chave = try p.ident() }
            try p.esperar("=")
            let b = try p.valor()
            if p.eh(";") { try p.avancar() }
            try aplicarMetadado(c, alvo, chave, op, b, ehCamada: ehCamada, tipoAtributo: tipoAtributo)
        }
        try p.esperar(")")
    }

    static func aplicarMetadado(_ c: _USDCamadaDados, _ alvo: USDLayer.Path, _ chave: String, _ op: String?, _ b: _USDABruto,
                                ehCamada: Bool, tipoAtributo: String?) throws {
        func def(_ n: USDToken, _ v: USDValue?) { if let v { c.specs[alvo]!.definir(n, v) } }
        switch chave {
        case "doc", "documentation": def(_USDCampo.documentation, b.textoOuIdent.map { USDValue($0) })
        case "comment": def(_USDCampo.comment, b.textoOuIdent.map { USDValue($0) })
        case "displayName": def(_USDCampo.displayName, b.textoOuIdent.map { USDValue($0) })
        case "kind", "defaultPrim", "upAxis", "symmetryFunction", "colorSpace", "interpolation", "displayGroup":
            def(USDToken(chave), b.textoOuIdent.map { USDValue(USDToken($0)) })
        case "active", "instanceable", "hidden", "noLoadHint":
            def(USDToken(chave), b.double.map { USDValue($0 != 0) })
        case "startTimeCode", "endTimeCode", "timeCodesPerSecond", "framesPerSecond", "metersPerUnit", "startFrame", "endFrame":
            def(USDToken(chave), b.double.map { USDValue($0) })
        case "elementSize":
            def(USDToken(chave), b.double.map { USDValue(Int32($0)) })
        case "permission":
            def(_USDCampo.permission, b.textoOuIdent == "private" ? USDLayer.Permission.private._set() : USDLayer.Permission.public._set())
        case "customData", "assetInfo", "customLayerData", "symmetryArguments", "prefixSubstitutions", "suffixSubstitutions",
             "sdrMetadata", "clips":
            def(USDToken(chave), _USDAConv.dicionario(b).valor)
        case "subLayers" where ehCamada:
            var caminhos: [String] = [], offs: [USDLayer.TimeOffset] = []
            for x in b.itens {
                switch x {
                case .ref(let a?, _, let pares): caminhos.append(a); offs.append(_USDAConv.deslocamento(pares))
                case .asset(let a): caminhos.append(a); offs.append(USDLayer.TimeOffset())
                default: break
                }
            }
            def(_USDCampo.subLayers, USDValue(_mosCaixa: USDArray<String>(_mosElementos: caminhos)))
            if offs.contains(where: { !$0.isIdentity }) {
                def(_USDCampo.subLayerOffsets, USDValue(_mosCaixa: USDArray<USDLayer.TimeOffset>(_mosElementos: offs)))
            }
        case "references":
            aplicarLista(c, alvo, _USDCampo.references, op, b.itens.compactMap(_USDAConv.referencia))
        case "payload":
            aplicarLista(c, alvo, _USDCampo.payload, op, b.itens.compactMap(_USDAConv.payload))
        case "inherits":
            aplicarLista(c, alvo, _USDCampo.inheritPaths, op, b.itens.compactMap { x -> USDLayer.Path? in
                if case .caminho(let s) = x { return USDLayer.Path(s) }; return nil })
        case "specializes":
            aplicarLista(c, alvo, _USDCampo.specializes, op, b.itens.compactMap { x -> USDLayer.Path? in
                if case .caminho(let s) = x { return USDLayer.Path(s) }; return nil })
        case "variantSets":
            aplicarLista(c, alvo, _USDCampo.variantSetNames, op, b.itens.compactMap { $0.textoOuIdent.map { USDToken($0) } })
        case "apiSchemas":
            aplicarLista(c, alvo, _USDCampo.apiSchemas, op, b.itens.compactMap { $0.textoOuIdent.map { USDToken($0) } })
        case "variants":
            if case .dic(let itens) = b {
                for (_, k, v) in itens { c.specs[alvo]!.selecoes[USDToken(k)] = USDToken(v.textoOuIdent ?? "") }
            }
        case "relocates":
            var pares: [(USDLayer.Path, USDLayer.Path)] = []
            if case .lista(let l) = b {
                for x in l {
                    guard case .tupla(let t) = x, t.count == 2, case .caminho(let o) = t[0], case .caminho(let d) = t[1] else { continue }
                    let po = USDLayer.Path(_texto: o), pd = USDLayer.Path(_texto: d)
                    pares.append((po.isAbsolute ? po : po.absolute(at: alvo), pd.isAbsolute || pd._vazio ? pd : pd.absolute(at: alvo)))
                }
            }
            if !pares.isEmpty { def(_USDCampo.relocates, USDValue(_mosCaixa: _USDRelocacoes(pares: pares))) }
        default:
            if let t = tipoAtributo, chave == "default" { def(_USDCampo.defaultValue, _USDAConv.valor(t, b)) }
            else { def(USDToken(chave), _USDAConv.inferir(b)) }
        }
    }

    static func prim(_ p: inout _USDAParser, _ c: _USDCamadaDados, dono: USDLayer.Path) throws {
        let espec = try p.ident()
        let especificador: USDPrim.Specifier
        switch espec {
        case "def": especificador = .def
        case "over": especificador = .over
        case "class": especificador = .class
        default: throw p.erro("esperava def, over ou class; veio \(espec)")
        }
        var tipo: String? = nil
        if case .ident(let t) = p.atual { tipo = t; try p.avancar() }
        guard case .texto(let nome) = p.atual else { throw p.erro("esperava o nome da prim") }
        try p.avancar()
        let caminho = dono.appending(child: USDToken(nome))
        guard !caminho._vazio, c.criar(caminho, .prim) else { throw p.erro("nome de prim inválido: \(nome)") }
        c.specs[caminho]!.definir(_USDCampo.specifier, especificador._set())
        if let tipo { c.specs[caminho]!.definir(_USDCampo.typeName, USDValue(USDToken(tipo))) }
        if p.eh("(") { try metadados(&p, c, caminho) }
        try p.esperar("{")
        try corpo(&p, c, caminho)
        try p.esperar("}")
    }

    static func corpo(_ p: inout _USDAParser, _ c: _USDCamadaDados, _ dono: USDLayer.Path) throws {
        while !p.eh("}") {
            guard case .ident(let k) = p.atual else {
                if p.eh(";") { try p.avancar(); continue }
                throw p.erro("declaração inesperada")
            }
            switch k {
            case "def", "over", "class":
                try prim(&p, c, dono: dono)
            case "variantSet":
                try p.avancar()
                guard case .texto(let conj) = p.atual else { throw p.erro("esperava o nome do variantSet") }
                try p.avancar()
                try p.esperar("=")
                try p.esperar("{")
                let cp = dono.appending(variantSet: USDToken(conj), variant: "")
                guard c.criar(cp, .variantSet) else { throw p.erro("variantSet inválido: \(conj)") }
                while !p.eh("}") {
                    guard case .texto(let v) = p.atual else { throw p.erro("esperava o nome da variante") }
                    try p.avancar()
                    let vp = dono.appending(variantSet: USDToken(conj), variant: USDToken(v))
                    guard c.criar(vp, .variant) else { throw p.erro("variante inválida: \(v)") }
                    if p.eh("(") { try metadados(&p, c, vp) }
                    try p.esperar("{")
                    try corpo(&p, c, vp)
                    try p.esperar("}")
                }
                try p.esperar("}")
            case "reorder":
                try p.avancar()
                let qual = try p.ident()
                try p.esperar("=")
                let nomes = try p.valor().itens.compactMap { $0.textoOuIdent.map { USDToken($0) } }
                let campo = qual == "properties" ? _USDCampo.propertyOrder : _USDCampo.primOrder
                c.specs[dono]!.definir(campo, USDValue(_mosCaixa: USDArray(_mosElementos: nomes)))
            default:
                try propriedade(&p, c, dono)
            }
        }
    }

    static func propriedade(_ p: inout _USDAParser, _ c: _USDCamadaDados, _ dono: USDLayer.Path) throws {
        var op: String? = nil
        var custom = false
        var variab: USDPrim.Property.Variability = .varying
        var k = try p.ident()
        if opsLista.contains(k) { op = k; k = try p.ident() }
        if k == "custom" { custom = true; k = try p.ident() }
        if k == "uniform" || k == "config" { variab = .uniform; k = try p.ident() }
        else if k == "varying" { k = try p.ident() }
        let ehRel = k == "rel"
        var tipo = k
        if !ehRel, p.eh("[") { try p.avancar(); try p.esperar("]"); tipo += "[]" }
        var nome = try p.ident()
        var sufixo: String? = nil
        if p.eh(".") {
            try p.avancar()
            sufixo = try p.ident()
        }
        // "a.timeSamples" pode vir junto se o léxico não separou
        for s in ["timeSamples", "connect", "spline"] where nome.hasSuffix("." + s) {
            sufixo = s; nome = String(nome.dropLast(s.count + 1))
        }
        let caminho = dono.appending(property: USDToken(nome))
        guard !caminho._vazio else { throw p.erro("nome de propriedade inválido: \(nome)") }
        if c.specs[caminho] == nil {
            guard c.criar(caminho, ehRel ? .relationship : .attribute) else { throw p.erro("propriedade inválida: \(nome)") }
            if !ehRel { c.specs[caminho]!.definir(_USDCampo.typeName, USDValue(USDToken(tipo))) }
            if custom { c.specs[caminho]!.definir(_USDCampo.custom, USDValue(true)) }
            if variab == .uniform { c.specs[caminho]!.definir(_USDCampo.variability, variab._set()) }
        }
        if p.eh("=") {
            try p.avancar()
            let b = try p.valor()
            if ehRel {
                aplicarLista(c, caminho, _USDCampo.targetPaths, op, b.itens.compactMap { x -> USDLayer.Path? in
                    if case .caminho(let s) = x { return USDLayer.Path(s) }; return nil })
            } else if sufixo == "connect" {
                aplicarLista(c, caminho, _USDCampo.connectionPaths, op, b.itens.compactMap { x -> USDLayer.Path? in
                    if case .caminho(let s) = x { return USDLayer.Path(s) }; return nil })
            } else if sufixo == "timeSamples" {
                if case .amostras(let a) = b {
                    for (t, v) in a {
                        if case .nenhum = v { c.specs[caminho]!.amostras[t] = USDValue(); continue }
                        if let x = _USDAConv.valor(tipo, v) { c.specs[caminho]!.amostras[t] = x }
                    }
                }
            } else if sufixo == nil {
                if case .nenhum = b {
                    // "= None": valor bloqueado
                    c.specs[caminho]!.definir(_USDCampo.defaultValue, USDValue(_mosCaixa: _USDBloqueio()))
                } else if let x = _USDAConv.valor(tipo, b) {
                    c.specs[caminho]!.definir(_USDCampo.defaultValue, x)
                }
            }
        }
        if p.eh("(") { try metadados(&p, c, caminho, tipoAtributo: ehRel ? nil : tipo) }
    }
}

/// valor bloqueado (SdfValueBlock: "= None")
internal struct _USDBloqueio: Hashable, Sendable, _USDNomeTipo {
    static var _mosNomeTipo: String { "SdfValueBlock" }
}

// ---------------------------------------------------------------- escrita

/// acesso aos elementos de qualquer USDArray, para formatar
internal protocol _USDAItens {
    var _mosItensAny: [Any] { get }
    static var _mosElementoAny: Any.Type { get }
}

extension USDArray : _USDAItens {
    var _mosItensAny: [Any] { _mosElementos.map { $0 as Any } }
    static var _mosElementoAny: Any.Type { Element.self }
}

extension _USDA {
    static func aspas(_ s: String) -> String {
        if s.contains("\n") {
            return "\"\"\"" + s.replacingOccurrences(of: "\\", with: "\\\\").replacingOccurrences(of: "\"\"\"", with: "\\\"\\\"\\\"") + "\"\"\""
        }
        var r = "\""
        for c in s {
            switch c {
            case "\"": r += "\\\""
            case "\\": r += "\\\\"
            case "\t": r += "\\t"
            default: r.append(c)
            }
        }
        return r + "\""
    }

    static func num(_ d: Double) -> String { _MOSV.numero(d) }
    static func num(_ f: Float) -> String { _MOSV.numero(f) }
    static func tupla(_ p: [String]) -> String { "(" + p.joined(separator: ", ") + ")" }

    static func ref(_ a: String?, _ p: USDLayer.Path?, _ o: USDLayer.TimeOffset) -> String {
        var r = ""
        if let a, !a.isEmpty { r += "@\(a)@" }
        if let p, !p._vazio { r += "<\(p._t)>" }
        if !o.isIdentity { r += " (offset = \(num(o.offset)); scale = \(num(o.scale)))" }
        return r
    }

    /// texto de um valor escalar (nil se o tipo não tem forma .usda)
    static func escalar(_ x: Any) -> String? {
        switch x {
        case let v as Bool: return v ? "1" : "0"
        case let v as Int: return String(v)
        case let v as Int8: return String(v)
        case let v as Int32: return String(v)
        case let v as Int64: return String(v)
        case let v as UInt: return String(v)
        case let v as UInt8: return String(v)
        case let v as UInt32: return String(v)
        case let v as UInt64: return String(v)
        case let v as Float: return num(v)
        case let v as Double: return num(v)
        case let v as String: return aspas(v)
        case let v as USDToken: return aspas(v.string)
        case let v as USDLayer.AssetPath: return "@\(v.authoredPath)@"
        case let v as USDLayer.Path: return "<\(v._t)>"
        case let v as USDLayer.TimeCode: return num(v.value)
        case let v as _USDCaixaExpressao: return aspas(v.t)
        case let v as USDLayer.PathExpression: return aspas(v.text)
        case is _USDBloqueio: return "None"
        case let v as USDValue.Vec2f: return tupla([num(v.x), num(v.y)])
        case let v as USDValue.Vec3f: return tupla([num(v.x), num(v.y), num(v.z)])
        case let v as USDValue.Vec4f: return tupla([num(v[0]), num(v[1]), num(v[2]), num(v[3])])
        case let v as USDValue.Vec2d: return tupla([num(v.x), num(v.y)])
        case let v as USDValue.Vec3d: return tupla([num(v.x), num(v.y), num(v.z)])
        case let v as USDValue.Vec4d: return tupla([num(v[0]), num(v[1]), num(v[2]), num(v[3])])
        case let v as USDValue.Vec2i: return tupla([String(v.x), String(v.y)])
        case let v as USDValue.Vec3i: return tupla([String(v[0]), String(v[1]), String(v[2])])
        case let v as USDValue.Vec4i: return tupla([String(v[0]), String(v[1]), String(v[2]), String(v[3])])
        case let v as USDValue.Quatf: return tupla([num(v.real), num(v.imaginary.x), num(v.imaginary.y), num(v.imaginary.z)])
        case let v as USDValue.Quatd: return tupla([num(v.real), num(v.imaginary.x), num(v.imaginary.y), num(v.imaginary.z)])
        case let m as USDValue.Matrix2d: return tupla((0..<2).map { i in tupla((0..<2).map { num(m[i][$0]) }) })
        case let m as USDValue.Matrix3d: return tupla((0..<3).map { i in tupla((0..<3).map { num(m[i][$0]) }) })
        case let m as USDValue.Matrix4d: return tupla((0..<4).map { i in tupla((0..<4).map { num(m[i][$0]) }) })
        case let m as USDValue.Matrix2f: return tupla((0..<2).map { i in tupla((0..<2).map { num(m[i][$0]) }) })
        case let m as USDValue.Matrix3f: return tupla((0..<3).map { i in tupla((0..<3).map { num(m[i][$0]) }) })
        case let m as USDValue.Matrix4f: return tupla((0..<4).map { i in tupla((0..<4).map { num(m[i][$0]) }) })
        case let v as USDLayer.Permission: return v == .public ? "public" : "private"
        case let v as USDPrim.Specifier: return v == .def ? "def" : v == .over ? "over" : "class"
        case let v as USDPrim.Property.Variability: return v == .uniform ? "uniform" : "varying"
        case let r as USDPrim.Reference: return ref(r.assetPath, r.primPath, r.layerOffset)
        case let r as USDPrim.Payload: return ref(r.assetPath, r.primPath, r.layerOffset)
        default:
            #if arch(arm64)
            if let v = x as? Float16 { return num(Float(v)) }
            #endif
            return nil
        }
    }

    static func texto(_ v: USDValue, recuo: String = "") -> String? {
        guard let c = v._mosCaixa else { return "None" }
        if let a = c as? _USDAItens {
            let partes = a._mosItensAny.compactMap(escalar)
            return "[" + partes.joined(separator: ", ") + "]"
        }
        if let d = c as? _USDDicionario { return dicionario(d, recuo) }
        return escalar(c)
    }

    /// nome de tipo Sdf de um valor, para entradas de dicionário
    static func nomeTipo(_ v: USDValue) -> String {
        if v._mosCaixa is _USDDicionario { return "dictionary" }
        let n = v.typeName
        switch n {
        case "SdfPath": return "string"
        default: return n.isEmpty ? "string" : n
        }
    }

    static func dicionario(_ d: _USDDicionario, _ recuo: String) -> String {
        if d.itens.isEmpty { return "{\n\(recuo)}" }
        var r = "{\n"
        for k in d.itens.keys.sorted() {
            let v = d.itens[k]!
            guard let t = texto(v, recuo: recuo + "    ") else { continue }
            let chave = USDToken.isValidIdentifier(k) ? k : aspas(k)
            r += "\(recuo)    \(nomeTipo(v)) \(chave) = \(t)\n"
        }
        return r + "\(recuo)}"
    }

    /// linhas de uma lista composta: explícita numa linha, senão delete/prepend/append
    static func linhasLista<E: Equatable>(_ l: _USDListaOp<E>, _ prefixo: String, _ fmt: (E) -> String, unico: Bool = true) -> [String] {
        func lista(_ i: [E]) -> String {
            if i.count == 1 && unico { return fmt(i[0]) }
            return "[" + i.map(fmt).joined(separator: ", ") + "]"
        }
        if l.explicito { return ["\(prefixo) = \(l.explicitos.isEmpty ? "None" : lista(l.explicitos))"] }
        var r: [String] = []
        if !l.deleted.isEmpty { r.append("delete \(prefixo) = \(lista(l.deleted))") }
        if !l.prepended.isEmpty { r.append("prepend \(prefixo) = \(lista(l.prepended))") }
        if !l.appended.isEmpty { r.append("append \(prefixo) = \(lista(l.appended))") }
        return r
    }

    /// linhas de metadados de uma spec (sem os campos estruturais)
    static func linhasMetadados(_ s: _USDSpecDados, _ recuo: String, ehCamada: Bool = false) -> [String] {
        var r: [String] = []
        let fmtCaminho: (USDLayer.Path) -> String = { "<\($0._t)>" }
        for n in s.ordem {
            guard let v = s.campos[n] else { continue }
            switch n.string {
            case "specifier", "typeName", "custom", "variability", "default", "targetPaths", "connectionPaths",
                 "primOrder", "propertyOrder", "subLayerOffsets":
                continue
            case "documentation":
                if let t = v.value(as: String.self) { r.append("doc = " + aspas(t)) }
            case "references":
                if let l = _usdListaOp(v, USDPrim.Reference.self) { r += linhasLista(l, "references") { ref($0.assetPath, $0.primPath, $0.layerOffset) } }
            case "payload":
                if let l = _usdListaOp(v, USDPrim.Payload.self) { r += linhasLista(l, "payload") { ref($0.assetPath, $0.primPath, $0.layerOffset) } }
            case "inheritPaths":
                if let l = _usdListaOp(v, USDLayer.Path.self) { r += linhasLista(l, "inherits", fmtCaminho) }
            case "specializes":
                if let l = _usdListaOp(v, USDLayer.Path.self) { r += linhasLista(l, "specializes", fmtCaminho) }
            case "variantSetNames":
                if let l = _usdListaOp(v, USDToken.self) { r += linhasLista(l, "variantSets") { aspas($0.string) } }
            case "apiSchemas":
                if let l = _usdListaOp(v, USDToken.self) { r += linhasLista(l, "apiSchemas", { aspas($0.string) }, unico: false) }
            case "subLayers" where ehCamada:
                let caminhos = (v._mosCaixa as? USDArray<String>)?._mosElementos ?? []
                let offs = (s.campos[_USDCampo.subLayerOffsets]?._mosCaixa as? USDArray<USDLayer.TimeOffset>)?._mosElementos ?? []
                var linhas = ["subLayers = ["]
                for (k, a) in caminhos.enumerated() {
                    let o = k < offs.count ? offs[k] : USDLayer.TimeOffset()
                    linhas.append("    " + ref(a, nil, o) + (k < caminhos.count - 1 ? "," : ""))
                }
                linhas.append("]")
                r += linhas
            case "relocates":
                guard let rl = v._mosCaixa as? _USDRelocacoes, !rl.pares.isEmpty else { continue }
                var linhas = ["relocates = {"]
                for (k, (o, d)) in rl.pares.enumerated() {
                    linhas.append("    <\(o)>: <\(d)>" + (k < rl.pares.count - 1 ? "," : ""))
                }
                linhas.append("}")
                r += linhas
            default:
                if let t = texto(v, recuo: recuo) {
                    // metadados booleanos aparecem como true/false
                    if let b = v.value(as: Bool.self) { r.append("\(n.string) = \(b ? "true" : "false")") }
                    else { r.append("\(n.string) = \(t)") }
                }
            }
        }
        if !s.selecoes.isEmpty {
            var linhas = ["variants = {"]
            for k in s.selecoes.keys.sorted() { linhas.append("    string \(k.string) = \(aspas(s.selecoes[k]!.string))") }
            linhas.append("}")
            r += linhas
        }
        return r
    }

    static func blocoMetadados(_ linhas: [String], _ recuo: String) -> String {
        if linhas.isEmpty { return "" }
        return " (\n" + linhas.flatMap { $0.split(separator: "\n", omittingEmptySubsequences: false) }
            .map { recuo + "    " + $0 }.joined(separator: "\n") + "\n\(recuo))"
    }

    static func escrever(_ camada: USDLayer) -> String {
        _usd {
            let c = camada._d
            var r = "#usda 1.0\n"
            let raiz = c.specs[.absoluteRoot]!
            let meta = linhasMetadados(raiz, "", ehCamada: true)
            if !meta.isEmpty {
                r += "(\n" + meta.flatMap { $0.split(separator: "\n", omittingEmptySubsequences: false) }.map { "    " + $0 }.joined(separator: "\n") + "\n)\n"
            }
            for f in raiz.filhos { r += "\n" + escreverPrim(c, USDLayer.Path.absoluteRoot.appending(child: f), "") }
            return r
        }
    }

    static func escreverCorpo(_ c: _USDCamadaDados, _ p: USDLayer.Path, _ s: _USDSpecDados, _ recuo: String) -> String {
        var r = ""
        let dentro = recuo + "    "
        if let ordem = (s.campos[_USDCampo.primOrder]?._mosCaixa as? USDArray<USDToken>)?._mosElementos {
            r += dentro + "reorder nameChildren = [" + ordem.map { aspas($0.string) }.joined(separator: ", ") + "]\n"
        }
        if let ordem = (s.campos[_USDCampo.propertyOrder]?._mosCaixa as? USDArray<USDToken>)?._mosElementos {
            r += dentro + "reorder properties = [" + ordem.map { aspas($0.string) }.joined(separator: ", ") + "]\n"
        }
        for pr in s.propriedades {
            let pp = p.appending(property: pr)
            if let ps = c.specs[pp] { r += escreverPropriedade(pp, ps, dentro) }
        }
        var primeiro = r.isEmpty
        for f in s.filhos {
            r += (primeiro ? "" : "\n") + escreverPrim(c, p.appending(child: f), dentro)
            primeiro = false
        }
        for conj in s.conjuntos {
            let cp = p.appending(variantSet: conj, variant: "")
            guard let cs = c.specs[cp] else { continue }
            r += (primeiro ? "" : "\n") + dentro + "variantSet \(aspas(conj.string)) = {\n"
            primeiro = false
            for v in cs.variantes {
                let vp = p.appending(variantSet: conj, variant: v)
                guard let vs = c.specs[vp] else { continue }
                r += dentro + "    " + aspas(v.string) + blocoMetadados(linhasMetadados(vs, dentro + "    "), dentro + "    ")
                r += " {\n" + escreverCorpo(c, vp, vs, dentro + "    ") + dentro + "    }\n"
            }
            r += dentro + "}\n"
        }
        return r
    }

    static func escreverPrim(_ c: _USDCamadaDados, _ p: USDLayer.Path, _ recuo: String) -> String {
        guard let s = c.specs[p] else { return "" }
        let esp = s.campos[_USDCampo.specifier]?.value(as: USDPrim.Specifier.self) ?? .over
        var r = recuo + (escalar(esp) ?? "over")
        if let t = s.campos[_USDCampo.typeName]?.value(as: USDToken.self), !t.isEmpty { r += " " + t.string }
        r += " " + aspas(p.name.string)
        r += blocoMetadados(linhasMetadados(s, recuo), recuo)
        r += "\n\(recuo){\n" + escreverCorpo(c, p, s, recuo) + "\(recuo)}\n"
        return r
    }

    static func escreverPropriedade(_ p: USDLayer.Path, _ s: _USDSpecDados, _ recuo: String) -> String {
        var cab = ""
        if s.campos[_USDCampo.custom]?.value(as: Bool.self) == true { cab += "custom " }
        if s.campos[_USDCampo.variability]?.value(as: USDPrim.Property.Variability.self) == .uniform { cab += "uniform " }
        let nome = p.name.string
        var r = ""
        if s.tipo == .relationship {
            cab += "rel " + nome
            if let l = _usdListaOp(s.campos[_USDCampo.targetPaths], USDLayer.Path.self), l.temChaves {
                let linhas = linhasLista(l, cab) { "<\($0._t)>" }
                for (k, linha) in linhas.enumerated() {
                    r += recuo + linha + (k == linhas.count - 1 ? blocoMetadados(linhasMetadados(s, recuo), recuo) : "") + "\n"
                }
                return r
            }
            return recuo + cab + blocoMetadados(linhasMetadados(s, recuo), recuo) + "\n"
        }
        let tipo = s.campos[_USDCampo.typeName]?.value(as: USDToken.self)?.string ?? "token"
        cab += tipo + " " + nome
        var principal = recuo + cab
        if let v = s.campos[_USDCampo.defaultValue], let t = texto(v, recuo: recuo) { principal += " = " + t }
        principal += blocoMetadados(linhasMetadados(s, recuo), recuo)
        r += principal + "\n"
        if !s.amostras.isEmpty {
            r += recuo + cab + ".timeSamples = {\n"
            for t in s.amostras.keys.sorted() {
                r += recuo + "    " + num(t) + ": " + (texto(s.amostras[t]!, recuo: recuo + "    ") ?? "None") + ",\n"
            }
            r += recuo + "}\n"
        }
        if let l = _usdListaOp(s.campos[_USDCampo.connectionPaths], USDLayer.Path.self), l.temChaves {
            for linha in linhasLista(l, tipo + " " + nome + ".connect", { "<\($0._t)>" }) { r += recuo + linha + "\n" }
        }
        return r
    }
}

// ---------------------------------------------------------------- zip sem compressão (pacote .usdz)

internal enum _USDZip {
    static func crc32(_ d: Data) -> UInt32 {
        var tabela = [UInt32](repeating: 0, count: 256)
        for i in 0..<256 {
            var c = UInt32(i)
            for _ in 0..<8 { c = (c & 1) != 0 ? 0xEDB88320 ^ (c >> 1) : c >> 1 }
            tabela[i] = c
        }
        var crc: UInt32 = 0xFFFF_FFFF
        for b in d { crc = tabela[Int((crc ^ UInt32(b)) & 0xFF)] ^ (crc >> 8) }
        return crc ^ 0xFFFF_FFFF
    }

    static func le16(_ d: [UInt8], _ o: Int) -> Int { Int(d[o]) | Int(d[o + 1]) << 8 }
    static func le32(_ d: [UInt8], _ o: Int) -> Int { le16(d, o) | le16(d, o + 2) << 16 }

    /// arquivos do zip na ordem do diretório central (só "stored", como o usdz exige)
    static func ler(_ dados: Data) throws -> [(nome: String, dados: Data)] {
        let d = [UInt8](dados)
        guard d.count >= 22 else { throw _USDErro("usdz: arquivo curto demais") }
        var fim = -1
        var i = d.count - 22
        while i >= max(0, d.count - 65557) {
            if d[i] == 0x50, d[i + 1] == 0x4B, d[i + 2] == 5, d[i + 3] == 6 { fim = i; break }
            i -= 1
        }
        guard fim >= 0 else { throw _USDErro("usdz: zip sem diretório central") }
        let n = le16(d, fim + 10)
        var o = le32(d, fim + 16)
        var r: [(String, Data)] = []
        for _ in 0..<n {
            guard o + 46 <= d.count, le32(d, o) == 0x02014B50 else { throw _USDErro("usdz: diretório central inválido") }
            let metodo = le16(d, o + 10)
            let tam = le32(d, o + 20)
            let ln = le16(d, o + 28), lx = le16(d, o + 30), lc = le16(d, o + 32)
            let local = le32(d, o + 42)
            let nome = String(decoding: d[(o + 46)..<(o + 46 + ln)], as: UTF8.self)
            guard metodo == 0 else { throw _USDErro("usdz: \(nome) está comprimido (o usdz guarda sem compressão)") }
            guard local + 30 <= d.count, le32(d, local) == 0x04034B50 else { throw _USDErro("usdz: cabeçalho local inválido") }
            let ini = local + 30 + le16(d, local + 26) + le16(d, local + 28)
            guard ini + tam <= d.count else { throw _USDErro("usdz: \(nome) cortado") }
            r.append((nome, Data(d[ini..<(ini + tam)])))
            o += 46 + ln + lx + lc
        }
        return r
    }

    /// zip "stored" com os dados alinhados a 64 bytes (exigência do usdz), via campo extra
    static func escrever(_ arquivos: [(String, Data)]) -> Data {
        var saida = [UInt8](), central = [UInt8]()
        func p16(_ v: Int, _ a: inout [UInt8]) { a += [UInt8(v & 0xFF), UInt8((v >> 8) & 0xFF)] }
        func p32(_ v: Int, _ a: inout [UInt8]) { p16(v & 0xFFFF, &a); p16((v >> 16) & 0xFFFF, &a) }
        for (nome, dados) in arquivos {
            let n = [UInt8](nome.utf8)
            let crc = Int(crc32(dados))
            let deslocamento = saida.count
            let inicioDados = deslocamento + 30 + n.count
            var extra = (64 - (inicioDados + 4) % 64) % 64
            if extra > 0 { extra += 4 }
            var cab = [UInt8]()
            p32(0x04034B50, &cab); p16(20, &cab); p16(0, &cab); p16(0, &cab); p16(0, &cab); p16(0x21, &cab)
            p32(crc, &cab); p32(dados.count, &cab); p32(dados.count, &cab); p16(n.count, &cab); p16(extra, &cab)
            cab += n
            if extra > 0 { p16(0x1986, &cab); p16(extra - 4, &cab); cab += [UInt8](repeating: 0, count: extra - 4) }
            saida += cab + [UInt8](dados)
            p32(0x02014B50, &central); p16(20, &central); p16(20, &central); p16(0, &central); p16(0, &central)
            p16(0, &central); p16(0x21, &central); p32(crc, &central); p32(dados.count, &central); p32(dados.count, &central)
            p16(n.count, &central); p16(0, &central); p16(0, &central); p16(0, &central); p16(0, &central)
            p32(0, &central); p32(deslocamento, &central)
            central += n
        }
        let inicioCentral = saida.count
        saida += central
        p32(0x06054B50, &saida); p16(0, &saida); p16(0, &saida); p16(arquivos.count, &saida); p16(arquivos.count, &saida)
        p32(central.count, &saida); p32(inicioCentral, &saida); p16(0, &saida)
        return Data(saida)
    }
}
