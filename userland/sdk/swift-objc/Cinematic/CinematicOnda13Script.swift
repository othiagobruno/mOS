// mOS — overlay Swift do Cinematic (onda 13): o script cinemático (quadros, decisões de foco, transições, decisões
// do usuário, trilhas adicionadas e a abertura) e as mudanças serializáveis.
//
// O script de base (detecções por quadro e decisões tomadas na gravação) vem da trilha de metadados cinemáticos do
// arquivo. O formato desses metadados por quadro não é público e o mOS não tem decodificador para ele: a abertura
// confere o ativo com CNAssetInfo (um arquivo que não é cinemático dá CNCinematicError.unreadable, como no macOS) e
// depois recusa o cinemático com CNCinematicError.unsupported, o erro do macOS para metadados que ele não lê. As regras de decisão, transição e edição abaixo valem para os dados do script.
//
// Regras: as decisões em vigor são as do usuário mais as de base que nenhuma decisão do usuário encobre (uma decisão
// forte do usuário encobre as de base até a próxima decisão do usuário; uma fraca deixa a próxima de base assumir).
// A transição de foco para uma decisão termina no instante dela e dura até `_cnDuracaoTransicao`, sem começar antes
// da decisão anterior. Durante a transição a disparidade passa da decisão primária para a secundária em curva suave.
import AVFoundation
import CoreMedia
import Foundation

// duração máxima da transição de foco (s)
internal let _cnDuracaoTransicao = 0.5

internal func _cnErro(_ codigo: CNCinematicError.Code) -> CNCinematicError {
    return CNCinematicError(codigo)
}

// ordem de preferência dos tipos num grupo (rosto antes de cabeça, cabeça antes de tronco...)
internal func _cnPrioridade(_ t: CNDetectionType) -> Int {
    switch t {
    case .humanFace: return 0
    case .catHead, .dogHead: return 1
    case .humanHead: return 2
    case .humanTorso: return 3
    case .catBody, .dogBody: return 4
    case .sportsBall: return 5
    default: return 6
    }
}

// a trava do estado editável do script
internal final class _CNTrava {
    private let m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)

    init() {
        pthread_mutex_init(m, nil)
    }

    deinit {
        pthread_mutex_destroy(m)
        m.deallocate()
    }

    func com<R>(_ corpo: () -> R) -> R {
        pthread_mutex_lock(m)
        defer { pthread_mutex_unlock(m) }
        return corpo()
    }
}

// um quadro do script de base
internal struct _CNQuadro {
    var tempo: CMTime
    var deteccoes: [CNDetection]
    var foco: CNDetection
}

@_hasMissingDesignatedInitializers
@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
final public class CNScript: @unchecked Sendable {
    @available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
    public struct Frame: Sendable {
        internal var _tempo: CMTime
        internal var _disparidade: Float
        internal var _foco: CNDetection
        internal var _todas: [CNDetection]

        public var time: CMTime {
            return _tempo
        }

        public var focusDisparity: Float {
            return _disparidade
        }

        public var focusDetection: CNDetection {
            return _foco
        }

        public var allDetections: [CNDetection] {
            return _todas
        }

        public func detection(for detectionID: CNDetectionID) -> CNDetection? {
            return _todas.first { $0._id == detectionID.rawValue }
        }

        public func bestDetection(for detectionGroupID: CNDetectionGroupID) -> CNDetection? {
            return _cnMelhorDoGrupo(_todas, detectionGroupID.rawValue)
        }
    }

    public struct Changes {
        internal var _fNumber: Float
        internal var _decisoes: [CNDecision]
        internal var _trilhas: [CNDetectionTrack]

        internal init(fNumber: Float, decisoes: [CNDecision], trilhas: [CNDetectionTrack]) {
            _fNumber = fNumber
            _decisoes = decisoes
            _trilhas = trilhas
        }

        // lê o que `dataRepresentation` gravou; outro conteúdo dá nil
        public init?(dataRepresentation: Data) {
            guard let r = _CNSerial.ler(dataRepresentation) else {
                return nil
            }
            self = r
        }

