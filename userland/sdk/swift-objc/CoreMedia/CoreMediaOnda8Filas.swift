// mOS — overlay Swift do CMBufferQueue (onda 8 da cobertura do SDK): CMBufferQueue.Handlers e o Builder, os dois
// conjuntos prontos para CMSampleBuffer, o init de _CMBufferQueueInitTrampoline, TriggerCondition e os membros
// (enqueue/dequeue, tempos, gatilhos, Buffers, validação), com as assinaturas do .swiftinterface da Apple. Por baixo,
// as funções CMBufferQueue* do libSystem (cmtime.c), declaradas em include/CoreMedia_onda8.h. Sem o Foundation, os
// NSError de CMBufferQueue.Error ficam de fora; os erros saem como OSStatus (NSOSStatusErrorDomain).
import CoreFoundation

// os códigos de CMBufferQueue.h
internal let _cmBufferQueueAllocationFailed: Int32 = -12760
internal let _cmBufferQueueRequiredParameterMissing: Int32 = -12761
internal let _cmBufferQueueInvalidCMBufferCallbacksStruct: Int32 = -12762
internal let _cmBufferQueueInvalidTriggerCondition: Int32 = -12767
internal let _cmBufferQueueInvalidBuffer: Int32 = -12769

@inline(__always)
internal func _cmSB(_ b: CMBuffer) -> CMSampleBuffer { unsafeBitCast(b, to: CMSampleBuffer.self) }

// ---------------------------------------------------------------- Handlers

extension CMBufferQueue {
    public struct Handlers: @unchecked Sendable {
        public let getDecodeTimeStamp: CMBufferGetTimeHandler?
        public let getPresentationTimeStamp: CMBufferGetTimeHandler?
        public let getDuration: CMBufferGetTimeHandler
        public let isDataReady: CMBufferGetBooleanHandler?
        public let compare: CMBufferCompareHandler?
        public let dataBecameReadyNotification: String?
        public let getSize: CMBufferGetSizeHandler?

        public struct Builder: @unchecked Sendable {
            internal var _dts: CMBufferGetTimeHandler?
            internal var _pts: CMBufferGetTimeHandler?
            internal var _dur: CMBufferGetTimeHandler?
            internal var _pronto: CMBufferGetBooleanHandler?
            internal var _compara: CMBufferCompareHandler?
            internal var _tamanho: CMBufferGetSizeHandler?
            public var dataBecameReadyNotification: String?

            internal init() {}

            public mutating func getDecodeTimeStamp(_ body: @escaping CMBufferGetTimeHandler) { _dts = body }
            public mutating func getPresentationTimeStamp(_ body: @escaping CMBufferGetTimeHandler) { _pts = body }
            public mutating func getDuration(_ body: @escaping CMBufferGetTimeHandler) { _dur = body }
            public mutating func isDataReady(_ body: @escaping CMBufferGetBooleanHandler) { _pronto = body }
            public mutating func compare(_ body: @escaping CMBufferCompareHandler) { _compara = body }
            public mutating func getSize(_ body: @escaping CMBufferGetSizeHandler) { _tamanho = body }
        }

        internal init(_ b: Builder) {
            // como no CMBufferHandlers do C, getDuration é obrigatório
            guard let dur = b._dur else {
                preconditionFailure("CMBufferQueue.Handlers: o Builder precisa de getDuration")
            }
            getDecodeTimeStamp = b._dts
            getPresentationTimeStamp = b._pts
            getDuration = dur
            isDataReady = b._pronto
            compare = b._compara
            dataBecameReadyNotification = b.dataBecameReadyNotification
            getSize = b._tamanho
        }

        public init(withHandlers body: (inout CMBufferQueue.Handlers.Builder) -> Void) {
            var b = Builder()
            body(&b)
            self.init(b)
        }

        public func withHandlers(_ body: (inout CMBufferQueue.Handlers.Builder) -> Void) -> CMBufferQueue.Handlers {
            var b = Builder()
            b._dts = getDecodeTimeStamp
            b._pts = getPresentationTimeStamp
            b._dur = getDuration
            b._pronto = isDataReady
            b._compara = compare
            b._tamanho = getSize
            b.dataBecameReadyNotification = dataBecameReadyNotification
            body(&b)
            return Handlers(b)
        }

