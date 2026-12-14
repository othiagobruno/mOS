// mOS — ImmersiveMediaSupport: a prévia remota (emissor e receptor sobre o Network), o protocolo de mensagens da
// prévia, a validação de .aivu, a conversão para Parametric Immersive e o renderizador de prévia (assinaturas do
// .swiftinterface do SDK).
// O formato de rede é o do mOS (o da Apple não é público): emissor e receptor do mOS conversam entre si; com o
// Reality Composer Pro ou um Vision Pro do outro lado a conexão abre e as mensagens não se entendem.
import Foundation
import CoreMedia
import Metal
import Network
import Spatial
import Observation
import Dispatch
import simd

// ---------------------------------------------------------------- formato das mensagens

/// cabeçalho de 9 bytes: "IMSP", o tipo e o tamanho do corpo (big endian)
internal enum _IMSMensagem: UInt8 {
    case local = 1
    case quadro = 2
    case audio = 3
    case comandos = 4

    static let magia: [UInt8] = Array("IMSP".utf8)
    static let cabecalho = 9

    func embrulhar(_ corpo: Data) -> Data {
        var d = Data(_IMSMensagem.magia)
        d.append(rawValue)
        _imsU32(&d, UInt32(corpo.count))
        d.append(corpo)
        return d
    }
}

internal func _imsU32(_ d: inout Data, _ v: UInt32) {
    d.append(UInt8(v >> 24)); d.append(UInt8((v >> 16) & 0xff)); d.append(UInt8((v >> 8) & 0xff)); d.append(UInt8(v & 0xff))
}
internal func _imsU64(_ d: inout Data, _ v: UInt64) { _imsU32(&d, UInt32(v >> 32)); _imsU32(&d, UInt32(v & 0xffff_ffff)) }

/// leitor sequencial de um corpo de mensagem
internal struct _IMSLeitor {
    let d: [UInt8]
    var p = 0
    init(_ dados: Data) { d = [UInt8](dados) }
    mutating func u8() -> UInt8? { guard p < d.count else { return nil }; p += 1; return d[p - 1] }
    mutating func u32() -> UInt32? {
        guard p + 4 <= d.count else { return nil }
        let v = UInt32(d[p]) << 24 | UInt32(d[p + 1]) << 16 | UInt32(d[p + 2]) << 8 | UInt32(d[p + 3])
        p += 4
        return v
    }
    mutating func u64() -> UInt64? {
        guard let a = u32(), let b = u32() else { return nil }
        return UInt64(a) << 32 | UInt64(b)
    }
    mutating func bytes(_ n: Int) -> ArraySlice<UInt8>? {
        guard n >= 0, p + n <= d.count else { return nil }
        p += n
        return d[(p - n)..<p]
    }
}

internal func _imsLayoutCodigo(_ l: ImmersiveVideoFrame.VideoLayout) -> UInt8 {
    switch l {
    case .sideBySide: return 0
    case .overUnder: return 1
    case .separate: return 2
    case .mono: return 3
    }
}
internal func _imsLayout(_ c: UInt8) -> ImmersiveVideoFrame.VideoLayout {
    switch c {
    case 1: return .overUnder
    case 2: return .separate
    case 3: return .mono
    default: return .sideBySide
    }
}

/// os pixels de um CVPixelBuffer de plano único: largura, altura, formato, bytes por linha e as linhas
internal func _imsSerializar(_ pb: CVPixelBuffer, _ d: inout Data) {
    let w = imsmos_pb_largura(pb), h = imsmos_pb_altura(pb), bpr = imsmos_pb_bytes_linha(pb)
    _imsU32(&d, UInt32(w)); _imsU32(&d, UInt32(h)); _imsU32(&d, imsmos_pb_formato(pb))
    _ = imsmos_pb_trava(pb, 1)
    defer { _ = imsmos_pb_destrava(pb, 1) }
    guard let base = imsmos_pb_base(pb) else { _imsU32(&d, 0); return }
    _imsU32(&d, UInt32(bpr))
    d.append(base.assumingMemoryBound(to: UInt8.self), count: bpr * h)
}

