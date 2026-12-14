// mOS — overlay Swift do USDKit, núcleo (g01): USDLayer (SdfLayer) e as specs — USDLayer.Spec com as coleções de
// metadados e campos, USDPrim.Spec, PseudoRootSpec, Property/Attribute/Relationship.Spec, VariantSetSpec, VariantSpec e
// ChangeList. A camada guarda as specs num mapa caminho → dados; as listas de filhos ficam na spec do dono, como no
// SdfData (primChildren, properties, variantSetChildren, variantChildren). Abrir/salvar usa o .usda de
// USDKitOnda10AUSDA.swift; .usdz é lido e escrito como zip sem compressão (o pacote do USD).
import Foundation
import System

// ---------------------------------------------------------------- nomes dos campos do Sdf

internal enum _USDCampo {
    static let specifier: USDToken = "specifier"
    static let typeName: USDToken = "typeName"
    static let active: USDToken = "active"
    static let kind: USDToken = "kind"
    static let instanceable: USDToken = "instanceable"
    static let documentation: USDToken = "documentation"
    static let comment: USDToken = "comment"
    static let customData: USDToken = "customData"
    static let assetInfo: USDToken = "assetInfo"
    static let permission: USDToken = "permission"
    static let references: USDToken = "references"
    static let payload: USDToken = "payload"
    static let inheritPaths: USDToken = "inheritPaths"
    static let specializes: USDToken = "specializes"
    static let variantSetNames: USDToken = "variantSetNames"
    static let relocates: USDToken = "relocates"
    static let symmetryFunction: USDToken = "symmetryFunction"
    static let symmetricPeer: USDToken = "symmetricPeer"
    static let symmetryArguments: USDToken = "symmetryArguments"
    static let prefix: USDToken = "prefix"
    static let suffix: USDToken = "suffix"
    static let prefixSubstitutions: USDToken = "prefixSubstitutions"
    static let suffixSubstitutions: USDToken = "suffixSubstitutions"
    static let custom: USDToken = "custom"
    static let variability: USDToken = "variability"
    static let defaultValue: USDToken = "default"
    static let timeSamples: USDToken = "timeSamples"
    static let connectionPaths: USDToken = "connectionPaths"
    static let targetPaths: USDToken = "targetPaths"
    static let noLoadHint: USDToken = "noLoadHint"
    static let colorSpace: USDToken = "colorSpace"
    static let displayName: USDToken = "displayName"
    static let hidden: USDToken = "hidden"
    static let primOrder: USDToken = "primOrder"
    static let propertyOrder: USDToken = "propertyOrder"
    static let apiSchemas: USDToken = "apiSchemas"
    static let subLayers: USDToken = "subLayers"
    static let subLayerOffsets: USDToken = "subLayerOffsets"
    static let defaultPrim: USDToken = "defaultPrim"
    static let startTimeCode: USDToken = "startTimeCode"
    static let endTimeCode: USDToken = "endTimeCode"
    static let timeCodesPerSecond: USDToken = "timeCodesPerSecond"
    static let framesPerSecond: USDToken = "framesPerSecond"
    static let upAxis: USDToken = "upAxis"
    static let metersPerUnit: USDToken = "metersPerUnit"
    static let variantSelection: USDToken = "variantSelection"

    /// campos que não são metadados (o Sdf os trata como campos obrigatórios/estruturais)
    static let estruturais: Set<USDToken> = [specifier, typeName, custom, variability, defaultValue, timeSamples,
                                             connectionPaths, targetPaths]
}

// ---------------------------------------------------------------- estrutura da camada

extension _USDCamadaDados {
    /// caminho da spec dona (onde o nome entra na lista de filhos)
    func dono(_ p: USDLayer.Path, _ tipo: USDLayer.SpecType) -> USDLayer.Path? {
        var partes = p._partes
        guard let u = partes.e.last else { return nil }
        switch tipo {
        case .variant:
            guard case .variante(let c, _) = u else { return nil }
            partes.e[partes.e.count - 1] = .variante(c, "")
            return USDLayer.Path(_partes: partes)
        default:
            return p.parent
        }
    }

    /// cria a spec (o dono precisa existir); devolve false se o caminho não serve para o tipo
    func criar(_ p: USDLayer.Path, _ tipo: USDLayer.SpecType) -> Bool {
        if let e = specs[p] { return e.tipo == tipo }
        guard p.isAbsolute, let d = dono(p, tipo), let ds = specs[d] else { return false }
        let k = p.kind
        switch tipo {
        case .prim:
            guard k == .prim, ds.tipo == .prim || ds.tipo == .pseudoRoot || ds.tipo == .variant else { return false }
            specs[d]!.filhos.append(p.name)
        case .attribute, .relationship:
            guard k == .property, ds.tipo == .prim || ds.tipo == .variant else { return false }
            specs[d]!.propriedades.append(p.name)
        case .variantSet:
            guard let vs = p.variantSelection, vs.variant.isEmpty, ds.tipo == .prim || ds.tipo == .variant else { return false }
            specs[d]!.conjuntos.append(USDToken(vs.set))
        case .variant:
            guard let vs = p.variantSelection, !vs.variant.isEmpty, ds.tipo == .variantSet else { return false }
            specs[d]!.variantes.append(USDToken(vs.variant))
        case .connection, .relationshipTarget:
            guard k == .target, ds.tipo == .attribute || ds.tipo == .relationship else { return false }
        case .pseudoRoot:
            return false
        }
        specs[p] = _USDSpecDados(tipo: tipo)
        mudou(p)
        return true
    }

    /// k está em p ou abaixo dele (um conjunto de variantes /A{s=} cobre também as variantes /A{s=v})
    static func abaixo(_ k: USDLayer.Path, _ p: USDLayer.Path) -> Bool {
        if k.hasPrefix(p) { return true }
        let pp = p._partes
        guard case .variante(let c, "")? = pp.e.last else { return false }
        let kp = k._partes
        guard kp.absoluto == pp.absoluto, kp.e.count >= pp.e.count else { return false }
        guard Array(kp.e[..<(pp.e.count - 1)]) == Array(pp.e.dropLast()) else { return false }
        if case .variante(c, _) = kp.e[pp.e.count - 1] { return true }
        return false
    }

    func remover(_ p: USDLayer.Path) {
        guard let s = specs[p], s.tipo != .pseudoRoot else { return }
        if let d = dono(p, s.tipo), specs[d] != nil {
            let n = p.name
            switch s.tipo {
            case .prim: specs[d]!.filhos.removeAll { $0 == n }
            case .attribute, .relationship: specs[d]!.propriedades.removeAll { $0 == n }
            case .variantSet:
                if let vs = p.variantSelection { specs[d]!.conjuntos.removeAll { $0.string == vs.set } }
            case .variant:
                if let vs = p.variantSelection { specs[d]!.variantes.removeAll { $0.string == vs.variant } }
            default: break
            }
        }
        for k in Array(specs.keys) where _USDCamadaDados.abaixo(k, p) { specs.removeValue(forKey: k) }
        mudou(p)
    }

    /// troca o prefixo de todos os caminhos de uma subárvore (renomear/reparentar)
    func mover(_ de: USDLayer.Path, _ para: USDLayer.Path) {
        var novos: [USDLayer.Path: _USDSpecDados] = [:]
        for (k, v) in specs where _USDCamadaDados.abaixo(k, de) {
            specs.removeValue(forKey: k)
            let resto = k.relative(to: de)
            let nk = resto._t == "." ? para : para.appending(path: resto)
            novos[nk] = v
        }
        for (k, v) in novos { specs[k] = v }
        mudou(para)
    }

    /// cria as overs que faltam até o caminho de prim
    func garantirPrim(_ p: USDLayer.Path, especificador: USDPrim.Specifier = .over) -> Bool {
        if p == .absoluteRoot { return true }
        if let s = specs[p] { return s.tipo == .prim || s.tipo == .variant || s.tipo == .pseudoRoot }
        if case .variante(let c, let v)? = p._partes.e.last {
            guard let pai = p.parent, garantirPrim(pai) else { return false }
            let conj = pai.appending(variantSet: USDToken(c), variant: "")
            guard criar(conj, .variantSet) else { return false }
            return v.isEmpty ? true : criar(p, .variant)
        }
        guard let pai = p.parent, garantirPrim(pai), criar(p, .prim) else { return false }
        specs[p]!.definir(_USDCampo.specifier, especificador._set())
        return true
    }

    func limpar() {
        specs = [USDLayer.Path._raizAbsoluta: _USDSpecDados(tipo: .pseudoRoot)]
        mudou(.absoluteRoot)
    }
}

extension USDLayer {
    internal func _criarSpec(_ p: USDLayer.Path, _ tipo: USDLayer.SpecType) -> Bool { _d.criar(p, tipo) }
    internal func _removerSpec(_ p: USDLayer.Path) { _d.remover(p) }
}

// ---------------------------------------------------------------- abrir, salvar e exportar

/// formato do arquivo pelo nome
internal enum _USDFormato {
    case usda, usdc, usdz

    static func de(_ caminho: String) -> _USDFormato {
        let e = _USDArq.ext(caminho)
        if e == "usdz" { return .usdz }
        if e == "usdc" { return .usdc }
        return .usda
    }
}

