// mOS — overlay Swift do SensorKit, onda 12: o que o .swiftinterface do SDK publica.
//  O mOS não tem o serviço de sensores do iPhone/Apple Watch (nem a autorização de pesquisa do SensorKit): tudo
//  responde como um aparelho sem autorização. requestAuthorization(for:) falha com SRError.invalidEntitlement (nenhum
//  app tem o direito de pesquisa com.apple.developer.sensorkit aqui), cada SRReader fica em .notDetermined,
//  startRecording/stopRecording e devices falham com SRError.noAuthorization e as sequências de amostras e de
//  registros de remoção terminam com o mesmo erro, sem elementos.
//  Os sensores (SRAmbientLightSensor...) levam o identificador SRSensor* do SDK (sensorkit_consts_sdk.c) no _profile, e
//  as extensões das amostras leem as propriedades ObjC refinadas (__whiteNoise...), como o overlay da Apple.
@_exported import SensorKit
import Foundation
import Observation

internal func _srErro(_ codigo: Int) -> NSError {
    NSError(domain: SRErrorDomain, code: codigo, userInfo: nil)
}

// ---------------------------------------------------------------- autorização

@available(iOS 27.0, macOS 27.0, *)
extension SRAuthorizationStatus {
    /// Sem o serviço de autorização do SensorKit, o pedido falha como num app sem o direito de pesquisa.
    public static func requestAuthorization(for sensors: [any SRDataSensor]) async throws {
        throw _srErro(Int(SRErrorInvalidEntitlement))
    }
}

// ---------------------------------------------------------------- SRReader e SRFetchResponse

@available(iOS 27.0, macOS 27.0, *)
final public class SRReader<Sensor>: Sendable where Sensor: SRDataSensor {
    final public let sensor: Sensor

    /// Nenhum app recebe autorização no mOS: o estado fica em "ainda não decidido".
    final public var authorizationStatus: SRAuthorizationStatus { .notDetermined }

    public init(sensor: Sensor) throws {
        self.sensor = sensor
    }

    final public func startRecording() async throws {
        throw _srErro(Int(SRErrorNoAuthorization))
    }

    final public func stopRecording() async throws {
        throw _srErro(Int(SRErrorNoAuthorization))
    }

    final public func samples(matching request: SRFetchRequest) -> some AsyncSequence<SRFetchResponse<Sensor.Sample>, any Error> {
        AsyncThrowingStream<SRFetchResponse<Sensor.Sample>, any Error> { c in
            c.finish(throwing: _srErro(Int(SRErrorNoAuthorization)))
        }
    }

    final public func deletionRecords(matching request: SRFetchRequest) -> some AsyncSequence<SRFetchResponse<SRDeletionRecord>, any Error> {
        AsyncThrowingStream<SRFetchResponse<SRDeletionRecord>, any Error> { c in
            c.finish(throwing: _srErro(Int(SRErrorNoAuthorization)))
        }
    }