internal func _imsDesserializar(_ r: inout _IMSLeitor) -> CVPixelBuffer? {
    guard let w = r.u32(), let h = r.u32(), let fmt = r.u32(), let bpr = r.u32() else { return nil }
    guard let linhas = r.bytes(Int(bpr) * Int(h)) else { return nil }
    var saida: CVPixelBuffer? = nil
    guard imsmos_pb_cria(nil, Int(w), Int(h), fmt, nil, &saida) == 0, let pb = saida else { return nil }
    _ = imsmos_pb_trava(pb, 0)
    defer { _ = imsmos_pb_destrava(pb, 0) }
    if let base = imsmos_pb_base(pb), bpr > 0 {
        let dst = imsmos_pb_bytes_linha(pb)
        let n = min(dst, Int(bpr))
        linhas.withUnsafeBytes { src in
            for y in 0..<Int(h) {
                memcpy(base + y * dst, src.baseAddress! + y * Int(bpr), n)
            }
        }
    }
    return pb
}

// ---------------------------------------------------------------- protocolo de mensagens da prévia

/// enquadramento do mOS: cada mensagem enviada ganha o cabeçalho de 9 bytes; na entrada, cada mensagem completa é
/// entregue inteira
internal final class _IMSEnquadramento: NWProtocolFramerImplementation {
    static let label = "ImmersiveMediaPreview"
    required init(framer: NWProtocolFramer.Instance) {}
    func start(framer: NWProtocolFramer.Instance) -> NWProtocolFramer.StartResult { .ready }
    func handleInput(framer: NWProtocolFramer.Instance) -> Int {
        while true {
            var corpo = -1
            let ok = framer.parseInput(minimumIncompleteLength: _IMSMensagem.cabecalho, maximumLength: _IMSMensagem.cabecalho) { b, _ in
                guard let b = b, b.count >= _IMSMensagem.cabecalho else { return 0 }
                corpo = Int(b[5]) << 24 | Int(b[6]) << 16 | Int(b[7]) << 8 | Int(b[8])
                return 0
            }
            guard ok, corpo >= 0 else { return _IMSMensagem.cabecalho }
            let msg = NWProtocolFramer.Message(definition: ImmersiveMediaPreviewMessagingProtocol.definition)
            if !framer.deliverInputNoCopy(length: _IMSMensagem.cabecalho + corpo, message: msg, isComplete: true) { return 0 }
        }
    }
    func handleOutput(framer: NWProtocolFramer.Instance, message: NWProtocolFramer.Message, messageLength: Int, isComplete: Bool) {
        try? framer.writeOutputNoCopy(length: messageLength)
    }
    func wakeup(framer: NWProtocolFramer.Instance) {}
    func stop(framer: NWProtocolFramer.Instance) -> Bool { true }
    func cleanup(framer: NWProtocolFramer.Instance) {}
}

@_hasMissingDesignatedInitializers
public class ImmersiveMediaPreviewMessagingProtocol {
    public static let definition = NWProtocolFramer.Definition(implementation: _IMSEnquadramento.self)
}

/// espera a conexão ficar pronta (ou falhar) e devolve o erro da falha
internal func _imsEsperarPronta(_ c: NWConnection, _ fila: DispatchQueue, _ aoMudar: @escaping @Sendable (NWConnection.State) -> Void) async throws {
    final class Uma: @unchecked Sendable {
        let trava = _IMSTrava()
        var feita = false
        func vez() -> Bool { trava.lock(); defer { trava.unlock() }; if feita { return false }; feita = true; return true }
    }
    let uma = Uma()
    try await withCheckedThrowingContinuation { (k: CheckedContinuation<Void, any Error>) in
        c.stateUpdateHandler = { s in
            aoMudar(s)
            switch s {
            case .ready: if uma.vez() { k.resume() }
            case .failed(let e): if uma.vez() { k.resume(throwing: e) }
            case .cancelled: if uma.vez() { k.resume(throwing: _IMSErro("conexão cancelada")) }
            default: break
            }
        }
        c.start(queue: fila)
    }
}