internal enum _USDArquivo {
    /// conteúdo de texto de um arquivo USD (usda direto; usdz: o primeiro .usda do pacote; usd: texto se começar por #usda)
    static func lerTexto(_ dados: Data, formato: _USDFormato) throws -> String {
        switch formato {
        case .usdz:
            let arquivos = try _USDZip.ler(dados)
            guard let primeiro = arquivos.first else { throw _USDErro("pacote usdz vazio") }
            let e = _USDArq.ext(primeiro.nome)
            guard e == "usda" || (e == "usd" && primeiro.dados.starts(with: Array("#usda".utf8))) else {
                throw _USDErro("o pacote usdz guarda a camada em \(primeiro.nome), formato binário usdc, que este USDKit não lê")
            }
            return String(decoding: primeiro.dados, as: UTF8.self)
        case .usdc:
            throw _USDErro("formato binário usdc não suportado; use .usda")
        case .usda:
            if dados.starts(with: Array("PXR-USDC".utf8)) {
                throw _USDErro("formato binário usdc não suportado; use .usda")
            }
            return String(decoding: dados, as: UTF8.self)
        }
    }

    static func gravar(_ camada: USDLayer, em caminho: String) throws {
        let texto = _USDA.escrever(camada)
        let dados: Data
        switch _USDFormato.de(caminho) {
        case .usdc:
            throw _USDErro("escrita do formato binário usdc não suportada; use .usda ou .usdz")
        case .usdz:
            let nome = _USDArq.semExt(_USDArq.ultimo(caminho)) + ".usda"
            dados = _USDZip.escrever([(nome, Data(texto.utf8))])
        case .usda:
            dados = Data(texto.utf8)
        }
        do { try dados.write(to: URL(fileURLWithPath: caminho)) }
        catch { throw _USDErro("não deu para gravar \(caminho): \(error)") }
    }
}

extension USDLayer {
    public func export(to url: URL) throws { try export(to: FilePath(url.path)) }
    public func export(to path: System.FilePath) throws {
        try _usd { try _USDArquivo.gravar(self, em: String(describing: path)) }
    }
    public func importContents(from string: String) throws {
        try _usd {
            let nova = _USDCamadaDados(identificador: "", nomeExibicao: "", anonima: true, arquivo: nil)
            try _USDA.ler(string, em: nova)
            _d.specs = nova.specs
            _d.mudou(.absoluteRoot)
        }
    }
    public func importContents(from path: System.FilePath) throws {
        let s = String(describing: path)
        guard let dados = FileManager.default.contents(atPath: s) else { throw _USDErro("arquivo não encontrado: \(s)") }
        try importContents(from: try _USDArquivo.lerTexto(dados, formato: _USDFormato.de(s)))
    }
}

extension USDLayer : @unchecked Sendable {
}

extension USDLayer {
    /// abre (ou acha aberta) a camada do arquivo; com .createNew cria uma camada nova vazia ligada ao caminho
    public static func open(_ identifier: String, options: USDLayer.OpenOptions = []) throws -> USDLayer {
        try _usd {
            let caminho = _USDArq.padronizar(identifier)
            if !options._criar, let c = _USDCamadaDados.registro[caminho]?.c { return USDLayer(_dados: c) }
            let nome = _USDArq.ultimo(caminho)
            let d = _USDCamadaDados(identificador: caminho, nomeExibicao: nome, anonima: false, arquivo: caminho)
            if options._criar {
                if let c = _USDCamadaDados.registro[caminho]?.c { c.limpar(); c.suja = false; return USDLayer(_dados: c) }
            } else {
                guard let dados = FileManager.default.contents(atPath: caminho) else {
                    throw _USDErro("camada não encontrada: \(identifier)")
                }
                try _USDA.ler(try _USDArquivo.lerTexto(dados, formato: _USDFormato.de(caminho)), em: d)
                d.suja = false
            }
            _USDCamadaDados.registro[caminho] = _USDFraca(d)
            return USDLayer(_dados: d)
        }
    }

    public static func find(identifier: String) -> USDLayer? {
        _usd {
            if let c = _USDCamadaDados.registro[identifier]?.c { return USDLayer(_dados: c) }
            if let c = _USDCamadaDados.registro[_USDArq.padronizar(identifier)]?.c { return USDLayer(_dados: c) }
            return nil
        }
    }

    public struct OpenOptions : Sendable, ExpressibleByArrayLiteral {
        internal var _criar = false
        public static var createNew: USDLayer.OpenOptions { var o = USDLayer.OpenOptions(); o._criar = true; return o }
        public init() {}
        public init(arrayLiteral elements: USDLayer.OpenOptions...) { _criar = elements.contains { $0._criar } }
        public typealias ArrayLiteralElement = USDLayer.OpenOptions
    }
}

extension USDLayer {
    public func save() throws {
        try _usd {
            guard let a = _d.arquivo else { throw _USDErro("camada anônima não tem arquivo para salvar") }
            try _USDArquivo.gravar(self, em: a)
            _d.suja = false
        }
    }
    public func reload() throws {
        try _usd {
            guard let a = _d.arquivo else { return }
            guard let dados = FileManager.default.contents(atPath: a) else { throw _USDErro("arquivo não encontrado: \(a)") }
            let nova = _USDCamadaDados(identificador: "", nomeExibicao: "", anonima: true, arquivo: nil)
            try _USDA.ler(try _USDArquivo.lerTexto(dados, formato: _USDFormato.de(a)), em: nova)
            _d.specs = nova.specs
            _d.mudou(.absoluteRoot)
            _d.suja = false
        }
    }
    public func clear() { _usd { _d.limpar() } }
    public var isDirty: Bool { _usd { _d.suja } }
    public var isAnonymous: Bool { _d.anonima }
    public var isMuted: Bool {
        get { _usd { _d.muda } }
        nonmutating set { _usd { _d.muda = newValue; for f in _d.aoMudar.values { f(.absoluteRoot) } } }
    }
}

extension USDLayer {
    public var identifier: String { _usd { _d.identificador } }
    public var resolvedPath: System.FilePath? { _usd { _d.arquivo.map { FilePath($0) } } }
    public var displayName: String { _usd { _d.nomeExibicao } }
}

extension USDLayer {
    internal func _raizCampo<T: USDValueProtocol>(_ n: USDToken, _ t: T.Type) -> T? {
        _usd { _d.specs[.absoluteRoot]?.campos[n]?.value(as: T.self) }
    }
    internal func _raizDefinir(_ n: USDToken, _ v: USDValue?) {
        _usd { _d.specs[.absoluteRoot]!.definir(n, v); _d.mudou(.absoluteRoot) }
    }

    public var subLayerPaths: [USDLayer.AssetPath] {
        get {
            _usd {
                guard let v = _d.specs[.absoluteRoot]?.campos[_USDCampo.subLayers] else { return [] }
                if let a = v._mosCaixa as? USDArray<String> { return a._mosElementos.map { USDLayer.AssetPath($0) } }
                if let a = v._mosCaixa as? USDArray<USDLayer.AssetPath> { return a._mosElementos }
                return []
            }
        }
        nonmutating set {
            _raizDefinir(_USDCampo.subLayers, newValue.isEmpty ? nil : USDValue(_mosCaixa: USDArray<String>(_mosElementos: newValue.map(\.authoredPath))))
        }
    }

    /// deslocamentos de tempo das sub-camadas (subLayerOffsets), um por sub-camada
    internal var _deslocamentosSub: [USDLayer.TimeOffset] {
        _usd { (_d.specs[.absoluteRoot]?.campos[_USDCampo.subLayerOffsets]?._mosCaixa as? USDArray<USDLayer.TimeOffset>)?._mosElementos ?? [] }
    }
}

extension USDLayer {
    public var startTimeCode: USDLayer.TimeCode? {
        get { _raizCampo(_USDCampo.startTimeCode, Double.self).map { USDLayer.TimeCode($0) } }
        nonmutating set { _raizDefinir(_USDCampo.startTimeCode, newValue.map { USDValue($0.value) }) }
    }
    public var endTimeCode: USDLayer.TimeCode? {
        get { _raizCampo(_USDCampo.endTimeCode, Double.self).map { USDLayer.TimeCode($0) } }
        nonmutating set { _raizDefinir(_USDCampo.endTimeCode, newValue.map { USDValue($0.value) }) }
    }
    public var timeCodesPerSecond: Double? {
        get { _raizCampo(_USDCampo.timeCodesPerSecond, Double.self) }
        nonmutating set { _raizDefinir(_USDCampo.timeCodesPerSecond, newValue.map { USDValue($0) }) }
    }
}

extension USDLayer {
    public var defaultPrim: USDToken? {
        get { _raizCampo(_USDCampo.defaultPrim, USDToken.self).flatMap { $0.isEmpty ? nil : $0 } }
        nonmutating set { _raizDefinir(_USDCampo.defaultPrim, newValue.map { USDValue($0) }) }
    }
}

extension USDLayer {
    public func prim(at path: USDLayer.Path) -> USDPrim.Spec? {
        _usd {
            guard let s = _d.specs[path], s.tipo == .prim || s.tipo == .pseudoRoot else { return nil }
            return USDPrim.Spec(_s: USDLayer.Spec(_camada: _d, path))
        }
    }
    public func specType(at path: USDLayer.Path) -> USDLayer.SpecType? { _usd { _d.specs[path]?.tipo } }
    public func fields(at path: USDLayer.Path) -> [USDToken] { spec(at: path)?.fields ?? [] }
    public func field(at path: USDLayer.Path, name: USDToken) -> USDValue? { _usd { _d.specs[path]?.campos[name] } }
    public func setField(at path: USDLayer.Path, name: USDToken, value: USDValue) {
        _usd {
            guard _d.specs[path] != nil else { return }
            _d.specs[path]!.definir(name, value.isEmpty ? nil : value)
            _d.mudou(path)
        }
    }
    public func setField<T>(at path: USDLayer.Path, name: USDToken, value: T) where T : USDValueProtocol {
        setField(at: path, name: name, value: value._set())
    }
}

