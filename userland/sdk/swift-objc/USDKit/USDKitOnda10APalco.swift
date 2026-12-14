// mOS — overlay Swift do USDKit, núcleo (g01): composição e o USDStage. A composição é uma versão própria e reduzida
// do Pcp: o índice de uma prim é a lista de nós (pilha de camadas + caminho na camada + deslocamento de tempo), do mais
// forte para o mais fraco. A pilha do palco é a camada de sessão e a raiz com as sub-camadas (subLayers com
// offset/scale); em cada nó entram, nesta ordem, as heranças, as variantes selecionadas, as referências, os payloads
// (se carregados) e as especializações, cada uma expandida de novo (LIVRPS por nó). Os valores dos atributos saem da
// opinião mais forte com amostras ou default (interpolação linear dos tipos de ponto flutuante, como o USD); os
// metadados de dicionário são fundidos chave a chave. Não há instanciação (prims instanceable ficam expandidas no
// lugar, sem protótipo), clips de valor nem registro de esquemas.
import Foundation
import System
import UniformTypeIdentifiers

// ---------------------------------------------------------------- nós de composição

internal enum _USDArco { case raiz, heranca, variante, referencia, payload, especializacao }

internal struct _USDNo {
    /// pilha de camadas do nó (a mais forte primeiro), com o deslocamento de cada camada dentro da pilha
    var camadas: [(c: _USDCamadaDados, o: USDLayer.TimeOffset)]
    /// caminho deste nó nas camadas
    var p: USDLayer.Path
    /// deslocamento do arco (tempo da raiz do nó → tempo do palco)
    var o: USDLayer.TimeOffset
    var arco: _USDArco

    func comCaminho(_ q: USDLayer.Path) -> _USDNo { var n = self; n.p = q; return n }
    var temSpec: Bool { camadas.contains { $0.c.specs[p] != nil } }
    var chave: String { "\(camadas.first.map { ObjectIdentifier($0.c).hashValue } ?? 0)|\(p._t)" }
}

/// uma opinião: a spec de uma camada e o deslocamento total até o tempo do palco
internal struct _USDOpiniao {
    let c: _USDCamadaDados
    let p: USDLayer.Path
    let o: USDLayer.TimeOffset
    var s: _USDSpecDados? { c.specs[p] }
}

extension _USDPalcoDados {
    var palco: USDStage { USDStage(_dados: self) }

    /// passa a ouvir as mudanças da camada (uma vez por camada)
    func ouvir(_ c: _USDCamadaDados) {
        let id = ObjectIdentifier(c)
        guard !ouvindo.contains(id) else { return }
        ouvindo.insert(id)
        c.aoMudar[ObjectIdentifier(self)] = { [weak self] p in self?.mudou(p) }
    }

    func mudou(_ p: USDLayer.Path) {
        cache.removeAll()
        guard !observadores.isEmpty else { return }
        let q = p.strippingAllVariantSelections()
        let res: [USDLayer.Path] = q._ehPrim || q == .absoluteRoot ? [q] : []
        let mud: [USDLayer.Path] = res.isEmpty ? [q] : []
        let s = palco
        for f in observadores.values { f(s, res, mud) }
    }

    func estaMuda(_ c: _USDCamadaDados) -> Bool { c.muda || mudas.contains(c.identificador) }

    /// acha ou abre a camada de um caminho de asset, ancorado no arquivo da camada que o escreveu
    func camada(_ asset: String, ancora: _USDCamadaDados?) -> _USDCamadaDados? {
        if asset.isEmpty { return nil }
        if asset.hasPrefix("anon:") { return _USDCamadaDados.registro[asset]?.c }
        var caminho = asset
        if !asset.hasPrefix("/") {
            guard let base = ancora?.arquivo else { return _USDCamadaDados.registro[asset]?.c }
            caminho = _USDArq.juntar(_USDArq.dir(base), asset)
        }
        caminho = _USDArq.padronizar(caminho)
        if let a = abertas[caminho] { return a._d }
        guard let l = try? USDLayer.open(caminho) else { return nil }
        abertas[caminho] = l
        return l._d
    }

    /// a pilha de uma camada: ela e as sub-camadas, recursivamente, com os deslocamentos compostos
    func pilha(_ c: _USDCamadaDados, _ o: USDLayer.TimeOffset, _ vistas: inout Set<ObjectIdentifier>) -> [(c: _USDCamadaDados, o: USDLayer.TimeOffset)] {
        let id = ObjectIdentifier(c)
        guard !vistas.contains(id) else { return [] }
        vistas.insert(id)
        ouvir(c)
        var r: [(c: _USDCamadaDados, o: USDLayer.TimeOffset)] = [(c, o)]
        let l = USDLayer(_dados: c)
        let offs = l._deslocamentosSub
        for (k, sub) in l.subLayerPaths.enumerated() {
            guard let sc = camada(sub.authoredPath, ancora: c), !estaMuda(sc) else { continue }
            let so = k < offs.count ? offs[k] : USDLayer.TimeOffset()
            r += pilha(sc, o.compor(so), &vistas)
        }
        return r
    }

    func pilha(_ c: _USDCamadaDados) -> [(c: _USDCamadaDados, o: USDLayer.TimeOffset)] {
        var v = Set<ObjectIdentifier>()
        return pilha(c, USDLayer.TimeOffset(), &v)
    }

    var pilhaPalco: [(c: _USDCamadaDados, o: USDLayer.TimeOffset)] {
        var v = Set<ObjectIdentifier>()
        return pilha(sessao._d, USDLayer.TimeOffset(), &v) + pilha(raiz._d, USDLayer.TimeOffset(), &v)
    }

    /// lista composta de um campo sobre as camadas de um nó, com a camada de origem de cada item
    func lista<E: USDLayer._ListOperationElement & Equatable>(_ n: _USDNo, _ campo: USDToken, _ t: E.Type) -> [(E, Int)] {
        var r: [(E, Int)] = []
        for k in n.camadas.indices.reversed() {
            guard let l = _usdListaOp(n.camadas[k].c.specs[n.p]?.campos[campo], E.self) else { continue }
            if l.explicito { r = l.explicitos.map { ($0, k) }; continue }
            r.removeAll { x in l.deleted.contains(x.0) || l.prepended.contains(x.0) || l.appended.contains(x.0) }
            r = l.prepended.map { ($0, k) } + r + l.appended.map { ($0, k) }
        }
        return r
    }

    /// seleção de variante do conjunto: a opinião mais forte entre os nós já compostos
    func selecao(_ conjunto: USDToken, _ nos: [_USDNo]) -> USDToken? {
        for n in nos {
            for (c, _) in n.camadas {
                if let v = c.specs[n.p]?.selecoes[conjunto] { return v }
            }
        }
        return nil
    }