        public var dataRepresentation: Data {
            return _CNSerial.gravar(self)
        }

        public var fNumber: Float {
            return _fNumber
        }

        public var userDecisions: [CNDecision] {
            return _decisoes
        }

        public var addedDetectionTracks: [CNDetectionTrack] {
            return _trilhas
        }
    }

    // estado: o script de base fica imutável; as edições ficam à parte e o lock protege as duas leituras
    private let _trava = _CNTrava()
    internal let _intervalo: CMTimeRange
    internal let _quadros: [_CNQuadro]
    internal let _decisoesBase: [CNDecision]
    internal let _decisoesGravacao: [CNDecision]
    internal let _fNumberBase: Float
    internal var _fNumberAtual: Float
    internal var _decisoesUsuario: [CNDecision]
    internal var _trilhasAdicionadas: [CNDetectionTrack]
    internal var _proximoID: Int64

    internal init(intervalo: CMTimeRange, quadros: [_CNQuadro], decisoesBase: [CNDecision],
                  decisoesGravacao: [CNDecision], fNumber: Float) {
        _intervalo = intervalo
        _quadros = quadros.sorted { _cnComparar($0.tempo, $1.tempo) < 0 }
        _decisoesBase = decisoesBase
        _decisoesGravacao = decisoesGravacao
        _fNumberBase = fNumber
        _fNumberAtual = fNumber
        _decisoesUsuario = decisoesGravacao
        _trilhasAdicionadas = []
        var maior: Int64 = 0
        for q in quadros {
            for d in q.deteccoes {
                maior = max(maior, d._id, d._grupo)
            }
        }
        _proximoID = maior + 1
    }

    public init(asset: AVAsset, changes: CNScript.Changes? = nil, progress: Progress? = nil) async throws {
        // um ativo que não é cinemático dá unreadable (medido no macOS 27.2); um cinemático, unsupported: o mOS não
        // decodifica os metadados cinemáticos por quadro
        guard (try? await CNAssetInfo(asset: asset)) != nil else {
            throw _cnErro(.unreadable)
        }
        progress?.totalUnitCount = 1
        throw _cnErro(.unsupported)
    }

    private func _comTrava<R>(_ corpo: () -> R) -> R {
        return _trava.com(corpo)
    }

    // MARK: edição

    final public func reload(changes: CNScript.Changes?) {
        _comTrava {
            _fNumberAtual = changes?._fNumber ?? _fNumberBase
            _decisoesUsuario = changes?._decisoes ?? _decisoesGravacao
            _trilhasAdicionadas = []
            for t in changes?._trilhas ?? [] {
                if t._id < 0 {
                    t._id = _proximoID
                }
                _proximoID = max(_proximoID, t._id + 1)
                _trilhasAdicionadas.append(t)
            }
        }
    }

    final public func changes() -> CNScript.Changes {
        return _comTrava {
            Changes(fNumber: _fNumberAtual, decisoes: _ordenar(_decisoesUsuario), trilhas: _trilhasAdicionadas)
        }
    }

    final public func changes(trimmedBy timeRange: CMTimeRange) -> CNScript.Changes {
        return _comTrava {
            let ds = _ordenar(_decisoesUsuario).filter { _dentro($0._tempo, timeRange) }
            let ts: [CNDetectionTrack] = _trilhasAdicionadas.map { t in
                guard t._discreta else {
                    return t
                }
                let c = CNCustomDetectionTrack(detections: t.detections(in: timeRange), smooth: false)
                c._tipo = t._tipo
                c._id = t._id
                c._grupo = t._grupo
                return c
            }
            return Changes(fNumber: _fNumberAtual, decisoes: ds, trilhas: ts)
        }
    }

    final public var timeRange: CMTimeRange {
        return _intervalo
    }

    final public var fNumber: Float {
        get {
            return _comTrava { _fNumberAtual }
        }
        set {
            _comTrava { _fNumberAtual = newValue }
        }
    }