extension USDLayer {
    public var allTimeSamples: Set<USDLayer.TimeCode> {
        _usd { Set(_d.specs.values.flatMap { $0.amostras.keys }.map { USDLayer.TimeCode($0) }) }
    }
    public func timeSamples(at path: USDLayer.Path) -> Set<USDLayer.TimeCode> {
        _usd { Set((_d.specs[path]?.amostras.keys).map { $0.map { USDLayer.TimeCode($0) } } ?? []) }
    }
    public func timeSample(at path: USDLayer.Path, time: USDLayer.TimeCode) -> USDValue? {
        _usd { _d.specs[path]?.amostras[time.value] }
    }
    public func setTimeSample(at path: USDLayer.Path, time: USDLayer.TimeCode, value: USDValue) {
        _usd {
            guard _d.specs[path] != nil else { return }
            _d.specs[path]!.amostras[time.value] = value
            _d.mudou(path)
        }
    }
    public func setTimeSample<T>(at path: USDLayer.Path, time: USDLayer.TimeCode, value: T) where T : USDValueProtocol {
        setTimeSample(at: path, time: time, value: value._set())
    }
    public func eraseTimeSample(at path: USDLayer.Path, time: USDLayer.TimeCode) {
        _usd {
            guard _d.specs[path] != nil else { return }
            _d.specs[path]!.amostras.removeValue(forKey: time.value)
            _d.mudou(path)
        }
    }
}

extension USDLayer {
    public var isValid: Bool { true }

    /// percorre a subárvore em pós-ordem (os filhos antes do próprio caminho), como SdfLayer::Traverse
    public func traverse(at path: USDLayer.Path, _ body: (USDLayer.Path) -> Void) {
        func visitar(_ p: USDLayer.Path) {
            guard let s = _usd({ _d.specs[p] }) else { return }
            for c in s.conjuntos {
                let cp = p.appending(variantSet: c, variant: "")
                if let cs = _usd({ _d.specs[cp] }) {
                    for v in cs.variantes { visitar(p.appending(variantSet: c, variant: v)) }
                    body(cp)
                }
            }
            for f in s.filhos { visitar(p.appending(child: f)) }
            for pr in s.propriedades { visitar(p.appending(property: pr)) }
            body(p)
        }
        visitar(path)
    }
}

extension USDLayer : Equatable {
    public static func == (lhs: USDLayer, rhs: USDLayer) -> Bool { lhs._d === rhs._d }
}

extension USDLayer : Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(_d)) }
}

extension USDLayer : CustomStringConvertible {
    public var description: String { "USDLayer(\(identifier))" }
}

extension USDLayer {
    public func spec(at path: USDLayer.Path) -> USDLayer.Spec? {
        _usd { _d.specs[path] != nil ? USDLayer.Spec(_camada: _d, path) : nil }
    }

    /// copia a spec e tudo abaixo dela para outro caminho (SdfCopySpec); o dono do destino precisa existir
    @discardableResult
    public func copy(from srcPath: USDLayer.Path, to dstPath: USDLayer.Path, in dstLayer: USDLayer? = nil) -> Bool {
        _usd {
            let destino = (dstLayer ?? self)._d
            guard let s = _d.specs[srcPath] else { return false }
            if destino.specs[dstPath] != nil, !(destino === _d && srcPath == dstPath) { destino.remover(dstPath) }
            if s.tipo != .pseudoRoot {
                guard destino.criar(dstPath, s.tipo) else { return false }
            }
            for (k, v) in _d.specs where _USDCamadaDados.abaixo(k, srcPath) {
                let resto = k.relative(to: srcPath)
                let nk = resto._t == "." ? dstPath : dstPath.appending(path: resto)
                destino.specs[nk] = v
            }
            destino.mudou(dstPath)
            return true
        }
    }
}

extension USDLayer {
    public func relationship(at path: USDLayer.Path) -> USDPrim.Relationship.Spec? {
        _usd { _d.specs[path]?.tipo == .relationship ? USDPrim.Relationship.Spec(_s: USDLayer.Spec(_camada: _d, path)) : nil }
    }
    public func property(at path: USDLayer.Path) -> USDPrim.Property.Spec? {
        _usd {
            let t = _d.specs[path]?.tipo
            return t == .attribute || t == .relationship ? USDPrim.Property.Spec(_s: USDLayer.Spec(_camada: _d, path)) : nil
        }
    }
    public func attribute(at path: USDLayer.Path) -> USDPrim.Attribute.Spec? {
        _usd { _d.specs[path]?.tipo == .attribute ? USDPrim.Attribute.Spec(_s: USDLayer.Spec(_camada: _d, path)) : nil }
    }
}

// ---------------------------------------------------------------- USDLayer.Spec e coleções

extension USDLayer.Spec : Equatable {
    public static func == (lhs: USDLayer.Spec, rhs: USDLayer.Spec) -> Bool { lhs._c === rhs._c && lhs._p == rhs._p }
}

extension USDLayer.Spec {
    internal var _dados: _USDSpecDados? { _usd { _c?.specs[_p] } }
    internal var _camada: USDLayer? { _c.map { USDLayer(_dados: $0) } }

    internal func _ler<T: USDValueProtocol>(_ n: USDToken, _ t: T.Type) -> T? { _mosCampo(n)?.value(as: T.self) }
    internal func _gravar(_ n: USDToken, _ v: USDValue?) { _mosDefinirCampo(n, v) }

    internal func _dic(_ n: USDToken) -> [String: USDValue] { _USDDicionario.de(_mosCampo(n))?.itens ?? [:] }
    internal func _dicDefinir(_ n: USDToken, _ chave: String, _ v: USDValue?) {
        var d = _USDDicionario.de(_mosCampo(n)) ?? _USDDicionario()
        d.definir(chave, v)
        _gravar(n, d.itens.isEmpty ? nil : d.valor)
    }
    internal func _texto(_ n: USDToken) -> String? { _ler(n, String.self) }
    internal func _token(_ n: USDToken) -> USDToken? { _ler(n, USDToken.self) }
}

extension USDLayer.Spec {
    public protocol MetadataCollection {
        var _spec: USDLayer.Spec { get }
    }
}

extension USDLayer.Spec.MetadataCollection {
    public var specType: USDLayer.SpecType? { _spec._dados?.tipo }
    /// a spec foi apagada da camada (ou nunca existiu)
    public var isDormant: Bool { _spec._dados == nil }
    public var layer: USDLayer? { _spec._camada }
    public var path: USDLayer.Path { _spec._p }
    public var infoKeys: [USDToken] { _spec._dados?.ordem ?? [] }
    public var metadataInfoKeys: [USDToken] { infoKeys.filter { !_USDCampo.estruturais.contains($0) } }
    public func info(_ key: USDToken) -> USDValue? { _spec._mosCampo(key) }
    public func setInfo(_ key: USDToken, to value: USDValue) { _spec._mosDefinirCampo(key, value.isEmpty ? nil : value) }
    public func clearInfo(_ key: USDToken) { _spec._mosDefinirCampo(key, nil) }
}

extension USDLayer.Spec : USDLayer.Spec.MetadataCollection {
    public var _spec: USDLayer.Spec { self }
}

extension USDLayer.Spec {
    public protocol FieldCollection {
        var _spec: USDLayer.Spec { get }
    }
}

extension USDLayer.Spec.FieldCollection {
    public var fields: [USDToken] {
        guard let d = _spec._dados else { return [] }
        var r = d.ordem
        if !d.amostras.isEmpty { r.append(_USDCampo.timeSamples) }
        if !d.filhos.isEmpty { r.append("primChildren") }
        if !d.propriedades.isEmpty { r.append("properties") }
        if !d.conjuntos.isEmpty { r.append("variantSetChildren") }
        if !d.variantes.isEmpty { r.append("variantChildren") }
        if !d.selecoes.isEmpty { r.append(_USDCampo.variantSelection) }
        return r
    }
    public func field(_ name: USDToken) -> USDValue? {
        guard let d = _spec._dados else { return nil }
        if let v = d.campos[name] { return v }
        switch name.string {
        case "primChildren": return d.filhos.isEmpty ? nil : USDValue(_mosCaixa: USDArray(_mosElementos: d.filhos))
        case "properties": return d.propriedades.isEmpty ? nil : USDValue(_mosCaixa: USDArray(_mosElementos: d.propriedades))
        case "variantSetChildren": return d.conjuntos.isEmpty ? nil : USDValue(_mosCaixa: USDArray(_mosElementos: d.conjuntos))
        case "variantChildren": return d.variantes.isEmpty ? nil : USDValue(_mosCaixa: USDArray(_mosElementos: d.variantes))
        case "variantSelection":
            guard !d.selecoes.isEmpty else { return nil }
            var dic = _USDDicionario()
            for (k, v) in d.selecoes { dic.itens[k.string] = USDValue(v.string) }
            return dic.valor
        default: return nil
        }
    }
    @discardableResult
    public func setField(_ name: USDToken, to value: USDValue) -> Bool {
        _spec._mosDefinirCampo(name, value.isEmpty ? nil : value)
    }
    @discardableResult
    public func clearField(_ name: USDToken) -> Bool {
        guard _spec._dados?.campos[name] != nil else { return false }
        return _spec._mosDefinirCampo(name, nil)
    }
    public func field<T>(_ name: USDToken, as type: T.Type) -> T? where T : USDValueProtocol {
        field(name)?.value(as: T.self)
    }
    @discardableResult
    public func setField<T>(_ name: USDToken, to value: T) -> Bool where T : USDValueProtocol {
        _spec._mosDefinirCampo(name, value._set())
    }
    /// sem campos além dos obrigatórios e (se não ignorar) sem filhos
    public func isInert(ignoringChildren: Bool = false) -> Bool {
        guard let d = _spec._dados else { return true }
        let significativos = d.ordem.filter { n in
            if n == _USDCampo.specifier, d.campos[n]?.value(as: USDPrim.Specifier.self) == .over { return false }
            if n == _USDCampo.custom || n == _USDCampo.variability { return false }
            return true
        }
        if !significativos.isEmpty || !d.amostras.isEmpty || !d.selecoes.isEmpty { return false }
        if ignoringChildren { return true }
        return d.filhos.isEmpty && d.propriedades.isEmpty && d.conjuntos.isEmpty && d.variantes.isEmpty
    }
}