// ---------------------------------------------------------------- receptor

@_hasMissingDesignatedInitializers
public class ImmersiveMediaRemotePreviewReceiver: @unchecked Sendable {
    public enum Status: Sendable {
        case starting
        case started
        case stopped
        case failed
    }

    private let _trava = _IMSTrava()
    private var _quadro: ImmersiveVideoFrame?
    private var _local: VenueDescriptor?
    private var _apresentacao: PresentationDescriptor?
    private var _estado: Status = .stopped
    private var _ouvintes: [UUID: AsyncStream<Status>.Continuation] = [:]
    private var _conexao: NWConnection?
    private var _pendente = Data()
    private let _fila = DispatchQueue(label: "ImmersiveMediaRemotePreviewReceiver")

    public var frame: ImmersiveVideoFrame? { _trava.lock(); defer { _trava.unlock() }; return _quadro }
    public var venueDescriptor: VenueDescriptor? { _trava.lock(); defer { _trava.unlock() }; return _local }
    public var presentationDescriptor: PresentationDescriptor? { _trava.lock(); defer { _trava.unlock() }; return _apresentacao }

    /// cada leitura dá uma sequência nova, que começa pelo estado atual
    public var states: some AsyncSequence<ImmersiveMediaRemotePreviewReceiver.Status, Never> {
        let (fluxo, k) = AsyncStream<Status>.makeStream()
        let id = UUID()
        _trava.lock()
        _ouvintes[id] = k
        let atual = _estado
        _trava.unlock()
        k.yield(atual)
        k.onTermination = { [weak self] _ in
            guard let self = self else { return }
            self._trava.lock(); self._ouvintes[id] = nil; self._trava.unlock()
        }
        return fluxo
    }

    public init() async throws {}

    private func _mudar(_ s: Status) {
        _trava.lock()
        _estado = s
        let ks = Array(_ouvintes.values)
        _trava.unlock()
        for k in ks { k.yield(s) }
    }

    public func start(connection: NWConnection) async throws {
        _trava.lock(); _conexao = connection; _pendente = Data(); _trava.unlock()
        _mudar(.starting)
        do {
            try await _imsEsperarPronta(connection, _fila) { [weak self] s in
                if case .failed = s { self?._mudar(.failed) }
                if case .cancelled = s { self?._mudar(.stopped) }
            }
        } catch {
            _mudar(.failed)
            throw error
        }
        _mudar(.started)
        _receber(connection)
    }

    private func _receber(_ c: NWConnection) {
        c.receive(minimumIncompleteLength: 1, maximumLength: 1 << 20) { [weak self] dados, _, fim, erro in
            guard let self = self else { return }
            if let d = dados, !d.isEmpty { self._consumir(d) }
            if erro != nil { self._mudar(.failed); return }
            if fim { self._mudar(.stopped); return }
            self._receber(c)
        }
    }

    private func _consumir(_ d: Data) {
        _trava.lock()
        _pendente.append(d)
        var msgs: [(_IMSMensagem, Data)] = []
        while _pendente.count >= _IMSMensagem.cabecalho {
            let h = [UInt8](_pendente.prefix(_IMSMensagem.cabecalho))
            guard Array(h[0..<4]) == _IMSMensagem.magia else { _pendente.removeAll(); break }
            let n = Int(h[5]) << 24 | Int(h[6]) << 16 | Int(h[7]) << 8 | Int(h[8])
            guard _pendente.count >= _IMSMensagem.cabecalho + n else { break }
            let corpo = _pendente.subdata(in: (_pendente.startIndex + _IMSMensagem.cabecalho)..<(_pendente.startIndex + _IMSMensagem.cabecalho + n))
            _pendente.removeSubrange(_pendente.startIndex..<(_pendente.startIndex + _IMSMensagem.cabecalho + n))
            if let t = _IMSMensagem(rawValue: h[4]) { msgs.append((t, corpo)) }
        }
        _trava.unlock()
        for (t, corpo) in msgs { _tratar(t, corpo) }
    }