    /// alvo de uma referência/payload: a pilha da camada e o caminho da prim (primPath ou defaultPrim)
    func alvoArco(_ asset: String?, _ prim: USDLayer.Path?, _ n: _USDNo, _ origem: Int) -> (camadas: [(c: _USDCamadaDados, o: USDLayer.TimeOffset)], p: USDLayer.Path)? {
        let camadas: [(c: _USDCamadaDados, o: USDLayer.TimeOffset)]
        if let a = asset, !a.isEmpty {
            guard let c = camada(a, ancora: n.camadas[origem].c), !estaMuda(c) else { return nil }
            camadas = pilha(c)
        } else {
            camadas = n.camadas
        }
        guard let primeira = camadas.first else { return nil }
        var alvo = prim ?? .empty
        if alvo._vazio {
            guard let dp = USDLayer(_dados: primeira.c).defaultPrim else { return nil }
            alvo = USDLayer.Path("/" + dp.string)
        }
        guard alvo.isAbsolute, alvo._ehPrim, alvo != .absoluteRoot else { return nil }
        return (camadas, alvo)
    }

    func expandir(_ n: _USDNo, _ caminhoPalco: USDLayer.Path, _ r: inout [_USDNo], _ vistos: inout Set<String>, _ prof: Int) {
        guard prof < 48, !vistos.contains(n.chave) else { return }
        vistos.insert(n.chave)
        r.append(n)
        // heranças
        for (p, _) in lista(n, _USDCampo.inheritPaths, USDLayer.Path.self) {
            let m = _USDNo(camadas: n.camadas, p: p, o: n.o, arco: .heranca)
            if m.temSpec { expandir(m, caminhoPalco, &r, &vistos, prof + 1) }
        }
        // variantes
        var conjuntos: [USDToken] = lista(n, _USDCampo.variantSetNames, USDToken.self).map(\.0)
        for (c, _) in n.camadas {
            for x in c.specs[n.p]?.conjuntos ?? [] where !conjuntos.contains(x) { conjuntos.append(x) }
        }
        for conj in conjuntos {
            guard let sel = selecao(conj, r), !sel.isEmpty else { continue }
            let m = n.comCaminho(n.p.appending(variantSet: conj, variant: sel))
            var m2 = m; m2.arco = .variante
            if m2.temSpec { expandir(m2, caminhoPalco, &r, &vistos, prof + 1) }
        }
        // referências
        for (ref, k) in lista(n, _USDCampo.references, USDPrim.Reference.self) {
            guard let a = alvoArco(ref.assetPath, ref.primPath, n, k) else { continue }
            let o = n.o.compor(n.camadas[k].o).compor(ref.layerOffset)
            let m = _USDNo(camadas: a.camadas, p: a.p, o: o, arco: .referencia)
            if m.temSpec { expandir(m, caminhoPalco, &r, &vistos, prof + 1) }
        }
        // payloads
        if carga == .all, !descarregados.contains(caminhoPalco) {
            for (pl, k) in lista(n, _USDCampo.payload, USDPrim.Payload.self) {
                guard let a = alvoArco(pl.assetPath, pl.primPath, n, k) else { continue }
                let o = n.o.compor(n.camadas[k].o).compor(pl.layerOffset)
                let m = _USDNo(camadas: a.camadas, p: a.p, o: o, arco: .payload)
                if m.temSpec { expandir(m, caminhoPalco, &r, &vistos, prof + 1) }
            }
        }
        // especializações
        for (p, _) in lista(n, _USDCampo.specializes, USDLayer.Path.self) {
            let m = _USDNo(camadas: n.camadas, p: p, o: n.o, arco: .especializacao)
            if m.temSpec { expandir(m, caminhoPalco, &r, &vistos, prof + 1) }
        }
    }

    /// índice de composição de um caminho de prim do palco (vazio se a prim não existe)
    func indice(_ P: USDLayer.Path) -> [_USDNo] {
        if let c = cache[P] { return c }
        var r: [_USDNo] = []
        if P == .absoluteRoot {
            r = [_USDNo(camadas: pilhaPalco, p: .absoluteRoot, o: USDLayer.TimeOffset(), arco: .raiz)]
        } else if P.isAbsolute, P.kind == .prim, P.variantSelection == nil, let pai = P.parent {
            let nosPai = indice(pai)
            if !nosPai.isEmpty, ativa(pai, nosPai) {
                let nome = P.name
                var vistos = Set<String>()
                for n in nosPai {
                    let m = n.comCaminho(n.p.appending(child: nome))
                    guard m.temSpec, m.camadas.contains(where: { $0.c.specs[m.p]?.tipo == .prim }) else { continue }
                    var raiz = m; raiz.arco = n.arco == .raiz ? .raiz : n.arco
                    expandir(raiz, P, &r, &vistos, 0)
                }
            }
        }
        cache[P] = r
        return r
    }

    func opinioes(_ nos: [_USDNo], _ f: (USDLayer.Path) -> USDLayer.Path = { $0 }) -> [_USDOpiniao] {
        var r: [_USDOpiniao] = []
        for n in nos {
            let q = f(n.p)
            for (c, o) in n.camadas where c.specs[q] != nil { r.append(_USDOpiniao(c: c, p: q, o: n.o.compor(o))) }
        }
        return r
    }

    /// opiniões de um objeto do palco (prim, propriedade ou a pseudo-raiz, que lê só sessão e raiz)
    func opinioes(_ P: USDLayer.Path) -> [_USDOpiniao] {
        if P == .absoluteRoot {
            return [sessao._d, raiz._d].map { _USDOpiniao(c: $0, p: .absoluteRoot, o: USDLayer.TimeOffset()) }
        }
        if P.kind == .property {
            let nome = P.name
            return opinioes(indice(P.parent ?? .empty)) { $0.appending(property: nome) }
        }
        return opinioes(indice(P))
    }

    func campo(_ P: USDLayer.Path, _ n: USDToken) -> USDValue? {
        for op in opinioes(P) { if let v = op.s?.campos[n] { return v } }
        return nil
    }

    func ativa(_ P: USDLayer.Path, _ nos: [_USDNo]) -> Bool {
        if P == .absoluteRoot { return true }
        for op in opinioes(nos) { if let v = op.s?.campos[_USDCampo.active]?.value(as: Bool.self) { return v } }
        return true
    }

    func existe(_ P: USDLayer.Path) -> Bool { P == .absoluteRoot || !indice(P).isEmpty }

    func existePropriedade(_ P: USDLayer.Path) -> Bool {
        guard P.kind == .property, let pai = P.parent, existe(pai) else { return false }
        return !opinioes(P).isEmpty
    }

    func tipoPropriedade(_ P: USDLayer.Path) -> USDLayer.SpecType? {
        for op in opinioes(P) { if let t = op.s?.tipo, t == .attribute || t == .relationship { return t } }
        return nil
    }

    /// nomes dos filhos compostos (a primeira aparição, do nó mais forte ao mais fraco; depois o primOrder)
    func nomesFilhos(_ P: USDLayer.Path) -> [USDToken] {
        var r: [USDToken] = []
        let nos = indice(P)
        guard !nos.isEmpty, ativa(P, nos) else { return [] }
        for op in opinioes(nos) { for f in op.s?.filhos ?? [] where !r.contains(f) { r.append(f) } }
        if let ordem = opinioes(nos).lazy.compactMap({ ($0.s?.campos[_USDCampo.primOrder]?._mosCaixa as? USDArray<USDToken>)?._mosElementos }).first {
            r = _usdReordenar(r, ordem)
        }
        return r.filter { existe(P.appending(child: $0)) }
    }

