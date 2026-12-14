// mOS — overlay Swift do WiFiAware, onda 12: erros (WAError), capacidades, dispositivos pareados, serviços
// declarados no Info.plist e os relatórios de desempenho, com as declarações do WiFiAware.swiftinterface do SDK.
// O mOS não tem rádio Wi-Fi Aware (NAN): WACapabilities não lista .wifiAware, os limites são zero e não há
// dispositivo pareado, como num aparelho sem o recurso. Os serviços vêm da chave WiFiAwareServices do Info.plist do
// app, como no sistema da Apple. No SDK estes tipos são só de iOS; aqui ficam sem o @available(macOS, unavailable).
import Foundation

internal func _waNS(_ s: String) -> NSString { s._bridgeToObjectiveC() }
internal func _waStr(_ s: NSString) -> String { String._unconditionallyBridgeFromObjectiveC(s) }

// ---------------------------------------------------------------- WAError

public enum WAError: Error, LocalizedError, Sendable, Codable {
    case error(WAError.ErrorDetails)
    public struct ErrorDetails: Sendable, Codable {
        internal var codigo: Int
        internal init(codigo: Int) { self.codigo = codigo }
    }

    case wifiAwareUnsupported(WAError.WiFiAwareUnsupportedDetails)
    public struct WiFiAwareUnsupportedDetails: Sendable, Codable {
        internal var motivo: String
        internal init(motivo: String = "este dispositivo não tem rádio Wi-Fi Aware") { self.motivo = motivo }
    }

    case entitlementMissing(WAError.EntitlementMissingDetails)
    public struct EntitlementMissingDetails: Sendable, Codable {
        internal var entitlement: String
        internal init(entitlement: String = "com.apple.developer.wifi-aware") { self.entitlement = entitlement }
    }

    case noRadioResources(WAError.NoRadioResourcesDetails)
    public struct NoRadioResourcesDetails: Sendable, Codable {
        internal init() {}
    }

    case serviceNotDeclared(WAError.ServiceNotDeclaredDetails)
    public struct ServiceNotDeclaredDetails: Sendable, Codable {
        internal var servico: String?
        internal init(servico: String? = nil) { self.servico = servico }
    }

    case serviceAlreadySubscribing(WAError.ServiceAlreadySubscribingDetails)
    public struct ServiceAlreadySubscribingDetails: Sendable, Codable {
        internal var servico: String?
        internal init(servico: String? = nil) { self.servico = servico }
    }

    case serviceAlreadyPublishing(WAError.ServiceAlreadyPublishingDetails)
    public struct ServiceAlreadyPublishingDetails: Sendable, Codable {
        internal var servico: String?
        internal init(servico: String? = nil) { self.servico = servico }
    }

    case noPairedDevices(WAError.NoPairedDevicesDetails)
    public struct NoPairedDevicesDetails: Sendable, Codable {
        internal init() {}
    }

    case deviceInvalid(WAError.DeviceInvalidDetails)
    public struct DeviceInvalidDetails: Sendable, Codable {
        internal var dispositivo: UInt64?
        internal init(dispositivo: UInt64? = nil) { self.dispositivo = dispositivo }
    }

    case deviceNoLongerAvailable(WAError.DeviceNoLongerAvailableDetails)
    public struct DeviceNoLongerAvailableDetails: Sendable, Codable {
        internal var dispositivo: UInt64?
        internal init(dispositivo: UInt64? = nil) { self.dispositivo = dispositivo }
    }

    case publisherTimeout(WAError.PublisherTimeoutDetails)
    public struct PublisherTimeoutDetails: Sendable, Codable {
        internal init() {}
    }

    case subscriberTimeout(WAError.SubscriberTimeoutDetails)
    public struct SubscriberTimeoutDetails: Sendable, Codable {
        internal init() {}
    }

    case connectionFailed(WAError.ConnectionFailedDetails)
    public struct ConnectionFailedDetails: Sendable, Codable {
        internal init() {}
    }

