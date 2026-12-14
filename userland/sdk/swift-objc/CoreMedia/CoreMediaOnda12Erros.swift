// mOS — onda 12 da cobertura do SDK: o que o overlay do CoreMedia deixou de fora na onda 7 por ser compilado sem o
// Foundation. As structs Error (cada estático é o NSError de NSOSStatusErrorDomain com o OSStatus de CMFormatDescription.h,
// CMBlockBuffer.h, CMSync.h, CMSimpleQueue.h, CMBufferQueue.h e CMSampleBuffer.h, conferidos com o macOS 27.2), as
// NSNotification.Name de CMSampleBuffer e CMTimebase, o relógio de genlock e os timers Timer/RunLoop e
// DispatchSourceTimer do CMTimebase, com as assinaturas do .swiftinterface da Apple.
// Os estáticos ficam no corpo das structs Error (o static let numa extensão não emite o descritor de propriedade) e as
// NSNotification.Name são vars calculadas pelo mesmo motivo.
import Foundation
import Dispatch
import ObjectiveC

internal func _cmErro(_ codigo: Int) -> NSError { NSError(domain: "NSOSStatusErrorDomain", code: codigo, userInfo: nil) }

internal func _cmNome(_ s: String) -> NSNotificationName { NSNotificationName(rawValue: s as NSString) }

// ---------------------------------------------------------------- Error

extension CMFormatDescription {
    public struct Error: Sendable {
        public static let invalidParameter = _cmErro(-12710)
        public static let allocationFailed = _cmErro(-12711)
        public static let valueNotAvailable = _cmErro(-12718)
    }
}

extension CMBlockBuffer {
    public struct Error: Sendable {
        public static let structureAllocationFailed = _cmErro(-12700)
        public static let blockAllocationFailed = _cmErro(-12701)
        public static let badCustomBlockSource = _cmErro(-12702)
        public static let badOffsetParameter = _cmErro(-12703)
        public static let badLengthParameter = _cmErro(-12704)
        public static let badPointerParameter = _cmErro(-12705)
        public static let emptyBlockBuffer = _cmErro(-12706)
        public static let unallocatedBlock = _cmErro(-12707)
        public static let insufficientSpace = _cmErro(-12708)
    }
}

extension CMClock {
    public struct Error: Sendable {
        public static let missingRequiredParameter = _cmErro(-12745)
        public static let invalidParameter = _cmErro(-12746)
        public static let allocationFailed = _cmErro(-12747)
        public static let unsupportedOperation = _cmErro(-12756)
        public static let preferredStartTimeNotAvailable = _cmErro(-12758)
    }
}

extension CMTimebase {
    public struct Error: Sendable {
        public static let missingRequiredParameter = _cmErro(-12748)
        public static let invalidParameter = _cmErro(-12749)
        public static let allocationFailed = _cmErro(-12750)
        public static let timerIntervalTooShort = _cmErro(-12751)
        public static let readOnly = _cmErro(-12757)
    }
}

extension CMSync {
    public struct Error: Sendable {
        public static let missingRequiredParameter = _cmErro(-12752)
        public static let invalidParameter = _cmErro(-12753)
        public static let allocationFailed = _cmErro(-12754)
        public static let rateMustBeNonZero = _cmErro(-12755)
    }
}

extension CMSimpleQueue {
    public struct Error: Sendable {
        public static let allocationFailed = _cmErro(-12770)
        public static let requiredParameterMissing = _cmErro(-12771)
        public static let parameterOutOfRange = _cmErro(-12772)
        public static let queueIsFull = _cmErro(-12773)
    }
}

extension CMBufferQueue {
    public struct Error: Sendable {
        public static let allocationFailed = _cmErro(-12760)
        public static let requiredParameterMissing = _cmErro(-12761)
        public static let invalidCMBufferCallbacksStruct = _cmErro(-12762)
        public static let enqueueAfterEndOfData = _cmErro(-12763)
        public static let queueIsFull = _cmErro(-12764)
        public static let badTriggerDuration = _cmErro(-12765)
        public static let cannotModifyQueueFromTriggerCallback = _cmErro(-12766)
        public static let invalidTriggerCondition = _cmErro(-12767)
        public static let invalidTriggerToken = _cmErro(-12768)
        public static let invalidBuffer = _cmErro(-12769)
    }
}

