// mOS — overlay Swift do IdentityDocumentServices (onda 14): os tipos de pedido e resposta de documento de
// identidade móvel (ISO/IEC 18013-5, apresentado pela web como no anexo C da ISO/IEC TS 18013-7), o erro de
// apresentação e o registro de documentos do provedor, com as declarações do IdentityDocumentServices.swiftinterface
// do MacOSX.sdk. O validador do pedido cru está em IdentityDocumentServicesOnda14Validador.swift.
//
// Medido no IdentityDocumentServices do Mac (macOS 27.2):
//  - IdentityDocumentPresentmentError vira NSError do domínio "IdentityDocumentServices.IdentityDocumentPresentmentError"
//    com código 1 (o padrão de uma struct que só conforma a LocalizedError) e errorDescription nil;
//  - Code(rawValue:) aceita 0...4 (unknown...notEntitled);
//  - o registro de documentos (IdentityDocumentProviderRegistrationStore) não existe no macOS (o SDK o marca
//    indisponível): aqui o estado é .notSupported e as operações lançam RegistrationError.notSupported.
import Foundation

// ---------------------------------------------------------------- protocolos

// cada protocolo leva um requisito SPI com implementação padrão: o tipo de pedido do protocolo da web que o valor
// representa (nil para um tipo que não é de nenhum), que o IdentityDocumentWebPresentmentController confere
public protocol IdentityDocumentWebPresentmentRequest: Sendable {
    @_spi(MOSIdentityDocument)
    var _mosTipoDoPedido: IdentityDocumentWebPresentmentRawRequest.RequestType? { get }
}

public protocol IdentityDocumentWebPresentmentResponse: Sendable {
    @_spi(MOSIdentityDocument)
    var _mosTipoDoPedido: IdentityDocumentWebPresentmentRawRequest.RequestType? { get }
}

extension IdentityDocumentWebPresentmentRequest {
    @_spi(MOSIdentityDocument)
    public var _mosTipoDoPedido: IdentityDocumentWebPresentmentRawRequest.RequestType? { nil }
}

extension IdentityDocumentWebPresentmentResponse {
    @_spi(MOSIdentityDocument)
    public var _mosTipoDoPedido: IdentityDocumentWebPresentmentRawRequest.RequestType? { nil }
}

// ---------------------------------------------------------------- pedido ISO 18013

public struct ISO18013MobileDocumentRequest: IdentityDocumentWebPresentmentRequest {
    @_spi(MOSIdentityDocument)
    public var _mosTipoDoPedido: IdentityDocumentWebPresentmentRawRequest.RequestType? { .iso18013MobileDocument }

    public var presentmentRequests: [ISO18013MobileDocumentRequest.PresentmentRequest]
    public var requestAuthentications: [ISO18013MobileDocumentRequest.RequestAuthentication]

    public init(presentmentRequests: [ISO18013MobileDocumentRequest.PresentmentRequest],
                requestAuthentications: [ISO18013MobileDocumentRequest.RequestAuthentication]) {
        self.presentmentRequests = presentmentRequests
        self.requestAuthentications = requestAuthentications
    }
}

extension ISO18013MobileDocumentRequest {
    /// a cadeia de certificados do leitor que assinou o pedido (ReaderAuth/ReaderAuthAll), folha primeiro. Fica
    /// guardada como os DER, para o tipo ser Sendable; cada leitura cria os SecCertificate
    public struct RequestAuthentication: Sendable {
        internal var _der: [Data]

        public var authenticationCertificateChain: [SecCertificate] {
            get { _der.compactMap { SecCertificateCreateWithData(nil, _idsCFData($0)) } }
            set { _der = newValue.map { _idsData(SecCertificateCopyData($0)) } }
        }

        public init(authenticationCertificateChain: [SecCertificate]) {
            _der = authenticationCertificateChain.map { _idsData(SecCertificateCopyData($0)) }
        }

        internal init(der: [Data]) { _der = der }
    }

    public struct PresentmentRequest: Sendable {
        public var documentRequestSets: [ISO18013MobileDocumentRequest.DocumentRequestSet]
        public var isMandatory: Bool

