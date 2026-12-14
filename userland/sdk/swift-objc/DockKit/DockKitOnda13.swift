// mOS — overlay Swift do DockKit (onda 13): os suportes motorizados que seguem o rosto ou o objeto em quadro
// (DockAccessoryManager, DockAccessory e os tipos aninhados), com as declarações do DockKit.swiftinterface do
// MacOSX.sdk. O mOS não tem o serviço de acessórios de dock (nem Bluetooth de acessório MFi com o protocolo do
// DockKit), então nenhum acessório aparece. O comportamento segue o medido no DockKit do Mac (macOS 27.2, sem
// acessório):
//  - DockAccessoryManager.shared.isSystemTrackingEnabled é true;
//  - accessoryStateChanges e setSystemTrackingEnabled(_:) lançam DockKitError.notSupported;
//  - os DockKitError viram NSError do domínio "DockKit.DockKitError", código = posição do caso (0...7), e têm
//    errorDescription (as frases abaixo são as do Mac);
//  - Limits.Limit recusa faixa vazia ou velocidade negativa com .invalidParameter;
//  - Category e FramingMode codificam como {"trackingStand":{}} (o Codable sintetizado);
//  - State.debugDescription é "Docked"/"Undocked" e Category.debugDescription, "TrackingStand".
// Um DockAccessory só nasce do serviço; sem ele, todo comando de um acessório lança .notConnected.
@_exported import DockKit
import AVFoundation
import CoreVideo
import Foundation
import Spatial

// ---------------------------------------------------------------- erros

public enum DockKitError: Error {
    case notSupported
    case notConnected
    case notSupportedByDevice
    case invalidParameter
    case noSubjectFound
    case frameRateTooLow
    case cameraTCCMissing
    case frameRateTooHigh
}

extension DockKitError: LocalizedError {
    public var errorDescription: String? {
        switch self {
        case .notSupported: return "The method isn't supported on a specific platform."
        case .notConnected: return "The dock accessory isn't connected to a device."
        case .notSupportedByDevice: return "The device doesn't support the requested operation."
        case .invalidParameter: return "The supplied parameter is invalid."
        case .noSubjectFound: return "There is no subject in the video frame."
        case .frameRateTooLow: return "The frame rate is too low to track an object."
        case .cameraTCCMissing: return "The camera terms and conditions are missing."
        case .frameRateTooHigh: return "The call rate for the method is too frequent."
        }
    }
}

extension DockKitError: Equatable {}
extension DockKitError: Hashable {}

// ---------------------------------------------------------------- gerenciador

public class DockAccessoryManager: @unchecked Sendable {
    /// o rastreamento do sistema (a câmera do app guia o suporte sem código do app): ligado por padrão
    public var isSystemTrackingEnabled: Bool { _DKEstado.rastreamento }

    /// as mudanças de estado dos acessórios; sem o serviço de dock no sistema, não há fluxo
    public var accessoryStateChanges: DockAccessory.StateChanges {
        get throws { throw DockKitError.notSupported }
    }

    public static let shared = DockAccessoryManager()

    internal init() {}

    /// mudar o rastreamento do sistema passa pelo serviço de dock, que o mOS não tem
    public func setSystemTrackingEnabled(_ isEnabled: Bool) async throws {
        throw DockKitError.notSupported
    }

    @objc deinit {}
}

// os nomes aninhados que a API cita; os tipos C ficam no módulo clang do overlay (include/DockKit_mos.h)
extension AVCaptureDevice {
    public typealias DeviceType = AVCaptureDeviceType
    public typealias Position = AVCaptureDevicePosition
}

internal enum _DKEstado {
    static let rastreamento = true
}

// ---------------------------------------------------------------- sequências assíncronas

/// a fonte das sequências de um acessório: um AsyncStream que o serviço alimentaria
internal struct _DKFluxo<E>: @unchecked Sendable {
    let fluxo: AsyncStream<E>
    init(_ fluxo: AsyncStream<E>) { self.fluxo = fluxo }
}

// ---------------------------------------------------------------- acessório

final public class DockAccessory: @unchecked Sendable, CustomDebugStringConvertible, Equatable, Hashable {
    final public let identifier: DockAccessory.Identifier
    internal let _firmware: String?
    internal let _modelo: String?