    private func _tratar(_ t: _IMSMensagem, _ corpo: Data) {
        switch t {
        case .local:
            Task { [weak self] in
                guard let v = try? await VenueDescriptor(aimeData: corpo) else { return }
                guard let self = self else { return }
                self._trava.lock(); self._local = v; self._trava.unlock()
            }
        case .comandos:
            if let cmds = try? JSONDecoder().decode([PresentationCommand].self, from: corpo) { _somarComandos(cmds) }
        case .quadro:
            var r = _IMSLeitor(corpo)
            guard let v = r.u64(), let ts = r.u32(), let lay = r.u8(), let n = r.u8() else { return }
            var pbs: [CVPixelBuffer] = []
            for _ in 0..<Int(n) { if let pb = _imsDesserializar(&r) { pbs.append(pb) } }
            let pts = CMTimeMake(Int64(bitPattern: v), Int32(bitPattern: ts))
            let layout = _imsLayout(lay)
            var quadro: ImmersiveVideoFrame? = nil
            if layout == .separate, pbs.count >= 2 {
                quadro = ImmersiveVideoFrame(leftEye: pbs[0], rightEye: pbs[1], presentationTime: pts)
            } else if let p = pbs.first {
                quadro = ImmersiveVideoFrame(pixelBuffer: p, presentationTime: pts, layout: layout)
            }
            if let m = r.u32(), let js = r.bytes(Int(m)), m > 0,
               let cmds = try? JSONDecoder().decode([PresentationCommand].self, from: Data(js)) {
                _somarComandos(cmds)
            }
            if let q = quadro { _trava.lock(); _quadro = q; _trava.unlock() }
        case .audio:
            // o áudio da prévia não tem saída pública no receptor
            break
        }
    }

    private func _somarComandos(_ cmds: [PresentationCommand]) {
        _trava.lock()
        var atual = _apresentacao ?? PresentationDescriptor()
        for c in cmds where !atual.commands.contains(where: { $0.id == c.id }) { atual.commands.append(c) }
        _apresentacao = atual
        _trava.unlock()
    }

    public func stop() {
        _trava.lock(); let c = _conexao; _conexao = nil; _trava.unlock()
        c?.cancel()
        _mudar(.stopped)
    }

    deinit {
        _conexao?.cancel()
        for k in _ouvintes.values { k.finish() }
    }
}

extension ImmersiveMediaRemotePreviewReceiver: Observable {}
extension ImmersiveMediaRemotePreviewReceiver.Status: Equatable {}
extension ImmersiveMediaRemotePreviewReceiver.Status: Hashable {}

// ---------------------------------------------------------------- emissor

@_hasMissingDesignatedInitializers
public class ImmersiveMediaRemotePreviewSender: @unchecked Sendable {
    /// 4320 x 4320 a 90 quadros por segundo, a resolução por olho do Apple Immersive Video
    public var preferredVideoWidth: Int = 4320
    public var preferredVideoHeight: Int = 4320
    public var preferredFrameRate: Int = 90

    private let _trava = _IMSTrava()
    private let _parametros: NWParameters?
    private var _conexoes: [String: NWConnection] = [:]
    private var _prontas: Set<String> = []
    private var _ativo = false
    private let _fila = DispatchQueue(label: "ImmersiveMediaRemotePreviewSender")

    public var connectedReceiverNames: [String] {
        _trava.lock(); defer { _trava.unlock() }
        return _prontas.sorted()
    }
    public var isReadyToSendData: Bool {
        _trava.lock(); defer { _trava.unlock() }
        return _ativo && !_prontas.isEmpty
    }

    public init(networkParameters: NWParameters? = nil) async throws { _parametros = networkParameters }

    public func connectReceiver(name: String, endpoint: NWEndpoint) async throws {
        let c = NWConnection(to: endpoint, using: _parametros ?? .tcp)
        _trava.lock(); _conexoes[name]?.cancel(); _conexoes[name] = c; _trava.unlock()
        try await _imsEsperarPronta(c, _fila) { [weak self] s in
            guard let self = self else { return }
            self._trava.lock()
            switch s {
            case .ready: self._prontas.insert(name)
            case .failed, .cancelled: self._prontas.remove(name)
            default: break
            }
            self._trava.unlock()
        }
    }

