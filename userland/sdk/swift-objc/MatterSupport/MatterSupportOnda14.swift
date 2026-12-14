// mOS — overlay Swift do MatterSupport (onda 14): o pedido de adicionar acessório Matter (topologia, casas, cômodos,
// critérios de exibição, código de configuração), o tratador base da extensão de ecossistema e os tipos de rede
// (resultados de varredura Wi-Fi e Thread, associação de rede, credencial do dispositivo), com as declarações do
// MatterSupport.swiftinterface do SDK.
//
// No macOS o perform() abre o fluxo de configuração do sistema, que fala com o HomeKit e com a extensão do
// ecossistema do app. Num Mac esse fluxo não existe (isSupported é false) e o perform() lança o erro do MatterSupport
// (com.apple.MatterSupport, código 1) com o erro do HomeKit por baixo (HMErrorDomain 48), como o mOS faz aqui.
// Os tipos de valor são completos, com a mesma codificação JSON do macOS (conferida no Mac), menos o MTRSetupPayload:
// o macOS o leva arquivado pelo NSKeyedArchiver; o mOS o leva pelo texto do código QR ("MT:...") e, ao decodificar,
// aceita os dois (o arquivo do macOS só volta se o MTRSetupPayload do libSystem souber se desarquivar).
// O tratador base responde como um ecossistema sem casa nem cômodos: aceita a credencial, deixa o sistema escolher a
// rede Wi-Fi/Thread e recusa comissionar (cabe à subclasse do app).
import Foundation

// MARK: - o pedido

public struct MatterAddDeviceRequest {
    /// O fluxo de adicionar acessório Matter do sistema não existe no Mac (nem no mOS).
    public static var isSupported: Bool { _MSFluxo.disponivel }

    public var topology: Topology
    public var setupPayload: MTRSetupPayload?
    public var showDeviceCriteria: DeviceCriteria
    public var shouldScanNetworks: Bool

    public init(topology: Topology, setupPayload: MTRSetupPayload? = nil, showing deviceCriteria: DeviceCriteria = .allDevices) {
        self.init(topology: topology, setupPayload: setupPayload, showing: deviceCriteria, shouldScanNetworks: true)
    }

    public init(topology: Topology, setupPayload: MTRSetupPayload? = nil, showing deviceCriteria: DeviceCriteria = .allDevices,
                shouldScanNetworks: Bool = true) {
        self.topology = topology
        self.setupPayload = setupPayload
        self.showDeviceCriteria = deviceCriteria
        self.shouldScanNetworks = shouldScanNetworks
    }

    /// Abre o fluxo de configuração do sistema. Sem ele, lança o erro do MatterSupport com o do HomeKit por baixo.
    public func perform() async throws {
        guard _MSFluxo.disponivel else { throw _MSFluxo.erroSemFluxo() }
    }
}

/// o fluxo de configuração de acessórios do sistema (HomeKit): ausente no Mac e no mOS
internal enum _MSFluxo {
    static var disponivel: Bool { false }

    static func erroSemFluxo() -> NSError {
        let homekit = NSError(domain: "HMErrorDomain", code: 48, userInfo: nil)   // HMErrorCodeNotSupported... no Mac
        return NSError(domain: "com.apple.MatterSupport", code: 1, userInfo: [NSUnderlyingErrorKey: homekit])
    }
}

extension MatterAddDeviceRequest: Hashable {
    public static func == (a: MatterAddDeviceRequest, b: MatterAddDeviceRequest) -> Bool {
        a.topology == b.topology && a.showDeviceCriteria == b.showDeviceCriteria
            && a.shouldScanNetworks == b.shouldScanNetworks && a.setupPayload == b.setupPayload
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(topology)
        hasher.combine(showDeviceCriteria)
        hasher.combine(shouldScanNetworks)
        hasher.combine(setupPayload)
    }
}

extension MatterAddDeviceRequest: @unchecked Sendable {}

extension MatterAddDeviceRequest: Codable {
    private enum Chaves: String, CodingKey { case topology, setupPayload, showDeviceCriteria, shouldScanNetworks }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: Chaves.self)
        topology = try c.decode(Topology.self, forKey: .topology)
        showDeviceCriteria = try c.decodeIfPresent(DeviceCriteria.self, forKey: .showDeviceCriteria) ?? .allDevices
        shouldScanNetworks = try c.decodeIfPresent(Bool.self, forKey: .shouldScanNetworks) ?? true
        if let texto = try? c.decodeIfPresent(String.self, forKey: .setupPayload) {
            setupPayload = try? MTRSetupPayload(onboardingPayload: texto._bridgeToObjectiveC())
        } else if let d = try c.decodeIfPresent(Data.self, forKey: .setupPayload) {
            setupPayload = try NSKeyedUnarchiver.unarchivedObject(ofClass: MTRSetupPayload.self, from: d)
        } else {
            setupPayload = nil
        }
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: Chaves.self)
        try c.encode(topology, forKey: .topology)
        if let p = setupPayload {
            // o texto do código QR guarda o código inteiro (o MTRSetupPayload do libSystem não se arquiva)
            if let qr = p.qrCodeString() { try c.encode(qr as String, forKey: .setupPayload) }
        }
        try c.encode(showDeviceCriteria, forKey: .showDeviceCriteria)
        try c.encode(shouldScanNetworks, forKey: .shouldScanNetworks)
    }
}