    final public func addUserDecision(_ decision: CNDecision) -> Bool {
        return _comTrava {
            guard _dentro(decision._tempo, _intervalo), _existe(decision._foco) else {
                return false
            }
            let nova = CNDecision(tempo: decision._tempo, foco: decision._foco, usuario: true, forte: decision._forte)
            _decisoesUsuario.removeAll { _cnComparar($0._tempo, nova._tempo) == 0 }
            _decisoesUsuario.append(nova)
            return true
        }
    }

    final public func removeUserDecision(_ decision: CNDecision) -> Bool {
        return _comTrava {
            guard decision._usuario, let i = _decisoesUsuario.firstIndex(of: decision) else {
                return false
            }
            _decisoesUsuario.remove(at: i)
            return true
        }
    }

    final public func removeAllUserDecisions() {
        _comTrava { _decisoesUsuario.removeAll() }
    }

    final public func addDetectionTrack(_ detectionTrack: CNDetectionTrack) -> CNDetectionID {
        return _comTrava {
            if _trilhasAdicionadas.contains(where: { $0 === detectionTrack }) {
                return detectionTrack.detectionID
            }
            detectionTrack._id = _proximoID
            _proximoID += 1
            _trilhasAdicionadas.append(detectionTrack)
            return detectionTrack.detectionID
        }
    }

    // só as trilhas adicionadas saem; as decisões do usuário que apontavam para ela saem junto
    final public func removeDetectionTrack(_ detectionTrack: CNDetectionTrack) -> Bool {
        return _comTrava {
            guard let i = _trilhasAdicionadas.firstIndex(where: { $0 === detectionTrack }) else {
                return false
            }
            _trilhasAdicionadas.remove(at: i)
            let id = detectionTrack._id
            _decisoesUsuario.removeAll {
                if case let .single(x) = $0._foco {
                    return x.rawValue == id
                }
                return false
            }
            return true
        }
    }

    final public var addedDetectionTracks: [CNDetectionTrack] {
        return _comTrava { _trilhasAdicionadas }
    }

    // MARK: decisões

    final public func userDecisions(in timeRange: CMTimeRange) -> [CNDecision] {
        return _comTrava { _ordenar(_decisoesUsuario).filter { _dentro($0._tempo, timeRange) } }
    }

    final public func baseDecisions(in timeRange: CMTimeRange) -> [CNDecision] {
        return _ordenar(_decisoesBase).filter { _dentro($0._tempo, timeRange) }
    }

    final public func decisions(in timeRange: CMTimeRange) -> [CNDecision] {
        return _comTrava { _emVigor().filter { _dentro($0._tempo, timeRange) } }
    }

    final public func decision(at time: CMTime, tolerance: CMTime) -> CNDecision? {
        return _comTrava {
            var melhor: CNDecision?
            var dist = CMTime()
            for d in _emVigor() {
                let e = _cnDistancia(d._tempo, time)
                if _cnComparar(e, tolerance) <= 0 && (melhor == nil || _cnComparar(e, dist) < 0) {
                    melhor = d
                    dist = e
                }
            }
            return melhor
        }
    }

    final public func decision(after time: CMTime) -> CNDecision? {
        return _comTrava { _emVigor().first { _cnComparar($0._tempo, time) > 0 } }
    }

    final public func decision(before time: CMTime) -> CNDecision? {
        return _comTrava { _emVigor().last { _cnComparar($0._tempo, time) < 0 } }
    }

    final public func primaryDecision(at time: CMTime) -> CNDecision? {
        return _comTrava { _primaria(time, _emVigor()) }
    }

    final public func secondaryDecision(at time: CMTime) -> CNDecision? {
        return _comTrava { _secundaria(time, _emVigor()) }
    }

    final public func timeRangeOfTransition(after decision: CNDecision) -> CMTimeRange {
        return _comTrava {
            let ds = _emVigor()
            guard let i = ds.firstIndex(where: { _cnComparar($0._tempo, decision._tempo) == 0 }), i + 1 < ds.count else {
                return CMTimeRange(start: decision._tempo, duration: .zero)
            }
            return _transicao(ds, i + 1)
        }
    }