    /// nomes das propriedades compostas, em ordem de dicionário (depois o propertyOrder), como o UsdPrim
    func nomesPropriedades(_ P: USDLayer.Path) -> [USDToken] {
        var vistos = Set<String>()
        var r: [USDToken] = []
        let ops = opinioes(indice(P))
        for op in ops { for f in op.s?.propriedades ?? [] where !vistos.contains(f.string) { vistos.insert(f.string); r.append(f) } }
        r.sort { _usdMenorDicionario($0.string, $1.string) }
        if let ordem = ops.lazy.compactMap({ ($0.s?.campos[_USDCampo.propertyOrder]?._mosCaixa as? USDArray<USDToken>)?._mosElementos }).first {
            r = _usdReordenar(r, ordem)
        }
        return r
    }

    // ------------------------------------------------------------ edição

    /// caminho na camada do alvo de edição para um caminho do palco
    func noAlvo(_ P: USDLayer.Path) -> USDLayer.Path? {
        let a = alvo
        if a._de == .absoluteRoot && a._para == .absoluteRoot { return P }
        guard P.hasPrefix(a._de) else { return nil }
        let rel = P.relative(to: a._de)
        return rel._t == "." ? a._para : a._para.appending(path: rel)
    }

    func camadaAlvo() -> _USDCamadaDados? { alvo._camada?._d }

    /// spec de prim no alvo de edição (com overs criadas nos ancestrais se pedir)
    func specPrimAlvo(_ P: USDLayer.Path, criar: Bool) -> (c: _USDCamadaDados, p: USDLayer.Path)? {
        guard let c = camadaAlvo(), let q = noAlvo(P) else { return nil }
        if criar { guard c.garantirPrim(q) else { return nil } }
        return c.specs[q] != nil ? (c, q) : nil
    }

    /// spec de propriedade no alvo de edição; cria a spec com o tipo composto (ou o dado) se pedir
    func specPropriedadeAlvo(_ P: USDLayer.Path, criar: Bool, tipo: USDLayer.SpecType? = nil, nomeTipo: String? = nil) -> (c: _USDCamadaDados, p: USDLayer.Path)? {
        guard P.kind == .property, let pai = P.parent, let c = camadaAlvo(), let q = noAlvo(P) else { return nil }
        if c.specs[q] != nil { return (c, q) }
        guard criar, let t = tipo ?? tipoPropriedade(P) else { return nil }
        guard specPrimAlvo(pai, criar: true) != nil, c.criar(q, t) else { return nil }
        if t == .attribute {
            let n = campo(P, _USDCampo.typeName)?.value(as: USDToken.self)?.string ?? nomeTipo ?? ""
            if !n.isEmpty { c.specs[q]!.definir(_USDCampo.typeName, USDValue(USDToken(n))) }
        }
        if let v = campo(P, _USDCampo.custom) { c.specs[q]!.definir(_USDCampo.custom, v) }
        if let v = campo(P, _USDCampo.variability) { c.specs[q]!.definir(_USDCampo.variability, v) }
        c.mudou(q)
        return (c, q)
    }

    /// spec do objeto no alvo (pseudo-raiz, prim ou propriedade)
    func specObjetoAlvo(_ P: USDLayer.Path, criar: Bool) -> (c: _USDCamadaDados, p: USDLayer.Path)? {
        if P == .absoluteRoot { return camadaAlvo().map { ($0, .absoluteRoot) } }
        if P.kind == .property { return specPropriedadeAlvo(P, criar: criar && existePropriedade(P)) }
        return specPrimAlvo(P, criar: criar)
    }
}

/// a ordem pedida primeiro (só os nomes que existem), depois os outros na ordem de antes
internal func _usdReordenar(_ nomes: [USDToken], _ ordem: [USDToken]) -> [USDToken] {
    let primeiro = ordem.filter { nomes.contains($0) }
    return primeiro + nomes.filter { !primeiro.contains($0) }
}

/// TfDictionaryLessThan: compara sem caixa e com os números por valor
internal func _usdMenorDicionario(_ a: String, _ b: String) -> Bool {
    let x = Array(a.lowercased().unicodeScalars), y = Array(b.lowercased().unicodeScalars)
    var i = 0, j = 0
    func digito(_ c: Unicode.Scalar) -> Bool { c.value >= 48 && c.value <= 57 }
    while i < x.count && j < y.count {
        if digito(x[i]) && digito(y[j]) {
            var ni = i, nj = j
            while ni < x.count && digito(x[ni]) { ni += 1 }
            while nj < y.count && digito(y[nj]) { nj += 1 }
            let da = String(String.UnicodeScalarView(x[i..<ni])), db = String(String.UnicodeScalarView(y[j..<nj]))
            let va = da.drop { $0 == "0" }, vb = db.drop { $0 == "0" }
            if va.count != vb.count { return va.count < vb.count }
            if va != vb { return va < vb }
            i = ni; j = nj
            continue
        }
        if x[i] != y[j] { return x[i].value < y[j].value }
        i += 1; j += 1
    }
    if x.count - i != y.count - j { return x.count - i < y.count - j }
    return a < b
}

// ---------------------------------------------------------------- resolução de valores

internal enum _USDInterp {
    static func lerp(_ a: Double, _ b: Double, _ u: Double) -> Double { a + (b - a) * u }