extension USDLayer.Spec : USDLayer.Spec.FieldCollection {
}

// ---------------------------------------------------------------- PseudoRootSpec

extension USDPrim {
    public struct PseudoRootSpec {
        internal let _s: USDLayer.Spec
        public init() { _s = USDLayer.Spec() }
        public init?(_ spec: USDLayer.Spec) {
            guard spec._dados?.tipo == .pseudoRoot else { return nil }
            _s = spec
        }
    }
}

extension USDPrim.Spec {
    public init(_ pseudoRoot: USDPrim.PseudoRootSpec) { _s = pseudoRoot._s }
}

extension USDLayer.Spec {
    public init(_ pseudoRootSpec: USDPrim.PseudoRootSpec) { self = pseudoRootSpec._s }
}

extension USDPrim.PseudoRootSpec : Equatable {
    public static func == (lhs: USDPrim.PseudoRootSpec, rhs: USDPrim.PseudoRootSpec) -> Bool { lhs._s == rhs._s }
}

extension USDPrim.PseudoRootSpec : USDLayer.Spec.MetadataCollection {
    public var _spec: USDLayer.Spec { _s }
}

extension USDPrim.PseudoRootSpec : USDLayer.Spec.FieldCollection {
}

// ---------------------------------------------------------------- USDPrim.Spec

extension USDPrim {
    public struct Spec {
        internal let _s: USDLayer.Spec
        internal init(_s: USDLayer.Spec) { self._s = _s }
        public init() { _s = USDLayer.Spec() }
        public init?(_ spec: USDLayer.Spec) {
            let t = spec._dados?.tipo
            guard t == .prim || t == .pseudoRoot else { return nil }
            _s = spec
        }
        public init?(parentLayer: USDLayer, name: USDToken, specifier: USDPrim.Specifier, typeName: String = "") {
            self.init(_dono: USDLayer.Spec(_camada: parentLayer._d, .absoluteRoot), name, specifier, typeName)
        }
        public init?(parentPrimSpec: USDPrim.Spec, name: USDToken, specifier: USDPrim.Specifier, typeName: String = "") {
            self.init(_dono: parentPrimSpec._s, name, specifier, typeName)
        }
        /// a spec de prim do caminho, criando as overs que faltam (SdfCreatePrimInLayer)
        public init?(layer: USDLayer, primPath: USDLayer.Path) {
            guard primPath.kind == .prim, primPath.isAbsolute else { return nil }
            let ok = _usd { layer._d.garantirPrim(primPath) }
            guard ok else { return nil }
            _s = USDLayer.Spec(_camada: layer._d, primPath)
        }

        internal init?(_dono: USDLayer.Spec, _ name: USDToken, _ specifier: USDPrim.Specifier, _ typeName: String) {
            guard let c = _dono._c, USDPrim.Spec.isValidName(name) else { return nil }
            let p = _dono._p.appending(child: name)
            let ok: Bool = _usd {
                guard c.specs[p] == nil, c.criar(p, .prim) else { return false }
                c.specs[p]!.definir(_USDCampo.specifier, specifier._set())
                if !typeName.isEmpty { c.specs[p]!.definir(_USDCampo.typeName, USDValue(USDToken(typeName))) }
                return true
            }
            guard ok else { return nil }
            _s = USDLayer.Spec(_camada: c, p)
        }
    }
}

extension USDLayer.Spec {
    public init(_ primSpec: USDPrim.Spec) { self = primSpec._s }
}

extension USDPrim.Spec : Equatable {
    public static func == (lhs: USDPrim.Spec, rhs: USDPrim.Spec) -> Bool { lhs._s == rhs._s }
}

extension USDPrim.Spec : USDLayer.Spec.MetadataCollection {
    public var _spec: USDLayer.Spec { _s }
}

extension USDPrim.Spec : USDLayer.Spec.FieldCollection {
}

/// troca o nome do último elemento de uma spec (prim ou propriedade) e move a subárvore
internal func _usdRenomear(_ s: USDLayer.Spec, _ novo: USDToken, propriedade: Bool) throws {
    try _usd {
        guard let c = s._c, let dados = c.specs[s._p] else { throw _USDErro("spec inválida") }
        let valido = propriedade ? USDToken.isValidIdentifier(novo.string, namespaced: true) : USDToken.isValidIdentifier(novo.string)
        guard valido else { throw _USDErro("nome inválido: \(novo.string)") }
        let destino = s._p.replacing(name: novo)
        guard !destino._vazio else { throw _USDErro("nome inválido: \(novo.string)") }
        if destino == s._p { return }
        guard c.specs[destino] == nil else { throw _USDErro("já existe \(destino)") }
        guard let d = c.dono(s._p, dados.tipo) else { throw _USDErro("spec sem dono") }
        let velho = s._p.name
        if propriedade {
            if let i = c.specs[d]?.propriedades.firstIndex(of: velho) { c.specs[d]!.propriedades[i] = novo }
        } else if let i = c.specs[d]?.filhos.firstIndex(of: velho) { c.specs[d]!.filhos[i] = novo }
        c.mover(s._p, destino)
    }
}

extension USDPrim.Spec {
    public var name: USDToken { _s._p.name }
    public func rename(to name: USDToken) throws {
        guard _s._p != .absoluteRoot else { throw _USDErro("a pseudo-raiz não tem nome") }
        try _usdRenomear(_s, name, propriedade: false)
    }
    public static func isValidName(_ name: USDToken) -> Bool { USDToken.isValidIdentifier(name.string) }
}

extension USDPrim.Spec {
    internal func _filho(_ p: USDLayer.Path) -> USDPrim.Spec? {
        guard let c = _s._c else { return nil }
        return _usd { c.specs[p]?.tipo == .prim ? USDPrim.Spec(_s: USDLayer.Spec(_camada: c, p)) : nil }
    }

    public var pseudoRoot: USDPrim.Spec? {
        guard let c = _s._c else { return nil }
        return USDPrim.Spec(_s: USDLayer.Spec(_camada: c, .absoluteRoot))
    }
    public var parent: USDPrim.Spec? {
        guard let c = _s._c, let pai = _s._p.parent else { return nil }
        return _usd {
            let t = c.specs[pai]?.tipo
            return t == .prim || t == .pseudoRoot ? USDPrim.Spec(_s: USDLayer.Spec(_camada: c, pai)) : nil
        }
    }
    /// a escrita troca os filhos pela lista dada, na ordem dada (SdfPrimSpec::SetNameChildren): os que saem são
    /// apagados, os de outro dono na mesma camada são movidos para cá
    public var children: [USDPrim.Spec] {
        get { (_s._dados?.filhos ?? []).compactMap { _filho(_s._p.appending(child: $0)) } }
        nonmutating set {
            guard let c = _s._c, c.specs[_s._p] != nil else { return }
            let novos = newValue.filter { $0._s._c === c }
            var nomes = Set<USDToken>()
            for n in novos where !nomes.insert(n._s._p.name).inserted { return }
            _usd {
                for f in children where !novos.contains(where: { $0._s._p == f._s._p }) { removeChild(f) }
            }
            for (k, n) in novos.enumerated() { insertChild(n, at: k) }
        }
    }
    /// põe a spec como filha nesta posição; uma spec de outro dono é movida para cá (SdfPrimSpec::InsertChild)
    public func insertChild(_ child: USDPrim.Spec, at index: Int) {
        _usd {
            guard let c = _s._c, child._s._c === c, c.specs[_s._p] != nil, let ds = c.specs[child._s._p] else { return }
            let nome = child._s._p.name
            if child._s._p.parent != _s._p {
                let destino = _s._p.appending(child: nome)
                guard c.specs[destino] == nil, ds.tipo == .prim else { return }
                if let d = c.dono(child._s._p, .prim) { c.specs[d]?.filhos.removeAll { $0 == nome } }
                c.mover(child._s._p, destino)
            } else {
                c.specs[_s._p]!.filhos.removeAll { $0 == nome }
            }
            let i = max(0, min(index, c.specs[_s._p]!.filhos.count))
            c.specs[_s._p]!.filhos.insert(nome, at: i)
            c.mudou(_s._p)
        }
    }
    public func appendChild(_ child: USDPrim.Spec) { insertChild(child, at: Int.max) }
    public func removeChild(_ child: USDPrim.Spec) {
        _usd {
            guard let c = _s._c, child._s._c === c, child._s._p.parent == _s._p else { return }
            c.remover(child._s._p)
        }
    }
    public var childrenOrder: [USDToken]? {
        get { _s._mosCampo(_USDCampo.primOrder).flatMap { ($0._mosCaixa as? USDArray<USDToken>)?._mosElementos } }
        nonmutating set { _s._gravar(_USDCampo.primOrder, newValue.map { USDValue(_mosCaixa: USDArray(_mosElementos: $0)) }) }
    }
}