    internal init(identifier: DockAccessory.Identifier, firmwareVersion: String?, hardwareModel: String?) {
        self.identifier = identifier
        _firmware = firmwareVersion
        _modelo = hardwareModel
    }

    final public var debugDescription: String {
        "DockAccessory(\(identifier.debugDescription), firmware: \(_firmware ?? "-"), modelo: \(_modelo ?? "-"))"
    }

    final public var firmwareVersion: String? { _firmware }
    final public var hardwareModel: String? { _modelo }

    public struct Identifier: Sendable, CustomDebugStringConvertible, Equatable, Hashable {
        public let category: DockAccessory.Category
        public let name: String
        public let uuid: UUID

        internal init(category: DockAccessory.Category, name: String, uuid: UUID) {
            self.category = category
            self.name = name
            self.uuid = uuid
        }

        public var debugDescription: String { "\(name) (\(category.debugDescription), \(uuid.uuidString))" }

        public static func == (lhs: DockAccessory.Identifier, rhs: DockAccessory.Identifier) -> Bool {
            lhs.category == rhs.category && lhs.name == rhs.name && lhs.uuid == rhs.uuid
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(category)
            hasher.combine(name)
            hasher.combine(uuid)
        }
    }

    public enum CameraOrientation: Sendable, Equatable, Hashable {
        case unknown
        case portrait
        case portraitUpsideDown
        case landscapeRight
        case landscapeLeft
        case faceUp
        case faceDown
        case corrected
    }

    public struct CameraInformation: Sendable {
        public let captureDevice: AVCaptureDevice.DeviceType
        public let cameraPosition: AVCaptureDevice.Position
        public let orientation: DockAccessory.CameraOrientation
        public let cameraIntrinsics: simd_float3x3?
        public let referenceDimensions: CGSize?

        public init(captureDevice: AVCaptureDevice.DeviceType, cameraPosition: AVCaptureDevice.Position,
                    orientation: DockAccessory.CameraOrientation, cameraIntrinsics: simd_float3x3?,
                    referenceDimensions: CGSize?) {
            self.captureDevice = captureDevice
            self.cameraPosition = cameraPosition
            self.orientation = orientation
            self.cameraIntrinsics = cameraIntrinsics
            self.referenceDimensions = referenceDimensions
        }
    }

    public enum State: Sendable, Equatable, Hashable, CustomDebugStringConvertible {
        case undocked
        case docked

        public var debugDescription: String {
            switch self {
            case .undocked: return "Undocked"
            case .docked: return "Docked"
            }
        }
    }

    public enum Category: Codable, Sendable, Equatable, Hashable, CustomDebugStringConvertible {
        case trackingStand

        public var debugDescription: String { "TrackingStand" }
    }

    public struct Observation: Sendable {
        public enum ObservationType: Sendable, Equatable, Hashable {
            case humanFace
            case humanBody
            case object
        }

        public let type: DockAccessory.Observation.ObservationType
        public let identifier: Int
        public let rect: CGRect
        public let faceYawAngle: Measurement<UnitAngle>?

        public init(identifier: Int, type: DockAccessory.Observation.ObservationType, rect: CGRect,
                    faceYawAngle: Measurement<UnitAngle>? = nil) {
            self.identifier = identifier
            self.type = type
            self.rect = rect
            self.faceYawAngle = faceYawAngle
        }
    }

    public struct StateChange: Sendable {
        public let accessory: DockAccessory?
        public let state: DockAccessory.State
        public let trackingButtonEnabled: Bool

        internal init(accessory: DockAccessory?, state: DockAccessory.State, trackingButtonEnabled: Bool) {
            self.accessory = accessory
            self.state = state
            self.trackingButtonEnabled = trackingButtonEnabled
        }
    }

    public struct StateChanges: AsyncSequence {
        public typealias Element = DockAccessory.StateChange
        internal let _fonte: _DKFluxo<Element>
        internal init(_fonte: _DKFluxo<Element>) { self._fonte = _fonte }

        public struct Iterator: AsyncIteratorProtocol {
            internal var _it: AsyncStream<DockAccessory.StateChange>.Iterator
            public mutating func next() async -> DockAccessory.StateChange? { await _it.next() }
            public typealias Element = DockAccessory.StateChange
        }

