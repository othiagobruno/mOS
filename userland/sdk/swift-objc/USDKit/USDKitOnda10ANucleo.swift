// mOS — overlay Swift do USDKit, núcleo (g01): as declarações dos tipos centrais USDLayer, USDLayer.Path,
// USDLayer.Spec, USDLayer.TimeCode, USDStage, USDStage.Object, USDStage.TimeCode, USDStage.EditTarget, USDPrim,
// USDPrim.Attribute (e ValueType), USDPrim.Property e USDPrim.Relationship, com o armazenamento em memória por baixo.
// Uma camada (USDLayer) é um mapa caminho → spec (tipo, campos, amostras de tempo e as listas de filhos); o palco
// (USDStage) compõe a pilha de camadas (sessão, raiz e sub-camadas), variantes, referências, payloads e heranças.
// Leitura e escrita do formato texto .usda ficam em USDKitOnda10AUSDA.swift (implementação própria, sem OpenUSD).
// USDValue, USDValueProtocol, USDArray, USDToken, os tipos Vec/Quat/Matrix e USDTransformOperation são do outro
// arquivo do overlay (USDKitOnda10B*.swift); este lado implementa os ganchos internos _mos* que eles chamam.
import Foundation
import System

// ---------------------------------------------------------------- trava global dos dados USD

/// uma trava recursiva para todas as camadas e palcos: as operações compõem várias camadas de uma vez
internal final class _USDTravaRecursiva: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>
    init() {
        m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
        var a = pthread_mutexattr_t()
        pthread_mutexattr_init(&a)
        pthread_mutexattr_settype(&a, Int32(PTHREAD_MUTEX_RECURSIVE))
        pthread_mutex_init(m, &a)
        pthread_mutexattr_destroy(&a)
    }
    func lock() { pthread_mutex_lock(m) }
    func unlock() { pthread_mutex_unlock(m) }
}

internal let _usdTrava = _USDTravaRecursiva()

@inline(__always) internal func _usd<R>(_ corpo: () throws -> R) rethrows -> R {
    _usdTrava.lock(); defer { _usdTrava.unlock() }
    return try corpo()
}

// ---------------------------------------------------------------- caminhos de arquivo (POSIX)

internal enum _USDArq {
    static func ultimo(_ s: String) -> String {
        var t = s
        while t.count > 1, t.hasSuffix("/") { t.removeLast() }
        if let i = t.lastIndex(of: "/"), t != "/" { return String(t[t.index(after: i)...]) }
        return t
    }
    static func dir(_ s: String) -> String {
        guard let i = s.lastIndex(of: "/") else { return "" }
        return i == s.startIndex ? "/" : String(s[..<i])
    }
    static func ext(_ s: String) -> String {
        let u = ultimo(s)
        guard let i = u.lastIndex(of: "."), i != u.startIndex else { return "" }
        return String(u[u.index(after: i)...]).lowercased()
    }
    static func semExt(_ s: String) -> String {
        guard let i = s.lastIndex(of: "."), i != s.startIndex, !s[i...].contains("/") else { return s }
        return String(s[..<i])
    }
    static func juntar(_ a: String, _ b: String) -> String {
        if a.isEmpty { return b }
        return a.hasSuffix("/") ? a + b : a + "/" + b
    }
    /// tira ".", ".." e barras repetidas
    static func padronizar(_ s: String) -> String {
        let abs = s.hasPrefix("/")
        var r: [Substring] = []
        for c in s.split(separator: "/", omittingEmptySubsequences: true) {
            if c == "." { continue }
            if c == "..", let u = r.last, u != ".." { r.removeLast(); continue }
            if c == "..", abs { continue }
            r.append(c)
        }
        let t = r.joined(separator: "/")
        return abs ? "/" + t : (t.isEmpty ? "." : t)
    }
}

// ---------------------------------------------------------------- dados de uma camada

