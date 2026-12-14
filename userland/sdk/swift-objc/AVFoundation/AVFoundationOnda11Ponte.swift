// mOS — onda 11: o que o overlay AVFoundation da Apple acrescenta aos tipos de fora: a ponte de CMTime, CMTimeRange e
// CMTimeMapping com NSValue (como valueWithCMTime: e CMTimeValue, guardando os bytes com o @encode da Apple no NSValue
// do libSystem), os nomes de notificação (os valores são os mesmos do macOS, iguais aos nomes das constantes) e as
// propriedades da struct AVError, lidas do userInfo do NSError com as chaves do AVError.h.
import Foundation
import AVFoundation.Onda11
import CoreMedia

// ---------------------------------------------------------------- CMTime, CMTimeRange e CMTimeMapping ⇄ NSValue

internal let _avmosEncCMTime = "{?=qiIq}"
internal let _avmosEncCMTimeRange = "{?={?=qiIq}{?=qiIq}}"
internal let _avmosEncCMTimeMapping = "{?={?={?=qiIq}{?=qiIq}}{?={?=qiIq}{?=qiIq}}}"

internal func _avmosValor<T>(_ v: T, _ enc: String) -> NSValue {
    var c = v
    return enc.withCString { e in withUnsafeBytes(of: &c) { NSValue(bytes: $0.baseAddress!, objCType: e) } }
}

/// Os bytes do NSValue, se o tipo dele for o esperado (o mesmo @encode, ou o mesmo tamanho quando o NSValue veio
/// sem o @encode exato).
internal func _avmosLerValor<T>(_ v: NSValue, _ enc: String, _ vazio: T) -> T? {
    let t = String(cString: v.objCType)
    guard t == enc else { return nil }
    var r = vazio
    withUnsafeMutableBytes(of: &r) { v.getValue($0.baseAddress!, size: MemoryLayout<T>.size) }
    return r
}

extension CMTime: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> NSValue { _avmosValor(self, _avmosEncCMTime) }

    public static func _forceBridgeFromObjectiveC(_ source: NSValue, result: inout CMTime?) {
        result = _avmosLerValor(source, _avmosEncCMTime, CMTime.invalid)
        precondition(result != nil, "NSValue sem CMTime (objCType \(String(cString: source.objCType)))")
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: NSValue, result: inout CMTime?) -> Bool {
        result = _avmosLerValor(source, _avmosEncCMTime, CMTime.invalid)
        return result != nil
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: NSValue?) -> CMTime {
        guard let s = source else { return CMTime.invalid }
        return _avmosLerValor(s, _avmosEncCMTime, CMTime.invalid) ?? CMTime.invalid
    }
}

extension CMTimeRange: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> NSValue { _avmosValor(self, _avmosEncCMTimeRange) }

    public static func _forceBridgeFromObjectiveC(_ source: NSValue, result: inout CMTimeRange?) {
        result = _avmosLerValor(source, _avmosEncCMTimeRange, CMTimeRange.invalid)
        precondition(result != nil, "NSValue sem CMTimeRange (objCType \(String(cString: source.objCType)))")
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: NSValue, result: inout CMTimeRange?) -> Bool {
        result = _avmosLerValor(source, _avmosEncCMTimeRange, CMTimeRange.invalid)
        return result != nil
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: NSValue?) -> CMTimeRange {
        guard let s = source else { return CMTimeRange.invalid }
        return _avmosLerValor(s, _avmosEncCMTimeRange, CMTimeRange.invalid) ?? CMTimeRange.invalid
    }
}

extension CMTimeMapping: _ObjectiveCBridgeable {
    internal static var _avmosVazio: CMTimeMapping { CMTimeMapping(source: .invalid, target: .invalid) }

    public func _bridgeToObjectiveC() -> NSValue { _avmosValor(self, _avmosEncCMTimeMapping) }

    public static func _forceBridgeFromObjectiveC(_ source: NSValue, result: inout CMTimeMapping?) {
        result = _avmosLerValor(source, _avmosEncCMTimeMapping, _avmosVazio)
        precondition(result != nil, "NSValue sem CMTimeMapping (objCType \(String(cString: source.objCType)))")
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: NSValue, result: inout CMTimeMapping?) -> Bool {
        result = _avmosLerValor(source, _avmosEncCMTimeMapping, _avmosVazio)
        return result != nil
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: NSValue?) -> CMTimeMapping {
        guard let s = source else { return _avmosVazio }
        return _avmosLerValor(s, _avmosEncCMTimeMapping, _avmosVazio) ?? _avmosVazio
    }
}

// ---------------------------------------------------------------- nomes de notificação (valores do macOS)