    public func disconnectReceiver(name: String) async {
        _trava.lock()
        let c = _conexoes.removeValue(forKey: name)
        _prontas.remove(name)
        _trava.unlock()
        c?.cancel()
    }

    private func _enviar(_ tipo: _IMSMensagem, _ corpo: Data) async throws {
        _trava.lock()
        let ativo = _ativo
        let alvos = _prontas.compactMap { _conexoes[$0] }
        _trava.unlock()
        guard ativo else { throw _IMSErro("o emissor não foi iniciado (start())") }
        guard !alvos.isEmpty else { throw _IMSErro("nenhum receptor conectado") }
        let pacote = tipo.embrulhar(corpo)
        for c in alvos {
            try await withCheckedThrowingContinuation { (k: CheckedContinuation<Void, any Error>) in
                c.send(content: pacote, completion: .contentProcessed { e in
                    if let e = e { k.resume(throwing: e) } else { k.resume() }
                })
            }
        }
    }

    private func _corpoQuadro(_ q: ImmersiveVideoFrame, _ pts: CMTime, _ cmds: [PresentationCommand]) throws -> Data {
        var d = Data()
        _imsU64(&d, UInt64(bitPattern: pts.value)); _imsU32(&d, UInt32(bitPattern: pts.timescale))
        d.append(_imsLayoutCodigo(q.layout)); d.append(UInt8(min(q.pixelBuffers.count, 255)))
        for pb in q.pixelBuffers.prefix(255) { _imsSerializar(pb, &d) }
        let js = cmds.isEmpty ? Data() : try JSONEncoder().encode(cmds)
        _imsU32(&d, UInt32(js.count)); d.append(js)
        return d
    }

    public func send(videoFrame: ImmersiveVideoFrame, presentationTimeStamp: CMTime, frameDuration: CMTime,
                     metadata: [PresentationCommand] = []) async throws {
        try await _enviar(.quadro, try _corpoQuadro(videoFrame, presentationTimeStamp, metadata))
    }

    public func send(videoBuffer: CMSampleBuffer) async throws {
        guard let img = imsmos_sb_imagem(videoBuffer) else { throw _IMSErro("amostra de vídeo sem CVPixelBuffer") }
        let pts = imsmos_sb_pts(videoBuffer)
        try await _enviar(.quadro, try _corpoQuadro(ImmersiveVideoFrame(pixelBuffer: img, presentationTime: pts), pts, []))
    }

    public func send(audioBuffer: CMSampleBuffer) async throws {
        guard let bb = imsmos_sb_dados(audioBuffer) else { throw _IMSErro("amostra de áudio sem dados") }
        let n = imsmos_bb_tamanho(bb)
        var d = Data(count: n)
        let st = d.withUnsafeMutableBytes { imsmos_bb_copia(bb, 0, n, $0.baseAddress!) }
        guard st == 0 else { throw _IMSErro("não deu para copiar o áudio (\(st))") }
        try await _enviar(.audio, d)
    }

    public func sendVenueDescriptor(at url: URL) async throws {
        try await _enviar(.local, try Data(contentsOf: url))
    }

    public func send(venueDescriptor: VenueDescriptor) async throws {
        guard let d = try await venueDescriptor.aimeData else { throw _IMSErro("descritor sem dados") }
        try await _enviar(.local, d)
    }

    public func start() async { _trava.lock(); _ativo = true; _trava.unlock() }

    public func stop() async {
        _trava.lock()
        _ativo = false
        let cs = Array(_conexoes.values)
        _conexoes.removeAll(); _prontas.removeAll()
        _trava.unlock()
        for c in cs { c.cancel() }
    }

    deinit { for c in _conexoes.values { c.cancel() } }
}

extension ImmersiveMediaRemotePreviewSender: Observable {}