/// conteúdo de uma spec dentro de uma camada (o equivalente ao SdfAbstractData por caminho)
internal struct _USDSpecDados {
    var tipo: USDLayer.SpecType
    /// campos na ordem em que foram escritos (a ordem vale para a exportação .usda)
    var ordem: [USDToken] = []
    var campos: [USDToken: USDValue] = [:]
    /// amostras de tempo (campo timeSamples do Sdf)
    var amostras: [Double: USDValue] = [:]
    /// filhos de prim (prim, pseudo-raiz e variante)
    var filhos: [USDToken] = []
    /// propriedades (prim e variante)
    var propriedades: [USDToken] = []
    /// conjuntos de variantes declarados nesta prim/variante
    var conjuntos: [USDToken] = []
    /// variantes de um conjunto (spec variantSet)
    var variantes: [USDToken] = []
    /// seleções de variante (campo variantSelection; "" = bloqueada)
    var selecoes: [USDToken: USDToken] = [:]

    init(tipo: USDLayer.SpecType) { self.tipo = tipo }

    mutating func definir(_ nome: USDToken, _ v: USDValue?) {
        if let v {
            if campos[nome] == nil { ordem.append(nome) }
            campos[nome] = v
        } else if campos.removeValue(forKey: nome) != nil {
            ordem.removeAll { $0 == nome }
        }
    }
}

internal final class _USDCamadaDados: @unchecked Sendable {
    var identificador: String
    var nomeExibicao: String
    var anonima: Bool
    /// caminho do arquivo no disco (nil para camada anônima)
    var arquivo: String?
    var specs: [USDLayer.Path: _USDSpecDados]
    var suja = false
    var muda = false
    /// observadores de mudanças (palcos que usam esta camada)
    var aoMudar: [ObjectIdentifier: (USDLayer.Path) -> Void] = [:]

    init(identificador: String, nomeExibicao: String, anonima: Bool, arquivo: String?) {
        self.identificador = identificador
        self.nomeExibicao = nomeExibicao
        self.anonima = anonima
        self.arquivo = arquivo
        self.specs = [USDLayer.Path._raizAbsoluta: _USDSpecDados(tipo: .pseudoRoot)]
    }

    func mudou(_ p: USDLayer.Path) {
        suja = true
        for f in aoMudar.values { f(p) }
    }

    nonisolated(unsafe) static var registro: [String: _USDFraca] = [:]
    nonisolated(unsafe) static var contadorAnonimas = 0
}

internal final class _USDFraca { weak var c: _USDCamadaDados?; init(_ c: _USDCamadaDados) { self.c = c } }

// ---------------------------------------------------------------- tipos centrais

public struct USDLayer {
    internal let _d: _USDCamadaDados

    internal init(_dados: _USDCamadaDados) { _d = _dados }

    /// camada anônima nova (identificador "anon:<n>:<nome>", como o Sdf)
    public init(displayName: String? = nil) throws {
        let d: _USDCamadaDados = _usd {
            _USDCamadaDados.contadorAnonimas += 1
            let nome = displayName ?? ""
            let id = "anon:\(String(_USDCamadaDados.contadorAnonimas, radix: 16)):\(nome)"
            let d = _USDCamadaDados(identificador: id, nomeExibicao: nome, anonima: true, arquivo: nil)
            _USDCamadaDados.registro[id] = _USDFraca(d)
            return d
        }
        _d = d
    }
}

extension USDLayer {
    public struct Path : Sendable {
        /// texto normalizado do caminho ("" = vazio, "/" = raiz absoluta, "." = raiz relativa)
        internal let _t: String
        internal init(_texto: String) { _t = _texto }

        public init() { _t = "" }
        public init(_ path: String) { _t = USDLayer.Path._normalizar(path) ?? "" }
        public init?(validating path: String) {
            guard let t = USDLayer.Path._normalizar(path) else { return nil }
            _t = t
        }

        internal static let _raizAbsoluta = USDLayer.Path(_texto: "/")
        public static let empty: USDLayer.Path = USDLayer.Path(_texto: "")
        public static let absoluteRoot: USDLayer.Path = USDLayer.Path(_texto: "/")
    }
}

