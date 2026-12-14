// mOS — onda 11: as APIs async do overlay AVFoundation da Apple, sobre os métodos com completion handler do libSystem:
// AVAssetImageGenerator (image(at:), images(for:)), AVAssetExportSession (export(to:as:), states(updateInterval:),
// configureForResumableExport()), AVAssetReader/AVAssetWriter.start(), AVMutableComposition.insertTimeRange async,
// AVPlayerItem (init com chaves carregadas, seek(to: Date)) e AVAsset.loadChapterMetadataGroups.
import Foundation
import AVFoundation.Onda11
import CoreMedia
import CoreGraphics
import _Concurrency

internal func _avmosErro(_ codigo: Int, _ e: NSError? = nil) -> Error {
    if let e = e { return e }
    return NSError(domain: "AVFoundationErrorDomain"._bridgeToObjectiveC(), code: codigo, userInfo: nil)
}

// ---------------------------------------------------------------- AVAssetImageGenerator

extension AVAssetImageGenerator {
    public func image(at time: CMTime) async throws -> (image: CGImage, actualTime: CMTime) {
        try await withCheckedThrowingContinuation { (c: CheckedContinuation<(image: CGImage, actualTime: CMTime), Error>) in
            generateCGImageAsynchronously(for: time) { img, real, erro in
                if let img = img { c.resume(returning: (image: img, actualTime: real)) }
                else { c.resume(throwing: _avmosErro(-11832, erro)) }   // AVErrorNoImageAtTime
            }
        }
    }

    public func images(for times: [CMTime]) -> Images {
        Images(gerador: self, tempos: times)
    }

    public struct Images: AsyncSequence, AsyncIteratorProtocol {
        @frozen public enum Element: Sendable {
            case success(requestedTime: CMTime, image: CGImage, actualTime: CMTime)
            case failure(requestedTime: CMTime, error: any Error)
        }

        public typealias AsyncIterator = Images

        internal final class _Fila: @unchecked Sendable {
            var iterador: AsyncStream<Element>.Iterator
            init(_ s: AsyncStream<Element>) { iterador = s.makeAsyncIterator() }
        }

        internal let _fila: _Fila

        internal init(gerador: AVAssetImageGenerator, tempos: [CMTime]) {
            var cont: AsyncStream<Element>.Continuation! = nil
            let fluxo = AsyncStream<Element> { cont = $0 }
            _fila = _Fila(fluxo)
            let c = cont!
            guard !tempos.isEmpty else { c.finish(); return }
            // o handler vem um pedido de cada vez (no macOS e no libSystem), então o contador não disputa
            final class Conta: @unchecked Sendable { var faltam: Int; init(_ n: Int) { faltam = n } }
            let conta = Conta(tempos.count)
            let valores = _avmosNSArray(tempos.map { $0._bridgeToObjectiveC() })
            gerador.generateCGImagesAsynchronously(forTimes: valores) {
                pedido, img, real, resultado, erro in
                if resultado == .succeeded, let img = img {
                    c.yield(.success(requestedTime: pedido, image: img, actualTime: real))
                } else {
                    let codigo = resultado == .cancelled ? -11878 : -11832   // OperationCancelled / NoImageAtTime
                    c.yield(.failure(requestedTime: pedido, error: _avmosErro(codigo, erro)))
                }
                conta.faltam -= 1
                if conta.faltam == 0 { c.finish() }
            }
        }

        public func makeAsyncIterator() -> Images { self }

        public mutating func next() async -> Element? {
            await _fila.iterador.next()
        }
    }
}

extension AVAssetImageGenerator.Images.Element {
    public var requestedTime: CMTime {
        switch self {
        case .success(let t, _, _): return t
        case .failure(let t, _): return t
        }
    }

    public var image: CGImage {
        get throws {
            switch self {
            case .success(_, let img, _): return img
            case .failure(_, let e): throw e
            }
        }
    }

    public var actualTime: CMTime {
        get throws {
            switch self {
            case .success(_, _, let t): return t
            case .failure(_, let e): throw e
            }
        }
    }
}

// ---------------------------------------------------------------- AVAssetExportSession

extension AVAssetExportSession {
    final public func export(to url: URL, as fileType: AVFileType, isolation: isolated (any Actor)? = #isolation) async throws {
        nonisolated(unsafe) let sessao = self
        outputURL = url._bridgeToObjectiveC()
        outputFileType = fileType
        try await withTaskCancellationHandler {
            guard sessao.status != .cancelled else { throw CancellationError() }
            await withCheckedContinuation { (c: CheckedContinuation<Void, Never>) in
                sessao.exportAsynchronously { c.resume() }
            }
            switch sessao.status {
            case .completed: break
            case .failed: throw _avmosErro(-11820, sessao.error)   // AVErrorExportFailed
            case .cancelled: throw CancellationError()
            default: throw _avmosErro(-11800, sessao.error)
            }
        } onCancel: {
            sessao.cancelExport()
        }
    }

    public enum State: Sendable {
        case pending
        case waiting
        case exporting(progress: Progress)
    }