// ---------------------------------------------------------------- formato do vídeo (extensões do CMFormatDescription)

internal let _imsTipoVideo: CMMediaType = 0x7669_6465 // 'vide'
internal let _imsChaveProjecao = "ProjectionKind"

/// as descrições de formato das faixas de vídeo do asset (o AVAssetTrack do libSystem só as tem depois de
/// -respondsToSelector:)
internal func _imsFormatosVideo(_ asset: AVURLAsset) -> [CMFormatDescription] {
    var r: [CMFormatDescription] = []
    for t in [AVAssetTrack]._unconditionallyBridgeFromObjectiveC(asset.tracks)
    where t.responds(to: Selector("formatDescriptions")) {
        for f in [AnyObject]._unconditionallyBridgeFromObjectiveC(t.formatDescriptions) {
            let d = unsafeBitCast(f, to: CMFormatDescription.self)
            if CMFormatDescriptionGetMediaType(d) == _imsTipoVideo { r.append(d) }
        }
    }
    return r
}

internal func _imsProjecao(_ d: CMFormatDescription) -> String? {
    guard let ext = CMFormatDescriptionGetExtensions(d) else { return nil }
    let dic = unsafeBitCast(ext, to: NSDictionary.self)
    guard let v = dic.object(forKey: _imsChaveProjecao._bridgeToObjectiveC()) else { return nil }
    guard let s = v as? NSString else { return nil }
    return String._unconditionallyBridgeFromObjectiveC(s)
}

internal func _imsArquivoExiste(_ asset: AVURLAsset) throws {
    let u = asset.url
    guard u.isFileURL, let p = u.path, FileManager.default.fileExists(atPath: String._unconditionallyBridgeFromObjectiveC(p)) else {
        // NSFileReadNoSuchFileError, com a URL em NSURLErrorKey ("NSURL")
        throw NSError(domain: NSCocoaErrorDomain, code: 260, userInfo: ["NSURL": u])
    }
}

// ---------------------------------------------------------------- AIVUValidator

public struct AIVUValidator {
    /// um .aivu válido tem vídeo com a projeção AppleImmersiveVideo; lança se o arquivo não abre
    public static func validate(url: URL) async throws -> Bool {
        let asset = AVURLAsset(url: url._bridgeToObjectiveC(), options: nil)
        try _imsArquivoExiste(asset)
        let fs = _imsFormatosVideo(asset)
        return !fs.isEmpty && fs.allSatisfy { _imsProjecao($0) == "AppleImmersiveVideo" }
    }
}

// ---------------------------------------------------------------- ParametricImmersiveAssetInfo

public class ParametricImmersiveAssetInfo {
    public struct Error: LocalizedError {
        public enum ErrorType: Sendable {
            case isAlreadyConverted
            case unconvertibleAsset
            case unsupportedAsset
        }
        public let errorType: ParametricImmersiveAssetInfo.Error.ErrorType
        public var errorDescription: String? {
            switch errorType {
            case .isAlreadyConverted: return "The asset is already Parametric Immersive."
            case .unconvertibleAsset: return "The asset cannot be converted to Parametric Immersive."
            case .unsupportedAsset: return "The asset is not supported."
            }
        }
    }

    private let _conversivel: Bool
    private let _formato: CMFormatDescription?
    private let _resultado: Result<CMFormatDescription, ParametricImmersiveAssetInfo.Error>?

    public var isAssetConvertible: Bool { _conversivel }
    public var requiredFormatDescription: CMFormatDescription? { _formato }
    public var conversionResult: Result<CMFormatDescription, ParametricImmersiveAssetInfo.Error>? { _resultado }

