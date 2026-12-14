// USDKit (onda 10, parte B): USDPrim.VariantSet, USDPrim.VariantSetCollection e USDPrim.variantSets (o
// UsdVariantSet/UsdVariantSets do USD, no nível do palco).
//
// A leitura junta as specs que compõem o prim (da mais forte para a mais fraca, pelo índice de composição da parte A); a
// escrita vai para o alvo de edição do palco, criando as overs e as specs de conjunto ({set=}) e de variante
// ({set=v}) que faltam, como o Sdf.

import Foundation

extension USDPrim {
    public struct VariantSet {
        internal let _prim: USDPrim
        internal let _nome: String

        internal init(_prim: USDPrim, _ nome: String) {
            self._prim = _prim
            self._nome = nome
        }

        /// Cria o conjunto (se preciso) e a variante no alvo de edição.
        public func add(_ variantName: String) throws {
            guard USDToken.isValidIdentifier(variantName) || _MOSVariantes.nomeDeVarianteValido(variantName) else {
                throw _USDErro("nome de variante inválido: '\(variantName)'")
            }
            guard let spec = try _MOSVariantes.specNoAlvo(_prim) else {
                throw _USDErro("não foi possível criar a spec do prim \(_prim.path) no alvo de edição")
            }
            let caminho = spec._p.appending(variantSet: USDToken(_nome), variant: USDToken(variantName))
            let ok = _usd { spec._c?.garantirPrim(caminho) ?? false }
            if !ok { throw _USDErro("não foi possível criar a variante \(_nome)=\(variantName) em \(_prim.path)") }
        }

        /// Escreve a seleção no alvo de edição. O USD aceita selecionar uma variante que ainda não existe.
        public func setSelection(_ variantName: String) throws {
            guard let spec = try _MOSVariantes.specNoAlvo(_prim) else {
                throw _USDErro("não foi possível criar a spec do prim \(_prim.path) no alvo de edição")
            }
            spec._mosDefinirSelecao(USDToken(_nome), USDToken(variantName))
        }

        /// Tira a seleção escrita no alvo de edição (as camadas mais fracas voltam a valer).
        public func clearSelection() throws {
            guard let spec = try _MOSVariantes.specNoAlvo(_prim, criar: false) else { return }
            spec._mosDefinirSelecao(USDToken(_nome), nil)
        }

        /// Seleção vazia no alvo de edição: bloqueia as seleções mais fracas.
        public func blockSelection() throws {
            guard let spec = try _MOSVariantes.specNoAlvo(_prim) else {
                throw _USDErro("não foi possível criar a spec do prim \(_prim.path) no alvo de edição")
            }
            spec._mosDefinirSelecao(USDToken(_nome), USDToken(""))
        }

        /// As variantes do conjunto em todas as specs do prim, em ordem alfabética (como o std::set do USD).
        public var variantNames: [String] {
            var nomes = Set<String>()
            for s in _prim._mosSpecsB {
                let c = USDLayer.Spec(_camada: s._c, s._p.appending(variantSet: USDToken(_nome), variant: ""))
                for v in c._mosVariantes { nomes.insert(v.string) }
            }
            return nomes.sorted()
        }

        /// A seleção composta; nil sem seleção ou com a seleção bloqueada.
        public var selection: String? {
            guard let s = authoredSelection, !s.isEmpty else { return nil }
            return s
        }

        /// A seleção da spec mais forte que escreveu uma (pode ser "" quando bloqueada).
        public var authoredSelection: String? {
            for s in _prim._mosSpecsB {
                if let v = s._mosSelecoes[USDToken(_nome)] { return v.string }
            }
            return nil
        }

        /// Roda o corpo com o alvo de edição dentro da variante selecionada (/Prim{set=sel}) na camada dada (ou na
        /// camada do alvo atual). Sem seleção, o alvo continua o atual.
        public func withEditTarget<R>(layer: USDLayer? = nil, _ body: (USDStage.EditTarget) throws -> R) rethrows -> R {
            let palco = _prim.stage
            let atual = palco.editTarget
            guard let sel = selection, let camada = layer ?? atual.layer else { return try body(atual) }
            let destino = _MOSVariantes.mapear(_prim.path, atual)
                .appending(variantSet: USDToken(_nome), variant: USDToken(sel))
            let alvo = USDStage.EditTarget(_camada: camada, de: _prim.path, para: destino)
            return try palco._mosComAlvo(alvo, body)
        }

        public var prim: USDPrim { _prim }

        public var name: String { _nome }

        /// Válido se o prim é válido e alguma spec dele declara o conjunto.
        public var isValid: Bool {
            guard _prim.isValid else { return false }
            return _prim._mosSpecsB.contains { $0._mosConjuntos.contains(USDToken(_nome)) }
        }
    }
}

