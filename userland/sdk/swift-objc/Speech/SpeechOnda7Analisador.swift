// mOS — Speech: SpeechAnalyzer, AnalyzerInput, AnalysisContext, AssetInventory, AssetInstallationRequest,
// AnalyzerInputConverter e os provedores de entrada (arquivo, AVAsset, captura). Sem os modelos de fala no mOS: o
// inventário responde .unsupported e não reserva língua nenhuma, a análise lança SFSpeechError.Code.noModel e termina
// os resultados dos módulos com o mesmo erro. A conversão de áudio (AnalyzerInputConverter) funciona de verdade, sobre
// o AVAudioConverter do libSystem (userland/libsystem/avfaudio.c).

import Foundation
import Darwin
import CoreMedia

/// trava simples (pthread): o NSLock não está no módulo clang Foundation do mOS
final class TravaFala: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>
    init() { m = .allocate(capacity: 1); pthread_mutex_init(m, nil) }
    deinit { pthread_mutex_destroy(m); m.deallocate() }
    func com<R>(_ corpo: () throws -> R) rethrows -> R {
        pthread_mutex_lock(m)
        defer { pthread_mutex_unlock(m) }
        return try corpo()
    }
}

// MARK: - AnalyzerInput

public struct AnalyzerInput: @unchecked Sendable {
    let pcm: AVAudioPCMBuffer

    public init(buffer: AVAudioPCMBuffer) {
        self.init(buffer: buffer, bufferStartTime: nil)
    }

    public init(buffer: AVAudioPCMBuffer, bufferStartTime: CMTime?) {
        pcm = buffer
        self.bufferStartTime = bufferStartTime
        bufferFormat = buffer.format
        let taxa = buffer.format.sampleRate
        if taxa > 0 {
            bufferDuration = CMTime(value: CMTimeValue(buffer.frameLength), timescale: CMTimeScale(taxa.rounded()))
        } else {
            bufferDuration = .invalid
        }
    }

    public var buffer: AVAudioPCMBuffer { pcm }
    public let bufferStartTime: CMTime?
    public let bufferDuration: CMTime
    public let bufferFormat: AVAudioFormat
}

// MARK: - AssetInventory

public final class AssetInventory {
    init() {}

    /// Sem recursos de fala instaláveis, nenhuma língua pode ser reservada.
    public static var maximumReservedLocales: Int { 0 }

    public static var reservedLocales: [Locale] {
        get async { [] }
    }

    @discardableResult
    public static func reserve(locale: Locale) async throws -> Bool {
        throw SFSpeechError(.cannotAllocateUnsupportedLocale)
    }

    /// Nenhuma língua reservada: nada a liberar.
    @discardableResult
    public static func release(reservedLocale: Locale) async -> Bool { false }

    public enum Status: Comparable {
        case unsupported
        case downloading
        case supported
        case installed
    }

    public static func status(forModules modules: [any SpeechModule]) async -> AssetInventory.Status {
        .unsupported
    }

    /// Os módulos dependem de recursos que não existem para este sistema: não há instalação possível.
    public static func assetInstallationRequest(supporting modules: [any SpeechModule]) async throws -> AssetInstallationRequest? {
        if modules.isEmpty { return nil }
        throw SFSpeechError(.cannotAllocateUnsupportedLocale)
    }
}

extension AssetInventory.Status: Hashable {}

// No SDK a classe também adota o protocolo ObjC NSProgressReporting, que o módulo clang Foundation do mOS não declara;
// a propriedade progress (o que o protocolo pede) está aqui.
@objc
public final class AssetInstallationRequest: NSObject, @unchecked Sendable {
    let progresso: Progress

    init(progresso: Progress) {
        self.progresso = progresso
        super.init()
    }

    @objc public final var progress: Progress { progresso }

    public final func downloadAndInstall() async throws {
        throw SFSpeechError(.cannotAllocateUnsupportedLocale)
    }
}

// MARK: - SpeechModels

public enum SpeechModels {
    /// Sem modelos carregados não há retenção a encerrar.
    public static func endRetention() async {}
}

// MARK: - AnalysisContext

public final class AnalysisContext: @unchecked Sendable {
    let trava = TravaFala()
    var _textos: [ContextualStringsTag: [String]] = [:]
    var _dados: [UserDataTag: any Sendable] = [:]

    public init() {}

    public final var contextualStrings: [AnalysisContext.ContextualStringsTag: [String]] {
        get { trava.com { _textos } }
        set { trava.com { _textos = newValue } }
    }

    public final var userData: [AnalysisContext.UserDataTag: any Sendable] {
        get { trava.com { _dados } }
        set { trava.com { _dados = newValue } }
    }

    public struct ContextualStringsTag: RawRepresentable, Sendable, Equatable, Hashable {
        public typealias RawValue = String