    /// convertível é o vídeo de projeção equirretangular (180° ou 360°); a descrição exigida é a mesma do vídeo com
    /// ProjectionKind = ParametricImmersive
    public init(asset: AVURLAsset, computeFormatDescription: Bool = true) async throws {
        try _imsArquivoExiste(asset)
        let fs = _imsFormatosVideo(asset)
        var erro: ParametricImmersiveAssetInfo.Error.ErrorType? = nil
        if fs.isEmpty { erro = .unsupportedAsset }
        else if fs.contains(where: { _imsProjecao($0) == "ParametricImmersive" }) { erro = .isAlreadyConverted }
        else if !fs.contains(where: { ["Equirectangular", "HalfEquirectangular"].contains(_imsProjecao($0) ?? "") }) {
            erro = .unconvertibleAsset
        }
        _conversivel = erro == nil
        var formato: CMFormatDescription? = nil
        if erro == nil, computeFormatDescription, let f = fs.first {
            let dim = CMVideoFormatDescriptionGetDimensions(f)
            let ext = NSMutableDictionary()
            if let e = CMFormatDescriptionGetExtensions(f) {
                let orig = unsafeBitCast(e, to: NSDictionary.self)
                for k in [AnyObject]._unconditionallyBridgeFromObjectiveC(orig.allKeys) {
                    if let ks = k as? NSString, let v = orig.object(forKey: ks) { ext.setObject(v, forKey: ks) }
                }
            }
            ext.setObject("ParametricImmersive"._bridgeToObjectiveC(), forKey: _imsChaveProjecao._bridgeToObjectiveC())
            var out: CMFormatDescription? = nil
            if CMVideoFormatDescriptionCreate(nil, CMFormatDescriptionGetMediaSubType(f), dim.width, dim.height,
                                              unsafeBitCast(ext, to: CFDictionary.self), &out) == 0 {
                formato = out
            }
        }
        _formato = formato
        if !computeFormatDescription { _resultado = nil }
        else if let e = erro { _resultado = .failure(Error(errorType: e)) }
        else if let f = formato { _resultado = .success(f) }
        else { _resultado = .failure(Error(errorType: .unconvertibleAsset)) }
    }

    public class func isParametricImmersive(asset: AVURLAsset) async -> Bool {
        let fs = _imsFormatosVideo(asset)
        return !fs.isEmpty && fs.contains { _imsProjecao($0) == "ParametricImmersive" }
    }
}

extension ParametricImmersiveAssetInfo.Error.ErrorType: Equatable {}
extension ParametricImmersiveAssetInfo.Error.ErrorType: Hashable {}

// ---------------------------------------------------------------- renderizador de prévia

/// a prévia é desenhada na CPU: cada pixel da textura de saída vira um raio (campo de visão e rotação da cabeça),
/// que cai na meia-esfera equirretangular do olho no quadro; o esmaecimento de cor e o espelhamento do plano vêm do
/// leitor dos comandos. Sem GPU no caminho, não há command buffer.
@MainActor public class ImmersivePreviewRenderer {
    private var _local: VenueDescriptor?
    private let _dispositivo: (any MTLDevice)?
    private let _formatoCor: MTLPixelFormat

    @MainActor public var venueDescriptor: VenueDescriptor? {
        get { _local }
        set { _local = newValue }
    }
    @MainActor public var commandBuffer: (any MTLCommandBuffer)? { nil }

    public enum Eye {
        case left
        case right
    }

    @MainActor public init(device: (any MTLDevice)? = nil, venueDescriptor: VenueDescriptor? = nil,
                           depthPixelFormat: MTLPixelFormat? = nil, colorPixelFormat: MTLPixelFormat? = nil) {
        _dispositivo = device ?? MTLCreateSystemDefaultDevice()
        _local = venueDescriptor
        _formatoCor = colorPixelFormat ?? .bgra8Unorm
    }