extension USDPrim.Spec {
    /// a escrita troca as propriedades pela lista dada (SdfPrimSpec::SetProperties): as que saem são apagadas, as de
    /// outra prim da mesma camada são movidas para cá
    public var properties: [USDPrim.Property.Spec] {
        get {
            guard let c = _s._c else { return [] }
            return (_s._dados?.propriedades ?? []).map { USDPrim.Property.Spec(_s: USDLayer.Spec(_camada: c, _s._p.appending(property: $0))) }
        }
        nonmutating set {
            _usd {
                guard let c = _s._c, c.specs[_s._p] != nil else { return }
                let novos = newValue.filter { $0._s._c === c && c.specs[$0._s._p] != nil }
                var nomes = Set<USDToken>()
                for n in novos where !nomes.insert(n._s._p.name).inserted { return }
                for p in properties where !novos.contains(where: { $0._s._p == p._s._p }) { c.remover(p._s._p) }
                var ordem: [USDToken] = []
                for n in novos {
                    let nome = n._s._p.name
                    if n._s._p.parent != _s._p {
                        let destino = _s._p.appending(property: nome)
                        if let d = n._s._p.parent { c.specs[d]?.propriedades.removeAll { $0 == nome }; c.mudou(d) }
                        c.mover(n._s._p, destino)
                    }
                    ordem.append(nome)
                }
                c.specs[_s._p]!.propriedades = ordem
                c.mudou(_s._p)
            }
        }
    }
    public func removeProperty(_ spec: USDPrim.Property.Spec) {
        _usd {
            guard let c = _s._c, spec._s._c === c, spec._s._p.parent == _s._p else { return }
            c.remover(spec._s._p)
        }
    }
    public var attributes: [USDPrim.Attribute.Spec] {
        properties.compactMap { USDPrim.Attribute.Spec($0._s) }
    }
    public var propertyOrder: [USDToken]? {
        get { _s._mosCampo(_USDCampo.propertyOrder).flatMap { ($0._mosCaixa as? USDArray<USDToken>)?._mosElementos } }
        nonmutating set { _s._gravar(_USDCampo.propertyOrder, newValue.map { USDValue(_mosCaixa: USDArray(_mosElementos: $0)) }) }
    }
}

extension USDPrim.Spec {
    internal func _absoluto(_ p: USDLayer.Path) -> USDLayer.Path { p.isAbsolute ? p : p.absolute(at: _s._p) }
    public func prim(at path: USDLayer.Path) -> USDPrim.Spec? { _s._camada?.prim(at: _absoluto(path)) }
    public func property(at path: USDLayer.Path) -> USDPrim.Property.Spec? { _s._camada?.property(at: _absoluto(path)) }
    public func attribute(at path: USDLayer.Path) -> USDPrim.Attribute.Spec? { _s._camada?.attribute(at: _absoluto(path)) }
    public func spec(at path: USDLayer.Path) -> USDLayer.Spec? { _s._camada?.spec(at: _absoluto(path)) }
}

extension USDPrim.Spec {
    public var typeName: USDToken {
        get { _s._token(_USDCampo.typeName) ?? USDToken() }
        nonmutating set { _s._gravar(_USDCampo.typeName, newValue.isEmpty ? nil : USDValue(newValue)) }
    }
    public var specifier: USDPrim.Specifier {
        get { _s._ler(_USDCampo.specifier, USDPrim.Specifier.self) ?? .over }
        nonmutating set { _s._gravar(_USDCampo.specifier, newValue._set()) }
    }
}

extension USDPrim.Spec {
    public var comment: String? {
        get { _s._texto(_USDCampo.comment) }
        nonmutating set { _s._gravar(_USDCampo.comment, newValue.map { USDValue($0) }) }
    }
    public var documentation: String? {
        get { _s._texto(_USDCampo.documentation) }
        nonmutating set { _s._gravar(_USDCampo.documentation, newValue.map { USDValue($0) }) }
    }
    public var customData: Dictionary<String, USDValue> { _s._dic(_USDCampo.customData) }
    public func setCustomData(_ key: String, to value: USDValue) { _s._dicDefinir(_USDCampo.customData, key, value) }
    public func clearCustomData(_ key: String) { _s._dicDefinir(_USDCampo.customData, key, nil) }
    public var assetInfo: Dictionary<String, USDValue> { _s._dic(_USDCampo.assetInfo) }
    public func setAssetInfo(_ key: String, to value: USDValue) { _s._dicDefinir(_USDCampo.assetInfo, key, value) }
    public func clearAssetInfo(_ key: String) { _s._dicDefinir(_USDCampo.assetInfo, key, nil) }
}

extension USDPrim.Spec {
    public var isActive: Bool? {
        get { _s._ler(_USDCampo.active, Bool.self) }
        nonmutating set { _s._gravar(_USDCampo.active, newValue.map { USDValue($0) }) }
    }
    public var permission: USDLayer.Permission {
        get { _s._ler(_USDCampo.permission, USDLayer.Permission.self) ?? .public }
        nonmutating set { _s._gravar(_USDCampo.permission, newValue == .public ? nil : newValue._set()) }
    }
    public var kind: USDToken? {
        get { _s._token(_USDCampo.kind) }
        nonmutating set { _s._gravar(_USDCampo.kind, newValue.map { USDValue($0) }) }
    }
}

extension USDPrim.Spec {
    public var isInstanceable: Bool? {
        get { _s._ler(_USDCampo.instanceable, Bool.self) }
        nonmutating set { _s._gravar(_USDCampo.instanceable, newValue.map { USDValue($0) }) }
    }
}

extension USDPrim.Spec {
    internal func _lista<E: USDLayer._ListOperationElement & Equatable>(_ n: USDToken, _ t: E.Type) -> [E]? {
        _usdListaOp(_s._mosCampo(n), E.self)?.aplicados
    }
    public var references: [USDPrim.Reference]? { _lista(_USDCampo.references, USDPrim.Reference.self) }
    public func clearReferences() { _s._gravar(_USDCampo.references, nil) }
    public var payloads: [USDPrim.Payload]? { _lista(_USDCampo.payload, USDPrim.Payload.self) }
    public func clearPayloads() { _s._gravar(_USDCampo.payload, nil) }
    public var inherits: [USDLayer.Path]? { _lista(_USDCampo.inheritPaths, USDLayer.Path.self) }
    public func clearInherits() { _s._gravar(_USDCampo.inheritPaths, nil) }
    public var specializes: [USDLayer.Path]? { _lista(_USDCampo.specializes, USDLayer.Path.self) }
    public func clearSpecializes() { _s._gravar(_USDCampo.specializes, nil) }
}

extension USDPrim.Spec {
    /// nomes dos conjuntos de variantes (variantSetNames aplicado, ou os conjuntos declarados)
    public var variantSetNames: [USDToken] {
        if let l = _lista(_USDCampo.variantSetNames, USDToken.self) { return l }
        return _s._mosConjuntos
    }
    public func variantNames(in setName: USDToken) -> [USDToken] {
        USDLayer.Spec(_camada: _s._c, _s._p.appending(variantSet: setName, variant: ""))._mosVariantes
    }
    public func removeVariantSet(_ name: USDToken) {
        _usd {
            guard let c = _s._c else { return }
            c.remover(_s._p.appending(variantSet: name, variant: ""))
            if var l = _usdListaOp(c.specs[_s._p]?.campos[_USDCampo.variantSetNames], USDToken.self) {
                for op in [USDLayer.ListOperationType.explicit, .prepended, .appended] {
                    var itens = l.itens(op); itens.removeAll { $0 == name }
                    try? l.definir(itens, op)
                }
                c.specs[_s._p]?.definir(_USDCampo.variantSetNames, _usdValorListaOp(l))
            }
        }
    }
    /// seleção vazia: bloqueia a variante deste conjunto nas camadas mais fracas
    public func blockVariantSelection(for setName: USDToken) { _s._mosDefinirSelecao(setName, USDToken()) }
    public var variantSelections: [USDToken : USDToken] { _s._mosSelecoes }
    public func variantSelection(for setName: USDToken) -> USDToken? { _s._mosSelecoes[setName] }
    public func setVariantSelection(for setName: USDToken, to variantName: USDToken) { _s._mosDefinirSelecao(setName, variantName) }
    public func clearVariantSelection(for setName: USDToken) { _s._mosDefinirSelecao(setName, nil) }

    public var variantSets: [USDToken : USDPrim.VariantSetSpec] {
        var r: [USDToken: USDPrim.VariantSetSpec] = [:]
        for c in _s._mosConjuntos {
            r[c] = USDPrim.VariantSetSpec(_s: USDLayer.Spec(_camada: _s._c, _s._p.appending(variantSet: c, variant: "")))
        }
        return r
    }
}

extension USDPrim.Spec {
    public var relocates: USDLayer.RelocatesMap? {
        get {
            guard let v = _s._mosCampo(_USDCampo.relocates), let c = v._mosCaixa as? _USDRelocacoes else { return nil }
            var r: USDLayer.RelocatesMap = [:]
            for (a, b) in c.pares { r[a] = b }
            return r
        }
        nonmutating set {
            guard let m = newValue else { _s._gravar(_USDCampo.relocates, nil); return }
            let pares = m.map { ($0.key, $0.value) }.sorted { $0.0._t < $1.0._t }
            _s._gravar(_USDCampo.relocates, USDValue(_mosCaixa: _USDRelocacoes(pares: pares)))
        }
    }
    public func clearRelocates() { _s._gravar(_USDCampo.relocates, nil) }
}