extension MatterAddDeviceRequest {
    public struct Room: Hashable, Codable, Sendable {
        public var displayName: String
        public init(displayName: String) { self.displayName = displayName }
    }

    public struct Home: Hashable, Codable, Sendable {
        public var displayName: String
        public init(displayName: String) { self.displayName = displayName }
    }

    public struct Topology: Hashable, Codable, Sendable {
        public var ecosystemName: String
        public var homes: [Home]
        public init(ecosystemName: String, homes: [Home]) {
            self.ecosystemName = ecosystemName
            self.homes = homes
        }
    }

    /// Os acessórios que o fluxo mostra. A codificação é a sintetizada pelo Swift ({"vendorID":{"_0":1}}), como no macOS.
    public enum DeviceCriteria: Hashable, Codable, Sendable {
        case allDevices
        indirect case any(_: [DeviceCriteria])
        indirect case all(_: [DeviceCriteria])
        indirect case not(_: DeviceCriteria)
        case commissioningID(_: UUID)
        case vendorID(_: Int)
        case productID(_: Int)
        case serialNumber(_: String)
        case fabricNode(rootPublicKey: Data, nodeID: UInt64)
    }
}

// MARK: - o tratador da extensão de ecossistema

@objc open class MatterAddDeviceExtensionRequestHandler: NSObject {
    private var _configurados: [(nome: String, comodo: MatterAddDeviceRequest.Room?)] = []

    /// Valida a credencial de atestação do dispositivo; o tratador base aceita qualquer credencial que traga o
    /// certificado de atestação do dispositivo (sem ele não há o que validar).
    open func validateDeviceCredential(_ deviceCredential: DeviceCredential) async throws {
        guard !deviceCredential.deviceAttestationCertificate.isEmpty else { throw _MSFluxo.erroSemFluxo() }
    }

    /// Escolhe a rede Wi-Fi do acessório; o tratador base deixa o sistema usar a rede dele.
    open func selectWiFiNetwork(from wifiScanResults: [WiFiScanResult]) async throws -> WiFiNetworkAssociation {
        .defaultSystemNetwork
    }

    /// Escolhe a rede Thread do acessório; o tratador base deixa o sistema usar a rede dele.
    open func selectThreadNetwork(from threadScanResults: [ThreadScanResult]) async throws -> ThreadNetworkAssociation {
        .defaultSystemNetwork
    }

    /// Comissiona o acessório no ecossistema do app. Cabe à subclasse: o tratador base não tem ecossistema e recusa.
    open func commissionDevice(in home: MatterAddDeviceRequest.Home?, onboardingPayload: String, commissioningID: UUID) async throws {
        throw _MSFluxo.erroSemFluxo()
    }

    /// Os cômodos da casa; o tratador base não tem nenhum.
    open func rooms(in home: MatterAddDeviceRequest.Home?) async -> [MatterAddDeviceRequest.Room] {
        []
    }

    /// Recebe o nome e o cômodo escolhidos para o acessório; o tratador base só os guarda.
    open func configureDevice(named name: String, in room: MatterAddDeviceRequest.Room?) async {
        _configurados.append((name, room))
    }

    @objc override dynamic public init() { super.init() }
    @objc deinit {}
}

extension MatterAddDeviceExtensionRequestHandler {
    public struct WiFiNetworkAssociation: Hashable, Codable, Sendable {
        internal enum _Detalhes: Hashable, Codable, Sendable {
            case defaultSystemNetwork
            case network(ssid: Data, credentials: Data)
        }
        internal let associationDetails: _Detalhes

        public static var defaultSystemNetwork: WiFiNetworkAssociation { .init(associationDetails: .defaultSystemNetwork) }
        public static func network(ssid: Data, credentials: Data) -> WiFiNetworkAssociation {
            .init(associationDetails: .network(ssid: ssid, credentials: credentials))
        }

        public static func == (a: WiFiNetworkAssociation, b: WiFiNetworkAssociation) -> Bool {
            a.associationDetails == b.associationDetails
        }
        public func hash(into hasher: inout Hasher) { hasher.combine(associationDetails) }