        /// os papéis de kCMBufferQueueGetCallbacksForUnsortedSampleBuffers: tempos e tamanho do CMSampleBuffer, FIFO
        public static let unsortedSampleBuffers = Handlers { b in
            b.getDecodeTimeStamp { CMSampleBufferGetDecodeTimeStamp(_cmSB($0)) }
            b.getPresentationTimeStamp { CMSampleBufferGetPresentationTimeStamp(_cmSB($0)) }
            b.getDuration { CMSampleBufferGetDuration(_cmSB($0)) }
            b.isDataReady { CMSampleBufferDataIsReady(_cmSB($0)) }
            b.getSize { CMSampleBufferGetTotalSampleSize(_cmSB($0)) }
            b.dataBecameReadyNotification = _cmString(kCMSampleBufferNotification_DataBecameReady)
        }

        /// os de CMBufferQueueGetCallbacksForSampleBuffersSortedByOutputPTS: tempos de saída, ordem pelo PTS de saída
        public static let outputPTSSortedSampleBuffers = Handlers { b in
            b.getDecodeTimeStamp { CMSampleBufferGetOutputDecodeTimeStamp(_cmSB($0)) }
            b.getPresentationTimeStamp { CMSampleBufferGetOutputPresentationTimeStamp(_cmSB($0)) }
            b.getDuration { CMSampleBufferGetOutputDuration(_cmSB($0)) }
            b.isDataReady { CMSampleBufferDataIsReady(_cmSB($0)) }
            b.compare { a, c in
                let r = CMTimeCompare(CMSampleBufferGetOutputPresentationTimeStamp(_cmSB(a)),
                                      CMSampleBufferGetOutputPresentationTimeStamp(_cmSB(c)))
                return r < 0 ? .compareLessThan : (r > 0 ? .compareGreaterThan : .compareEqualTo)
            }
            b.getSize { CMSampleBufferGetTotalSampleSize(_cmSB($0)) }
            b.dataBecameReadyNotification = _cmString(kCMSampleBufferNotification_DataBecameReady)
        }
    }
}

// ---------------------------------------------------------------- init

public protocol _CMBufferQueueInitTrampoline: _CMInitTrampoline where Self.T == CMBufferQueue {}

extension _CMBufferQueueInitTrampoline {
    public init(capacity: CMItemCount, handlers: CMBufferQueue.Handlers) throws {
        func cru(_ b: AnyObject?) -> UnsafeRawPointer? { b.map { UnsafeRawPointer(Unmanaged.passUnretained($0).toOpaque()) } }
        let blocos: [AnyObject?] = [handlers.getDecodeTimeStamp as AnyObject?, handlers.getPresentationTimeStamp as AnyObject?,
                                    handlers.getDuration as AnyObject, handlers.isDataReady as AnyObject?,
                                    handlers.compare as AnyObject?, handlers.getSize as AnyObject?]
        let nota = handlers.dataBecameReadyNotification.map(_cmCFString)
        var h = CMBufferHandlers(version: 1, getDecodeTimeStamp: cru(blocos[0]), getPresentationTimeStamp: cru(blocos[1]),
                                 getDuration: cru(blocos[2]), isDataReady: cru(blocos[3]), compare: cru(blocos[4]),
                                 dataBecameReadyNotification: nota.map { Unmanaged.passUnretained($0) }, getSize: cru(blocos[5]))
        var out: CMBufferQueue?
        try withExtendedLifetime((blocos, nota)) {
            try _cmCheck(CMBufferQueueCreateWithHandlers(nil, capacity, &h, &out))
        }
        guard let out else { throw _CMOSStatusError(status: _cmBufferQueueAllocationFailed) }
        self.init(referencing: out)
    }
}

extension CMBufferQueue: _CMBufferQueueInitTrampoline {
    public typealias T = CMBufferQueue
}

// ---------------------------------------------------------------- membros

/// o contexto dos callbacks C de reset(_:) e de Buffers
private final class _CMFilaVisita {
    let corpo: (CMBuffer) throws -> Void
    var erro: (any Error)?
    init(_ corpo: @escaping (CMBuffer) throws -> Void) { self.corpo = corpo }
}