    case connectionIdleTimeout(WAError.ConnectionIdleTimeoutDetails)
    public struct ConnectionIdleTimeoutDetails: Sendable, Codable {
        internal init() {}
    }

    case connectionTerminated(WAError.ConnectionTerminatedDetails)
    public struct ConnectionTerminatedDetails: Sendable, Codable {
        internal init() {}
    }

    public var errorDescription: String? {
        switch self {
        case .error(let d): return "Erro de Wi-Fi Aware (\(d.codigo))."
        case .wifiAwareUnsupported: return "Este dispositivo não é compatível com Wi-Fi Aware."
        case .entitlementMissing(let d): return "Falta o entitlement \(d.entitlement)."
        case .noRadioResources: return "O rádio Wi-Fi não tem recursos livres para Wi-Fi Aware."
        case .serviceNotDeclared(let d): return "O serviço \(d.servico ?? "") não está declarado em WiFiAwareServices."
        case .serviceAlreadySubscribing: return "O serviço já está assinando."
        case .serviceAlreadyPublishing: return "O serviço já está publicando."
        case .noPairedDevices: return "Não há dispositivos pareados."
        case .deviceInvalid: return "O dispositivo é inválido."
        case .deviceNoLongerAvailable: return "O dispositivo não está mais disponível."
        case .publisherTimeout: return "A publicação expirou."
        case .subscriberTimeout: return "A assinatura expirou."
        case .connectionFailed: return "A conexão falhou."
        case .connectionIdleTimeout: return "A conexão ficou ociosa por tempo demais."
        case .connectionTerminated: return "A conexão foi encerrada."
        }
    }

    /// o código de nw_error_domain_wifi_aware (Network/error.h aponta para os erros do WiFiAware). A tabela da Apple
    /// não é pública: o mOS numera na ordem dos casos do .swiftinterface, a partir de 1; outro código vira .error
    internal init(_codigo c: Int32) {
        switch c {
        case 1: self = .wifiAwareUnsupported(.init())
        case 2: self = .entitlementMissing(.init())
        case 3: self = .noRadioResources(.init())
        case 4: self = .serviceNotDeclared(.init())
        case 5: self = .serviceAlreadySubscribing(.init())
        case 6: self = .serviceAlreadyPublishing(.init())
        case 7: self = .noPairedDevices(.init())
        case 8: self = .deviceInvalid(.init())
        case 9: self = .deviceNoLongerAvailable(.init())
        case 10: self = .publisherTimeout(.init())
        case 11: self = .subscriberTimeout(.init())
        case 12: self = .connectionFailed(.init())
        case 13: self = .connectionIdleTimeout(.init())
        case 14: self = .connectionTerminated(.init())
        default: self = .error(.init(codigo: Int(c)))
        }
    }
}

// ---------------------------------------------------------------- WACapabilities

public struct WACapabilities: Sendable {
    public enum Feature: Sendable, Hashable, Equatable, CaseIterable, Codable {
        case wifiAware
    }

    // o mOS não tem driver de Wi-Fi Aware (NAN): nenhum rádio de kernel/wifi anuncia o recurso. Num aparelho sem
    // ele o sistema responde o conjunto vazio e os limites zero, e é o que vale aqui
    public static var supportedFeatures: Set<WACapabilities.Feature> { [] }
    public static var maximumConnectableDevices: Int { 0 }
    public static var maximumPublishableServices: Int { 0 }
    public static var maximumSubscribableServices: Int { 0 }
}

// ---------------------------------------------------------------- WAPairedDevice

public struct WAPairedDevice: Sendable, Identifiable, Equatable, Hashable, CustomStringConvertible, Codable {
    public typealias Devices = [WAPairedDevice.ID: WAPairedDevice]

    /// os dispositivos pareados pelo DeviceDiscoveryUI; sem rádio não há pareamento
    internal static func _pareados() -> Devices { [:] }