        public func makeAsyncIterator() -> DockAccessory.StateChanges.Iterator { Iterator(_it: _fonte.fluxo.makeAsyncIterator()) }
        public typealias AsyncIterator = DockAccessory.StateChanges.Iterator
    }

    public struct MotionState: @unchecked Sendable {
        public let angularVelocities: Vector3D
        public let angularPositions: Vector3D
        public let timestamp: TimeInterval
        public let error: (any Error)?

        internal init(angularVelocities: Vector3D, angularPositions: Vector3D, timestamp: TimeInterval, error: (any Error)?) {
            self.angularVelocities = angularVelocities
            self.angularPositions = angularPositions
            self.timestamp = timestamp
            self.error = error
        }
    }

    public struct MotionStates: AsyncSequence {
        public typealias Element = DockAccessory.MotionState
        internal let _fonte: _DKFluxo<Element>
        internal init(_fonte: _DKFluxo<Element>) { self._fonte = _fonte }

        public struct Iterator: AsyncIteratorProtocol {
            internal var _it: AsyncStream<DockAccessory.MotionState>.Iterator
            public mutating func next() async -> DockAccessory.MotionState? { await _it.next() }
            public typealias Element = DockAccessory.MotionState
        }

        public func makeAsyncIterator() -> DockAccessory.MotionStates.Iterator { Iterator(_it: _fonte.fluxo.makeAsyncIterator()) }
        public typealias AsyncIterator = DockAccessory.MotionStates.Iterator
    }

    public enum TrackedSubjectType: Sendable, Equatable {
        case person(DockAccessory.TrackedPerson)
        case object(DockAccessory.TrackedObject)
    }

    public struct TrackedPerson: Equatable, Sendable {
        public var identifier: UUID
        public var rect: CGRect
        public var saliencyRank: Int?
        public var speakingConfidence: Double?
        public var lookingAtCameraConfidence: Double?

        internal init(identifier: UUID, rect: CGRect, saliencyRank: Int?, speakingConfidence: Double?,
                      lookingAtCameraConfidence: Double?) {
            self.identifier = identifier
            self.rect = rect
            self.saliencyRank = saliencyRank
            self.speakingConfidence = speakingConfidence
            self.lookingAtCameraConfidence = lookingAtCameraConfidence
        }

        public static func == (a: DockAccessory.TrackedPerson, b: DockAccessory.TrackedPerson) -> Bool {
            a.identifier == b.identifier && a.rect == b.rect && a.saliencyRank == b.saliencyRank
                && a.speakingConfidence == b.speakingConfidence && a.lookingAtCameraConfidence == b.lookingAtCameraConfidence
        }
    }

    public struct TrackedObject: Equatable, Sendable {
        public var identifier: UUID
        public var rect: CGRect
        public var saliencyRank: Int?

        internal init(identifier: UUID, rect: CGRect, saliencyRank: Int?) {
            self.identifier = identifier
            self.rect = rect
            self.saliencyRank = saliencyRank
        }

        public static func == (a: DockAccessory.TrackedObject, b: DockAccessory.TrackedObject) -> Bool {
            a.identifier == b.identifier && a.rect == b.rect && a.saliencyRank == b.saliencyRank
        }
    }

    public struct TrackingState: Sendable {
        public var time: Date
        public var trackedSubjects: [DockAccessory.TrackedSubjectType]

        internal init(time: Date, trackedSubjects: [DockAccessory.TrackedSubjectType]) {
            self.time = time
            self.trackedSubjects = trackedSubjects
        }

        public var description: String {
            "TrackingState(time: \(time.timeIntervalSince1970), trackedSubjects: \(trackedSubjects.count))"
        }
    }

    public struct TrackingStates: AsyncSequence {
        public typealias Element = DockAccessory.TrackingState
        internal let _fonte: _DKFluxo<Element>
        internal init(_fonte: _DKFluxo<Element>) { self._fonte = _fonte }

        public struct Iterator: AsyncIteratorProtocol {
            internal var _it: AsyncStream<DockAccessory.TrackingState>.Iterator
            public mutating func next() async -> DockAccessory.TrackingState? { await _it.next() }
            public typealias Element = DockAccessory.TrackingState
        }