        public init(_ rawValue: AnalysisContext.ContextualStringsTag.RawValue) { self.rawValue = rawValue }
        public init(rawValue: AnalysisContext.ContextualStringsTag.RawValue) { self.rawValue = rawValue }

        public let rawValue: AnalysisContext.ContextualStringsTag.RawValue

        public static let general = ContextualStringsTag("general")
    }

    public struct UserDataTag: RawRepresentable, Sendable, Equatable, Hashable {
        public typealias RawValue = String

        public init(_ rawValue: AnalysisContext.UserDataTag.RawValue) { self.rawValue = rawValue }
        public init(rawValue: AnalysisContext.UserDataTag.RawValue) { self.rawValue = rawValue }

        public let rawValue: AnalysisContext.UserDataTag.RawValue
    }
}

// MARK: - SpeechAnalyzer

public typealias ManipuladorFaixaVolatil = (_ range: CMTimeRange, _ changedStart: Bool, _ changedEnd: Bool) -> Void

public final actor SpeechAnalyzer: Sendable {
    var modulos: [any SpeechModule]
    let opcoes: Options?
    var contexto: AnalysisContext
    var faixaVolatil: CMTimeRange?
    var manipulador: ManipuladorFaixaVolatil?
    var terminou = false

    init(modulos: [any SpeechModule], opcoes: Options?, contexto: AnalysisContext, manipulador: ManipuladorFaixaVolatil?) {
        self.modulos = modulos
        self.opcoes = opcoes
        self.contexto = contexto
        self.manipulador = manipulador
    }

    public init(modules: [any SpeechModule], options: SpeechAnalyzer.Options? = nil) {
        self.init(modulos: modules, opcoes: options, contexto: AnalysisContext(), manipulador: nil)
    }

    /// Com a sequência de entrada a análise começa sozinha; sem o modelo ela falha de cara, e os resultados de cada
    /// módulo terminam com SFSpeechError.Code.noModel.
    public init<InputSequence>(inputSequence: InputSequence, modules: [any SpeechModule],
                                           options: SpeechAnalyzer.Options? = nil, analysisContext: AnalysisContext = .init(),
                                           volatileRangeChangedHandler: sending ManipuladorFaixaVolatil? = nil)
        where InputSequence: Sendable, InputSequence: AsyncSequence, InputSequence.Element == AnalyzerInput {
        self.init(modulos: modules, opcoes: options, contexto: analysisContext, manipulador: volatileRangeChangedHandler)
        SpeechAnalyzer.encerrar(modules, erroSemModelo())
    }

    static func encerrar(_ modulos: [any SpeechModule], _ erro: (any Error)?) {
        for m in modulos { (m as? ModuloComCanal)?.encerrarResultados(erro) }
    }

    func falhar() -> SFSpeechError {
        let e = erroSemModelo()
        if !terminou {
            terminou = true
            SpeechAnalyzer.encerrar(modulos, e)
        }
        return e
    }

    func terminar() {
        if !terminou {
            terminou = true
            SpeechAnalyzer.encerrar(modulos, nil)
        }
    }

    public final func prepareToAnalyze(in audioFormat: AVAudioFormat?) async throws {
        throw erroSemModelo()
    }

    public final func prepareToAnalyze(in audioFormat: AVAudioFormat?,
                                       withProgressReadyHandler progressReadyHandler: sending ((Progress) -> Void)?) async throws {
        throw erroSemModelo()
    }

    public final var modules: [any SpeechModule] { modulos }

    public final func setModules(_ newModules: [any SpeechModule]) async throws {
        modulos = newModules
    }

    public final func start<InputSequence>(inputSequence: InputSequence) async throws
        where InputSequence: Sendable, InputSequence: AsyncSequence, InputSequence.Element == AnalyzerInput {
        throw falhar()
    }

    public final func analyzeSequence<InputSequence>(_ inputSequence: InputSequence) async throws -> CMTime?
        where InputSequence: Sendable, InputSequence: AsyncSequence, InputSequence.Element == AnalyzerInput {
        throw falhar()
    }

    /// Nenhum áudio foi analisado: não há resultado pendente a finalizar.
    public final func finalize(through: CMTime?) async throws {}

    public final func finalizeAndFinishThroughEndOfInput() async throws { terminar() }

    public final func finalizeAndFinish(through: CMTime) async throws { terminar() }

    public final func finish(after: CMTime) async throws { terminar() }

    /// Nenhum áudio pendente: não há análise a cancelar.
    public final func cancelAnalysis(before: CMTime) {}

    public final func cancelAndFinishNow() async { terminar() }

    public final var volatileRange: CMTimeRange? { faixaVolatil }

    public final func setVolatileRangeChangedHandler(_ handler: sending ManipuladorFaixaVolatil?) {
        manipulador = handler
    }

    public final var context: AnalysisContext {
        get async { contexto }
    }

    public final func setContext(_ newContext: AnalysisContext) async throws {
        contexto = newContext
    }

    /// Nenhum módulo tem formato compatível sem os modelos.
    public static func bestAvailableAudioFormat(compatibleWith modules: [any SpeechModule]) async -> AVAudioFormat? {
        await bestAvailableAudioFormat(compatibleWith: modules, considering: nil)
    }

    public static func bestAvailableAudioFormat(compatibleWith modules: [any SpeechModule],
                                                considering naturalFormat: AVAudioFormat?) async -> AVAudioFormat? {
        var comum: [AVAudioFormat]?
        for m in modules {
            let f = await m.availableCompatibleAudioFormats
            comum = comum.map { atual in atual.filter { a in f.contains { $0.isEqual(a) } } } ?? f
        }
        guard let lista = comum, !lista.isEmpty else { return nil }
        if let n = naturalFormat, let igual = lista.first(where: { $0.sampleRate == n.sampleRate }) { return igual }
        return lista.first
    }
}