        public init(documentRequestSets: [ISO18013MobileDocumentRequest.DocumentRequestSet], isMandatory: Bool) {
            self.documentRequestSets = documentRequestSets
            self.isMandatory = isMandatory
        }
    }

    public struct DocumentRequestSet: Sendable {
        public var requests: [ISO18013MobileDocumentRequest.DocumentRequest]

        public init(requests: [ISO18013MobileDocumentRequest.DocumentRequest]) {
            self.requests = requests
        }
    }

    public struct DocumentRequest: Sendable {
        public var documentType: String
        public var namespaces: [String: [String: ISO18013MobileDocumentRequest.ElementInfo]]
        public var issuerKeyIdentifiers: [Data]
        /// as outras chaves do requestInfo do ItemsRequest (extensões da aplicação), como vieram
        internal var _extensoes: [String: _IDSCBOR]

        public init(documentType: String,
                    namespaces: [String: [String: ISO18013MobileDocumentRequest.ElementInfo]]) {
            self.documentType = documentType
            self.namespaces = namespaces
            issuerKeyIdentifiers = []
            _extensoes = [:]
        }

        public init(documentType: String,
                    namespaces: [String: [String: ISO18013MobileDocumentRequest.ElementInfo]],
                    issuerKeyIdentifiers: [Data]) {
            self.documentType = documentType
            self.namespaces = namespaces
            self.issuerKeyIdentifiers = issuerKeyIdentifiers
            _extensoes = [:]
        }
    }

    public struct ElementInfo: Sendable {
        /// IntentToRetain do ISO 18013-5: o leitor pretende guardar o elemento
        public var isRetaining: Bool

        public init(isRetaining: Bool) {
            self.isRetaining = isRetaining
        }
    }
}

// ---------------------------------------------------------------- resposta

public struct ISO18013MobileDocumentResponse: IdentityDocumentWebPresentmentResponse {
    @_spi(MOSIdentityDocument)
    public var _mosTipoDoPedido: IdentityDocumentWebPresentmentRawRequest.RequestType? { .iso18013MobileDocument }

    /// a DeviceResponse cifrada (CBOR), como o navegador a entrega ao site
    public let responseData: Data

    public init(responseData: Data) {
        self.responseData = responseData
    }
}

// ---------------------------------------------------------------- erro

public struct IdentityDocumentPresentmentError: LocalizedError {
    public enum Code: Int, Sendable {
        case unknown
        case invalidRequest
        case requestInProgress
        case cancelled
        case notEntitled
    }

    public let code: IdentityDocumentPresentmentError.Code
    public let debugDescription: String

    public static let unknown: IdentityDocumentPresentmentError.Code = .unknown
    public static let invalidRequest: IdentityDocumentPresentmentError.Code = .invalidRequest
    public static let requestInProgress: IdentityDocumentPresentmentError.Code = .requestInProgress
    public static let cancelled: IdentityDocumentPresentmentError.Code = .cancelled
    public static let notEntitled: IdentityDocumentPresentmentError.Code = .notEntitled

    /// os erros nascem dentro do framework e do IdentityDocumentServicesUI (o SDK não tem init público)
    @_spi(MOSIdentityDocument)
    public init(code: IdentityDocumentPresentmentError.Code, debugDescription: String) {
        self.code = code
        self.debugDescription = debugDescription
    }
}

extension IdentityDocumentPresentmentError.Code {
    /// `catch IdentityDocumentPresentmentError.cancelled`: casa um erro de apresentação com esse código
    public static func ~= (lhs: IdentityDocumentPresentmentError.Code, rhs: any Error) -> Bool {
        guard let e = rhs as? IdentityDocumentPresentmentError else { return false }
        return e.code == lhs
    }
}

// ---------------------------------------------------------------- pedido cru da web

public struct IdentityDocumentWebPresentmentRawRequest: Sendable {
    public enum RequestType: Sendable {
        case iso18013MobileDocument
    }

    public var requestType: IdentityDocumentWebPresentmentRawRequest.RequestType
    public var requestData: Data