        public func makeAsyncIterator() -> DockAccessory.TrackingStates.Iterator { Iterator(_it: _fonte.fluxo.makeAsyncIterator()) }
        public typealias AsyncIterator = DockAccessory.TrackingStates.Iterator
    }

    public enum AccessoryEvent: Sendable, Equatable, Hashable {
        case button(id: Int, pressed: Bool)
        case cameraShutter
        case cameraFlip
        case cameraZoom(factor: Double)
    }

    public struct AccessoryEvents: AsyncSequence {
        public typealias Element = DockAccessory.AccessoryEvent
        internal let _fonte: _DKFluxo<Element>
        internal init(_fonte: _DKFluxo<Element>) { self._fonte = _fonte }

        public struct Iterator: AsyncIteratorProtocol {
            internal var _it: AsyncStream<DockAccessory.AccessoryEvent>.Iterator
            public mutating func next() async -> DockAccessory.AccessoryEvent? { await _it.next() }
            public typealias Element = DockAccessory.AccessoryEvent
        }

        public func makeAsyncIterator() -> DockAccessory.AccessoryEvents.Iterator { Iterator(_it: _fonte.fluxo.makeAsyncIterator()) }
        public typealias AsyncIterator = DockAccessory.AccessoryEvents.Iterator
    }

    final public var accessoryEvents: DockAccessory.AccessoryEvents {
        get throws { throw DockKitError.notConnected }
    }

    public enum BatteryChargeState: Sendable, Equatable, Hashable {
        case notCharging
        case charging
        case notChargeable
    }

    public struct BatteryState: Sendable, Equatable, Hashable {
        public let name: String
        public let batteryLevel: Double
        public let lowBattery: Bool
        public let chargeState: DockAccessory.BatteryChargeState

        internal init(name: String, batteryLevel: Double, lowBattery: Bool, chargeState: DockAccessory.BatteryChargeState) {
            self.name = name
            self.batteryLevel = batteryLevel
            self.lowBattery = lowBattery
            self.chargeState = chargeState
        }

        public static func == (a: DockAccessory.BatteryState, b: DockAccessory.BatteryState) -> Bool {
            a.name == b.name && a.batteryLevel == b.batteryLevel && a.lowBattery == b.lowBattery && a.chargeState == b.chargeState
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(name)
            hasher.combine(batteryLevel)
            hasher.combine(lowBattery)
            hasher.combine(chargeState)
        }
    }

    public struct BatteryStates: AsyncSequence {
        public typealias Element = DockAccessory.BatteryState
        internal let _fonte: _DKFluxo<Element>
        internal init(_fonte: _DKFluxo<Element>) { self._fonte = _fonte }

        public struct Iterator: AsyncIteratorProtocol {
            internal var _it: AsyncStream<DockAccessory.BatteryState>.Iterator
            public mutating func next() async -> DockAccessory.BatteryState? { await _it.next() }
            public typealias Element = DockAccessory.BatteryState
        }

        public func makeAsyncIterator() -> DockAccessory.BatteryStates.Iterator { Iterator(_it: _fonte.fluxo.makeAsyncIterator()) }
        public typealias AsyncIterator = DockAccessory.BatteryStates.Iterator
    }

    final public var batteryStates: DockAccessory.BatteryStates {
        get throws { throw DockKitError.notConnected }
    }

    public enum FramingMode: Codable, Sendable, Hashable, Equatable {
        case automatic
        case center
        case left
        case right
    }

    public enum Animation: Sendable, Equatable, Hashable {
        case wakeup
        case yes
        case no
        case kapow
    }

    public struct Limits: Sendable {
        public struct Limit: Sendable {
            public let positionRange: Range<Double>
            public let maximumSpeed: Double

            /// faixa vazia ou velocidade negativa: .invalidParameter (medido no Mac)
            public init(positionRange: Range<Double>, maximumSpeed: Double) throws {
                guard !positionRange.isEmpty, maximumSpeed >= 0, maximumSpeed.isFinite,
                      positionRange.lowerBound.isFinite, positionRange.upperBound.isFinite else {
                    throw DockKitError.invalidParameter
                }
                self.positionRange = positionRange
                self.maximumSpeed = maximumSpeed
            }
        }