    /// interpolação linear dos tipos de ponto flutuante; nil = tipo que fica retido (held)
    static func linear(_ a: USDValue, _ b: USDValue, _ u: Double) -> USDValue? {
        switch (a._mosCaixa, b._mosCaixa) {
        case let (x as Double, y as Double): return USDValue(lerp(x, y, u))
        case let (x as Float, y as Float): return USDValue(Float(lerp(Double(x), Double(y), u)))
        case let (x as USDValue.Vec2f, y as USDValue.Vec2f):
            return USDValue(USDValue.Vec2f(Float(lerp(Double(x.x), Double(y.x), u)), Float(lerp(Double(x.y), Double(y.y), u))))
        case let (x as USDValue.Vec3f, y as USDValue.Vec3f):
            return USDValue(USDValue.Vec3f(Float(lerp(Double(x.x), Double(y.x), u)), Float(lerp(Double(x.y), Double(y.y), u)), Float(lerp(Double(x.z), Double(y.z), u))))
        case let (x as USDValue.Vec4f, y as USDValue.Vec4f):
            return USDValue(USDValue.Vec4f(Float(lerp(Double(x[0]), Double(y[0]), u)), Float(lerp(Double(x[1]), Double(y[1]), u)),
                                           Float(lerp(Double(x[2]), Double(y[2]), u)), Float(lerp(Double(x[3]), Double(y[3]), u))))
        case let (x as USDValue.Vec2d, y as USDValue.Vec2d): return USDValue(USDValue.Vec2d(lerp(x.x, y.x, u), lerp(x.y, y.y, u)))
        case let (x as USDValue.Vec3d, y as USDValue.Vec3d): return USDValue(USDValue.Vec3d(lerp(x.x, y.x, u), lerp(x.y, y.y, u), lerp(x.z, y.z, u)))
        case let (x as USDValue.Vec4d, y as USDValue.Vec4d):
            return USDValue(USDValue.Vec4d(lerp(x[0], y[0], u), lerp(x[1], y[1], u), lerp(x[2], y[2], u), lerp(x[3], y[3], u)))
        case let (x as USDValue.Quatf, y as USDValue.Quatf):
            let q = slerp((Double(x.real), Double(x.imaginary.x), Double(x.imaginary.y), Double(x.imaginary.z)),
                          (Double(y.real), Double(y.imaginary.x), Double(y.imaginary.y), Double(y.imaginary.z)), u)
            return USDValue(USDValue.Quatf(real: Float(q.0), imaginary: USDValue.Vec3f(Float(q.1), Float(q.2), Float(q.3))))
        case let (x as USDValue.Quatd, y as USDValue.Quatd):
            let q = slerp((x.real, x.imaginary.x, x.imaginary.y, x.imaginary.z), (y.real, y.imaginary.x, y.imaginary.y, y.imaginary.z), u)
            return USDValue(USDValue.Quatd(real: q.0, imaginary: USDValue.Vec3d(q.1, q.2, q.3)))
        case let (x as USDValue.Matrix4d, y as USDValue.Matrix4d):
            var m = x
            for i in 0..<16 { m._storage[i] = lerp(x._storage[i], y._storage[i], u) }
            return USDValue(m)
        case let (x as USDArray<Float>, y as USDArray<Float>) where x._mosElementos.count == y._mosElementos.count:
            return USDValue(_mosCaixa: USDArray(_mosElementos: zip(x._mosElementos, y._mosElementos).map { Float(lerp(Double($0), Double($1), u)) }))
        case let (x as USDArray<Double>, y as USDArray<Double>) where x._mosElementos.count == y._mosElementos.count:
            return USDValue(_mosCaixa: USDArray(_mosElementos: zip(x._mosElementos, y._mosElementos).map { lerp($0, $1, u) }))
        case let (x as USDArray<USDValue.Vec3f>, y as USDArray<USDValue.Vec3f>) where x._mosElementos.count == y._mosElementos.count:
            return USDValue(_mosCaixa: USDArray(_mosElementos: zip(x._mosElementos, y._mosElementos).map { a, b in
                USDValue.Vec3f(Float(lerp(Double(a.x), Double(b.x), u)), Float(lerp(Double(a.y), Double(b.y), u)), Float(lerp(Double(a.z), Double(b.z), u)))
            }))
        case let (x as USDArray<USDValue.Vec3d>, y as USDArray<USDValue.Vec3d>) where x._mosElementos.count == y._mosElementos.count:
            return USDValue(_mosCaixa: USDArray(_mosElementos: zip(x._mosElementos, y._mosElementos).map { a, b in
                USDValue.Vec3d(lerp(a.x, b.x, u), lerp(a.y, b.y, u), lerp(a.z, b.z, u))
            }))
        default:
            return nil
        }
    }

    /// slerp de quatérnios (w, x, y, z), pelo caminho mais curto, como o GfSlerp
    static func slerp(_ a: (Double, Double, Double, Double), _ b0: (Double, Double, Double, Double), _ u: Double) -> (Double, Double, Double, Double) {
        var b = b0
        var cosT = a.0 * b.0 + a.1 * b.1 + a.2 * b.2 + a.3 * b.3
        if cosT < 0 { cosT = -cosT; b = (-b.0, -b.1, -b.2, -b.3) }
        var s0 = 1 - u, s1 = u
        if 1 - cosT > 1e-5 {
            let t = acos(min(1, cosT)), st = sin(t)
            s0 = sin((1 - u) * t) / st
            s1 = sin(u * t) / st
        }
        return (s0 * a.0 + s1 * b.0, s0 * a.1 + s1 * b.1, s0 * a.2 + s1 * b.2, s0 * a.3 + s1 * b.3)
    }

    /// valor das amostras de uma spec no tempo (da camada), com o pré-tempo (limite pela esquerda)
    static func amostra(_ a: [Double: USDValue], _ t: Double, pre: Bool) -> USDValue? {
        let ts = a.keys.sorted()
        guard let primeiro = ts.first, let ultimo = ts.last else { return nil }
        func v(_ k: Double) -> USDValue? { let x = a[k]!; return x.isEmpty || x._mosCaixa is _USDBloqueio ? nil : x }
        if t < primeiro || (t == primeiro && !pre) || (t == primeiro && pre) { return v(primeiro) }
        if t > ultimo { return v(ultimo) }
        // índice do intervalo [ts[i], ts[i+1]] que contém t
        var i = 0
        var lo = 0, hi = ts.count - 1
        while lo <= hi {
            let m = (lo + hi) / 2
            if ts[m] < t || (ts[m] == t && !pre) { i = m; lo = m + 1 } else { hi = m - 1 }
        }
        if ts[i] == t && !pre { return v(ts[i]) }
        guard i + 1 < ts.count else { return v(ts[i]) }
        guard let x = v(ts[i]) else { return nil }
        guard let y = v(ts[i + 1]) else { return x }
        let u = (t - ts[i]) / (ts[i + 1] - ts[i])
        return linear(x, y, u) ?? x
    }
}

extension USDPrim.Attribute {
    internal func _resolverValor(_ time: USDStage.TimeCode) -> USDValue? {
        guard let d = _d, d.existePropriedade(_p) else { return nil }
        for op in d.opinioes(_p) {
            guard let s = op.s, s.tipo == .attribute else { continue }
            if let t = time.value, !s.amostras.isEmpty {
                return _USDInterp.amostra(s.amostras, op.o.inverter(t), pre: time.isPreTime)
            }
            if let v = s.campos[_USDCampo.defaultValue] {
                return v._mosCaixa is _USDBloqueio || v.isEmpty ? nil : v
            }
        }
        return nil
    }

    internal func _gravarValor(_ v: USDValue, _ time: USDStage.TimeCode) -> Bool {
        guard let d = _d, let pai = _p.parent, d.existe(pai), _p.kind == .property else { return false }
        if let t = d.tipoPropriedade(_p), t != .attribute { return false }
        guard let (c, q) = d.specPropriedadeAlvo(_p, criar: true, tipo: .attribute, nomeTipo: v.typeName) else { return false }
        if let t = time.value {
            c.specs[q]!.amostras[t] = v
        } else {
            c.specs[q]!.definir(_USDCampo.defaultValue, v)
        }
        c.mudou(q)
        return true
    }
}

// ---------------------------------------------------------------- metadados

extension USDStage.Object {
    /// metadados de dicionário são fundidos das opiniões mais fracas para as mais fortes
    internal static let _dicionarios: Set<String> = ["customData", "assetInfo", "customLayerData", "symmetryArguments",
                                                      "prefixSubstitutions", "suffixSubstitutions", "sdrMetadata", "clips"]