    final public func timeRangeOfTransition(before decision: CNDecision) -> CMTimeRange {
        return _comTrava {
            let ds = _emVigor()
            guard let i = ds.firstIndex(where: { _cnComparar($0._tempo, decision._tempo) == 0 }) else {
                return CMTimeRange(start: decision._tempo, duration: .zero)
            }
            return _transicao(ds, i)
        }
    }

    // MARK: trilhas

    final public func detectionTrack(for detectionID: CNDetectionID) -> CNDetectionTrack? {
        return _comTrava { _trilha(id: detectionID.rawValue) }
    }

    final public func detectionTrack(for decision: CNDecision) -> CNDetectionTrack? {
        return _comTrava { _trilha(decision._foco) }
    }

    // MARK: quadros

    final public func frame(at time: CMTime, tolerance: CMTime) -> CNScript.Frame? {
        return _comTrava {
            var melhor: _CNQuadro?
            var dist = CMTime()
            for q in _quadros {
                let e = _cnDistancia(q.tempo, time)
                if _cnComparar(e, tolerance) <= 0 && (melhor == nil || _cnComparar(e, dist) < 0) {
                    melhor = q
                    dist = e
                }
            }
            return melhor.map { _montar($0, _emVigor()) }
        }
    }

    final public func frames(in timeRange: CMTimeRange) -> [CNScript.Frame] {
        return _comTrava {
            let ds = _emVigor()
            return _quadros.filter { _dentro($0.tempo, timeRange) }.map { _montar($0, ds) }
        }
    }

    // MARK: auxiliares (com a trava tomada)

    private func _ordenar(_ ds: [CNDecision]) -> [CNDecision] {
        return ds.sorted { _cnComparar($0._tempo, $1._tempo) < 0 }
    }

    private func _dentro(_ t: CMTime, _ r: CMTimeRange) -> Bool {
        let fim = CMTimeAdd(r.start, r.duration)
        return _cnComparar(t, r.start) >= 0 && _cnComparar(t, fim) <= 0
    }

    private func _existe(_ foco: CNDecision.FocusDetectionID) -> Bool {
        switch foco {
        case let .single(id):
            if _trilhasAdicionadas.contains(where: { $0._id == id.rawValue }) {
                return true
            }
            return _quadros.contains { q in q.deteccoes.contains { $0._id == id.rawValue } }
        case let .group(g):
            return _quadros.contains { q in q.deteccoes.contains { $0._grupo == g.rawValue } }
        }
    }

    // as decisões do usuário e as de base que nenhuma decisão forte do usuário encobre
    private func _emVigor() -> [CNDecision] {
        let usuario = _ordenar(_decisoesUsuario)
        var saida = usuario
        for b in _decisoesBase {
            let anterior = usuario.last { _cnComparar($0._tempo, b._tempo) <= 0 }
            if let a = anterior, a._forte {
                continue
            }
            if usuario.contains(where: { _cnComparar($0._tempo, b._tempo) == 0 }) {
                continue
            }
            saida.append(b)
        }
        return _ordenar(saida)
    }

    private func _primaria(_ t: CMTime, _ ds: [CNDecision]) -> CNDecision? {
        guard _dentro(t, _intervalo), !ds.isEmpty else {
            return nil
        }
        // durante a transição para a próxima, a primária ainda é a que está saindo
        if let i = ds.firstIndex(where: { _cnComparar($0._tempo, t) > 0 }) {
            return i > 0 ? ds[i - 1] : ds[0]
        }
        return ds.last
    }

    private func _secundaria(_ t: CMTime, _ ds: [CNDecision]) -> CNDecision? {
        guard _dentro(t, _intervalo), let i = ds.firstIndex(where: { _cnComparar($0._tempo, t) > 0 }), i > 0 else {
            return nil
        }
        let r = _transicao(ds, i)
        return _dentro(t, r) && _cnComparar(t, CMTimeAdd(r.start, r.duration)) < 0 ? ds[i] : nil
    }

