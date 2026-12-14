// mOS — onda 12 da cobertura do SDK: os receptores do AVAssetWriter do macOS 26 (AVAssetWriterInput.SampleBufferReceiver,
// PixelBufferReceiver e TaggedPixelBufferGroupReceiver, com AVAssetWriter.inputReceiver(for:) e os irmãos sem
// multi-pass) e as tags de saída de vídeo ([CMTag].monoscopicForVideoOutput()/stereoscopicForVideoOutput()), com as
// assinaturas do .swiftinterface da Apple. Por baixo, a API ObjC do AVAssetWriterInput e do
// AVAssetWriterInputPixelBufferAdaptor do libSystem (userland/libsystem/avwriter.c; include/AVFoundation_onda12.h).
// Como no macOS: appendImmediately devolve false quando a entrada não está pronta e lança o erro do writer quando o
// append falha; append espera a entrada ficar pronta (ou o writer sair de .writing).
import Foundation
import CoreMedia
import CoreVideo
import AVFoundation.Onda11
import AVFoundation.Onda12

// ---------------------------------------------------------------- comum

/// o erro do writer depois de um append recusado (AVErrorUnknown, -11800, quando o writer não diz qual)
private func _avmosErroDoWriter(_ w: AVAssetWriter) -> Error { _avmosErro(-11800, w.error.map { $0 as NSError }) }

/// espera a entrada aceitar mais dados; lança se o writer já não está escrevendo (falhou, foi cancelado ou terminou)
private func _avmosEsperarPronta(_ i: AVAssetWriterInput, _ w: AVAssetWriter) async throws {
    while !i.isReadyForMoreMediaData {
        switch w.status {
        case .failed, .cancelled, .completed: throw _avmosErroDoWriter(w)
        default: break
        }
        try await Task.sleep(nanoseconds: 2_000_000)
    }
}

private func _avmosDicionarioNS(_ d: [String: any Sendable]) -> NSDictionary {
    let m = NSMutableDictionary()
    for (k, v) in d { m.setObject(v as AnyObject, forKey: k._bridgeToObjectiveC()) }
    return m
}

private func _avmosDicionarioSwift(_ d: NSDictionary) -> [String: any Sendable] {
    var r: [String: any Sendable] = [:]
    for k in d.allKeys {
        guard let ks = k as? NSString, let v = d.object(forKey: ks) else { continue }
        r[String._unconditionallyBridgeFromObjectiveC(ks)] = _avmosSendavel(v as AnyObject)
    }
    return r
}

/// os valores do dicionário de atributos como os tipos Swift que o CoreVideo compara (números, textos, listas)
private func _avmosSendavel(_ o: AnyObject) -> any Sendable {
    switch o {
    case let n as NSNumber: return n.doubleValue.rounded() == n.doubleValue ? Int(n.intValue) as any Sendable : n.doubleValue
    case let s as NSString: return String._unconditionallyBridgeFromObjectiveC(s)
    case let a as NSArray: return (0..<a.count).map { _avmosSendavel(a.object(at: $0) as AnyObject) }
    case let d as NSDictionary: return _avmosDicionarioSwift(d)
    default: return _AVMOSObjeto(o)
    }
}

private final class _AVMOSObjeto: @unchecked Sendable {
    let objeto: AnyObject
    init(_ o: AnyObject) { objeto = o }
}

/// o adaptador de pixel buffer de uma entrada, com os atributos de origem (nil: os do writer)
private func _avmosAdaptador(_ i: AVAssetWriterInput, _ a: CVPixelBufferCreationAttributes?)
    -> AVAssetWriterInputPixelBufferAdaptor {
    let d = a.map { _avmosDicionarioNS(CVPixelBufferAttributes($0).rawAttributes) }
    return AVAssetWriterInputPixelBufferAdaptor(assetWriterInput: i,
                                                sourcePixelBufferAttributes: d)
}

private func _avmosAtributos(_ ad: AVAssetWriterInputPixelBufferAdaptor) -> CVPixelBufferCreationAttributes? {
    guard let d = ad.sourcePixelBufferAttributes else { return nil }
    return CVPixelBufferCreationAttributes(CVPixelBufferAttributes(rawAttributes: _avmosDicionarioSwift(d)))
}

private func _avmosPool(_ ad: AVAssetWriterInputPixelBufferAdaptor) -> CVMutablePixelBuffer.Pool? {
    ad.pixelBufferPool.map { CVMutablePixelBuffer.Pool(unsafePool: $0) }
}

// ---------------------------------------------------------------- SampleBufferReceiver

extension AVAssetWriterInput {
    public class SampleBufferReceiver {
        fileprivate let entrada: AVAssetWriterInput
        fileprivate let writer: AVAssetWriter

        fileprivate init(_ e: AVAssetWriterInput, _ w: AVAssetWriter) {
            entrada = e
            writer = w
        }

        nonisolated(nonsending) public func append(_ sampleBuffer: CMReadySampleBuffer<CMSampleBuffer.DynamicContent>)
            async throws {
            try await _avmosEsperarPronta(entrada, writer)
            guard try appendImmediately(sampleBuffer) else { throw _avmosErroDoWriter(writer) }
        }

        public func appendImmediately(_ sampleBuffer: CMReadySampleBuffer<CMSampleBuffer.DynamicContent>) throws -> Bool {
            guard entrada.isReadyForMoreMediaData else { return false }
            guard sampleBuffer.withUnsafeSampleBuffer({ entrada.append($0) }) else { throw _avmosErroDoWriter(writer) }
            return true
        }