        private enum Chaves: String, CodingKey { case associationDetails }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: Chaves.self)
            try c.encode(associationDetails, forKey: .associationDetails)
        }
        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: Chaves.self)
            associationDetails = try c.decode(_Detalhes.self, forKey: .associationDetails)
        }
        internal init(associationDetails: _Detalhes) { self.associationDetails = associationDetails }
    }

    public struct ThreadNetworkAssociation: Hashable, Codable, Sendable {
        internal enum _Detalhes: Hashable, Codable, Sendable {
            case defaultSystemNetwork
            case network(extendedPANID: UInt64)
        }
        internal let associationDetails: _Detalhes

        public static var defaultSystemNetwork: ThreadNetworkAssociation { .init(associationDetails: .defaultSystemNetwork) }
        public static func network(extendedPANID: UInt64) -> ThreadNetworkAssociation {
            .init(associationDetails: .network(extendedPANID: extendedPANID))
        }

        public static func == (a: ThreadNetworkAssociation, b: ThreadNetworkAssociation) -> Bool {
            a.associationDetails == b.associationDetails
        }
        public func hash(into hasher: inout Hasher) { hasher.combine(associationDetails) }

        private enum Chaves: String, CodingKey { case associationDetails }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: Chaves.self)
            try c.encode(associationDetails, forKey: .associationDetails)
        }
        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: Chaves.self)
            associationDetails = try c.decode(_Detalhes.self, forKey: .associationDetails)
        }
        internal init(associationDetails: _Detalhes) { self.associationDetails = associationDetails }
    }

    public struct ThreadScanResult: Hashable, Codable, Sendable {
        public var networkName: String
        public var panID: UInt16
        public var extendedPANID: UInt64
        public var channel: UInt16
        public var extendedAddress: Data
        public var rssi: Int8
        public var version: UInt8
        public var linkQualityIndicator: UInt8

        public init(networkName: String, panID: UInt16, extendedPANID: UInt64, channel: UInt16, extendedAddress: Data,
                    rssi: Int8, version: UInt8, linkQualityIndicator: UInt8) {
            self.networkName = networkName
            self.panID = panID
            self.extendedPANID = extendedPANID
            self.channel = channel
            self.extendedAddress = extendedAddress
            self.rssi = rssi
            self.version = version
            self.linkQualityIndicator = linkQualityIndicator
        }
    }

    public struct WiFiScanResult {
        public var ssid: Data
        public var rssi: Int8
        public var security: MTRNetworkCommissioningWiFiSecurity
        public var band: MTRNetworkCommissioningWiFiBand

        public init(ssid: Data, rssi: Int8, security: MTRNetworkCommissioningWiFiSecurity, band: MTRNetworkCommissioningWiFiBand) {
            self.ssid = ssid
            self.rssi = rssi
            self.security = security
            self.band = band
        }
    }

    public struct DeviceCredential: Hashable, Codable, Sendable {
        public var certificationDeclaration: Data
        public var deviceAttestationCertificate: Data
        public var productAttestationIntermediateCertificate: Data

        public init(certificationDeclaration: Data, deviceAttestationCertificate: Data,
                    productAttestationIntermediateCertificate: Data) {
            self.certificationDeclaration = certificationDeclaration
            self.deviceAttestationCertificate = deviceAttestationCertificate
            self.productAttestationIntermediateCertificate = productAttestationIntermediateCertificate
        }
    }
}

extension MatterAddDeviceExtensionRequestHandler.WiFiScanResult: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(ssid)
        hasher.combine(rssi)
        hasher.combine(security.rawValue)
        hasher.combine(band.rawValue)
    }
    public static func == (a: MatterAddDeviceExtensionRequestHandler.WiFiScanResult, b: MatterAddDeviceExtensionRequestHandler.WiFiScanResult) -> Bool {
        a.ssid == b.ssid && a.rssi == b.rssi && a.security.rawValue == b.security.rawValue && a.band.rawValue == b.band.rawValue
    }
}

extension MatterAddDeviceExtensionRequestHandler.WiFiScanResult: Sendable {}

extension MatterAddDeviceExtensionRequestHandler.WiFiScanResult: Codable {
    private enum Chaves: String, CodingKey { case ssid, rssi, band, security }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: Chaves.self)
        ssid = try c.decode(Data.self, forKey: .ssid)
        rssi = try c.decode(Int8.self, forKey: .rssi)
        security = MTRNetworkCommissioningWiFiSecurity(rawValue: try c.decode(UInt8.self, forKey: .security))
        let b = try c.decode(UInt8.self, forKey: .band)
        guard let banda = MTRNetworkCommissioningWiFiBand(rawValue: b) else {
            throw DecodingError.dataCorruptedError(forKey: .band, in: c, debugDescription: "banda Wi-Fi desconhecida: \(b)")
        }
        band = banda
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: Chaves.self)
        try c.encode(ssid, forKey: .ssid)
        try c.encode(rssi, forKey: .rssi)
        try c.encode(band.rawValue, forKey: .band)
        try c.encode(security.rawValue, forKey: .security)
    }
}