    public static var allDevices: WAPairedDevice.DevicesSequence { DevicesSequence(_filtro: nil) }

    public static func allDevices(matching: Predicate<WAPairedDevice>) -> WAPairedDevice.DevicesSequence {
        DevicesSequence(_filtro: matching)
    }

    public typealias ID = UInt64
    public let id: WAPairedDevice.ID
    public let name: String?
    public let pairingInfo: WAPairedDevice.PairingInfo?

    internal init(id: ID, name: String?, pairingInfo: PairingInfo?) {
        self.id = id
        self.name = name
        self.pairingInfo = pairingInfo
    }

    public var description: String {
        var s = "WAPairedDevice(id: \(id)"
        if let name { s += ", name: \(name)" }
        if let pairingInfo { s += ", \(pairingInfo)" }
        return s + ")"
    }

    public struct PairingInfo: Sendable, Equatable, Hashable, CustomStringConvertible, Codable {
        public let pairingName: String
        public let vendorName: String
        public let modelName: String

        internal init(pairingName: String, vendorName: String, modelName: String) {
            self.pairingName = pairingName
            self.vendorName = vendorName
            self.modelName = modelName
        }

        public var description: String { "\(pairingName) (\(vendorName) \(modelName))" }
    }

    public struct DevicesSequence: AsyncSequence {
        public typealias Element = WAPairedDevice.Devices
        internal let _filtro: Predicate<WAPairedDevice>?

        internal func _agora() throws -> Element {
            let todos = WAPairedDevice._pareados()
            guard let f = _filtro else { return todos }
            var r: Element = [:]
            for (k, d) in todos where try f.evaluate(d) { r[k] = d }
            return r
        }

        /// os dispositivos pareados agora
        public func current() async throws -> WAPairedDevice.DevicesSequence.Element? { try _agora() }

        public func makeAsyncIterator() -> WAPairedDevice.DevicesSequence.AsyncIterator { AsyncIterator(self) }

        @_hasMissingDesignatedInitializers
        public class AsyncIterator: AsyncIteratorProtocol {
            public typealias Element = WAPairedDevice.Devices
            public typealias Failure = Error
            internal let _seq: DevicesSequence
            internal var _entregou = false

            internal init(_ s: DevicesSequence) { _seq = s }

            /// a primeira volta entrega o conjunto atual; como sem rádio o conjunto não muda, a sequência termina aí
            public func next() async throws -> WAPairedDevice.DevicesSequence.AsyncIterator.Element? {
                if _entregou { return nil }
                _entregou = true
                return try _seq._agora()
            }
        }

        @_implements(_Concurrency.AsyncSequence, Failure) public typealias __AsyncSequence_Failure = any Error
    }
}

// ---------------------------------------------------------------- serviços

public protocol WAService: CustomStringConvertible, Decodable, Encodable, Hashable, Identifiable, Sendable {
    static var allServices: [String: Self] { get }
    var name: String { get }
}

/// a chave WiFiAwareServices do Info.plist: nome do serviço -> dicionário com Publishable e/ou Subscribable
internal func _waServicosDeclarados(_ papel: String) -> [String] {
    guard let d = Bundle.main.object(forInfoDictionaryKey: _waNS("WiFiAwareServices")) as? NSDictionary else { return [] }
    var r: [String] = []
    let e = d.keyEnumerator()
    while let k = e.nextObject() {
        guard let nome = k as? NSString, let cfg = d.object(forKey: nome) as? NSDictionary else { continue }
        if cfg.object(forKey: _waNS(papel)) != nil { r.append(_waStr(nome)) }
    }
    return r.sorted()
}

public struct WAPublishableService: WAService {
    public static var allServices: [WAPublishableService.ID: WAPublishableService] {
        var r: [ID: WAPublishableService] = [:]
        for n in _waServicosDeclarados("Publishable") { r[n] = WAPublishableService(name: n) }
        return r
    }