extension CMBufferQueue {
    public typealias TriggerToken = CMBufferQueueTriggerToken

    public enum TriggerCondition: Sendable {
        case whenDurationBecomesLessThan(CMTime)
        case whenDurationBecomesLessThanOrEqualTo(CMTime)
        case whenDurationBecomesGreaterThan(CMTime)
        case whenDurationBecomesGreaterThanOrEqualTo(CMTime)
        case whenMinPresentationTimeStampChanges
        case whenMaxPresentationTimeStampChanges
        case whenDataBecomesReady
        case whenEndOfDataReached
        case whenReset
        case whenBufferCountBecomesLessThan(CMItemCount)
        case whenBufferCountBecomesGreaterThan(CMItemCount)
    }

    public func enqueue(_ buffer: CMBuffer) throws {
        try _cmCheck(CMBufferQueueEnqueue(self, buffer))
    }

    public func dequeue() -> CMBuffer? {
        __CMBufferQueueDequeue(self)
    }

    public func dequeueIfDataReady() -> CMBuffer? {
        __CMBufferQueueDequeueIfDataReady(self)
    }

    public var head: CMBuffer? { CMBufferQueueCopyHead(self) }

    public var isEmpty: Bool { CMBufferQueueIsEmpty(self) }

    public func markEndOfData() throws {
        try _cmCheck(CMBufferQueueMarkEndOfData(self))
    }

    public var containsEndOfData: Bool { CMBufferQueueContainsEndOfData(self) }

    public var isAtEndOfData: Bool { CMBufferQueueIsAtEndOfData(self) }

    public func reset() throws {
        try _cmCheck(CMBufferQueueReset(self))
    }

    /// chama `body` com cada buffer que sai; o primeiro erro de `body` é relançado depois do reset
    public func reset(_ body: (CMBuffer) throws -> ()) throws {
        try withoutActuallyEscaping(body) { corpo in
            let v = _CMFilaVisita(corpo)
            let st = withExtendedLifetime(v) {
                CMBufferQueueResetWithCallback(self, { buf, ref in
                    let v = Unmanaged<_CMFilaVisita>.fromOpaque(ref!).takeUnretainedValue()
                    if v.erro != nil { return }
                    do { try v.corpo(buf) } catch { v.erro = error }
                }, Unmanaged.passUnretained(v).toOpaque())
            }
            try _cmCheck(st)
            if let e = v.erro { throw e }
        }
    }

    public var bufferCount: CMItemCount { CMBufferQueueGetBufferCount(self) }
    public var duration: CMTime { CMBufferQueueGetDuration(self) }
    public var minDecodeTimeStamp: CMTime { CMBufferQueueGetMinDecodeTimeStamp(self) }
    public var firstDecodeTimeStamp: CMTime { CMBufferQueueGetFirstDecodeTimeStamp(self) }
    public var minPresentationTimeStamp: CMTime { CMBufferQueueGetMinPresentationTimeStamp(self) }
    public var firstPresentationTimeStamp: CMTime { CMBufferQueueGetFirstPresentationTimeStamp(self) }
    public var maxPresentationTimeStamp: CMTime { CMBufferQueueGetMaxPresentationTimeStamp(self) }
    public var endPresentationTimeStamp: CMTime { CMBufferQueueGetEndPresentationTimeStamp(self) }
    public var totalSize: Int { CMBufferQueueGetTotalSize(self) }