    @MainActor public func process(_ frame: ImmersiveVideoFrame, for eye: ImmersivePreviewRenderer.Eye = .left,
                                   rotation: Rotation3D = .identity, fieldOfView: Float = 90,
                                   presentationDescriptor: PresentationDescriptor, renderTexture: any MTLTexture) async {
        let leitor = PresentationDescriptorReader(presentationDescriptor: presentationDescriptor)
        leitor.processPresentationCommands(for: frame.presentationTime)
        let w = renderTexture.width, h = renderTexture.height
        guard w > 0, h > 0, renderTexture.pixelFormat == .bgra8Unorm || renderTexture.pixelFormat == .rgba8Unorm else { return }
        let bgra = renderTexture.pixelFormat == .bgra8Unorm
        // o olho: o buffer e a metade dele
        let pb: CVPixelBuffer
        var ox = 0.0, oy = 0.0, sx = 1.0, sy = 1.0
        switch frame.layout {
        case .separate:
            pb = frame.pixelBuffers[eye == .left ? 0 : min(1, frame.pixelBuffers.count - 1)]
        case .sideBySide:
            pb = frame.pixelBuffers[0]; sx = 0.5; ox = eye == .left ? 0 : 0.5
        case .overUnder:
            pb = frame.pixelBuffers[0]; sy = 0.5; oy = eye == .left ? 0 : 0.5
        case .mono:
            pb = frame.pixelBuffers[0]
        }
        let pw = imsmos_pb_largura(pb), ph = imsmos_pb_altura(pb), pbpr = imsmos_pb_bytes_linha(pb)
        _ = imsmos_pb_trava(pb, 1)
        defer { _ = imsmos_pb_destrava(pb, 1) }
        guard let base = imsmos_pb_base(pb)?.assumingMemoryBound(to: UInt8.self), pw > 0, ph > 0 else { return }
        let q = rotation.vector // (x, y, z, w)
        let qv = SIMD3<Double>(q.x, q.y, q.z), qw = q.w
        let tanMeio = tan(Double(max(1, min(179, fieldOfView))) * .pi / 360)
        let aspecto = Double(w) / Double(h)
        let flop = leitor.isShotFlopped, flip = leitor.isShotFlipped
        let cor = leitor.colorFade, opCor = leitor.colorFadeOpacity
        var saida = [UInt8](repeating: 0, count: w * h * 4)
        for y in 0..<h {
            for x in 0..<w {
                var nx = ((Double(x) + 0.5) / Double(w) * 2 - 1) * tanMeio * aspecto
                var ny = (1 - (Double(y) + 0.5) / Double(h) * 2) * tanMeio
                if flop { nx = -nx }
                if flip { ny = -ny }
                var d = simd_normalize(SIMD3<Double>(nx, ny, -1))
                // rotação pelo quatérnio: d + 2w(q×d) + 2q×(q×d)
                let t = 2 * simd_cross(qv, d)
                d = d + qw * t + simd_cross(qv, t)
                let lon = atan2(d.x, -d.z), lat = asin(max(-1, min(1, d.y)))
                // meia-esfera à frente: longitude e latitude de -90° a 90°
                let i = (y * w + x) * 4
                var r: Double = 0, g: Double = 0, b: Double = 0
                if abs(lon) <= .pi / 2 {
                    let u = (lon / .pi + 0.5) * sx + ox, v = (0.5 - lat / .pi) * sy + oy
                    let px = min(pw - 1, max(0, Int(u * Double(pw)))), py = min(ph - 1, max(0, Int(v * Double(ph))))
                    let p = base + py * pbpr + px * 4
                    b = Double(p[0]); g = Double(p[1]); r = Double(p[2])
                }
                let o = Double(opCor)
                r = r * (1 - o) + Double(cor.x) * 255 * o
                g = g * (1 - o) + Double(cor.y) * 255 * o
                b = b * (1 - o) + Double(cor.z) * 255 * o
                saida[i] = UInt8(max(0, min(255, bgra ? b : r)))
                saida[i + 1] = UInt8(max(0, min(255, g)))
                saida[i + 2] = UInt8(max(0, min(255, bgra ? r : b)))
                saida[i + 3] = 255
            }
        }
        let regiao = MTLRegion(origin: MTLOrigin(x: 0, y: 0, z: 0), size: MTLSize(width: w, height: h, depth: 1))
        saida.withUnsafeBytes { renderTexture.replace(regiao, mipmapLevel: 0, withBytes: $0.baseAddress!, bytesPerRow: w * 4) }
    }
}

extension ImmersivePreviewRenderer: Sendable {}