    internal func _metadadoResolvido(_ chave: USDToken, _ keyPath: USDToken?) -> USDValue? {
        guard let d = _d, _existe else { return nil }
        let ops = d.opinioes(_p)
        var v: USDValue?
        if chave == _USDCampo.specifier, _p._ehPrim {
            v = USDPrim(_palco: d, _p).specifier._set()
        } else if USDStage.Object._dicionarios.contains(chave.string) || ops.contains(where: { $0.s?.campos[chave]?._mosCaixa is _USDDicionario }) {
            var r = _USDDicionario()
            var achou = false
            for op in ops.reversed() {
                guard let x = _USDDicionario.de(op.s?.campos[chave]) else { continue }
                achou = true
                r = _usdFundir(r, x)
            }
            v = achou ? r.valor : nil
        } else {
            for op in ops { if let x = op.s?.campos[chave] { v = x; break } }
        }
        guard let kp = keyPath, !kp.isEmpty else { return v }
        return _USDDicionario.de(v)?.obter(kp.string)
    }

    internal func _gravarMetadado(_ chave: USDToken, _ keyPath: USDToken?, _ v: USDValue) -> Bool {
        guard let d = _d, _existe, let (c, q) = d.specObjetoAlvo(_p, criar: true) else { return false }
        if let kp = keyPath, !kp.isEmpty {
            var dic = _USDDicionario.de(c.specs[q]!.campos[chave]) ?? _USDDicionario()
            dic.definir(kp.string, v)
            c.specs[q]!.definir(chave, dic.valor)
        } else {
            c.specs[q]!.definir(chave, v)
        }
        c.mudou(q)
        return true
    }

    internal func _limparMetadado(_ chave: USDToken, _ keyPath: USDToken?) -> Bool {
        guard let d = _d, _existe else { return false }
        guard let (c, q) = d.specObjetoAlvo(_p, criar: false) else { return true }
        if let kp = keyPath, !kp.isEmpty {
            guard var dic = _USDDicionario.de(c.specs[q]!.campos[chave]) else { return true }
            dic.definir(kp.string, nil)
            c.specs[q]!.definir(chave, dic.itens.isEmpty ? nil : dic.valor)
        } else {
            c.specs[q]!.definir(chave, nil)
        }
        c.mudou(q)
        return true
    }

    internal var _existe: Bool {
        guard let d = _d else { return false }
        return _usd { _p.kind == .property ? d.existePropriedade(_p) : d.existe(_p) }
    }

    /// chaves de metadados de todas as opiniões (sem os campos estruturais)
    internal var _chavesMetadados: [USDToken] {
        guard let d = _d, _existe else { return [] }
        var r: [USDToken] = []
        for op in d.opinioes(_p) {
            for k in op.s?.ordem ?? [] where !r.contains(k) && !_USDCampo.estruturais.contains(k) { r.append(k) }
        }
        if _p._ehPrim, _p != .absoluteRoot, !r.contains(_USDCampo.specifier) { r.insert(_USDCampo.specifier, at: 0) }
        return r
    }
}

/// funde dois dicionários (b mais forte); sub-dicionários são fundidos também
internal func _usdFundir(_ a: _USDDicionario, _ b: _USDDicionario) -> _USDDicionario {
    var r = a
    for (k, v) in b.itens {
        if let x = _USDDicionario.de(r.itens[k]), let y = _USDDicionario.de(v) { r.itens[k] = _usdFundir(x, y).valor }
        else { r.itens[k] = v }
    }
    return r
}

// ---------------------------------------------------------------- USDStage

extension USDStage {
    internal func _ligarObservacao() {
        _usd { _ = _d.pilhaPalco }
    }

    internal static func _novo(raiz: USDLayer, sessao: USDLayer?, carga: USDStage.InitialLoadRule) -> USDStage {
        let s = sessao ?? (try? USDLayer(displayName: "session.usda"))!
        return USDStage(_dados: _USDPalcoDados(raiz: raiz, sessao: s, carga: carga))
    }

    public static func open(rootLayer: USDLayer, sessionLayer: USDLayer? = nil, options: USDStage.OpenOptions = []) throws -> USDStage {
        _novo(raiz: rootLayer, sessao: sessionLayer, carga: options._carga)
    }

    public static func open(_ path: System.FilePath, sessionLayer: USDLayer? = nil, options: USDStage.OpenOptions = []) throws -> USDStage {
        let raiz = try USDLayer.open(String(describing: path), options: options._criar ? .createNew : [])
        return _novo(raiz: raiz, sessao: sessionLayer, carga: options._carga)
    }

    public static func open(_ url: URL, loadingPayloads: USDStage.InitialLoadRule = .all) throws -> USDStage {
        guard url.isFileURL else { throw _USDErro("só arquivos locais podem ser abertos: \(url)") }
        return _novo(raiz: try USDLayer.open(url.path), sessao: nil, carga: loadingPayloads)
    }

    public init(_ buffer: Data, type: UniformTypeIdentifiers.UTType, loadingPayloads: USDStage.InitialLoadRule = .all) throws {
        let ext = type.preferredFilenameExtension?.lowercased() ?? ""
        let formato: _USDFormato
        if ext == "usdz" || buffer.starts(with: [0x50, 0x4B, 3, 4]) { formato = .usdz }
        else if ext == "usdc" { formato = .usdc }
        else { formato = .usda }
        let texto = try _USDArquivo.lerTexto(buffer, formato: formato)
        try self.init(string: texto, loadingPayloads: loadingPayloads)
    }

    public init(string: String, loadingPayloads: USDStage.InitialLoadRule = .all) throws {
        let raiz = try USDLayer(displayName: "")
        try raiz.importContents(from: string)
        _usd { raiz._d.suja = false }
        self = USDStage._novo(raiz: raiz, sessao: nil, carga: loadingPayloads)
    }

    public struct OpenOptions : Sendable, ExpressibleByArrayLiteral {
        internal var _criar = false
        internal var _carga: USDStage.InitialLoadRule = .all
        public static var createNew: USDStage.OpenOptions { var o: USDStage.OpenOptions = []; o._criar = true; return o }
        public static func loadRule(_ rule: USDStage.InitialLoadRule) -> USDStage.OpenOptions {
            var o: USDStage.OpenOptions = []; o._carga = rule; return o
        }
        public init(arrayLiteral elements: USDStage.OpenOptions...) {
            for e in elements {
                if e._criar { _criar = true }
                if e._carga == .none { _carga = .none }
            }
        }
        public typealias ArrayLiteralElement = USDStage.OpenOptions
    }

    public enum InitialLoadRule : Hashable, Sendable {
        case all
        case none
    }
}

extension USDStage {
    /// camadas que contribuem para o palco (sem as da sessão se pedir)
    internal func _camadasUsadas(sessao: Bool) -> [_USDCamadaDados] {
        _usd {
            var r: [_USDCamadaDados] = []
            var ids = Set<ObjectIdentifier>()
            func pôr(_ c: _USDCamadaDados) { if ids.insert(ObjectIdentifier(c)).inserted { r.append(c) } }
            var v = Set<ObjectIdentifier>()
            let daSessao = _d.pilha(_d.sessao._d, USDLayer.TimeOffset(), &v).map(\.c)
            if sessao { daSessao.forEach(pôr); return r }
            _d.pilha(_d.raiz._d, USDLayer.TimeOffset(), &v).map(\.c).forEach(pôr)
            for l in _d.abertas.values where !daSessao.contains(where: { $0 === l._d }) { pôr(l._d) }
            return r
        }
    }