extension USDPrim.VariantSet: Equatable, Hashable {
    public static func == (lhs: USDPrim.VariantSet, rhs: USDPrim.VariantSet) -> Bool {
        lhs._prim == rhs._prim && lhs._nome == rhs._nome
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_prim)
        hasher.combine(_nome)
    }
}

extension USDPrim.VariantSet: Sendable {}

extension USDPrim {
    public var variantSets: USDPrim.VariantSetCollection { VariantSetCollection(_prim: self) }

    public struct VariantSetCollection {
        internal let _prim: USDPrim

        /// Cria o conjunto no alvo de edição e o acrescenta ao variantSetNames da spec.
        @discardableResult
        public func add(_ variantSetName: String) throws -> USDPrim.VariantSet {
            guard USDToken.isValidIdentifier(variantSetName) else {
                throw _USDErro("nome de conjunto de variantes inválido: '\(variantSetName)'")
            }
            guard let spec = try _MOSVariantes.specNoAlvo(_prim) else {
                throw _USDErro("não foi possível criar a spec do prim \(_prim.path) no alvo de edição")
            }
            let caminho = spec._p.appending(variantSet: USDToken(variantSetName), variant: "")
            let ok = _usd { spec._c?.garantirPrim(caminho) ?? false }
            if !ok { throw _USDErro("não foi possível criar o conjunto de variantes \(variantSetName) em \(_prim.path)") }
            return USDPrim.VariantSet(_prim: _prim, variantSetName)
        }

        /// Os conjuntos de todas as specs do prim, na ordem em que aparecem (mais forte primeiro), sem repetição.
        public var names: [String] {
            var vistos = Set<String>(), r: [String] = []
            for s in _prim._mosSpecsB {
                for c in s._mosConjuntos where !vistos.contains(c.string) {
                    vistos.insert(c.string)
                    r.append(c.string)
                }
            }
            return r
        }

        public subscript(name: String) -> USDPrim.VariantSet? {
            names.contains(name) ? USDPrim.VariantSet(_prim: _prim, name) : nil
        }

        /// As seleções compostas (a spec mais forte vence; as bloqueadas ficam de fora).
        public var selections: [String: String] {
            var r: [String: String] = [:]
            var vistos = Set<String>()
            for s in _prim._mosSpecsB {
                for (c, v) in s._mosSelecoes where !vistos.contains(c.string) {
                    vistos.insert(c.string)
                    if !v.isEmpty { r[c.string] = v.string }
                }
            }
            return r
        }
    }
}

extension USDPrim.VariantSetCollection: Sendable {}

extension USDPrim {
    /// As specs de prim e de variante que compõem o prim, da mais forte para a mais fraca.
    internal var _mosSpecsB: [USDLayer.Spec] {
        guard let d = _d else { return [] }
        return _usd {
            d.opinioes(_p).compactMap { op -> USDLayer.Spec? in
                guard let t = op.s?.tipo, t == .prim || t == .variant else { return nil }
                return USDLayer.Spec(_camada: op.c, op.p)
            }
        }
    }
}

internal enum _MOSVariantes {
    /// Nomes de variante aceitos pelo Sdf: identificador, ou começando por letra/dígito/"_" com "|" e "-" no meio.
    static func nomeDeVarianteValido(_ s: String) -> Bool {
        guard let p = s.unicodeScalars.first else { return false }
        let ok: (Unicode.Scalar) -> Bool = {
            ($0 >= "a" && $0 <= "z") || ($0 >= "A" && $0 <= "Z") || ($0 >= "0" && $0 <= "9") || $0 == "_"
        }
        guard ok(p) else { return false }
        return s.unicodeScalars.allSatisfy { ok($0) || $0 == "|" || $0 == "-" }
    }

    /// O caminho do prim no namespace da camada do alvo (variantes: /A -> /A{set=v}).
    static func mapear(_ p: USDLayer.Path, _ alvo: USDStage.EditTarget) -> USDLayer.Path {
        guard alvo._de != alvo._para, p.hasPrefix(alvo._de) else { return p }
        let resto = p.relative(to: alvo._de)
        return resto._t == "." ? alvo._para : alvo._para.appending(path: resto)
    }

    /// A spec do prim no alvo de edição; com criar, cria as overs que faltam.
    static func specNoAlvo(_ prim: USDPrim, criar: Bool = true) throws -> USDLayer.Spec? {
        guard prim.isValid else { throw _USDErro("prim inválido") }
        let alvo = prim.stage.editTarget
        guard let camada = alvo.layer else { return nil }
        let p = mapear(prim.path, alvo)
        let existe = _usd { camada._d.specs[p] != nil }
        if !existe {
            if !criar { return nil }
            guard _usd({ camada._d.garantirPrim(p) }) else { return nil }
        }
        return USDLayer.Spec(_camada: camada._d, p)
    }
}