extension SpeechAnalyzer {
    public init(inputAudioFile: AVAudioFile, modules: [any SpeechModule], options: SpeechAnalyzer.Options? = nil,
                            analysisContext: AnalysisContext = .init(), finishAfterFile: Bool = false,
                            volatileRangeChangedHandler: sending ManipuladorFaixaVolatil? = nil) async throws {
        self.init(modulos: modules, opcoes: options, contexto: analysisContext, manipulador: volatileRangeChangedHandler)
        SpeechAnalyzer.encerrar(modules, erroSemModelo())
        throw erroSemModelo()
    }

    public final func start(inputAudioFile audioFile: AVAudioFile, finishAfterFile: Bool = false) async throws {
        throw falhar()
    }

    public final func analyzeSequence(from audioFile: AVAudioFile) async throws -> CMTime? {
        throw falhar()
    }
}

extension SpeechAnalyzer {
    public struct Options: Sendable, Equatable {
        public let priority: TaskPriority
        public let modelRetention: SpeechAnalyzer.Options.ModelRetention
        public let ignoresResourceLimits: Bool

        public enum ModelRetention: CaseIterable, Sendable, Equatable, Hashable {
            case whileInUse
            case lingering
            case processLifetime
        }

        public init(priority: TaskPriority, modelRetention: SpeechAnalyzer.Options.ModelRetention) {
            self.init(priority: priority, modelRetention: modelRetention, ignoresResourceLimits: false)
        }

        public init(priority: TaskPriority, modelRetention: SpeechAnalyzer.Options.ModelRetention, ignoresResourceLimits: Bool) {
            self.priority = priority
            self.modelRetention = modelRetention
            self.ignoresResourceLimits = ignoresResourceLimits
        }
    }
}

// MARK: - AnalyzerInputConverter

public final class AnalyzerInputConverter {
    let formato: AVAudioFormat
    let configurar: ((AVAudioConverter) -> Void)?
    var conversor: AVAudioConverter?
    var instante: AVAudioFramePosition?

    /// O conversor acompanha os módulos: sem formato compatível (sem modelos), não há para onde converter.
    public static func converter(compatibleWith modules: [any SpeechModule]) async throws -> AnalyzerInputConverter {
        guard let f = await SpeechAnalyzer.bestAvailableAudioFormat(compatibleWith: modules) else {
            throw SFSpeechError(.incompatibleAudioFormats)
        }
        return AnalyzerInputConverter(analyzerFormat: f)
    }

    public init(analyzerFormat: AVAudioFormat, configurationHandler: ((AVAudioConverter) -> Void)? = nil) {
        formato = analyzerFormat
        configurar = configurationHandler
    }

    func tempo(_ quadro: AVAudioFramePosition?) -> CMTime? {
        guard let q = quadro, formato.sampleRate > 0 else { return nil }
        return CMTime(value: CMTimeValue(q), timescale: CMTimeScale(formato.sampleRate.rounded()))
    }

    func entrada(_ b: AVAudioPCMBuffer) -> AnalyzerInput {
        let r = AnalyzerInput(buffer: b, bufferStartTime: tempo(instante))
        if let i = instante { instante = i + AVAudioFramePosition(b.frameLength) }
        return r
    }