    /// salva as camadas sujas com arquivo (as anônimas ficam de fora, como no UsdStage::Save)
    public func save() throws {
        for c in _camadasUsadas(sessao: false) where !c.anonima && _usd({ c.suja }) {
            try USDLayer(_dados: c).save()
        }
    }

    public func saveSessionLayers() throws {
        for c in _camadasUsadas(sessao: true) where !c.anonima && _usd({ c.suja }) {
            try USDLayer(_dados: c).save()
        }
    }

    public func reload() throws {
        for c in _camadasUsadas(sessao: false) + _camadasUsadas(sessao: true) where !c.anonima {
            try USDLayer(_dados: c).reload()
        }
    }

    public var pseudoRoot: USDPrim { USDPrim(_palco: _d, .absoluteRoot) }
    public var rootLayer: USDLayer { _d.raiz }

    public var defaultPrim: USDPrim? {
        get {
            guard let n = _usd({ _d.raiz.defaultPrim }) else { return nil }
            let p = prim(at: USDLayer.Path("/" + n.string))
            return p.isValid ? p : nil
        }
        nonmutating set {
            guard let p = newValue, p.isValid, p._p != .absoluteRoot else { _d.raiz.defaultPrim = nil; return }
            _d.raiz.defaultPrim = p._p.isRootPrim ? p._p.name : USDToken(String(p._p._t.dropFirst()))
        }
    }

    public var hasDefaultPrim: Bool { defaultPrim != nil }

    public func prim(at path: USDLayer.Path) -> USDPrim {
        _usd { path._ehPrim && _d.existe(path) ? USDPrim(_palco: _d, path) : USDPrim(_palco: nil, path) }
    }

    public func object(at path: USDLayer.Path) -> USDStage.Object {
        _usd {
            if path.kind == .property { return USDStage.Object(_palco: _d.existePropriedade(path) ? _d : nil, path) }
            return USDStage.Object(_palco: path._ehPrim && _d.existe(path) ? _d : nil, path)
        }
    }

    public func property(at path: USDLayer.Path) -> USDPrim.Property {
        _usd { USDPrim.Property(_palco: _d.existePropriedade(path) ? _d : nil, path) }
    }

    public func attribute(at path: USDLayer.Path) -> USDPrim.Attribute {
        _usd { USDPrim.Attribute(_palco: _d.tipoPropriedade(path) == .attribute && _d.existePropriedade(path) ? _d : nil, path) }
    }

    public func relationship(at path: USDLayer.Path) -> USDPrim.Relationship {
        _usd { USDPrim.Relationship(_palco: _d.tipoPropriedade(path) == .relationship && _d.existePropriedade(path) ? _d : nil, path) }
    }

    /// define a prim (def) e os ancestrais que ainda não estão definidos, no alvo de edição
    @discardableResult
    public func definePrim(at path: USDLayer.Path, type: USDToken) -> USDPrim {
        _usd {
            guard path.isAbsolute, path.kind == .prim, path != .absoluteRoot, path.variantSelection == nil,
                  let c = _d.camadaAlvo() else { return USDPrim(_palco: nil, path) }
            for a in path.ancestors.reversed() {
                guard let q = _d.noAlvo(a), c.garantirPrim(q) else { return USDPrim(_palco: nil, path) }
                let indefinida = USDPrim(_palco: _d, a).specifier == .over || !_d.existe(a)
                if a == path || indefinida {
                    c.specs[q]!.definir(_USDCampo.specifier, USDPrim.Specifier.def._set())
                }
                if a == path, !type.isEmpty { c.specs[q]!.definir(_USDCampo.typeName, USDValue(type)) }
                c.mudou(q)
            }
            return USDPrim(_palco: _d, path)
        }
    }

    @discardableResult
    public func overridePrim(at path: USDLayer.Path) -> USDPrim {
        _usd {
            guard path.isAbsolute, path.kind == .prim, path != .absoluteRoot, path.variantSelection == nil else {
                return USDPrim(_palco: nil, path)
            }
            if _d.existe(path) { return USDPrim(_palco: _d, path) }
            guard _d.specPrimAlvo(path, criar: true) != nil else { return USDPrim(_palco: nil, path) }
            return USDPrim(_palco: _d, path)
        }
    }

    /// remove a spec da prim no alvo de edição (as opiniões de outras camadas ficam)
    @discardableResult
    public func removePrim(at path: USDLayer.Path) -> Bool {
        _usd {
            guard let c = _d.camadaAlvo(), let q = _d.noAlvo(path), c.specs[q] != nil, q != .absoluteRoot else { return false }
            c.remover(q)
            return true
        }
    }

    public var editTarget: USDStage.EditTarget {
        get { _usd { _d.alvo } }
        nonmutating set { _usd { _d.alvo = newValue } }
    }

    public func muteLayer(_ identifier: String) {
        _usd {
            guard identifier != _d.raiz.identifier, _d.mudas.insert(identifier).inserted else { return }
            _d.mudou(.absoluteRoot)
        }
    }

    public func unmuteLayer(_ identifier: String) {
        _usd { if _d.mudas.remove(identifier) != nil { _d.mudou(.absoluteRoot) } }
    }

    public func isLayerMuted(_ identifier: String) -> Bool { _usd { _d.mudas.contains(identifier) } }

    /// eixo para cima do palco (metadado upAxis; o padrão do UsdGeom é "Y")
    public var upAxis: USDToken {
        get { _usd { _d.campo(.absoluteRoot, _USDCampo.upAxis)?.value(as: USDToken.self) } ?? USDStage.fallbackUpAxis }
        nonmutating set { _ = _mosDefinirMetadado(_USDCampo.upAxis, keyPath: nil, USDValue(newValue)) }
    }

    public static var fallbackUpAxis: USDToken { "Y" }

    /// metros por unidade (o padrão do UsdGeom é 0,01: centímetros)
    public var metersPerUnit: Double {
        get { _usd { _d.campo(.absoluteRoot, _USDCampo.metersPerUnit)?.value(as: Double.self) } ?? 0.01 }
        nonmutating set { _ = _mosDefinirMetadado(_USDCampo.metersPerUnit, keyPath: nil, USDValue(newValue)) }
    }

    public var hasAuthoredMetersPerUnit: Bool { _usd { _d.campo(.absoluteRoot, _USDCampo.metersPerUnit) != nil } }

    public var descendants: [USDPrim] { pseudoRoot.descendants }
    public var allDescendants: [USDPrim] { pseudoRoot.allDescendants }
    public func descendants(where predicate: USDPrim.Predicate) -> [USDPrim] { pseudoRoot.descendants(where: predicate) }
}

extension USDStage : @unchecked Sendable {
}

extension USDStage.EditTarget : @unchecked Sendable {
}

extension USDStage : Equatable {
    public static func == (lhs: USDStage, rhs: USDStage) -> Bool { lhs._d === rhs._d }
}

extension USDStage.EditTarget : Equatable {
    public static func == (lhs: USDStage.EditTarget, rhs: USDStage.EditTarget) -> Bool {
        lhs._camada == rhs._camada && lhs._de == rhs._de && lhs._para == rhs._para
    }
}