extension USDLayer {
    public struct Spec {
        internal let _c: _USDCamadaDados?
        internal let _p: USDLayer.Path
        internal init(_camada: _USDCamadaDados?, _ p: USDLayer.Path) { _c = _camada; _p = p }
        public init() { _c = nil; _p = .empty }
    }
}

extension USDLayer {
    public struct TimeCode : Sendable {
        internal let _v: Double
        public init(_ time: Double) { _v = time }
        /// SdfTimeCode() vale 0
        public static let `default`: USDLayer.TimeCode = USDLayer.TimeCode(0.0)
        public var value: Double { _v }
    }
}

/// dados de um palco
internal final class _USDPalcoDados: @unchecked Sendable {
    var raiz: USDLayer
    var sessao: USDLayer
    var alvo: USDStage.EditTarget
    var carga: USDStage.InitialLoadRule
    var mudas: Set<String> = []
    /// observadores de ObjectsDidChange: (palco, caminhos ressincronizados, caminhos só alterados)
    var observadores: [Int: (USDStage, [USDLayer.Path], [USDLayer.Path]) -> Void] = [:]
    var proximoObservador = 0
    /// índices de composição por caminho de prim (limpos a cada mudança numa camada usada)
    var cache: [USDLayer.Path: [_USDNo]] = [:]
    /// camadas em que o palco já se registrou para ouvir mudanças
    var ouvindo: Set<ObjectIdentifier> = []
    /// camadas abertas por referência/payload/sub-camada (identificador → camada), para mantê-las vivas
    var abertas: [String: USDLayer] = [:]
    /// payloads descarregados (caminhos de prim)
    var descarregados: Set<USDLayer.Path> = []

    init(raiz: USDLayer, sessao: USDLayer, carga: USDStage.InitialLoadRule) {
        self.raiz = raiz
        self.sessao = sessao
        self.alvo = USDStage.EditTarget(_camada: raiz)
        self.carga = carga
    }
}

public struct USDStage {
    internal let _d: _USDPalcoDados
    internal init(_dados: _USDPalcoDados) { _d = _dados; _ligarObservacao() }

    public init(displayName: String? = nil, loadingPayloads: USDStage.InitialLoadRule = .all) {
        let raiz = (try? USDLayer(displayName: displayName ?? "tmp.usda"))!
        let sessao = (try? USDLayer(displayName: "session.usda"))!
        self.init(_dados: _USDPalcoDados(raiz: raiz, sessao: sessao, carga: loadingPayloads))
    }

    public struct EditTarget {
        internal let _camada: USDLayer?
        /// mapeamento do namespace do palco para o da camada (variantes: /A → /A{set=v})
        internal let _de: USDLayer.Path
        internal let _para: USDLayer.Path
        internal init(_camada: USDLayer?, de: USDLayer.Path = .absoluteRoot, para: USDLayer.Path = .absoluteRoot) {
            self._camada = _camada; _de = de; _para = para
        }
        public var layer: USDLayer? { _camada }
    }

    public struct TimeCode : Comparable, Hashable, Sendable, ExpressibleByFloatLiteral {
        /// nil = tempo padrão (UsdTimeCode::Default)
        internal let _v: Double?
        internal let _pre: Bool
        internal init(_valor: Double?, pre: Bool) { _v = _valor; _pre = pre }

        public init(_ instant: Double) { _v = instant; _pre = false }
        public init(_ timeCode: USDLayer.TimeCode) { _v = timeCode.value; _pre = false }
        public init(preTime instant: Double) { _v = instant; _pre = true }
        public init(preTime timeCode: USDLayer.TimeCode) { _v = timeCode.value; _pre = true }
        public init(floatLiteral value: Double) { _v = value; _pre = false }

        public static var `default`: USDStage.TimeCode { USDStage.TimeCode(_valor: nil, pre: false) }
        /// UsdTimeCode::EarliestTime = -DBL_MAX
        public static var earliest: USDStage.TimeCode { USDStage.TimeCode(_valor: -Double.greatestFiniteMagnitude, pre: false) }
        public var value: Double? { _v }
        public var isPreTime: Bool { _pre }