    public init(requestType: IdentityDocumentWebPresentmentRawRequest.RequestType, requestData: Data) {
        self.requestType = requestType
        self.requestData = requestData
    }
}

// ---------------------------------------------------------------- registro de documentos do provedor

public protocol IdentityDocumentRegistration: Sendable {
    var documentIdentifier: String { get }
}

public struct MobileDocumentRegistration: IdentityDocumentRegistration {
    public var mobileDocumentType: String
    public var supportedIssuerKeyIdentifiers: [Data]
    public var supportedAuthorityKeyIdentifiers: [Data]
    public var documentIdentifier: String
    public var invalidationDate: Date?

    public init(mobileDocumentType: String, supportedAuthorityKeyIdentifiers: [Data],
                documentIdentifier: String = UUID().uuidString, invalidationDate: Date? = nil) {
        self.mobileDocumentType = mobileDocumentType
        supportedIssuerKeyIdentifiers = []
        self.supportedAuthorityKeyIdentifiers = supportedAuthorityKeyIdentifiers
        self.documentIdentifier = documentIdentifier
        self.invalidationDate = invalidationDate
    }

    public init(mobileDocumentType: String, supportedIssuerKeyIdentifiers: [Data],
                supportedAuthorityKeyIdentifiers: [Data], documentIdentifier: String = UUID().uuidString,
                invalidationDate: Date? = nil) {
        self.mobileDocumentType = mobileDocumentType
        self.supportedIssuerKeyIdentifiers = supportedIssuerKeyIdentifiers
        self.supportedAuthorityKeyIdentifiers = supportedAuthorityKeyIdentifiers
        self.documentIdentifier = documentIdentifier
        self.invalidationDate = invalidationDate
    }
}

/// o registro dos documentos que um app provedor guarda, para o sistema oferecê-los nos pedidos da web. Só existe no
/// iOS (o SDK do macOS o declara indisponível); no mOS, como no macOS, não há o serviço de carteira por baixo
public actor IdentityDocumentProviderRegistrationStore {
    public init() {}

    public var status: IdentityDocumentProviderRegistrationStore.Status {
        get async { .notSupported }
    }

    public var registrations: [any IdentityDocumentRegistration] {
        get async throws { throw IdentityDocumentProviderRegistrationStore.RegistrationError.notSupported }
    }

    public func addRegistration(_ registration: some IdentityDocumentRegistration) async throws {
        _ = registration
        throw IdentityDocumentProviderRegistrationStore.RegistrationError.notSupported
    }

    public func removeRegistration(forDocumentIdentifier documentIdentifier: String) async throws {
        _ = documentIdentifier
        throw IdentityDocumentProviderRegistrationStore.RegistrationError.notSupported
    }
}

extension IdentityDocumentProviderRegistrationStore {
    public enum RegistrationError: LocalizedError {
        case unknown
        case invalidRequest
        case notAuthorized
        case notSupported
    }

    public enum Status: Sendable {
        case authorized
        case notDetermined
        case notAuthorized
        case notSupported
    }
}

extension IdentityDocumentProviderRegistrationStore.Status: Equatable {}
extension IdentityDocumentProviderRegistrationStore.Status: Hashable {}
extension IdentityDocumentWebPresentmentRawRequest.RequestType: Equatable {}
extension IdentityDocumentWebPresentmentRawRequest.RequestType: Hashable {}
extension IdentityDocumentProviderRegistrationStore.RegistrationError: Equatable {}
extension IdentityDocumentProviderRegistrationStore.RegistrationError: Hashable {}

// ---------------------------------------------------------------- CFData

/// Data → CFData (o Foundation do mOS não faz a ponte implícita)
internal func _idsCFData(_ d: Data) -> CFData {
    d.withUnsafeBytes { p in CFDataCreate(nil, p.bindMemory(to: UInt8.self).baseAddress, d.count) }
}

internal func _idsData(_ c: CFData) -> Data {
    let n = CFDataGetLength(c)
    guard n > 0, let p = CFDataGetBytePtr(c) else { return Data() }
    return Data(bytes: p, count: n)
}