    private func _transicao(_ ds: [CNDecision], _ i: Int) -> CMTimeRange {
        let fim = ds[i]._tempo
        var duracao = CMTime(seconds: _cnDuracaoTransicao, preferredTimescale: max(fim.timescale, 600))
        if i > 0 {
            let folga = CMTimeSubtract(fim, ds[i - 1]._tempo)
            if _cnComparar(folga, duracao) < 0 {
                duracao = folga
            }
        } else {
            let folga = CMTimeSubtract(fim, _intervalo.start)
            if _cnComparar(folga, duracao) < 0 {
                duracao = _cnComparar(folga, .zero) > 0 ? folga : .zero
            }
        }
        return CMTimeRange(start: CMTimeSubtract(fim, duracao), duration: duracao)
    }

    private func _trilha(id: Int64) -> CNDetectionTrack? {
        if let t = _trilhasAdicionadas.first(where: { $0._id == id }) {
            return t
        }
        let ds = _quadros.compactMap { q in q.deteccoes.first { $0._id == id } }
        guard let primeira = ds.first else {
            return nil
        }
        return CNDetectionTrack(tipo: primeira._tipo, id: id, grupo: primeira._grupo, usuario: false, discreta: true,
                                deteccoes: ds, molde: nil)
    }

    private func _trilha(_ foco: CNDecision.FocusDetectionID) -> CNDetectionTrack? {
        switch foco {
        case let .single(id):
            return _trilha(id: id.rawValue)
        case let .group(g):
            let ds = _quadros.compactMap { _cnMelhorDoGrupo($0.deteccoes, g.rawValue) }
            guard let primeira = ds.first else {
                return nil
            }
            return CNDetectionTrack(tipo: primeira._tipo, id: _cnIDInvalido, grupo: g.rawValue, usuario: false,
                                    discreta: true, deteccoes: ds, molde: nil)
        }
    }

    // a detecção que a decisão escolhe no quadro (ou a última conhecida da trilha, quando o alvo sai do quadro)
    private func _alvo(_ d: CNDecision, _ q: _CNQuadro) -> CNDetection? {
        switch d._foco {
        case let .single(id):
            if let x = q.deteccoes.first(where: { $0._id == id.rawValue }) {
                return x
            }
        case let .group(g):
            if let x = _cnMelhorDoGrupo(q.deteccoes, g.rawValue) {
                return x
            }
        }
        guard let t = _trilha(d._foco) else {
            return nil
        }
        return t.detection(atOrBefore: q.tempo) ?? t.detection(nearest: q.tempo)
    }

    private func _montar(_ q: _CNQuadro, _ ds: [CNDecision]) -> CNScript.Frame {
        var foco = q.foco
        var disp = q.foco.focusDisparity
        if let p = _primaria(q.tempo, ds), let dp = _alvo(p, q) {
            foco = dp
            disp = dp.focusDisparity
            if let s = _secundaria(q.tempo, ds), let dsel = _alvo(s, q) {
                let r = _transicao(ds, ds.firstIndex(of: s) ?? 0)
                let total = _cnSegundos(r.duration)
                var u = total > 0 ? Float((_cnSegundos(q.tempo) - _cnSegundos(r.start)) / total) : 1
                u = min(max(u, 0), 1)
                u = u * u * (3 - 2 * u)
                disp = dp.focusDisparity + (dsel.focusDisparity - dp.focusDisparity) * u
                if u >= 0.5 {
                    foco = dsel
                }
            }
        }
        return Frame(_tempo: q.tempo, _disparidade: disp, _foco: foco, _todas: q.deteccoes)
    }
}

internal func _cnMelhorDoGrupo(_ ds: [CNDetection], _ grupo: Int64) -> CNDetection? {
    var melhor: CNDetection?
    for d in ds where d._grupo == grupo {
        guard let m = melhor else {
            melhor = d
            continue
        }
        let pd = _cnPrioridade(d._tipo), pm = _cnPrioridade(m._tipo)
        let ad = d._retangulo.width * d._retangulo.height, am = m._retangulo.width * m._retangulo.height
        if pd < pm || (pd == pm && ad > am) {
            melhor = d
        }
    }
    return melhor
}