extension CMSampleBuffer {
    public struct Error: Sendable {
        public static let allocationFailed = _cmErro(-12730)
        public static let requiredParameterMissing = _cmErro(-12731)
        public static let alreadyHasDataBuffer = _cmErro(-12732)
        public static let bufferNotReady = _cmErro(-12733)
        public static let sampleIndexOutOfRange = _cmErro(-12734)
        public static let bufferHasNoSampleSizes = _cmErro(-12735)
        public static let bufferHasNoSampleTimingInfo = _cmErro(-12736)
        public static let arrayTooSmall = _cmErro(-12737)
        public static let invalidEntryCount = _cmErro(-12738)
        public static let cannotSubdivide = _cmErro(-12739)
        public static let sampleTimingInfoInvalid = _cmErro(-12740)
        public static let invalidMediaTypeForOperation = _cmErro(-12741)
        public static let invalidSampleData = _cmErro(-12742)
        public static let invalidMediaFormat = _cmErro(-12743)
        public static let invalidated = _cmErro(-12744)
        public static let dataFailed = _cmErro(-16750)
        public static let dataCanceled = _cmErro(-16751)
    }
}

// ---------------------------------------------------------------- notificações

extension CMSampleBuffer {
    // kCMSampleBufferNotification_DataBecameReady e _DataFailed (os valores do macOS)
    public static var dataBecameReady: NSNotificationName { _cmNome("FigSampleBufferDataBecameReady") }
    public static var dataFailed: NSNotificationName { _cmNome("CMSampleBufferDataFailed") }
}

extension CMTimebase {
    // kCMTimebaseNotification_EffectiveRateChanged e _TimeJumped
    public static var effectiveRateChanged: NSNotificationName { _cmNome("CMTimebaseEffectiveRateChanged") }
    public static var timeJumped: NSNotificationName { _cmNome("CMTimebaseTimeJumped") }
}

// ---------------------------------------------------------------- genlock

// Sem sinal de genlock (o mOS não tem saída de vídeo sincronizada por referência externa), o macOS dá o relógio do
// host como relógio de genlock e diz que nenhuma tela está travada num sinal. A mensagem tipada
// (NotificationCenter.MainActorMessage) e o MessageIdentifier ficam de fora: o Foundation do mOS não tem esse protocolo.
extension CMClock {
    public static var genlockClock: CMClock? { CMClockGetHostTimeClock() }

    public static var isAnyDisplaySynchronizedToLockedGenlockSignal: Bool { false }

    public struct DisplayGenlockModeChangedMessage {
        public typealias Subject = CMClock

        public static var name: Notification.Name { _cmNome("CMClockDisplayGenlockModeChangedNotification") }

        public let isAnyDisplaySynchronizedToLockedGenlockSignal: Bool

        @MainActor public static func makeMessage(_ notification: Notification) -> CMClock.DisplayGenlockModeChangedMessage? {
            guard notification.name == name else { return nil }
            return CMClock.DisplayGenlockModeChangedMessage(
                isAnyDisplaySynchronizedToLockedGenlockSignal: CMClock.isAnyDisplaySynchronizedToLockedGenlockSignal)
        }
    }
}

// ---------------------------------------------------------------- timers do CMTimebase

// Timer/RunLoop: o Timer do Foundation do mOS não é um CFRunLoopTimer, então o CMTimebaseAddTimer do C não serve. O
// overlay faz o que o CMTimebase faz por cima do run loop: o timer entra no run loop no modo comum com a data de
// disparo no futuro distante, e cada setTimerNextFireTime converte o tempo do timebase em data do relógio de parede
// pela taxa efetiva; com a taxa 0 a data volta para o futuro distante. Quando a taxa muda ou o tempo salta, o timebase
// recalcula a data dos timers dele, como no macOS.
private final class _CMTimersDoTimebase {
    var disparos: [ObjectIdentifier: (timer: Timer, quando: CMTime?)] = [:]
    var ouvindo = false
}

/// ouvinte do CMNotificationCenter: o objeto da notificação é o próprio timebase (troca de taxa ou salto de tempo)
private let _cmTimebaseMudou: CMNotificationCallback = { _, _, _, objeto, _ in
    guard let objeto else { return }
    let tb = Unmanaged<CMTimebase>.fromOpaque(objeto).takeUnretainedValue()
    tb._reprogramarTimers()
}
private var _cmChaveTimers: UInt8 = 0
private var _cmFuturoDistante: NSDate { Date.distantFuture._bridgeToObjectiveC() }