    public final func convert(_ buffer: AVAudioBuffer, at audioTime: AVAudioTime?) throws -> [AnalyzerInput] {
        guard let pcm = buffer as? AVAudioPCMBuffer else { throw SFSpeechError(.unexpectedAudioFormat) }
        if let t = audioTime, t.isSampleTimeValid, t.sampleRate > 0 {
            instante = AVAudioFramePosition((Double(t.sampleTime) * formato.sampleRate / t.sampleRate).rounded())
        }
        if pcm.format.isEqual(formato) { return [entrada(pcm)] }
        if conversor == nil || !(conversor!.inputFormat.isEqual(pcm.format)) {
            guard let c = AVAudioConverter(from: pcm.format, to: formato) else { throw SFSpeechError(.incompatibleAudioFormats) }
            configurar?(c)
            conversor = c
        }
        return try passar(pcm, fim: false)
    }

    public final func flush() throws -> [AnalyzerInput] {
        guard conversor != nil else { return [] }
        let r = try passar(nil, fim: true)
        conversor?.reset()
        return r
    }

    func passar(_ pcm: AVAudioPCMBuffer?, fim: Bool) throws -> [AnalyzerInput] {
        guard let c = conversor else { return [] }
        let taxa = pcm.map { formato.sampleRate / $0.format.sampleRate } ?? 1
        let quadros = AVAudioFrameCount((Double(pcm?.frameLength ?? 4096) * taxa).rounded(.up)) + 64
        var saidas: [AnalyzerInput] = []
        var pendente = pcm
        while true {
            guard let saida = AVAudioPCMBuffer(pcmFormat: formato, frameCapacity: quadros) else {
                throw SFSpeechError(.insufficientResources)
            }
            var erro: NSError?
            let status = c.convert(to: saida, error: &erro) { _, estado in
                if let b = pendente {
                    pendente = nil
                    estado.pointee = .haveData
                    return b
                }
                estado.pointee = fim ? .endOfStream : .noDataNow
                return nil
            }
            if status == .error { throw erro ?? SFSpeechError(.unexpectedAudioFormat) }
            if saida.frameLength > 0 { saidas.append(entrada(saida)) }
            if status != .haveData || saida.frameLength == 0 { break }
        }
        return saidas
    }
}

// MARK: - provedores de entrada

/// Lê as faixas de áudio de um AVAsset para o analisador. O formato vem dos módulos; sem modelos não há formato
/// compatível, e as fábricas lançam o erro do macOS para esse caso.
public final class AssetInputSequenceProvider {
    let canal = CanalDeResultados<AnalyzerInput>()

    public static func provider(from asset: AVAsset, compatibleWith modules: [any SpeechModule],
                                priority: TaskPriority? = nil) async throws -> AssetInputSequenceProvider {
        throw SFSpeechError(.incompatibleAudioFormats)
    }

    public static func provider(from asset: AVAsset, track: AVAssetTrack, compatibleWith modules: [any SpeechModule],
                                priority: TaskPriority? = nil) async throws -> AssetInputSequenceProvider {
        throw SFSpeechError(.incompatibleAudioFormats)
    }

    /// O libSystem não tem leitor de amostras de AVAsset (AVAssetReader): o fluxo termina com audioReadFailed.
    public init(asset: AVAsset, track: AVAssetTrack, analyzerFormat: AVAudioFormat, priority: TaskPriority? = nil) {
        canal.encerrar(SFSpeechError(.audioReadFailed))
    }

    public final var analyzerInputs: some Sendable & AsyncSequence<AnalyzerInput, any Error> { canal.fluxo }
}

public final class CaptureInputSequenceProvider {
    let sessao: AVCaptureSession
    let saida: AVCaptureAudioDataOutput
    let canal = CanalDeResultados<AnalyzerInput>()

    public static func providerWithSession(from captureDevice: AVCaptureDevice, compatibleWith modules: [any SpeechModule],
                                           priority: TaskPriority? = nil) async throws -> CaptureInputSequenceProvider {
        throw SFSpeechError(.incompatibleAudioFormats)
    }

    public static func provider(from captureDevice: AVCaptureDevice, in session: AVCaptureSession,
                                compatibleWith modules: [any SpeechModule],
                                priority: TaskPriority? = nil) async throws -> CaptureInputSequenceProvider {
        throw SFSpeechError(.incompatibleAudioFormats)
    }

    /// Cria a saída de áudio da sessão. A entrega das amostras ao analisador não existe no mOS: o fluxo termina com
    /// cannotConfigureAudioSystem.
    public init(session: AVCaptureSession, analyzerFormat: AVAudioFormat, priority: TaskPriority?) throws {
        sessao = session
        saida = AVCaptureAudioDataOutput()
        canal.encerrar(SFSpeechError(.cannotConfigureAudioSystem))
    }

    public final var captureSession: AVCaptureSession { sessao }

    public final var captureAudioDataOutput: AVCaptureAudioDataOutput { saida }

    public final var analyzerInputs: some Sendable & AsyncSequence<AnalyzerInput, any Error> { canal.fluxo }
}
