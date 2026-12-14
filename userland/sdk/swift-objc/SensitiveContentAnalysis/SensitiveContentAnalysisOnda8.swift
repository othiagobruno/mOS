// mOS — SensitiveContentAnalysis: a parte Swift do framework (assinaturas do .swiftinterface do SDK), sobre as classes
// SC* do libSystem (sensitivecontentanalysis_onda8.c). Sem o serviço de análise, a análise de vídeo termina com o erro
// que o framework entrega num Mac sem o entitlement ou com o aviso desligado, e o progresso fica em 0.
@_exported import SensitiveContentAnalysis
import Foundation
import Dispatch

/// trava simples (o Foundation do mOS não tem NSLock no módulo do overlay)
internal final class _SCATrava: @unchecked Sendable {
    private let m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
    init() { pthread_mutex_init(m, nil) }
    deinit { pthread_mutex_destroy(m); m.deallocate() }
    func com<T>(_ f: () throws -> T) rethrows -> T {
        pthread_mutex_lock(m)
        defer { pthread_mutex_unlock(m) }
        return try f()
    }
}

/// o resultado de uma análise, guardado até alguém esperar por ele
internal final class _SCAResultado: @unchecked Sendable {
    private let trava = _SCATrava()
    private var valor: Result<SCSensitivityAnalysis, any Error>?
    private var esperando: [CheckedContinuation<SCSensitivityAnalysis, any Error>] = []

    func entregar(_ r: SCSensitivityAnalysis?, _ e: (any Error)?) {
        let res: Result<SCSensitivityAnalysis, any Error>
        if let r = r { res = .success(r) }
        else { res = .failure(e ?? NSError(domain: "com.apple.SensitiveContentAnalysis", code: 100, userInfo: nil)) }
        let ks: [CheckedContinuation<SCSensitivityAnalysis, any Error>] = trava.com {
            guard valor == nil else { return [] }
            valor = res
            let ks = esperando
            esperando = []
            return ks
        }
        for k in ks { k.resume(with: res) }
    }

    func esperar() async throws -> SCSensitivityAnalysis {
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<SCSensitivityAnalysis, any Error>) in
            let pronto: Result<SCSensitivityAnalysis, any Error>? = trava.com {
                if let v = valor { return v }
                esperando.append(k)
                return nil
            }
            if let v = pronto { k.resume(with: v) }
        }
    }
}

@available(macOS 14.0, iOS 17.0, visionOS 2.0, *)
extension SCSensitivityAnalyzer {
    final public class VideoAnalysisHandler {
        final public var progress: Progress
        private let _resultado: _SCAResultado

        internal init(progress: Progress, resultado: _SCAResultado) {
            self.progress = progress
            _resultado = resultado
        }

        /// espera o fim da análise do arquivo: o resultado ou o erro que o analisador entregou
        final public func hasSensitiveContent() async throws -> SCSensitivityAnalysis {
            try await _resultado.esperar()
        }
    }

    public func videoAnalysis(forFileAt fileURL: URL) -> SCSensitivityAnalyzer.VideoAnalysisHandler {
        let r = _SCAResultado()
        let p = __analyzeVideoFile(fileURL._bridgeToObjectiveC()) { analise, erro in r.entregar(analise, erro) }
        return VideoAnalysisHandler(progress: p, resultado: r)
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension SCVideoStreamAnalyzer {
    /// cada mudança da análise do fluxo, pelo analysisChangedHandler; um erro encerra a sequência
    public var analysisChanges: some AsyncSequence<SCSensitivityAnalysis, any Error> {
        let (fluxo, k) = AsyncThrowingStream<SCSensitivityAnalysis, any Error>.makeStream()
        __analysisChangedHandler = { analise, erro in
            if let e = erro { k.finish(throwing: e) }
            else if let a = analise { k.yield(a) }
        }
        return fluxo
    }
}