        /// UsdTimeCode::SafeStep: o menor passo que ainda separa amostras perto de maxValue sob compressão
        public static func safeStep(maxValue: Double = 1e6, maxCompression: Double = 10.0) -> Double {
            Double.ulpOfOne * maxValue * maxCompression * 2.0
        }

        public static func == (lhs: USDStage.TimeCode, rhs: USDStage.TimeCode) -> Bool {
            lhs._v == rhs._v && lhs._pre == rhs._pre
        }
        /// o tempo padrão vem antes de qualquer tempo numérico; o pré-tempo vem logo antes do mesmo instante
        public static func < (lhs: USDStage.TimeCode, rhs: USDStage.TimeCode) -> Bool {
            switch (lhs._v, rhs._v) {
            case (nil, nil): return false
            case (nil, _): return true
            case (_, nil): return false
            case let (a?, b?):
                if a != b { return a < b }
                return lhs._pre && !rhs._pre
            }
        }
        public func hash(into hasher: inout Hasher) { hasher.combine(_v); hasher.combine(_pre) }
        public typealias FloatLiteralType = Double
    }

    public struct Object {
        internal let _d: _USDPalcoDados?
        internal let _p: USDLayer.Path
        internal init(_palco: _USDPalcoDados?, _ p: USDLayer.Path) { _d = _palco; _p = p }
        public init() { _d = nil; _p = .empty }
    }
}

public struct USDPrim {
    internal let _d: _USDPalcoDados?
    internal let _p: USDLayer.Path
    internal init(_palco: _USDPalcoDados?, _ p: USDLayer.Path) { _d = _palco; _p = p }
    public init() { _d = nil; _p = .empty }
}

extension USDPrim {
    public struct Attribute {
        internal let _d: _USDPalcoDados?
        internal let _p: USDLayer.Path
        internal init(_palco: _USDPalcoDados?, _ p: USDLayer.Path) { _d = _palco; _p = p }
        public init() { _d = nil; _p = .empty }
    }

    public struct Property {
        internal let _d: _USDPalcoDados?
        internal let _p: USDLayer.Path
        internal init(_palco: _USDPalcoDados?, _ p: USDLayer.Path) { _d = _palco; _p = p }
        public init() { _d = nil; _p = .empty }
    }

    public struct Relationship {
        internal let _d: _USDPalcoDados?
        internal let _p: USDLayer.Path
        internal init(_palco: _USDPalcoDados?, _ p: USDLayer.Path) { _d = _palco; _p = p }
        public init() { _d = nil; _p = .empty }
    }
}

extension USDPrim.Attribute {
    /// nome de tipo Sdf ("float3", "point3f[]", "token"); "" = inválido
    public struct ValueType {
        internal let _n: String
        internal init(_nome: String) { _n = _nome }
    }
}

// ---------------------------------------------------------------- nome de tipo dos valores deste lado

/// os tipos de valor declarados no núcleo (Path, TimeCode, AssetPath, ListOperation, Reference...) dizem o nome que o
/// USDValue.typeName mostra; o lado B consulta este protocolo para caixas que não são dele
internal protocol _USDNomeTipo {
    static var _mosNomeTipo: String { get }
}

/// erro das operações do USDKit (o framework do macOS lança um erro do Tf com a mensagem do diagnóstico)
internal struct _USDErro: Error, CustomStringConvertible, LocalizedError {
    let mensagem: String
    init(_ m: String) { mensagem = m }
    var description: String { mensagem }
    var errorDescription: String? { mensagem }
}

// ---------------------------------------------------------------- ganchos internos usados pelo lado B

extension USDPrim.Attribute {
    /// valor resolvido do atributo no tempo (amostras com interpolação, depois o default), pela pilha composta
    internal func _mosValor(at time: USDStage.TimeCode) -> USDValue? {
        _usd { _resolverValor(time) }
    }
    /// escreve no alvo de edição; cria a spec do atributo (e as overs das prims) se preciso
    internal func _mosDefinir(_ v: USDValue, at time: USDStage.TimeCode) -> Bool {
        _usd { _gravarValor(v, time) }
    }
}