    final public var devices: [SRDevice] {
        get async throws { throw _srErro(Int(SRErrorNoAuthorization)) }
    }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRReader: nonisolated Observation.Observable {
}

@available(iOS 27.0, macOS 27.0, *)
public struct SRFetchResponse<Sample>: @unchecked Sendable {
    internal let _sample: Result<Sample, any Error>
    internal let _timestamp: SRAbsoluteTime
    internal let _sourceDevice: SRSourceDevice?
    internal init(sample: Result<Sample, any Error>, timestamp: SRAbsoluteTime, sourceDevice: SRSourceDevice?) {
        _sample = sample; _timestamp = timestamp; _sourceDevice = sourceDevice
    }
    public var sample: Result<Sample, any Error> { _sample }
    public var timestamp: SRAbsoluteTime { _timestamp }
    public var sourceDevice: SRSourceDevice? { _sourceDevice }
}

// ---------------------------------------------------------------- extensões das amostras

@available(iOS 17.0, macOS 27.0, *)
extension SRPhotoplethysmogramOpticalSample {
    public struct NoiseTerms {
        public let whiteNoise: Double
        public let pinkNoise: Double
        public let backgroundNoise: Double
        public let backgroundNoiseOffset: Double
    }
    /// Os quatro termos de ruído juntos, ou nil se a amostra não tiver algum deles.
    public var noiseTerms: SRPhotoplethysmogramOpticalSample.NoiseTerms? {
        guard let w = __whiteNoise, let p = __pinkNoise, let b = __backgroundNoise, let o = __backgroundNoiseOffset else { return nil }
        return NoiseTerms(whiteNoise: w.doubleValue, pinkNoise: p.doubleValue, backgroundNoise: b.doubleValue,
                          backgroundNoiseOffset: o.doubleValue)
    }
    public var normalizedReflectance: Double? { __normalizedReflectance?.doubleValue }
}

@available(iOS 17.0, macOS 27.0, *)
extension SRWristTemperatureSession {
    public var temperatures: some Sequence<SRWristTemperature> {
        // a classe SRWristTemperature só existe no SensorKit do Mac Catalyst: o elemento vem do enumerador da própria
        // sessão, então a conversão é direta, sem citar a classe no link
        let e = __temperatures
        return AnyIterator<SRWristTemperature> { e.nextObject().map { unsafeBitCast($0 as AnyObject, to: SRWristTemperature.self) } }
    }
}

@available(iOS 17.4, macOS 27.0, *)
extension SRAcousticSettings {
    public var headphoneSafetyAudioLevel: Double? {
        __headphoneSafetyAudioLevel?.doubleValue
    }
}

// ---------------------------------------------------------------- sensores

@available(iOS 27.0, macOS 27.0, *)
public protocol SRDataSensor: Hashable, Sendable {
    associatedtype Sample
    var _profile: _SRDataSensorProfile<Self> { get }
}

/// O que identifica um sensor: o SRSensor do SDK.
@available(iOS 27.0, macOS 27.0, *)
public struct _SRDataSensorProfile<Sensor>: Sendable where Sensor: SRDataSensor {
    internal let _sensor: String
    internal init(_ sensor: SRSensor) { _sensor = sensor.rawValue as String }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRAmbientLightSensor {
    public static var ambientLight: SRAmbientLightSensor { SRAmbientLightSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRAmbientLightSensor: SRDataSensor {
    public typealias Sample = SRAmbientLightSample
    public var _profile: _SRDataSensorProfile<SRAmbientLightSensor>
    public init() { _profile = _SRDataSensorProfile(.ambientLightSensor) }
    public static func == (lhs: SRAmbientLightSensor, rhs: SRAmbientLightSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRVisitsSensor {
    public static var visits: SRVisitsSensor { SRVisitsSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRVisitsSensor: SRDataSensor {
    public typealias Sample = SRVisit
    public var _profile: _SRDataSensorProfile<SRVisitsSensor>
    public init() { _profile = _SRDataSensorProfile(.visits) }
    public static func == (lhs: SRVisitsSensor, rhs: SRVisitsSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRDeviceUsageSensor {
    public static var deviceUsage: SRDeviceUsageSensor { SRDeviceUsageSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRDeviceUsageSensor: SRDataSensor {
    public typealias Sample = SRDeviceUsageReport
    public var _profile: _SRDataSensorProfile<SRDeviceUsageSensor>
    public init() { _profile = _SRDataSensorProfile(.deviceUsageReport) }
    public static func == (lhs: SRDeviceUsageSensor, rhs: SRDeviceUsageSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRMessagesUsageSensor {
    public static var messagesUsage: SRMessagesUsageSensor { SRMessagesUsageSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRMessagesUsageSensor: SRDataSensor {
    public typealias Sample = SRMessagesUsageReport
    public var _profile: _SRDataSensorProfile<SRMessagesUsageSensor>
    public init() { _profile = _SRDataSensorProfile(.messagesUsageReport) }
    public static func == (lhs: SRMessagesUsageSensor, rhs: SRMessagesUsageSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRPhoneUsageSensor {
    public static var phoneUsage: SRPhoneUsageSensor { SRPhoneUsageSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRPhoneUsageSensor: SRDataSensor {
    public typealias Sample = SRPhoneUsageReport
    public var _profile: _SRDataSensorProfile<SRPhoneUsageSensor>
    public init() { _profile = _SRDataSensorProfile(.phoneUsageReport) }
    public static func == (lhs: SRPhoneUsageSensor, rhs: SRPhoneUsageSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SROnWristStateSensor {
    public static var onWristState: SROnWristStateSensor { SROnWristStateSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SROnWristStateSensor: SRDataSensor {
    public typealias Sample = SRWristDetection
    public var _profile: _SRDataSensorProfile<SROnWristStateSensor>
    public init() { _profile = _SRDataSensorProfile(.onWristState) }
    public static func == (lhs: SROnWristStateSensor, rhs: SROnWristStateSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRKeyboardMetricsSensor {
    public static var keyboardMetrics: SRKeyboardMetricsSensor { SRKeyboardMetricsSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRKeyboardMetricsSensor: SRDataSensor {
    public typealias Sample = SRKeyboardMetrics
    public var _profile: _SRDataSensorProfile<SRKeyboardMetricsSensor>
    public init() { _profile = _SRDataSensorProfile(.keyboardMetrics) }
    public static func == (lhs: SRKeyboardMetricsSensor, rhs: SRKeyboardMetricsSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRSiriSpeechMetricsSensor {
    public static var siriSpeechMetrics: SRSiriSpeechMetricsSensor { SRSiriSpeechMetricsSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRSiriSpeechMetricsSensor: SRDataSensor {
    public typealias Sample = SRSpeechMetrics
    public var _profile: _SRDataSensorProfile<SRSiriSpeechMetricsSensor>
    public init() { _profile = _SRDataSensorProfile(.siriSpeechMetrics) }
    public static func == (lhs: SRSiriSpeechMetricsSensor, rhs: SRSiriSpeechMetricsSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRTelephonySpeechMetricsSensor {
    public static var telephonySpeechMetrics: SRTelephonySpeechMetricsSensor { SRTelephonySpeechMetricsSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRTelephonySpeechMetricsSensor: SRDataSensor {
    public typealias Sample = SRSpeechMetrics
    public var _profile: _SRDataSensorProfile<SRTelephonySpeechMetricsSensor>
    public init() { _profile = _SRDataSensorProfile(.telephonySpeechMetrics) }
    public static func == (lhs: SRTelephonySpeechMetricsSensor, rhs: SRTelephonySpeechMetricsSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRMediaEventsSensor {
    public static var mediaEvents: SRMediaEventsSensor { SRMediaEventsSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRMediaEventsSensor: SRDataSensor {
    public typealias Sample = SRMediaEvent
    public var _profile: _SRDataSensorProfile<SRMediaEventsSensor>
    public init() { _profile = _SRDataSensorProfile(.mediaEvents) }
    public static func == (lhs: SRMediaEventsSensor, rhs: SRMediaEventsSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRWristTemperatureSensor {
    public static var wristTemperature: SRWristTemperatureSensor { SRWristTemperatureSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRWristTemperatureSensor: SRDataSensor {
    public typealias Sample = SRWristTemperatureSession
    public var _profile: _SRDataSensorProfile<SRWristTemperatureSensor>
    public init() { _profile = _SRDataSensorProfile(.wristTemperature) }
    public static func == (lhs: SRWristTemperatureSensor, rhs: SRWristTemperatureSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRFaceMetricsSensor {
    public static var faceMetrics: SRFaceMetricsSensor { SRFaceMetricsSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRFaceMetricsSensor: SRDataSensor {
    public typealias Sample = SRFaceMetrics
    public var _profile: _SRDataSensorProfile<SRFaceMetricsSensor>
    public init() { _profile = _SRDataSensorProfile(.faceMetrics) }
    public static func == (lhs: SRFaceMetricsSensor, rhs: SRFaceMetricsSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRAcousticSettingsSensor {
    public static var acousticSettings: SRAcousticSettingsSensor { SRAcousticSettingsSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRAcousticSettingsSensor: SRDataSensor {
    public typealias Sample = SRAcousticSettings
    public var _profile: _SRDataSensorProfile<SRAcousticSettingsSensor>
    public init() { _profile = _SRDataSensorProfile(.acousticSettings) }
    public static func == (lhs: SRAcousticSettingsSensor, rhs: SRAcousticSettingsSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRSleepSessionsSensor {
    public static var sleepSessions: SRSleepSessionsSensor { SRSleepSessionsSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRSleepSessionsSensor: SRDataSensor {
    public typealias Sample = SRSleepSession
    public var _profile: _SRDataSensorProfile<SRSleepSessionsSensor>
    public init() { _profile = _SRDataSensorProfile(.sleepSessions) }
    public static func == (lhs: SRSleepSessionsSensor, rhs: SRSleepSessionsSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRPedometerDataSensor {
    public static var pedometerData: SRPedometerDataSensor { SRPedometerDataSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRPedometerDataSensor: SRDataSensor {
    public typealias Sample = CMPedometerData
    public var _profile: _SRDataSensorProfile<SRPedometerDataSensor>
    public init() { _profile = _SRDataSensorProfile(.pedometerData) }
    public static func == (lhs: SRPedometerDataSensor, rhs: SRPedometerDataSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRHeartRateSensor {
    public static var heartRate: SRHeartRateSensor { SRHeartRateSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRHeartRateSensor: SRDataSensor {
    public typealias Sample = CMHighFrequencyHeartRateData
    public var _profile: _SRDataSensorProfile<SRHeartRateSensor>
    public init() { _profile = _SRDataSensorProfile(.heartRate) }
    public static func == (lhs: SRHeartRateSensor, rhs: SRHeartRateSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SROdometerSensor {
    public static var odometer: SROdometerSensor { SROdometerSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SROdometerSensor: SRDataSensor {
    public typealias Sample = CMOdometerData
    public var _profile: _SRDataSensorProfile<SROdometerSensor>
    public init() { _profile = _SRDataSensorProfile(.odometer) }
    public static func == (lhs: SROdometerSensor, rhs: SROdometerSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRRotationRateSensor {
    public static var rotationRate: SRRotationRateSensor { SRRotationRateSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRRotationRateSensor: SRDataSensor {
    public typealias Sample = [CMRecordedRotationRateData]
    public var _profile: _SRDataSensorProfile<SRRotationRateSensor>
    public init() { _profile = _SRDataSensorProfile(.rotationRate) }
    public static func == (lhs: SRRotationRateSensor, rhs: SRRotationRateSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRAccelerometerSensor {
    public static var accelerometer: SRAccelerometerSensor { SRAccelerometerSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRAccelerometerSensor: SRDataSensor {
    public typealias Sample = [CMRecordedAccelerometerData]
    public var _profile: _SRDataSensorProfile<SRAccelerometerSensor>
    public init() { _profile = _SRDataSensorProfile(.accelerometer) }
    public static func == (lhs: SRAccelerometerSensor, rhs: SRAccelerometerSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRAmbientPressureSensor {
    public static var ambientPressure: SRAmbientPressureSensor { SRAmbientPressureSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRAmbientPressureSensor: SRDataSensor {
    public typealias Sample = [CMRecordedPressureData]
    public var _profile: _SRDataSensorProfile<SRAmbientPressureSensor>
    public init() { _profile = _SRDataSensorProfile(.ambientPressure) }
    public static func == (lhs: SRAmbientPressureSensor, rhs: SRAmbientPressureSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRElectrocardiogramSensor {
    public static var electrocardiogram: SRElectrocardiogramSensor { SRElectrocardiogramSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRElectrocardiogramSensor: SRDataSensor {
    public typealias Sample = [SRElectrocardiogramSample]
    public var _profile: _SRDataSensorProfile<SRElectrocardiogramSensor>
    public init() { _profile = _SRDataSensorProfile(.electrocardiogram) }
    public static func == (lhs: SRElectrocardiogramSensor, rhs: SRElectrocardiogramSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRPhotoplethysmogramSensor {
    public static var photoplethysmogram: SRPhotoplethysmogramSensor { SRPhotoplethysmogramSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRPhotoplethysmogramSensor: SRDataSensor {
    public typealias Sample = [SRPhotoplethysmogramSample]
    public var _profile: _SRDataSensorProfile<SRPhotoplethysmogramSensor>
    public init() { _profile = _SRDataSensorProfile(.photoplethysmogram) }
    public static func == (lhs: SRPhotoplethysmogramSensor, rhs: SRPhotoplethysmogramSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRHeadphoneMotionSensor {
    public static var headphoneMotion: SRHeadphoneMotionSensor { SRHeadphoneMotionSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRHeadphoneMotionSensor: SRDataSensor {
    public typealias Sample = [CMRecordedDeviceMotion]
    public var _profile: _SRDataSensorProfile<SRHeadphoneMotionSensor>
    public init() { _profile = _SRDataSensorProfile(.headphoneMotion) }
    public static func == (lhs: SRHeadphoneMotionSensor, rhs: SRHeadphoneMotionSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 27.0, macOS 27.0, *)
extension SRDataSensor where Self == SRHeadphoneSettingsSensor {
    public static var headphoneSettings: SRHeadphoneSettingsSensor { SRHeadphoneSettingsSensor() }
}
@available(iOS 27.0, macOS 27.0, *)
public struct SRHeadphoneSettingsSensor: SRDataSensor {
    public typealias Sample = SRHeadphoneSettings
    public var _profile: _SRDataSensorProfile<SRHeadphoneSettingsSensor>
    public init() { _profile = _SRDataSensorProfile(.headphoneSettings) }
    public static func == (lhs: SRHeadphoneSettingsSensor, rhs: SRHeadphoneSettingsSensor) -> Bool { lhs._profile._sensor == rhs._profile._sensor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_profile._sensor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}