/// valor do campo relocates (lista de pares origem → destino)
internal struct _USDRelocacoes: Equatable, @unchecked Sendable, _USDNomeTipo {
    var pares: [(USDLayer.Path, USDLayer.Path)]
    static var _mosNomeTipo: String { "SdfRelocates" }
    static func == (a: _USDRelocacoes, b: _USDRelocacoes) -> Bool {
        a.pares.count == b.pares.count && zip(a.pares, b.pares).allSatisfy { $0.0 == $1.0 && $0.1 == $1.1 }
    }
}

extension USDPrim.Spec {
    public var symmetryFunction: USDToken? {
        get { _s._token(_USDCampo.symmetryFunction) }
        nonmutating set { _s._gravar(_USDCampo.symmetryFunction, newValue.map { USDValue($0) }) }
    }
    public var symmetricPeer: String? {
        get { _s._texto(_USDCampo.symmetricPeer) }
        nonmutating set { _s._gravar(_USDCampo.symmetricPeer, newValue.map { USDValue($0) }) }
    }
    public var symmetryArguments: Dictionary<String, USDValue> { _s._dic(_USDCampo.symmetryArguments) }
    public func setSymmetryArgument(_ name: String, to value: USDValue) { _s._dicDefinir(_USDCampo.symmetryArguments, name, value) }
    public func clearSymmetryArgument(_ name: String) { _s._dicDefinir(_USDCampo.symmetryArguments, name, nil) }
}

extension USDPrim.Spec {
    public var prefix: String? {
        get { _s._texto(_USDCampo.prefix) }
        nonmutating set { _s._gravar(_USDCampo.prefix, newValue.map { USDValue($0) }) }
    }
    public var suffix: String? {
        get { _s._texto(_USDCampo.suffix) }
        nonmutating set { _s._gravar(_USDCampo.suffix, newValue.map { USDValue($0) }) }
    }
    public var prefixSubstitutions: Dictionary<String, USDValue> {
        get { _s._dic(_USDCampo.prefixSubstitutions) }
        nonmutating set { _s._gravar(_USDCampo.prefixSubstitutions, newValue.isEmpty ? nil : _USDDicionario(newValue).valor) }
    }
    public var suffixSubstitutions: Dictionary<String, USDValue> {
        get { _s._dic(_USDCampo.suffixSubstitutions) }
        nonmutating set { _s._gravar(_USDCampo.suffixSubstitutions, newValue.isEmpty ? nil : _USDDicionario(newValue).valor) }
    }
}

// ---------------------------------------------------------------- variantes (VariantSetSpec e VariantSpec)

extension USDPrim {
    public struct VariantSetSpec {
        internal let _s: USDLayer.Spec
        internal init(_s: USDLayer.Spec) { self._s = _s }
        public init() { _s = USDLayer.Spec() }
        public init?(_ spec: USDLayer.Spec) {
            guard spec._dados?.tipo == .variantSet else { return nil }
            _s = spec
        }
        public init?(owner: USDPrim.Spec, name: USDToken) { self.init(_dono: owner._s, name) }
        public init?(owner: USDPrim.VariantSpec, name: USDToken) { self.init(_dono: owner._s, name) }

        internal init?(_dono: USDLayer.Spec, _ name: USDToken) {
            guard let c = _dono._c, USDToken.isValidIdentifier(name.string) else { return nil }
            let p = _dono._p.appending(variantSet: name, variant: "")
            guard !p._vazio, _usd({ c.criar(p, .variantSet) }) else { return nil }
            _s = USDLayer.Spec(_camada: c, p)
        }
    }

    public struct VariantSpec {
        internal let _s: USDLayer.Spec
        internal init(_s: USDLayer.Spec) { self._s = _s }
        public init() { _s = USDLayer.Spec() }
        public init?(_ spec: USDLayer.Spec) {
            guard spec._dados?.tipo == .variant else { return nil }
            _s = spec
        }
        public init?(owner: USDPrim.VariantSetSpec, name: USDToken) {
            guard let c = owner._s._c, let vs = owner._s._p.variantSelection, !name.isEmpty,
                  let base = owner._s._p.parent else { return nil }
            let p = base.appending(variantSet: USDToken(vs.set), variant: name)
            guard !p._vazio, _usd({ c.criar(p, .variant) }) else { return nil }
            _s = USDLayer.Spec(_camada: c, p)
        }
    }
}

extension USDLayer.Spec {
    public init(_ variantSpec: USDPrim.VariantSpec) { self = variantSpec._s }
    public init(_ variantSetSpec: USDPrim.VariantSetSpec) { self = variantSetSpec._s }
}

extension USDPrim.VariantSpec : Equatable {
    public static func == (lhs: USDPrim.VariantSpec, rhs: USDPrim.VariantSpec) -> Bool { lhs._s == rhs._s }
}

extension USDPrim.VariantSpec : USDLayer.Spec.MetadataCollection {
    public var _spec: USDLayer.Spec { _s }
}

extension USDPrim.VariantSpec : USDLayer.Spec.FieldCollection {
}

extension USDPrim.VariantSpec {
    public var name: USDToken { USDToken(_s._p.variantSelection?.variant ?? "") }
    public var owner: USDPrim.VariantSetSpec? {
        guard let c = _s._c, let d = c.dono(_s._p, .variant) else { return nil }
        return USDPrim.VariantSetSpec(USDLayer.Spec(_camada: c, d))
    }
    /// a variante funciona como uma prim: filhos e propriedades ficam debaixo de /A{set=v}
    public var primSpec: USDPrim.Spec? {
        _s._dados == nil ? nil : USDPrim.Spec(_s: _s)
    }
    public var variantSets: [USDToken : USDPrim.VariantSetSpec] {
        var r: [USDToken: USDPrim.VariantSetSpec] = [:]
        for c in _s._mosConjuntos {
            r[c] = USDPrim.VariantSetSpec(_s: USDLayer.Spec(_camada: _s._c, _s._p.appending(variantSet: c, variant: "")))
        }
        return r
    }
    public func variantNames(_ variantSetName: USDToken) -> [USDToken] {
        USDLayer.Spec(_camada: _s._c, _s._p.appending(variantSet: variantSetName, variant: ""))._mosVariantes
    }
}

extension USDPrim.VariantSetSpec : Equatable {
    public static func == (lhs: USDPrim.VariantSetSpec, rhs: USDPrim.VariantSetSpec) -> Bool { lhs._s == rhs._s }
}

extension USDPrim.VariantSetSpec : USDLayer.Spec.MetadataCollection {
    public var _spec: USDLayer.Spec { _s }
}

extension USDPrim.VariantSetSpec : USDLayer.Spec.FieldCollection {
}

extension USDPrim.VariantSetSpec {
    public var name: USDToken { USDToken(_s._p.variantSelection?.set ?? "") }
    public var owner: USDLayer.Spec? {
        guard let c = _s._c, let d = _s._p.parent, _usd({ c.specs[d] != nil }) else { return nil }
        return USDLayer.Spec(_camada: c, d)
    }
    public var variants: [USDPrim.VariantSpec] {
        guard let base = _s._p.parent, let vs = _s._p.variantSelection else { return [] }
        return _s._mosVariantes.map {
            USDPrim.VariantSpec(_s: USDLayer.Spec(_camada: _s._c, base.appending(variantSet: USDToken(vs.set), variant: $0)))
        }
    }
    public func removeVariant(_ variant: USDPrim.VariantSpec) {
        _usd {
            guard let c = _s._c, variant._s._c === c, c.dono(variant._s._p, .variant) == _s._p else { return }
            c.remover(variant._s._p)
        }
    }
}

// ---------------------------------------------------------------- Property.Spec

extension USDPrim.Property {
    public struct Spec {
        internal let _s: USDLayer.Spec
        internal init(_s: USDLayer.Spec) { self._s = _s }
        public init() { _s = USDLayer.Spec() }
        public init?(_ spec: USDLayer.Spec) {
            let t = spec._dados?.tipo
            guard t == .attribute || t == .relationship else { return nil }
            _s = spec
        }
    }
}

extension USDLayer.Spec {
    public init(_ propertySpec: USDPrim.Property.Spec) { self = propertySpec._s }
}

extension USDPrim.Property.Spec : Equatable {
    public static func == (lhs: USDPrim.Property.Spec, rhs: USDPrim.Property.Spec) -> Bool { lhs._s == rhs._s }
}

extension USDPrim.Property.Spec : USDLayer.Spec.MetadataCollection {
    public var _spec: USDLayer.Spec { _s }
}

extension USDPrim.Property.Spec : USDLayer.Spec.FieldCollection {
}

extension USDLayer.Spec {
    internal var _donoSpec: USDLayer.Spec? {
        guard let c = _c, let d = _p.parent, _usd({ c.specs[d] != nil }) else { return nil }
        return USDLayer.Spec(_camada: c, d)
    }
    internal var _custom: Bool {
        get { _ler(_USDCampo.custom, Bool.self) ?? false }
        nonmutating set { _gravar(_USDCampo.custom, newValue ? USDValue(true) : nil) }
    }
    internal var _permissao: USDLayer.Permission {
        get { _ler(_USDCampo.permission, USDLayer.Permission.self) ?? .public }
        nonmutating set { _gravar(_USDCampo.permission, newValue == .public ? nil : newValue._set()) }
    }
    internal var _documentacao: String? {
        get { _texto(_USDCampo.documentation) }
        nonmutating set { _gravar(_USDCampo.documentation, newValue.map { USDValue($0) }) }
    }
    internal var _comentario: String? {
        get { _texto(_USDCampo.comment) }
        nonmutating set { _gravar(_USDCampo.comment, newValue.map { USDValue($0) }) }
    }
    /// caminhos de uma lista de caminhos (targetPaths/connectionPaths), aplicada
    internal func _caminhos(_ n: USDToken) -> [USDLayer.Path]? { _usdListaOp(_mosCampo(n), USDLayer.Path.self)?.aplicados }
    internal func _editarCaminhos(_ n: USDToken, _ f: (inout _USDListaOp<USDLayer.Path>) -> Void) {
        var l = _usdListaOp(_mosCampo(n), USDLayer.Path.self) ?? _USDListaOp()
        f(&l)
        _gravar(n, l.temChaves ? _usdValorListaOp(l) : nil)
    }
}