        public let yaw: DockAccessory.Limits.Limit?
        public let pitch: DockAccessory.Limits.Limit?
        public let roll: DockAccessory.Limits.Limit?

        public init(yaw: DockAccessory.Limits.Limit?, pitch: DockAccessory.Limits.Limit?, roll: DockAccessory.Limits.Limit?) {
            self.yaw = yaw
            self.pitch = pitch
            self.roll = roll
        }
    }

    /// o enquadramento e a região de interesse que o acessório usa enquanto rastreia (o padrão do sistema)
    final public var framingMode: DockAccessory.FramingMode { .automatic }
    final public var regionOfInterest: CGRect { CGRect(x: 0, y: 0, width: 1, height: 1) }

    final public var motionStates: DockAccessory.MotionStates {
        get throws { throw DockKitError.notConnected }
    }

    final public var trackingStates: DockAccessory.TrackingStates {
        get throws { throw DockKitError.notConnected }
    }

    final public var limits: DockAccessory.Limits {
        get throws { throw DockKitError.notConnected }
    }

    @objc deinit {}

    public static func == (lhs: DockAccessory, rhs: DockAccessory) -> Bool { lhs.identifier == rhs.identifier }

    final public func hash(into hasher: inout Hasher) { hasher.combine(identifier) }

    // ---- comandos: cada um vai ao acessório pelo serviço de dock; sem ele, .notConnected

    @available(*, deprecated, message: "use a versão async")
    final public func setOrientation(_ rotation: Vector3D, duration: Duration = .seconds(0), relative: Bool = false) throws -> Progress {
        throw DockKitError.notConnected
    }

    @available(*, deprecated, message: "use a versão async")
    final public func setOrientation(_ rotation: Rotation3D, duration: Duration = .seconds(0), relative: Bool = false) throws -> Progress {
        throw DockKitError.notConnected
    }

    final public func setOrientation(_ rotation: Vector3D, duration: Duration = .seconds(0), relative: Bool = false) async throws -> Progress {
        throw DockKitError.notConnected
    }

    final public func setOrientation(_ rotation: Rotation3D, duration: Duration = .seconds(0), relative: Bool = false) async throws -> Progress {
        throw DockKitError.notConnected
    }

    final public func setAngularVelocity(_ angularVelocity: Vector3D) async throws {
        throw DockKitError.notConnected
    }

    final public func setLimits(_ limits: DockAccessory.Limits) throws {
        throw DockKitError.notConnected
    }

    final public func track(_ data: [DockAccessory.Observation], cameraInformation: DockAccessory.CameraInformation) async throws {
        throw DockKitError.notConnected
    }

    final public func track(_ data: [DockAccessory.Observation], cameraInformation: DockAccessory.CameraInformation,
                            image: CVPixelBuffer) async throws {
        throw DockKitError.notConnected
    }

    final public func track(_ metadata: [AVMetadataObject], cameraInformation: DockAccessory.CameraInformation) async throws {
        throw DockKitError.notConnected
    }

    final public func track(_ metadata: [AVMetadataObject], cameraInformation: DockAccessory.CameraInformation,
                            image: CVPixelBuffer) async throws {
        throw DockKitError.notConnected
    }

    /// o ponto é em coordenadas unitárias do quadro (0...1)
    final public func selectSubject(at unitPoint: CGPoint) async throws {
        guard (0...1).contains(unitPoint.x), (0...1).contains(unitPoint.y) else { throw DockKitError.invalidParameter }
        throw DockKitError.notConnected
    }

    final public func selectSubjects(_ ids: [UUID]) async throws {
        throw DockKitError.notConnected
    }

    final public func setFramingMode(_ mode: DockAccessory.FramingMode) async throws {
        throw DockKitError.notConnected
    }

    /// a região é em coordenadas unitárias do quadro
    final public func setRegionOfInterest(_ region: CGRect) async throws {
        guard region.minX >= 0, region.minY >= 0, region.maxX <= 1, region.maxY <= 1, !region.isEmpty else {
            throw DockKitError.invalidParameter
        }
        throw DockKitError.notConnected
    }

    final public func animate(motion: DockAccessory.Animation) async throws -> Progress {
        throw DockKitError.notConnected
    }
}