    /// Os estados da exportação, olhando o status e o progresso do libSystem; com intervalo infinito, só nas mudanças
    /// de estado. Termina quando a exportação termina (concluída, com erro ou cancelada).
    public func states(updateInterval: TimeInterval = .infinity) -> some Sendable & AsyncSequence<State, Never> {
        nonisolated(unsafe) let sessao = self
        return AsyncStream<State> { cont in
            let tarefa = Task {
                let progresso = Progress(totalUnitCount: 100)
                var ultimo = -1
                var ultimaVez = Date()
                while !Task.isCancelled {
                    let s = sessao.status
                    switch s {
                    case .completed, .failed, .cancelled:
                        cont.finish(); return
                    case .waiting:
                        if ultimo != 1 { cont.yield(.waiting); ultimo = 1 }
                    case .exporting:
                        progresso.completedUnitCount = Int64(max(0, min(1, sessao.progress)) * 100)
                        let agora = Date()
                        if ultimo != 2 || (updateInterval.isFinite && agora.timeIntervalSince(ultimaVez) >= updateInterval) {
                            cont.yield(.exporting(progress: progresso)); ultimo = 2; ultimaVez = agora
                        }
                    default:
                        if ultimo != 0 { cont.yield(.pending); ultimo = 0 }
                    }
                    let passo = updateInterval.isFinite ? min(max(updateInterval, 0.01), 0.1) : 0.1
                    try? await Task.sleep(nanoseconds: UInt64(passo * 1_000_000_000))
                }
                cont.finish()
            }
            cont.onTermination = { _ in tarefa.cancel() }
        }
    }

    public enum ResumptionState: Sendable {
        case resumable(isResumingFromPreviousState: Bool)
        case notResumable(failureReason: AVAssetExportSession.ResumptionFailureReason)
    }

    /// O exportador do libSystem não retoma exportações interrompidas: o motivo é o do macOS para esse caso (sem
    /// pasta temporária válida, ou sem retomada para o preset nesta plataforma).
    public func configureForResumableExport() async -> ResumptionState {
        func motivo(_ s: String) -> ResumptionState {
            .notResumable(failureReason: AVAssetExportSession.ResumptionFailureReason(rawValue: s._bridgeToObjectiveC()))
        }
        if _avmosTem(self, "directoryForTemporaryFiles"), let d = _avmosURL(directoryForTemporaryFiles) {
            var dir = false
            if !FileManager.default.fileExists(atPath: d.path, isDirectory: &dir) || !dir {
                return motivo("Temporary directory does not exist")
            }
        }
        return motivo("Unsupported for this preset on this platform")
    }
}

// ---------------------------------------------------------------- AVAssetReader / AVAssetWriter

extension AVAssetReader {
    public func start() throws {
        guard startReading() else { throw _avmosErro(-11800, error) }
    }
}

extension AVAssetWriter {
    public func start() throws {
        guard startWriting() else { throw _avmosErro(-11800, error) }
    }
}

// ---------------------------------------------------------------- AVMutableComposition

extension AVMutableComposition {
    final public func insertTimeRange(_ timeRange: CMTimeRange, of asset: AVAsset, at time: CMTime,
                                      isolation: isolated (any Actor)? = #isolation) async throws {
        await _mosLoadValues(asset, ["tracks", "duration"])
        // o método síncrono do ObjC (insertTimeRange:ofAsset:atTime:error:), chamado pelo IMP para não cair neste
        let sel = Selector("insertTimeRange:ofAsset:atTime:error:")
        guard let imp = class_getMethodImplementation(object_getClass(self), sel) else { throw _avmosErro(-11800) }
        typealias F = @convention(c) (AnyObject, Selector, CMTimeRange, AVAsset, CMTime,
                                      AutoreleasingUnsafeMutablePointer<NSError?>?) -> ObjCBool
        var erro: NSError? = nil
        guard unsafeBitCast(imp, to: F.self)(self, sel, timeRange, asset, time, &erro).boolValue else {
            throw _avmosErro(-11800, erro)
        }
    }
}

// ---------------------------------------------------------------- AVPlayerItem

extension AVPlayerItem {
    /// O item, já pedindo ao asset as chaves (como o initWithAsset:automaticallyLoadedAssetKeys: do ObjC).
    @MainActor @preconcurrency
    public convenience init(asset: AVAsset, automaticallyLoadedAssetKeys: [AVPartialAsyncProperty<AVAsset>] = []) {
        self.init(asset: asset)
        let chaves = automaticallyLoadedAssetKeys.map { $0.backDeployedKey }
        if !chaves.isEmpty, _avmosTem(asset, "loadValuesAsynchronouslyForKeys:completionHandler:") {
            asset.loadValuesAsynchronously(forKeys: chaves.map { $0._bridgeToObjectiveC() }._bridgeToObjectiveC(),
                                           completionHandler: {})
        }
    }

    /// Ir para uma data só existe em transmissão com datas (EXT-X-PROGRAM-DATE-TIME); sem isso, o macOS responde
    /// falso, que é o que o libSystem sem seekToDate: responde.
    nonisolated public func seek(to date: Date) async -> Bool {
        guard _avmosTem(self, "seekToDate:completionHandler:") else { return false }
        return await withCheckedContinuation { (c: CheckedContinuation<Bool, Never>) in
            seek(to: date._bridgeToObjectiveC(), completionHandler: { ok in c.resume(returning: ok) })
        }
    }
}

// ---------------------------------------------------------------- AVAsset

extension AVAsset {
    /// Os capítulos com o título no idioma; sem faixa de capítulos (ou sem o método no libSystem), nenhum.
    public func loadChapterMetadataGroups(withTitleLocale locale: Locale,
                                          containingItemsWithCommonKeys commonKeys: [AVMetadataKey] = []) async throws
        -> [AVTimedMetadataGroup] {
        await _mosLoadValues(self, ["availableChapterLocales"])
        let sel = "chapterMetadataGroupsWithTitleLocale:containingItemsWithCommonKeys:"
        guard _avmosTem(self, sel) else { return [] }
        let chaves: NSArray? = commonKeys.isEmpty ? nil : _avmosNSArray(commonKeys.map { $0.rawValue })
        let grupos = chapterMetadataGroups(withTitleLocale: locale._bridgeToObjectiveC(),
                                           containingItemsWithCommonKeys: chaves)
        return _avmosLista(grupos as NSArray, AVTimedMetadataGroup.self)
    }
}