extension USDPrim.Property.Spec {
    public var name: USDToken { _s._p.name }
    public func rename(to name: USDToken) throws { try _usdRenomear(_s, name, propriedade: true) }
    public static func isValidName(_ name: USDToken) -> Bool { USDToken.isValidIdentifier(name.string, namespaced: true) }
    public var owner: USDLayer.Spec? { _s._donoSpec }
}

extension USDPrim.Property.Spec {
    public var isCustom: Bool {
        get { _s._custom }
        nonmutating set { _s._custom = newValue }
    }
    public var permission: USDLayer.Permission {
        get { _s._permissao }
        nonmutating set { _s._permissao = newValue }
    }
    public var customData: Dictionary<String, USDValue> { _s._dic(_USDCampo.customData) }
    public func setCustomData(_ key: String, to value: USDValue) { _s._dicDefinir(_USDCampo.customData, key, value) }
    public func clearCustomData(_ key: String) { _s._dicDefinir(_USDCampo.customData, key, nil) }
    public func setAssetInfo(_ key: String, to value: USDValue) { _s._dicDefinir(_USDCampo.assetInfo, key, value) }
    public func clearAssetInfo(_ key: String) { _s._dicDefinir(_USDCampo.assetInfo, key, nil) }
}

extension USDPrim.Property.Spec {
    public var documentation: String? {
        get { _s._documentacao }
        nonmutating set { _s._documentacao = newValue }
    }
    public var comment: String? {
        get { _s._comentario }
        nonmutating set { _s._comentario = newValue }
    }
}

extension USDPrim.Property.Spec {
    public protocol SymmetryCollection {
        var _propertySpec: USDPrim.Property.Spec { get }
    }
}

extension USDPrim.Property.Spec.SymmetryCollection {
    public var symmetricPeer: String? {
        get { _propertySpec._s._texto(_USDCampo.symmetricPeer) }
        nonmutating set { _propertySpec._s._gravar(_USDCampo.symmetricPeer, newValue.map { USDValue($0) }) }
    }
    public var symmetryFunction: USDToken? {
        get { _propertySpec._s._token(_USDCampo.symmetryFunction) }
        nonmutating set { _propertySpec._s._gravar(_USDCampo.symmetryFunction, newValue.map { USDValue($0) }) }
    }
    public var symmetryArguments: Dictionary<String, USDValue> { _propertySpec._s._dic(_USDCampo.symmetryArguments) }
    public func setSymmetryArgument(_ name: String, to value: USDValue) { _propertySpec._s._dicDefinir(_USDCampo.symmetryArguments, name, value) }
    public func clearSymmetryArgument(_ name: String) { _propertySpec._s._dicDefinir(_USDCampo.symmetryArguments, name, nil) }
    public var prefix: String? {
        get { _propertySpec._s._texto(_USDCampo.prefix) }
        nonmutating set { _propertySpec._s._gravar(_USDCampo.prefix, newValue.map { USDValue($0) }) }
    }
    public var suffix: String? {
        get { _propertySpec._s._texto(_USDCampo.suffix) }
        nonmutating set { _propertySpec._s._gravar(_USDCampo.suffix, newValue.map { USDValue($0) }) }
    }
}

extension USDPrim.Property.Spec {
    public protocol ValueCollection {
        var _propertySpec: USDPrim.Property.Spec { get }
    }
}

extension USDPrim.Property.Spec.ValueCollection {
    public var typeName: USDPrim.Attribute.ValueType {
        USDPrim.Attribute.ValueType.type(named: _propertySpec._s._token(_USDCampo.typeName) ?? USDToken())
    }
    public var variability: USDPrim.Property.Variability {
        _propertySpec._s._ler(_USDCampo.variability, USDPrim.Property.Variability.self) ?? .varying
    }
    public var defaultValue: USDValue? {
        get { _propertySpec._s._mosCampo(_USDCampo.defaultValue) }
        nonmutating set { _propertySpec._s._gravar(_USDCampo.defaultValue, newValue) }
    }
}

extension USDPrim.Property.Spec : USDPrim.Property.Spec.SymmetryCollection, USDPrim.Property.Spec.ValueCollection {
    public var _propertySpec: USDPrim.Property.Spec { self }
}

// ---------------------------------------------------------------- Attribute.Spec

/// cria a spec de propriedade e grava os campos obrigatórios
internal func _usdCriarPropriedade(_ c: _USDCamadaDados, _ p: USDLayer.Path, _ tipo: USDLayer.SpecType,
                                   _ typeName: USDPrim.Attribute.ValueType?, _ variabilidade: USDPrim.Property.Variability,
                                   _ custom: Bool) -> Bool {
    _usd {
        guard p.kind == .property, c.specs[p] == nil, c.criar(p, tipo) else { return false }
        if let t = typeName { c.specs[p]!.definir(_USDCampo.typeName, USDValue(USDToken(t._n))) }
        if custom { c.specs[p]!.definir(_USDCampo.custom, USDValue(true)) }
        if variabilidade == .uniform { c.specs[p]!.definir(_USDCampo.variability, variabilidade._set()) }
        return true
    }
}

extension USDPrim.Attribute {
    public struct Spec {
        internal let _s: USDLayer.Spec
        internal init(_s: USDLayer.Spec) { self._s = _s }
        public init() { _s = USDLayer.Spec() }
        public init?(_ spec: USDLayer.Spec) {
            guard spec._dados?.tipo == .attribute else { return nil }
            _s = spec
        }
        public init?(owner: USDPrim.Spec, name: USDToken, typeName: USDPrim.Attribute.ValueType, variability: USDPrim.Property.Variability = .varying, isCustom: Bool = false) {
            guard let c = owner._s._c, typeName._n != "" else { return nil }
            let p = owner._s._p.appending(property: name)
            guard _usdCriarPropriedade(c, p, .attribute, typeName, variability, isCustom) else { return nil }
            _s = USDLayer.Spec(_camada: c, p)
        }
        public init?(layer: USDLayer, attributePath: USDLayer.Path, typeName: USDPrim.Attribute.ValueType, variability: USDPrim.Property.Variability = .varying, isCustom: Bool = false) {
            guard attributePath.isPrimProperty, attributePath.isAbsolute, typeName._n != "" else { return nil }
            guard _usd({ layer._d.garantirPrim(attributePath.primPath) }) else { return nil }
            guard _usdCriarPropriedade(layer._d, attributePath, .attribute, typeName, variability, isCustom) else { return nil }
            _s = USDLayer.Spec(_camada: layer._d, attributePath)
        }
    }
}

extension USDLayer.Spec {
    public init(_ attributeSpec: USDPrim.Attribute.Spec) { self = attributeSpec._s }
}

extension USDPrim.Attribute.Spec : Equatable {
    public static func == (lhs: USDPrim.Attribute.Spec, rhs: USDPrim.Attribute.Spec) -> Bool { lhs._s == rhs._s }
}

extension USDPrim.Attribute.Spec : USDLayer.Spec.MetadataCollection {
    public var _spec: USDLayer.Spec { _s }
}

extension USDPrim.Attribute.Spec : USDLayer.Spec.FieldCollection {
}

extension USDPrim.Attribute.Spec : USDPrim.Property.Spec.SymmetryCollection, USDPrim.Property.Spec.ValueCollection {
    public var _propertySpec: USDPrim.Property.Spec { USDPrim.Property.Spec(_s: _s) }
}

extension USDPrim.Attribute.Spec {
    public var documentation: String? {
        get { _s._documentacao }
        nonmutating set { _s._documentacao = newValue }
    }
    public var comment: String? {
        get { _s._comentario }
        nonmutating set { _s._comentario = newValue }
    }
}

extension USDPrim.Attribute.Spec {
    public var name: USDToken { _s._p.name }
    public func rename(to name: USDToken) throws { try _usdRenomear(_s, name, propriedade: true) }
    public var owner: USDLayer.Spec? { _s._donoSpec }
}

extension USDPrim.Attribute.Spec {
    public var isCustom: Bool {
        get { _s._custom }
        nonmutating set { _s._custom = newValue }
    }
    public var permission: USDLayer.Permission {
        get { _s._permissao }
        nonmutating set { _s._permissao = newValue }
    }
}

extension USDPrim.Attribute.Spec {
    public var customData: Dictionary<String, USDValue> { _s._dic(_USDCampo.customData) }
    public func setCustomData(_ key: String, to value: USDValue) { _s._dicDefinir(_USDCampo.customData, key, value) }
    public func clearCustomData(_ key: String) { _s._dicDefinir(_USDCampo.customData, key, nil) }
    public func setAssetInfo(_ key: String, to value: USDValue) { _s._dicDefinir(_USDCampo.assetInfo, key, value) }
    public func clearAssetInfo(_ key: String) { _s._dicDefinir(_USDCampo.assetInfo, key, nil) }
}

extension USDPrim.Attribute.Spec {
    public var connectionPaths: [USDLayer.Path]? { _s._caminhos(_USDCampo.connectionPaths) }
    public func clearConnectionPaths() { _s._gravar(_USDCampo.connectionPaths, nil) }
    public var colorSpace: USDToken? {
        get { _s._token(_USDCampo.colorSpace) }
        nonmutating set { _s._gravar(_USDCampo.colorSpace, newValue.map { USDValue($0) }) }
    }
}