    public func installTrigger(condition: CMBufferQueue.TriggerCondition, _ body: CMBufferQueueTriggerHandler? = nil)
        throws -> CMBufferQueue.TriggerToken {
        var token: CMBufferQueueTriggerToken?
        let st: OSStatus
        func porTempo(_ c: Int, _ t: CMTime) -> OSStatus {
            CMBufferQueueInstallTriggerHandler(self, CMBufferQueueTriggerCondition(c), t, &token, body)
        }
        func porLimite(_ c: Int, _ n: CMItemCount) -> OSStatus {
            CMBufferQueueInstallTriggerHandlerWithIntegerThreshold(self, CMBufferQueueTriggerCondition(c), n, &token,
                                                                   body)
        }
        switch condition {
        case .whenDurationBecomesLessThan(let t):
            st = porTempo(kCMBufferQueueTrigger_WhenDurationBecomesLessThan, t)
        case .whenDurationBecomesLessThanOrEqualTo(let t):
            st = porTempo(kCMBufferQueueTrigger_WhenDurationBecomesLessThanOrEqualTo, t)
        case .whenDurationBecomesGreaterThan(let t):
            st = porTempo(kCMBufferQueueTrigger_WhenDurationBecomesGreaterThan, t)
        case .whenDurationBecomesGreaterThanOrEqualTo(let t):
            st = porTempo(kCMBufferQueueTrigger_WhenDurationBecomesGreaterThanOrEqualTo, t)
        case .whenMinPresentationTimeStampChanges:
            st = porTempo(kCMBufferQueueTrigger_WhenMinPresentationTimeStampChanges, .invalid)
        case .whenMaxPresentationTimeStampChanges:
            st = porTempo(kCMBufferQueueTrigger_WhenMaxPresentationTimeStampChanges, .invalid)
        case .whenDataBecomesReady:
            st = porTempo(kCMBufferQueueTrigger_WhenDataBecomesReady, .invalid)
        case .whenEndOfDataReached:
            st = porTempo(kCMBufferQueueTrigger_WhenEndOfDataReached, .invalid)
        case .whenReset:
            st = porTempo(kCMBufferQueueTrigger_WhenReset, .invalid)
        case .whenBufferCountBecomesLessThan(let n):
            st = porLimite(kCMBufferQueueTrigger_WhenBufferCountBecomesLessThan, n)
        case .whenBufferCountBecomesGreaterThan(let n):
            st = porLimite(kCMBufferQueueTrigger_WhenBufferCountBecomesGreaterThan, n)
        }
        try _cmCheck(st)
        guard let token else { throw _CMOSStatusError(status: _cmBufferQueueInvalidTriggerCondition) }
        return token
    }

    public func removeTrigger(_ triggerToken: CMBufferQueue.TriggerToken) throws {
        try _cmCheck(CMBufferQueueRemoveTrigger(self, triggerToken))
    }

    public func testTrigger(_ triggerToken: CMBufferQueue.TriggerToken) -> Bool {
        CMBufferQueueTestTrigger(self, triggerToken)
    }

    /// os buffers da fila, da cabeça para o fim, sem tirá-los (a foto é tirada em makeIterator())
    public struct Buffers: Sequence {
        public typealias Element = AnyObject
        internal let _fila: CMBufferQueue

        public struct Iterator: IteratorProtocol {
            internal let _itens: [CMBuffer]
            internal var _i = 0
            internal init(_ itens: [CMBuffer]) { _itens = itens }

            public mutating func next() -> CMBuffer? {
                guard _i < _itens.count else { return nil }
                defer { _i += 1 }
                return _itens[_i]
            }

            public typealias Element = CMBuffer
        }

        public func makeIterator() -> CMBufferQueue.Buffers.Iterator {
            var itens: [CMBuffer] = []
            let v = _CMFilaVisita { itens.append($0) }
            _ = withExtendedLifetime(v) {
                CMBufferQueueCallForEachBuffer(_fila, { buf, ref in
                    let v = Unmanaged<_CMFilaVisita>.fromOpaque(ref!).takeUnretainedValue()
                    try? v.corpo(buf)
                    return 0
                }, Unmanaged.passUnretained(v).toOpaque())
            }
            return Iterator(itens)
        }
    }

    public var buffers: CMBufferQueue.Buffers { Buffers(_fila: self) }

    /// um erro de `body` recusa o enqueue: o OSStatus dele, ou kCMBufferQueueError_InvalidBuffer
    public func setValidationHandler(_ body: @escaping (CMBufferQueue, CMBuffer) throws -> Void) {
        _ = CMBufferQueueSetValidationHandler(self) { fila, buf in
            do {
                try body(fila, buf)
                return 0
            } catch let e as _CMOSStatusError {
                return e.status
            } catch {
                return _cmBufferQueueInvalidBuffer
            }
        }
    }

    public class var typeID: CFTypeID { CMBufferQueueGetTypeID() }
}