extension USDStage.EditTarget : CustomStringConvertible {
    public var description: String {
        guard let l = _camada else { return "EditTarget(nenhum)" }
        if _de == .absoluteRoot && _para == .absoluteRoot { return "EditTarget(\(l.identifier))" }
        return "EditTarget(\(l.identifier), \(_de) -> \(_para))"
    }
}

extension USDStage {
    internal var _mosAlvoAtual: USDStage.EditTarget { editTarget }
}

extension USDStage.EditTarget {
    /// spec de prim na camada deste alvo, pelo mapeamento de caminhos (com overs criadas se pedir)
    internal func _mosSpecDePrim(_ primPath: USDLayer.Path, criar: Bool) -> USDLayer.Spec? {
        guard let l = _camada else { return nil }
        let q: USDLayer.Path
        if _de == .absoluteRoot && _para == .absoluteRoot { q = primPath }
        else {
            guard primPath.hasPrefix(_de) else { return nil }
            let rel = primPath.relative(to: _de)
            q = rel._t == "." ? _para : _para.appending(path: rel)
        }
        return _usd {
            if criar { guard l._d.garantirPrim(q) else { return nil } }
            return l._d.specs[q] != nil ? USDLayer.Spec(_camada: l._d, q) : nil
        }
    }
}

extension USDStage.TimeCode : CustomStringConvertible {
    public var description: String {
        guard let v = _v else { return "DEFAULT" }
        if v == -Double.greatestFiniteMagnitude { return "EARLIEST" }
        return (_pre ? "pre " : "") + _MOSV.numero(v)
    }
}

extension USDStage {
    /// início e fim do palco (startTimeCode/endTimeCode da raiz; sem eles, 0...0)
    public var timeCodeRange: ClosedRange<USDStage.TimeCode> {
        get {
            let a = rootLayer.startTimeCode?.value ?? 0
            let b = rootLayer.endTimeCode?.value ?? a
            return USDStage.TimeCode(min(a, b))...USDStage.TimeCode(max(a, b))
        }
        nonmutating set {
            rootLayer.startTimeCode = newValue.lowerBound.value.map { USDLayer.TimeCode($0) }
            rootLayer.endTimeCode = newValue.upperBound.value.map { USDLayer.TimeCode($0) }
        }
    }

    /// timeCodesPerSecond da raiz, senão o framesPerSecond, senão 24 (como o UsdStage)
    public var timeCodesPerSecond: Double {
        get {
            if let v = _usd({ _d.campo(.absoluteRoot, _USDCampo.timeCodesPerSecond)?.value(as: Double.self) }) { return v }
            if let v = _usd({ _d.campo(.absoluteRoot, _USDCampo.framesPerSecond)?.value(as: Double.self) }) { return v }
            return 24
        }
        nonmutating set { rootLayer.timeCodesPerSecond = newValue }
    }
}

// ---------------------------------------------------------------- notificações

extension USDStage {
    public protocol Notice {
        var stage: USDStage { get }
        static func _addObserver(of stage: USDStage, using observer: @escaping (Self) -> Void) -> USDStage.ObservationToken
    }

    public struct ObjectsDidChange : USDStage.Notice {
        internal let _palco: USDStage
        internal let _res: [USDLayer.Path]
        internal let _mud: [USDLayer.Path]
        public var stage: USDStage { _palco }
        public var resyncedPaths: some Collection<USDLayer.Path> { _res }
        public var changedPaths: some Collection<USDLayer.Path> { _mud }
    }

    public func addObserver<Notice>(for noticeType: Notice.Type, using observer: @escaping (Notice) -> Void) -> USDStage.ObservationToken where Notice : USDStage.Notice {
        Notice._addObserver(of: self, using: observer)
    }

    /// o observador sai quando a última cópia do token some
    public struct ObservationToken : @unchecked Sendable {
        internal let _r: _USDRemocaoObservador
    }
}

internal final class _USDRemocaoObservador {
    weak var d: _USDPalcoDados?
    let id: Int
    init(_ d: _USDPalcoDados, _ id: Int) { self.d = d; self.id = id }
    deinit { if let d { _usd { _ = d.observadores.removeValue(forKey: id) } } }
}

extension USDStage.ObjectsDidChange {
    public static func _addObserver(of stage: USDStage, using observer: @escaping (USDStage.ObjectsDidChange) -> Void) -> USDStage.ObservationToken {
        _usd {
            let d = stage._d
            d.proximoObservador += 1
            let id = d.proximoObservador
            d.observadores[id] = { s, r, m in observer(USDStage.ObjectsDidChange(_palco: s, _res: r, _mud: m)) }
            return USDStage.ObservationToken(_r: _USDRemocaoObservador(d, id))
        }
    }
}

// ---------------------------------------------------------------- exportação (achatamento e pacote usdz)

extension USDStage {
    public struct ExportOptions : ExpressibleByArrayLiteral, Hashable, Sendable {
        internal var _texturas: USDStage.ExportOptions.TextureQuality?
        internal var _malhas = false

        public struct TextureQuality : Hashable, Sendable {
            internal let _n: Int
            public static var standard: USDStage.ExportOptions.TextureQuality { .init(_n: 0) }
            public static var medium: USDStage.ExportOptions.TextureQuality { .init(_n: 1) }
            public static var low: USDStage.ExportOptions.TextureQuality { .init(_n: 2) }
        }

        public static func preferSmallTextureFiles(quality: USDStage.ExportOptions.TextureQuality) -> USDStage.ExportOptions {
            var o: USDStage.ExportOptions = []; o._texturas = quality; return o
        }
        public static var preferSmallTextureFiles: USDStage.ExportOptions { preferSmallTextureFiles(quality: .standard) }
        public static var preferSmallMeshFiles: USDStage.ExportOptions { var o: USDStage.ExportOptions = []; o._malhas = true; return o }
        public init(arrayLiteral elements: USDStage.ExportOptions...) {
            for e in elements {
                if let t = e._texturas { _texturas = t }
                if e._malhas { _malhas = true }
            }
        }
        public typealias ArrayLiteralElement = USDStage.ExportOptions
    }
}