// MARK: - serialização das mudanças (formato binário próprio, little-endian, com marca e versão)
//
// "CNSC" + versão u16 + fNumber f32 + n decisões + n trilhas. Decisão: tempo, forte u8, usuário u8, tipo u8 (0 id,
// 1 grupo), id i64. Trilha: tipo de trilha u8 (0 do app, 1 fixa, 2 fixa com detecção), tipo de detecção i64, id i64,
// grupo i64, disparidade fixa f32, detecção original (se houver), n detecções. Tempo: valor i64, escala i32, bandeiras
// u32, época i64. Detecção: tempo, tipo i64, retângulo 4 × f64, disparidade f32, id i64, grupo i64.

internal struct _CNEscritor {
    var bytes: [UInt8] = []

    mutating func u8(_ v: UInt8) { bytes.append(v) }
    mutating func u16(_ v: UInt16) { withUnsafeBytes(of: v.littleEndian) { bytes.append(contentsOf: $0) } }
    mutating func u32(_ v: UInt32) { withUnsafeBytes(of: v.littleEndian) { bytes.append(contentsOf: $0) } }
    mutating func i32(_ v: Int32) { u32(UInt32(bitPattern: v)) }
    mutating func i64(_ v: Int64) { withUnsafeBytes(of: v.littleEndian) { bytes.append(contentsOf: $0) } }
    mutating func f32(_ v: Float) { u32(v.bitPattern) }
    mutating func f64(_ v: Double) { i64(Int64(bitPattern: v.bitPattern)) }

    mutating func tempo(_ t: CMTime) {
        i64(t.value)
        i32(t.timescale)
        u32(t.flags)
        i64(t.epoch)
    }

    mutating func deteccao(_ d: CNDetection) {
        tempo(d._tempo)
        i64(Int64(d._tipo.rawValue))
        f64(Double(d._retangulo.origin.x))
        f64(Double(d._retangulo.origin.y))
        f64(Double(d._retangulo.size.width))
        f64(Double(d._retangulo.size.height))
        f32(d._disparidade)
        i64(d._id)
        i64(d._grupo)
    }
}

internal struct _CNLeitor {
    let bytes: [UInt8]
    var pos = 0
    var ok = true

    init(_ b: [UInt8]) {
        bytes = b
    }

    mutating func pegar(_ n: Int) -> UInt64 {
        guard ok, pos + n <= bytes.count else {
            ok = false
            return 0
        }
        var v: UInt64 = 0
        for i in 0..<n {
            v |= UInt64(bytes[pos + i]) << (8 * UInt64(i))
        }
        pos += n
        return v
    }

    mutating func u8() -> UInt8 { UInt8(truncatingIfNeeded: pegar(1)) }
    mutating func u16() -> UInt16 { UInt16(truncatingIfNeeded: pegar(2)) }
    mutating func u32() -> UInt32 { UInt32(truncatingIfNeeded: pegar(4)) }
    mutating func i32() -> Int32 { Int32(bitPattern: u32()) }
    mutating func i64() -> Int64 { Int64(bitPattern: pegar(8)) }
    mutating func f32() -> Float { Float(bitPattern: u32()) }
    mutating func f64() -> Double { Double(bitPattern: pegar(8)) }

    mutating func tempo() -> CMTime {
        let v = i64(), e = i32(), b = u32(), ep = i64()
        return CMTime(value: v, timescale: e, flags: b, epoch: ep)
    }

    mutating func deteccao() -> CNDetection {
        let t = tempo()
        let tipo = i64()
        let x = f64(), y = f64(), w = f64(), h = f64()
        let disp = f32()
        let id = i64(), grupo = i64()
        return CNDetection(time: t, detectionType: CNDetectionType(rawValue: Int(truncatingIfNeeded: tipo)) ?? .unknown,
                           normalizedRect: CGRect(x: x, y: y, width: w, height: h), focusDisparity: disp,
                           id: id, grupo: grupo)
    }