extension USDLayer {
    internal func _mosCampo(path: USDLayer.Path, nome: USDToken) -> USDValue? {
        _usd { _d.specs[path]?.campos[nome] }
    }
    internal func _mosDefinirCampo(path: USDLayer.Path, nome: USDToken, _ v: USDValue) {
        _usd {
            guard _d.specs[path] != nil else { return }
            _d.specs[path]!.definir(nome, v)
            _d.mudou(path)
        }
    }
    /// cria (ou devolve) a spec do tipo pedido no caminho, ligando-a à lista de filhos do dono
    internal func _mosCriarSpec(at path: USDLayer.Path, tipo: USDLayer.SpecType) -> USDLayer.Spec? {
        _usd { _criarSpec(path, tipo) ? USDLayer.Spec(_camada: _d, path) : nil }
    }
    /// remove a spec e tudo abaixo dela
    internal func _mosRemoverSpec(at path: USDLayer.Path) {
        _usd { _removerSpec(path) }
    }
}

extension USDLayer.Spec {
    internal func _mosCampo(_ nome: USDToken) -> USDValue? {
        _usd { _c?.specs[_p]?.campos[nome] }
    }
    @discardableResult
    internal func _mosDefinirCampo(_ nome: USDToken, _ v: USDValue?) -> Bool {
        _usd {
            guard let c = _c, c.specs[_p] != nil else { return false }
            c.specs[_p]!.definir(nome, v)
            c.mudou(_p)
            return true
        }
    }
    /// filhos de prim, conjuntos de variantes e variantes guardados na spec
    internal var _mosFilhos: [USDToken] { _usd { _c?.specs[_p]?.filhos ?? [] } }
    internal var _mosConjuntos: [USDToken] { _usd { _c?.specs[_p]?.conjuntos ?? [] } }
    internal var _mosVariantes: [USDToken] { _usd { _c?.specs[_p]?.variantes ?? [] } }
    /// seleções de variante da prim (conjunto → variante; "" = seleção bloqueada)
    internal var _mosSelecoes: [USDToken: USDToken] { _usd { _c?.specs[_p]?.selecoes ?? [:] } }
    internal func _mosDefinirSelecao(_ conjunto: USDToken, _ v: USDToken?) {
        _usd {
            guard let c = _c, c.specs[_p] != nil else { return }
            c.specs[_p]!.selecoes[conjunto] = v
            c.mudou(_p)
        }
    }
}

extension USDStage.Object {
    internal func _mosMetadado(_ chave: USDToken, keyPath: USDToken?) -> USDValue? {
        _usd { _metadadoResolvido(chave, keyPath) }
    }
    internal func _mosDefinirMetadado(_ chave: USDToken, keyPath: USDToken?, _ v: USDValue) -> Bool {
        _usd { _gravarMetadado(chave, keyPath, v) }
    }
}

extension USDStage {
    internal func _mosMetadado(_ chave: USDToken, keyPath: USDToken?) -> USDValue? {
        USDStage.Object(_palco: _d, .absoluteRoot)._mosMetadado(chave, keyPath: keyPath)
    }
    internal func _mosDefinirMetadado(_ chave: USDToken, keyPath: USDToken?, _ v: USDValue) -> Bool {
        USDStage.Object(_palco: _d, .absoluteRoot)._mosDefinirMetadado(chave, keyPath: keyPath, v)
    }
    /// troca o alvo de edição durante o corpo (VariantSet.withEditTarget)
    internal func _mosComAlvo<R>(_ alvo: USDStage.EditTarget, _ corpo: (USDStage.EditTarget) throws -> R) rethrows -> R {
        let antigo = _usd { _d.alvo }
        _usd { _d.alvo = alvo }
        defer { _usd { _d.alvo = antigo } }
        return try corpo(alvo)
    }
}