        public func finish() { entrada.markAsFinished() }
    }
}

extension AVAssetWriter {
    public func inputReceiver(for input: AVAssetWriterInput) -> sending AVAssetWriterInput.SampleBufferReceiver {
        AVAssetWriterInput.SampleBufferReceiver(input, self)
    }
}

// ---------------------------------------------------------------- PixelBufferReceiver

extension AVAssetWriterInput {
    public class PixelBufferReceiver {
        fileprivate let entrada: AVAssetWriterInput
        fileprivate let writer: AVAssetWriter
        fileprivate let adaptador: AVAssetWriterInputPixelBufferAdaptor

        fileprivate init(_ e: AVAssetWriterInput, _ w: AVAssetWriter, _ a: CVPixelBufferCreationAttributes?) {
            entrada = e
            writer = w
            adaptador = _avmosAdaptador(e, a)
        }

        public var sourcePixelBufferAttributes: CVPixelBufferCreationAttributes? { _avmosAtributos(adaptador) }

        /// nil até o writer começar a escrever, como no macOS
        public var pixelBufferPool: CVMutablePixelBuffer.Pool? { _avmosPool(adaptador) }

        nonisolated(nonsending) public func append(_ pixelBuffer: CVReadOnlyPixelBuffer, with presentationTime: CMTime)
            async throws {
            try await _avmosEsperarPronta(entrada, writer)
            guard try appendImmediately(pixelBuffer, with: presentationTime) else { throw _avmosErroDoWriter(writer) }
        }

        public func appendImmediately(_ pixelBuffer: CVReadOnlyPixelBuffer, with presentationTime: CMTime) throws -> Bool {
            guard entrada.isReadyForMoreMediaData else { return false }
            let ok = pixelBuffer.withUnsafeBuffer { adaptador.append($0, withPresentationTime: presentationTime) }
            guard ok else { throw _avmosErroDoWriter(writer) }
            return true
        }

        public func finish() { entrada.markAsFinished() }
    }
}

extension AVAssetWriter {
    public func inputPixelBufferReceiver(for input: AVAssetWriterInput,
                                         pixelBufferAttributes attributes: CVPixelBufferCreationAttributes?)
        -> sending AVAssetWriterInput.PixelBufferReceiver {
        AVAssetWriterInput.PixelBufferReceiver(input, self, attributes)
    }
}

// ---------------------------------------------------------------- TaggedPixelBufferGroupReceiver

extension AVAssetWriterInput {
    public class TaggedPixelBufferGroupReceiver {
        fileprivate let entrada: AVAssetWriterInput
        fileprivate let writer: AVAssetWriter
        fileprivate let adaptador: AVAssetWriterInputPixelBufferAdaptor

        fileprivate init(_ e: AVAssetWriterInput, _ w: AVAssetWriter, _ a: CVPixelBufferCreationAttributes?) {
            entrada = e
            writer = w
            adaptador = _avmosAdaptador(e, a)
        }

        public var sourcePixelBufferAttributes: CVPixelBufferCreationAttributes? { _avmosAtributos(adaptador) }

        public var pixelBufferPool: CVMutablePixelBuffer.Pool? { _avmosPool(adaptador) }

        nonisolated(nonsending) public func append(_ taggedPixelBufferGroup: [CMTaggedDynamicBuffer],
                                                   with presentationTime: CMTime) async throws {
            try await _avmosEsperarPronta(entrada, writer)
            guard try appendImmediately(taggedPixelBufferGroup, with: presentationTime) else {
                throw _avmosErroDoWriter(writer)
            }
        }

        /// o grupo vai como um sample buffer de buffers etiquetados (CMSampleBufferCreateForTaggedBufferGroup); um
        /// writer que não grava camadas (MV-HEVC) recusa o append e o erro dele sobe
        public func appendImmediately(_ taggedPixelBufferGroup: [CMTaggedDynamicBuffer],
                                      with presentationTime: CMTime) throws -> Bool {
            guard entrada.isReadyForMoreMediaData else { return false }
            let pronta = CMReadySampleBuffer<[CMTaggedDynamicBuffer]>(taggedBuffers: taggedPixelBufferGroup,
                                                                      presentationTimeStamp: presentationTime)
            guard pronta.withUnsafeSampleBuffer({ entrada.append($0) }) else { throw _avmosErroDoWriter(writer) }
            return true
        }

        public func finish() { entrada.markAsFinished() }
    }
}

extension AVAssetWriter {
    public func inputTaggedPixelBufferGroupReceiver(for input: AVAssetWriterInput,
                                                    pixelBufferAttributes attributes: CVPixelBufferCreationAttributes?)
        -> sending AVAssetWriterInput.TaggedPixelBufferGroupReceiver {
        AVAssetWriterInput.TaggedPixelBufferGroupReceiver(input, self, attributes)
    }
}

// ---------------------------------------------------------------- tags de saída de vídeo

extension Array where Element == CMTag {
    /// os valores do macOS: olhos nenhum, mídia de vídeo, sem empacotamento, projeção retangular
    public static func monoscopicForVideoOutput() -> [CMTag] {
        [.stereoView([]), .mediaType(.video), .packingType(.none), .projectionType(.rectangular)]
    }

    /// o mesmo com os dois olhos (flags 0x3)
    public static func stereoscopicForVideoOutput() -> [CMTag] {
        [.stereoView([.leftEye, .rightEye]), .mediaType(.video), .packingType(.none), .projectionType(.rectangular)]
    }
}