    public typealias ID = String
    public var id: WAPublishableService.ID { name }
    public let name: String

    internal init(name: String) { self.name = name }

    public var description: String { "WAPublishableService(\(name))" }
}

public struct WASubscribableService: WAService {
    public static var allServices: [WASubscribableService.ID: WASubscribableService] {
        var r: [ID: WASubscribableService] = [:]
        for n in _waServicosDeclarados("Subscribable") { r[n] = WASubscribableService(name: n) }
        return r
    }

    public typealias ID = String
    public var id: WASubscribableService.ID { name }
    public let name: String

    internal init(name: String) { self.name = name }

    public var description: String { "WASubscribableService(\(name))" }
}

// ---------------------------------------------------------------- desempenho

public enum WAPerformanceMode: Sendable, Equatable, Hashable, CaseIterable, Codable {
    case bulk
    case realtime
}

public enum WAAccessCategory: Sendable, Equatable, Hashable, CaseIterable, Codable {
    case bestEffort
    case background
    case interactiveVideo
    case interactiveVoice
}

public struct WAPerformanceReport: Sendable, Codable {
    public let timestamp: Date
    public let localTimestamp: ContinuousClock.Instant
    public let throughputCeiling: Double?
    public let throughputCapacity: Double?

    /// capacidade / teto, quando os dois existem e o teto é positivo
    public var throughputCapacityRatio: Double? {
        guard let c = throughputCapacity, let t = throughputCeiling, t > 0 else { return nil }
        return c / t
    }

    public let transmitLatency: [WAAccessCategory: WAPerformanceReport.TransmitLatencyMetrics]
    public let signalStrength: Double?

    public struct TransmitLatencyMetrics: Sendable, Codable {
        public let accessCategory: WAAccessCategory
        public let average: Duration?

        internal init(accessCategory: WAAccessCategory, average: Duration?) {
            self.accessCategory = accessCategory
            self.average = average
        }
    }

    internal init(timestamp: Date, localTimestamp: ContinuousClock.Instant, throughputCeiling: Double?,
                  throughputCapacity: Double?, transmitLatency: [WAAccessCategory: TransmitLatencyMetrics],
                  signalStrength: Double?) {
        self.timestamp = timestamp
        self.localTimestamp = localTimestamp
        self.throughputCeiling = throughputCeiling
        self.throughputCapacity = throughputCapacity
        self.transmitLatency = transmitLatency
        self.signalStrength = signalStrength
    }
}

public struct WAPerformanceForecast: Sendable {
    public let timestamp: Date
    public let localTimestamp: ContinuousClock.Instant
    public let signalStrength: Double?
    public let localThroughputCeiling: Double?
    public let localThroughputCapacity: Double?
    public let localThroughputCapacityRatio: Double?
    public let localInfrastructureThroughputCapacityRatio: Double?
    public let unavailabilityLatencyCeiling: Duration?

    internal init(timestamp: Date, localTimestamp: ContinuousClock.Instant, signalStrength: Double?,
                  localThroughputCeiling: Double?, localThroughputCapacity: Double?,
                  localInfrastructureThroughputCapacityRatio: Double?, unavailabilityLatencyCeiling: Duration?) {
        self.timestamp = timestamp
        self.localTimestamp = localTimestamp
        self.signalStrength = signalStrength
        self.localThroughputCeiling = localThroughputCeiling
        self.localThroughputCapacity = localThroughputCapacity
        if let c = localThroughputCapacity, let t = localThroughputCeiling, t > 0 {
            localThroughputCapacityRatio = c / t
        } else {
            localThroughputCapacityRatio = nil
        }
        self.localInfrastructureThroughputCapacityRatio = localInfrastructureThroughputCapacityRatio
        self.unavailabilityLatencyCeiling = unavailabilityLatencyCeiling
    }
}