    // um contador que não cabe no que sobra dos dados é erro (evita reservar memória por um valor corrompido)
    mutating func contagem(_ minimo: Int) -> Int {
        let n = Int(u32())
        if !ok || n * minimo > bytes.count - pos {
            ok = false
            return 0
        }
        return n
    }
}

internal enum _CNSerial {
    static let marca: [UInt8] = [0x43, 0x4e, 0x53, 0x43] // "CNSC"
    static let versao: UInt16 = 1
    static let tamanhoTempo = 24
    static let tamanhoDeteccao = 24 + 8 + 32 + 4 + 16

    static func gravar(_ c: CNScript.Changes) -> Data {
        var e = _CNEscritor()
        e.bytes.append(contentsOf: marca)
        e.u16(versao)
        e.f32(c._fNumber)
        e.u32(UInt32(c._decisoes.count))
        for d in c._decisoes {
            e.tempo(d._tempo)
            e.u8(d._forte ? 1 : 0)
            e.u8(d._usuario ? 1 : 0)
            switch d._foco {
            case let .single(id):
                e.u8(0)
                e.i64(id.rawValue)
            case let .group(g):
                e.u8(1)
                e.i64(g.rawValue)
            }
        }
        e.u32(UInt32(c._trilhas.count))
        for t in c._trilhas {
            if let f = t as? CNFixedDetectionTrack {
                e.u8(f._original == nil ? 1 : 2)
                e.i64(Int64(t._tipo.rawValue))
                e.i64(t._id)
                e.i64(t._grupo)
                e.f32(f._disparidadeFixa)
                if let o = f._original {
                    e.deteccao(o)
                }
            } else {
                e.u8(0)
                e.i64(Int64(t._tipo.rawValue))
                e.i64(t._id)
                e.i64(t._grupo)
                e.f32(0)
                e.u32(UInt32(t._deteccoes.count))
                for d in t._deteccoes {
                    e.deteccao(d)
                }
            }
        }
        return Data(e.bytes)
    }

    static func ler(_ dados: Data) -> CNScript.Changes? {
        var l = _CNLeitor([UInt8](dados))
        guard l.bytes.count >= 6, Array(l.bytes[0..<4]) == marca else {
            return nil
        }
        l.pos = 4
        guard l.u16() == versao else {
            return nil
        }
        let f = l.f32()
        var decisoes: [CNDecision] = []
        let nd = l.contagem(tamanhoTempo + 11)
        for _ in 0..<nd {
            let t = l.tempo()
            let forte = l.u8() != 0
            let usuario = l.u8() != 0
            let tipo = l.u8()
            let v = l.i64()
            guard tipo <= 1 else {
                return nil
            }
            let foco: CNDecision.FocusDetectionID = tipo == 0 ? .single(CNDetectionID(rawValue: v))
                : .group(CNDetectionGroupID(rawValue: v))
            decisoes.append(CNDecision(tempo: t, foco: foco, usuario: usuario, forte: forte))
        }
        var trilhas: [CNDetectionTrack] = []
        let nt = l.contagem(29)
        for _ in 0..<nt {
            let especie = l.u8()
            let tipo = CNDetectionType(rawValue: Int(truncatingIfNeeded: l.i64())) ?? .unknown
            let id = l.i64(), grupo = l.i64()
            let disp = l.f32()
            let trilha: CNDetectionTrack
            switch especie {
            case 0:
                var ds: [CNDetection] = []
                let n = l.contagem(tamanhoDeteccao)
                for _ in 0..<n {
                    ds.append(l.deteccao())
                }
                trilha = CNCustomDetectionTrack(detections: ds, smooth: false)
            case 1:
                trilha = CNFixedDetectionTrack(focusDisparity: disp)
            case 2:
                trilha = CNFixedDetectionTrack(originalDetection: l.deteccao())
            default:
                return nil
            }
            trilha._tipo = tipo
            trilha._id = id
            trilha._grupo = grupo
            trilhas.append(trilha)
        }
        guard l.ok, l.pos == l.bytes.count else {
            return nil
        }
        return CNScript.Changes(fNumber: f, decisoes: decisoes, trilhas: trilhas)
    }
}