extension NSNotificationName {
    public static var AVCaptureSessionRuntimeError: NSNotificationName { NSNotificationName(rawValue: "AVCaptureSessionRuntimeErrorNotification"._bridgeToObjectiveC()) }
    public static var AVCaptureSessionDidStartRunning: NSNotificationName { NSNotificationName(rawValue: "AVCaptureSessionDidStartRunningNotification"._bridgeToObjectiveC()) }
    public static var AVCaptureSessionDidStopRunning: NSNotificationName { NSNotificationName(rawValue: "AVCaptureSessionDidStopRunningNotification"._bridgeToObjectiveC()) }
    public static var AVCaptureSessionWasInterrupted: NSNotificationName { NSNotificationName(rawValue: "AVCaptureSessionWasInterruptedNotification"._bridgeToObjectiveC()) }
    public static var AVCaptureSessionInterruptionEnded: NSNotificationName { NSNotificationName(rawValue: "AVCaptureSessionInterruptionEndedNotification"._bridgeToObjectiveC()) }
    public static var AVCaptureInputPortFormatDescriptionDidChange: NSNotificationName {
        NSNotificationName(rawValue: "AVCaptureInputPortFormatDescriptionDidChangeNotification"._bridgeToObjectiveC())
    }
    public static var AVCaptureDeviceWasConnected: NSNotificationName { NSNotificationName(rawValue: "AVCaptureDeviceWasConnectedNotification"._bridgeToObjectiveC()) }
    public static var AVCaptureDeviceWasDisconnected: NSNotificationName { NSNotificationName(rawValue: "AVCaptureDeviceWasDisconnectedNotification"._bridgeToObjectiveC()) }
    public static var AVCaptureDeviceSubjectAreaDidChange: NSNotificationName {
        NSNotificationName(rawValue: "AVCaptureDeviceSubjectAreaDidChangeNotification"._bridgeToObjectiveC())
    }
    public static var AVPlayerItemTimeJumped: NSNotificationName { NSNotificationName(rawValue: "AVPlayerItemTimeJumpedNotification"._bridgeToObjectiveC()) }
    public static var AVPlayerItemDidPlayToEndTime: NSNotificationName { NSNotificationName(rawValue: "AVPlayerItemDidPlayToEndTimeNotification"._bridgeToObjectiveC()) }
    public static var AVPlayerItemFailedToPlayToEndTime: NSNotificationName {
        NSNotificationName(rawValue: "AVPlayerItemFailedToPlayToEndTimeNotification"._bridgeToObjectiveC())
    }
    public static var AVPlayerItemPlaybackStalled: NSNotificationName { NSNotificationName(rawValue: "AVPlayerItemPlaybackStalledNotification"._bridgeToObjectiveC()) }
    public static var AVPlayerItemNewAccessLogEntry: NSNotificationName { NSNotificationName(rawValue: "AVPlayerItemNewAccessLogEntry"._bridgeToObjectiveC()) }
    public static var AVPlayerItemNewErrorLogEntry: NSNotificationName { NSNotificationName(rawValue: "AVPlayerItemNewErrorLogEntry"._bridgeToObjectiveC()) }
    public static var AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChange: NSNotificationName {
        NSNotificationName(rawValue: "AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChange"._bridgeToObjectiveC())
    }
}

// ---------------------------------------------------------------- AVError: o userInfo pelas chaves do AVError.h

extension AVError {
    internal func _avmosInfo(_ chave: String) -> Any? { userInfo[chave] }

    internal func _avmosNumero(_ chave: String) -> NSNumber? { _avmosInfo(chave) as? NSNumber }

    internal func _avmosTempo(_ chave: String) -> CMTime? {
        (_avmosInfo(chave) as? NSValue).flatMap { _avmosLerValor($0, _avmosEncCMTime, CMTime.invalid) }
    }

    internal func _avmosTexto(_ chave: String) -> String? {
        if let s = _avmosInfo(chave) as? String { return s }
        return (_avmosInfo(chave) as? NSString).map { String._unconditionallyBridgeFromObjectiveC($0) }
    }

    @available(swift, obsoleted: 4.2, message: "Use `device: AVCaptureDevice?` instead")
    public var device: String? { _avmosTexto("AVErrorDeviceKey") }

    @available(swift 4.2)
    public var device: AVCaptureDevice? { _avmosInfo("AVErrorDeviceKey") as? AVCaptureDevice }

    public var time: CMTime? { _avmosTempo("AVErrorTimeKey") }

    public var fileSize: Int64? { _avmosNumero("AVErrorFileSizeKey")?.int64Value }

    public var processID: Int? { _avmosNumero("AVErrorPIDKey")?.intValue }

    public var recordingSuccessfullyFinished: Bool? { _avmosNumero("AVErrorRecordingSuccessfullyFinishedKey")?.boolValue }

    @available(swift, obsoleted: 4.2)
    public var mediaType: String? { _avmosTexto("AVErrorMediaTypeKey") }

    @available(swift 4.2)
    public var mediaType: AVMediaType? {
        (_avmosInfo("AVErrorMediaTypeKey") as? NSString).map { AVMediaType(rawValue: $0) }
            ?? (_avmosInfo("AVErrorMediaTypeKey") as? String).map { AVMediaType(rawValue: $0._bridgeToObjectiveC()) }
    }

    public var mediaSubtypes: [Int]? {
        guard let v = _avmosInfo("AVErrorMediaSubTypeKey") else { return nil }
        if let a = v as? [Int] { return a }
        if let a = v as? NSArray {
            return [AnyObject]._unconditionallyBridgeFromObjectiveC(a).compactMap { ($0 as? NSNumber)?.intValue }
        }
        return nil
    }

    @available(swift 4.2)
    public var presentationTimeStamp: CMTime? { _avmosTempo("AVErrorPresentationTimeStampKey") }

    @available(swift 4.2)
    public var persistentTrackID: CMPersistentTrackID? { _avmosNumero("AVErrorPersistentTrackIDKey")?.int32Value }

    @available(swift 4.2)
    public var fileType: AVFileType? {
        (_avmosInfo("AVErrorFileTypeKey") as? NSString).map { AVFileType(rawValue: $0) }
            ?? (_avmosInfo("AVErrorFileTypeKey") as? String).map { AVFileType(rawValue: $0._bridgeToObjectiveC()) }
    }
}