extension USDStage {
    /// camada com o palco composto inteiro (sem arcos), como o UsdStage::Flatten
    internal func _achatar(ancorarAssets: Bool = true) -> (USDLayer, [(c: _USDCamadaDados, v: USDValue)]) {
        _usd {
            let saida = (try? USDLayer(displayName: "flattened.usda"))!
            let o = saida._d
            var assets: [(c: _USDCamadaDados, v: USDValue)] = []
            // metadados da raiz (sem as sub-camadas)
            if let rs = _d.raiz._d.specs[.absoluteRoot] {
                for k in rs.ordem where k != _USDCampo.subLayers && k != _USDCampo.subLayerOffsets {
                    o.specs[.absoluteRoot]!.definir(k, rs.campos[k])
                }
            }
            let arcos: Set<USDToken> = [_USDCampo.references, _USDCampo.payload, _USDCampo.inheritPaths, _USDCampo.specializes,
                                        _USDCampo.variantSetNames, _USDCampo.variantSelection, _USDCampo.primOrder,
                                        _USDCampo.propertyOrder]
            func ancorar(_ v: USDValue, _ c: _USDCamadaDados) -> USDValue {
                guard ancorarAssets, let base = c.arquivo else { return v }
                let dir = _USDArq.dir(base)
                func abs(_ a: USDLayer.AssetPath) -> USDLayer.AssetPath {
                    let s = a.authoredPath
                    if s.isEmpty || s.hasPrefix("/") || s.contains("://") || s.hasPrefix("anon:") { return a }
                    return USDLayer.AssetPath(_USDArq.padronizar(_USDArq.juntar(dir, s)))
                }
                if let a = v._mosCaixa as? USDLayer.AssetPath { return USDValue(abs(a)) }
                if let a = v._mosCaixa as? USDArray<USDLayer.AssetPath> { return USDValue(_mosCaixa: USDArray(_mosElementos: a._mosElementos.map(abs))) }
                return v
            }
            func copiarMetadados(_ P: USDLayer.Path, _ q: USDLayer.Path, excluir: Set<USDToken>) {
                let obj = USDStage.Object(_palco: _d, P)
                for k in obj._chavesMetadados where !excluir.contains(k) && k != _USDCampo.specifier {
                    if let v = obj._metadadoResolvido(k, nil) { o.specs[q]!.definir(k, v) }
                }
            }
            func prim(_ P: USDLayer.Path) {
                for nome in _d.nomesFilhos(P) {
                    let C = P.appending(child: nome)
                    guard o.criar(C, .prim) else { continue }
                    let pr = USDPrim(_palco: _d, C)
                    o.specs[C]!.definir(_USDCampo.specifier, pr.specifier._set())
                    let t = pr._tipo
                    if !t.isEmpty { o.specs[C]!.definir(_USDCampo.typeName, USDValue(t)) }
                    copiarMetadados(C, C, excluir: arcos.union([_USDCampo.typeName]))
                    for pn in _d.nomesPropriedades(C) {
                        let PP = C.appending(property: pn)
                        guard let tipo = _d.tipoPropriedade(PP), o.criar(PP, tipo) else { continue }
                        let ops = _d.opinioes(PP)
                        for k in [_USDCampo.typeName, _USDCampo.custom, _USDCampo.variability] {
                            if let v = _d.campo(PP, k) { o.specs[PP]!.definir(k, v) }
                        }
                        copiarMetadados(PP, PP, excluir: [_USDCampo.typeName, _USDCampo.custom, _USDCampo.variability,
                                                          _USDCampo.defaultValue, _USDCampo.targetPaths, _USDCampo.connectionPaths])
                        if tipo == .attribute {
                            for op in ops {
                                guard let s = op.s else { continue }
                                if !s.amostras.isEmpty {
                                    for (t, v) in s.amostras {
                                        let av = ancorar(v, op.c)
                                        o.specs[PP]!.amostras[op.o.aplicar(t)] = av
                                        if av._mosCaixa is USDLayer.AssetPath || av._mosCaixa is USDArray<USDLayer.AssetPath> { assets.append((op.c, v)) }
                                    }
                                    break
                                }
                            }
                            for op in ops {
                                if let v = op.s?.campos[_USDCampo.defaultValue] {
                                    let av = ancorar(v, op.c)
                                    o.specs[PP]!.definir(_USDCampo.defaultValue, av)
                                    if av._mosCaixa is USDLayer.AssetPath || av._mosCaixa is USDArray<USDLayer.AssetPath> { assets.append((op.c, v)) }
                                    break
                                }
                            }
                            let con = USDPrim.Attribute(_palco: _d, PP).connections
                            if !con.isEmpty { o.specs[PP]!.definir(_USDCampo.connectionPaths, _usdValorListaOp(_USDListaOp.explicita(con))) }
                        } else {
                            let alvos = USDPrim.Relationship(_palco: _d, PP).targets
                            if !alvos.isEmpty { o.specs[PP]!.definir(_USDCampo.targetPaths, _usdValorListaOp(_USDListaOp.explicita(alvos))) }
                        }
                    }
                    prim(C)
                }
            }
            prim(.absoluteRoot)
            o.suja = false
            return (saida, assets)
        }
    }

    public func exportFlattened(to url: URL) throws { try exportFlattened(to: FilePath(url.path)) }

    public func exportFlattened(to path: System.FilePath) throws {
        try _achatar().0.export(to: path)
    }

    /// pacote .usdz: a camada achatada primeiro e, depois, os arquivos dos assets que existem no disco
    internal func _pacote(nome: String) throws -> Data {
        let (camada, _) = _achatar()
        var arquivos: [(String, Data)] = []
        var usados: [String: String] = [:]
        _usd {
            for (k, s) in camada._d.specs where s.tipo == .attribute {
                func trocar(_ a: USDLayer.AssetPath) -> USDLayer.AssetPath {
                    let caminho = a.authoredPath
                    guard caminho.hasPrefix("/"), FileManager.default.fileExists(atPath: caminho) else { return a }
                    if let n = usados[caminho] { return USDLayer.AssetPath(n) }
                    var n = "0/" + _USDArq.ultimo(caminho)
                    var i = 1
                    while usados.values.contains(n) { n = "\(i)/" + _USDArq.ultimo(caminho); i += 1 }
                    usados[caminho] = n
                    return USDLayer.AssetPath(n)
                }
                func novo(_ v: USDValue) -> USDValue {
                    if let a = v._mosCaixa as? USDLayer.AssetPath { return USDValue(trocar(a)) }
                    if let a = v._mosCaixa as? USDArray<USDLayer.AssetPath> { return USDValue(_mosCaixa: USDArray(_mosElementos: a._mosElementos.map(trocar))) }
                    return v
                }
                if let v = s.campos[_USDCampo.defaultValue] { camada._d.specs[k]!.campos[_USDCampo.defaultValue] = novo(v) }
                for (t, v) in s.amostras { camada._d.specs[k]!.amostras[t] = novo(v) }
            }
        }
        arquivos.append((nome, Data(_USDA.escrever(camada).utf8)))
        for (origem, n) in usados.sorted(by: { $0.value < $1.value }) {
            guard let dados = FileManager.default.contents(atPath: origem) else { continue }
            arquivos.append((n, dados))
        }
        return _USDZip.escrever(arquivos)
    }

    public func exportPackage(to url: URL, options: USDStage.ExportOptions = []) throws {
        try exportPackage(to: FilePath(url.path), options: options)
    }

    public func exportPackage(to path: System.FilePath, options: USDStage.ExportOptions = []) throws {
        let s = String(describing: path)
        let nome = _USDArq.semExt(_USDArq.ultimo(s)) + ".usdc"
        let dados = try _pacote(nome: nome.replacingOccurrences(of: ".usdc", with: ".usda"))
        do { try dados.write(to: URL(fileURLWithPath: s)) }
        catch { throw _USDErro("não deu para gravar \(s): \(error)") }
    }

    public func exportPackage(options: USDStage.ExportOptions = []) throws -> Data {
        try _pacote(nome: "scene.usda")
    }
}