extension CMTimebase {
    private var _timers: _CMTimersDoTimebase {
        let o = self as AnyObject
        if let t = objc_getAssociatedObject(o, &_cmChaveTimers) as? _CMTimersDoTimebase { return t }
        let t = _CMTimersDoTimebase()
        objc_setAssociatedObject(o, &_cmChaveTimers, t, .OBJC_ASSOCIATION_RETAIN)
        return t
    }

    /// a data de parede em que o timer dispara: (disparo - agora) / taxa a partir de agora
    private func _dataDeDisparo(_ quando: CMTime?) -> NSDate {
        guard let quando, quando.isNumeric else { return _cmFuturoDistante }
        let taxa = CMTimebaseGetEffectiveRate(self)
        guard taxa != 0 else { return _cmFuturoDistante }
        let falta = (CMTimeGetSeconds(quando) - CMTimeGetSeconds(CMTimebaseGetTime(self))) / taxa
        return (falta <= 0 ? Date() : Date(timeIntervalSinceNow: falta))._bridgeToObjectiveC()
    }

    fileprivate func _reprogramarTimers() {
        for (_, d) in _timers.disparos { d.timer.fireDate = _dataDeDisparo(d.quando) }
    }

    public func addTimer(_ timer: Timer, on runloop: RunLoop) throws {
        let t = _timers
        let id = ObjectIdentifier(timer)
        guard t.disparos[id] == nil else { return }
        timer.fireDate = _cmFuturoDistante
        t.disparos[id] = (timer, nil)
        if !t.ouvindo {
            // nome NULL: qualquer notificação deste timebase (a taxa efetiva ou o salto de tempo)
            t.ouvindo = CMNotificationCenterAddListener(
                CMNotificationCenterGetDefaultLocalCenter(), Unmanaged.passUnretained(t).toOpaque(), _cmTimebaseMudou,
                nil, Unmanaged.passUnretained(self).toOpaque(), 0) == 0
        }
        runloop.add(timer, forMode: .common)
    }

    public func removeTimer(_ timer: Timer) throws {
        guard _timers.disparos.removeValue(forKey: ObjectIdentifier(timer)) != nil else {
            throw CMTimebase.Error.invalidParameter
        }
        timer.fireDate = _cmFuturoDistante
    }

    public func setTimerNextFireTime(_ timer: Timer, fireTime: CMTime) throws {
        let id = ObjectIdentifier(timer)
        guard _timers.disparos[id] != nil else { throw CMTimebase.Error.invalidParameter }
        _timers.disparos[id] = (timer, fireTime)
        timer.fireDate = _dataDeDisparo(fireTime)
    }

    public func setTimerToFireImmediately(_ timer: Timer) throws {
        let id = ObjectIdentifier(timer)
        guard _timers.disparos[id] != nil else { throw CMTimebase.Error.invalidParameter }
        _timers.disparos[id] = (timer, nil)
        timer.fireDate = Date()._bridgeToObjectiveC()
    }

    // DispatchSourceTimer: a fonte de dispatch do libSystem vai direto para CMTimebaseAddTimerDispatchSource e as irmãs
    // (cmtime.c), que reprogramam a fonte pelo tempo do timebase.
    public func addTimer<T>(_ timer: T) throws where T: DispatchSourceTimer {
        try _cmCheck(CMTimebaseAddTimerDispatchSource(self, Unmanaged.passUnretained(timer as AnyObject).toOpaque()))
    }

    public func removeTimer<T>(_ timer: T) throws where T: DispatchSourceTimer {
        try _cmCheck(CMTimebaseRemoveTimerDispatchSource(self, Unmanaged.passUnretained(timer as AnyObject).toOpaque()))
    }

    public func setTimerNextFireTime<T>(_ timer: T, fireTime: CMTime) throws where T: DispatchSourceTimer {
        try _cmCheck(CMTimebaseSetTimerDispatchSourceNextFireTime(
            self, Unmanaged.passUnretained(timer as AnyObject).toOpaque(), fireTime, 0))
    }

    public func setTimerToFireImmediately<T>(_ timer: T) throws where T: DispatchSourceTimer {
        try _cmCheck(CMTimebaseSetTimerDispatchSourceToFireImmediately(
            self, Unmanaged.passUnretained(timer as AnyObject).toOpaque()))
    }
}