// ---------------------------------------------------------------- Relationship.Spec

extension USDPrim.Relationship {
    public struct Spec {
        internal let _s: USDLayer.Spec
        internal init(_s: USDLayer.Spec) { self._s = _s }
        public init() { _s = USDLayer.Spec() }
        public init?(_ spec: USDLayer.Spec) {
            guard spec._dados?.tipo == .relationship else { return nil }
            _s = spec
        }
        public init?(owner: USDPrim.Spec, name: USDToken, variability: USDPrim.Property.Variability = .varying, isCustom: Bool = true) {
            guard let c = owner._s._c else { return nil }
            let p = owner._s._p.appending(property: name)
            guard _usdCriarPropriedade(c, p, .relationship, nil, variability, isCustom) else { return nil }
            _s = USDLayer.Spec(_camada: c, p)
        }
        public init?(layer: USDLayer, relationshipPath: USDLayer.Path, variability: USDPrim.Property.Variability = .varying, isCustom: Bool = false) {
            guard relationshipPath.isPrimProperty, relationshipPath.isAbsolute else { return nil }
            guard _usd({ layer._d.garantirPrim(relationshipPath.primPath) }) else { return nil }
            guard _usdCriarPropriedade(layer._d, relationshipPath, .relationship, nil, variability, isCustom) else { return nil }
            _s = USDLayer.Spec(_camada: layer._d, relationshipPath)
        }
    }
}

extension USDLayer.Spec {
    public init(_ relationshipSpec: USDPrim.Relationship.Spec) { self = relationshipSpec._s }
}

extension USDPrim.Relationship.Spec : Equatable {
    public static func == (lhs: USDPrim.Relationship.Spec, rhs: USDPrim.Relationship.Spec) -> Bool { lhs._s == rhs._s }
}

extension USDPrim.Relationship.Spec : USDLayer.Spec.MetadataCollection {
    public var _spec: USDLayer.Spec { _s }
}

extension USDPrim.Relationship.Spec : USDLayer.Spec.FieldCollection {
}

extension USDPrim.Relationship.Spec : USDPrim.Property.Spec.SymmetryCollection {
    public var _propertySpec: USDPrim.Property.Spec { USDPrim.Property.Spec(_s: _s) }
}

extension USDPrim.Relationship.Spec {
    public var documentation: String? {
        get { _s._documentacao }
        nonmutating set { _s._documentacao = newValue }
    }
    public var comment: String? {
        get { _s._comentario }
        nonmutating set { _s._comentario = newValue }
    }
}

extension USDPrim.Relationship.Spec {
    public var name: USDToken { _s._p.name }
    public func rename(to name: USDToken) throws { try _usdRenomear(_s, name, propriedade: true) }
    public var owner: USDLayer.Spec? { _s._donoSpec }
}

extension USDPrim.Relationship.Spec {
    public var isCustom: Bool {
        get { _s._custom }
        nonmutating set { _s._custom = newValue }
    }
    public var permission: USDLayer.Permission {
        get { _s._permissao }
        nonmutating set { _s._permissao = newValue }
    }
}

extension USDPrim.Relationship.Spec {
    public var customData: Dictionary<String, USDValue> { _s._dic(_USDCampo.customData) }
    public func setCustomData(_ key: String, to value: USDValue) { _s._dicDefinir(_USDCampo.customData, key, value) }
    public func clearCustomData(_ key: String) { _s._dicDefinir(_USDCampo.customData, key, nil) }
    public func setAssetInfo(_ key: String, to value: USDValue) { _s._dicDefinir(_USDCampo.assetInfo, key, value) }
    public func clearAssetInfo(_ key: String) { _s._dicDefinir(_USDCampo.assetInfo, key, nil) }
}

extension USDPrim.Relationship.Spec {
    public var targetPaths: [USDLayer.Path]? { _s._caminhos(_USDCampo.targetPaths) }
    public func clearTargetPaths() { _s._gravar(_USDCampo.targetPaths, nil) }
    public func replaceTarget(_ oldPath: USDLayer.Path, with newPath: USDLayer.Path) {
        _s._editarCaminhos(_USDCampo.targetPaths) { l in
            l.explicitos = l.explicitos.map { $0 == oldPath ? newPath : $0 }
            l.prepended = l.prepended.map { $0 == oldPath ? newPath : $0 }
            l.appended = l.appended.map { $0 == oldPath ? newPath : $0 }
            l.deleted = l.deleted.map { $0 == oldPath ? newPath : $0 }
        }
    }
    /// sem preservingOrder o alvo sai das listas; com ele, vai para a lista de apagados (como SdfListEditor::RemoveItemEdits)
    public func removeTarget(_ path: USDLayer.Path, preservingOrder: Bool = false) {
        _s._editarCaminhos(_USDCampo.targetPaths) { l in
            l.explicitos.removeAll { $0 == path }
            l.prepended.removeAll { $0 == path }
            l.appended.removeAll { $0 == path }
            if preservingOrder, !l.explicito, !l.deleted.contains(path) { l.deleted.append(path) }
        }
    }
    public var noLoadHint: Bool {
        get { _s._ler(_USDCampo.noLoadHint, Bool.self) ?? false }
        nonmutating set { _s._gravar(_USDCampo.noLoadHint, newValue ? USDValue(true) : nil) }
    }
}

extension USDPrim.Spec {
    public var relationships: [USDPrim.Relationship.Spec] {
        properties.compactMap { USDPrim.Relationship.Spec($0._s) }
    }
    public func relationship(at path: USDLayer.Path) -> USDPrim.Relationship.Spec? {
        _s._camada?.relationship(at: _absoluto(path))
    }
}

// ---------------------------------------------------------------- ChangeList

extension USDLayer {
    public struct ChangeList {
        internal var _entradas: [(USDLayer.Path, USDLayer.ChangeList.Entry)]
        public var entries: [(USDLayer.Path, USDLayer.ChangeList.Entry)] { _entradas }

        public struct Entry {
            internal var _info: [(USDToken, USDLayer.ChangeList.Entry.InfoChange)]
            internal var _flags: USDLayer.ChangeList.Entry.Flags
            public var infoChanged: [(USDToken, USDLayer.ChangeList.Entry.InfoChange)] { _info }
            public var flags: USDLayer.ChangeList.Entry.Flags { _flags }

            public struct InfoChange {
                internal var _velho: USDValue?
                internal var _novo: USDValue?
                public var oldValue: USDValue? { _velho }
                public var newValue: USDValue? { _novo }
            }

            public struct Flags {
                internal var _b: Set<String> = []
                internal func f(_ n: String) -> Bool { _b.contains(n) }
                public var didChangeIdentifier: Bool { f("didChangeIdentifier") }
                public var didChangeResolvedPath: Bool { f("didChangeResolvedPath") }
                public var didReplaceContent: Bool { f("didReplaceContent") }
                public var didReloadContent: Bool { f("didReloadContent") }
                public var didReorderChildren: Bool { f("didReorderChildren") }
                public var didReorderProperties: Bool { f("didReorderProperties") }
                public var didRename: Bool { f("didRename") }
                public var didChangePrimVariantSets: Bool { f("didChangePrimVariantSets") }
                public var didChangePrimInheritPaths: Bool { f("didChangePrimInheritPaths") }
                public var didChangePrimSpecializes: Bool { f("didChangePrimSpecializes") }
                public var didChangePrimReferences: Bool { f("didChangePrimReferences") }
                public var didChangeAttributeTimeSamples: Bool { f("didChangeAttributeTimeSamples") }
                public var didChangeAttributeConnection: Bool { f("didChangeAttributeConnection") }
                public var didChangeRelationshipTargets: Bool { f("didChangeRelationshipTargets") }
                public var didAddTarget: Bool { f("didAddTarget") }
                public var didRemoveTarget: Bool { f("didRemoveTarget") }
                public var didAddInertPrim: Bool { f("didAddInertPrim") }
                public var didAddNonInertPrim: Bool { f("didAddNonInertPrim") }
                public var didRemoveInertPrim: Bool { f("didRemoveInertPrim") }
                public var didRemoveNonInertPrim: Bool { f("didRemoveNonInertPrim") }
                public var didAddPropertyWithOnlyRequiredFields: Bool { f("didAddPropertyWithOnlyRequiredFields") }
                public var didAddProperty: Bool { f("didAddProperty") }
                public var didRemovePropertyWithOnlyRequiredFields: Bool { f("didRemovePropertyWithOnlyRequiredFields") }
                public var didRemoveProperty: Bool { f("didRemoveProperty") }
            }
        }
    }
}

extension USDLayer.ChangeList : @unchecked Sendable {
}

extension USDLayer.ChangeList.Entry : @unchecked Sendable {
}

extension USDLayer.ChangeList.Entry.InfoChange : @unchecked Sendable {
}

extension USDLayer.ChangeList.Entry.Flags : @unchecked Sendable {
}

extension USDLayer.ChangeList : CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        _entradas.map { "\($0.0): \($0.1.description)" }.joined(separator: "\n")
    }
    public var debugDescription: String { "ChangeList(\(_entradas.count) entradas)\n" + description }
}

extension USDLayer.ChangeList.Entry : CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        let info = _info.map { $0.0.string }
        return "[\(info.joined(separator: ", "))] \(_flags.description)"
    }
    public var debugDescription: String { "Entry(" + description + ")" }
}

extension USDLayer.ChangeList.Entry.Flags : CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _b.sorted().joined(separator: " ") }
    public var debugDescription: String { "Flags(" + description + ")" }
}
